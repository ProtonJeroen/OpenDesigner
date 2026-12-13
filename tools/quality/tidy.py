"""clang-tidy measurement for the OpenDesigner quality engine.

The check set is read from the repository's ``.clang-tidy`` so the configuration
is one source of truth. That file carries a machine-readable "# tier:" table, which
this module parses, plus prose justifications for every disabled check. Each file is
analysed with the flags recorded for it in ``build-audit/compile_commands.json``,
passed after ``--``, so the analysis uses the real compilation flags rather than a
guess.

  Tier M  mandatory where applicable: checks that can report undefined behaviour,
          lifetime, initialisation, ownership or resource problems.
  Tier I  informational: readability, complexity, copying and performance checks.
  Tier D  disabled, with the justification recorded in .clang-tidy.

Findings are grouped into one signature per (file, check): the identity excludes
the line number, so a source shift does not create a new finding. The distinct
messages at that pair are stored as a digest list rather than folded into the
identity, because a narrowed corpus sees only a subset of the messages a full
corpus run sees: hashing the whole set would report a historical signature as
new whenever the analysis is scoped to changed files. The gate compares the
digest lists as sets, so a message the baseline has never recorded is still
reported as a new finding. The historical signatures stay in
docs/quality-baseline/tidy.json; only findings not present there are reported.
Fixes are never applied automatically.
"""

from __future__ import annotations

import hashlib
import os
import re
import subprocess
from collections import defaultdict

from corpus import parse_args_for

CONFIG = ".clang-tidy"
FILE_TIMEOUT = 600  # seconds per file: clang-tidy on OCCT headers is slow but bounded

_TIER_LINE = re.compile(r"^#\s*tier:\s*([MID])\s+(\S+)")
_DIAGNOSTIC = re.compile(
    r"^(?P<file>[^:]+):(?P<line>\d+):(?P<col>\d+):\s*"
    r"(?P<severity>error|warning|note):\s*(?P<message>.*?)"
    r"\s*\[(?P<check>[A-Za-z_][\w.-]*)\](?:/(?P<note>.*))?$")


def read_tiers(repo_root: str) -> dict:
    """Parse the "# tier:" table of .clang-tidy into {check-or-glob: tier}.

    Exact check names and globs both appear; an exact name beats a glob in tier_of,
    which is how the mixed misc-* family is split between Tier M and Tier I.
    """
    path = os.path.join(repo_root, CONFIG)
    if not os.path.exists(path):
        raise RuntimeError(f"no {CONFIG} in {repo_root}: clang-tidy needs the project config")
    tiers: dict[str, str] = {}
    for line in open(path, encoding="utf-8"):
        match = _TIER_LINE.match(line.strip())
        if not match:
            continue
        tier, pattern = match.group(1), match.group(2)
        if pattern in tiers and tiers[pattern] != tier:
            raise RuntimeError(f"{CONFIG}: {pattern} assigned to tier {tiers[pattern]} and {tier}")
        tiers[pattern] = tier
    if not tiers:
        raise RuntimeError(f"{CONFIG} parsed but no '# tier:' entries found: check the file format")
    return tiers


