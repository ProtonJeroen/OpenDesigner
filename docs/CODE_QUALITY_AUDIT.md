# Code Quality & Architecture Audit — plan, methodology and acceptance criteria

Status: **A1 complete (this document and `docs/CODING_STANDARDS.md`). A2 complete
(`docs/ARCHITECTURE_AUDIT.md`). A3 complete (`docs/CODE_QUALITY_BASELINE.md`). A4 complete
(`docs/REFACTORING_PLAN.md`). Packages B0 through B3 merged via PRs #93–#97.**
Phase B0 began on explicit maintainer approval of the A4 pull request.

- Branch: `audit/v0.5.7-a1-coding-standards`, baseline `develop` @ `2198cc7` (PR #88 merged).
- A2 branch: `audit/v0.5.7-a2-architecture-analysis`, baseline `develop` @ `b8d7a50` (PR #89
  merged). A2 deliverable is `docs/ARCHITECTURE_AUDIT.md`; the plan originally named it
  `docs/CODE_QUALITY_ARCHITECTURE.md`. The delivered name is authoritative — see the
  Phase A2 record in section 8.
- A1 is documentation-only: no source file, no `CMakeLists.txt`, no test, no tolerance and
  no certification gate was touched.
- A3 branch: `audit/v0.5.7-a3-static-analysis-baseline`, baseline `develop` @ `24ec77a`
  (PR #90 merged, A2). A3 is measurement-only: the committed diff is `docs/` only, and
  the three analysis build trees (`build-audit`, `build-san`, `build-cov`) are untracked.
- A4 branch: `audit/v0.5.7-a4-prioritisation-plan`, baseline `develop` @ `ce756f4`
  (PR #91 merged, A3). A4 is planning-only: the committed diff is `docs/` only, no build
  and no test was executed in the A4 session, and no B-phase was started.
- Tool states below were measured on the Fedora 45 host in the A1 session and re-measured
  in A3 where a recipe changed (see §4.4, §4.5 and section 9). Nothing was installed in
  any phase.

## 1. Purpose

v0.5.7 has delivered the shared, history-independent B-Rep reconstruction foundation and
the P3B source-independence corrective work. Before v0.5.8 (advanced Hole Editing) builds on
top of it, the audit answers three questions with numbers rather than impressions:

1. Where is the code hard to change, and by how much?
2. Which of the architecture principles in `AGENTS.md` are actually enforced by structure,
   and which are enforced only by review?
3. What is the smallest sequence of behaviour-preserving changes that raises the ceiling for
   the next feature phase, without touching geometry semantics?

## 2. Invariants held for the whole audit

| # | Invariant |
|---|---|
| I1 | Geometry semantics and tolerances are frozen: 1e-6 reconstruction/topology, 1e-7 sketch, 1e-8 coverage, 1e-12 adaptive integration. |
| I2 | The OCCT kernel policy is frozen: minimum and pinned reference 7.9.3, no `OCC_VERSION_HEX` gates below the minimum. |
| I3 | No test is weakened, skipped, deleted or renamed to make a gate pass. |
| I4 | Certification gates (`BRepCertification`, invariant support) are not modified in A2–A4; A5 may only move them, never relax them. |
| I5 | Outstanding P3B requirements stay open until their own acceptance rounds close them. |
| I6 | No version increment; `CMakeLists.txt` stays at `0.5.6`. |
| I7 | No automatic merge, no force-push, no branch-protection change. |
| I8 | Private and untracked `.odc` documents (`blocks.odc`, `revolveFail.odc`, `fillet.odc`) are never read, modified, moved or committed. |
| I9 | Every phase ends with the `AGENTS.md` handover, timing row and report. |

## 3. Tool inventory (measured in A1, re-confirmed in A3)

Host: Fedora 45. GCC 16.2.1, clang/clang++ 23.1.6, CMake 4.3.0, Ninja 1.13.2, GNU Make 4.4.1,
Qt 6.11.2, OpenCASCADE 7.9.3 at `/usr/include/opencascade` + `/usr/lib64/cmake/opencascade`.

| Tool | State | Version / note | Audit use |
|---|---|---|---|
| `clang-tidy` | **present, used in A3** | LLVM 23.1.6 | A3 static-analysis baseline: 11,139 unique findings over 109 files |
| `clang-format` | **present, used in A3 (diff-only)** | LLVM 23.1.6 | A3 drift baseline: 68,409 drift lines, zero files written |
| `gcov` | **present, not used** | GCC 16.2.1 | Superseded in A3 by the clang instrumentation-profile route |
| `llvm-cov`, `llvm-profdata` | **present, used in A3** | LLVM 23.1.6 | A3 coverage: `src/` line 93.82 %, branch 77.63 % |
| `python3` + `clang` (libclang) + `pycparser` | **present, used in A2 and A3** | Python 3.15.2 | A2 dependency/coupling graph; A3 metrics engine (AST walk, not a brace scanner) |
| `cppcheck` | **missing** | — | A3 second opinion; still not installed (A3.7) |
| `lizard` | **missing** | — | A3 complexity/duplication metrics; still not installed, libclang engine used instead |
| `doxygen` | **missing** | — | A4 documentation gate; needs approval to install |
| `astyle`, `include-what-you-use`, `oclint`, `radon`, `gcovr`, `lcov`, `genhtml`, `ccache` | **missing** | — | Not required; alternatives listed below |
| `gcovr` / `lcov` | **missing** | — | Coverage reported through `llvm-cov` directly |

### 3.1 Sanitizer finding (load-bearing for the methodology)

- `g++ -fsanitize=address` and `-fsanitize=undefined` **fail to link** on this host:
  `ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0` (and `liblsan.so.0.0.0`). The GCC runtime
  shared libraries are not at the path the driver expects — `/usr/lib64/libasan*` does not
  exist, although `/usr/lib/gcc/x86_64-redhat-linux/16/libasan.so` and `libubsan.so` do.
- `clang++ -fsanitize=address,undefined -g` **compiles and runs** (probe binary returned
  rc=0).

Consequence, recorded as finding **A1-S1**: local sanitizer builds use **clang++**, or run
inside the reproducible Ubuntu 24.04 container (`ci/Containerfile` + `ci/local-ci.sh`). A
GCC-sanitizer build on this host would require a package change that has not been approved.

### 3.2 Tool-free fallbacks

To keep A2/A3 runnable without installing anything, the audit defines fallbacks:

| Need | Fallback available now |
|---|---|
| Cyclomatic complexity | `python3` decision-point counter (branch keywords + `?:`) over `git ls-files` |
| Function length | `python3` brace-depth scanner over `git ls-files` |
| Duplication | `python3` normalised-line n-gram hash (k = 12) plus `git blame` independence check |
| Dependency coupling | `python3` include-graph parser (`#include "..."` edges) + libclang AST when needed |
| Coverage | `gcov` on a `-O0 --coverage` build, or `llvm-cov` on a clang build |
| Formatting drift | `clang-format --dry-run -W` (present) |
| Static analysis | `clang-tidy` (present) + `-Wall -Wextra` via a **separate** audit build tree |

## 4. Reproducible methodology

All commands are read-only with respect to the repository. Metrics are written to the
session scratchpad, never to the repository, until A4 records a baseline table.

### 4.1 Common step — compile database

```sh
cmake -S . -B build-audit -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
      -DOPENDESIGNER_BUILD_TESTS=ON
# then: build-audit/compile_commands.json drives clang-tidy
```

The audit build tree is separate from the preserved `build/` directory so the existing
incremental build is not disturbed. `-j4` maximum, per `AGENTS.md`.

### 4.2 Metric definitions

| Metric | Definition | Source of truth |
|---|---|---|
| Cyclomatic complexity | decision points + 1 per function: `if`, `for`, `while`, `case`, `catch`, `&&`, `\|\|`, `?:` | Python scanner; Lizard `CCN` when approved |
| Function length | lines from signature to matching closing brace | Python brace scanner |
| File length | physical lines | `wc -l` |
| Duplication | count of 12-line normalised-token windows appearing in ≥ 2 files, reported as duplicated line pairs | Python n-gram hash |
| Class responsibilities | public members + public methods + distinct subsystems referenced | Python + A2 manual review |
| Dependency coupling | outgoing include edges per file; incoming edges; graph cycles | Python include graph |
| Architectural separation | count of edges from geometry namespaces to UI types (`QWidget`, `QLabel`, `MainWindow`, `CadViewport`) | Python + libclang |
| Memory safety | sanitizer-clean test runs; `new`/`delete` pairing audit; unbounded lambda captures | clang++ sanitizer build + grep audit |
| Maintainability | composite: complexity distribution, length outliers, duplication, warning count | Derived |
| Test coverage | line coverage of `src/` from the test binaries | `gcov` / `llvm-cov` |

### 4.3 Sanitizer recipe (A3/A5)

```sh
cmake -S . -B build-san -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
      -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
ctest --test-dir build-san -C Debug --output-on-failure -j2
```

`ASAN_OPTIONS=detect_leaks=1` is the default on Linux builds; `UBSAN` is run with
`UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1`. GUI-dependent tests run under
`xvfb-run -a -s "-screen 0 1280x1024x24 +extension GLX"` as in CI.

**A3 correction:** the working invocation used `--server-args="-screen 0 1600x1200x24"`
(the form used by `ci/local-ci.sh`, and the one this `xvfb-run` accepts),
`-DCMAKE_BUILD_TYPE=RelWithDebInfo`, and
`ASAN_OPTIONS=detect_leaks=1:halt_on_error=0:abort_on_error=0` so that one failure does
not truncate the run. Result: 188 registered, 186 passed, 0 sanitizer reports — see
section 9 and `docs/CODE_QUALITY_BASELINE.md` §9.

### 4.4 Static-analysis recipe (A3)

```sh
clang-tidy -p build-audit -q \
  --checks='-*,performance-*,modernize-*,readability-*,bugprone-*,cert-*,nullability' \
  --header-filter='src/.*' $(git ls-files 'src/*.cpp')
```

The check list is **proposed**, not enabled in the build. A3 records the count per check so
A4 can rank findings; nothing is auto-fixed (`-fix` is never used in A2–A4).

**A3 corrections to this recipe (measured with clang-tidy 23.1.6):**

- `-p <build-path>` is the working compilation-database flag; `--compile-commands-dir` is
  **rejected** by this version (A3-F001).
- `run-clang-tidy` rejects `--header-filter`, so the parallel run is driven by
  `xargs -P2 -a <TU-list> -I{} clang-tidy -p build-audit … {}` (A3-F002).
- A run without a compilation database is silently useless: it emits
  `Could not auto-detect compilation database`, then `clang-diagnostic-error` file-not-found
  messages and thousands of artefact findings. Detect and discard such runs (A3-F004).
- Counts must be **deduplicated**: a production `.cpp` is compiled into several targets,
  so raw findings overstate the code by a factor of 2.2 (A3-F005).

### 4.5 Formatting recipe (A3, diff-only)

```sh
clang-format --style=file:"$AUDIT_SCRATCH/proposal-clang-format.yaml" --dry-run \
  $(git ls-files 'src/*.h' 'src/*.cpp' 'tests/*.cpp') | wc -l
# $AUDIT_SCRATCH is the session scratchpad: the proposed style file lives there in A3,
# it is not added to the repository until A5 gets explicit approval.
```

**A3 correction (A3-F003):** the `-W` flag in the original recipe is **rejected** by
clang-format 23.1.6 (`Unknown command line argument '-W'`). `--dry-run` alone prints the
per-file diff, which is what the count is taken from. A3 measured 68,409 drift lines over
143 of 198 corpus files with the standards-conformant config, and reformatting was
zero.

A3 records the number of non-conforming lines per file. A5 converts one file at a time and
re-runs the relevant tests.

### 4.6 Environment traps carried over from earlier sessions

- Locale: `LANG`/`LC_NUMERIC` on this host is `nl_NL.UTF-8`, which changes decimal parsing.
  Re-run any numeric comparison under `LC_ALL=C` (documented in `docs/LOCAL_AI_PROGRESS.md`).
- GUI tests need Xvfb: `xvfb-run -a --server-args="-screen 0 1600x1200x24"`.
- Test counts differ by environment: 190 registered names in `CMakeLists.txt`, 188 locally,
  186 in CI. A3 must state which count it measured.

## 5. Phase plan

```
A1  Coding standards + audit preparation   ← complete
└─► A2  Read-only architecture + source survey
    └─► A3  Static analysis + complexity baseline
        └─► A4  Findings, priorities, refactoring roadmap
            └─► A5  Controlled behaviour-preserving refactoring
                └─► A6  Regression testing + certification of the new baseline
```

Each phase is a separate branch/PR targeting `develop` and a separate maintainer approval.
A phase may not start until the previous phase's acceptance criteria are met **and** the
maintainer approves it.

### A1 — Coding Standards and Audit Preparation

| Item | Detail |
|---|---|
| Deliverables | `docs/CODING_STANDARDS.md`, `docs/CODE_QUALITY_AUDIT.md`, roadmap + handover + timing updates |
| Method | Upstream research with citations; measured inventory of the existing code base; tool availability probe |
| Acceptance criteria | **A1.1** Both documents exist and every upstream rule cited names its source. **A1.2** Every "current practice" statement is backed by a measurement taken in the session. **A1.3** Tool inventory states present/missing with versions. **A1.4** Conflicts between upstream and project convention are listed with an explicit decision (section 12, C1–C10). **A1.5** Zero non-documentation file changed — verified by `git diff --name-only` against the merge baseline. **A1.6** PR opened against `develop`, no merge. |
| Evidence for A1.5 | `git diff --name-only 2198cc7..HEAD` must list only `docs/` paths |

### A2 — Read-only Architecture and Source Code Analysis

| Item | Detail |
|---|---|
| Scope | Read-only. No file in `src/`, `tests/` or `CMakeLists.txt` is modified. |
| Deliverables | `docs/ARCHITECTURE_AUDIT.md` (delivered name; the plan first proposed `docs/CODE_QUALITY_ARCHITECTURE.md`): module map, include graph summary, responsibility survey of the 110 `src/` files, layering verdict |
| Method | Section 4.2 metrics that need no new tool: include graph, coupling counts, geometry→UI edge count, file/function length survey, public-surface survey |
| Acceptance criteria | **A2.1** Every `src/` file classified into exactly one layer: UI, command, document model, geometry kernel adapter, geometry. **A2.2** The count of edges from geometry to UI is reported; the target is zero, and each non-zero edge is named with file and line. **A2.3** Include graph is acyclic or each cycle is listed. **A2.4** Top 10 files by coupling and by length are tabulated. **A2.5** `git diff --name-only` shows only `docs/` changes. **A2.6** No build or test run is required; if one is run, it is reported. |
| Explicit non-goal | No renaming, no moving, no splitting in A2 |

### A3 — Static Analysis and Complexity Baseline

| Item | Detail |
|---|---|
| Deliverables | `docs/CODE_QUALITY_BASELINE.md`: complexity histogram, length outliers, duplication table, warning count, clang-tidy counts, sanitizer result, coverage percentage |
| Method | Section 4.1–4.5 recipes. Separate `build-audit` and `build-san` trees. `-j4` build, `-j2` CTest |
| Acceptance criteria | **A3.1** A baseline table exists with one row per metric, its measured value, and the command that produced it. **A3.2** The audit build configures and builds with `-Wall -Wextra` in the separate tree; the warning count is recorded, not silenced. **A3.3** clang-tidy runs with the proposed check list and the per-check counts are recorded. **A3.4** clang-format diff count per file is recorded; **zero** files are reformatted. **A3.5** Sanitizer run is either PASS with counts, or a documented blocker (GCC link failure is already documented as A1-S1; the clang++ path must be attempted). **A3.6** Coverage percentage of `src/` is reported with the tool used. **A3.7** No existing test result changes: the same tests that passed before A3 pass in the audit tree. |
| Result | **Complete.** A3.1–A3.7 all met, each with measured evidence and the producing command in `docs/CODE_QUALITY_BASELINE.md` §16. One disclosed deviation: all analysis builds used `-j2` rather than `-j4` because host memory was tight; results unaffected. A third tree, `build-cov`, was added for coverage. |
| Gate | A3 does not fix anything. A finding that tempts a fix is recorded for A4 |

### A4 — Findings, Priorities and Refactoring Roadmap

| Item | Detail |
|---|---|
| Deliverables | `docs/CODE_QUALITY_FINDINGS.md` planned; **delivered as `docs/REFACTORING_PLAN.md`** (consolidated findings register, prioritisation, and the B0–B10 implementation roadmap). The delivered name is authoritative — see the Phase A4 record in section 10 |
| Method | Rank A3 measurements against the thresholds in `docs/CODING_STANDARDS.md` section 11 |
| Acceptance criteria | **A4.1** Each finding has: ID, file(s), measured metric, threshold, risk class, proposed change, guarding test. **A4.2** Findings are ranked by (risk to geometry semantics ↓, maintainability gain ↓). **A4.3** A "do not touch" list is explicit: certification gates, tolerances, kernel policy, OCCT naming. **A4.4** The documentation/licensing wording question raised in A1 is recorded for maintainer review. **A4.5** The roadmap names the concrete A5 work packages, each ≤ ~400 source lines, each independently revertable. |
| Result | A4.1–A4.5 met: every carried finding keeps its ID and has a disposition, the ranking rule is stated in §4, the do-not-touch list is §4.1, A1-L1 is recorded as decision D9, and the roadmap is 11 packages B0–B10 each with scope, exclusions, guarding tests, risk class and rollback. Each package is bounded well under 400 production source lines except B8, which is deliberately split into E2/E4/E5/E3 sub-packages for that reason |
| Gate | A4 is planning only: no production source, test, `CMakeLists.txt`, formatting, tidy fix or quality gate was changed, and no B-phase was started |

### A5 — Controlled Behaviour-Preserving Refactoring

| Item | Detail |
|---|---|
| Deliverables | One work package per commit/PR: extraction of long functions, splitting oversized files, ownership cleanups, warning fixes, `[[nodiscard]]`/`noexcept`/`constexpr` adoption, per-file `clang-format` adoption |
| Method | Each package: build → run the directly relevant tests → commit. Never `-fix`, never bulk reformat |
| Acceptance criteria | **A5.1** Geometry equivalence is proven: for every touched operation, the pre-refactor and post-refactor shapes are compared by the existing certification gates plus volume/topology checks. **A5.2** The full relevant test set passes with the same PASS count as the A3 baseline. **A5.3** No tolerance, gate or assertion changed — verified by `git diff` filtered on those files. **A5.4** Each package is revertable on its own. **A5.5** A3 metrics re-measured after each package show the intended metric improved and no other metric regressed. **A5.6** Manual GUI checks (Fedora KDE/Wayland, HiDPI where relevant) are listed and performed or explicitly declared not performed |

### A6 — Regression Testing and Certification

| Item | Detail |
|---|---|
| Deliverables | New regression tests for the refactored areas; a re-measured quality baseline; the audit's closing handover |
| Acceptance criteria | **A6.1** Every A5 work package has at least one new test that fails on the pre-refactor code. **A6.2** The source-independence matrix (16 legs) and the P3B.2.4 corrective legs still pass unchanged. **A6.3** Sanitizer runs are clean or the remaining failures are documented with owner and cause. **A6.4** The quality baseline table is re-measured and compared against A3 in the same document. **A6.5** Outstanding P3B requirements are re-checked and remain in their true state — the audit closes none of them. **A6.6** `docs/ROADMAP.md` records the audit as complete infrastructure, **not** as a v0.5.7 release. |

## 6. Measurement policy

- Metrics are recorded with the exact command that produced them. A number without a command
  is not a result.
- Baselines live in `docs/CODE_QUALITY_BASELINE.md` (A3) and are re-measured in A5/A6 in the
  same table format so the delta is computable.
- A phase is not "complete" because its documents exist; it is complete when its acceptance
  criteria are individually answered with evidence in the session report.

## 7. Known risks and limitations (as of A3)

1. **No Lizard, no cppcheck.** The Python fallbacks approximate CCN and duplication. If the
   maintainer approves installation (Fedora: `dnf install cppcheck`, `pip install lizard`),
   A3 records both the fallback and the official numbers side by side.
   **A3 status:** still missing, nothing installed. A3 used a libclang AST walk instead of
   the brace scanner, so CCN, depth and parameter counts are now AST-derived
   (`docs/CODE_QUALITY_BASELINE.md` §2.4).
2. **GCC sanitizers do not link on this host** (A1-S1). The clang++ path is the local
   workaround; the container path is the reproducible one.
   **A3 status:** clang++ path executed and clean (186/188 tests, 0 ASan/UBSan/Leak
   reports). The GCC link failure itself is unchanged.
3. **No Doxygen.** Documentation coverage is assessed by manual sampling in A2, not by a
   generated report. **A3 status:** unchanged; A3 measured comment density in the
   oversized test files instead (`tests/MoveFaceTest.cpp`: 3 comment lines in 3,340).
4. **Coverage tooling is raw** (`gcov`/`llvm-cov`, no `gcovr`/`lcov`), so coverage is
   reported as a percentage plus a per-file table rather than HTML.
   **A3 status:** confirmed; `llvm-profdata` + `llvm-cov report` produced the per-file
   table in `docs/CODE_QUALITY_BASELINE.md` §10.
5. **GUI-dependent behaviour is not measurable headlessly.** D3 (mixed-DPI multi-monitor)
   stays open; the audit does not close it.
   **A3 status:** confirmed and quantified — `command-panel-positioning` and
   `command-panel-positioning-hidpi` fail under `xvfb-run` in the pre-existing `build/`
   tree as well as in both audit trees (A3-F007).
6. **`CadViewport.cpp` at 3,437 lines** is the single largest maintainability risk and the
   most expensive A5 package; it is deliberately scheduled last.
   **A3 status:** measured — 994 unique clang-tidy findings, 88.19 % line coverage
   (374 uncovered instrumented lines), 118 member definitions across 22 translation
   units.
7. **Warning-free build is unknown.** With zero `target_compile_options` in the build, the
   true warning count is unmeasured until A3.
   **A3 status:** measured — 172 unique GCC diagnostics (129 tests / 40 `src/` / 3
   `tools/`) and 21 unique clang diagnostics in `src/`, **zero correctness-class**
   (A3-F008).
8. **A3-F007's root cause is unknown, and A4 could not close it.** The focus failure
   reproduces in four environments, but no candidate root cause was confirmed in A4 either:
   the A4 session read the failing assertion and the surrounding environment-sensitive
   assertions in `tests/CommandPanelPositionerTest.cpp`, and recorded an eight-candidate
   discrimination matrix (C1–C8) in `docs/REFACTORING_PLAN.md` §5.2 with a decision rule
   for separating product defect, harness defect and environment limit.
   **A4 status:** open by design. A4 is a planning phase and ran no build or test, so
   A3-F007 stays an open defect of unknown class and D3 stays open. B0 must resolve it
   before any measurement-based claim about a later package is trustworthy.

## 8. Phase A2 record (2026-12-04)

**Branch** `audit/v0.5.7-a2-architecture-analysis`, baseline `develop` @ `b8d7a50`
(PR #89, A1 merge). Deliverable: `docs/ARCHITECTURE_AUDIT.md` (573 lines at delivery, 15
sections plus an appendix, three Mermaid diagrams).

**Layering verdict (A2.1).** The 110 `src/` files partition cleanly: L5 UI shell 17,
L4 command/session 24, L3 document model 3, L2 kernel adapter 17, L1 geometry kernel
49. Assignment is mutually exclusive and total.

**Geometry → UI edges (A2.2).** Zero edges from L1/L2 to UI: no Qt-free kernel file
includes a Qt widget header or names a UI class. The 21 non-zero edges to
`CadViewport.h` all originate in L4 command files, which are themselves
`CadViewport::` method files (`BooleanOperations.cpp:1`, `ConstructionTools.cpp:1`,
`DebugExport.cpp:1`, `DeleteFace.cpp:1`, `EdgeBlendOperations.cpp:1`,
`FaceOperations.cpp:1`, `ModelingErrors.cpp:1`, `MoveFace.cpp:9`,
`ReferencePicking.cpp:5`, `SelectionContext.cpp:2`, `SketchConstructionTools.cpp:1`,
`SketchCurveEditor.cpp:1`, `SketchDrawing.cpp:1`, `SketchEllipseDrawing.cpp:1`,
`SketchExtendTools.cpp:1`, `SketchOverdrawTools.cpp:1`,
`SketchProfileExtrusionTools.cpp:1`, `SketchProfileRevolutionTools.cpp:1`,
`SketchProjectionTools.cpp:1`, `SketchTools.cpp:1`, `SketchTrimTools.cpp:1`).
The audit therefore reframes A2.2's "target is zero": the kernel target is met,
and the coupling that exists is command-layer → hub, recorded as A2-F003.

**Include graph (A2.3).** 207 project-header edges, **acyclic** — zero strongly
connected components of size > 1. No circular dependency exists in `src/`.

**Coupling and length (A2.4).** Both tables are in `docs/ARCHITECTURE_AUDIT.md`
section 2. Highest coupling: `CadViewport.h` (943 lines, in 23, out 13). Most
recompiled: `NativeDocument.cpp` (14 targets), `BRepReconstruction.cpp` (12).

**Findings.** 14 confirmed structural findings (A2-F001…A2-F014), 5 confirmed
strengths (A2-F015…A2-F019), 4 hypotheses (A2-H001…A2-H004), 7 risks (R1…R7),
7 questions carried to A3/A4 (Q1…Q7). A1 items A1-W1, A1-S1, A1-L1, the CSV
field-count defect and the stale `AGENTS.md` HEAD line are carried forward
unchanged.

**Deliverable name deviation.** The session prompt asked for
`docs/ARCHITECTURE_AUDIT.md`; the A2 plan row proposed
`docs/CODE_QUALITY_ARCHITECTURE.md`. The delivered name is used and the plan row
was updated rather than a second file created.

**Compliance.** No `src/`, `tests/` or `CMakeLists.txt` file was modified; no
formatting, refactoring, installation, tolerance, gate, kernel-policy, version or
P3B change; no merge, no force-push, no branch-protection change. No build and no
CTest run was executed in A2 (A2.6), so `build_seconds` and `test_seconds` are
`not measured` in the task-time row.

**Next step.** A3 (static analysis and complexity baseline) on explicit
maintainer approval of the A2 pull request.

## 9. Phase A3 record (2026-12-04)

**Branch** `audit/v0.5.7-a3-static-analysis-baseline`, baseline `develop` @ `24ec77a`
(PR #90, A2 merge). Deliverable: `docs/CODE_QUALITY_BASELINE.md` (19 sections, all
numbers produced by commands executed in the A3 session).

**Headline baseline.** 110 production files / 24,898 physical lines / 22,993 code lines
and 88 test files / 27,343 lines; 2,084 functions (954 production, 1,130 test). Median
production function: 9 lines, CCN 3, depth 2. Breaches of the `docs/CODING_STANDARDS.md`
thresholds: 47 functions > 80 lines, 87 with CCN > 15, 105 with depth > 6, 27 with
> 5 parameters; 3 files > 1,000 lines. Duplication under the approved A1 §4.2 metric:
15 cross-file windows / 348 lines, 94 % of them the `friend struct …Test;` block shared
by `src/CadViewport.h` and `src/MainWindow.h`. Warnings: 172 unique GCC + 21 unique
clang, zero correctness-class. clang-tidy: 11,139 unique findings, 40 checks fired.
clang-format drift: 68,409 lines over 143 of 198 files, zero files reformatted.
Sanitizers: clang++ ASan+UBSan+Leak run over 188 registered tests, 186 passed, **0
sanitizer reports**. Coverage: `src/` line 93.82 %, branch 77.63 %, function 94.92 %.

**Methodology corrections minted in A3** (A3-F001…A3-F006): `clang-tidy --compile-commands-dir`
is rejected (use `-p`); `run-clang-tidy` rejects `--header-filter` (use `xargs -P2`);
`clang-format --dry-run -W` is rejected (drop `-W`); a tidy run without a compilation
database yields artefact findings and must be detected; raw warning and tidy counts are
inflated 5.5× and 2.2× by translation-unit multiplication and must be deduplicated; the
proposed clang-format key `SpaceAroundOperators` does not exist in 23.1.6.

**Reframing of A2-F001.** 21 of the 23 files that include `src/CadViewport.h` are out-of-class
`CadViewport::` member-definition files (232 definitions), not consumers; `src/MainWindow.cpp`
is the only consumer (5 references). The hub is one class split across 22 translation units,
so the A5 remedy is collaborator extraction, not module decoupling. A2-F001 stays open.

**Compliance.** No `src/`, `tests/` or `CMakeLists.txt` file was modified; no formatting,
refactoring, tidy fix, installation, tolerance, certification-gate, kernel-policy, version
or P3B change; no merge, no force-push, no branch-protection change. `git diff --name-only
24ec77a..HEAD | grep -v '^docs/'` is empty. `build/`, `build-audit/`, `build-san/` and
`build-cov/` stay untracked; no analyzer log, `.profraw` file or build artifact was
committed. Untracked private documents were never read or staged, and `stash@{0}` was
untouched.

**Next step.** Superseded by section 10: A4 is delivered. B0 (reliable validation
environment) begins on explicit maintainer approval of the A4 pull request.

## 10. Phase A4 record (2026-12-04)

**Branch** `audit/v0.5.7-a4-prioritisation-plan`, baseline `develop` @ `ce756f4` (PR #91,
A3 merge). Deliverable: `docs/REFACTORING_PLAN.md` (935 lines, 19 sections, one Mermaid
dependency graph). A4 is a planning phase: **no build and no CTest command was executed
in the A4 session**, so every number quoted in the plan is cited from an A3 executed run
and labelled as such.

**A4.1 — consolidated register.** Every carried finding keeps its original ID and gains a
disposition (`P0`, `P1`, `P2`, `P3`, `incr`, `mon`, `acc`, `inv`, `env`) plus evidence,
affected files, correctness risk, maintainability impact, implementation complexity and
required regression coverage. Nothing from A1, A2 or A3 was silently closed or corrected.

**A4.2 — ranking rule.** Risk to geometry semantics descending, then maintainability gain,
with validation reliability promoted above both because it gates the measurement of
everything else. Consequence: A3-F007 is P0 and the `CadViewport` split is P3.

**A4.3 — do-not-touch list.** Recorded as §4.1 of the plan: the 1e-6 / 1e-7 / 1e-8 / 1e-12
tolerances and the `1.e-7`/`1.e-9` constants inside `canonicalizeCylindricalCarriers`, the
certification gates, the OCCT 7.9.3 minimum and pinned reference with `SetSafeInputMode(true)`
and the pinned-edge policy, OCCT and Qt naming, test assertions and PASS counts, the P3B
requirements and D3, and the private `*.odc` documents.

**A4.4 — A1-L1 licensing wording.** Recorded as maintainer decision D9 alongside the stale
`AGENTS.md` HEAD line; the kernel policy itself is untouched.

**A4.5 — work packages.** Eleven packages B0–B10, each with objective, scope, explicit
exclusions, affected modules, dependencies, risk class, acceptance criteria, mandatory
regression tests, rollback and expected benefit. Each is bounded well under 400 production
source lines except B8, which is deliberately decomposed into sub-packages E2 → E4 → E5 →
E3 for that reason.

**Reframing carried into the plan.** A2-F001's "21 command-layer dependencies" is corrected
by A3-F013 and the plan acts on the correction: 21 of 23 includers of `src/CadViewport.h`
are out-of-class definition files, `src/MainWindow.cpp` is the only consumer, so B8 is a
single-class split and any "decouple the command layer" programme is rejected on the
evidence.

**New A4 evidence (read, not inferred).** `BRepReconstruction::finishLocal` at
`src/BRepReconstruction.cpp:206-247` with 10 parameters and 5 call sites
(`src/CylindricalMoveGeometry.cpp:790/:961/:1016`, `src/BRepInvariantExtrusion.cpp:180`,
`src/BRepReconstruction.cpp:640`); `closeCommandSession` at `src/CadViewport.cpp:480`
dereferencing `commandSession_` at `:482`, `:485`, `:488` while all 5 call sites
(`:440`, `:444`, `:450`, `:463`, `:477`) already sit inside an engagement test; 433
textual `commandSession_` references across 22 `src/` files; 34 `friend struct …Test;`
declarations in `src/CadViewport.h:220-253` with the 24 in `src/MainWindow.h` a verified
subset; 80 `connect(` and 99 `addAction`/`setShortcut` inside `MainWindow::MainWindow`
(`src/MainWindow.cpp:31`, 542 lines).

**Decisions reserved for the maintainer** (plan §17): D1 A3-F007 route, D2 sanitizer
environment of authority, D3 clang-format adoption, D4 friend-declaration policy, D5
branch-coverage floor, D6 command-session failure policy, D7 how far the `CadViewport`
split goes, D8 whether `PartStore` lands at all, D9 documentation/licence wording, D10
whether the quality job blocks merges.

**Compliance.** No `src/`, `tests/` or `CMakeLists.txt` file was modified; no formatting,
refactoring, tidy fix, installation, tolerance, certification-gate, kernel-policy, version
or P3B change; no merge, no force-push, no branch-protection change; no B-phase started.
`git diff --name-only ce756f4..HEAD | grep -v '^docs/'` is empty. Untracked private
documents (`blocks.odc`, `revolveFail.odc`) were never read or staged, and `stash@{0}`
was untouched.

**Limitations of the A4 plan** (plan §19): A3-F007's root cause is still unknown; no
build or test was executed in A4; complexity numbers come from one instrument (libclang
AST walk, no Lizard or cppcheck cross-check); coverage numbers are clang-specific and
are not proof of geometric correctness; Windows and macOS are unmeasured; physical
acceptance for B5, B7 and B8 cannot be pre-proven by measurement.

---

## 11. Phase B0 record (2026-12-05)

**Branch** `impl/v0.5.7-b0-validation-environment`, baseline `origin/develop` @ `80a23e0`
(PR #92, A4 merge). The stale local `develop` was not used as a baseline. Deliverables:
`ci/validation.sh` (new host runner), a `ci/local-ci.sh` test-invocation fix, and
documentation. **No `src/`, `tests/` or `CMakeLists.txt` file was touched**: `git diff
--name-only 80a23e0..HEAD` lists only `AGENTS.md`, `CLAUDE.md`, `ci/local-ci.sh`,
`ci/validation.sh`, `docs/LOCAL_CI.md`, `docs/OCCT_KERNEL_POLICY.md` plus the audit,
roadmap and handover documents.

**B0.1 — A3-F007 is resolved as far as the audit plan requires.** The matrix in
`docs/REFACTORING_PLAN.md` §5.2 was executed to completion. Full record below.

**B0.2 — the C1–C8 matrix, with the discriminating variables.**

| # | Candidate | Configuration | Result | Verdict |
|---|---|---|---|---|
| Repro | `DISPLAY=:0` (live KDE/Wayland desktop), `QT_QPA_PLATFORM=xcb`, `build/` binary | `env DISPLAY=:0 QT_QPA_PLATFORM=xcb ./build/OpenDesignerCommandPanelTests` | **2/2 FAIL** at `waitForInitialAnchor`: `panel frame=QRect(1179,485 202x110)` vs `expected top-left QPoint(946,90)`, `exposed=false`, `window state=WindowNoState` | the failure signature B0 could reproduce |
| C1 | No window manager ⇒ `activateWindow()` no-op | dedicated Xvfb, no WM, `QT_QPA_PLATFORM=xcb` | **18/18 PASS** (9 runs × 2 legs) | **Refuted** — opposite polarity: no WM passes, the KDE/Wayland desktop with a WM fails |
| C2 | `Qt::Tool` + `FramelessWindowHint` unfocusable in X11 | same dedicated Xvfb, focus probe (`/tmp/opendesigner-b0/focusprobe.cpp`) | focus lands on iteration 1 | **Refuted** |
| C3 | Focus stolen by another GUI client | dedicated display `:102` plus a competing focused `QLineEdit` client (`/tmp/opendesigner-b0/competitor.cpp`) | **3/3 PASS** | **Refuted as the mechanism** — a focus thief on a dedicated display does not reproduce the failure |
| C4 | 500 ms retry budget too short | focus probe under Xvfb | focus lands at retry iteration 1; the reproducible failure is earlier, at the anchor stage | **Refuted** |
| C5 | Qt platform backend mismatch | `xcb` in both the passing and the failing configuration | outcome unchanged by backend | **Not the discriminator** |
| C6 | DPI / scaling interaction | `-hidpi` leg with `QT_SCALE_FACTOR=2` under Xvfb | **PASS** | **Refuted** |
| C7 | The legs never passed headlessly | GitHub Actions, Xvfb, runs `47404799253` (pre-B0) and `47506424025` (this branch) | **186/186 PASS** | **Refuted** |
| C3′ | Screen geometry (A3's hypothesis) | `1600x1200x24`, `1280x1024x24`, deliberately tiny `400x300x24` | **PASS** in all three | **Refuted** |
| C8 | Product regression bisect | not run | the *same binary* passes on a dedicated display and fails against `DISPLAY=:0` | **Not needed** for the classification |

**Proven root cause.** The harness inherits whatever `DISPLAY` the invoking shell has.
Against a live KDE/Wayland compositor the frameless `Qt::Tool` panel is repositioned by the
compositor and never reported exposed, so `waitForInitialAnchor` fails before focus is ever
consulted. Against a dedicated Xvfb display the same binary passes. Classification per
§5.3: **test-harness defect** (the launch recipe does not pin the display session) compounded
by an **environment-configuration defect** (`xvfb-run` without `-a` always takes `:99`, which
another session's server may already own). `ci/validation.sh` now starts its own Xvfb on the
first display with neither a `/tmp/.X11-unix/XNN` socket nor a `/tmp/.XNN-lock`, exports
`DISPLAY`, `QT_QPA_PLATFORM=xcb` and `LIBGL_ALWAYS_SOFTWARE=1`, and stops it on `EXIT`.

**Not established.** A3's exact message `numeric input did not acquire focus` did **not**
reproduce in any B0 configuration. It stays recorded as an unreproduced signature; the leading
candidate (a display owned by another session) remains a hypothesis.

**B0-F001 — the reference-container test run hung before CTest (resolved).** `ci/local-ci.sh
test` passed `xvfb-run` straight to `podman run`, making it the container's PID 1. Xvfb
signals readiness with `SIGUSR1` to its parent; Podman does not deliver that signal to the
container init process, so `xvfb-run` waits forever and CTest never starts. A/B evidence in
the pinned image: `podman run <image> xvfb-run -a … true` hangs, `podman run <image> bash
-c 'xvfb-run -a … true; echo …'` returns immediately. `bash -c '<one command>'` is **not**
a fix either, because bash exec's the last command of `-c`; the trailing `exit` is load-bearing.
Four stale containers were found in this state, up to 26 hours old, and were stopped.

**B0-F002 — `timeout N podman run` bounds only the client (resolved in B1).** The container keeps
running after the client is killed, which is how the 26-hour leftovers arose and why the
interrupted diagnostic in this session appeared to stall for hours. `ci/validation.sh` now
bounds the run with `OPENDESIGNER_VALIDATION_CONTAINER_TIMEOUT` (default 5400 s) and issues
`podman stop --time=5` on the named container (`OPENDESIGNER_CI_CONTAINER_NAME`) when the
bound is hit. B1 replaced the single named container with task-owned identity:
`ci/container-ownership.sh` derives a unique `opendesigner-<task>-<pid>-<nonce>` name per
task, records the container id in a per-task state file, and `ci/validation.sh` and
`ci/local-ci.sh` install an `EXIT`/`INT`/`TERM` trap that stops and removes **only** ids
recorded in that file. `bash ci/test-container-cleanup.sh` passes **8/8** (normal exit,
command failure, timeout, INT, TERM, concurrent independent sessions, foreign-container
preservation, idempotent cleanup), and a live bounded run of `ci/local-ci.sh image` under
`timeout 280` left no task-owned container running while the pre-existing
`opendesigner-windows-*` and `opendesigner-ci68` containers stayed untouched.

**B0-F003 — A3's "0 sanitizer reports" was under-evidenced (corrected).** A3 ran
`ctest … --output-on-failure` and inspected only the console log. `--output-on-failure`
echoes the output of **failing** tests only, so diagnostics from the 186 passing tests were
never in the file that was grepped. The B0 re-run with the same options and a dedicated
display, read from `build-san/Testing/Temporary/LastTest.log`, gives:

| Instrument | Reports | Where |
|---|---|---|
| AddressSanitizer error (`ERROR: AddressSanitizer:`) | **0** | no use-after-free, no buffer overflow, no container overflow |
| UndefinedBehaviorSanitizer | **93 pairs** (186 lines), 93 distinct tests | all at `/usr/include/opencascade/NCollection_TListNode.hxx:52`, `downcast of misaligned address` + `member access within misaligned address` for `NCollection_TListNode<int>`, reached from `libTKMesh.so.7.9` `BRepMesh_DataStructureOfDelaun::cleanLink` → `NCollection_BaseList::PRemove` → `NCollection_TListNode<int>::delNode`. **No OpenDesigner frame in the stack**: third-party OCCT 7.9.3 behaviour |
| LeakSanitizer | **140 reports** across 140 tests, 1,233,270 bytes total | dominant classes: 48 × `OpenGl_FrameBuffer::OpenGl_FrameBuffer` ← `OpenGl_View::OpenGl_View`; 42 × `TPrsStd_DriverTable::Get()` ← `XCAFApp_Application::XCAFApp_Application()` ← `src/NativeDocument.cpp:390` (`XCAFApp_Application::GetApplication()`); several `QtSharedPointer::ExternalRefCountData::getAndRef(QObject const*)` indirect leaks on signal paths |

The leak classes are process-lifetime singletons and OCCT view objects, not per-operation
growth, so they are **not** evidence of an OpenDesigner leak. They are also not proof of
absence: LeakSanitizer only sees what the run reaches. `ci/validation.sh` now prints the
`LastTest.log` path so a clean console is never mistaken for a clean run.

**B1-F003 — the B0-F003 baseline is now classified at signature level (resolved as a
measurement task).** `python3 tools/quality/quality.py sanitize --log
build-san/Testing/Temporary/LastTest.log` groups every report by sanitizer category,
error type, stack signature and first application frame. The B1 reference run
(`ci/local-ci.sh sanitizer`, 188 legs) gives **1,292 report occurrences → 80 unique stack
signatures → 48 distinct issues**: LeakSanitizer 1,106 occurrences / 78 signatures /
1,235,558 bytes, UBSan 186 occurrences / 2 signatures, AddressSanitizer **0** errors.
The B0 figures reconcile: 93 "pairs" are the 186 UBSan heads, 140 → 141 leak-summary
rows, 1,233,270 → 1,235,558 bytes. Classification by evidence, not by library of origin:
**no cluster has an allocation origin inside `src/` or `tests/`, so B1 confirms zero
OpenDesigner production defects in this run** — while explicitly not claiming absence
outside what the run reached. The clusters are OCCT viewer and frame-buffer objects created
from `CadViewport::initializeViewer()` (one per GUI leg, and growth per
`refreshActivePart()` call), Qt/KF6 object lifetime on signal paths, and the OCCT
process-lifetime `XCAFApp_Application` / `TPrsStd_DriverTable` singleton reached from
`src/NativeDocument.cpp:390` (75 occurrences, 8 bytes each, exactly one per leg). The
accumulation probe distinguishes process-lifetime from growth: `native-document-roundtrip`
leaks 1 block / 8 bytes and 14 of 16 source-independence legs stay constant at 2 blocks /
2,048 bytes, so repeated document open/close does **not** accumulate. The two UBSan
signatures are both at `/usr/include/opencascade/NCollection_TListNode.hxx:52:6`
(`downcast of misaligned address` and `member access within misaligned address` for
`NCollection_TListNode<int>`) reached through `BRepMesh_IncrementalMesh::Perform` and
`BRepMesh_Delaun::deleteTriangle` / `cleanLink`, with **every frame inside
`/lib64/libTKernel.so.7.9` and `/lib64/libTKMesh.so.7.9`** — the host OCCT build, not
`/opt/occt-7.9.3`. They are third-party findings, reported and left visible: **no
suppression was introduced**, and only OpenDesigner translation units are instrumented,
so dependency-level sanitizer coverage is not claimed.

**B0-F004 — sanitizer CPU overhead pushes four legs past their CTest `TIMEOUT` (measurement
artefact, not a product defect).** The B0 sanitizer suite: **184/188 passed, 4 failed**,
`Total Test time (real) = 1951.84 s`, rc=8. The four failures are
`cylindrical-move-geometry`, `cylindrical-open-notch-geometry`,
`cylindrical-independent-features` (120 s limit) and `cylindrical-move-face-boundary`
(180 s limit) — all `***Timeout`, none of them the command-panel legs. Native durations for
the same four: 44.41 s, 67.80 s, 31.88 s, 53.46 s. Measured under sanitizers,
`cylindrical-independent-features` took **64.49 s** (2.02 × native). `ctest --timeout` does
not override a test's `TIMEOUT` property, so the worst leg was timed directly instead:
`timeout 900 build-san/OpenDesignerCylindricalMoveTests` under the same sanitizer options
and a dedicated display exits **rc=0 with "Cylindrical move geometry tests passed" in 202
s** — 4.55 × the native 44.41 s, against a 120 s budget. The leg is correct under
sanitizers; it simply does not fit the budget. B0 changed no `TIMEOUT` property; raising
them for sanitizer runs is a B1 quality-job decision.

**B1-F004 — the sanitizer timeout budget is now explicit and configurable (resolved).**
`CMakeLists.txt` declares the cache variable `OPENDESIGNER_TEST_TIMEOUT_SCALE` (default
`1`, rejected unless it matches `^[1-9][0-9]*$`) and multiplies **all 161** registered
`TIMEOUT` properties by it; `ci/validation.sh` and `ci/local-ci.sh` configure the
sanitizer tree with `=5`, justified by the measured 4.55 × overhead. Normal native and
CI budgets stay at their registered values, no budget is unlimited, and no `add_test(`
was added, so the registered test-name counts in `AGENTS.md` stay accurate. Re-run of the
full sanitizer suite on the Fedora host under the scaled budgets: **188 legs, 187 passed,
1 failed, `Total Test time (real) = 2887.52 s`** — the four previously timed-out
cylindrical legs now pass, and the single failure is
`command-panel-cross-screen`, which is gated out of the CI image and needs a
multi-display setup (see the B1 validation table), not a sanitizer regression.

**B0-F005 — product-side observation, closed for the tested desktop configuration (2026-12-05).**
On the Fedora KDE/Wayland desktop the command panel is placed at the wrong position and is
never reported exposed **to the automated harness**: `panel frame=QRect(1179,485 202x110)`
against `expected top-left QPoint(946,90)`, `exposed=false`, `window state=WindowNoState`.
That signature is **preserved as diagnostic evidence** — it is the reason `ci/validation.sh`
pins its own display — and is not deleted or rewritten by this closure. The maintainer's
physical round on the same desktop (2026-12-05, §11 B0.5 below) observed no such behaviour:
the panel was positioned correctly at 100 % and 200 % scaling, resized and maximised
correctly, and all focus/interaction checks passed with no observations or deviations. The
outstanding requirement B0 recorded — maintainer physical acceptance — is therefore **closed
for that tested configuration**. No production code was changed, and the harness-versus-live
compositor difference is not claimed to be a product defect either way.

**B0.3 — validation results actually executed in B0.**

| Environment | Command | Result |
|---|---|---|
| Native Fedora 45 host | `ci/validation.sh native` | **188/188 passed, 0 failed**, 1534.56 s (`/tmp/opendesigner-b0/native-full.log`) |
| Native GUI legs, repeated | `ci/validation.sh gui` ×10 | **10/10 both legs passed**, dedicated display `:100` |
| Reference container, Qt 6.4.2 / OCCT 7.9.3 | `ci/local-ci.sh test` (fixed PID-1 form) | **186/186 passed, 0 failed**, 1185.52 s, rc=0 (`/tmp/opendesigner-b0/container-full3.log`) |
| Clang sanitizer build, `RelWithDebInfo`, `-fsanitize=address,undefined` | `ci/validation.sh sanitizer` | **184/188 passed, 4 Timeout** (B0-F004), 1951.84 s, rc=8; report counts in B0-F003 |
| GitHub Actions, this branch | push of `a6c2126` (PR #93) | **186/186 passed, 0 failed**, `Total Test time (real) = 1718.26 s`, run `47506424025`, job `145631617978`: zero `***Timeout`/`***Failed` lines, `command-panel-positioning` 1.41 s and `command-panel-positioning-hidpi` 1.52 s, kernel line `Open CASCADE Technology 7.9.3 (minimum 7.9.3, reference 7.9.3) from /opt/occt-7.9.3`. The pre-B0 baseline run `47404799253` was also 186/186 |
| GitHub Actions, PR #93 head `084f45a` | `gh run view 47510774123 --log`, read 2026-12-05 | run `47510774123`, job `145645289614`, **completed with success** (31m49s wall): 186 `Passed` lines, zero `***Timeout`/`***Failed`, `100% tests passed, 0 tests failed out of 186`, `Total Test time (real) = 1359.93 s`, `command-panel-positioning` 1.43 s and `command-panel-positioning-hidpi` 1.50 s, kernel line `Open CASCADE Technology 7.9.3 (minimum 7.9.3, reference 7.9.3) from /opt/occt-7.9.3`. The three earlier documentation-only runs on this branch (`47506424025`, `47506957863`, `47510491983`) also concluded success |
| GitHub Actions, PR #93 head `4ce70a7` | `gh run view 47540332998 --log`, read 2026-12-05 | run `47540332998`, job `145736940583`, **completed with success** (29m48s wall): 186 `Passed` lines, zero `***Timeout`/`***Failed`, `100% tests passed, 0 tests failed out of 186`, `Total Test time (real) = 1263.15 s`, `command-panel-positioning` 1.41 s and `command-panel-positioning-hidpi` 1.47 s, kernel line `Open CASCADE Technology 7.9.3 (minimum 7.9.3, reference 7.9.3) from /opt/occt-7.9.3`. This run covers the acceptance-record commit itself |
| Fedora GCC sanitizers | `-DCMAKE_CXX_FLAGS=-fsanitize=address` under GCC 16.2.1 | **not repaired**: `/usr/bin/ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`. No host package installed, no system-library symlink created (A1-S1 stays a documented host limitation with two supported routes) |

**B0.4 — maintainer decisions D1–D10.** Recorded in `docs/REFACTORING_PLAN.md` and
`docs/ROADMAP.md`: D1 investigate A3-F007 rather than assume environment (done, root cause
proven); D2 Clang sanitizers locally plus the pinned container as the CI authority (both
exercised); D3 no repository-wide clang-format rewrite; D4 keep friend-test declarations;
D5 branch coverage informational at 85% target; D6 diagnostic logging and safe refusal for
invalid command sessions, no new exception type; D7 CadViewport extraction approved in
principle, stop after E4; D8 PartStore deferred; D9 stale `AGENTS.md` state and OCCT licence
wording corrected (LGPL 2.1 with the Open CASCADE exception, verified against
`LICENSE_LGPL_21.txt` and `dox/license.md` in the pinned 7.9.3 archive); D10 proportional
quality-control strategy approved, not activated during B0.

**B0.5 — maintainer physical acceptance (2026-12-05, PR #93 @ `084f45a`).** The maintainer
ran the ten manual checks on the Fedora KDE/Wayland desktop. **10/10 PASS, no observations,
no deviations.**

| Group | # | Check | Result |
|---|---|---|---|
| Command-panel positioning | B0.01 | Initial command-panel positioning | **PASS** |
| Command-panel positioning | B0.02 | Window resizing | **PASS** |
| Command-panel positioning | B0.03 | Window maximization | **PASS** |
| Focus and interaction | B0.04 | Automatic numeric input focus | **PASS** |
| Focus and interaction | B0.05 | Direct numeric input | **PASS** |
| Focus and interaction | B0.06 | Enter confirms the operation | **PASS** |
| Focus and interaction | B0.07 | Escape cancels the operation | **PASS** |
| Focus and interaction | B0.08 | Repeated command execution | **PASS** |
| HiDPI | B0.09 | 100% scaling | **PASS** |
| HiDPI | B0.10 | 200% scaling | **PASS** |

These are maintainer-reported results from the physical round; nothing in this table was
re-executed by the agent. Combined with the executed validation already on record — native
Fedora **188/188**, reference container **186/186**, repeated command-panel legs **20/20**,
GitHub Actions run `47510774123` **SUCCESS** — package B0 is **accepted for delivery**. PR
#93 stays open and unmerged; the maintainer merges it.

**Carry-forward register for B1 (not closed by B0).** B0-F002 container termination and
cleanup is mitigated, not eliminated: `timeout N podman run` bounds the client only, so
`ci/validation.sh` must keep stopping the named container explicitly. B0-F003 leaves the
sanitizer baseline unclassified at source level: **93 UBSan report pairs** and **140
LeakSanitizer reports** were read from `LastTest.log` and classified from stack evidence
only. B0-F004 leaves four sanitizer legs (`cylindrical-move-geometry`,
`cylindrical-open-notch-geometry`, `cylindrical-independent-features`,
`cylindrical-move-face-boundary`) exceeding their registered CTest `TIMEOUT`. The Fedora
GCC sanitizer link failure (`ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`) is unrepaired,
so the authoritative reference-container sanitizer validation has **not** been run: the
Clang-on-Fedora figures are the only sanitizer evidence on record. **Do not read the 93 +
140 occurrences as 233 unique defects or 233 unique signatures** — that figure is a sum of
report groups, deduplicated by neither stack nor test, and no suppression list was or may
be introduced indiscriminately. **Full sanitizer acceptance is not claimed.** B1 must deduplicate
and classify these reports, decide the sanitizer `TIMEOUT` budget or scope, and settle the
container-termination policy before gating on any of it.

**Closed by B1, with evidence.** All three carry-forward items are resolved as measurement
and infrastructure work, recorded in the B1 section at the end of this document: B0-F002 by
task-owned container identity plus trap-based cleanup (`bash ci/test-container-cleanup.sh`
**8/8**), B0-F003 by signature-level classification (**1,292 occurrences → 80 signatures →
48 issues**, no suppression introduced, no OpenDesigner allocation origin found), B0-F004 by
the `OPENDESIGNER_TEST_TIMEOUT_SCALE` policy (**188 legs, 187 passed** under the scaled
budgets). The Fedora GCC sanitizer link failure stays a documented unsupported host route;
the reference-container sanitizer run is part of the B1 validation set at the end of this
document. The
remaining open items are listed there, not here.

**Compliance.** No production source, test body, CMake behaviour, tolerance, certification
gate, kernel policy, version or P3B change; no formatting or automated tidy fix; no
installation; no merge, no force-push, no branch-protection change; no B1 work. Untracked
private documents (`blocks.odc`, `revolveFail.odc`) were never read or staged, and
`stash@{0}` is untouched. Large analyzer dumps (`/tmp/opendesigner-b0/sanitizer-full.log`,
5 MB) stay outside the repository.

**Limitations.** Windows and macOS remain unmeasured. The host and the reference container
differ in toolchain (host: Fedora 45, GCC 16.2.1, Clang 23.1.6, CMake 4.3.0, Qt 6.11.2;
container: Ubuntu 24.04, Qt 6.4.2, OCCT 7.9.3 at `/opt/occt-7.9.3`), which is why the
container, not the host, is the authoritative reference. Sanitizer leak and UB findings are
classified from stack evidence, not from a source-level audit of OCCT. Physical KDE/Wayland
acceptance of the command panel (B0-F005) was **completed 2026-12-05 for the tested desktop
configuration** (10/10 PASS, §11 B0.5); mixed-DPI multi-monitor (D3), Windows and macOS stay
unvalidated, and the sanitizer carry-forward items above stay open.

## 15. Package B1 findings

**B1-F005 — the analyzer version is part of the measurement (resolved as policy).**
Identical source measured with two clang releases gives different complexity
numbers. `SketchProfileValidator::validate` in `src/SketchProfileValidation.cpp`
measures cyclomatic **67** with clang 23.1.6 (Fedora 45 host) and **127** with clang
18.1.3 (pinned Ubuntu 24.04 reference container) at identical `physical_lines` and
`start_line`. The decision-node breakdown shows why: 36 `IF_STMT` + 22 `FOR_STMT`
+ 4 `CONDITIONAL_OPERATOR` + 2 `CATCH` + 1 `DO` + 1 `WHILE` = 66 on the host, against
79 + 29 + 6 `CXX_FOR_RANGE_STMT` + 8 + 2 + 1 + 1 = 126 in the container, over 5,343
AST nodes instead of 1,666. Every extra node has a distinct `(kind, line, column)`
inside the measured file, so the engine is not double counting: the older binding
represents more of the statement tree explicitly (range-for becomes an explicit
counter loop, more sub-expressions become statements). Corpus-wide effect: functions
2,158 vs 2,045, classes 267 vs 218, `ccn>15` production 85 vs 127, max nesting 9 vs
11, clang-tidy findings 9,498 vs 3,559 with 309 vs 243 enabled checks.

Resolution: the committed baseline is environment-tagged and the host measurement
is authoritative for analyzer-dependent numbers (see
`docs/quality-baseline/README.md`); `gate._version_mismatch` compares the recorded
`tool_versions` before any comparison and downgrades complexity deltas and new
correctness-class static findings to `version_sensitive` information when they
differ, while architecture cycles, upward include edges, boundary findings,
protected-path hashes and corpus counts stay mandatory because they have no
analyzer dependency. The libclang binding is recorded as a
`cursor-kinds=<n>` fingerprint (290 host, 209 container) because the module
exposes no `__version__`. Self-test leg
`toolchain mismatch downgrades cross-version findings` proves both directions.

**B1-F006 — the reference container cannot measure the whole corpus (header half closed
in B3-Q4.3; dependency-policy half open; made visible in B1.1).** 22 corpus files produce
neither a function nor a class record in the container while the Fedora host measures
records for all of them: the 18
`tests/experimental/Section*.{cpp,h}` files, which have no compile-database entry there
because the group is gated out of the CI image for Boost.Multiprecision header reasons
(a dependency-policy decision outside B1), plus `src/MainWindow.h`,
`src/NativeDocument.h`, `src/SketchProjectionPanel.h` and
`tests/MainWindowTestHelpers.h`, which are parsed with the include flags of one chosen
production translation unit and fail to resolve the Qt headers under the container's
Qt 6.4.2 layout. 15 of the 22 hold exactly 113 functions, which is the whole
function-count delta between the two toolchains (2,158 host, 2,045 container); the other
7 contribute class records only. clang-tidy reports `failed_files=23` there against
`failed_files=1` on the host (the host's single failure is
`tests/experimental/BoxShadowObservation.cpp`, gated off by
`OPENDESIGNER_ENABLE_BOX_SHADOW`). The parse failure is silent in `index.parse`, so
nothing in the engine raised.

B1.1 makes the hole impossible to read as a clean measurement: `metrics.measure_corpus`
now returns `unmeasured_files` (corpus files with no record and no error), `quality.py
measure|check|module` prints them, the committed baseline carries them, and the gate
reports `unmeasured corpus files: 31 (carried from the baseline: 31)` in the reference
container against `9` on the host. Self-test leg
`zero-record corpus file is reported` proves both the new-file and the carried case.
The underlying cause stays open for the experimental group's dependency policy. The
header reference-flag selection was implemented in B3-Q4 (`docs/B3_Q4_METRICS_COVERAGE.md`):
each header is parsed with the flags of a translation unit that actually includes
it, the chosen context is reported per header under `header_contexts`, and a header
that defines nothing is classified `declaration_only_files` rather than counted as
a hole, with `parse_diagnostics` carrying the libclang evidence behind every
remaining zero-record file. Host-verified: `unmeasured_files` 9 -> 0 with every
metric identical, so no baseline value moved. **B3-Q4.3 closed the header half by
running the full container quality route** (`docs/B3_Q4_METRICS_COVERAGE.md`): with
`OPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=ON` the route resolves **69/69 header contexts**,
reports `unmeasured_files []`, 9 `declaration_only_files` and 1 `parse_diagnostic`, and
exits 0 against the unchanged committed baseline; a `REQUIRE_QUALITY_CONTEXTS=OFF`
configure in the base image still reports 18 unmeasured files and 2 parse diagnostics,
which is the dependency-policy half staying open. The stale 31 `unmeasured_files` in
`docs/quality-baseline/metrics.json` are informational carry-over only - `gate.py`
compares that list, `duplicate_blocks`, corpus counts and complexity breaches, and
never the new keys - so no baseline migration is required for B3-Q4; a refresh is a
separate authorized action. The one container parse diagnostic that is not a coverage
gap, `tests/CommandPanelCrossScreenTest.cpp: 'QApplication' file not found`, is a
compile-configuration artifact: the leg is gated on Qt >= 6.11, the pinned image has
Qt 6.4.2, so the file has no compile-database entry and is parsed with the fallback
reference context; its records are intact and it is already baselined as one of the
13 `failed_files`.
Consequence: the container is authoritative for **build and regression acceptance**
(pinned OCCT 7.9.3, Ubuntu reference toolchain) and, since B1.1, for the **committed
quality baseline**; the host stays a cross-check and the more complete local measurement.

**B1-F007 — `ci/Containerfile` needed `git` for the quality stage (resolved).**
Without it, 11 of 17 self-test legs failed with `FileNotFoundError: 'git'`, because
the corpus is defined by `git ls-files` and the self-tests build scratch git
repositories. The analyzer layer now installs `git`; the image rebuilt with the
cached OCCT layer reused (new image id `7e221d3ce18a`).

**Container quality stage, measured.** `bash ci/local-ci.sh quality` completed with
`QUALITY_EXIT=0` and left no task-owned container behind (`podman ps` empty afterwards,
foreign `opendesigner-*` containers preserved), which re-validates B0-F002 in the
quality path. Container numbers recorded as cross-check: clang-tidy
`files_analysed=148, findings=3559, unique_signatures=759, by_tier {I: 2647, M: 902,
unclassified: 10}, failed_files=23`; clang-format
`files=216, corpus_lines=53415, deviating_files=215, deviating_lines=37144`.

**B1-F008 — the file-level code-line counter counted comment-only lines (resolved
inside B1).** `metrics.line_counts()` used `line.strip()` only, so the corpus
"code lines" figure included blank-comment and banner lines: production came out at
24,603 against A3's 22,993 for an identical 24,898 physical lines. The counter now
reuses `_code_lines()`, the same comment-stripping rule the function-span metric
already used, and production code lines reproduce A3's 22,993 exactly. Found by
comparing the B1 baseline against the A3 figures rather than by inspection: a
metric that disagrees with the previous measurement of the same corpus is a
defect in the measurement until proven otherwise. `metrics.json` was regenerated
(78 s) and the committed baseline carries the corrected figures.

**B1-F009 — a raw `ctest` run on the developer's desktop is not a valid native
result (documented, not a code defect).** Running `ctest -j2` directly in `build/`
finished in 1,414.79 s with 173/188 passing and 15 failures, all GUI legs
(`command-panel-positioning`, `delete-part-sessions`, `profile-revolution-sessions`,
`profile-extrusion-sessions`, `sketch-ellipse-drawing`, `sketch-projection-sessions`,
`command-panel-sessions`, the HiDPI `viewport-pixel-scaling-*` legs and their HiDPI
pairs). `build/Testing/Temporary/LastTest.log` shows the cause directly:
`anchor timeout: ... expected frame top-left=QPoint(978,143) ... platform="xcb"
dpr=2` - the compositor of the live desktop session repositions windows, exactly
the case `ci/validation.sh` documents at the top of the file. The authoritative
native result therefore comes from `ci/validation.sh native`, which starts its own
Xvfb on a verified-free display; the raw run is recorded here so a future session
does not mistake those 15 failures for regressions.

**B1-F010 — clang 18.1.3 rejects valid code in this project; the reference-container
sanitizer route uses g++ (route decision, upstream defect open).**
The container sanitizer route configured cleanly and then failed at
`src/CadViewport.cpp:305` (`commandSession_.emplace();`) with
`candidate template ignored: requirement 'is_constructible_v<CadViewport::CommandSession>'
was not satisfied [with _Args = <>]`. Three facts establish that this is a toolchain
defect and not an OpenDesigner defect:

1. It is not a sanitizer effect: the identical command line without
   `-fsanitize=address,undefined` fails the same way, and the native container
   build with `g++ 13.3.0` compiles the same translation unit.
2. It is not project-specific. This reproduces on 12 lines with no project code:

   ```cpp
   #include <optional>
   class Widget {
   public:
       void go();
   private:
       struct Inner { int x = 0; };
       std::optional<Inner> holder_;
   };
   void Widget::go() { holder_.emplace(); }
   ```

3. The library contradicts itself on the same type in the same scope:
   `std::is_default_constructible_v<Inner>` is **true**, the `__is_constructible`
   builtin is **true**, `Inner direct;` compiles, and `holder_.emplace(Inner{})`
   compiles - but `std::is_constructible_v<Inner>` is **false**. libstdc++ 13
   implements both traits through the same `__is_constructible_impl`, and the
   standard requires `is_constructible<T>::value == is_default_constructible<T>::value`,
   so the false answer is the defect. GCC 13, which owns those headers, evaluates
   both as true.

The trigger conditions were isolated by varying one property at a time: a
**default member initializer** is required (`struct Inner { int x; };` compiles),
the `std::optional<T>` must be a **data member of the enclosing class** (a local
`std::optional<Widget::Inner>` in the same member function compiles), the nested
class may be **public or private** (access is irrelevant), and the failure is
independent of `-std=c++17/20/23` and of `-fsanitize`. Ubuntu 24.04's apt provides
only clang 18 (`apt-cache search '^clang'` lists `clang`, `clang-18`, `clang-format`,
`clang-tidy`), so no apt-pinned clang avoids it, and adding an LLVM package
repository would break the reference dependency policy in `AGENTS.md`.

Decision: the sanitizer driver is selectable
(`OPENDESIGNER_CI_SANITIZER_CC`, default `g++`) in `ci/local-ci.sh`, and
`.github/workflows/sanitizer.yml` configures with `-DCMAKE_CXX_COMPILER=g++`. The
clang side of the sanitizer evidence stays with the Fedora host route
(`ci/validation.sh sanitizer`), whose clang compiles this project cleanly. No
production source was changed to satisfy the defect: a one-line
`emplace(CommandSession{})` workaround would have touched the command-session code
that package B2 owns, for the benefit of one broken compiler.

**B1-F011 - the quality engine's worker pool can recurse into itself (resolved,
with bounded failure handling).**
The temporary analysis script used to split the function-count measurement ran for
9 h 39 min and its log `/tmp/split-fn.out` grew to 1.5 GB. The cause was not in
the engine but in the caller: it called `metrics.measure_corpus(..., workers=2)`
at module level with no `if __name__ == "__main__":` guard. Python 3.15.2 selects
`forkserver` as the default start method (`multiprocessing.get_start_method()`),
so the forkserver child re-imports the main module, which starts another pool,
which starts another child. `/tmp/split-fn-error.log` shows the recursion
directly - `spawn._fixup_main_from_path` -> `measure_corpus` -> `Pool` ->
`_repopulate_pool` -> `RuntimeError: An attempt has been made to start a new
process before the current process has finished its bootstrapping phase` -
followed by `resource_tracker: 6 leaked semaphore objects`. The permanent engine
was then audited for the same shape: `tools/quality/quality.py` has a `__main__`
guard, and `compiler_warnings.py` and `tidy.py` use
`concurrent.futures.ThreadPoolExecutor`, which has no re-import hazard; only
`metrics.py` used `multiprocessing.Pool`.

Three bounds now make a broken pool fail fast instead of hanging (B1 section 15
requirement that a failed analyzer cannot silently succeed, and the recovery
instruction that failed workers must not cause replacement loops or unbounded
logs):

1. `_assert_safe_worker_entrypoint()` refuses to start workers when the entry
   point cannot be re-imported. Two signals are needed: the spawn path replaces
   `sys.modules["__main__"]` with a module named `__mp_main__`, while the forkserver
   path only runs the module body under that name, so the call stack is also
   walked for a frame whose `__name__` is `__mp_main__`.
2. A pool must deliver one no-op probe task within 30 s before the corpus is
   dispatched, so a start-method or entry-point defect is discovered before
   216 files are queued.
3. At most two pools are created, a pool is retried only for
   `multiprocessing.pool.TimeoutError`, `OSError` or `EOFError`, and each
   individual result waits `--worker-timeout` seconds (default 600). Anything
   unfinished when a pool is retired is measured in the parent, so every corpus
   file is still covered exactly once and the output stays deterministic.
   While a pool runs, the process' standard error is redirected to
   `/tmp/od-quality-workers-<pid>-<n>.log`, deleted afterwards, with a 1 KB
   excerpt in the report - so a child that dies repeatedly cannot grow the
   caller's log. Failures land in a `worker_failures` key in the JSON report and
   in a `WORKER FAILURES` line of the summary; they are never swallowed.

Measured with `python3 tools/quality/quality.py selftest`: 24 legs, 24 passed,
0 failed (67.2 s on this host). The four worker-pool legs are the unguarded entry
point, parallel-equals-serial (`functions=3 identical=True stable=True address_free=True
worker_failures=0`), worker-failure fallback (`covered=3 failures=1 reported=['src/Bad.cpp']`)
and worker-stderr-log removal (`leftover_logs=0 clean_failures=0 failure_recorded=True`,
see B1-F013).
The guard leg is itself the reliability evidence: 60.1 s wall clock (two 30 s
probe timeouts), 70 bytes of output, and the corpus still measured serially
(`measured __main__ 1 2`) - bounded time, bounded log, no recursion.

Interruption modes that are not handled automatically: a `KeyboardInterrupt`
during a pool run is not caught by the `except Exception` handler, so the run
aborts rather than falling back. The `finally` block still restores standard
error and calls `pool.terminate()` plus `pool.join()`, so no worker process
survives an interrupted run; the caller simply has no report. A `SIGKILL` of the
quality process itself leaves the pool's children to be reaped by the operating
system - the engine cannot intercept it.

**B1-F012 - function identities embedded a memory address (resolved).**
The A3 methodology, inherited by the B1 engine, built the function signature as
`str(node.type.get_canonical().pretty_printed or "")`. In the installed libclang
Python bindings `Type.pretty_printed` is a *method* that requires a policy
argument, so the expression stringified the bound method object:
`<bound method Type.pretty_printed of <clang.cindex.Type object at 0x7f...>>`.
The signature therefore contained a heap address, which means (a) identities
changed between runs, breaking the incremental comparison and the rename mapping,
and (b) functions measured in different worker processes could receive identical
identities - measured with `workers=3`, three distinct functions collapsed onto
one identity. The mirror-image defect is equally bad: reading an attribute that
does not exist returns nothing, and after the first correction all 113 identities
in `docs/quality-baseline/metrics.json` hashed the empty string
(`da39a3ee5e6b` = `sha1("")[:12]`), i.e. every function of a file shared one
identity.

The installed bindings expose the type as `Type.spelling`
(`bool (const int &, bool, Integration, Result &, int &, InputValidity)` for
`measure` in `src/BRepMeasurement.cpp`), while older generations expose
`Type.name` and a `pretty_printed` property. `_pretty_signature` now tries
`spelling`, then `name`, then `pretty_printed` as property or method, and takes
the first non-empty string. The self-test leg `function identities are stable
and distinct` measures three overloads serially and with two workers and asserts
that the identities are distinct, identical between the two runs, and contain
neither `0x` nor the empty-signature hash. Consequence for the baseline: the
identity strings in `docs/quality-baseline/metrics.json` are not comparable to
the A3 identity strings by construction, and are stable from B1 onwards.

**B1-F013 - the bounded worker stderr log survived the run (resolved).**
The cleanup of `/tmp/od-quality-workers-<pid>-<n>.log` sat after the retry decision
rather than in a `finally` block, so the path that breaks out of the pool loop - a
non-retryable worker failure such as the simulated `MemoryError` - skipped it. Measured
consequence: ten zero-byte `od-quality-workers-*.log` files left in `/tmp` after a
self-test run. The consequence is bounded per run, but it is exactly the class of
unbounded temporary-file growth that B1-F011 produced at 1.5 GB, and it would have
accumulated across CI runs. The `os.unlink` now runs in a `finally` around the
failure bookkeeping, so it executes on clean completion, on the retry path, on the
non-retryable break and on an interruption. The self-test leg `worker stderr logs
are removed after the run` points `tempfile.gettempdir` at a scratch directory,
runs one clean pool and one pool that dies with `MemoryError`, and asserts zero
leftover `od-quality-workers-*` files while still recording the failure
(`leftover_logs=0 clean_failures=0 failure_recorded=True`). A real
`check --changed-from origin/develop` run afterwards also leaves none.

**B1-F014 - the task-time log could not be parsed past its last row (resolved by a
one-character repair).** `docs/LOCAL_AI_TASK_TIMES.csv` row 38, the B0 physical-acceptance
row committed in package B0, ends its `notes` field without the closing double quote.
While that row was the last line of the file the defect was invisible, but appending the
B1 row made a strict CSV parser merge the two rows: `csv.reader` returned 38 rows with
the newest record reporting 20 fields instead of 10. Repair applied: the missing closing
quote was added at the end of that row, changing no recorded character of the historical
entry. This is a deliberate, stated exception to the file's append-only rule - the
alternative was a machine-readable log whose newest row could not be read. The separate
pre-existing defect on line 24 (34 fields, unquoted commas in an older row) is **not**
touched, as recorded when it was first found. After the repair the file parses to 39
rows with line 24 the only malformed entry.

**B1-F015 - both new workflow files were rejected by the workflow-file schema (resolved
in CI, pending the confirming run).** The first push of the B1 branch produced two runs,
`47632356074` for `.github/workflows/quality.yml` and `47632357171` for
`.github/workflows/sanitizer.yml`, each 0 s, conclusion `failure`,
**zero jobs**, run name falling back to the file path, and `gh run view` reporting
"This run likely failed because of a workflow file issue." A run with no jobs is the
signature of a schema rejection rather than a step failure, and it also explains the
impossible trigger: `quality.yml` declares `push: branches: [develop]` and
`sanitizer.yml` declares no push trigger at all, yet both fired on a push to the feature
branch. Both files carried `timeout-minutes` at the workflow root, which is a **job**
property; `sanitizer.yml` additionally carried an unquoted integer in workflow-level
`env` (`OPENDESIGNER_TEST_TIMEOUT_SCALE: 5`), where the schema expects strings. Fix:
`timeout-minutes` moved under `jobs.quality` (90) and `jobs.sanitizer` (240), and the
scale quoted as `'5'`. `PyYAML` accepted the files before the fix, which is why the
defect survived local review: the project has no workflow-schema check, and the
self-tests cover the Python engine only. The confirming CI run is recorded in
`docs/LOCAL_AI_HANDOVER.md` section 13 once it completes. A workflow-schema validation
leg for `tools/quality/selftest.py` is the recommended follow-up so this class of
failure cannot recur silently.

**B1-F016 - a self-test leg encoded host-specific multiprocessing behaviour (resolved).**
The B1-F011 leg asserted that an unguarded worker-spawning script records at least one
worker failure. That holds on the Fedora host, where Python 3.15 defaults to `forkserver`
and the child re-imports the entry point, but not on the reference CI image, where Python
3.12 defaults to `fork`, the child does not re-import it and the pool simply works: the
CI run `47633249129` reported `measured __main__ 1 0` and the leg failed with
`23 passed, 1 failed`. The engine behaved correctly on both platforms; the assertion was
the defect. The leg is now start-method aware (`expected_min=1` for `spawn`/`forkserver`,
`0` for `fork`) and prints `start_method`, `worker_failures` and `expected_min` so the
platform difference is visible in the report rather than hidden. Re-measured on the host:
24 legs, 24 passed, 0 failed, 67.7 s wall clock, with the leg itself taking 60.1 s because
the engine probes and then retries one bounded pool before falling back to serial
measurement. The lesson recorded for the quality programme: a self-test that encodes a
platform default is a portability trap, and CI is the only place that class of trap is
caught.

**B1-F017 - the CI changed-file gates analysed nothing and exited 0 (resolved).**
The quality run `47634726958` that reported SUCCESS is where this was found: all
three changed-file steps printed `merge base: b9790da…` followed by
`fatal: bad object b9790da94b6cfab0af6256fa7fc64005226bb43a`, then
`no source or test files changed: … not applicable`, and exited 0. `actions/checkout@v4`
defaults to `fetch-depth: 1`, so the develop merge base is not in the clone and the
diff fails; the empty list was then indistinguishable from a documentation-only change.
The mandatory warning, clang-tidy and formatting gates therefore verified nothing on
the run that was being used as evidence, and the `quality-reports` artifact contained
one file for the same reason. This is the exact anti-pattern the package was asked to
prevent: a failed analyzer producing a successful empty report. Fixed in three parts:
the checkout step now uses `fetch-depth: 0`; a single `Resolve the changed-file list`
step checks the base object with `git cat-file -e`, computes `git merge-base HEAD
<base_sha>` instead of trusting the API tip (which moves while a PR is open), writes
`/tmp/quality-changed-files.txt` and fails with an actionable message if the base is
absent; the three gates read that file and exit 1 when it is missing, while an empty
list remains a legitimate `not applicable`. The artifact step now uses
`if-no-files-found: error`. Two self-test legs encode the shapes: `CI workflow
structure is valid` inspects the real `.github/workflows` directory and
`workflow guard fires on the shapes it catches` proves the guard fires on a synthetic
workflow with a root-level `timeout-minutes` and a merge-base diff without
`fetch-depth: 0`. The guard is text-level, not a schema validator: PyYAML is not a
dependency of this toolchain and it accepted the invalid root-level key of B1-F015
without complaint. Recording note: the first version of the guard used
`Path(__file__).resolve().parents[1]`, which pointed at `tools/` and reported
`workflows=0 problems=none` - a leg inspecting nothing, passing. The leg now fails
explicitly when the workflow directory is empty, because that is the same defect one
level down. A second recording note: the guard's first fetch-depth test was a substring
search, and the resolve step's own error message contains the text `fetch-depth: 0`, so
the guard passed with the key absent. It now matches a YAML key line
(`line.strip().startswith("fetch-depth: 0")`), and both shapes were verified to fire by
deleting the key and prepending a root-level `timeout-minutes` to the real file, running
the leg, and restoring the file.

**B1-F018 - a clang-tidy baseline signature was corpus-dependent, so a scoped run
reported historical findings as new (resolved).** B1-F017 was fixed by making the CI
gates run the real engine over the changed files, and that exposed the next layer: the
gate reported `0 mandatory, 1 new findings against tidy.json` for a pair of files that
had not changed at all. The documented rule in `docs/quality-baseline/README.md` already
said a clang-tidy row is a `(file, check)` signature "with the message set carried as a
16-hex-digit digest", but `tidy.py` had folded that digest into the identity key as
`file:check:message-digest`, where the digest hashed the sorted set of diagnostic
messages recorded for that file and check. The implementation therefore contradicted
its own determinism rule. `src/CadViewport.h :
readability-inconsistent-declaration-parameter-name` carried `count=12` and digest
`1b91e5602d3a4c34` in the full-corpus baseline; the same file and check in a run scoped
to two translation units produced `count=10` and digest `eafafa3e7866edb4`, because
which messages appear depends on which translation units are analysed. The identity was
therefore not stable under the corpus, which is exactly the property the baseline
management requires: a mandatory-tier signature with the same shape would have blocked
a legitimate B2 change to a file that merely contains an old finding. Fix: the identity
is now `file:check`, the message set is carried separately in a `message_digests` field,
and `gate.py` compares those sets - a scoped run whose messages are a subset of the
baseline's is historical, a baseline row without the key is treated permissively, and a
genuinely new message at an otherwise known signature is still reported. Two self-test
legs encode both directions: `t_scoped_signature_subset_is_historical` (full corpus
reports the signature, scoped run reports a subset, gate exits 0) and
`t_new_message_at_known_signature` (the subset test must not swallow a new message at
the same file and check). Measured after the change: the scoped gate over `src/CadViewport.cpp`
and `src/MoveFace.cpp` went from `0 mandatory, 1 new findings against tidy.json` to
`0 mandatory, 0 new findings` (42.91 s, 2 files, 378 findings, 41 signatures, tiers I
282 / M 96), and the warnings gate over the same list reports `0 mandatory, 0 new
findings` (7.11 s). That header row is now `src/CadViewport.h:readability-inconsistent-declaration-parameter-name`
with `count=10` and 10 message digests, a subset of the baseline's 12, so it is
classified historical rather than new. The committed `docs/quality-baseline/tidy.json`
was regenerated with the new identity in the same package - 148 files, 9,498 findings,
1,367 signatures, tiers I 8,292 / M 1,206, one unanalysable file, 847.36 s - because
every one of the 1,367 rows would otherwise read as new; the file grows from 415,502 to
500,946 bytes because the message digests are now explicit per row. Scope note for a
later package: the compiler-warning path keeps the message inside its identity
(`file:flag:message`) and is not exposed to this failure mode, because a narrowed
corpus can only omit messages at a pair, never invent one.

**B1-F019 - an analyzer that could not process a file produced a clean-looking empty
report (resolved).** The same CI run `47634726958` showed the second half of the
anti-pattern B1 was meant to prevent: a gate over a corpus the analyzer could not read
exited 0 with no findings. Two paths were open. `quality.py tidy` returned 0 whenever
the changed-file list produced no analysable translation unit, so a typo in the list, a
file with no compile-database entry, or a stale `build/compile_commands.json` all looked
like success. Neither the warnings path nor the tidy path compared the run's `failures`
against the baseline's, so a file that failed to parse - the container run has 23 such
files, the host corpus has 1 - was invisible in the gate decision. Fix: `tidy` exits 2
with `tidy: no files analysed` when `files_analysed == 0`; `gate.check_list` gained a
`failures` argument and exits 2 when a failure signature is absent from the baseline,
while a failure that is in the baseline prints as `pre-existing analysis failures` and
stays visible without blocking, so the historical parse errors do not become a permanent
gate failure. Two self-test legs cover the shapes: `t_analysis_failure_not_clean` (an
unbaselined failure gives gate exit 2) and `t_known_failure_stays_visible` (a baselined
failure is carried and the gate exits 0). The rule recorded for the programme: an empty
result must never be the same exit code as a clean result.

**B1-F020 - clang-tidy's header filter behaves differently in the two supported toolchains,
and a self-test fixture depended on the 23.1.6 behaviour (resolved in package B1.1).** Quality run `47645991543` for head `1c9142e` failed with
`FAIL scoped clang-tidy run is a subset of the baseline: fixture produced no clang-tidy
finding` and skipped every later step, while the identical suite passed on the Fedora host.
Reproduced side by side in both supported environments with the same fixture and the same
invocation shape `tidy.py` uses (absolute file path, `-config-file`, flags after `--`):

| `HeaderFilterRegex` | clang-tidy 23.1.6 (Fedora host) | clang-tidy 18.1.3 (reference container and CI) |
|---|---|---|
| absent | 2 header findings | 0 |
| `'^(src\|tests)/'` | 0 | 0 |
| `'.*'` | 2 | 2 |

Two consequences follow from that table. (1) The fixture asserted a subset property over
findings inside a shared header; clang-tidy 23.1.6 prints those anyway, 18.1.3 hides them
unless the filter matches, so the fixture produced zero findings and the leg could not
test anything. Fixed by giving the fixture `HeaderFilterRegex: '.*'`, the only value in
the table that is toolchain-independent; attribution is unchanged because `tidy.py`
discards any finding whose path is not under `src/` or `tests/` after parsing. The leg's
failure message now carries `files_analysed`, `checks_enabled` and the run's failures, so
an analyzer-version difference is diagnosable instead of a bare "no finding". The leg
passes in both environments with the same evidence: `full=2 scoped=1 gate=0`. (2) The
project's own `.clang-tidy` sets `HeaderFilterRegex: '^(src|tests)/'`, and `tidy.py`
passes absolute paths, so that pattern matches nothing: the header findings in
`docs/quality-baseline/tidy.json` (12 at `src/CadViewport.h`) exist only because 23.1.6
prints definition-versus-declaration diagnostics in headers regardless of the filter, and
the same corpus under 18.1.3 yields no header findings at all. What stops that asymmetry
from producing false mandatory findings in CI is the version guard from B1-F016: the
container run records `clang++: baseline=Clang 23.1.6 current=Clang 18.1.3` and reports
cross-version findings as version-sensitive rather than blocking. **Resolved in
package B1.1**: the project `.clang-tidy` now sets `HeaderFilterRegex:
'(^|/)(src|tests)/'`, which matches the absolute paths `tidy.py` passes on both
supported toolchains while still excluding third-party headers, and the committed
tidy baseline is regenerated inside the reference container with that filter.
Measured effect on the same corpus: 7 unique signatures inside project headers
(7 headers) before, **118 unique signatures inside 44 project headers** after,
largest `src/BRepSweepClearance.h` at 9 rows, then `tests/experimental/BoxShadowValidator.h`
at 8 and `src/CadViewport.h` at 6. A single translation unit shows the same effect:
`src/NativeDocument.cpp` on the Fedora host reports **116** diagnostics with the old
filter and **163** with the corrected one, the extra 47 attributed to
`src/SketchGeometry.h` (43) and `src/ConstructionGeometry.h` (4). The replacement is not `'.*'`: the filter is
also the third-party boundary a developer reads in the configuration file, so
`(^|/)(src|tests)/` is used and `tidy.py` keeps its realpath post-filter as the
enforcement layer. Self-test legs `project header filter reports headers` and
`third-party header excluded` pin both directions in both environments.

## 16. Package B1.1 record (2026-12-06)

Snapshot: branch `fix/v0.5.7-b1.1-quality-baseline-alignment`, baseline
`7faf609` = `origin/develop` after the maintainer merged PR #94. Worktree
`/home/Jeroen/OpenDesigner-develop`. Every figure below was produced by a command
run in this session; nothing is carried over from the B1 record without being
re-measured where the claim depends on it.

**B1.1-F001 - the committed baseline came from a toolchain CI does not use, which
switched the mandatory static-analysis gate off in CI (resolved).** Since B1,
every quality run on GitHub printed the version guard firing:
`libclang-python: baseline=cursor-kinds=290 current=cursor-kinds=209`,
`clang++: baseline=clang version 23.1.6 current=Ubuntu clang version 18.1.3`,
`g++: baseline=g++ (GCC) 16.2.1 current=g++ (Ubuntu 13.3.0)`. That is the intended
behaviour of B1-F016 for a genuine cross-toolchain comparison, but here the
mismatch was permanent: the baseline was generated on Fedora 45 while the
reference container and CI both run clang 18.1.3. The consequence is that on
CI every new complexity breach and every new correctness-class clang-tidy
finding was reported as `version_sensitive=True` information instead of blocking,
so the mandatory half of the tidy and complexity gates verified nothing in the
environment that actually reviews pull requests. Resolution: the four
analyzer-dependent baselines are regenerated inside the reference container
with `ci/local-ci.sh quality`, and the Fedora measurements are kept unchanged
under `docs/quality-baseline/comparison/fedora-clang-23.1.6/` for local
comparison. After the transition the container gate prints no version-mismatch
lines at all and reports `quality gate: 0 mandatory, 0 informational findings`.

**B1.1-F002 - `tool_versions` recorded `python: "missing"` inside the reference
container (resolved).** `corpus.tool_versions()` probed `python` on `PATH`, which
the Ubuntu 24.04 image does not provide; the engine itself runs on the
interpreter that invoked it. It now probes `sys.executable --version`, so the
container baseline records `python: Python 3.12.3` and `python-executable:
/usr/bin/python3`, and the host records `Python 3.15.2`. A baseline that
misreports its own interpreter is a reproducibility defect in the measurement
engine, not a cosmetic one: the version guard compares these fields.

**B1.1-F003 - the libclang traversal divergence between the two supported
toolchains is larger than the A3 sample suggested (open, documented).**
`src/SketchOverdraw.cpp` / `overdrawCandidates` measures **18** decision nodes on
the host and **47** in the container for the same function body. The whole
translation unit walks 338,502 AST nodes with 6 range-for statements and 0
unknown cursor kinds on the host, against 354,177 nodes with 12 range-for
statements and 908 `UNKNOWN_CURSOR_KIND:Unknown template argument kind 153|154`
in the container. A synthetic template-heavy probe compiled by both toolchains
produces identical trees, so the divergence appears only in the project's
deeper instantiation trees and **18.1.3 is the more complete measurement**.
Corpus-wide effect: functions 2,158 host vs 2,045 container, classes 267 vs
218, `ccn>15` production 85 vs 127, max nesting 9 vs 11. One consequence that
matters for the gates: a function identity is `file:qualified_name:_signature_hash`
and the digest covers the measured body, so identities are toolchain-dependent -
`finishLocal` carries `3bf992f2ab24` on the host and `75d7ba03ffb1` in the
container. Baselines from different toolchains can therefore never be compared
row by row, which is why the two sets live in separate directories.

**B1.1-F004 - corpus files that produce no records were invisible to the engine
(visibility resolved, coverage gap open).** The engine counted functions and
classes per file and reported nothing when a file yielded neither, so a file
that silently failed to parse looked identical to a file with no functions.
`metrics.py` now returns `unmeasured_files` (corpus files with no function record,
no class record and no recorded error), `quality.py check` prints
`unmeasured corpus files: N (carried from the baseline: M)`, and the gate reports
a newly unmeasured file as informational `unmeasured_corpus_file`. Measured:
**31** such files in the reference container against **9** on host. The
22-file gap is 18 `tests/experimental/Section*` files (11 `.cpp` units with no
compile-database entry in the container configuration, plus the 7 headers those
units own) and `src/MainWindow.h`, `src/NativeDocument.h`,
`src/SketchProjectionPanel.h` and `tests/MainWindowTestHelpers.h`, whose
includes fail to resolve under container Qt 6.4.2. 15 of those 22 hold exactly
113 functions, which is the whole function-count difference in B1.1-F003; the
other 7 contribute class records only. The recommended fix - giving those headers
a reference include flag so libclang resolves them - is the next measurement-engine
step, not part of B1.1.

**B1.1-F005 - 23 corpus files cannot be analysed in the reference container
(carried in the baseline, visible, not blocking).** `warnings.json` and
`tidy.json` both record `failed_files: 23` of `files_analysed: 148`: 10
production translation units (`src/CadViewport.cpp`, `src/ConstructionTools.cpp`,
`src/SketchConstructionTools.cpp`, `src/SketchDrawing.cpp`, `src/SketchExtendTools.cpp`,
`src/SketchOverdrawTools.cpp`, `src/SketchProfileExtrusionTools.cpp`,
`src/SketchProjectionTools.cpp`, `src/SketchTools.cpp`, `src/SketchTrimTools.cpp`) fail to compile under clang 18.1.3 with the B1-F010
`std::is_constructible_v` defect, and 13 have no compile-database entry in the
container configuration (11 `tests/experimental/Section*` units,
`tests/CommandPanelCrossScreenTest.cpp` which needs Qt >= 6.11, and
`tests/experimental/BoxShadowObservation.cpp` which needs
`-DOPENDESIGNER_ENABLE_BOX_SHADOW=ON`). Per B1-F019 these stay in the baseline,
so they print `pre-existing analysis failures: 23` and do not block, while a
new unanalysable file exits 2. The 10 compile failures are a real coverage hole
in the reference environment and are the reason B1-F010's reproducer stays in
this document.

### Validation executed in B1.1

| Command | Environment | Result |
|---|---|---|
| `python3 tools/quality/quality.py selftest` | Fedora host, clang 23.1.6 | `self-tests: 34 passed, 0 failed` |
| `ci/local-ci.sh quality` | reference container, clang 18.1.3 | `quality exit status: 0`; `self-tests: 34 passed, 0 failed`; `check` gate, `warnings --gate`, `tidy`, `format` all regenerated |
| `ci/local-ci.sh container-action ... check --workers 4` | reference container, against the regenerated baseline | exit 0, `0 mandatory, 0 informational`, `unmeasured corpus files: 31 (carried from the baseline: 31)`, 99 s |
| `python3 tools/quality/quality.py check --workers 2 --out comparison/fedora-clang-23.1.6/metrics.json` | Fedora host against the container baseline | exit 0, `0 mandatory, 0 informational`, `unmeasured corpus files: 9 (carried: 9)`, version-mismatch lines printed as designed, 73 s |
| `ci/local-ci.sh container-action ... tidy --workers 4 --out /build/quality-logs/tidy2.json --gate` | reference container, against the regenerated tidy baseline | `quality gate: 0 mandatory, 0 new findings against tidy.json`, `pre-existing analysis failures: 23`, `by_tier: {'I': 23283, 'M': 1093, 'unclassified': 10}`, 622 s |
| `clang-tidy -p build-audit/compile_commands.json -config-file <old/new filter>` on `src/NativeDocument.cpp` | Fedora host | 116 diagnostics with the old filter, 163 with the corrected one, the extra 47 in `src/SketchGeometry.h` (43) and `src/ConstructionGeometry.h` (4) |
| `podman ps` after each container run | host | empty: task-owned containers removed (B0-F002 re-validated) |

### Remaining limitations after B1.1

- 31 zero-record corpus files in the reference container, 22 of them a genuine
  coverage gap against the host (B1.1-F004).
- 23 unanalysable files carried in the baseline, 10 of them the B1-F010 clang
  18.1.3 compile defect (B1.1-F005).
- Analyzer-dependent measurements are not comparable across toolchains at row
  level (B1.1-F003); the version guard remains the only cross-version rule.
- The first genuine changed-file CI validation of the mandatory gates still
  needs a real production-code change; it is an explicit B2 acceptance
  requirement rather than something B1.1 can demonstrate without touching
  production code.
- `sanitizer.json` remains a Fedora-host artifact: the reference-container
  sanitizer suite was not executed in B1 and is not re-run in B1.1.

## 17. Package B2 record (2026-12-07, command-session invariants)

Snapshot: branch `refactor/v0.5.7-b2-command-session-invariants`, baseline
`dd0ef25` = `origin/develop` after the maintainer merged PR #95. Worktree
`/home/Jeroen/OpenDesigner-develop`. B2 is the first package after B1 and B1.1 that
changes production C++, so it is also the first genuine exercise of the changed-file
quality gates. Every figure below comes from a command run in this session; host
(clang 23.1.6) and reference-container (clang 18.1.3) numbers are kept apart per
B1-F016 and B1.1-F003.

**B2-F001 - the B1-F010 reference-toolchain coverage hole closed as a side effect of
the session contract (resolved).** The committed `warnings.json` and `tidy.json`
record `failed_files: 23`, of which 10 production translation units (`src/CadViewport.cpp`,
`src/ConstructionTools.cpp`, `src/SketchConstructionTools.cpp`, `src/SketchDrawing.cpp`,
`src/SketchExtendTools.cpp`, `src/SketchOverdrawTools.cpp`,
`src/SketchProfileExtrusionTools.cpp`, `src/SketchProjectionTools.cpp`,
`src/SketchTools.cpp`, `src/SketchTrimTools.cpp`) failed with
`candidate template ignored: requirement 'is_constructible_v<CadViewport::CommandSession>'
was not satisfied [with _Args = <>]`. After B2 the same container route reports
`files_analysed=149` (was 148: the new test translation unit) and
`failed_files=13`, and all 13 remaining failures are `no compile-database entry`:
none of the 10 production units fails any more. The cause is the shape of engagement:
`engageCommandSession` writes the session with `commandSession_.emplace(CommandSession{})`,
which clang 18.1.3 accepts, while the bare `emplace()` form recorded in B1-F010 is the
form it mis-evaluates. Corpus effect in the reference toolchain: tidy went from
`I 23283 / M 1093 / unclassified 10` (B1.1) to `I 23698 / M 1069` over 149 files, i.e.
the newly analysable units contribute 415 informational findings and remove 24
correctness-class ones. The upstream clang defect itself is unchanged, and the
B1-F010 reproducer stays valid for any future bare `emplace()` of a nested record.

**B2-F002 - the changed-file gates genuinely exercise C++ changes (first time, verified).**
Rehearsed on the host with the exact CI commands over the 22 changed `src/` and `tests/`
files: `warnings --only <files> --gate` reports `files_analysed=20, failed_files=0`,
`correctness_class=0`, 12 warnings in 5 unique style-class signatures, exit 0,
`0 mandatory, 0 new findings against warnings.json`; `tidy --only <files> --gate` reports
`files_analysed=20, failed_files=0`, `findings=7574`, `by_tier: {'I': 7239, 'M': 335}`,
exit 0, `0 mandatory, 154 new findings` - and those 154 print as informational only
because the host analyzer set differs from the container baseline, which is the B1-F016
guard working as designed. Neither gate printed `not applicable`, the merge base
resolved to `dd0ef25`, and no selected file failed to analyse.

**B2-F003 — CLOSED (2026-12-15).** Changed headers now select their
dependent compilation contexts for both mandatory analyzers. The
[final reference route](B3_Q3_4E_ACCEPTANCE.md#approved-migration-and-final-acceptance)
passed with exit 0, 96/96 quality regressions, 8/8 ownership checks and
no analyzer crashes or new mandatory findings. The
[real selection evidence](B3_Q3_4E_ACCEPTANCE.md#fresh-analyzer-results)
covers leaf, core and transitive helper headers and full fallback. Unresolved
coverage remains exit 2. The only approved baseline change was the protected
fixture row for SectionPrismDomainsTest.cpp. The face identity was restored
in source. No detector, tolerance or gate policy changed.

Historical B2 observation: `warnings.measure` and `tidy.measure` filter
`--only` to `.cpp`, so a header is analysed as part of every selected unit that includes
it. Measured on the B2 change: the scoped tidy run produced findings in **36** header
files, including both changed headers - `src/CadViewport.h` (9 findings) and
`src/MainWindow.h` (1) - so the B2 header changes do receive coverage. A changed header
with no changed includer would receive none; that case is absent here, and the narrow
fix (expand a changed header to its includers) is a follow-up measurement-engine step,
not part of B2.

**B2-F004 - the corpus-size cost of the contract is real, measured, and not gated
(informational by policy D10).** Host like-for-like (same toolchain both sides,
corpus-wide): `ccn_gt_15_production` **85 -> 87** with two new breach identities
`src/MoveFace.cpp:startMoveFace` (16) and
`src/SketchProfileExtrusionTools.cpp:finishProfileSweep` (16), both pushed over the
threshold by the added refusal branches; `functions.production` 960 -> 970;
`classes_size.max_methods_production` 375 -> 381 and
`max_physical_lines_production` 888 -> 923, which is the `CadViewport` class carrying
the accessor layer. In the reference container the same two functions were already
breaches before B2 (17 and 20), so the container gate printed `0 mandatory, 1
informational findings` with the only informational being
`corpus_file_count_change: class=test, new=107, old=106` from the new test unit.
Aggregate size metrics are printed rather than gated, and a new breach identity is
informational by D10; the mandatory metrics classes - include cycles, upward include
edges, kernel-boundary Qt includes, protected-path changes - all stayed at zero.

**B2-F005 - the optional-access reduction, measured like for like, with the residue
characterised rather than swept.** Host clang-tidy 23.1.6 over the same 21-file
command-session corpus (the changed translation units plus `src/EdgeBlendFeatures.cpp` and
`src/ReferencePicking.cpp`, which also touch the session) with the same `.clang-tidy`
config on both sides: `bugprone-unchecked-optional-access` instances **163 -> 65**, tier-M
findings **436 -> 338**, total findings 7679 -> 7646, `unique_signatures` 330 -> 330. At
identity level **7 identities disappeared and all were tier M** - the check no longer fires
at all in `src/BooleanOperations.cpp` (4), `src/DeleteFace.cpp` (1),
`src/EdgeBlendOperations.cpp` (3), `src/FaceOperations.cpp` (4), `src/SelectionContext.cpp`
(2), `src/SketchProjectionTools.cpp` (6) and `src/SketchTools.cpp` (17) - while **7 new
identities appeared and all are tier I** (`readability-qualified-auto`,
`misc-const-correctness`, `misc-use-anonymous-namespace`): **no new correctness-class
finding**. The residue was inspected rather than assumed. Of the 65 remaining instances,
**33** sit on `commandSession_` lines inside functions that already guard the session at
entry and where clang-tidy cannot carry that guard across the intervening presentation
calls: `sketchExtendClick` returns on `!commandSession_` at `src/SketchExtendTools.cpp:34`
before the access at line 41; `previewConstruction` guards at
`src/ConstructionTools.cpp:385` before lines 405-434; `applyFaceState` guards at
`src/MoveFace.cpp:635` before 639-641; the drag handlers guard inline at
`src/CadViewport.cpp:3284` before 3288-3292; `closeCommandSession` obtains the handle
through `activeSession` at `src/CadViewport.cpp:522` and then moves the optional at line
529. The other 32 belong to unrelated optionals (`resolved.point`, `resolved.line`,
sketch-edit temporaries). Adding a redundant check at those 33 sites would satisfy the
checker without adding a guarantee, so they are left as information per the B2 brief.
Two of those sites were closed in the same package rather than left as residue;
B2-F006 re-measures the corpus at 62 = 30 + 32.

**B2-F006 - the changed-file gate reported pre-existing code as new, because the
committed baseline could not see those files at all.** The first GitHub Quality
run of the B2 branch (run `47897863005`, exit 1) blocked at the changed-file
clang-tidy gate: `changed source files: 22`, `files_analysed=20 failed_files=0
findings=6696 unique_signatures=178 by_tier: {'I': 6536, 'M': 160}`, then
`quality gate: 8 mandatory, 12 new findings against tidy.json`. The Build
workflow of the same head (run `47897863027`) exited 0. `git blame` put the 8
mandatory findings on pre-B2 lines - `eb1af43` (#74), `8b463aa` (#39),
`98ed414` (#78), `611e538` (#67), `ea5252e` (#63), `3a543d2` (#32) - and only
one of the 12 new findings was B2 code: `tests/CommandSessionInvariantTest.cpp:55`,
fixed in `219c9bb` by reading the session through the contract handles.

Root cause, verified rather than assumed: the committed `tidy.json` at that
head carried **23 `failures`, 10 of them `clang-tidy exit 1`** on exactly the
B1-F010 units - the clang 18.1.3 `emplace(CommandSession{})` compile failure.
A file the analyzer cannot compile contributes no rows, so no finding in those
10 translation units was recorded as pre-existing. B2-F001 replaced that
construction shape, which made the units analysable, and their historical
findings then surfaced as new. The gate was right to fail: the baseline had
gone stale with respect to its own analyzer, and the documented B1.1
baseline-authority regeneration is the fix, not a weaker gate.

Response, in three parts:

1. The two genuine B2-side derefs were closed instead of baselined:
   `closeCommandSession` now moves the optional through the handle that
   `activeSession()` already proved (`src/CadViewport.cpp:529`), and
   `sketchDrawingClick` enters through `findSession()`, re-acquires the handle
   after `sketchDrawingMove` and copies the cursor pointer once, so no deref
   outlives a call that can replace the session (`src/SketchDrawing.cpp:184`
   and the latent post-move re-deref).
2. The four committed baselines were regenerated in the pinned reference
   container (`ci/local-ci.sh build` for the compile database, then the four
   measurement commands, 14m51.79 s) and copied from the container output
   directory. No JSON was hand-edited, no check was disabled, no finding was
   suppressed.
3. The regeneration was audited for the opposite failure mode - a baseline
   that swallows new findings. It added findings as well as removing them:
   **6 new identities** appeared (`src/ConstructionTools.cpp` 2 @356,
   `src/SketchConstructionTools.cpp` 1 @158, `src/SketchExtendTools.cpp` 1 @70,
   `src/SketchOverdrawTools.cpp` 1 @120, `src/SketchProfileExtrusionTools.cpp`
   8 @227/233 - 13 tier-M instances - plus one tier-I
   `performance-inefficient-vector-operation` in `src/SketchOverdrawTools.cpp`
   @50), and `src/CadViewport.cpp:529`, `src/SketchDrawing.cpp:184` and
   `tests/CommandSessionInvariantTest.cpp` are absent from the regenerated
   set. Those 6 identities are pre-existing code in files B2 touched; they
   enter the baseline as history, and the changed-file gate then reports
   `0 mandatory, 0 new findings` against them.

Baseline delta at the fixed head (reference container, clang 18.1.3):

| Measurement | Before | After |
| --- | --- | --- |
| `tidy.json` identities | 870 | 859 |
| tier M instances | 1,093 | 1,066 |
| tier I instances | 23,283 | 23,696 |
| unclassified `clang-diagnostic-error` rows | 10 | 0 |
| `failed_files` | 23 | 13 |
| `warnings.json` rows | 133 | 123 |
| `warnings.json` unique warnings | 51 | 41 |

17 identities left the baseline: the 10 `clang-diagnostic-error` crash artefacts
and 7 `bugprone-unchecked-optional-access` rows in B2-converted files (35
instances: `BooleanOperations` 4, `DeleteFace` 1, `EdgeBlendOperations` 3,
`FaceOperations` 2, `MoveFace` 16, `SelectionContext` 2,
`SketchProfileRevolutionTools` 7). 32 rows changed count only - header counts
rise because the 10 newly analysable translation units contribute their
header findings, `src/SketchEllipseDrawing.cpp` fell 17 -> 12,
`src/CadViewport.cpp:readability-function-cognitive-complexity` 20 -> 19 and
`tests/SelectionContextTest.cpp:readability-static-accessed-through-instance`
rose 55 -> 56. Every removed `warnings.json` identity was
`<no-flag>:no matching member function for call to 'emplace'`, the same
compile artefact, and no warning identity was added.

Host re-measurement of the same check over the 22 changed translation units
(clang-tidy 23.1.6, project `.clang-tidy`, `files_analysed=22 failed_files=0
findings=7939 unique_signatures=322 by_tier: {'I': 7597, 'M': 342}`):
`bugprone-unchecked-optional-access` **62 instances = 30 on `commandSession_`
lines + 32 on unrelated optionals**, against 65 = 33 + 32 at the B2-F005
head. The split was measured twice by independent routes - the engine's
per-file counts, and a direct single-check clang-tidy pass that pairs each
warning with the source line printed under it - and both give 62/30/32.

**Gate re-run at the delivered head.** Both workflows were re-triggered on head
`37feeff` at `2026-12-07T21:40:19Z`: Quality run `47925516118` **exit 0** in 16m11s,
Build run `47925516126` **exit 0** in 24m51s. The Quality log shows the gate working
on real files rather than on a skip path: `merge base: dd0ef254125e7fc6a63796d25dbecf969c600db2`,
`changed source or test files: 22`, `changed source files: 22` in each of the three
changed-file steps, warnings `files_analysed=20 failed_files=0 correctness_class=0
open_designer_warnings=12 unique_open_designer_warnings=5` -> `quality gate: 0
mandatory, 0 new findings against warnings.json`, clang-tidy `checks_enabled=243
files_analysed=20 failed_files=0 findings=6691 unique_signatures=174` -> `quality
gate: 0 mandatory, 0 new findings against tidy.json`, formatting `files=22
deviating_files=22 deviating_lines=5626` (advisory, non-gating), and the whole-corpus
gate `quality gate: 0 mandatory, 0 informational findings` after `self-tests: 34
passed, 0 failed`. No gate printed `not applicable`, no changed file failed to
analyse, and the CI tidy totals match the local reference-container scoped gate at
the same head (6691 findings, 174 signatures) exactly. The delivery-records push
(`37feeff..292a00f`, docs only) re-triggered both workflows and both are green on the
final PR head as well: Quality run `47935247294` exit 0 in 27m58s with the same
`merge base: dd0ef254125e7fc6a63796d25dbecf969c600db2`, `changed source or test files: 22`,
warnings `files_analysed=20 failed_files=0` and clang-tidy `findings=6691 unique_signatures=174`
both at `0 mandatory, 0 new findings`, and Build run `47935247408` exit 0 in 31m37s.

**B2 physical acceptance (2026-12-08, PR #96 @ `9aa9e4e`).** The maintainer completed the
manual round on the Fedora KDE/Wayland desktop: **14/14 PASS, no observations, no
deviations** across checks **B2.01-B2.14**. The round was run by the maintainer, not by
this session, and is recorded as maintainer-reported. The maintainer supplied the round
as the 14 check IDs and their results; no per-check wording came with it, so the scope
below is the B2 manual acceptance scope already on record in this repository rather than
the maintainer's own labels: the reviewer checklist in PR #96 (numeric move-face preview
typed then Tab then Escape, Enter committing exactly one Undo step and Cancel committing
none, a wrong-kind handler refused with the live session intact, a second command
replacing the live session without a crash or stale preview, command-panel positioning
under HiDPI scaling), the behaviours asserted by the `command-session-invariants` leg
(refusal with no session active, the numeric-preview schedule/consume/invalidate path
leaving `pendingMoveNumeric_` clear and history untouched, idempotent closing, a
repeated cancel leaving no session), and the B0 carry-forward panel, focus and scaling
checks. With this round the package's outstanding manual acceptance requirement is
**closed for the tested desktop configuration**; the merge decision stayed with the
maintainer. **Status correction (2026-12-09):** PR #96 has been merged into `develop`
at `95980d2`, so B2 is merged and B3 is authorised.

### Validation executed in B2

| Command | Environment | Result |
|---|---|---|
| `cmake --build build -j4` | Fedora host, clang 23.1.6 / g++ 16.2.1 | exit 0; the B2 change set compiled 63 targets in the implementation pass, and a re-measured rebuild of the same change set (changed sources and headers touched, 217 dependent targets) took **407.993 s** wall clock |
| `ci/validation.sh gui "command-session-invariants"` | Fedora host, own Xvfb | 1/1 PASS |
| `ci/validation.sh gui "command-\|session"` | Fedora host, own Xvfb | 48/48 PASS |
| `ci/validation.sh native` | Fedora host, own Xvfb display :100, `ctest -j2` | **189/189 PASS, 0 failed**, `Total Test time (real) = 1343.32 s`, wall clock 22m23.538 s, exit 0 |
| `python3 tools/quality/quality.py selftest` | Fedora host | `self-tests: 34 passed, 0 failed` |
| `python3 tools/quality/quality.py check --changed-from origin/develop --workers 4 --worker-timeout 600` | Fedora host against the container baseline, final head | exit 0 in 38.3 s, `0 mandatory, 1 informational findings` (`corpus_file_count_change: class=test, new=107, old=106`), `scoped against 23 changed files`, `unmeasured corpus files: 9 (carried from the baseline: 9)`, version guard firing |
| `python3 tools/quality/quality.py warnings --only <22 changed files> --gate` | Fedora host | exit 0, see B2-F002 |
| `python3 tools/quality/quality.py tidy --only <22 changed files> --gate` | Fedora host | exit 0, see B2-F002 |
| `ci/local-ci.sh quality` | reference container, clang 18.1.3 | exit 0, 25m49.6s wall clock, `self-tests: 34 passed, 0 failed`, `0 mandatory, 1 informational findings`, warnings `files_analysed=149 failed_files=13`, tidy `findings=24767 unique_signatures=863 by_tier: {'I': 23698, 'M': 1069}`, no version-mismatch lines printed |
| `ci/local-ci.sh cleanup` | host | `podman ps` empty after the run (B0-F002 re-validated) |
| `ci/validation.sh sanitizer 'command-session-invariants\|command-sessions\|command-panel\|construction-sessions'` | Fedora host, Clang ASan+UBSan in `build-san/` | exit 0, wall clock 11m17.2s (273-target rebuild), `100% tests passed, 0 tests failed out of 8`, `Total Test time (real) = 33.13 s`, no `AddressSanitizer`, `runtime-error` or `ERROR:` markers in the log |
| GitHub Build workflow, pushed head `b322057` | GitHub Actions, Ubuntu 24.04, clang 18.1.3 | run `47897863027` exit 0 |
| GitHub Quality workflow, pushed head `b322057` | GitHub Actions | run `47897863005` **exit 1**: `changed source files: 22`, tidy `files_analysed=20 failed_files=0 findings=6696 unique_signatures=178`, `8 mandatory, 12 new findings against tidy.json` - the B2-F006 blocker |
| GitHub `Quality` and `Build` workflows, delivered head `37feeff` | GitHub Actions, Ubuntu 24.04, clang 18.1.3 | Quality run `47925516118` **exit 0** in 16m11s and Build run `47925516126` **exit 0** in 24m51s; `merge base: dd0ef254125e7fc6a63796d25dbecf969c600db2`, `changed source or test files: 22`, both changed-file gates `0 mandatory, 0 new findings`, no `not applicable` branch taken |
| GitHub `Quality` and `Build` workflows, final PR head `292a00f` | GitHub Actions, Ubuntu 24.04, clang 18.1.3 | Quality run `47935247294` **exit 0** in 27m58s with `changed source or test files: 22`, tidy `findings=6691 unique_signatures=174` and both changed-file gates `0 mandatory, 0 new findings`; Build run `47935247408` **exit 0** in 31m37s |
| GitHub `Quality` and `Build` workflows, acceptance-record head `9aa9e4e` | GitHub Actions, Ubuntu 24.04, clang 18.1.3 | Quality run `47941299643` **exit 0** in 19m10s with `merge base: dd0ef254125e7fc6a63796d25dbecf969c600db2`, `changed source or test files: 22`, warnings `files_analysed=20 failed_files=0 correctness_class=0 open_designer_warnings=12 unique=5` -> `0 mandatory, 0 new findings against warnings.json`, clang-tidy `checks_enabled=243 files_analysed=20 failed_files=0 findings=6691 unique_signatures=174` -> `0 mandatory, 0 new findings against tidy.json`, formatting `files=22 deviating_files=22 deviating_lines=5626` (advisory), corpus gate `0 mandatory, 0 informational findings`, `self-tests: 34 passed, 0 failed`; Build run `47941299511` **exit 0** in 32m07s with `100% tests passed, 0 tests failed out of 187`, `Total Test time (real) = 1383.78 sec`, `command-session-invariants` 0.80 s and `delete-part-sessions` 5.39 s both Passed, kernel line `Open CASCADE Technology 7.9.3 (minimum 7.9.3, reference 7.9.3)` |
| `ci/local-ci.sh build` then the four measurement commands | reference container, clang 18.1.3, fixed head | build exit 0; measurement exit 0 in 14m51.79 s: tidy `findings=24762 unique_signatures=859 by_tier: {'I': 23696, 'M': 1066} failed_files=13 files_analysed=149`, warnings `open_designer_warnings=123 unique=41 correctness_class=0 failed_files=13`, format `corpus_lines=53681 deviating_files=216 deviating_lines=37225 files=217` |
| `ci/local-ci.sh stage` then `quality.py warnings --gate` and `quality.py tidy --gate` over the changed files | reference container, clang 18.1.3, fixed head | gate exit 0 in 2m11.2 s: warnings `files_analysed=20 failed_files=0 correctness_class=0` -> `0 mandatory, 0 new findings against warnings.json`; tidy `files_analysed=20 failed_files=0 findings=6691 unique_signatures=174` -> `0 mandatory, 0 new findings against tidy.json` |
| `python3 tools/quality/quality.py tidy --compile-db build-audit/compile_commands.json --only <22 changed files>` | Fedora host, clang-tidy 23.1.6, fixed head | exit 0 in 1m17.4 s, `files_analysed=22 failed_files=0 findings=7939 unique_signatures=322 by_tier: {'I': 7597, 'M': 342}`, 62 `bugprone-unchecked-optional-access` instances (B2-F006) |
| `ci/validation.sh gui "command-\|session\|drawing"` | Fedora host, own Xvfb, `ctest -j2` | 50/51 legs: `delete-part-sessions` failed with `test keyboard focus unavailable` at `tests/DeletePartSessionTest.cpp:32` (`QApplication::focusWidget()==&widget`); the same leg passes in isolation and **51/51 PASS** with `OPENDESIGNER_VALIDATION_CTEST_JOBS=1` (270.22 s); the original 48-leg group is 48/48 PASS under `-j2` |

### Remaining limitations after B2

The maintainer's physical round closed the package's manual acceptance requirement for the
tested Fedora KDE/Wayland desktop configuration (14/14 PASS, B2.01-B2.14, 2026-12-08).
Everything below stays open. **Status correction (2026-12-09):** PR #96 has been
merged into `develop` at `95980d2`, so B2 is merged and B3 is authorised.

- 13 corpus files are still unanalysable in the reference container (no compile-database
  entry): 11 `tests/experimental/Section*` units, `tests/CommandPanelCrossScreenTest.cpp`
  (Qt >= 6.11) and `tests/experimental/BoxShadowObservation.cpp`
  (`-DOPENDESIGNER_ENABLE_BOX_SHADOW=ON`). The 10 B1-F010 compile failures are gone.
- 31 zero-record corpus files in the container against 9 on the host (B1.1-F004 unchanged).
- Host and container measurements are not comparable at row level; the container run is
  authoritative for the mandatory gates and the host runs are rehearsals.
- A cached `CommandSession*` handle is valid only until the next session-mutating call.
  The 22 translation units that touch the session were audited for that; Qt signal callbacks
  that reach handlers outside that set are the known limitation, mitigated by re-acquiring
  the handle after every mutation or `emit`.
- `src/SketchEllipseDrawing.cpp:114` keeps a non-const handle because the function mutates
  through it; clang-tidy's top-level-const suggestion there is left as information.
- 62 `bugprone-unchecked-optional-access` instances remain over the 22 changed
  translation units at the fixed head: 30 are `commandSession_` accesses downstream
  of an in-function entry guard that clang-tidy cannot carry across the intervening
  calls (B2-F005), and 32 belong to unrelated optionals. None was converted, by
  design (B2-F006).
- The committed baselines were regenerated at B2 (B2-F006), so the tier M total
  moved 1,093 -> 1,066 and `failed_files` 23 -> 13. The 13 remaining failures are
  all `no compile-database entry`, never a compile or analyzer error.
- `delete-part-sessions` fails under parallel GUI legs with `test keyboard focus
  unavailable`: two Qt test processes share one Xvfb display and fight for
  keyboard focus. It is not a semantic regression - the leg passes in isolation
  and in a serial run - but a parallel GUI run cannot be reported as clean without
  the serial re-run.


## 18. Package B3 record (2026-12-09 delivery, 2026-12-10 acceptance: `finishLocal` LocalEdit interface: B3.1 design, B3.2/B3.2b implementation, B3.3 validation, B3.4 delivery, B3.5 maintainer physical acceptance)

Snapshot: branch `refactor/v0.5.7-b3-finishlocal-interface`, baseline `95980d2f16b6`
= `origin/develop` after the maintainer merged PR #96 (package B2). Worktree
`/home/Jeroen/OpenDesigner-develop`. B3.1 is the approved design decision: a
call-scoped `BRepReconstruction::LocalEdit` request struct read through C++20
designated initializers, with the four-parameter signature
`finishLocal(const Neighborhood& source, const LocalEdit& edit, Result& result,
QString& error)` - `source` stays a separate parameter because it is the certified
input being compared against, not part of the request. B3.2 implements it and
converts all 13 call sites (8 in `src/CylindricalMoveGeometry.cpp`, 1 in
`src/BRepInvariantExtrusion.cpp`, 1 internal in `movePlanarLocal`, 3 in
`tests/CylindricalMoveGeometryTest.cpp`); B3.2b restores the `finishLocal` algorithm
body byte-for-byte from `95980d2` behind seven local aliases. The change is
interface-only: the algorithm, the tolerances, the certification calls and every
refusal message in `finishLocal` are preserved, and `LocalEdit` holds references so
it cannot outlive the call that constructs it.

**B3-F001 - the protected-path tolerance checker does not see the C++ literal form
of the project's tolerances (open at B3 registration; closed by B3-Q1.4 detector
revision 2 and the B3-Q1.5 baseline migration).**
`tools/quality/boundaries.py:75-76` defines
`PROTECTED["geometric_tolerance"]` as
`\b1e-6\b|\b1e-7\b|\b1e-8\b|\b1e-12\b|\bTolerance(Angular|Linear|::Set)`. Measured
against the checked-out `src/` tree in this session:

| Form | Occurrences in `src/` | Matched by the pattern |
|---|---|---|
| `1e-6`/`1e-7`/`1e-8`/`1e-12` prose spelling | 18 lines | all 18; 17 are comments or refusal-message text and the only prose-form literal inside executable code is `src/PartPresentation.h:87`. `src/SketchSpline.cpp:42` matched through its message text, yet its executable comparison is the C++ literal `<=1.e-7`, which the pattern cannot see |
| C++ literal `1.e-N` | 324 lines in 49 files (`1.e-8` 102, `1.e-7` 88, `1.e-6` 46, `1.e-9` 36, `1.e-12` 36, `1.e-10` 13, `1.e-5` 11, `1.e-4` 8) | none: `\b1e-6\b` cannot match `1.e-6` |
| `BRep_Tool::Tolerance(...)` | 11 lines in 4 files | none: the alternation requires the literal text `ToleranceAngular`, `ToleranceLinear` or `Tolerance::Set`, and all three occur **0** times in `src/` |
| `Precision::Confusion` | 50 occurrences on 49 lines (`Precision::IsInfinite` 11 occurrences on 8 lines, `Precision::Angular` 11 occurrences on 9 lines) | none |

The consequence is concrete rather than theoretical: `protected_path_change` is a
MANDATORY gate category (`tools/quality/gate.py:235`), and the committed
`docs/quality-baseline/metrics.json` records exactly those 18 rows - which do **not**
include `src/BRepReconstruction.cpp:246`, the `1.e-8` unaffected-area check
(`areaMatches` on `coverage.positiveArea`) inside `finishLocal`. That file's three
baseline tolerance rows sit at 153, 451 and 765 and measure at 153, 458 and 779 on
the B3.2b tree. Relaxing that literal to `1.e-4` would therefore pass the changed-file
gate silently, while editing a comment that merely *mentions* `1e-6` would block. The
gate currently protects the documentation of tolerances, not their values. The narrow
fix is to extend the pattern to `1\.e-[0-9]+`, `BRep_Tool::Tolerance` and the
`Precision::` constants, then regenerate the protected-path rows in the pinned
reference container; that is a measurement-engine change and is explicitly out of the
B3 brief, so B3 registers it and changes no gate code.

**Closed by B3-Q1.4 (detector) and B3-Q1.5 (baseline migration).** `tools/quality/boundaries.py`
now reports `protected_path_detector: 2`: numeric literals in C++ spelling (`1.e-8`, `1e-8`,
`1.0e-8`, `.5e-6`, `0.5e-6`, `1E-8`, `1.e-8f`, `1.e-8L`, `1'000e-9`, `0x1p-20`, `0.000001`)
bounded by `(?<![\w.'])`/`(?![\w'])`, the `BRep_Tool::Tolerance` and `Precision::` APIs, and a
masking layer over line and block comments, string and character-literal bodies - escaped
quotes and raw strings included - so prose lands in the informational `tolerance_prose`
category instead of the mandatory code inventory. `tools/quality/gate.py` pairs rows as
`(file, hash)` multisets, routes `test_tolerance` additions to informational, and exits
**2** when the measurement's detector revision differs from the baseline's instead of
comparing across revisions. The blind spot named above is gone: the migrated
`docs/quality-baseline/metrics.json` records **408** `geometric_tolerance` rows in 53 files
(343 literal + 65 api), 68 of them in `src/BRepReconstruction.cpp` including line **246**,
the `areaMatches` `1.e-8` unaffected-area check. Measured against the migrated baseline over
a throwaway copy of the tree: relaxing `1.e-8` to `1.e-4` at `src/BRepCertification.cpp:113`
exits **1** with `MANDATORY protected_path_change: added=1 ... removed=1`; replacing that
line with `0.5`, which the detector cannot see, also exits **1**; deleting one of two
identical protected rows in one file exits **1**; a new `1.e-9` in `tests/MoveFaceTest.cpp`,
an edited prose ceiling and a pure one-line shift all stay informational at exit **0**.

**B3-Q1.5 migration evidence.** The four gate baselines were regenerated by
`ci/local-ci.sh quality` inside the pinned OCCT 7.9.3 container (Ubuntu clang, clang-tidy and
clang-format 18.1.3, g++ 13.3.0, cmake 3.28.3, Python 3.12.3, `libclang-python cursor-kinds=209`)
and copied out of the container log directory; `sanitizer.json` was not touched and no baseline
was hand-edited. Inventories after migration: `geometric_tolerance` 18 → 408 in 53 files,
`test_tolerance` 844 in 86 files, `tolerance_prose` 50 in 21 files, while `certification_gate`
88, `validity_requirement` 29, `atomic_refusal` 11 and `kernel_safety` 9 stay unchanged - all
137 rows preserved as identical `(file, hash)` multisets, with 19 `certification_gate` and
4 `kernel_safety` rows shifted in line number only by the B2 and B3 merges. Everything
analyzer-independent is byte-equal across the migration: 0 include cycles, 518 include edges,
52 upward edges, 17 boundary findings, 147 complexity breaches, identical duplicate blocks and
fan-in; `warnings.json` is byte-identical (41 rows, `correctness_class` 0) and `tidy.json`
keeps all 859 signatures with zero added or removed rows. The one count delta is two tier-M
occurrences at `src/BRepReconstruction.cpp:bugprone-easily-swappable-parameters`: at the tree
the old baseline came from, `finishLocal` took adjacent `const TopoDS_Shape& candidate,
const TopoDS_Shape& editRegion` parameters, and the B3 `LocalEdit` request replaced them,
so the finding disappeared for a real source reason rather than being absorbed. A second
container run reproduced all four baselines byte-for-byte apart from timestamps. Migrating
the baselines also exposed a latent crash in `tools/quality/selftest.py:461`, where the
escaped-quote masking leg returned a `re.Match` as its `ok` value: the leg asserted
correctly on the console but `selftest --out` - which `ci/local-ci.sh quality` always passes -
died in `json.dump`. The leg now wraps the expression in `bool()`; the assertion is unchanged.


**B3-F002 - an interface-only refactor trips the certification-gate hash check
(recorded at B3.2, closed by B3.2b).** The changed-file gate at the B3.2 working
tree reported exactly one mandatory finding:

```
quality gate: 1 mandatory, 0 informational findings
  MANDATORY protected_path_change: added=2, category=certification_gate,
  examples=[{'file': 'src/BRepReconstruction.cpp', 'line': 234, 'hash': '88926979b855'},
            {'file': 'src/BRepReconstruction.cpp', 'line': 247, 'hash': 'b70dac58e6b9'}],
  in_changed_set=None, line_shift_only=1, removed=19
```

Root cause, read from `gate.py:214-238`: protected occurrences are keyed on
`(file, line, hash)`, and a row counts as substantive unless its hash also appears
among the removed rows. Two certification lines changed text in B3.2, for different
reasons: `BRepCertification::preservedOutside(source.solid, normalized,
edit.editRegion)` by the parameter rename plus a reformat, and the
`splineCoverage`/`BRepCertification::coverage` ternary by clang-format reflow alone -
its arguments `expected` and `resultTopology` are locals, and its B3.2 text contains
no `edit.` reference at all. A third certification line, the `areaMatches` unaffected-
area check, kept its baseline hash `778862a04573` throughout because its text was
untouched. The gate is doing its job: a certification line changed text, and the
reviewer must confirm the semantics did not. That run printed
`scoped against 0 changed files` because the changed set comes from committed history
(`origin/develop...HEAD`) and B3 was still uncommitted when measured. No gate,
baseline or suppression was touched in B3.2.

**Closed by B3.2b, not by baseline regeneration.** B3.2b keeps the delivered
`LocalEdit` declaration and all 13 designated-initializer call sites, and restores
the `95980d2` body byte-for-byte behind seven local aliases (`candidate`, `editRegion`,
`affected`, `moved`, `displacement`, `allowSpline`, `stackedCylinderSeamPlane`). Every
certification row then carries its baseline hash again - `985c7cff75bc`,
`2fb095d3064c`, `778862a04573` - and `quality.py check --changed-from origin/develop`
exits **0** with `0 mandatory, 0 informational findings`. The +7 line shift of the
protected rows against the baseline is `line_shift_only`, which `gate.py:214-238`
does not report at all: a row is substantive only when no removed row shares its
file **and** hash. No baseline was regenerated, no gate code changed and no
suppression was added, so the B1.1/B2 route of regenerating the four committed
baselines inside the pinned reference container (`ci/local-ci.sh quality`, never by
mixing host measurements into a container baseline, B1-F016) is no longer needed to
green this branch.

**B3-F003 - the reference-container quality route did not gate clang-tidy (closed
by B3-Q2.4 on 2026-12-12, on `refactor/v0.5.7-b3q2-local-tidy-gate`).**
Implementation `25776b9` adds only `--gate` to the local tidy command. Reference
image `6505451291ad` (Ubuntu 24.04, clang 18.1.3, Qt 6.4.2, OCCT 7.9.3) validation
exited 0: quality selftests **60/60 PASS**, checkout runner integrations **8/8 PASS**,
metrics gate **0 mandatory / 0 informational**, warnings and tidy gates each
**0 mandatory / 0 new**. Tidy explicitly printed its verdict against `tidy.json`;
its 24,760 occurrences (M 1,064 / I 23,696) and 13 baseline-known failures remained
historical, with no new analysis failure or analyzer-version downgrade. Formatting
stayed advisory (216/217 files, 37,184 lines, zero errors). All nine committed
baseline JSONs and all 217 staged production/test source files stayed byte-identical;
cleanup left no task-owned container or ownership directory. Q2.A1–Q2.A6 are met,
including Q2.3's recorded negative control (removing tidy's flag fails all eight
methods). No baseline regeneration, gate policy change or Q3 work. This is local
branch acceptance, not a merge or release claim. Commands, timings, environment
limitations and Codex CLI attribution: `LOCAL_AI_PROGRESS.md` §49.

**Historical diagnosis at B3.3 (preserved).** `ci/local-ci.sh run_quality`
(script lines 219-235) runs the quality legs in this order:

```
selftest  &&  check --gate  &&  warnings --gate  &&  tidy  &&  format
```

Only `check` and `warnings` carry `--gate`. `tidy` and `format` are reports: their
exit status is the analyzer's, not the gate's, so a **new tier-M clang-tidy finding
in production code cannot fail the container route**, and the run prints no gate
verdict for tidy at all. The B3.3 container run measured `findings=24760
unique_signatures=859 by_tier: {'I': 23696, 'M': 1064}` with no mandatory/informational
line for tidy, which is what makes the gap visible. Scope of the impact: the GitHub
`Quality` workflow *does* run `tidy --gate` and `warnings --gate` over the changed
files (B2 evidence: Quality run `47935247294` reported `0 mandatory, 0 new findings
against tidy.json`; PR #97 evidence: Quality run `48422810589` step
`Changed-file clang-tidy findings` reported `files_analysed=4, findings=460,
unique_signatures=49, by_tier: {'I': 421, 'M': 39}` and then `quality gate: 0
mandatory, 0 new findings against tidy.json`), so the gap is route-specific - a
developer who validates only with `ci/local-ci.sh quality` gets a green result from
a tidy regression that CI would reject. The narrow fix is to add `--gate` to the `tidy` leg (and decide
whether `format` should stay advisory, which the B1 policy says it should); that
changes a gate and is therefore outside the B3 brief. B3-F003 is registered here and
no gate code was changed.

### Validation executed in B3

| Command | Environment | Result |
|---|---|---|
| `cmake --build build -j4 --target OpenDesignerCylindricalMoveTests OpenDesignerMoveFaceTests OpenDesignerEllipticalMoveTests OpenDesignerInvariantSplineTests OpenDesignerSplineMoveTests` | Fedora host, clang 23.1.6, existing `build/` (Release, `CMAKE_EXPORT_COMPILE_COMMANDS=ON`) | exit 0, 39/39 steps, 0 errors, 0 warnings; duration not captured |
| `ctest -j2 -R "^(cylindrical-move-geometry\|local-neighborhood-move-geometry\|cylindrical-repeated-boss-imported\|cylindrical-repeated-boss-geometry\|cylindrical-open-notch-geometry\|cylindrical-pull-gap-geometry\|cylindrical-radius-geometry\|cylindrical-independent-features\|cylindrical-boundary-follow-up-geometry\|move-face-geometry\|move-face-spline-correspondence-reuse\|elliptical-move-face-session\|cylindrical-open-notch-sessions\|obround-move-face-geometry\|elliptical-move-face-geometry\|invariant-spline-support-correspondence\|spline-move-face-geometry)$"` | Fedora host, `build/` | **17/17 PASS, 0 failed**, `Total Test time (real) = 94.10 sec` |
| `python3 tools/quality/quality.py check --changed-from origin/develop` | Fedora host against the container baseline, uncommitted B3 tree | exit 1, `1 mandatory, 0 informational findings` - the B3-F002 protected-path hash finding; `unmeasured corpus files: 9 (carried from the baseline: 9)`; version guard firing |
| `clang++ -std=c++20 -fsanitize=address,undefined /tmp/localedit-lifetime.cpp` | Fedora host lifetime probe | exit 0, clean under ASan+UBSan: reference members bound to braced-init-list and `gp_Trsf` temporaries inside a designated initializer are lifetime-extended to the `LocalEdit` object, so `.moved = {}` and `.moved = {local.target}` are safe |
| `cmake --build build -j4 --target OpenDesignerCylindricalMoveTests OpenDesignerMoveFaceTests OpenDesignerEllipticalMoveTests OpenDesignerInvariantSplineTests OpenDesignerSplineMoveTests` | Fedora host, incremental after the B3.2b body restore | exit 0, 12/12 steps, 0 errors, 0 warnings, 10.3 s |
| `ctest -j2 -R "^(...)$"` over the same 17 `finishLocal` legs | Fedora host, `build/`, B3.2b tree | **17/17 PASS, 0 failed**, `Total Test time (real) = 91.88 sec` |
| `python3 tools/quality/quality.py check --changed-from origin/develop` | Fedora host against the container baseline, B3.2b tree | exit **0**, `0 mandatory, 0 informational findings`, `scoped against 10 changed files`, `unmeasured corpus files: 9 (carried from the baseline: 9)`, version guard firing, 38.4 s |
| `cmake --build build -j4` | Fedora host, incremental at the B3.3 head `ef64929` | exit 0, 129/129 steps, 0 errors, 0 warnings, 139.897 s |
| `ci/validation.sh native` | Fedora host, own Xvfb, `ctest -j2`, full suite | run 1 exit 8, **188/189**, sole failure `151 - source-independence-revolutions-hidpi (Timeout)` at 120.13 s against `TIMEOUT 120` (`CMakeLists.txt:651`), `Total Test time (real) = 1425.26 sec` |
| `ci/validation.sh native '^source-independence-revolutions-hidpi$'` x3 | Fedora host, isolated re-runs of the timing-out leg | 3/3 Passed at 31.57 s, 32.33 s and 31.44 s |
| `ci/validation.sh native` | Fedora host, clean re-run with no concurrent container load | exit 0, **189/189 PASS**, `Total Test time (real) = 908.51 sec`, slowest leg 67.48 s |
| `ci/local-ci.sh quality` | reference container, Ubuntu clang 18.1.3, OCCT 7.9.3 | exit 0 in 1887 s: `self-tests: 34 passed, 0 failed`, `check` gate `0 mandatory, 0 informational findings` with 31 unmeasured corpus files carried, `warnings --gate` `0 mandatory, 0 new findings` with `correctness_class=0` (123 warnings / 41 unique, 13 pre-existing `no compile-database entry` failures carried), `format` advisory 216/217 files / 37184 lines, tidy report `findings=24760 unique_signatures=859 by_tier: {'I': 23696, 'M': 1064}` with **no gate verdict** (B3-F003) |
| `python3 tools/quality/quality.py selftest` | Fedora host, Python 3.15.2 | `self-tests: 34 passed, 0 failed` |
| `python3 tools/quality/quality.py --changed-from origin/develop check` | Fedora host against the container baseline, B3.3 head | exit 0, `0 mandatory, 0 informational findings`, `scoped against 10 changed files` |
| `python3 tools/quality/quality.py --path src/BRepReconstruction module` | Fedora host, clang 23.1.6 | 2 files, 42 functions, 7 classes, 7 over threshold - `finishLocal` is no longer among them; host totals are **not** comparable to the container baseline (B1-F016) |
| `python3 tools/quality/quality.py --only src/BRepReconstruction.cpp tidy` | Fedora host, clang-tidy 23.1.6 | 1 TU, 160 findings / 38 signatures, tier M 20, tier I 140 (host toolchain, not comparable to the baseline) |
| Container measurement of `src/BRepReconstruction.cpp` at `95980d2` and at HEAD | reference container, clang 18.1.3, toolchain-matched against the committed baseline | `parameters.gt_5_production` 28 → 27, `parameters.max_production` 10 → 10 (held by the untouched `EdgeBlendFeatures::changeSupport`), `classes.production` 154 → 155, `complexity.ccn_gt_15_production` 127 → 127, `nesting.gt_6_production` 25 → 25, `length.gt_80_production` 47 → 47, tidy tier M in `src/BRepReconstruction.*` 19 → 17 (`bugprone-easily-swappable-parameters` 4 → 2), tier I 430 → 430 |
| Protected-row comparison of the committed `docs/quality-baseline/metrics.json` against the container measurement at HEAD | reference container, clang 18.1.3 | all 30 baseline `certification_gate` rows present at HEAD with identical hash sets, the three B3.2-disturbed lines keeping `233 985c7cff75bc`, `242 2fb095d3064c`, `246 778862a04573` at line shifts 0, +7, +14 |
| `gh pr checks 97` / `gh run view 48422810553 --log` | GitHub Actions, `Build` workflow, `pull_request` on PR #97 head `d4a4c1c` | **pass**, job `26m33s` (run wall `26m36s`, started `2026-12-09T22:41:03Z`): `100% tests passed, 0 tests failed out of 187`, `Total Test time (real) = 1153.49 sec` |
| `gh run view 48422810589 --log` | GitHub Actions, `quality.yml` workflow, `pull_request` on PR #97 head `d4a4c1c`, Ubuntu clang 18.1.3, OCCT 7.9.3 | **pass** in `15m27s`: `self-tests: 34 passed, 0 failed`, `No-new-regressions gate against the committed baseline` → `quality gate: 0 mandatory, 0 informational findings`, `Changed-file compiler warnings` → `0 mandatory, 0 new findings against warnings.json`, `Changed-file clang-tidy findings` → `files_analysed=4, findings=460, unique_signatures=49, by_tier: {'I': 421, 'M': 39}` then `quality gate: 0 mandatory, 0 new findings against tidy.json`, `Formatting deviation on changed files` advisory `deviating_files=5, deviating_lines=3165, errors=0`; corpus `classes.production=155`, `parameters.gt_5_production=27`, `parameters.max_production=10`, `ccn_gt_15_production=127`, `nesting.gt_6_production=25`, `length.gt_80_production=47` - identical to the pinned-container B3.3 measurement, which corroborates the toolchain-matched deltas |
| `gh pr checks 97` / `gh run view 48429349758 --log` | GitHub Actions, `Build` workflow, `pull_request` on the accepted head `244c74b` (run started `2026-12-09T23:19:33Z`, finished `2026-12-09T23:47:00Z`) | **pass**, job `27m23s`: `100% tests passed, 0 tests failed out of 187`, `Total Test time (real) = 1195.03 sec`, kernel line `Open CASCADE Technology 7.9.3 (minimum 7.9.3, reference 7.9.3) from /opt/occt-7.9.3/lib/cmake/opencascade` |
| `gh run view 48429349781 --log` | GitHub Actions, `quality.yml` workflow, `pull_request` on the accepted head `244c74b`, Ubuntu clang 18.1.3, OCCT 7.9.3 | **pass** in `15m9s`: `merge base: 95980d2f16b6c02d1c067d78ec94859a319abb7e`, `changed source or test files: 5`, `self-tests: 34 passed, 0 failed`, `quality gate: 0 mandatory, 0 informational findings`, changed-file warnings `files_analysed=4, failed_files=0, correctness_class=0, open_designer_warnings=0` then `0 mandatory, 0 new findings against warnings.json`, changed-file clang-tidy `files_analysed=4, findings=460, unique_signatures=49, by_tier: {'I': 421, 'M': 39}` then `0 mandatory, 0 new findings against tidy.json`, `Formatting deviation on changed files` advisory `deviating_files=5, deviating_lines=3165, errors=0` |

Formatting of the changed regions was normalised with
`clang-format --style=file:tools/quality/config/clang-format.yaml --lines=<changed ranges> -i`
over the 5 changed files only; no whole-file or repository-wide formatting was run.
B3.2b applied no formatting inside `finishLocal`: the signature and the seven-line
alias block are the only new text there, and the body is the parent's verbatim.

### Maintainer physical acceptance (B3.5, 2026-12-10, PR #97 @ `244c74b`)

The maintainer completed the manual round against PR #97 at the accepted commit
`244c74b`: **6/6 PASS, no notes, no deviations** across checks **B3.01-B3.06**.

| Check | Result |
|---|---|
| B3.01 Planar Move Face | **PASS** |
| B3.02 Cylindrical Move | **PASS** |
| B3.03 Radial Pull | **PASS** |
| B3.04 Delete Face | **PASS** |
| B3.05 Obround | **PASS** |
| B3.06 Undo/Redo and Cancel | **PASS** |

The report to this session carried the check IDs, their labels and the results only:
no per-check procedure, no display-scaling note and no environment line. The round is
therefore recorded as **maintainer-reported**, and the scope wording below is this
repository's own mapping of the six labels onto the `finishLocal` call paths converted
in B3.2 - not maintainer-supplied text.

| Check | `finishLocal` path on record |
|---|---|
| B3.01 Planar Move Face | `movePlanarLocal`'s `certify` lambda at `src/BRepReconstruction.cpp:654`; `move-face-geometry` |
| B3.02 Cylindrical Move | `CylindricalMoveGeometry::moveLocalHole` at `src/CylindricalMoveGeometry.cpp:795`; `local-neighborhood-move-geometry`, `cylindrical-move-geometry` |
| B3.03 Radial Pull | `resizeRadiusCertified` at `src/CylindricalMoveGeometry.cpp:1662`; `cylindrical-radius-geometry`, `cylindrical-pull-gap-geometry` |
| B3.04 Delete Face | `CylindricalMoveGeometry::removeBoundaryFeature` (`src/CylindricalMoveGeometry.cpp:1549`, reached from `src/DeleteFaceGeometry.cpp:241`) → `moveLocalNotch` (1159), `moveBoundaryBoss` (1301), `reconstructPlanarRimHole` (968) → `finishCylindricalRemoval` (1025) |
| B3.05 Obround | Move Face on the obround fixture: `tests/ObroundMoveFaceTest.cpp`, `obround-move-face-geometry` |
| B3.06 Undo/Redo and Cancel | the session lifecycle over the same paths: OK/Enter commits exactly one Undo step, Cancel/Escape commits none, Part identity, colour, placement and browser position preserved |

**Coverage gap to keep in view:** the elliptical-cap call site
(`src/BRepInvariantExtrusion.cpp:185`, `moveEllipticalCap`) is the only converted
production site with **no** check ID in this round; it remains covered by the automated
`elliptical-move-face-session` and `elliptical-move-face-geometry` legs only.

**What the round closes, and what it does not.** It closes the package's outstanding
manual acceptance requirement for the six paths above on the maintainer's desktop, so
package B3 is **accepted for delivery**. It does not close: HiDPI/200% observation of
those paths (the report carries no scaling note), the reference-container sanitizer
suite, the opt-in `viewport-pixel-scaling-framebuffer` and `move-face-box-shadow-observation`
legs, the CI-gated `command-panel-cross-screen` and `experimental-whole-section-lines`
legs, findings **B3-F001** and **B3-F003**, or the `src/EdgeBlendFeatures.cpp`
deferral. PR #97 subsequently merged at `a662322`. B3-Q1.7 corrects the two Q1 masking
findings (digit separators and bare line comments), with 60/60 selftests passing and
all seven committed revision-2 protected inventories unchanged; see
`LOCAL_AI_PROGRESS.md` §48. No baseline migration or gate change was required.

### Remaining limitations after B3

- B3-F002 is closed on this branch by the B3.2b alias restore, not by baseline
  regeneration: the changed-file gate exits 0 and the four committed baselines stay
  untouched. The version-guard banner still fires on the Fedora host because its
  analyzer versions differ from the container baseline (B1-F016); it is informational
  and does not affect the exit code.
- B3-F001 is closed on this branch by B3-Q1.4 (detector revision 2 in
  `tools/quality/boundaries.py`) and B3-Q1.5 (the four gate baselines regenerated in the
  pinned reference container): the mandatory gate now sees `1.e-N` literals,
  `BRep_Tool::Tolerance` and `Precision::` constants - 408 `geometric_tolerance` rows in
  53 files - with test thresholds inventoried in `test_tolerance` (844 rows, additions
  informational) and prose in `tolerance_prose` (50 rows, informational in both directions).
  `develop` still carries the v1 detector with the v1 baselines, so it stays self-consistent
  until this branch lands; the two revisions must never be mixed, which `gate.py` enforces
  with exit 2.
- B3-F003 is closed locally by B3-Q2.4 (2026-12-12): the approved tidy-only flag
  change in `25776b9` passed the reference-container quality route with an explicit
  **0 mandatory / 0 new** tidy verdict, 60 engine selftests and eight runner
  integration cases. Full-corpus scope, historical debt policy, status propagation
  and advisory formatting are preserved. Baseline JSONs are unchanged; header-only
  analysis remains deferred to B3-Q3. See §49 of `LOCAL_AI_PROGRESS.md`.
- **Corrected by B3.3 (2026-12-09):** the 17 targeted legs were not the whole
  evidence base. B3.3 ran the full native suite (**189/189 PASS**, `908.51 s`), the
  reference-container quality route (exit 0, self-tests 34/34, both gated legs at
  0 mandatory / 0 new) and `quality.py selftest` (34/34). Still not run: the
  sanitizer suite, the opt-in and CI-gated legs listed in `docs/ROADMAP.md`, and
  every manual GUI (Fedora KDE/Wayland, HiDPI) check.
- **Closed for the six `finishLocal` paths by B3.5 (2026-12-10):** the manual-GUI
  sentence above held until the maintainer's physical round recorded in this section's
  acceptance block - **6/6 PASS across B3.01-B3.06** at head `244c74b`, no notes. The
  sanitizer suite, the opt-in and CI-gated legs, HiDPI/200% observation of those paths
  and any manual observation of the elliptical-cap site stay unexecuted.
- `LocalEdit` borrows caller-owned objects, so a caller must not keep it across a
  call that can replace or destroy those objects; the header comment states this, and
  no compile-time enforcement exists.
- `src/EdgeBlendFeatures.cpp` (`certifyFillet`/`certifyChamfer`, the rest of the
  planned B3 row in `docs/REFACTORING_PLAN.md` §8.4) is **deferred**, not part of B3:
  no B3 commit touches it, and its `changeSupport` signature is what keeps
  `parameters.max_production` at 10 in the container corpus.
