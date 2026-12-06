# Committed quality baseline

This directory holds the **versioned reference baseline** for the permanent
quality controls added in package B1. It is the reference the incremental
checks compare against: existing findings are recorded here so they do not
have to be fixed before a merge, while anything new at the same identity is
reported.

Nothing here is a build artifact. Analyzer dumps larger than the files below,
profiling output and machine-specific absolute paths are deliberately not
committed.

## Files

| File | Produced by | Purpose |
| --- | --- | --- |
| `metrics.json` | `quality.py measure` | Corpus, size, function, complexity, nesting, parameter, duplication and dependency-graph measurements. |
| `warnings.json` | `quality.py warnings` | Compiler-warning baseline: one row per `(file, warning class)` with a message digest. |
| `tidy.json` | `quality.py tidy` | clang-tidy baseline: one row per `(file, check)` with a message digest. |
| `formatting.json` | `quality.py format` | clang-format deviation baseline: one row per `(file, deviation kind)`. |
| `sanitizer.json` | `quality.py sanitize` | Sanitizer report classification: occurrences, unique stacks, distinct issues, per-test totals. |

Regenerate all of them from the repository root with the pinned reference
environment (or the Fedora host, which carries the same tool versions):

```bash
python3 tools/quality/quality.py measure  --compile-db build-audit/compile_commands.json --out docs/quality-baseline/metrics.json
python3 tools/quality/quality.py warnings --compile-db build-audit/compile_commands.json --out docs/quality-baseline/warnings.json
python3 tools/quality/quality.py tidy     --compile-db build-audit/compile_commands.json --workers 2 --out docs/quality-baseline/tidy.json
python3 tools/quality/quality.py format   --compile-db build-audit/compile_commands.json --out docs/quality-baseline/formatting.json
python3 tools/quality/quality.py sanitize --log build-san/Testing/Temporary/LastTest.log --out docs/quality-baseline/sanitizer.json
```

`--compile-db` is required for the four compile-database driven checks. If it
is missing, or if a source file has no compile-database entry, the engine
records that in `measurement_failures` / `failures` and exits non-zero: a
partially failed measurement can never look like a clean empty baseline.

## Corpus definition

The corpus is derived from the compile database, not from a filename glob, so
what is measured is exactly what is built.

- **Production**: `src/**` translation units, plus generated `*_autogen/`
  files excluded.
- **Test**: `tests/**` translation units.
- **Tooling**: `tools/**` Python is counted separately and is not measured
  with C++ analyzers.
- **Excluded**: `tests/experimental/BoxShadowObservation.cpp` is compiled
  only under `-DOPENDESIGNER_ENABLE_BOX_SHADOW=ON`, so it has no entry in the
  default compile database. It is reported as a failure rather than silently
  skipped. Third-party code (OCCT, Qt, KF6 headers) is never in the corpus;
  diagnostics inside those headers are attributed to the including OpenDesigner
  file but are not counted as project code.

Header-only production code (`src/*.h`) is classified as production. Function
counts therefore split as `src/*.cpp` + `src/*.h` for production and
`tests/*.cpp` + `tests/*.h` for tests.

## Determinism and identity rules

Repeated runs must produce byte-equivalent output apart from `generated_utc`.

- Output ordering is by `(file, check)` / `(file, class)` / cluster size, never
  by analyzer arrival order.
- A baseline row is a **signature**, not a message instance:
  `(file, check)` for clang-tidy, `(file, warning class)` for the compiler,
  with the message set carried as a 16-hex-digit digest. Editing an unrelated
  line therefore cannot create a new finding, but a changed message at the
  same pair changes the digest and is reported. The comparison is a **set**
  comparison (`message_digests`): a run over a narrowed corpus sees only part of
  the messages a full corpus records, so a subset of the baseline's digests is
  historical, not new. Folding the digest into the identity key would make every
  header finding reappear as new in a scoped run - that was B1-F018.
- Line numbers are kept only as up to three sample locations for human
  navigation; they are **not** part of any identity.
- Sanitizer stacks are normalised before comparison: build ids, `+0x…`
  offsets, raw addresses and absolute repository paths are removed, and
  UBSan messages have their embedded addresses replaced with `<addr>`.
  Without that normalisation the same defect is reported once per test binary.
- Sanitizer issue identity is two-level: a **stack signature**
  (`category | error type | application frame | first three symbol names`) and
  a coarser **cluster** (`category | error type | application frame`). Symbol
  names, not whole frames, because the module name differs per binary.

## Gate exit codes

`quality.py warnings|tidy --gate` compares a fresh run against the committed baseline:

| Exit | Meaning |
| --- | --- |
| 0 | No new mandatory finding and no unbaselined analysis failure. |
| 1 | At least one new mandatory finding: a new correctness-class compiler warning, or a new tier-M clang-tidy finding. Informational findings are printed but never change the exit code. |
| 2 | The run cannot be trusted: no file was analysed, or a file the analyzer could not process is not recorded in the baseline. |

