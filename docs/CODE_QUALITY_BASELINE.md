# OpenDesigner — Code Quality Baseline (Phase A3)

Snapshot date **2026-12-04**. Worktree `/home/Jeroen/OpenDesigner-develop`, branch
`audit/v0.5.7-a3-static-analysis-baseline`, baseline commit `24ec77a`
(= `origin/develop` = merge of PR #90, Phase A2). Every number in this document was
**produced by a command executed in this session**; the commands are printed next to
each result. Nothing here is estimated, interpolated or carried over from another
session. Phase A3 changed no functional source file, no test body, no `CMakeLists.txt`
and no tolerance, certification gate or kernel policy.

This is the quantitative counterpart to `docs/ARCHITECTURE_AUDIT.md` (A2). It is the
before-snapshot that Phase A5 must be measured against.

---

## 1. Executive summary

1. **The codebase is smaller than its reputation.** 110 production files, 24,898 physical
   lines (22,993 code lines) and 88 test files, 27,343 lines (25,582 code). Test code
   outweighs production code 1.10:1 by line count — a genuine strength.
2. **Complexity is concentrated, not diffuse.** Of 954 production functions, the median
   function is 9 lines with cyclomatic complexity 3 and nesting depth 2. The whole
   distribution is healthy; the tail is not. 47 functions exceed 80 lines, 87 exceed
   complexity 15, 105 exceed depth 6, 27 take more than 5 parameters.
3. **Three files carry the load.** `src/CadViewport.cpp` (3,437 lines),
   `src/CylindricalMoveGeometry.cpp` (1,727) and `src/BRepReconstruction.cpp` (1,189) are
   the only files over 1,000 lines. Together they hold 6,353 of the 24,898 production
   lines — 25.5 % of production code in three translation units.
4. **Verbatim duplication is small.** The approved A1 §4.2 metric reports 15 cross-file
   duplicate windows (348 lines) out of 52,241, and 94 % of those hits are the
   `friend struct …Test;` block shared by `src/CadViewport.h` and `src/MainWindow.h`
   plus identical `#include` blocks in test files. The "duplication hotspots" named in
   the A3 brief are 6-line *structural* echoes of validation and commit sequences, not
   copy-pasted algorithms. A2's "similar but not duplicated" conclusion is confirmed
   quantitatively.
5. **The compiler is quiet.** With `-Wall -Wextra -Wpedantic` on GCC 16.2.1 the whole
   project yields **172 unique diagnostics** (129 in tests, 40 in `src/`, 3 in `tools/`),
   and clang++ 23.1.6 over the 60 production translation units yields **21**, all
   stylistic: missing field initialisers, misleading indentation, one unused variable.
   **No correctness-class warning was found.** A1-W1 is reconfirmed and now quantified.
6. **clang-tidy is noisy and must be filtered before it is usable.** 11,139 unique
   findings across 109 files, of which the top four checks account for 8,262
   (braces-around-statements, identifier-length, trailing-return-type, magic-numbers)
   — all of which conflict with established project conventions. The correctness-class
   checks produced 166 `bugprone-unchecked-optional-access` hits that are structural
   false positives but point at a real implicit invariant, and 67
   `bugprone-std-exception-baseclass` hits that are **false positives against OCCT**
   (`Standard_Failure` does not derive from `std::exception`).
7. **Sanitizers are feasible through Clang, and the run is not report-free.** The Fedora
   GCC libasan link failure (A1-S1) is worked around by the Clang route: an isolated
   `build-san` with `-fsanitize=address,undefined` built in 816.6 s. A3 reported
   "zero ASan, UBSan or LeakSanitizer reports"; **that claim was under-evidenced and is
   corrected in Phase B0** (`docs/CODE_QUALITY_AUDIT.md` §11, finding B0-F003): A3 grepped
   only the console log, and `--output-on-failure` echoes failing tests only, so
   diagnostics from the passing tests were never in the file. The B0 re-run, read from
   `build-san/Testing/Temporary/LastTest.log`, finds **0 AddressSanitizer errors**,
   **93 UndefinedBehaviorSanitizer pairs inside OCCT's own `libTKMesh`/`NCollection_TListNode`
   path** and **140 LeakSanitizer reports dominated by process-lifetime OCCT singletons**.
   The A3 test-outcome numbers stand: 186 of 188 green, and the two
   `command-panel-positioning` failures reproduce identically in the unsanitised control
   build, so they are not sanitizer-induced. B0 re-measured the suite as 184/188 with
   four `***Timeout` legs caused by sanitizer CPU overhead (B0-F004), not by defects.
8. **Coverage is high on lines and mediocre on branches.** Production `src/`:
   **93.82 % line, 77.63 % branch, 94.92 % function**. Branch coverage is the honest
   weak number: 4,406 of 19,698 production branches are never taken. Those are
   predominantly the refusal and fallback paths that the architecture principles
   require, so they are the highest-value gap in the whole audit.
9. **The CadViewport hub is a C++ visibility hub, not a dependency hub.** 23 files
   include `src/CadViewport.h`, but 21 of them exist *only* to define
   `CadViewport::` member functions out of class; `src/MainWindow.cpp` is the only real
   consumer. The include graph stays acyclic (207 edges, 91 nodes). A2-F001 is reframed,
   not closed.
10. **Formatting drift is total, not partial.** Re-measured with the A1 §4.5 recipe
    (minus the `-W` flag, which clang-format 23.1.6 rejects): 68,409 drift lines over
    143 of 198 files. The project has never been clang-format-clean, so "adopt
    clang-format" is a policy decision for A4, not a cleanup task.

---

## 2. Methodology

### 2.1 Corpus definition

| Category | Files | Physical lines | Code lines (non-comment, non-blank) |
|---|---|---|---|
| Production `src/` | 110 | 24,898 | 22,993 |
| Test `tests/` | 88 | 27,343 | 25,582 |
| **Total measured** | 198 | 52,241 | 48,575 |

Corpus command: `git ls-files 'src/*.h' 'src/*.cpp' 'tests/*.cpp'` → 198 paths.
Excluded by construction: `tools/` (1 file, measured separately in coverage only),
`build*/` trees, `docs/`, and third-party code — Open CASCADE and Qt are consumed as
system packages (`/usr/lib64/cmake/opencascade`, Qt 6.11.2) and contribute no source
to this repository, so there is no vendored code to separate.

### 2.2 Tool versions (measured, not assumed)

| Tool | Version | Role in A3 |
|---|---|---|
| `g++` | GCC 16.2.1 | warning baseline build `build-audit` |
| `clang++` | 23.1.6 (Fedora `23.1.6-1.fc45`) | warning pass, sanitizers, coverage |
| `clang-tidy` | 23.1.6 | static analysis |
| `clang-format` | 23.1.6 | formatting drift re-measurement |
| `cmake` / `ctest` | 4.3.0 | isolated analysis build trees |
| `ninja` | 1.13.2 | build driver |
| `python3` + `libclang` | Python 3.15.2, libclang present (no `__version__` attribute) | metrics engine |
| `llvm-profdata` / `llvm-cov` | 23.1.6 | coverage aggregation and report |
| `xvfb-run` | X virtual framebuffer, `-screen 0 1600x1200x24` | headless GUI tests |
| Open CASCADE | 7.9.3 | policy unchanged; only used as a dependency |
| Qt | 6.11.2 | only used as a dependency |

**Not available on this host, and therefore not used:** `cppcheck`, `lizard`,
`doxygen`, `gcovr`, `lcov`, `genhtml`, `astyle`, `include-what-you-use`, `oclint`.
Nothing was installed (A3.7). Lizard's absence is why the metrics engine is a
libclang AST walk rather than a line heuristic — see §3.

### 2.3 Isolated build trees

Three build trees were created for this phase and **none of them is tracked by git**:

| Tree | Purpose | Configure |
|---|---|---|
| `build-audit` | warning baseline + clang-tidy compilation database | `-DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic"` |
| `build-san` | ASan + UBSan + LeakSanitizer | Clang, `-fsanitize=address,undefined -fno-omit-frame-pointer -g` |
| `build-cov` | LLVM instrumentation-profile coverage | Clang, `-fprofile-instr-generate -fcoverage-mapping -O0 -g` |

The normal development tree `build/` was left untouched. No production compiler
options were changed, and `-Werror` was never used.

### 2.4 Reproducible commands

```bash
# 0. Compilation database for the analysis builds (never the dev tree)
cmake -S /home/Jeroen/OpenDesigner-develop -B build-audit -G Ninja \
      -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DOPENDESIGNER_BUILD_TESTS=ON \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic"
ninja -C build-audit -j2          # 903.6 s, rc=0, 417 TU instances

# 1. Metrics engine (libclang AST walk) — see a3-metrics.json / a3-tables.json
LC_ALL=C python3 a3-metrics.py

# 2. Duplication, approved A1 §4.2 metric plus a code-only sweep
LC_ALL=C python3 a3-duplication.py            # a3-duplication.json
LC_ALL=C python3 a3-duplication-sweep.py      # a3-duplication-sweep.json

# 3. clang++ warning pass over the 60 production TUs, reusing build-audit's CDB
LC_ALL=C python3 a3-clang-warn.py             # a3-warnings-clang.json

# 4. clang-tidy, two runs of 30 TUs, -P2
xargs -P2 -a tidy-set-a.txt -I{} clang-tidy -p /home/Jeroen/OpenDesigner-develop/build-audit \
  --checks='-*,performance-*,modernize-*,readability-*,bugprone-*,cert-*,nullability' \
  --header-filter='src/.*' {}

# 5. clang-format drift (note: no -W, see §8)
git ls-files 'src/*.h' 'src/*.cpp' 'tests/*.cpp' > a3-fmt-files.txt
xargs -P2 -a a3-fmt-files.txt -I{} clang-format --style=file:a3-clang-format.yaml --dry-run {}

# 6. Sanitizers
cmake -S /home/Jeroen/OpenDesigner-develop -B build-san -G Ninja \
      -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DOPENDESIGNER_BUILD_TESTS=ON \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_COMPILER=clang++ \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
      -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
ninja -C build-san -j2            # 816.6 s, rc=0, 532 targets
cd build-san && ASAN_OPTIONS=detect_leaks=1:halt_on_error=0:abort_on_error=0 \
  UBSAN_OPTIONS=print_stacktrace=1 \
  xvfb-run -a --server-args="-screen 0 1600x1200x24" ctest -j2 -T test --output-on-failure

# 7. Coverage
cmake -S /home/Jeroen/OpenDesigner-develop -B build-cov -G Ninja \
      -DOPENDESIGNER_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_CXX_COMPILER=clang++ \
      -DCMAKE_CXX_FLAGS="-fprofile-instr-generate -fcoverage-mapping -O0 -g -fno-omit-frame-pointer" \
      -DCMAKE_EXE_LINKER_FLAGS="-fprofile-instr-generate"
ninja -C build-cov -j2            # 479.8 s, rc=0
cd build-cov && LLVM_PROFILE_FILE=/home/Jeroen/OpenDesigner-develop/build-cov/prof/%p-%m.profraw \
  ASAN_OPTIONS= UBSAN_OPTIONS= \
  xvfb-run -a --server-args="-screen 0 1600x1200x24" ctest -j2 -T test --output-on-failure
llvm-profdata merge -sparse build-cov/prof/*.profraw -o build-cov/prof/merged.profdata
llvm-cov report <one -object per executable in build-cov> -ignore-not-found
```

### 2.5 Recipe corrections discovered while executing the approved plan

These are measurement-infrastructure findings, recorded so A5 does not repeat them.

| Finding | Detail |
|---|---|
| A3-F001 | `clang-tidy --compile-commands-dir` is **rejected** by clang-tidy 23.1.6. The working flag is `-p <build-path>`. |
| A3-F002 | `run-clang-tidy` rejects `--header-filter`; the parallel invocation had to be built with `xargs -P2` over an explicit TU list. |
| A3-F003 | `clang-format --dry-run -W` is **rejected** by clang-format 23.1.6 (`Unknown command line argument '-W'`). The A1 §4.5 recipe must drop `-W`; `--dry-run` alone already prints the diff. |
| A3-F004 | A clang-tidy run without a compilation database is silently useless: the first attempt logged `Could not auto-detect compilation database` and 30 `clang-diagnostic-error: 'TopoDS_Shape.hxx' file not found`, then produced **15,472** findings that are parse artefacts, not code findings. Those logs were discarded, not reported. |
| A3-F005 | Translation-unit multiplication: `src/CadViewport.cpp` is compiled into several targets, so a whole-project warning or tidy pass sees the same source line repeatedly. 417 TU instances for 198 files; clang-tidy reported "Processing file" 73 times for 30 paths. All headline counts in this document are **deduplicated unique findings**, with the raw/duplicate ratio stated. |

---

## 3. Corpus and size baseline

Function inventory: **2,084 functions total = 954 production + 1,130 test**.
Class inventory: 251 classes/structs.

| Measure | Production | Test |
|---|---|---|
| Files | 110 | 88 |
| Physical lines | 24,898 | 27,343 |
| Code lines | 22,993 | 25,582 |
| Functions | 954 | 1,130 |
| Mean function length | 20.93 | 21.24 |

Files over 1,000 physical lines: `src/CadViewport.cpp` 3,437, `src/CylindricalMoveGeometry.cpp`
1,727, `src/BRepReconstruction.cpp` 1,189. Files over 500 lines: 13.

---

## 4. Complexity baseline

### 4.1 Distributions (production, 954 functions)

| Metric | n | median | p90 | p99 | max | mean |
|---|---|---|---|---|---|---|
| Function lines | 954 | 9 | 53 | 160 | 542 | 20.93 |
| Cyclomatic complexity | 954 | 3 | 15 | 47 | 73 | 5.97 |
| Max nesting depth | 954 | 2 | 7 | 12 | 14 | 3.19 |
| Parameter count | 954 | 1 | 4 | 7 | 10 | 1.77 |

Test functions (1,130): lines median 5 / p90 67 / p99 189 / max 343 / mean 21.24;
complexity median 1 / p90 5 / p99 23 / max 75 / mean 2.74; depth median 1 / p90 5 /
p99 9 / **max 59** / mean 2.33; parameter max 12.

Reading: the median production function is small and flat. The audit target is the
upper decile, not the codebase.

### 4.2 Breach counts against `docs/CODING_STANDARDS.md` thresholds

| Threshold | Production functions | Share |
|---|---|---|
| > 80 lines | 47 | 4.9 % |
| cyclomatic complexity > 15 | 87 | 9.1 % |
| nesting depth > 6 | 105 | 11.0 % |
| parameters > 5 | 27 | 2.8 % |

Per `docs/CODING_STANDARDS.md` §3 these are *review triggers*, not defects. 47 + 87 +
105 breaches over 954 functions is a tail, and the same function usually breaches
several thresholds at once (the top-30 list below shows the overlap).

### 4.3 The 30 most complex production functions

Ranked by cyclomatic complexity. `CCN` is cyclomatic complexity; the final column is the line range in the file.

| Function | File | Lines | CCN | Depth | Params | Range |
|---|---|---|---|---|---|---|
| moveFeature | src/CylindricalMoveGeometry.cpp | 291 | 73 | 11 | 4 | 70-360 |
| SketchProfileValidation::validate | src/SketchProfileValidation.cpp | 265 | 68 | 14 | 3 | 179-443 |
| moveSelected | src/CylindricalMoveGeometry.cpp | 167 | 61 | 12 | 4 | 396-562 |
| moveWithExterior | src/CylindricalMoveGeometry.cpp | 152 | 59 | 9 | 6 | 569-720 |
| CadViewport::mousePressEvent | src/CadViewport.cpp | 209 | 58 | 13 | 1 | 2788-2996 |
| reconstructPlanarRimHole | src/CylindricalMoveGeometry.cpp | 165 | 58 | 9 | 8 | 818-982 |
| MainWindow::MainWindow | src/MainWindow.cpp | 542 | 58 | 11 | 1 | 31-572 |
| PlanarFaceDeletion::rebuild | src/PlanarFaceDeletion.cpp | 201 | 50 | 12 | 4 | 58-258 |
| Construction::build | src/ConstructionGeometry.cpp | 129 | 49 | 10 | 3 | 233-361 |
| References::resolve | src/ReferenceGeometry.cpp | 96 | 49 | 11 | 4 | 67-162 |
| resizeRadiusCertified | src/CylindricalMoveGeometry.cpp | 114 | 47 | 10 | 3 | 1537-1650 |
| moveLocalNotch | src/CylindricalMoveGeometry.cpp | 145 | 43 | 9 | 5 | 1034-1178 |
| CadViewport::previewMoveFace | src/MoveFace.cpp | 171 | 43 | 8 | 1 | 426-596 |
| BRepReconstruction::rebuildPlanar | src/BRepReconstruction.cpp | 160 | 41 | 9 | 5 | 1030-1189 |
| CadViewport::editSketchCurve | src/SketchCurveEditor.cpp | 91 | 38 | 8 | 2 | 18-108 |
| readSketches | src/NativeDocument.cpp | 74 | 36 | 11 | 4 | 314-387 |
| SketchCurveOperations::split | src/SketchCurveOperations.cpp | 88 | 35 | 11 | 3 | 587-674 |
| EdgeBlendFeatures::decode | src/EdgeBlendFeatures.cpp | 39 | 34 | 10 | 1 | 562-600 |
| NativeDocumentStorage::load | src/NativeDocument.cpp | 81 | 34 | 8 | 3 | 527-607 |
| moveBoundaryBoss | src/CylindricalMoveGeometry.cpp | 115 | 33 | 7 | 7 | 1183-1297 |
| CadViewport::refreshSketchConstruction | src/SketchConstructionTools.cpp | 83 | 33 | 12 | 1 | 62-144 |
| BRepReconstruction::movePlanarLocal | src/BRepReconstruction.cpp | 108 | 31 | 9 | 6 | 586-693 |
| ProvisionalBoxPreview::boxShape | src/ProvisionalBoxPreview.h | 48 | 31 | 6 | 4 | 37-84 |
| SketchCurveOperations::trim | src/SketchCurveOperations.cpp | 92 | 31 | 14 | 4 | 309-400 |
| SketchCurveOperations::extend | src/SketchCurveOperations.cpp | 88 | 31 | 8 | 4 | 419-506 |
| Sketch::nearestPoint | src/SketchSnapping.cpp | 56 | 31 | 7 | 2 | 182-237 |
| measure | src/BRepMeasurement.cpp | 87 | 30 | 10 | 6 | 114-200 |
| BRepReconstruction::canonicalizeCylindricalCarriers | src/BRepReconstruction.cpp | 169 | 30 | 7 | 2 | 353-521 |
| moveLocalBoss | src/CylindricalMoveGeometry.cpp | 117 | 30 | 8 | 5 | 1299-1415 |
| CadViewport::refreshProfileSweep | src/SketchProfileExtrusionTools.cpp | 66 | 30 | 9 | 0 | 148-213 |

### 4.4 The 30 longest production functions

Ranked by function length. Functions already in the complexity table are repeated here for completeness.

| Function | File | Lines | CCN | Depth | Range |
|---|---|---|---|---|---|
| MainWindow::MainWindow | src/MainWindow.cpp | 542 | 58 | 11 | 31-572 |
| moveFeature | src/CylindricalMoveGeometry.cpp | 291 | 73 | 11 | 70-360 |
| SketchProfileValidation::validate | src/SketchProfileValidation.cpp | 265 | 68 | 14 | 179-443 |
| CadViewport::mousePressEvent | src/CadViewport.cpp | 209 | 58 | 13 | 2788-2996 |
| PlanarFaceDeletion::rebuild | src/PlanarFaceDeletion.cpp | 201 | 50 | 12 | 58-258 |
| CadViewport::updateSelectedFaceArrow | src/CadViewport.cpp | 181 | 29 | 12 | 2997-3177 |
| CadViewport::previewMoveFace | src/MoveFace.cpp | 171 | 43 | 8 | 426-596 |
| BRepReconstruction::canonicalizeCylindricalCarriers | src/BRepReconstruction.cpp | 169 | 30 | 7 | 353-521 |
| moveSelected | src/CylindricalMoveGeometry.cpp | 167 | 61 | 12 | 396-562 |
| reconstructPlanarRimHole | src/CylindricalMoveGeometry.cpp | 165 | 58 | 9 | 818-982 |
| BRepReconstruction::rebuildPlanar | src/BRepReconstruction.cpp | 160 | 41 | 9 | 1030-1189 |
| CadViewport::importDocumentSnapshot | src/CadViewport.cpp | 153 | 15 | 5 | 1733-1885 |
| moveWithExterior | src/CylindricalMoveGeometry.cpp | 152 | 59 | 9 | 569-720 |
| cylinderSilhouettes | src/SketchProjection.cpp | 151 | 14 | 9 | 281-431 |
| moveLocalNotch | src/CylindricalMoveGeometry.cpp | 145 | 43 | 9 | 1034-1178 |
| SketchProfileBuilder::build | src/SketchProfileBuilder.cpp | 134 | 20 | 14 | 120-253 |
| Construction::build | src/ConstructionGeometry.cpp | 129 | 49 | 10 | 233-361 |
| SupportDescriptor::invariantSpline | src/BRepInvariantSupport.cpp | 118 | 29 | 6 | 113-230 |
| CadViewport::calculateBoolean | src/BooleanOperations.cpp | 117 | 26 | 7 | 234-350 |
| CadViewport::CadViewport | src/CadViewport.cpp | 117 | 16 | 5 | 122-238 |
| moveLocalBoss | src/CylindricalMoveGeometry.cpp | 117 | 30 | 8 | 1299-1415 |
| moveBoundaryBoss | src/CylindricalMoveGeometry.cpp | 115 | 33 | 7 | 1183-1297 |
| resizeRadiusCertified | src/CylindricalMoveGeometry.cpp | 114 | 47 | 10 | 1537-1650 |
| CadViewport::pickReference | src/ReferencePicking.cpp | 113 | 21 | 8 | 48-160 |
| CadViewport::applyPrimitivePull | src/CadViewport.cpp | 109 | 22 | 7 | 2357-2465 |
| BRepReconstruction::movePlanarLocal | src/BRepReconstruction.cpp | 108 | 31 | 9 | 586-693 |
| CadViewport::pullSelectedFace | src/CadViewport.cpp | 107 | 17 | 5 | 1149-1255 |
| CadViewport::closeCommandSession | src/CadViewport.cpp | 105 | 16 | 4 | 480-584 |
| SketchCurveOperations::intersect | src/SketchCurveOperations.cpp | 98 | 25 | 11 | 158-255 |
| CommandPanelPositioner::eventFilter | src/CommandPanelPositioner.cpp | 97 | 11 | 6 | 243-339 |

### 4.5 The 20 largest production files

| File | Physical lines | Code lines |
|---|---|---|
| `src/CadViewport.cpp` | 3437 | 3232 |
| `src/CylindricalMoveGeometry.cpp` | 1727 | 1629 |
| `src/BRepReconstruction.cpp` | 1189 | 1048 |
| `src/CadViewport.h` | 943 | 864 |
| `src/MainWindow.cpp` | 747 | 722 |
| `src/SketchProjection.cpp` | 718 | 663 |
| `src/SketchCurveOperations.cpp` | 684 | 641 |
| `src/MoveFace.cpp` | 653 | 607 |
| `src/FaceOperations.cpp` | 640 | 531 |
| `src/NativeDocument.cpp` | 607 | 579 |
| `src/EdgeBlendFeatures.cpp` | 601 | 568 |
| `src/ConstructionTools.cpp` | 573 | 550 |
| `src/SelectionContext.cpp` | 548 | 529 |
| `src/SketchProfileValidation.cpp` | 444 | 431 |
| `src/BooleanOperations.cpp` | 439 | 410 |
| `src/BRepCertification.cpp` | 416 | 399 |
| `src/SketchDrawing.cpp` | 398 | 388 |
| `src/ConstructionGeometry.cpp` | 362 | 356 |
| `src/SketchSnapping.cpp` | 347 | 343 |
| `src/CommandPanelPositioner.cpp` | 339 | 297 |

### 4.6 The most complex test functions

Ranked by cyclomatic complexity within `tests/`.

| Function | File | Lines | CCN | Depth | Range |
|---|---|---|---|---|---|
| main | tests/NativeDocumentTest.cpp | 189 | 75 | 7 | 97-285 |
| main | tests/SelectionContextTest.cpp | 67 | 59 | 59 | 529-595 |
| main | tests/MoveFaceTest.cpp | 73 | 45 | 35 | 3268-3340 |
| CylindricalMoveFaceSessionTest::slopedPlane | tests/CylindricalMoveFaceSessionTest.cpp | 92 | 37 | 8 | 233-324 |
| SectionExperiment::consumeEvidence | tests/experimental/SectionEvidenceConsumer.cpp | 85 | 36 | 7 | 54-138 |
| DeleteFaceTest::slopedOpening | tests/DeleteFaceTest.cpp | 110 | 31 | 7 | 370-479 |
| DeleteFaceTest::boundarySession | tests/DeleteFaceTest.cpp | 97 | 29 | 6 | 480-576 |
| main | tests/FilletGeometryTest.cpp | 185 | 29 | 10 | 25-209 |
| MoveFaceTest::splineDocument | tests/MoveFaceTest.cpp | 144 | 26 | 11 | 182-325 |
| MoveFaceTest::provisionalBox | tests/MoveFaceTest.cpp | 309 | 26 | 8 | 1856-2164 |
| CadViewportPullTest::runBoundaryGaps | tests/CadViewportPullTest.cpp | 35 | 24 | 7 | 555-589 |
| SectionExperiment::verify | tests/experimental/SectionVerifier.cpp | 69 | 23 | 7 | 71-139 |
| main | tests/experimental/PlanarSweepClearanceExperiment.cpp | 257 | 21 | 6 | 79-335 |
| CylindricalMoveFaceSessionTest::rotatedHole | tests/CylindricalMoveFaceSessionTest.cpp | 82 | 20 | 7 | 325-406 |
| CylindricalMoveFaceSessionTest::openNotchSession | tests/CylindricalMoveFaceSessionTest.cpp | 114 | 19 | 5 | 517-630 |

Ranked by length within `tests/`.

| Function | File | Lines | CCN | Range |
|---|---|---|---|---|
| MoveFaceTest::provisionalPlacement | tests/MoveFaceTest.cpp | 343 | 11 | 1513-1855 |
| geometry | tests/FaceTransformTest.cpp | 323 | 15 | 268-590 |
| MoveFaceTest::provisionalBox | tests/MoveFaceTest.cpp | 309 | 26 | 1856-2164 |
| MoveFaceTest::ui | tests/MoveFaceTest.cpp | 270 | 5 | 2727-2996 |
| main | tests/experimental/PlanarSweepClearanceExperiment.cpp | 257 | 21 | 79-335 |
| CadViewportPullTest::run | tests/CadViewportPullTest.cpp | 251 | 1 | 168-418 |
| EdgeBlendSessionTest::recovery | tests/EdgeBlendSessionTest.cpp | 225 | 14 | 120-344 |
| SourceIndependenceTest::legRevolutions | tests/SourceIndependenceTest.cpp | 210 | 7 | 1090-1299 |
| SourceIndependenceTest::legPrimitives | tests/SourceIndependenceTest.cpp | 202 | 3 | 579-780 |
| main | tests/ConicalEdgeBlendTest.cpp | 194 | 14 | 84-277 |

Note on `SelectionContextTest.cpp:529-595`: cyclomatic complexity 59 with **nesting
depth 59** is a chain of 59 sequential `if (!condition) { … return 1; }` guards inside
`main`, not deep nesting. It is a leg-by-leg assertion ladder: readable, but every
failure reports only "a check failed" rather than which one.

### 4.7 Largest classes

| Class | File | Methods | Fields | Declaration span (lines) |
|---|---|---|---|---|
| `CadViewport` | `src/CadViewport.h` | 375 | 154 | 888 |
| `CommandSession` | `src/CadViewport.h` | 1 | 61 | 90 |
| `MoveFaceTest` | `tests/MoveFaceTest.cpp` | 43 | 0 | 3124 |
| `SketchDrawingPanel` | `src/SketchDrawingPanel.h` | 12 | 30 | 29 |
| `WorkplaneReferenceSessionTest` | `tests/WorkplaneReferenceSessionTest.cpp` | 32 | 0 | 698 |
| `SourceIndependenceTest` | `tests/SourceIndependenceTest.cpp` | 31 | 0 | 316 |
| `CadViewportPullTest` | `tests/CadViewportPullTest.cpp` | 29 | 0 | 1309 |
| `MainWindow` | `src/MainWindow.h` | 18 | 10 | 53 |
| `RotateFaceReferenceAxisTest` | `tests/RotateFaceReferenceAxisTest.cpp` | 25 | 0 | 667 |
| `SketchConstructionPanel` | `src/SketchConstructionPanel.h` | 5 | 19 | 19 |
| `PullChange` | `src/CadViewport.h` | 0 | 23 | 18 |
| `CadPart` | `src/CadViewport.h` | 0 | 22 | 27 |
| `CommandPanelPositioner` | `src/CommandPanelPositioner.h` | 13 | 8 | 29 |
| `ConstructionPanel` | `src/ConstructionPanel.h` | 7 | 14 | 23 |
| `PartPresentation` | `src/PartPresentation.h` | 11 | 10 | 198 |

### 4.8 Functions with more than five parameters

The 12 longest of the 27 breaches (the other 15 are short certification helpers whose parameter list is the whole signature):

| Function | File | Parameters | Lines | Line range |
|---|---|---|---|---|
| `BRepReconstruction::finishLocal` | `src/BRepReconstruction.cpp` | 10 | 42 | 206-247 |
| `EdgeBlendFeatures::rotate` | `src/EdgeBlendFeatures.cpp` | 9 | 5 | 529-533 |
| `reconstructPlanarRimHole` | `src/CylindricalMoveGeometry.cpp` | 8 | 165 | 818-982 |
| `certifyFillet` | `src/EdgeBlendFeatures.cpp` | 8 | 21 | 275-295 |
| `certifyChamfer` | `src/EdgeBlendFeatures.cpp` | 8 | 20 | 299-318 |
| `EdgeBlendFeatures::create` | `src/EdgeBlendFeatures.cpp` | 8 | 35 | 471-505 |
| `EdgeBlendFeatures::move` | `src/EdgeBlendFeatures.cpp` | 8 | 5 | 524-528 |
| `mouseInput` | `src/SketchEllipseDrawing.cpp` | 8 | 18 | 18-35 |
| `numericInput` | `src/SketchEllipseDrawing.cpp` | 8 | 27 | 36-62 |
| `finishImpl` | `src/BRepReconstruction.cpp` | 7 | 46 | 976-1021 |
| `CadViewport::unprojectRayLogical` | `src/CadViewport.cpp` | 7 | 6 | 781-786 |
| `moveBoundaryBoss` | `src/CylindricalMoveGeometry.cpp` | 7 | 115 | 1183-1297 |

The table lists the 12 longest of the 27 breaches; the remaining 15 are all short
functions (≤ 40 lines) where the parameter list is the whole signature of a
certification helper. `BRepReconstruction::finishLocal` at 10 parameters is the real
outlier: it is a shared commit helper whose arguments are a reconstruction context,
which is the strongest single argument for a parameter-struct candidate in A4.

### 4.9 Necessary mathematical complexity vs avoidable implementation complexity

The brief asks for this distinction explicitly, and it is the difference between a
refactoring that helps and one that hides geometry.

**Necessary (do not simplify):**

- `canonicalizeCylindricalCarriers` — complexity 30 over 169 lines. Every branch is a
  geometric precondition of seam unification: cylinder classification, carrier
  equivalence, adjacency, union-find grouping, canonical UV mapping, group acceptance,
  axial chain validation, face construction, re-sewing, certification. Removing a branch
  removes a guard against a specific malformed-topology case.
- `SketchProfileValidation::validate` — depth 14. The nesting mirrors nested profile
  validity rules (curve → loop → orientation → self-intersection → occupancy).
- `moveFeature` — complexity 73. It dispatches over carrier kind, move direction,
  degeneracy and fallback; the branches are the operation's case analysis.

**Avoidable (implementation, not geometry):**

- `MainWindow::MainWindow` — 542 lines, complexity 58, depth 11. This is sequential
  widget construction with no geometric content. Its complexity is pure assembly and
  is the clearest legitimate extraction candidate in the whole list.
- `CadViewport::mousePressEvent` — 209 lines, complexity 58, depth 13, 1 parameter.
  A long mode-dispatch chain; the branches are input modes, and each mode's body is
  already a separate member function in most cases.
- `CadViewport::importDocumentSnapshot` — 153 lines, complexity 15, depth 5: long
  straight-line restore code, complexity from repetition rather than decision.
- `readSketches` — 74 lines with complexity 36 and depth 11: a parser whose nesting
  is schema depth, and parsers of this shape are usually table-driven.

Rule for A4: complexity that encodes a geometric invariant stays; complexity that
encodes sequencing, dispatch or construction is fair game.

---

## 5. Duplication baseline

### 5.1 The approved A1 §4.2 metric

12-line sliding windows over normalised tokens (comments and blank lines removed,
includes kept), 216 files including `tools/`:

| Measure | Value |
|---|---|
| Distinct cross-file duplicate windows | 15 |
| Lines involved | 348 of 52,241 (0.67 %) |
| Same-file duplicate windows | 6 (144 lines, all `tests/MoveFaceTest.cpp`) |

Every cross-file hit is one of two things: the `friend struct …Test;` declaration
block shared by `src/CadViewport.h` and `src/MainWindow.h`, or identical `#include`
blocks in test files. Neither is duplicated *logic*.

### 5.2 Code-only sweep at several window sizes

| Window N | Cross-file windows | Lines involved |
|---|---|---|
| 6 | 40 | 504 |
| 8 | 23 | 368 |
| 12 | 8 | 192 |
| 16 | 4 | 128 |

Top pairs at N=6:

| Pair | Windows |
|---|---|
| `src/CadViewport.h` ↔ `src/MainWindow.h` | 14 |
| `src/FaceOperations.cpp` ↔ `src/MoveFace.cpp` | 6 |
| `src/FaceTransformGeometry.cpp` ↔ `src/MoveFaceGeometry.cpp` | 5 |
| `tests/ChamferGeometryTest.cpp` ↔ `tests/FilletGeometryTest.cpp` | 5 |
| `src/SketchExtendTools.cpp` ↔ `src/SketchTrimTools.cpp` | 4 |
| `src/DeleteFaceGeometry.cpp` ↔ `src/PlanarFaceDeletion.cpp` | 1 |
| test-session pairs (`MoveFaceTest`↔`PullChangeTest`, `RotateFaceTest`↔`RotateFaceReferenceAxisTest`, `SketchTrimToolsTest`↔`SketchExtendToolsTest`, `SketchTrimToolsTest`↔`SketchOverdrawToolsTest`) | 2 each |

### 5.3 Verdict per area named in the brief

| Area | Verdict |
|---|---|
| Move Face / Pull / Rotate Face / Delete Face | Structural echo of the same commit-and-certify sequence (6-line windows). Different geometric constraints per operation. **Not** duplicated algorithms. |
| Boolean operations | No cross-file window at N≥6 with any other module. Standalone. |
| B-Rep reconstruction | Internal repetition only (`finishLocal`/`finishImpl` already share helpers). |
| Geometric certification | `certifyFillet`/`certifyChamfer` are 8-parameter near-mirrors (20 lines each, `src/EdgeBlendFeatures.cpp:275-295` and `:299-318`). This is the one genuine copy-paste candidate found, and it is small. |
| Command sessions / Undo-Redo | No window above N=6. The sequence is shared through `beginCommandSession`/`closeCommandSession`, i.e. already factored. |
| Selection handling | No cross-file window. |
| Test fixtures | The largest real duplication: session-test scaffolding repeats across `MoveFaceTest`, `PullChangeTest`, `RotateFace*Test`, `Sketch*ToolsTest`. Deliberate per A2: each test owns its scenario so a regression names one operation. |

No abstraction is recommended on the strength of these numbers. The `certifyFillet`/
`certifyChamfer` pair and the friend-block in the two headers are the only items worth
carrying to A4, and both are low priority.

---

## 6. Compiler warning baseline (A1-W1)

A1-W1 stated that `CMakeLists.txt` sets no warning flags. Reconfirmed by grep:
zero `add_compile_options` and zero `target_compile_options` calls.

### 6.1 GCC 16.2.1, whole project

Build: `build-audit` with `-DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic"`, `ninja -j2`,
903.6 s, rc=0, 417 TU instances.

| Measure | Value |
|---|---|
| Raw diagnostic lines | 963 |
| Diagnostics matched with a flag | 947 |
| **Unique diagnostics** | **172** |
| Raw/unique ratio | 5.506 (TU multiplication, A3-F005) |
| In `tests/` | 129 |
| In `src/` | 40 |
| In `tools/` | 3 |

| Flag | Unique count |
|---|---|
| `-Wmissing-field-initializers` | 105 |
| `-Wmisleading-indentation` | 55 |
| `-Wunused-variable` | 6 |
| `-Wunused-parameter` | 2 |
| `-Wunused-function` | 2 |
| `-Wrange-loop-construct` | 2 |

Files with the most unique warnings: `tests/ReferenceGeometryTest.cpp` 35,
`tests/WorkplaneReferenceSessionTest.cpp` 22, `tests/MoveFaceTest.cpp` 11,
`src/ReferencePicking.cpp` 6, `src/CadViewport.cpp` 6.

### 6.2 clang++ 23.1.6, production translation units only

`-fsyntax-only` with `-Wall -Wextra -Wpedantic` over the 60 `src/*.cpp`, reusing
`build-audit`'s `compile_commands.json` with the compiler swapped: **21 warnings**,
all in `src/` — 18 missing-field-initializers, 2 misleading-indentation, 1
unused-variable. Files: `CadViewport.cpp` 7, `ReferencePicking.cpp` 6,
`SketchDrawing.cpp` 3, then 1 each in `EdgeBlendOperations.cpp`, `MainWindow.cpp`,
`MoveFace.cpp`, `SketchCurveEditor.cpp`, `SketchProfileValidation.cpp`. No TU failed.

Site-level overlap between the two compilers' `src/` findings: 14 sites flagged by
both, 26 GCC-only, 7 clang-only.

### 6.3 Classification

| Class | Count | Assessment |
|---|---|---|
| Correctness risk (uninitialised, dangling, narrowing, signed/unsigned) | **0** | No `-Wall -Wextra -Wpedantic` diagnostic in this project indicates a correctness bug. |
| Robustness/style: missing field initialisers | 123 (105 GCC + 18 clang) | Aggregate initialisation is used widely; adding explicit initialisers is a safe, mechanical A5 candidate — but it changes production files, so it is deferred. |
| Readability: misleading indentation | 57 | Worth fixing individually; each is a place where a reader could mis-group statements. |
| Dead code: unused variable/parameter/function | 12 | Trivial. |

**Answer to A3.4:** the warning baseline is 172 unique GCC + 21 unique clang, none
correctness-class. Enabling `-Wall -Wextra -Wpedantic` permanently would be a
zero-risk change for `src/` and would require 129 test-side fixes; that decision belongs
to A4, and `-Werror` remains out of scope.

---

## 7. Static analysis baseline (clang-tidy 23.1.6)

### 7.1 Configuration

Checks: `-*,performance-*,modernize-*,readability-*,bugprone-*,cert-*,nullability`
with `--header-filter='src/.*'` and `-p build-audit`. Two runs of 30 production
translation units at `-P2`: 640.8 s + 159.1 s.

| Measure | Value |
|---|---|
| Raw findings | 24,552 |
| **Unique findings** | **11,139** |
| Raw/unique ratio | 2.204 |
| `clang-diagnostic-error` | 0 (confirms the compilation database was in use) |
| Distinct files touched | 109 |

### 7.2 Top checks by unique count

All 40 checks that fired, ranked by unique findings (raw counts are inflated by translation-unit multiplication, A3-F005):

| Check | Unique findings |
|---|---|
| `readability-braces-around-statements` | 3605 |
| `readability-identifier-length` | 2200 |
| `modernize-use-trailing-return-type` | 1451 |
| `readability-magic-numbers` | 1006 |
| `modernize-use-designated-initializers` | 429 |
| `readability-isolate-declaration` | 384 |
| `readability-math-missing-parentheses` | 331 |
| `readability-implicit-bool-conversion` | 262 |
| `modernize-avoid-c-style-cast` | 176 |
| `bugprone-unchecked-optional-access` | 166 |
| `readability-inconsistent-ifelse-braces` | 163 |
| `readability-function-cognitive-complexity` | 159 |
| `modernize-use-ranges` | 144 |
| `modernize-use-nodiscard` | 107 |
| `readability-avoid-nested-conditional-operator` | 91 |
| `bugprone-std-exception-baseclass` | 67 |
| `performance-enum-size` | 47 |
| `readability-trailing-comma` | 40 |
| `performance-no-automatic-move` | 38 |
| `modernize-avoid-c-arrays` | 24 |
| `readability-inconsistent-declaration-parameter-name` | 23 |
| `performance-use-std-move` | 23 |
| `bugprone-narrowing-conversions` | 23 |
| `bugprone-easily-swappable-parameters` | 18 |
| `readability-named-parameter` | 17 |
| `readability-redundant-lambda-parameter-list` | 17 |
| `modernize-use-std-numbers` | 15 |
| `modernize-return-braced-init-list` | 13 |
| `modernize-use-auto` | 12 |
| `bugprone-signed-bitwise` | 10 |
| `modernize-use-integer-sign-comparison` | 7 |
| `modernize-use-emplace` | 6 |
| `bugprone-implicit-widening-of-multiplication-result` | 6 |
| `readability-redundant-casting` | 6 |
| `readability-convert-member-functions-to-static` | 5 |
| `modernize-use-equals-delete` | 4 |
| `readability-duplicate-include` | 4 |
| `readability-redundant-nested-if` | 4 |
| `readability-make-member-function-const` | 4 |
| `readability-static-accessed-through-instance` | 4 |

### 7.3 Top files by unique findings

Top 25 of 109 files touched, by unique findings:

| File | Unique findings |
|---|---|
| `src/CadViewport.cpp` | 994 |
| `src/CylindricalMoveGeometry.cpp` | 972 |
| `src/BRepReconstruction.cpp` | 536 |
| `src/SketchCurveOperations.cpp` | 529 |
| `src/SketchProjection.cpp` | 476 |
| `src/EdgeBlendFeatures.cpp` | 413 |
| `src/SketchProfileValidation.cpp` | 377 |
| `src/NativeDocument.cpp` | 338 |
| `src/SketchSnapping.cpp` | 334 |
| `src/ConstructionTools.cpp` | 308 |
| `src/CadViewport.h` | 304 |
| `src/SketchDrawing.cpp` | 242 |
| `src/ConstructionGeometry.cpp` | 227 |
| `src/BRepCertification.cpp` | 217 |
| `src/ReferencePicking.cpp` | 197 |
| `src/MoveFace.cpp` | 189 |
| `src/PlanarFaceDeletion.cpp` | 184 |
| `src/FaceOperations.cpp` | 182 |
| `src/SelectionContext.cpp` | 177 |
| `src/MainWindow.cpp` | 174 |
| `src/SketchTools.cpp` | 163 |
| `src/BRepInvariantSupport.cpp` | 148 |
| `src/SketchConstructionTools.cpp` | 142 |
| `src/SketchGeometry.cpp` | 134 |
| `src/BRepSweepClearance.h` | 129 |

### 7.4 False-positive review (representative, as required by A3.5)

| Check | Verdict | Evidence |
|---|---|---|
| `bugprone-std-exception-baseclass` (67) | **False positive class.** | OCCT's `Standard_Failure` does not derive from `std::exception`. In all 22 affected files the count of `catch (const std::exception` sites is ≤ the count of `catch (const Standard_Failure` / `Failure` sites (95 vs 57 project-wide), so OCCT failures are already caught. Adopting this check would force a wrapper that hides OCCT diagnostics. |
| `bugprone-unchecked-optional-access` (166, 23 TUs) | **Structural false positive, real signal.** | Example `src/BooleanOperations.cpp:105`: `auto& session = *commandSession_;` immediately after `beginCommandSession(...)`, which assigns the optional. The engagement invariant is real but implicit and spread across 23 files. This is the quantitative form of A2-F002 (session lifecycle coupling). |
| `performance-unnecessary-value-param` | **False positive** at `src/SelectionContext.cpp:255`: the by-value lambda is required by `std::function`/`connect` semantics. |
| `bugprone-implicit-widening-of-multiplication-result` (6) | **Benign.** `src/CadViewport.cpp:1226/2120/2150` — `item.sides[axis * 2]` with `axis` in 0..2. |
| `bugprone-signed-bitwise` (10) | **Benign.** `src/ProvisionalBoxPreview.h:49` — `mask & 1` where `mask` is 0..7. |
| `bugprone-empty-catch` | **Documented intent.** `src/BRepTiming.h:40` is a diagnostic-only guard with a comment. |
| `readability-duplicate-include` (4) | **Genuine, trivial.** `src/BRepReconstruction.cpp:48`, `src/CadViewport.cpp:51/70/84`. |
| `bugprone-branch-clone` (1) | **Genuine, worth a look.** `src/CadViewport.cpp:626` — two branches with identical bodies. |

### 7.5 Convention conflicts, not defects

Four of the top checks (8,262 of 11,139 findings) are pure convention conflicts with
`docs/CODING_STANDARDS.md`: `readability-braces-around-statements` (3,605) vs the
project's compact single-statement style; `readability-identifier-length` (2,200) vs
established short geometric names (`u`, `v`, `n`, `i`); `modernize-use-trailing-return-type`
(1,451) vs the project's leading-return-type style; `readability-magic-numbers`
(1,006) vs inline tolerance literals, which the standards deliberately allow because
a named constant would move the number away from the geometric comparison it governs.
A repository-wide tidy gate must therefore be configured by *excluding* these checks;
that configuration is an A4 decision.

---

## 8. Formatting drift (clang-format 23.1.6)

Re-measured over all 198 corpus files with `--dry-run` (A3-F003: `-W` is rejected by
this version). **Zero files were written.**

| Config | Drift lines | Files with drift |
|---|---|---|
| A — `docs/CODING_STANDARDS.md` §13 rendered for clang-format 23.1.6 (`BasedOnStyle: Google`, `IndentWidth: 4`, `ColumnLimit: 120`, `AccessModifierOffset: -4`, `PointerAlignment: Left`, `DerivePointerAlignment: false`, `BreakBeforeBraces: Attach`, `AllowShortIfStatementsOnASingleLine: false`, `AllowShortLoopsOnASingleLine: false`, `AlwaysBreakAfterReturnType: None`, `UseTab: Never`) | 68,409 | 143 of 198 |
| B — A plus the project's observed compact habits (`SortIncludes: false`, `AllowShortFunctionsOnASingleLine: All`, `AllowShortIfStatementsOnASingleLine: Always`, `AllowShortLoopsOnASingleLine: true`) | 69,895 | 146 of 198 |
| C — B plus `SpaceAroundOperators: false` | **invalid** | clang-format errors `unknown key 'SpaceAroundOperators'`; 0 measurements. Discarded as a methodology artefact (A3-F006), not a code finding. |

Both configs are in the session scratchpad and neither was added to the repository.
Config A is the §13 proposal with three deliberate adjustments, disclosed here:
`AccessModifierOffset: -4` (the §13 text omits the key, whose Google default of −2 does
not match the project's flush access modifiers), `TabWidth: 8` with `UseTab: Never`
(the value is inert while `UseTab: Never`, but it affects alignment), and the §13
`IncludeCategories` block omitted because config A keeps `SortIncludes` at its Google
default and the include-ordering question is measured separately in config B.

Config B is *more* permissive than A yet reports *more* drift, because the short-statement
allowances merge lines that A counts separately. Worst files under config A:
`tests/MoveFaceTest.cpp` 4,931, `src/CylindricalMoveGeometry.cpp` 3,811,
`src/CadViewport.cpp` 2,247, `src/ConstructionTools.cpp` 2,094.

Conclusion: the repository has never been clang-format-clean, and no config close to
project style produces a small diff. Adopting clang-format is a one-time, whole-tree
formatting commit that must be taken as a single isolated change (A4 decision, A5
execution), never mixed with refactoring.

---

## 9. Sanitizers (A1-S1)

### 9.1 The Fedora GCC route stays broken

`-DCMAKE_CXX_FLAGS="-fsanitize=address"` under GCC 16.2.1 fails at link time:
`/usr/bin/ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`. The host toolchain was
**not** modified and no package was installed (A3.7). A1-S1 remains open as a
host-environment defect.

### 9.2 The Clang route works

`build-san` (Clang 23.1.6, `-fsanitize=address,undefined -fno-omit-frame-pointer -g`,
`RelWithDebInfo`) built in **816.6 s**, rc=0, 532 targets. CTest under `xvfb-run`
with `ASAN_OPTIONS=detect_leaks=1:halt_on_error=0:abort_on_error=0` and
`UBSAN_OPTIONS=print_stacktrace=1`:

| Measure | Value |
|---|---|
| Duration | 1,502.7 s, rc=8 |
| Tests registered | 188 |
| Passed | **186** |
| Failed | 2 — `29 command-panel-positioning`, `30 command-panel-positioning-hidpi`, both `numeric input did not acquire focus` |
| ASan / UBSan / LeakSanitizer reports | **0 on the console log** — zero matches for `AddressSanitizer`, `runtime error:`, `LeakSanitizer`, `ERROR: Leak`, `SUMMARY: .* error`. **Corrected in B0 (finding B0-F003): the console log cannot contain them**, because `--output-on-failure` echoes failing tests only. See §9.4 |

### 9.3 Control experiments (why the two failures are not sanitizer-induced)

The same two tests were run twice without sanitizers:

| Tree | Compiler | Sanitizer | Result |
|---|---|---|---|
| `build-audit` (created in A3) | GCC 16.2.1 | none | both **failed**, `numeric input did not acquire focus` (4.4 s, rc=8) |
| `build/` (the pre-existing development tree, which predates A3) | GCC 16.2.1 | none | both **failed**, same message, 0.66 s each, `0% tests passed, 2 tests failed out of 2`, rc=8 |

The second row is the decisive one for acceptance criterion A3.7: the failures exist in
the tree that was already in place before Phase A3 started, so **no existing test result
changed** during this phase. The failures are environmental (headless focus acquisition
for the command-panel legs, `CMakeLists.txt:276-281`), consistent with the D3 mixed-DPI
item still open on the roadmap. Recorded as A3-F007 and carried forward, not fixed.

**Answer to A3.6:** ASan + UBSan + LeakSanitizer are feasible on this host through
Clang, and the 186-test run is clean. This is the route A5 should use for
regression certification; the GCC route should be fixed in CI only if the maintainer
approves a toolchain change.

### 9.4 B0 correction: the sanitizer run is not report-free

A3.6's "clean" verdict was measured from the wrong artefact. `ctest --output-on-failure`
attaches output only for tests that **fail**, so the 393-line console log A3 inspected
contained no output from the 186 passing tests, and a grep over it could not have found a
report. Phase B0 re-ran the same `build-san` tree with the same options under a dedicated
Xvfb display (`ci/validation.sh sanitizer`) and read
`build-san/Testing/Temporary/LastTest.log` (40,388 lines) instead:

| Instrument | B0 measurement | Classification |
|---|---|---|
| `ERROR: AddressSanitizer:` | **0** | no use-after-free, buffer or container overflow reached by the suite |
| UndefinedBehaviorSanitizer | **93 pairs / 93 tests**, all `NCollection_TListNode.hxx:52` — `downcast of misaligned address` + `member access within misaligned address` for `NCollection_TListNode<int>` | **third-party OCCT 7.9.3**: stack is `BRepMesh_DataStructureOfDelaun::cleanLink` → `NCollection_BaseList::PRemove` → `NCollection_TListNode<int>::delNode` inside `libTKMesh.so.7.9`; no OpenDesigner frame |
| LeakSanitizer | **140 reports / 140 tests**, 1,233,270 bytes | dominated by process-lifetime singletons: 48 × `OpenGl_FrameBuffer::OpenGl_FrameBuffer` ← `OpenGl_View::OpenGl_View`; 42 × `TPrsStd_DriverTable::Get()` ← `XCAFApp_Application::XCAFApp_Application()` ← `src/NativeDocument.cpp:390`; several `QtSharedPointer::ExternalRefCountData::getAndRef` indirect leaks on signal paths |

Two consequences for the audit programme. First, the sanitizer baseline is **not zero**, so
any B1 "no new sanitizer findings" gate must first deduplicate and baseline these reports or
scope the check to OpenDesigner frames. The measured counts are **93 UBSan report pairs and
140 LeakSanitizer reports**; the sum **233 is a count of report groups, not 233 unique defects
and not 233 unique signatures** — no deduplication by stack or by test has been performed, and
no suppression list was or may be introduced indiscriminately. Second, the absence of
AddressSanitizer *errors* is the strong result: the geometry kernel survived 184 tests with
no memory-error report.

Scope of that claim: the run is the **Clang** build on the Fedora host. The Fedora GCC
sanitizer link stays broken (`ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`) and the
pinned reference container has **not** been run under sanitizers, so **full sanitizer
acceptance is not claimed** and the authoritative reference-container sanitizer baseline is
an open B1 item.

B0 also measured a second effect A3 did not report: under sanitizers four cylindrical
legs exceed their CTest `TIMEOUT` (184/188, four `***Timeout`, 1951.84 s total). Timed
directly, `build-san/OpenDesignerCylindricalMoveTests` passes with rc=0 in **202 s**
against a 120 s budget — 4.55 × its native 44.41 s. This is sanitizer CPU overhead
(finding B0-F004), not a product or test defect, and no `TIMEOUT` property was changed.

---

## 10. Coverage baseline

Instrumented with `-fprofile-instr-generate -fcoverage-mapping` under Clang, tests run
under `xvfb-run` (800.1 s, 188 tests, 186 passed / same 2 failed), 189 `.profraw`
files merged with `llvm-profdata`, reported with `llvm-cov report` over all 51
test executables.

### 10.1 Whole-instrumented-binary totals

| Metric | Total | Missed | Coverage |
|---|---|---|---|
| Regions | 47,532 | 4,806 | 89.89 % |
| Functions | 3,367 | 172 | 94.89 % |
| Lines | 47,599 | 3,362 | 92.94 % |
| Branches | 42,137 | 12,820 | **69.58 %** |

### 10.2 By category (line vs branch, production vs test, as required by A3.6)

| Category | Files | Line | Region | Function | Branch |
|---|---|---|---|---|---|
| **Production `src/`** | 74 | 19,283 / 20,553 = **93.82 %** | 88.30 % | 1,416 − 72 = **94.92 %** | 19,698 − 4,406 = **77.63 %** |
| Test `tests/` | 99 | 24,092 / 25,144 = 95.82 % | 92.80 % | 95.86 % | 63.13 % |
| Qt autogen (`build-cov/*_autogen`) | 13 | 699 / 1,729 = 40.43 % | 69.11 % | 85.29 % | 41.97 % |
| `tools/` | 1 | 132 / 142 = 92.96 % | 75.24 % | 76.92 % | 56.00 % |

187 files measured. The headline number for A5 is **production line 93.82 %,
production branch 77.63 %**.

### 10.3 Caveats, stated as required

- `llvm-cov` counts **instrumented** lines, not physical lines: 20,553 instrumented
  production lines vs 22,993 code lines. 36 of the 110 `src/` files are pure
  declarations with no executable code, so 74 appear in the report.
- Line coverage and branch coverage are reported separately above; they differ by
  16 points, and the branch figure is the meaningful one for guard-heavy code.
- **Coverage percentage is not proof of geometric correctness.** A line that runs
  with one fixture does not certify the tolerances, volume or material equivalence
  that `docs/SHARED_BREP_RECONSTRUCTION.md` requires. Certification gates remain the
  real correctness mechanism.

### 10.4 Production files with the lowest line coverage

| File | Line coverage | Instrumented / missed |
|---|---|---|
| `src/FaceTransformGeometry.cpp` | 71.60 % | 169 / 48 |
| `src/BRepSweepClearance.h` | 77.94 % | 136 / 30 |
| `src/ChamferGeometry.cpp` | 80.95 % | 21 / 4 |
| `src/BRepTiming.h` | 81.67 % | 60 / 11 |
| `src/FilletGeometry.cpp` | 82.46 % | 57 / 10 |
| `src/CadViewport.h` | 86.36 % | 22 / 3 |
| `src/FaceOperations.cpp` | 86.63 % | 501 / 67 |
| `src/MoveFaceGeometry.cpp` | 87.44 % | 199 / 25 |
| `src/CadViewport.cpp` | 88.19 % | 3,167 / 374 |
| `src/MainWindow.cpp` | 89.43 % | 1,012 / 107 |
| `src/EdgeBlendValidation.h` | 89.47 % | 19 / 2 |
| `src/BRepInvariantExtrusion.cpp` | 89.82 % | 167 / 17 |
| `src/BRepMeasurement.cpp` | 91.86 % | 172 / 14 |
| `src/ReferencePicking.cpp` | 92.13 % | 305 / 24 |
| `src/DebugExport.cpp` | 92.36 % | 144 / 11 |
| `src/ConstructionTools.cpp` | 92.49 % | 559 / 42 |

No production file has 0 % coverage. Fully covered production files include
`src/DebugModel.cpp` (193 lines, 100 %), `src/BRepReconstruction.h`,
`src/BRepProvisional.h`, `src/BRepSweepConstruction.h`, `src/ModelingErrors.cpp`.

The pattern is informative: the least-covered production code is the **small
geometry-helper layer** (`FaceTransformGeometry.cpp`, `ChamferGeometry.cpp`,
`FilletGeometry.cpp`, `BRepSweepClearance.h`) — exactly the layer where A2-F006
predicted tests would be hardest to write, and the layer whose 4,406 uncovered
branches are mostly refusal paths.

---

## 11. Architecture coupling classification (A2-F001)

### 11.1 Include graph

207 project-internal `#include "…"` edges over 91 nodes, **acyclic** — the A2-F015
strength is preserved and now measured.

| Rank | Node | Fan-in |
|---|---|---|
| 1 | `src/CadViewport.h` | 23 |
| 2 | `src/BRepReconstruction.h` | 16 |
| 3 | `src/BRepTiming.h` | 14 |
| 4 | `src/BRepCertification.h` | 13 |
| 5 | `src/SketchGeometry.h` | 10 |
| — | `src/BRepMeasurement.h` 8, `src/MoveFaceGeometry.h` 7, `src/SketchSnapping.h` 7, `src/BooleanGeometry.h` 7, `src/CylindricalMoveGeometry.h` 6 | |

Fan-out leaders: `src/CadViewport.h` 13, `src/EdgeBlendFeatures.cpp` 9,
`src/CadViewport.cpp` 7, `src/BRepReconstruction.cpp` 7, `src/BooleanGeometry.h` 5,
`src/ProvisionalBoxPreview.h` 5.

### 11.2 The 21 command-layer dependencies on `src/CadViewport.h`, classified

The A3 brief asks for a classification by responsibility and severity. The measurement
changes the shape of the answer: **21 of the 23 includers are out-of-class member-definition
files, not consumers.**

| Class | Files | Member definitions | Severity |
|---|---|---|---|
| Core viewport implementation | `src/CadViewport.cpp` | 118 | n/a — this is the class itself |
| Command-layer member definitions of `CadViewport::` | `ConstructionTools.cpp` 26, `BooleanOperations.cpp` 24, `FaceOperations.cpp` 23, `SketchDrawing.cpp` 22, `SketchTools.cpp` 18, `MoveFace.cpp` 17, `SelectionContext.cpp` 12, `SketchProjectionTools.cpp` 11, `ReferencePicking.cpp` 9, `SketchProfileExtrusionTools.cpp` 9, `EdgeBlendOperations.cpp` 8, `SketchOverdrawTools.cpp` 8, `SketchConstructionTools.cpp` 6, `SketchProfileRevolutionTools.cpp` 6, `SketchEllipseDrawing.cpp` 5, `SketchTrimTools.cpp` 4, `DeleteFace.cpp` 1, `ModelingErrors.cpp` 1, `SketchCurveEditor.cpp` 1 | 21 files, 232 definitions | **Medium** — the cost is *visibility*: each TU sees the full 645-name surface and can reach any private-adjacent state through `this`. |
| Real consumer | `src/MainWindow.cpp` | 5 member references | **Low** |
| Test access | 34 `friend struct …Test;` declarations in `src/CadViewport.h` | | **Medium** — see §11.4 |

So A2-F001's "21 command-layer dependencies" is quantitatively reframed: the coupling
is not 21 modules depending on a hub, it is **one class split across 22 translation
units**. That is a different problem with a different fix (extraction of collaborator
objects, not decoupling of modules), and it is why A2-F001 must not be closed here.

### 11.3 `CadViewport.h` surface

943 physical lines, 37 includes, 34 friend declarations. Two counting methods, both
reported:

| Method | Public | Protected | Private | Total |
|---|---|---|---|---|
| Regex over declaration specifiers | 118 (116 methods + 2 fields) | 9 | 518 (282 fields + 236 methods) | 645 |
| libclang AST | 375 methods, 154 fields | — | — | 529 |

The libclang count is preferred (it does not misread nested types and comments); the
regex count is kept for transparency. Responsibility buckets over declared names:
other 198, sketch 105, selection 79, geometry 67, document 54, workplane 41,
session 40, render 38, undo 12, io 11.

### 11.4 Ownership and lifecycle, measured

- **Document / Part ownership:** unchanged from A2 — `NativeDocument` owns parts,
  `CadViewport` holds the document pointer; no new cycle found in the include graph.
- **Undo/Redo transaction ownership:** `closeCommandSession` (105 lines,
  `src/CadViewport.cpp:480-584`) is the single commit funnel; the 166
  `bugprone-unchecked-optional-access` findings are the machine-readable evidence that
  the `commandSession_` optional's engagement is an implicit cross-file invariant.
- **Command session lifecycle:** same invariant, 23 TUs.
- **Selection / preselection:** `src/SelectionContext.cpp` 548 lines, fan-in 0 on
  `SelectionContext.h` — selection state is reached through `CadViewport`, not through
  its own header. Candidate for a real extraction boundary.
- **Workplanes:** 41 of the declared names; reached through the hub.
- **Rendering:** 38 names; `PartPresentation` (11 methods, 10 fields, span 198) is
  already an extracted presentation object — a working precedent for extraction.
- **OCCT object ownership:** `Handle_*` semantics throughout; the clang-tidy
  false-positive review in §7.4 found no ownership defect, and the clean ASan run
  in §9 found no leak or dangling `Handle`.
- **Qt widget ownership:** `MainWindow` 18 methods / 10 fields; the 542-line
  constructor is the assembly point.
- **Test access through friend declarations:** 34 in `src/CadViewport.h`, and the
  friend block is duplicated verbatim in `src/MainWindow.h` (§5.2, 14 windows). This
  is the single largest testability smell: the test surface is a *list* that grows
  with every new test class, and it is maintained in two places.

### 11.5 Candidate extraction boundaries (identified, **not implemented**)

| Candidate | Evidence | Risk |
|---|---|---|
| Session/transaction object replacing `commandSession_` | 166 unchecked-optional findings, 23 TUs | Medium — touches every command file |
| Selection state object | `SelectionContext.cpp` 548 lines, fan-in 0 | Low |
| Sketch tool group (105 names, 9 files) | responsibility bucket counts | Medium |
| Workplane group (41 names) | responsibility bucket counts | Medium |
| `MainWindow` construction split | 542-line ctor, no geometry | Low |
| Carrier pipeline split in `BRepReconstruction.cpp` | §12.2 boundaries | **High** — geometric; needs A4 review before any split |

No extraction was performed in A3.

---

## 12. Focused deep dives

### 12.1 `src/CadViewport.cpp` — 3,437 physical / 3,232 code lines

118 member definitions, 994 unique clang-tidy findings, 374 uncovered instrumented
lines (88.19 % line coverage), 6 unique GCC warnings. Longest functions:
`mousePressEvent` (209 lines, ccn 58, depth 13), `updateSelectedFaceArrow` (181 lines,
ccn 29, depth 12), `importDocumentSnapshot` (153 lines, ccn 15). The file is a
*dispatch* hub: input handling, arrow preview, snapshot restore, session close.
Responsibility boundaries visible without touching code: input/picking, preview
rendering, snapshot/undo, session lifecycle.

### 12.2 `src/BRepReconstruction.cpp` — 1,189 / 1,048 lines

`canonicalizeCylindricalCarriers` at `src/BRepReconstruction.cpp:353-521`: **169
lines, cyclomatic complexity 30, nesting depth 7, 2 parameters** — the ~170-line
function flagged in the brief. Ten responsibility boundaries are visible:

| # | Boundary | Lines |
|---|---|---|
| 1 | Band collection (`GeomAbs_Cylinder` + `BRepTools::UVBounds` + `cylinderMaterialSide`) | 353-372 |
| 2 | Carrier equivalence (`sameCarrier`) | 374-383 |
| 3 | Adjacency (`sharedEdge` via `TopExp::MapShapesAndAncestors`) | 385-397 |
| 4 | Union-find grouping | 399-407 |
| 5 | Canonical UV mapping (`sigmaOf`, `axialBounds`, `angularBounds`, `wrap`) | 409-428 |
| 6 | Group acceptance (equal angular coverage, full period or shared seam) | 430-455 |
| 7 | Axial chain validation (sort, gap/overlap, real abutment through a shared circle) | 456-483 |
| 8 | Face construction (`BRepBuilderAPI_MakeFace(carrier, u0, u1, v0, v1)` + orientation carry) | 485-505 |
| 9 | Re-sewing (`BRepBuilderAPI_Sewing(1.e-7)`, `MakeSolid`, `OrientClosedSolid`) | 507-515 |
| 10 | Certification gate + `catch (const Standard_Failure&)` fallback | 516-521 |

Tolerances used inside the function, recorded verbatim so A4 can see what a split
must preserve: 1e-9 axis dot product, 1e-7·scale collinearity and radius, 1e-7
sewing / gap / overlap / degenerate, 1e-6 circle radius and height, 1e-8 area and
volume match, 1e-6 `withinTolerance`. Boundaries 1-5 are candidates for named
helpers; boundaries 6-10 encode the acceptance decision and the certified fallback,
and splitting them risks separating a guard from the thing it guards. **No change
made.**

Other functions in the file: `rebuildPlanar` (160 lines, ccn 41), `movePlanarLocal`
(108 lines, ccn 31), `finishLocal` (42 lines, **10 parameters**,
`src/BRepReconstruction.cpp:206-247`), `finishImpl` (46 lines, 7 parameters,
`:976-1021`). `finishLocal` is called from `src/CylindricalMoveGeometry.cpp:790` and
`:961` as well as from inside the reconstruction layer, which is why its parameter
list grew.

### 12.3 `src/CylindricalMoveGeometry.cpp` — 1,727 / 1,629 lines

`moveFeature` (291 lines, ccn 73, depth 11) is the file's spine, with
`moveWithExterior` (152, ccn 59), `moveSelected` (167, ccn 61), `moveLocalNotch`
(145, ccn 43), `moveBoundaryBoss` (115, ccn 33, 7 params), `moveLocalBoss`
(117, ccn 30), `resizeRadiusCertified` (114, ccn 47) and `reconstructPlanarRimHole`
(**165 lines, ccn 58, depth 9, 8 parameters**, `:818-982`). 972 unique clang-tidy
findings, 3,811 clang-format drift lines. The file is the largest single concentration
of *necessary* complexity in the project; the avoidable part is the repeated validate
→ build → certify → commit skeleton around each branch.

### 12.4 `tests/MoveFaceTest.cpp` — 3,340 lines

43 methods, 3,124-line class span, longest method `provisionalPlacement` at
`tests/MoveFaceTest.cpp:1513-1855` (**343 lines**, ccn 11), `provisionalBox`
(309), `ui` (270). The file has **three top-level comment lines** (99-101) and no
scenario index: an agent must read the whole file to learn which scenario a leg
covers. 4,931 clang-format drift lines and 4,931-line drift make it the single
worst-formatted file. This is the strongest local-AI finding in the audit (§13).

### 12.5 `tests/SourceIndependenceTest.cpp` — 1,734 lines

The counter-example: a documented header block (lines 1-25) naming the matrix, plus
`leg*` helpers per scenario family (`legPrimitives` 202 lines, `legRevolutions`
210). Helpers are wide rather than deep: `checkCommit` has **11 parameters**,
`commitMulti` 8. This file is the model the other oversized tests should follow.

---

## 13. Local AI maintainability (≈32K context budget)

The project's local-AI workflow (AGENTS.md, `docs/LOCAL_AI_*.md`) assumes a
~32K-token model context. Measured against that:

| Burden | Measurement | Consequence |
|---|---|---|
| Header dependency footprint | `src/CadViewport.h` 943 lines, 37 includes, 645 declared names | Any command-layer edit must load the full class surface. Reading it costs a large share of a 32K budget before any source is read. |
| Large translation units | 3 files > 1,000 lines; `CadViewport.cpp` 3,437 | A single-file question about Move Face needs a targeted read, not a file read. `read_file` with offset/limit is mandatory, and the file has no section markers to aim at. |
| Missing scenario index | `tests/MoveFaceTest.cpp` 3,340 lines, 3 comment lines | An agent cannot locate a regression leg without reading the file. `SourceIndependenceTest.cpp` shows the fix costs nothing but comments. |
| Implicit cross-module assumptions | 166 unchecked-optional findings over 23 TUs | The `commandSession_` engagement rule is nowhere stated; an agent editing one command file can break an invariant it cannot see. |
| Shared mutable state | 154 fields (libclang) in one hub class | Every command file can mutate viewport state; the blast radius of an edit is not locally visible. |
| Oversized test fixtures | 34 friend declarations, duplicated in `MainWindow.h` | Adding a test class means editing two production headers. |
| Documentation discoverability | `docs/` carries ROADMAP, SHARED_BREP_RECONSTRUCTION, OCCT_KERNEL_POLICY, LOCAL_AI_*, plus A1/A2 audit docs | Good, but no per-module note exists for the three >1,000-line files. |
| Isolated verifiable change | 188 registered tests, 186 green, production branch coverage 77.63 % | A change confined to one geometry helper is verifiable in seconds; a change in `CadViewport.cpp` is not, because its 374 uncovered lines include the refusal paths. |

Recommendations that help humans and agents without adding abstraction for its own
sake: (a) scenario-index comments in the oversized test files; (b) a short
module-level note per >1,000-line file naming its responsibility groups; (c) one
documented statement of the session-engagement invariant; (d) the extraction
candidates in §11.5, prioritised in A4. Explicitly **not** recommended: splitting
geometry functions to reduce token counts, which would separate guards from the
geometry they protect.

---

## 14. Findings register

Confirmed findings (measured in this session):

| ID | Finding |
|---|---|
| A3-F001 | `clang-tidy --compile-commands-dir` is rejected by clang-tidy 23.1.6; `-p <build-path>` is the working flag. |
| A3-F002 | `run-clang-tidy` rejects `--header-filter`; parallel tidy had to be driven by `xargs -P2` over an explicit TU list. |
| A3-F003 | `clang-format --dry-run -W` is rejected by clang-format 23.1.6; the A1 §4.5 recipe must drop `-W`. |
| A3-F004 | A tidy run without a compilation database yields 15,472 artefact findings and 30 `clang-diagnostic-error` file-not-found errors; such runs must be detected and discarded. |
| A3-F005 | TU multiplication: 417 TU instances for 198 files; clang-tidy processed 30 paths 73 times. Raw warning and tidy counts are inflated 5.5× and 2.2× respectively; all headline numbers are deduplicated. |
| A3-F006 | The clang-format config C key `SpaceAroundOperators` does not exist in 23.1.6; the config is invalid and produced no measurement. |
| A3-F007 | `command-panel-positioning` and `command-panel-positioning-hidpi` fail under `xvfb-run` with and without sanitizers (`numeric input did not acquire focus`). Pre-existing/environmental; carried forward, not fixed. |
| A3-F008 | A1-W1 reconfirmed and quantified: no warning flags in `CMakeLists.txt`; 172 unique GCC + 21 unique clang diagnostics, **zero correctness-class**. |
| A3-F009 | A1-S1 resolved for local work: the Clang sanitizer route builds and runs without an AddressSanitizer error; the Fedora GCC libasan link failure persists and is untouched. B0 corrected the report count: 93 UBSan pairs and 140 leak reports exist, all classified third-party or process-lifetime (see §9.4, finding B0-F003). |
| A3-F010 | Verbatim duplication is 15 cross-file windows / 348 lines under the approved metric; 94 % is the friend block (`src/CadViewport.h` ↔ `src/MainWindow.h`) and test `#include` blocks. The named hotspots are structural echoes. |
| A3-F011 | `certifyFillet` (`src/EdgeBlendFeatures.cpp:275-295`) and `certifyChamfer` (`:299-318`) are 8-parameter near-mirrors — the only genuine copy-paste candidate found. |
| A3-F012 | `commandSession_` engagement is an implicit invariant across 23 TUs, evidenced by 166 `bugprone-unchecked-optional-access` findings. |
| A3-F013 | 21 of 23 `src/CadViewport.h` includers are out-of-class `CadViewport::` definition files (232 definitions); `src/MainWindow.cpp` is the only consumer. A2-F001 reframed as a single-class-split problem, not a module-coupling problem. |
| A3-F014 | `src/CadViewport.h` carries 34 `friend struct …Test;` declarations, duplicated verbatim in `src/MainWindow.h`. |
| A3-F015 | Production branch coverage 77.63 % (4,406 uncovered branches) against line coverage 93.82 %; the uncovered branches concentrate in the small geometry-helper layer (`FaceTransformGeometry.cpp` 71.60 %, `BRepSweepClearance.h` 77.94 %, `ChamferGeometry.cpp` 80.95 %, `FilletGeometry.cpp` 82.46 %). |
| A3-F016 | Formatting drift is 68,409 lines over 143 of 198 files under the standards-conformant config; the repository has never been clang-format-clean. |
| A3-F017 | `tests/MoveFaceTest.cpp` (3,340 lines) has 3 comment lines and no scenario index, while `tests/SourceIndependenceTest.cpp` (1,734 lines) is documented and leg-structured — the gap is documentation, not structure. |
| A3-F018 | `BRepReconstruction::finishLocal` takes 10 parameters (`src/BRepReconstruction.cpp:206-247`), the strongest parameter-struct candidate. |
| A3-F019 | Include graph measured: 207 edges, 91 nodes, acyclic; fan-in leaders `CadViewport.h` 23, `BRepReconstruction.h` 16, `BRepTiming.h` 14, `BRepCertification.h` 13. A2-F015 (acyclic) and A2-F016 (Qt-independent kernel) preserved. |
| A3-F020 | `bugprone-std-exception-baseclass` (67 findings) is a false-positive class against OCCT: `Standard_Failure` is not `std::exception`-derived, and every affected file already catches `Standard_Failure`/`Failure` at least as often as `std::exception` (95 vs 57 project-wide). |

Hypotheses (plausible, not yet proven):

| ID | Hypothesis | Test in A4/A5 |
|---|---|---|
| A3-H001 | The 4,406 uncovered production branches are predominantly refusal/fallback paths required by the architecture principles. | `llvm-cov` export per-file branch lists for the geometry-helper layer. |
| A3-H002 | Extracting a session/transaction object would eliminate the 166 unchecked-optional findings without touching geometry. | Prototype in an isolated branch during A5, measured by the same tidy command. |
| A3-H003 | The repeated validate → build → certify → commit skeleton in `CylindricalMoveGeometry.cpp` is factorable into a shared helper without obscuring geometric invariants. | Manual review of the 6 move-family functions in A4. |
| A3-H004 | The two HiDPI focus failures (A3-F007) share a root cause with the open D3 mixed-DPI item. | Reproduce on Fedora KDE/Wayland with real HiDPI. |
| A3-H005 | A tidy gate excluding the four convention-conflict checks would leave a manageable correctness set (~1,000 findings). | Re-run tidy with the exclusion set in A4. |

---

## 15. Machine-readable data

The raw metric files (`a3-metrics.json`, `a3-tables.json`, `a3-duplication*.json`,
`a3-warnings*.json`, `a3-tidy-combined.json`, `a3-cov.json`, `a3-include-graph.json`)
and the analyzer logs live in the session scratchpad and are **not committed**, per
A3.11 — the logs alone are 12 MB and the coverage profiles 48 MB. The committed
tables in this document are the durable form of those measurements; A5 should
re-run the §2.4 commands and diff against these numbers rather than against a
committed dump.

---

## 16. Acceptance-criteria compliance (A3.1 – A3.7)

Numbering follows the criteria as written in `docs/CODE_QUALITY_AUDIT.md` §5, Phase A3 row.

| Criterion | Status | Evidence |
|---|---|---|
| A3.1 A baseline table exists with one row per metric, its measured value and the command that produced it | **Met** | §3, §4.1, §4.2, §5.1, §6.1, §7.1, §10.1 tables; §2.4 prints the commands. |
| A3.2 The audit build configures and builds with `-Wall -Wextra` in a separate tree; the warning count is recorded, not silenced | **Met** | `build-audit` with `-Wall -Wextra -Wpedantic`, 903.6 s rc=0; 172 unique warnings recorded in §6.1. No suppression flag used, no `-Werror`. |
| A3.3 clang-tidy runs with the proposed check list and per-check counts are recorded | **Met** | §7.1 command and counts, §7.2 all 40 fired checks with unique counts. |
| A3.4 clang-format diff count per file is recorded; **zero** files are reformatted | **Met** | §8: 68,409 drift lines over 143 files with per-file figures for the four worst; no file written (verified in §17 — the committed diff is `docs/` only). |
| A3.5 Sanitizer run is PASS with counts, or a documented blocker; the clang++ path must be attempted | **Met, with a B0 correction** | §9: clang++ path attempted, 186/188 green. The "0 ASan/UBSan/Leak reports" count was measured from the console log, which cannot contain passing-test output; §9.4 replaces it with the LastTest.log measurement (0 ASan errors, 93 UBSan pairs, 140 leak reports). The GCC libasan blocker stays documented as A1-S1. |
| A3.6 Coverage percentage of `src/` is reported with the tool used | **Met** | §10.2: `src/` line 93.82 %, branch 77.63 %, function 94.92 % by `llvm-cov` 23.1.6, with line/branch and production/test separated as the A3 brief additionally requires. |
| A3.7 No existing test result changes: the tests that passed before A3 pass in the audit tree | **Met** | Both audit trees ran the full registered set: 188 registered, 186 passed, the same 2 failed. The 2 failures reproduce in the pre-existing `build/` tree (§9.3), so nothing that passed before A3 fails after it. |

---

## 17. Verification

```
$ git diff --name-only 24ec77a..HEAD
docs/CODE_QUALITY_AUDIT.md
docs/CODE_QUALITY_BASELINE.md
docs/CODING_STANDARDS.md
docs/LOCAL_AI_HANDOVER.md
docs/LOCAL_AI_PROGRESS.md
docs/LOCAL_AI_TASK_TIMES.csv
docs/ROADMAP.md

$ git diff --name-only 24ec77a..HEAD | grep -v '^docs/'
(no output)
```

No file outside `docs/` was modified. `build/`, `build-audit/`, `build-san/` and
`build-cov/` remain untracked; no analyzer log, `.profraw` file or build artifact
was staged. Untracked private documents `blocks.odc` and `revolveFail.odc` were
never read, staged or committed, and `stash@{0}` was left untouched.

Tests actually executed in this session: the full registered CTest set (188 names)
twice — once in `build-san` (186 passed, 2 failed) and once in `build-cov`
(186 passed, the same 2 failed) — plus the 2 `command-panel-positioning*` tests twice
as controls, in `build-audit` and in the pre-existing `build/` tree (all four runs
failed identically). No other test run was performed, and no claim is made about any
other test.

Deviation from the plan, disclosed: the audit plan specifies a `-j4` build and `-j2`
CTest. All three analysis builds and both full CTest runs used **`-j2`** because host
memory was tight during this phase; this changes wall-clock durations only, not results.

---

## 18. Questions for Phase A4

1. Which of the 47 long / 87 complex / 105 deep functions are worth touching at all,
   given that the median function is 9 lines and complexity 3? The candidate set for
   A4 prioritisation is the intersection: `moveFeature`, `moveSelected`,
   `moveWithExterior`, `reconstructPlanarRimHole`, `resizeRadiusCertified`,
   `SketchProfileValidation::validate`, `PlanarFaceDeletion::rebuild`,
   `CadViewport::mousePressEvent`.
2. Is the session/transaction extraction (A3-H002) worth the 23-file blast radius,
   or is a documented invariant plus an assertion cheaper?
3. Which of the 4,406 uncovered production branches are refusal paths that *should*
   gain a test, and which are defensive and stay untested?
4. Should clang-format adoption be a single isolated whole-tree commit, and if so
   which config — A or B?
5. Which clang-tidy checks survive the exclusion of the four convention conflicts,
   and does that set justify a permanent gate?
6. Should the 129 test-side `-Wmissing-field-initializers` findings be fixed as a
   separate, low-risk commit before warning flags are enabled permanently?
7. Does the friend-list duplication (A3-F014) justify a test-access policy change,
   or is it acceptable cost for white-box geometry tests?

## 19. Carry-forward register

| Item | Status after A3 |
|---|---|
| A1-W1 (no warning flags) | Reconfirmed and quantified (A3-F008). Still open as a decision. |
| A1-S1 (Fedora GCC libasan link failure) | Unresolved on the host; worked around by the Clang route (A3-F009). |
| A1-L1 (OCCT licence wording) | Untouched, open. |
| A1 §4.5 clang-format recipe | Corrected: drop `-W` (A3-F003). |
| A1 §4.4 clang-tidy recipe | Confirmed working with `-p`; `--compile-commands-dir` rejected (A3-F001). |
| A2-F001 (CadViewport hub) | Reframed with measurements (A3-F013); **not closed**. |
| A2-F002 (session lifecycle coupling) | Quantified (A3-F012). |
| A2-F006 (tests hardest to write for the geometry-helper layer) | Corroborated by coverage (A3-F015). |
| A2-F015 / A2-F016 (acyclic graph, Qt-independent kernel) | Confirmed again (A3-F019). |
| A2-F003…F014, A2-H001…H004, A2-R1…R7, A2-Q1…Q7 | Carried forward unchanged. |
| `docs/LOCAL_AI_TASK_TIMES.csv` line 24 field-count defect | Still present, not rewritten (append-only rule). |
| Stale AGENTS.md "develop HEAD is 5ad48c6" line | Still present, not touched. |
| D3 mixed-DPI multi-monitor | Open; A3-F007 may share its root cause (A3-H004). |

## 20. Package B1 re-measurement

B1 replaces the one-off A3 analysis scripts with a maintained engine
(`tools/quality/`) and commits a compact, versioned baseline
(`docs/quality-baseline/`). The numbers below are the B1 measurement as produced
on the Fedora 45 host: clang 23.1.6, g++ 16.2.1, CMake 4.3.0, ninja 1.13.2,
Python 3.15.2, libclang binding `cursor-kinds=290`, OCCT 7.9.3 in `/lib64`, Qt
6.11.2. **Package B1.1 moved the authoritative baseline to the pinned reference
container** (clang 18.1.3), the toolchain GitHub Actions uses, and kept these
host figures under `docs/quality-baseline/comparison/fedora-clang-23.1.6/`; see
§21 for the authoritative figures and §16 of `docs/CODE_QUALITY_AUDIT.md` for
why the host set cannot be used as the CI baseline. The reason the container
was a "cross-check only" in B1 (B1-F005) is itself recorded as resolved for
measurement purposes in B1.1.

Reproduction (host, from the repository root):

```
cmake -S . -B build-audit -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build-audit -j4
python3 tools/quality/quality.py measure --compile-db build-audit/compile_commands.json --workers 2
python3 tools/quality/quality.py warnings --compile-db build-audit/compile_commands.json --workers 2 --out docs/quality-baseline/warnings.json
python3 tools/quality/quality.py tidy --compile-db build-audit/compile_commands.json --workers 2 --out docs/quality-baseline/tidy.json
python3 tools/quality/quality.py format --out docs/quality-baseline/formatting.json
python3 tools/quality/quality.py selftest
```

Measured durations on this host: `measure` 78 s (re-run after the B1-F008
correction), `warnings` 208 s, `tidy` 531 s at the first host run and 847.36 s at the
regeneration after the B1-F018 identity change (same 148 files, same check set, same
counts, so the difference is host load rather than measurement scope), `format` 5 s,
`selftest` 31 legs in 62.25 s on the B1-F018 tree and 60.88 s then 62.26 s on two runs of the
fixed tree (the 24-leg
run at 67.2 s predates the five gate-identity legs); the same 31 legs pass in 1.04 s inside
the reference container, where clang-tidy 18.1.3 starts far faster than the Fedora 23.1.6
binaries. `gate` (`quality.py check`) reports 0 mandatory and 0 informational
findings against this baseline in 37.8 s (92.3 s on the first run of this session).
The same gate on the CI toolchain behaves as the version guard intends: quality run
`47655703711` for head `55eb081` printed `analyzer versions differ from the baseline`
(`libclang-python: baseline=cursor-kinds=290 current=cursor-kinds=209`, `clang++: baseline=clang
version 23.1.6 current=Ubuntu clang version 18.1.3`, `g++: baseline=g++ (GCC) 16.2.1
current=g++ (Ubuntu 13.3.0)`) and then **0 mandatory, 34 informational findings**, every one
of them a `new_complexity_breach` marked `version_sensitive=True`. Those 34 rows are not
treated as new debt and not folded into this baseline: they are the expected consequence of
comparing a 23.1.6-measured baseline against a 18.1.3 measurement, and they are the reason
the committed baseline is labelled with the toolchain that produced it.

| Measurement | A3 | B1 host | Explanation of the difference |
|---|---|---|---|
| Corpus files | 110 production + 88 test | 110 production + 106 test + 1 tooling | 18 test translation units were added by the PRs merged after A3 (P3B, P3B.2.4, B5, D2 groups). B1 also classifies `tools/quality/quality.py` as tooling. |
| Production physical / code lines | 24,898 / 22,993 | 24,898 / 22,993 | Identical. An earlier B1 run reported 24,603 code lines because the file-level counter treated comment-only lines as code; the engine now uses the same comment-stripping rule as the function-span counter (recorded as B1-F008). |
| Test physical / code lines | 27,343 / 25,582 | 28,517 / 26,636 | The 18 added test translation units above; the counting rule is unchanged. |
| Functions (production / test / total) | 954 / 1,130 / 2,084 | 960 / 1,198 / 2,158 | B1 also counts function definitions declared in `src/*.h` (109) and `tests/*.h` (65); A3 scanned `.cpp` only. |
| Classes | 251 combined inventory | 161 production + 106 test = 267 | B1 classifies classes by corpus role and counts declarations in headers as well as in `.cpp`. |
| Functions with cyclomatic complexity > 15 | 87 | 85 | Scope difference above. Not attributed function by function; the B1 figure is the one the gate compares against. |
| Max nesting depth (functions > 6) | 14 (105) | 9 (16) | **Methodology difference, not a code change.** B1 measures the maximum depth of *nested* control-flow statements along one path, so sequential siblings do not accumulate depth; the A3 counter accumulated across siblings and reported higher figures for the same code. |
| Functions with more than 5 parameters | 27 | 28 | Scope difference above. |
| Include graph | 207 edges / 91 nodes, acyclic, max fan-in 23 (`src/CadViewport.h`) | 516 edges / 216 nodes, acyclic, max fan-in 57 (`src/CadViewport.h`) | A3 graphed production `src/` only; B1 graphs the whole corpus, so nodes and edges grow. Acyclicity is preserved, and B1 makes the check permanent. |
| Kernel/UI boundary | 21 command-layer includes of `CadViewport.h` | 52 upward edges (`L1->L2` 28, `L1->L4` 2, `L4->L5` 22), 17 Qt includes in lower layers | B1 classifies edges by the approved module layer rather than by hand-picked file pairs. |
| Compiler warnings | 21 unique clang over the 60 production TUs; 172 unique GCC over the full build | 123 occurrences / 41 unique / **0 correctness-class** | Same `-Wall -Wextra -Wpedantic` flags; B1 measures every corpus translation unit through the compile database and separates OpenDesigner diagnostics from third-party ones. |
| clang-tidy findings | 11,139 | 9,498 occurrences / 1,367 unique signatures, tiers I 8,292 / M 1,206 | Different check set: B1 uses the maintained `config/clang-tidy.yaml` (30 selectors expanding to 309 checks) instead of A3's ad-hoc list. Not a code-quality improvement claim. |
| Formatting | not measured | 215 of 216 files deviate, 37,145 deviating lines | Advisory only; no repository-wide reformat without separate maintainer approval. |
| Header context footprint | not measured | 50 headers / 47,597 estimated tokens / largest `src/CadViewport.h` 11,653 | New: `ceil(chars / 4)` estimate, for the ~32K local-model context budget. |

Sanitizer classification, timeout policy and container-cleanup results are in
`docs/CODE_QUALITY_AUDIT.md` §14-15 and `docs/quality-baseline/sanitizer.json`;
the A3 §9.4 "0 sanitizer reports" statement stays as written and is superseded,
not edited.

## 21. Package B1.1 authoritative baseline (reference container)

The committed gate baselines in `docs/quality-baseline/` are now generated
inside the pinned reference container (`ci/Containerfile`: Ubuntu 24.04, Qt 6.4.2,
OCCT 7.9.3, clang / clang-tidy / clang-format 18.1.3, CMake 3.28.3, ninja 1.11.1,
g++ 13.3.0, Python 3.12.3, libclang binding `cursor-kinds=209`) - the same toolchain
GitHub Actions runs. The Fedora host figures in §20 stay as the comparison set.

Reproduction (from the repository root):

```
ci/local-ci.sh quality
cp /tmp/opendesigner-ci-san-logs/{metrics,warnings,tidy,formatting}.json docs/quality-baseline/
```

Measured durations inside the container: `check --workers 4` 162 s (99 s on a
warm tree), `--workers 1` 405 s, `--workers 2` 191 s with byte-identical output
(md5 `7c81a4093b2b5445db8fa77cdff86c4e`), `warnings --gate` 80 s, `tidy` 622 s.

| Quantity | Reference container 18.1.3 (committed) | Fedora host 23.1.6 (§20) |
| --- | --- | --- |
| Corpus files (production / test / tooling) | 110 / 106 / 1 | 110 / 106 / 1 |
| Physical lines (production / test / total) | 24,898 / 28,517 / 53,415 | identical |
| Code lines (production / test / total) | 22,993 / 26,636 / 49,629 | identical |
| Functions (production / test / total) | 959 / 1,086 / 2,045 | 960 / 1,198 / 2,158 |
| Classes (production / total) | 154 / 218 | 161 / 267 |
| Functions `ccn > 15` (production / test) | 127 / 47 | 85 / 18 |
| Max cyclomatic (production), mean | 127, 7.89 | 72, 5.86 |
| Nesting `> 6` production, max, mean | 25, 11, 1.73 | 16, 9, 1.37 |
| Functions `> 80` lines (production / test), max | 47 / 85, 542 | 47 / 88, 542 |
| Parameters `> 5` production, max | 28, 10 | 28, 10 |
| Include graph (edges / nodes / cycles / max fan-in) | 516 / 216 / 0 / 57 `src/CadViewport.h` | 516 / 216 / 0 / 57 |
| Cross-file duplication (spans / lines / files) | 8 / 192 / 2 | 8 / 192 / 2 |
| Header footprint (headers / estimated tokens / largest) | 50 / 47,597 / 11,653 `src/CadViewport.h` | identical |
| Architecture layers (L1-L5) and upward edges | 49 / 17 / 3 / 24 / 17, 52 upward | identical |
| Protected-path occurrences (tolerance / certification / refusal / validity / kernel safety) | 18 / 88 / 11 / 9 / 29 | identical |
| Compiler warnings (occurrences / unique / correctness-class) | 133 / 51 / 0 | 123 / 41 / 0 |
| clang-tidy (findings / unique signatures / tier M / tier I) | 24,386 / 870 / 1,093 / 23,283 | 9,498 / 1,367 / 1,206 / 8,292 |
| clang-tidy checks (configured / enabled) | 30 / 243 | 30 / 309 |
| Analysis failures carried in the baseline | 23 of 148 analysed | 1 of 148 |
| Formatting (files / clean / deviating files / deviating lines) | 216 / 1 / 215 / 37,144 | identical |
| Zero-record corpus files (`unmeasured_files`) | 31 | 9 |

The rows that differ are exactly the analyzer-version-dependent ones; corpus,
line, graph, duplication, footprint, boundary and formatting measurements are
identical in both environments, which is what makes the split defensible.
`sanitizer.json` is unchanged and remains a Fedora-host artifact.
