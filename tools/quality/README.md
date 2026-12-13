# OpenDesigner code-quality engine

Permanent, reproducible quality measurement for package B1. Everything here is
read-only with respect to the repository: no tool writes to a source file, and
nothing applies fixes automatically.

The committed baselines live in `docs/quality-baseline/`. The engine measures the
current tree and compares it against those baselines, so historical findings never
block a change while new findings do.

## Prerequisites

A configured build tree with an exported compile database. The default is
`build-audit/compile_commands.json`; pass `--compile-db` for another tree.

```sh
cmake -S . -B build-audit -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
      -DOPENDESIGNER_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
```

Tool versions are recorded in every report (`corpus.tool_versions()`). A missing
compiler, clang-tidy, clang-format or compile database is an actionable error with
exit code 2, never an empty clean report.

## Everyday commands

```sh
# 1. What did my change introduce? (the gate; run from the repository root)
python3 tools/quality/quality.py check --changed-from origin/develop

# 2. Compiler warnings for one directly selected translation unit
python3 tools/quality/quality.py warnings --only src/MoveFaceGeometry.cpp

# 3. clang-tidy for one directly selected translation unit
python3 tools/quality/quality.py tidy --only src/MoveFaceGeometry.cpp

# 4. Changed-file CI selection, including dependent translation units of headers
python3 tools/quality/quality.py select --changed-from origin/develop \
  --compile-db build-audit/compile_commands.json --out /tmp/quality-selection.json
python3 tools/quality/quality.py warnings --selection /tmp/quality-selection.json --gate
python3 tools/quality/quality.py tidy --selection /tmp/quality-selection.json --gate

# 5. Architecture: cycles, layer violations, protected geometry paths
python3 tools/quality/quality.py check --changed-from origin/develop   # includes this
python3 tools/quality/quality.py measure --out /tmp/architecture.json  # full detail

# 6. One module, without paying for the whole corpus
python3 tools/quality/quality.py module --path src/BRep
python3 tools/quality/quality.py module --path tests/move-face

# 7. Formatting of a changed region (advisory; -n previews, -i writes)
python3 tools/quality/quality.py format --only src/MoveFaceGeometry.cpp
clang-format --style=file:tools/quality/config/clang-format.yaml \
  --lines=120:160 -n src/MoveFaceGeometry.cpp   # preview one region
clang-format --style=file:tools/quality/config/clang-format.yaml \
  --lines=120:160 -i src/MoveFaceGeometry.cpp   # format only those lines

# 8. Does the infrastructure still detect what it claims?
python3 tools/quality/quality.py selftest
```

Full measurement of the corpus takes about 90 s. Changed-header selection scans
each configured translation-unit context for dependencies before running both
analyzers; it can cost more than source-only selection and can approach a full
corpus pass for widely used headers. The manifest is shared by warnings and tidy.
Missing contexts or unresolved coverage are infrastructure errors (exit 2), even
when selection falls back to the full corpus. Default `--workers 4` keeps memory under
about 1.5 GB; use `--workers 2` on a loaded machine.

## Reading the output

Default output is a compact summary: one line per section, counts only. Detailed
records go to the file given by `--out` (JSON, deterministic ordering, repository
relative paths). Analyzer logs for a single run belong in `/tmp`, not in the
repository.

Exit codes, per the approved D10 policy:

| Code | Meaning |
|---|---|
| 0 | No new findings, or new findings that are informational only |
| 1 | A mandatory-class finding was introduced (Tier M tidy, correctness-class warning, new cycle, new upward layer edge, changed protected path) |
| 2 | The measurement itself failed. Never reported as clean |

## Sanitizer classification

```sh
python3 tools/quality/quality.py sanitize --log build-san/Testing/Temporary/LastTest.log \
  --out /tmp/sanitizer.json
```

Reports occurrences and deduplicated signatures by category, with the first
OpenDesigner frame where one exists. Third-party frames are attributed as
third-party, not silently excused.

## What the gate treats as mandatory

- A new cycle in the project include graph.
- A new include edge that crosses a layer upward (L1→L2, L1→L4, L4→L5).
- A Qt or UI dependency introduced into the geometry kernel layers.
- A change to a protected tolerance, certification, validity, atomic-refusal or
  kernel-safety path (review required, not proof of correctness).
- A newly introduced correctness-class compiler warning.
- A newly introduced Tier M clang-tidy finding.

Complexity, length, parameter count, duplication and formatting are informational:
they are reported with before/after numbers so a reviewer can judge them, and they
do not fail the gate. The approved policy is no new regressions, not a clean slate.

## Files

| Path | Role |
|---|---|
| `corpus.py` | Corpus definition, production/test classification, compile database |
| `metrics.py` | libclang AST metrics: length, cyclomatic, nesting, params, classes |
| `include_graph.py` | Project include graph, cycles (Tarjan), fan-in/out |
| `boundaries.py` | Approved layer table, upward edges, protected-path inventory |
| `duplication.py` | A1 §4.2 line-window duplication metric |
| `compiler_warnings.py` | `-Wall -Wextra -Wpedantic` pass, third-party attribution |
| `tidy.py` | clang-tidy tiers parsed from `.clang-tidy` |
| `formatting.py` | Advisory clang-format deviation |
| `sanitizer_log.py` | Sanitizer log classification and deduplication |
| `gate.py` | Incremental no-new-regressions comparison |
| `selftest.py` | Synthetic proof that each detector fires |
| `config/clang-format.yaml` | Project style, deliberately not a root `.clang-format` |
