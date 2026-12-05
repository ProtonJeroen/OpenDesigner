# Code Quality & Architecture Audit — plan, methodology and acceptance criteria

Status: **A1 complete (this document and `docs/CODING_STANDARDS.md`). A2 complete
(`docs/ARCHITECTURE_AUDIT.md`). A3 complete (`docs/CODE_QUALITY_BASELINE.md`). A4 complete
(`docs/REFACTORING_PLAN.md`). Implementation package B0 delivered and accepted for delivery
(§11, PR #93, not merged); B1–B10 not started.**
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

**B0-F002 — `timeout N podman run` bounds only the client (mitigated).** The container keeps
running after the client is killed, which is how the 26-hour leftovers arose and why the
interrupted diagnostic in this session appeared to stall for hours. `ci/validation.sh` now
bounds the run with `OPENDESIGNER_VALIDATION_CONTAINER_TIMEOUT` (default 5400 s) and issues
`podman stop --time=5` on the named container (`OPENDESIGNER_CI_CONTAINER_NAME`) when the
bound is hit.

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
