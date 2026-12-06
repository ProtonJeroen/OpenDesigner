"""Incremental formatting check for the OpenDesigner quality engine.

The repository has historical formatting drift (audit finding A3-F004). A
repository-wide reformat is a separate, maintainer-approved decision, so this
check is advisory: it measures how far each file is from the project's clang-format
configuration and reports only *increases* for files a change actually touched.

The configuration lives in tools/quality/config/clang-format.yaml, deliberately
not at the repository root: a root .clang-format would make every editor and
every tool reformat files that B1 is not allowed to reformat. Developers format
individual changed regions with the command documented in tools/quality/README.md.
"""

from __future__ import annotations

import difflib
import json
import os
import subprocess
from shutil import which

CONFIG = "tools/quality/config/clang-format.yaml"
FILE_TIMEOUT = 60  # seconds per file: a hung analyzer is a finding, never a silent pass


def measure(corpus_obj, only: tuple = ()) -> dict:
    """Per-file deviation from the project clang-format configuration."""
    binary = which("clang-format")
    if not binary:
        raise RuntimeError(
            "clang-format is not on PATH: install clang-format (Fedora: clang-format package) "
            "or run inside the reference container")

    config = os.path.join(corpus_obj.repo_root, CONFIG)
    if not os.path.exists(config):
        raise RuntimeError(f"missing formatting configuration: {config}")

    targets = list(corpus_obj.measured) if not only else [
        path for path in corpus_obj.measured if path in set(only)]

    rows = []
    for relative in targets:
        absolute = os.path.join(corpus_obj.repo_root, relative)
        original = open(absolute, encoding="utf-8", errors="replace").read()
        try:
            proc = subprocess.run(
                [binary, f"--style=file:{config}", absolute],
                capture_output=True, text=True, check=False, timeout=FILE_TIMEOUT)
        except subprocess.TimeoutExpired:
            rows.append({"file": relative, "status": "timeout", "deviating_lines": -1,
                         "detail": f"clang-format exceeded {FILE_TIMEOUT} s"})
            continue
        if proc.returncode != 0:
            rows.append({"file": relative, "status": "error",
                         "deviating_lines": -1, "detail": proc.stderr.strip()[:200]})
            continue
        formatted = proc.stdout
        if formatted == original:
            rows.append({"file": relative, "status": "clean", "deviating_lines": 0,
                         "total_lines": len(original.splitlines())})
            continue
        # A positional line comparison would inflate the count: one reflowed line
        # shifts every following line and each of them then "differs". difflib
        # counts the actual changed, inserted and deleted lines instead.
        original_lines = original.splitlines()
        formatted_lines = formatted.splitlines()
        deviating = sum(end - start for tag, start, end, _, _
                        in difflib.SequenceMatcher(None, original_lines,
                                                  formatted_lines).get_opcodes()
                        if tag != "equal")
        rows.append({"file": relative, "status": "deviating",
                     "deviating_lines": deviating,
                     "total_lines": len(original_lines)})

    rows.sort(key=lambda row: row["file"])
    deviating = [row for row in rows if row["status"] == "deviating"]
    return {
        "summary": {
            "files": len(rows),
            "clean": sum(1 for row in rows if row["status"] == "clean"),
            "deviating_files": len(deviating),
            "deviating_lines": sum(row["deviating_lines"] for row in deviating),
            "corpus_lines": sum(row.get("total_lines", 0) for row in rows),
            "errors": sum(1 for row in rows if row["status"] == "error"),
            "config": CONFIG,
            "binary": binary,
        },
        "files": rows,
    }