An empty report is never a clean report (B1-F019). A failure already recorded in the
baseline prints as `pre-existing analysis failures: <n>` and does not block, so known
unanalysable files stay visible without becoming a permanent gate failure. When the
analyzer versions differ from the baseline's, new correctness-class findings are reported
as version-sensitive rather than mandatory: a different toolchain emits a different
diagnostic set for unchanged code.

## Tool versions recorded in the baseline

Recorded by `quality.py measure` in `tool_versions`, from the Fedora 45 host
and the pinned reference container (`ci/Containerfile`):

| Tool | Version |
| --- | --- |
| `g++` | 16.2.1 host, 13.3.0 container |
| `clang++`, `clang-tidy`, `clang-format` | 23.1.6 host, 18.1.3 container |
| `cmake` | 4.3.0 host, 3.28.3 container |
| `ninja` | 1.13.2 host, 1.11.1 container |
| `python3` | 3.15.2 host, 3.12.3 container |
| `libclang` Python bindings | `cursor-kinds=290` host, `cursor-kinds=209` container |
| OCCT | 7.9.3 (host `/lib64`, container `/opt/occt-7.9.3`) |
| Qt | 6.11.2 host, 6.4.2 container |

The binding version is recorded as a `cursor-kinds=<n>` fingerprint because
the libclang Python module exposes no `__version__`; the count of `CursorKind`
members is stable per LLVM release and identifies the analyzer that produced
the AST the complexity metrics were counted over.

Qt and OCCT differ between host and container by design. The C++ analyzer
toolchain differs too, and that difference is measurable: see the next section.

## Measurement authority and version sensitivity

The committed baseline was produced on the Fedora 45 host with clang 23.1.6.
That environment is authoritative for the analyzer-dependent numbers; the
pinned reference container is a cross-check, not a second source of truth.

Measured divergence for identical source (`src/SketchProfileValidation.cpp`,
`SketchProfileValidator::validate`, identical `physical_lines` and `start_line`
in both environments):

| Measurement | Host clang 23.1.6 | Container clang 18.1.3 |
| --- | --- | --- |
| cyclomatic | 67 | 127 |
| decision nodes | 66 | 126 |
| decision-node breakdown | 36 `IF_STMT`, 22 `FOR_STMT`, 4 `CONDITIONAL_OPERATOR`, 2 `CATCH`, 1 `DO`, 1 `WHILE` | 79 `IF_STMT`, 29 `FOR_STMT`, 6 `CXX_FOR_RANGE_STMT`, 8 `CONDITIONAL_OPERATOR`, 2 `CATCH`, 1 `DO`, 1 `WHILE` |
| AST nodes walked | 1,666 | 5,343 |

Every extra container decision node has a distinct `(kind, line, column)` inside
the measured file, so this is not double counting in the engine: the older
binding represents more of the statement tree explicitly (range-for loops
become explicit counter loops, and more sub-expressions become statements).
Consequences measured across the whole corpus: functions 2,158 host vs 2,045
container, classes 267 vs 218, `ccn>15` production 85 vs 127, max nesting 9 vs
11. The container counts 15 files fewer because the experimental test group
(`tests/experimental/Section*`, `tests/MainWindowTestHelpers.h`) is gated out of
its CMake configuration and therefore has no compile-database entry.

Because of this, `quality.py check --gate` and `quality.py warnings --gate` /
`tidy --gate` compare tool versions first (`gate._version_mismatch`). On a
mismatch the gate prints the differing versions and reports complexity deltas
and new correctness-class compiler or clang-tidy findings as
`version_sensitive` information instead of blocking; architecture cycles,
upward include edges, boundary findings, protected-path hashes and corpus
counts stay mandatory because they do not depend on the analyzer version.
`selftest` leg `toolchain mismatch downgrades cross-version findings` proves
both directions of that rule.

One asymmetry is not covered by the version guard and is recorded as B1-F020:
clang-tidy 23.1.6 prints diagnostics that live inside headers regardless of
`HeaderFilterRegex`, while 18.1.3 hides them unless the pattern matches the path
passed. `tidy.py` passes absolute paths, so the project's
`HeaderFilterRegex: '^(src|tests)/'` matches nothing and the header rows in
`tidy.json` (12 at `src/CadViewport.h`) are a 23.1.6-only feature of the baseline.
A later package that wants header findings comparable across toolchains should
change the pattern to one that matches the paths actually passed, for example
`'/(src|tests)/'`, and regenerate the baseline in both environments.

To reproduce the container numbers as a like-for-like baseline, run
`ci/local-ci.sh quality` and commit the resulting JSON from that environment
under a separate directory; do not mix the two environments in one baseline.


## Gate behaviour

Per the approved D10 policy:

- **Mandatory (blocking)**: architecture boundary violations, prohibited
  include cycles, protected tolerance/certification path changes, and
  **new tier M clang-tidy findings** (correctness class). These fail
  `quality.py check --gate`.
- **Informational (non-blocking)**: size, complexity, nesting, parameter,
  duplication and dependency measurements; tier I clang-tidy findings;
  compiler warnings; formatting deviations. Reported with counts and
  locations, exit code unchanged.
