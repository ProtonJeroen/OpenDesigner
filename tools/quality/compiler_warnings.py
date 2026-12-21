"""Compiler-warning measurement for the OpenDesigner quality engine.

The corpus is re-analysed with an explicit, recorded warning set using
``-fsyntax-only`` (no codegen, so this is cheap compared with a real build):

    -Wall -Wextra -Wpedantic

plus the OpenDesigner-specific additions that do not conflict with
docs/CODING_STANDARDS.md. Third-party diagnostics (OCCT, Qt, the standard
library) are counted separately and never attributed to OpenDesigner code.

Findings are normalised to (file, line, flag, message) with the line dropped
from the identity, so an unrelated source shift does not look like a new
warning. The committed baseline in docs/quality-baseline/warnings.json holds
the historical warnings; the gate only reports warnings that are not in it.

No -Werror: warnings are a review signal, not a build breaker (approved policy).
"""

from __future__ import annotations

import json
import os
import re
import subprocess
from collections import defaultdict

WARNING_FLAGS = ("-Wall", "-Wextra", "-Wpedantic")
FILE_TIMEOUT = 300  # seconds per file: a hung analyzer is a finding, never a silent pass

# Flags whose diagnostics describe a possible defect, not a style preference.
CORRECTNESS_MARKERS = (
    "uninitialized", "uninitialised", "not initialized", "null", "overflow",
    "out of bounds", "buffer overflow", "dangling", "return type",
    "control reaches end", "unsequenced", "side effect", "self assignment",
    "delete", "mismatched", "invalid", "unreachable", "signedness",
    "format", "truncat", "narrowing", "shadow", "deprecated",
)

_DIAGNOSTIC = re.compile(
    r"^(?P<file>[^:]+):(?P<line>\d+):(?P<col>\d+):\s*"
    r"(?P<severity>warning|error):\s*(?P<message>.*?)"
    r"(?:\s*\[(?P<flag>[^\]]+)\])?\s*$")


def _compiler() -> str:
    from shutil import which
    for candidate in ("clang++", "g++"):
        path = which(candidate)
        if path:
            return path
    raise RuntimeError(
        "no C++ compiler found: warnings.py needs clang++ or g++ on PATH")


def _args_for(db: dict, absolute: str) -> list:
    from corpus import parse_args_for
    entry = db.get(absolute)
    if entry is None:
        return []
    args = parse_args_for(entry, absolute)
    out = []
    for arg in args:
        # Drop the project's own warning flags and any -Werror so the
        # measurement set is the one declared here.
        if arg in ("-Wall", "-Wextra", "-Wpedantic", "-Werror") or arg.startswith("-Wno"):
            continue
        out.append(arg)
    return out


def _classify(message: str, flag: str) -> str:
    haystack = f"{message} {flag}".lower()
    return "correctness" if any(marker in haystack for marker in CORRECTNESS_MARKERS) else "style"


def measure(corpus_obj, db: dict, workers: int = 4, only: tuple = ()) -> dict:
    """Run the warning set over the corpus and normalise the diagnostics."""
    compiler = _compiler()
    targets = [path for path in corpus_obj.measured if path.endswith(".cpp")]
    if only:
        targets = [path for path in targets if path in set(only)]

    app: dict[str, dict] = {}
    third_party = defaultdict(int)
    failed: list[str] = []

    def run_one(relative: str):
        absolute = os.path.join(corpus_obj.repo_root, relative)
        entries = db.get(absolute)
        if not entries:
            return (relative, None, [], "no compile-database entry")
        if not isinstance(entries, list):
            entries = [entries]
        lines, failures = [], []
        for context, entry in enumerate(entries, 1):
            args = _args_for({absolute: entry}, absolute)
            if not args:
                failures.append(f"context {context}: no usable compile flags")
                continue
            command = [compiler, "-fsyntax-only", *WARNING_FLAGS, *args, absolute]
            try:
                proc = subprocess.run(command, capture_output=True, text=True, check=False,
                                      timeout=FILE_TIMEOUT, cwd=entry.get("directory") or None)
            except subprocess.TimeoutExpired:
                failures.append(f"context {context}: compiler exceeded {FILE_TIMEOUT} s")
                continue
            lines.extend(proc.stderr.splitlines())
            if proc.returncode:
                failures.append(f"context {context}: compiler exit {proc.returncode}")
        return (relative, 1 if failures else 0, lines, "; ".join(failures))

    if workers > 1:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=workers) as pool:
            results = list(pool.map(run_one, targets))
    else:
        results = [run_one(path) for path in targets]

    for relative, returncode, lines, error in results:
        if error:
            failed.append(f"{relative}: {error}")
        elif returncode != 0:
            failed.append(f"{relative}: compiler exit {returncode}")
        root_prefix = os.path.abspath(corpus_obj.repo_root) + "/"
        for line in lines:
            match = _DIAGNOSTIC.match(line)
            if not match:
                continue
            path = match["file"]
            entry = db[os.path.join(corpus_obj.repo_root, relative)]
            if isinstance(entry, list):
                entry = entry[0]
            absolute_path = path if os.path.isabs(path) else os.path.abspath(os.path.join(entry.get("directory") or corpus_obj.repo_root, path))
            if not absolute_path.startswith(root_prefix):
                third_party[os.path.basename(path) or "<inline>"] += 1
                continue
            relative_path = os.path.relpath(absolute_path, root_prefix)
            flag = match["flag"] or "<no-flag>"
            message = " ".join(match["message"].split())
            key = f"{relative_path}:{flag}:{message}"
            row = app.get(key)
            if row is None:
                app[key] = {"identity": key, "file": relative_path, "flag": flag,
                            "message": message, "class": _classify(match["message"], flag),
                            "lines": [], "count": 0}
            app[key]["count"] += 1
            if len(app[key]["lines"]) < 5:
                app[key]["lines"].append(int(match["line"]))

    rows = sorted(app.values(), key=lambda row: (row["file"], row["flag"], row["message"]))
    return {
        "summary": {
            "files_analysed": len(targets),
            "compiler": compiler,
            "warning_flags": list(WARNING_FLAGS),
            "open_designer_warnings": sum(row["count"] for row in rows),
            "unique_open_designer_warnings": len(rows),
            "correctness_class": sum(1 for row in rows if row["class"] == "correctness"),
            "style_class": sum(1 for row in rows if row["class"] == "style"),
            "third_party_diagnostics": sum(third_party.values()),
            "third_party_files": len(third_party),
            "failed_files": len(failed),
        },
        "warnings": rows,
        "third_party": dict(sorted(third_party.items(), key=lambda kv: -kv[1])[:20]),
        "failures": failed,
    }