def checks_enabled(repo_root: str) -> int:
    """Number of checks clang-tidy resolves from the project configuration."""
    from shutil import which

    binary = which("clang-tidy")
    if not binary:
        return 0
    config = os.path.join(repo_root, CONFIG)
    proc = subprocess.run([binary, f"-config-file={config}", "--list-checks"],
                          capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        raise RuntimeError(
            f"clang-tidy rejected {CONFIG}: {(proc.stderr or proc.stdout).strip()[:400]}")
    return sum(1 for line in proc.stdout.splitlines() if line.startswith("    "))


def tier_of(check: str, tiers: dict) -> str:
    """Tier of a reported check name against the configured globs.

    clang-tidy reports the concrete check name (for example
    ``clang-analyzer-core.uninitialized.UndefReturn``) while the configuration
    lists globs (``*uninit*``). An exact entry wins; otherwise the most
    specific (longest) matching glob wins, and a tie resolves to the stricter
    tier so a check can never be downgraded by glob ordering.
    """
    from fnmatch import fnmatch

    if check in tiers:
        return tiers[check]
    candidates = [(pattern, tier) for pattern, tier in tiers.items()
                  if fnmatch(check, pattern)
                  or fnmatch(check.replace("clang-tidy-", ""), pattern)]
    if not candidates:
        return "unclassified"
    strictness = {"M": 0, "I": 1, "D": 2}
    candidates.sort(key=lambda row: (-len(row[0]), strictness.get(row[1], 3), row[0]))
    return candidates[0][1]


def measure(corpus_obj, db: dict, only: tuple = (), jobs: int = 4) -> dict:
    """Run clang-tidy over the corpus (or the given files) and normalise output."""
    from shutil import which

    binary = which("clang-tidy")
    if not binary:
        raise RuntimeError(
            "clang-tidy is not on PATH: install clang-tidy (Fedora: clang-tidy package) "
            "or run inside the reference container")

    repo_root = corpus_obj.repo_root
    targets = [path for path in corpus_obj.measured if path.endswith(".cpp")]
    if only:
        targets = [path for path in targets if path in set(only)]
    if not targets:
        raise RuntimeError("clang-tidy: no target files selected")

    config = os.path.join(repo_root, CONFIG)
    if not os.path.exists(config):
        raise RuntimeError(f"missing clang-tidy configuration: {config}")

    # clang-tidy has no option for a compilation database outside the source
    # tree, so each file is analysed with the flags recorded for it in
    # build-audit/compile_commands.json, passed after "--". The configuration
    # file is given explicitly so the check set is reproducible rather than
    # discovered by accident from a parent-directory search.
    def run_one(relative: str):
        absolute = os.path.join(repo_root, relative)
        entries = db.get(absolute)
        if entries is None:
            return (relative, None, [], "no compile-database entry")
        if not isinstance(entries, list):
            entries = [entries]
        lines, failures = [], []
        for context, entry in enumerate(entries, 1):
            args = parse_args_for(entry, absolute)
            command = [binary, "-quiet", "-config-file", config, absolute, "--", *args]
            try:
                proc = subprocess.run(command, capture_output=True, text=True, check=False,
                                      timeout=FILE_TIMEOUT, cwd=entry.get("directory") or None)
            except subprocess.TimeoutExpired:
                failures.append(f"context {context}: clang-tidy exceeded {FILE_TIMEOUT} s")
                continue
            lines.extend(proc.stderr.splitlines() + proc.stdout.splitlines())
            if proc.returncode:
                failures.append(f"context {context}: clang-tidy exit {proc.returncode}")
        return (relative, 1 if failures else 0, lines, "; ".join(failures))

    if jobs > 1:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            results = list(pool.map(run_one, targets))
    else:
        results = [run_one(path) for path in targets]

    tiers = read_tiers(repo_root)
    enabled = checks_enabled(repo_root)
    findings: dict[str, dict] = {}
    failures: list[str] = []
    for relative, returncode, lines, error in results:
        if error:
            failures.append(f"{relative}: {error}")
        elif returncode != 0:
            failures.append(f"{relative}: clang-tidy exit {returncode}")
        for line in lines:
            match = _DIAGNOSTIC.match(line)
            if not match:
                continue
            entry = db[os.path.join(repo_root, relative)]
            if isinstance(entry, list):
                entry = entry[0]
            path = os.path.realpath(os.path.join(entry.get("directory") or repo_root, match["file"]))
            root = os.path.realpath(repo_root)
            if not path.startswith(root + os.sep):
                continue
            relative_path = os.path.relpath(path, root)
            if not relative_path.startswith(("src/", "tests/")):
                continue
            check = match["check"]
            tier = tier_of(check, tiers)
            message = " ".join(match["message"].split())
            # A baseline row is one (file, check) signature, not one message:
            # the message set is carried as a list of short digests so the
            # committed baseline stays compact (docs/quality-baseline/README.md)
            # while the gate can still tell a new message at that pair from a
            # message it has already recorded. Only tier M rows keep a sample
            # message, because those are the ones that can block a merge.
            key = (relative_path, check)
            row = findings.get(key)
            if row is None:
                row = {"identity": "", "file": relative_path, "check": check,
                       "tier": tier, "count": 0, "lines": [], "messages": set(),
                       "sample_message": ""}
                findings[key] = row
            row["count"] += 1
            row["messages"].add(hashlib.sha1(message.encode("utf-8")).hexdigest()[:12])
            if len(row["lines"]) < 3:
                row["lines"].append(int(match["line"]))
            if row["tier"] == "M" and not row["sample_message"]:
                row["sample_message"] = message.strip()[:120]

    rows = []
    for (relative_path, check), row in findings.items():
        rows.append({"identity": f"{relative_path}:{check}",
                     "file": row["file"], "check": row["check"], "tier": row["tier"],
                     "count": row["count"], "lines": row["lines"],
                     "message_digests": sorted(row["messages"]),
                     "sample_message": row["sample_message"]})
    rows.sort(key=lambda row: (row["file"], row["check"], row["identity"]))
    by_tier = defaultdict(int)
    for row in rows:
        by_tier[row["tier"]] += row["count"]
    return {
        "summary": {
            "files_analysed": len(targets),
            "binary": binary,
            "config": CONFIG,
            "checks_configured": len(tiers),
            "checks_enabled": enabled,
            "findings": sum(row["count"] for row in rows),
            "unique_signatures": len(rows),
            "by_tier": dict(sorted(by_tier.items())),
            "failed_files": len(failures),
        },
        "findings": rows,
        "tiers": tiers,
        "failures": failures,
    }
