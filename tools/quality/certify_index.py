"""Regenerate the section index at the top of the certification document (B1, A4 §13).

``docs/FAST_DIRECT_MODELING_CERTIFICATION.md`` is ~9,000 lines - about three times the
~32 K token budget of a local model - so a partial read is the normal case. The index
lists every top-level section with its line number and the numeric tolerances that
section states, so a section that defines a gate cannot be skipped silently.

The tool is idempotent: an existing index block is removed before the new one is
written, and the line numbers are those of the final text, not of the stripped one.
Run with:

    python3 tools/quality/certify_index.py --write
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

FENCE = "```"
INDEX_HEADING = "## 0. Index (read before any partial read)"
TOLERANCE = re.compile(r"1e-\d+")


def strip_index(lines: list[str]) -> list[str]:
    """Drop a previously generated index block, if present."""
    out: list[str] = []
    skipping = False
    for line in lines:
        if line.startswith(INDEX_HEADING):
            skipping = True
            continue
        if skipping and line.startswith("## ") and not line.startswith(INDEX_HEADING):
            skipping = False
        if not skipping:
            out.append(line)
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--root", default=".")
    args = parser.parse_args()

    path = Path(args.root) / "docs/FAST_DIRECT_MODELING_CERTIFICATION.md"
    if not path.is_file():
        print(f"error: {path} not found", file=sys.stderr)
        return 2
    lines = strip_index(path.read_text(encoding="utf-8").splitlines())

    sections = [(i, line[3:].strip()) for i, line in enumerate(lines, 1)
                if line.startswith("## ")]
    marks: dict[int, set[str]] = {}
    for i, line in enumerate(lines, 1):
        hits = TOLERANCE.findall(line)
        if not hits:
            continue
        owner = None
        for start, _title in sections:
            if start <= i:
                owner = start
            else:
                break
        if owner is not None:
            marks.setdefault(owner, set()).update(hits)

    header = [
        INDEX_HEADING,
        "",
        f"This document is {{TOTAL}} lines - roughly three times a local model's context "
        "budget, so a partial read is the normal case rather than the exception. The index "
        "below is the navigation contract: the third column lists the numeric tolerances a "
        "section states, so a section that defines a gate cannot be skipped silently. A "
        "change that touches a tolerance, a certification obligation or a refusal boundary "
        "must name the section it reviewed.",
        "",
        "| Line | Section | Tolerances stated |",
        "|---:|---|---|",
    ]
    footer = ["", "Regenerate after editing headings:", "", FENCE + "bash",
              "python3 tools/quality/certify_index.py --write", FENCE, ""]
    # The total line count and the offset both depend on the index length, so solve
    # for the offset first (row count is fixed) and then substitute the total.
    offset = len(header) + len(sections) + len(footer)
    rows = [f"| {start + offset} | {title} | {','.join(sorted(marks.get(start, ())))} |"
            for start, title in sections]
    total = len(lines) + offset
    block = [line.replace("{TOTAL}", str(total)) for line in header] + rows + footer

    insert_at = next(i for i, line in enumerate(lines, 1) if line.startswith("## 1. "))
    new_lines = lines[:insert_at - 1] + block + lines[insert_at - 1:]
    if args.write:
        path.write_text("\n".join(new_lines) + "\n", encoding="utf-8")
        print(f"index written: {len(sections)} sections, document now {len(new_lines)} lines")
    else:
        print(f"would write {len(block)} index lines for {len(sections)} sections")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
