# Code Quality & Architecture Audit — plan, methodology and acceptance criteria

Status: **A1 complete (this document and `docs/CODING_STANDARDS.md`). A2 complete
(`docs/ARCHITECTURE_AUDIT.md`). A3 not started.**
Phase A3 begins only on explicit maintainer approval.

- Branch: `audit/v0.5.7-a1-coding-standards`, baseline `develop` @ `2198cc7` (PR #88 merged).
- A2 branch: `audit/v0.5.7-a2-architecture-analysis`, baseline `develop` @ `b8d7a50` (PR #89
  merged). A2 deliverable is `docs/ARCHITECTURE_AUDIT.md`; the plan originally named it
  `docs/CODE_QUALITY_ARCHITECTURE.md`. The delivered name is authoritative — see the
  Phase A2 record in section 8.
- A1 is documentation-only: no source file, no `CMakeLists.txt`, no test, no tolerance and
  no certification gate was touched.
- Every tool state below was measured in this session on the Fedora 45 host. Nothing was
  installed.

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

## 3. Tool inventory (measured, this session)

Host: Fedora 45. GCC 16.2.1, clang/clang++ 23.1.6, CMake 4.3.0, Ninja 1.13.2, GNU Make 4.4.1,
Qt 6.11.2, OpenCASCADE 7.9.3 at `/usr/include/opencascade` + `/usr/lib64/cmake/opencascade`.

| Tool | State | Version / note | Audit use |
|---|---|---|---|
| `clang-tidy` | **present** | LLVM 23.1.6 | A3 static-analysis baseline |
| `clang-format` | **present** | LLVM 23.1.6 | A3 diff-only formatting baseline, A5 per-file adoption |
| `gcov` | **present** | GCC 16.2.1 | A3/A6 coverage |
| `llvm-cov`, `llvm-profdata` | **present** | LLVM 23.1.6 | A3/A6 coverage with clang builds |
| `python3` + `clang` (libclang) + `pycparser` | **present** | Python 3.15.2 | A2 dependency/coupling graph, A3 metrics without extra installs |
| `cppcheck` | **missing** | — | A3 second opinion; needs approval to install |
| `lizard` | **missing** | — | A3 complexity/duplication metrics; needs approval to install |
| `doxygen` | **missing** | — | A4 documentation gate; needs approval to install |
| `astyle`, `include-what-you-use`, `oclint`, `radon`, `gcovr`, `lcov`, `genhtml`, `ccache` | **missing** | — | Not required; alternatives listed below |
| `gcovr` / `lcov` | **missing** | — | Coverage reported through `gcov`/`llvm-cov` directly |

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

### 4.4 Static-analysis recipe (A3)

```sh
clang-tidy -p build-audit -q \
  --checks='-*,performance-*,modernize-*,readability-*,bugprone-*,cert-*,nullability' \
  --header-filter='src/.*' $(git ls-files 'src/*.cpp')
```

The check list is **proposed**, not enabled in the build. A3 records the count per check so
A4 can rank findings; nothing is auto-fixed (`-fix` is never used in A2–A4).

### 4.5 Formatting recipe (A3, diff-only)

```sh
clang-format --style=file:"$AUDIT_SCRATCH/proposal-clang-format.yaml" --dry-run -W \
  $(git ls-files 'src/*.h' 'src/*.cpp' 'tests/*.cpp') | wc -l
# $AUDIT_SCRATCH is the session scratchpad: the proposed style file lives there in A3,
# it is not added to the repository until A5 gets explicit approval.
```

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
| Gate | A3 does not fix anything. A finding that tempts a fix is recorded for A4 |

### A4 — Findings, Priorities and Refactoring Roadmap

| Item | Detail |
|---|---|
| Deliverables | `docs/CODE_QUALITY_FINDINGS.md`: ranked findings with severity, blast radius, owning phase, and the exact test that guards each change |
| Method | Rank A3 measurements against the thresholds in `docs/CODING_STANDARDS.md` section 11 |
| Acceptance criteria | **A4.1** Each finding has: ID, file(s), measured metric, threshold, risk class, proposed change, guarding test. **A4.2** Findings are ranked by (risk to geometry semantics ↓, maintainability gain ↓). **A4.3** A "do not touch" list is explicit: certification gates, tolerances, kernel policy, OCCT naming. **A4.4** The documentation/licensing wording question raised in A1 is recorded for maintainer review. **A4.5** The roadmap names the concrete A5 work packages, each ≤ ~400 source lines, each independently revertable. |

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

## 7. Known risks and limitations carried into A2

1. **No Lizard, no cppcheck.** The Python fallbacks approximate CCN and duplication. If the
   maintainer approves installation (Fedora: `dnf install cppcheck`, `pip install lizard`),
   A3 records both the fallback and the official numbers side by side.
2. **GCC sanitizers do not link on this host** (A1-S1). The clang++ path is the local
   workaround; the container path is the reproducible one.
3. **No Doxygen.** Documentation coverage is assessed by manual sampling in A2, not by a
   generated report.
4. **Coverage tooling is raw** (`gcov`/`llvm-cov`, no `gcovr`/`lcov`), so coverage is
   reported as a percentage plus a per-file table rather than HTML.
5. **GUI-dependent behaviour is not measurable headlessly.** D3 (mixed-DPI multi-monitor)
   stays open; the audit does not close it.
6. **`CadViewport.cpp` at 3,437 lines** is the single largest maintainability risk and the
   most expensive A5 package; it is deliberately scheduled last.
7. **Warning-free build is unknown.** With zero `target_compile_options` in the build, the
   true warning count is unmeasured until A3.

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
