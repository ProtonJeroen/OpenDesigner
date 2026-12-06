"""Sanitizer log classification for the OpenDesigner quality engine (B0-F003).

Reads a complete sanitizer log - typically ``Testing/Temporary/LastTest.log`` from
a sanitizer-enabled CTest run, which contains the per-test output that the
console summary does not show - and groups the reports so that repeated reports
of one underlying issue are counted once.

Grouping keys, in the order the approved B1 plan lists them:

  sanitizer category -> error type -> normalised stack signature ->
  first application frame (src/ or tests/) -> allocation origin for leaks

The output separates occurrences from unique signatures and keeps third-party
frames visible: a report inside OCCT or Qt is not classified as harmless here,
it is attributed and left for review.
"""

from __future__ import annotations

import re
from collections import Counter, defaultdict
from datetime import datetime, timezone
from pathlib import Path

# CTest writes two shapes of test banner into LastTest.log: "Test #31: name" and
# "31/188 Test: name" / "31/188 Testing: name". The name must end the line, so
# banners such as "Test time =   1.94 sec" are not mistaken for a test start.
_TEST_MARKER = re.compile(r"^(?:\d+/\d+\s+)?Test(?:ing)?\s*(?:#\d+\s*:?)?\s*:?\s*(\S+)\s*$")
_UBSAN = re.compile(r"^(?P<file>[^\s:]+):(?P<line>\d+):(?P<col>\d+):\s*runtime error:\s*(?P<msg>.*)$")
_UBSAN_SUMMARY = re.compile(r"^(?:.*?): runtime error: .*")
_LEAK_HEAD = re.compile(r"^(?P<kind>Direct|Indirect) leak of (?P<bytes>\d+) byte\(s\) in "
                       r"(?P<objects>\d+) object")
_ASAN_HEAD = re.compile(r"ERROR: (?:AddressSanitizer|LeakSanitizer)(?:\s+detected memory leaks)?")
# A stack frame line starts with "#<n>". The body is kept verbatim and normalised
# separately, because AddressSanitizer, UBSan and LeakSanitizer disagree on the
# trailing shape: "func file.hxx:52", "func (module.so+0x1a2b) (BuildId: ...)"
# and a bare "(module+0x1a2b)" all occur, and only the first carries a source
# location while only the first two carry a function name.
_FRAME = re.compile(r"^\s*#(?P<index>\d+)\s+(?P<body>\S.*)$")
# LeakSanitizer closes each process with "SUMMARY: AddressSanitizer: N byte(s)
# leaked in M allocation(s)." - the word "leaked" is part of the line, and CTest
# prefixes it with the test binary path when the process writes to stderr.
_LEAK_SUMMARY_ROW = re.compile(r"^(?:\S*: )?SUMMARY: AddressSanitizer: (?P<bytes>\d+) byte\(s\) "
                               r"(?:leaked )?in (?P<allocations>\d+) allocation")


def _normalise_frame(body: str, repo_root: str) -> str:
    """Reduce one stack frame to a stable, machine-independent identity.

    Addresses, module offsets and build ids change between runs and between
    test binaries; leaving them in the signature would report the same defect
    once per binary. Absolute paths under the repository are made relative so
    the committed baseline carries no machine-specific path.
    """
    text = re.sub(r"\s*\(BuildId:[^)]*\)", "", body)
    text = re.sub(r"\+0x[0-9a-f]+\)", ")", text)
    text = re.sub(r"^0x[0-9a-f]+\s+", "", text)
    text = re.sub(r"0x[0-9a-f]{4,}", "<addr>", text)
    if repo_root:
        text = text.replace(repo_root.rstrip("/") + "/", "")
    return " ".join(text.split())[:200]


def _frame_function(body: str) -> str:
    """Function part of a frame; empty when the frame carries no symbol."""
    match = re.match(r"(.+?)\s+\(", body)
    if match:
        return match.group(1)
    if "(" in body:
        return ""
    return body


def _application_frame(frames: list) -> str:
    """First frame whose source file belongs to OpenDesigner."""
    for frame in frames:
        if re.search(r"(^|[\s(])(src|tests)/[^\s:]+\.(h|hpp|cpp|cxx)", frame):
            return frame
    return "<no application frame>"