- **Version-sensitive (non-blocking by design)**: when the measuring toolchain
  differs from the one recorded in the baseline, complexity deltas and new
  correctness-class static findings are reported as `version_sensitive`
  information rather than as regressions (see the section above).
- No blanket `-Werror`, no formatting gate, no branch-coverage threshold.

## Tier M baseline composition (clang-tidy)

15 tier M checks are enabled; their existing findings are in the baseline, so
only a **new** tier M finding at a new `(file, check)` pair blocks a merge.

| Check | Existing findings |
| --- | --- |
| `bugprone-unchecked-optional-access` | 728 |
| `cppcoreguidelines-init-variables` | 319 |
| `bugprone-narrowing-conversions` | 44 |
| `bugprone-easily-swappable-parameters` | 42 |
| `bugprone-exception-escape` | 35 |
| `misc-no-recursion` | 9 |
| `bugprone-implicit-widening-of-multiplication-result` | 8 |
| `bugprone-signed-bitwise` | 8 |
| `cert-err33-c` | 5 |
| `bugprone-optional-value-conversion` | 2 |
| `misc-redundant-expression` | 2 |
| `bugprone-branch-clone` | 1 |
| `misc-override-with-different-visibility` | 1 |
| `bugprone-integer-division` | 1 |
| `bugprone-empty-catch` | 1 |

Total tier M: 1,206 of 9,498 findings; tier I: 8,292. The 728
`bugprone-unchecked-optional-access` findings are the command-session
optional-access work assigned to package B2; they are recorded here so B1
measures the delta B2 is expected to produce, and none of them is fixed in
B1.

## B1 measurement versus the A3 audit baseline

The A3 figures stay in `docs/CODE_QUALITY_BASELINE.md` as the historical record.
B1 re-measures the same quantities with the maintained engine and explains
every difference instead of overwriting the earlier numbers.

| Quantity | A3 | B1 | Explanation |
| --- | --- | --- | --- |
| Production files | 110 | 110 | Identical corpus, stated from `git ls-files` plus a documented exclusion list rather than a hand-maintained list. |
| Test files | 88 | 106 | 18 test translation units were added by the PRs merged after A3 (P3B correspondence reuse, P3B.2.4 corrective legs, B5, D2 and P3B groups). |
| Tooling files | not counted | 1 | `tools/quality/quality.py` is now classified as tooling and measured separately. |
| Production physical lines | 24,898 | 24,898 | Identical. |
| Production code lines | 22,993 | 22,993 | Identical after the B1 fix that strips comment-only lines; an earlier B1 run reported 24,603 because it counted comment-only lines as code. |
| Test physical / code lines | 27,343 / 25,582 | 28,517 / 26,636 | The 18 added test files above; the counting rule is the same. |
| Functions (production / test / total) | 954 / 1,130 / 2,084 | 960 / 1,198 / 2,158 | B1 also counts function definitions declared in `src/*.h` (109) and `tests/*.h` (65); A3 scanned `.cpp` only. |
| Classes | 251 combined inventory | 161 production + 106 test = 267 | B1 classifies classes by corpus role and counts declarations in headers as well as in `.cpp`. |
| Functions with cyclomatic complexity > 15 | 87 | 85 | Scope difference above. The difference is not attributed function by function; the B1 figure is the one the gate compares against. |
| Max nesting depth (functions > 6) | 14 (105) | 9 (16) | **Methodology difference, not a code change.** B1 measures the maximum depth of *nested* control-flow statements along one path, so sequential siblings do not accumulate depth; the A3 counter accumulated across siblings and therefore reported higher figures for the same code. |
| Functions with more than 5 parameters | 27 | 28 | Scope difference above. |
| Include graph | 207 edges / 91 nodes, acyclic, max fan-in 23 (`src/CadViewport.h`) | 516 edges / 216 nodes, acyclic, max fan-in 57 (`src/CadViewport.h`) | A3 graphed production `src/` only; B1 graphs the whole corpus, so nodes and edges grow. Acyclicity is preserved, and B1 makes the check permanent. |
| Cross-file duplication | 15 spans / 348 lines / 2 files | 8 spans / 192 lines / 2 files | B1 uses a 12-line normalised-token window (A3 used a 10-line raw-text window): fewer, longer, better-evidenced spans. |
| Header footprint | not measured by A3 | 50 headers / 47,597 estimated tokens / largest `src/CadViewport.h` at 11,653 | New measurement for the ~32K local-AI context budget; it reproduces the ~11 K token figure A2 recorded for `CadViewport.h`. |
| clang-tidy findings | 11,139 | 9,498 (1,367 unique `(file, check)` signatures) | Different check set: B1 disables the four convention-conflicting checks and `misc-include-cleaner`, and adds `cppcoreguidelines-init-variables` (+319 findings). Not a code-quality improvement claim. |
| Compiler warnings | 21 unique clang over the 60 production TUs (172 unique GCC over the full build) | 123 occurrences / 41 unique / **0 correctness-class** | Same `-Wall -Wextra -Wpedantic` flags; B1 measures every corpus translation unit through the compile database and separates OpenDesigner diagnostics from third-party ones. |

