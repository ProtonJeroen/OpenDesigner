"""Code-duplication measurement for the OpenDesigner quality engine.

The metric is the approved A1 §4.2 definition used by audit phase A3
(docs/CODE_QUALITY_AUDIT.md section 4.2 and section 7): a *normalised line*
n-gram with k = 12 lines, counted when the same window occurs in two or more
files. Line windows, not token windows, so the A3 figure is reproducible.

Normalisation, recorded here so a later run is comparable:

* block and line comments removed, preprocessor lines dropped, blank lines
  dropped (a blank line carries no signal and would inflate every window);
* remaining whitespace collapsed to single spaces, no case folding, no
  identifier renaming;
* a window is 12 consecutive surviving lines of one file.

The known bias of this metric is recorded in docs/quality-baseline/README.md:
A3 measured 15 cross-file windows / 348 lines, 94 % of them the
``friend struct …Test;`` block shared by ``src/CadViewport.h`` and
``src/MainWindow.h``. Duplication is informational (T1): it never blocks a
merge, and it is not read as an algorithmic quality measure by itself.
"""

from __future__ import annotations

import hashlib
from collections import defaultdict

DEFAULT_WINDOW = 12
SWEEP = (6, 12, 16, 24)

_LINE_COMMENT = "//"
_BLOCK_START = "/*"
_BLOCK_END = "*/"


def normalise_lines(text: str) -> list:
    """(line_number, normalised_key) for the surviving lines of one file."""
    out: list[tuple[int, str]] = []
    in_block = False
    for number, raw in enumerate(text.splitlines(), start=1):
        if raw.lstrip().startswith("#"):
            continue
        line = raw
        if in_block:
            end = line.find(_BLOCK_END)
            if end == -1:
                continue
            line = line[end + len(_BLOCK_END):]
            in_block = False
        while True:
            start = line.find(_BLOCK_START)
            if start == -1:
                break
            end = line.find(_BLOCK_END, start + len(_BLOCK_START))
            if end == -1:
                line = line[:start]
                in_block = True
                break
            line = line[:start] + " " + line[end + len(_BLOCK_END):]
        comment = line.find(_LINE_COMMENT)
        if comment != -1:
            line = line[:comment]
        key = " ".join(line.split())
        if key:
            out.append((number, key))
    return out


def _windows(lines: list, size: int, path: str) -> list:
    """(digest, file, start_line, end_line) for every window of ``size`` lines."""
    out = []
    for index in range(0, max(0, len(lines) - size + 1)):
        span = lines[index:index + size]
        digest = hashlib.sha1(
            "\n".join(key for _, key in span).encode("utf-8")).hexdigest()
        out.append((digest, path, span[0][0], span[-1][0]))
    return out


def _shared_windows(lines_by_file: dict, size: int) -> dict:
    """digest -> [(file, start_line, end_line)] for windows in >= 2 files."""
    occurrences: dict[str, list] = defaultdict(list)
    for path, lines in lines_by_file.items():
        for digest, source, start, end in _windows(lines, size, path):
            occurrences[digest].append((source, start, end))
    return {digest: hits for digest, hits in occurrences.items()
            if len({hit[0] for hit in hits}) > 1}


def _spans(shared: dict) -> list:
    """Merge overlapping windows of one digest into line spans per file."""
    spans: list[dict] = []
    for digest, hits in shared.items():
        merged: list[list] = []
        for path, start, end in sorted(hits):
            if merged and merged[-1][0] == path and start <= merged[-1][2] + 1:
                merged[-1][2] = max(merged[-1][2], end)
            else:
                merged.append([path, start, end])
        spans.append({
            "digest": digest,
            "files": sorted({hit[0] for hit in hits}),
            "occurrences": len(hits),
            "spans": [{"file": path, "start_line": start, "end_line": end}
                      for path, start, end in merged],
        })
    spans.sort(key=lambda row: (-row["occurrences"], tuple(row["files"])))
    return spans


def measure(corpus_obj, window: int = DEFAULT_WINDOW, sweep: tuple = SWEEP) -> dict:
    """Cross-file duplication for the chosen window, plus the sensitivity curve."""
    lines_by_file: dict[str, list] = {}
    for path in corpus_obj.measured:
        try:
            text = open(f"{corpus_obj.repo_root}/{path}", encoding="utf-8",
                        errors="replace").read()
        except OSError:
            continue
        lines_by_file[path] = normalise_lines(text)

    curve: dict[str, dict] = {}
    for size in sweep:
        shared = _shared_windows(lines_by_file, size)
        curve[f"window_{size}"] = {
            "shared_windows": len(shared),
            "shared_line_pairs": sum(
                (len(hits) * (len(hits) - 1)) // 2 for hits in shared.values()),
            "files_involved": len({hit[0] for hits in shared.values() for hit in hits}),
        }

    shared = _shared_windows(lines_by_file, window)
    spans = _spans(shared)
    duplicated_lines = sum(row["end_line"] - row["start_line"] + 1
                           for span in spans for row in span["spans"])
    return {
        "summary": {
            "window": window,
            "files": len(lines_by_file),
            "cross_file_windows": len(shared),
            "cross_file_spans": len(spans),
            "duplicated_lines": duplicated_lines,
            "shared_line_pairs": sum(
                (len(hits) * (len(hits) - 1)) // 2 for hits in shared.values()),
            "files_involved": len({hit[0] for hits in shared.values() for hit in hits}),
            "sweep": curve,
        },
        "spans": spans[:120],
    }
