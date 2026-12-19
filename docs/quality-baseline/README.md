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
| `comparison/fedora-clang-23.1.6/` | Same commands on the Fedora 45 host | The four analyzer-dependent measurements as the host toolchain produces them, kept for local comparison. Not used by any gate. |

The four gate baselines at the top level are **generated inside the pinned
reference container** (`ci/Containerfile`: Ubuntu 24.04, Qt 6.4.2, OCCT 7.9.3,
clang 18.1.3), which is the same toolchain GitHub Actions uses. `sanitizer.json`
is the exception: it was produced by the Fedora host Clang sanitizer route,
because the reference-container sanitizer suite was not executed in B1.

Regenerate the gate baselines from the pinned reference environment:

```bash
ci/local-ci.sh quality   # selftest, check, warnings --gate, tidy --gate, advisory format
```

That action compares full-corpus tidy findings against the committed `tidy.json`,
preserving historical signatures/digest subsets, informational findings, analyzer
version handling and known analysis failures. New Tier M debt exits 1 on matching
analyzers; new analysis failures exit 2 with precedence over debt. Tidy writes
its report before gating; failure stops the sequence, preserves its exit status
and skips advisory formatting. Successful formatting measures deviations without
changing sources. Header-only analysis remains deferred to B3-Q3.

The action writes reports to `/tmp/opendesigner-ci-san-logs/` and never updates
baselines itself. Copy them into this directory only during an explicitly reviewed
baseline migration; do not copy a failed run to silence findings. The build-free
runner integration suite is `python3 tools/quality/test_local_runner.py` (see
`docs/LOCAL_CI.md`); it uses synthetic fixtures and never edits these baselines.
Regenerate the host comparison set from the repository root:

```bash
python3 tools/quality/quality.py measure  --compile-db build-audit/compile_commands.json --out docs/quality-baseline/comparison/fedora-clang-23.1.6/metrics.json
python3 tools/quality/quality.py warnings --compile-db build-audit/compile_commands.json --out docs/quality-baseline/comparison/fedora-clang-23.1.6/warnings.json
python3 tools/quality/quality.py tidy     --compile-db build-audit/compile_commands.json --workers 2 --out docs/quality-baseline/comparison/fedora-clang-23.1.6/tidy.json
python3 tools/quality/quality.py format   --compile-db build-audit/compile_commands.json --out docs/quality-baseline/comparison/fedora-clang-23.1.6/formatting.json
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

Since package B1.1 the committed gate baselines are produced **inside the pinned
reference container** (clang 18.1.3), because that is the toolchain GitHub Actions
runs. The Fedora 45 host (clang 23.1.6) is now the comparison environment: its
measurements are kept under `comparison/fedora-clang-23.1.6/` so a developer can
see what the local toolchain says, but no gate reads them. Before B1.1 the
authority was the other way round, which is why quality run `47645991543` and
every CI quality run since then printed `analyzer versions differ from the
baseline`.

The divergence is real and measured, not a rounding artefact. For identical
source (`src/SketchProfileValidation.cpp`, `SketchProfileValidator::validate`,
identical `physical_lines` and `start_line` in both environments):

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
A second, sharper case found in B1.1 is `src/SketchOverdraw.cpp` /
`overdrawCandidates`: **18** decision nodes on the host against **47** in the
container for the same function body, with a TU-wide walk of 338,502 nodes
(6 range-for, 0 unknown kinds) on the host against 354,177 nodes (12 range-for,
908 `UNKNOWN_CURSOR_KIND:Unknown template argument kind 153|154`) in the
container. A synthetic probe compiled by both toolchains produces identical
trees, so the difference is libclang traversal depth inside template-heavy
code, and **18.1.3 is the more complete measurement**. Consequences measured
across the whole corpus:

| Quantity | Host clang 23.1.6 | Container clang 18.1.3 (committed) |
| --- | --- | --- |
| Functions | 2,158 | 2,045 |
| Classes | 267 | 218 |
| `ccn > 15` production | 85 | 127 |
| Max nesting depth | 9 | 11 |
| Compiler warnings (occurrences / unique) | 123 / 41 | 133 / 51 |
| clang-tidy findings / unique signatures | 9,498 / 1,367 | 24,386 / 870 |
| Tier M clang-tidy findings | 1,206 | 1,093 |

Function identities (`file:qualified_name:_signature_hash`) include the
measured body text, so they are **toolchain-dependent**: `finishLocal` carries
`3bf992f2ab24` on the host and `75d7ba03ffb1` in the container. A baseline
row from one toolchain therefore cannot be matched against a measurement from
the other, which is the reason the two sets are kept in separate directories
and the reason `gate._version_mismatch` exists.

Corpus coverage differs as well, and it depends on the image the route runs in. The
container compile database has no entry for the experimental test group gated out of
its CMake configuration, and four headers fail include resolution under container Qt
6.4.2, so **31 corpus files produce no function or class record in the container**
against **9 on the host**. `metrics.json` now lists them under `unmeasured_files`,
`quality.py check` prints `unmeasured corpus files: N (carried from the baseline: M)`,
and the gate reports a file that newly stops producing records as informational
`unmeasured_corpus_file`. The header half of the fix is implemented in B3-Q4
(`docs/B3_Q4_METRICS_COVERAGE.md`): a header is parsed with the flags of a
translation unit that includes it, the context is reported per header under
`header_contexts`, and a header that defines nothing is listed under
`declaration_only_files` with its libclang evidence under `parse_diagnostics`
instead of being counted as unmeasured. Measured in B3-Q4.3: `ci/local-ci.sh quality`
configures with `OPENDESIGNER_CI_BOX_SHADOW=ON OPENDESIGNER_CI_QUALITY_CONTEXTS=ON`
(`ci/local-ci.sh:259`), and `cmake/QualityCoverage.cmake` refuses that configuration
without Boost.Multiprecision headers, so the quality route runs in an image built from
the current `ci/Containerfile` (which installs `libboost-dev`, making the
`tests/experimental/Section*` target configure and supply real contexts). That route
measures **0 unmeasured files, 69/69 header contexts, 9 declaration-only files and 1
parse diagnostic**; a `REQUIRE_QUALITY_CONTEXTS=OFF` configure in an image without
Boost headers still measures **18 unmeasured** `tests/experimental/Section*` files and
**2 parse diagnostics**. The committed `metrics.json` still lists 31 `unmeasured_files`
because it predates the change; `gate.py` never compares the new keys, so that is
informational carry-over and no migration is required - a refresh is a separate
authorized action with the commands below (see B1-F006 in
`docs/CODE_QUALITY_AUDIT.md`).

Because of this, `quality.py check --gate` and `quality.py warnings --gate` /
`tidy --gate` compare tool versions first (`gate._version_mismatch`). On a
mismatch the gate prints the differing versions and reports complexity deltas
and new correctness-class compiler or clang-tidy findings as
`version_sensitive` information instead of blocking; architecture cycles,
upward include edges, boundary findings, protected-path hashes and corpus
counts stay mandatory because they do not depend on the analyzer version.
`selftest` leg `toolchain mismatch downgrades cross-version findings` proves
both directions of that rule.

B1-F020 is **resolved in B1.1**. clang-tidy 23.1.6 prints diagnostics that live
inside headers regardless of `HeaderFilterRegex`, while 18.1.3 hides them unless
the pattern matches the path passed. `tidy.py` passes absolute paths, so the
project's original `HeaderFilterRegex: '^(src|tests)/'` matched nothing and
header findings were a 23.1.6-only feature of the baseline. The project
configuration now uses `'(^|/)(src|tests)/'`, which matches the absolute paths
on both toolchains and still excludes third-party headers, and the container
baseline was regenerated with it:

| Header coverage | Before (host, `'^(src|tests)/'`) | After (container, `'(^|/)(src|tests)/'`) |
| --- | --- | --- |
| Unique signatures inside project headers | 7 in 7 headers | 118 in 44 headers |
| Largest | 1 row | `src/BRepSweepClearance.h` 9 rows, `tests/experimental/BoxShadowValidator.h` 8, `src/CadViewport.h` 6 |

Third-party exclusion is not the filter's job alone: `tidy.py` post-filters
diagnostics to corpus files resolved through `os.path.realpath`, so an OCCT,
Qt or system header can never enter the baseline even if a filter matches it.
The self-test legs `project header filter reports headers` and
`third-party header excluded` pin both directions.

To reproduce the container numbers as a like-for-like baseline, run
`ci/local-ci.sh quality` and commit the resulting JSON from that environment;
do not mix the two environments in one baseline.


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
The committed column is the reference container; the host column is kept so a
local run can be compared without switching environments.

| Check | Container 18.1.3 (committed) | Fedora host 23.1.6 |
| --- | --- | --- |
| `bugprone-unchecked-optional-access` | 419 | 728 |
| `cppcoreguidelines-init-variables` | 352 | 319 |
| `bugprone-easily-swappable-parameters` | 97 | 42 |
| `bugprone-narrowing-conversions` | 68 | 44 |
| `bugprone-empty-catch` | 36 | 1 |
| `bugprone-exception-escape` | 32 | 35 |
| `cert-flp30-c` | 27 | 0 |
| `misc-no-recursion` | 17 | 9 |
| `bugprone-implicit-widening-of-multiplication-result` | 6 | 8 |
| `cert-err33-c` | 5 | 5 |
| `bugprone-signed-bitwise` | 0 | 8 |
| `bugprone-optional-value-conversion` | 2 | 2 |
| `misc-redundant-expression` | 2 | 2 |
| `bugprone-branch-clone` | 1 | 1 |
| `bugprone-integer-division` | 1 | 1 |
| `cert-err58-cpp` | 1 | 0 |
| `misc-override-with-different-visibility` | 0 | 1 |

Total tier M: **1,066 of 24,762** findings in the committed container baseline
(tier I 23,696, no unclassified rows). The host comparison set records 1,206 of
9,498 with tier I 8,292; it is a B1-era measurement and has not been
regenerated, so the host column above is a B1 snapshot kept for local
comparison. The per-check differences are toolchain differences, not code
changes: 18.1.3 sees more of the template instantiation tree, which is why
`cert-flp30-c` and `cert-err58-cpp` fire there and `bugprone-signed-bitwise`
does not. The 419 `bugprone-unchecked-optional-access` findings are the residue
of the command-session optional-access work in package B2: B1 recorded 446 so
the delta B2 was expected to produce could be measured, and B2 moved the
session accesses onto the checked-handle contract.

### Regeneration history

| When | Environment | Why | Effect |
| --- | --- | --- | --- |
| B1 (#93/#94) | pinned reference container | first committed baseline | tier M 1,093 of 24,386, `failed_files` 23, of which 10 were `clang-tidy exit 1` on the B1-F010 `emplace` compile failure |
| B2 (B2-F006) | pinned reference container, `ci/local-ci.sh build` then the four measurement commands | B2-F001 made those 10 units analysable, so their real findings had to enter the baseline | tier M 1,093 -> 1,066, tier I 23,283 -> 23,696, `failed_files` 23 -> 13, the 10 `clang-diagnostic-error` rows removed |

The 10 crash rows had kept those translation units out of the baseline
entirely: a file clang 18.1.3 cannot compile contributes no findings, so
nothing in it could be recognised as pre-existing. Once B2 made the units
analysable, their historical findings appeared as new. Regenerating the
committed set is the documented B1.1 baseline-authority route; the JSONs are
never hand-edited, and a regenerated baseline still reports any finding that
B2 introduced - the B2 test unit contributes zero clang-tidy rows, and the
two session derefs B2 closed (`src/CadViewport.cpp:529`,
`src/SketchDrawing.cpp:184`) are absent from the regenerated set.

## B1 measurement versus the A3 audit baseline

The A3 figures stay in `docs/CODE_QUALITY_BASELINE.md` as the historical record.
B1 re-measures the same quantities with the maintained engine and explains
every difference instead of overwriting the earlier numbers.

The **B1** column below is the Fedora-host measurement, which is what B1
committed. Package B1.1 re-committed the four analyzer-dependent baselines from
the reference container, so the analyzer-dependent quantities in that column
are now the comparison figures in the table above (functions 2,045, classes
218, `ccn>15` production 127, max nesting 11, warnings 133/51, tidy 24,386/870).
Corpus counts, file and line counts, the include graph, duplication spans and
header footprint do not depend on the analyzer version and are identical in
both environments.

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

