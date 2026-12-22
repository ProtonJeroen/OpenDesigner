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

## Configured header coverage (B3-Q3.4a)

Header selection requires a genuine command for every active measured TU. The
quality reference layer and workflow install `libboost-dev` and the quality build
enables the existing Box Shadow target. Ordinary local runner routes default to
Box Shadow OFF; `OPENDESIGNER_CI_BOX_SHADOW=ON` explicitly selects its supported
configuration. The measured corpus and baseline-known-failure policies are unchanged.

CMake's `OpenDesignerQualityCoverage` target, included in normal builds when
compile-command export is enabled, writes `quality-coverage.json` next to the DB.
It binds the DB, cache, source configuration, producer and Qt metadata by content
hash. Configure **and build** before selecting; do not edit the generated sidecar.
The selection manifest (schema 2) includes the complete `corpus_units` inventory
and explicit `inactive_units` with observed toolkit versions and reasons.

The only current inactive attestation is the real cross-screen target's Qt Widgets
<6.11 branch. It does not claim that Qt 6.11 runtime assertions passed. Its TU is
reported separately from configured analyzer targets. A changed inactive TU or a
header with only inactive consumers still requires the supported configuration and
returns exit 2. A header with compiler-proven active consumers can validate the
current configuration while the inactive target remains disclosed. Missing Boost,
missing commands, disabled tests, unknown inactive records and stale/malformed
metadata never gain exemptions. No sidecar means the original strict complete-DB
contract applies. Compiler/tidy diagnostics, mandatory policies, digest/version
rules and infrastructure precedence are unchanged; formatting remains advisory.

Quality configure also opts into `OPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=ON`.
It refuses absent Boost headers (including a stale cached include directory),
disabled tests/Box Shadow or disabled compile-command export before measurement.
Ordinary builds retain optional-target behavior. The local equivalent for configure
is `OPENDESIGNER_CI_BOX_SHADOW=ON OPENDESIGNER_CI_QUALITY_CONTEXTS=ON`.

### Where an inactive unit is validated (CI configuration scope)

The engine's refusal of a changed inactive TU is a statement about the
*configuration*, not about the code: the unit must be analysed where its toolkit
minimum is met. `.github/workflows/quality.yml` therefore runs two jobs, one per
configuration, and `ci/quality-selection-scope.py` classifies the selection verdict
between them:

- An error of exactly the attested-inactive form, for a path the manifest's own
  `inactive_units` lists, is reported as a workflow warning naming the validating
  job, and the run continues with the manifest - which already excludes that unit,
  so nothing is analysed in a configuration that cannot compile it.
- Every other engine failure keeps its exit code and its message. An unexplained
  nonzero exit, an inactive error the attestation does not record, and a selection
  that would analyse nothing are all fatal. The wrapper's own
  `--selftest` pins those six cases.
- `quality-cross-screen` installs Qt 6.11.2 with `ci/qt-dependency.sh`, builds
  `OpenDesignerQualityCoverage` in its own audit tree, and fails actionably if the
  attestation still lists the unit inactive. It then runs the plain `select`
  (no wrapper: the engine must select normally, the condition r26 pins), the
  warnings and clang-tidy gates, formatting, and the test itself.

The gate is unchanged in both jobs: same baseline files, same tier-M policy,
`--gate` on warnings and clang-tidy. Because the hosted analyzer is clang-tidy
18.1.3 while the committed baseline records 23.1.6, `gate.check_list` classifies
new correctness-class findings as version-sensitive information in both jobs -
existing engine policy, not a per-job exemption. A run whose analyzer version
matches the baseline's would enforce them as mandatory.