def _error_type(category: str, raw: str) -> str:
    """Normalise the error type of one report.

    Sanitizer messages embed the offending address ("downcast of misaligned
    address 0x7f2b... for type 'X'"), so the raw text differs on every
    occurrence. Without this step one defect is reported as one signature per
    occurrence and the deduplication the B0-F003 review needs never happens.
    """
    text = re.sub(r"0x[0-9a-f]{4,}", "<addr>", raw)
    return " ".join(text.split())[:160]


def classify(log_path: str, repo_root: str = "") -> dict:
    reports: list[dict] = []
    current_test = "<unattributed>"
    leak_summary_rows = 0
    leak_summary_bytes = 0
    lines = open(log_path, encoding="utf-8", errors="replace").read().splitlines()
    index = 0
    while index < len(lines):
        line = lines[index]
        test_match = _TEST_MARKER.match(line)
        if test_match:
            current_test = test_match.group(1)
            index += 1
            continue

        summary_row = _LEAK_SUMMARY_ROW.match(line)
        if summary_row:
            leak_summary_rows += 1
            leak_summary_bytes += int(summary_row.group("bytes"))
            index += 1
            continue

        if _UBSAN.match(line):
            head = _UBSAN.match(line)
            frames = _collect_frames(lines, index + 1, repo_root)
            reports.append({
                "category": "UBSan", "error_type": _error_type("UBSan", head.group("msg")),
                "location": f"{head.group('file')}:{head.group('line')}",
                "frames": frames, "test": current_test})
            index += 1 + len(frames)
            continue

        leak = _LEAK_HEAD.match(line)
        if leak:
            frames = _collect_frames(lines, index + 1, repo_root)
            reports.append({
                "category": "LeakSanitizer", "error_type": f"{leak.group('kind')} leak",
                "bytes": int(leak.group("bytes")),
                "objects": int(leak.group("objects")),
                "frames": frames, "test": current_test})
            index += 1 + len(frames)
            continue

        if line.startswith("==") and "AddressSanitizer:" in line:
            head = line.split("AddressSanitizer:")[-1].split()
            frames = _collect_frames(lines, index + 1, repo_root)
            reports.append({
                "category": "AddressSanitizer", "error_type": " ".join(head[:3]) or "unknown",
                "frames": frames, "test": current_test})
            index += 1 + len(frames)
            continue

        index += 1

    signatures: dict[str, dict] = {}
    primitives: dict[tuple, dict] = {}
    for report in reports:
        frames = report.get("frames") or []
        if report["category"] == "LeakSanitizer" and frames:
            key = (_frame_function(frames[0]), report["category"])
            entry = primitives.setdefault(key, {"occurrences": 0, "bytes": 0})
            entry["occurrences"] += 1
            entry["bytes"] += report.get("bytes", 0)
        app_frame = _application_frame(frames)
        # The signature is built from symbol names only. A full frame carries
        # the module ("(build-san/OpenDesignerMoveFaceTests)") and the source
        # line, both of which differ per test binary, so using whole frames
        # would report one signature per binary for one defect.
        symbols = [_frame_function(frame) for frame in frames]
        named = [symbol for symbol in symbols if symbol]
        top = " | ".join(named[:3]) if named else "<unsymbolised stack>"
        signature = (f"{report['category']}|{report['error_type']}|{app_frame}|"
                     f"{top}")
        row = signatures.get(signature)
        if row is None:
            row = {
                "signature": signature, "category": report["category"],
                "error_type": report["error_type"], "application_frame": app_frame,
                "occurrences": 0, "bytes": 0, "objects": 0,
                "tests": set(), "top_frames": frames[:6],
            }
            signatures[signature] = row
        row["occurrences"] += 1
        row["bytes"] += report.get("bytes", 0)
        row["objects"] += report.get("objects", 0)
        row["tests"].add(report["test"])
        if report.get("location"):
            row.setdefault("locations", set()).add(report["location"])

    rows = sorted(signatures.values(), key=lambda row: (
        row["category"], -row["occurrences"], row["signature"]))
    # Cluster level: one underlying issue can reach several stacks (an OCCT
    # helper called from two call chains, for instance). Grouping by
    # category + error type + first application frame answers "how many
    # distinct problems are there" without collapsing genuinely different
    # stacks, and keeps the human summary inside a readable budget.
    clusters: dict[str, dict] = {}
    for row in rows:
        key = f"{row['category']}|{row['error_type']}|{row['application_frame']}"
        cluster = clusters.get(key)
        if cluster is None:
            cluster = {"cluster": key, "category": row["category"],
                       "error_type": row["error_type"],
                       "application_frame": row["application_frame"],
                       "signatures": 0, "occurrences": 0, "bytes": 0,
                       "tests": set()}
            clusters[key] = cluster
        cluster["signatures"] += 1
        cluster["occurrences"] += row["occurrences"]
        cluster["bytes"] += row["bytes"]
        cluster["tests"].update(row["tests"])

    cluster_rows = sorted(clusters.values(), key=lambda row: (
        row["category"], -row["occurrences"], row["cluster"]))
    # test_count is the number of distinct test legs, computed before the
    # list itself is capped for display: capping first would report 8 for
    # every cluster that touched more than 8 legs.
    for row in rows:
        row["test_count"] = len(row["tests"])
        row["tests"] = sorted(row["tests"])[:8]
        frames = row["top_frames"]
        row["third_party_top"] = frames[0] if frames and row["application_frame"] != frames[0] else ""
        if "locations" in row:
            row["locations"] = sorted(row["locations"])[:5]
    for row in cluster_rows:
        row["test_count"] = len(row["tests"])
        row["tests"] = sorted(row["tests"])[:8]

    by_category = defaultdict(lambda: {"occurrences": 0, "signatures": 0,
                                       "clusters": 0, "bytes": 0})
    for row in rows:
        entry = by_category[row["category"]]
        entry["occurrences"] += row["occurrences"]
        entry["signatures"] += 1
        entry["bytes"] += row["bytes"]
    for row in cluster_rows:
        by_category[row["category"]]["clusters"] += 1

    per_test: dict[str, dict[str, int]] = {}
    for report in reports:
        row = per_test.setdefault(report["test"] or "<no test marker>", {
            "leak_blocks": 0, "leak_bytes": 0, "ubsan_reports": 0, "asan_errors": 0})
        if report["category"] == "LeakSanitizer":
            row["leak_blocks"] += 1
            row["leak_bytes"] += report.get("bytes", 0)
        elif report["category"] == "UBSan":
            row["ubsan_reports"] += 1
        else:
            row["asan_errors"] += 1

    log_reference = str(Path(log_path).resolve())
    if repo_root and log_reference.startswith(repo_root.rstrip("/") + "/"):
        # Never commit a machine-specific absolute path when the log is inside
        # the repository: the baseline is shared across hosts and containers.
        log_reference = log_reference[len(repo_root.rstrip("/")) + 1:]

    return {
        "log": log_reference,
        "generated_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "summary": {
            "reports": len(reports),
            "unique_signatures": len(rows),
            "unique_clusters": len(cluster_rows),
            "by_category": dict(sorted(by_category.items())),
            "leak_summary_rows": leak_summary_rows,
            "leak_summary_bytes": leak_summary_bytes,
            "log_lines": len(lines),
        },
        "allocation_primitives": sorted(
            [{"primitive": key[0], "category": key[1],
              "occurrences": value["occurrences"], "bytes": value["bytes"]}
             for key, value in primitives.items()],
            key=lambda row: (-row["occurrences"], row["primitive"])),
        "tests": sorted(
            [{"test": name, **row} for name, row in per_test.items()
             if row["leak_blocks"] or row["ubsan_reports"] or row["asan_errors"]],
            key=lambda row: (-row["leak_bytes"], row["test"])),
        "clusters": cluster_rows,
        "signatures": rows,
    }


def _collect_frames(lines: list, start: int, repo_root: str) -> list:
    frames = []
    index = start
    while index < len(lines):
        match = _FRAME.match(lines[index])
        if not match:
            break
        frames.append(_normalise_frame(match.group("body"), repo_root))
        index += 1
    return frames
