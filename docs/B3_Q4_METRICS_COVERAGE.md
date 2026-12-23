# B3-Q4 — header reference compilation contexts in the measurement engine (B1-F006)

Snapshot 2026-12-19 UTC; Mistral Vibe; worktree `/home/jeroen/OpenDesigner-develop`;
branch `refactor/v0.5.7-b3q4-metrics-coverage`; starting commit
`4a8223a6196963fc79a6538ad064781ab53cd3f5` (= `origin/develop`, fast-forward only),
initially clean. No commit, push or PR was made: the three changed files are
uncommitted in the worktree. All results below were executed in this session unless
marked historical or predicted. A same-day review round added the pinned-container
metrics evidence in the "Review and pinned-container validation" section; the full
container quality route is still not run, and no commit, push or PR was made in
either round.

Approved scope: correct header reference compilation flags in `tools/quality/`,
close the four known Qt header measurement gaps, distinguish declaration-only headers
from measurement holes without hiding files, add regression tests and a negative
control. Production C++, geometric tolerances, certification rules, all committed
baselines, coverage and exit policies are unchanged. Baselines were **not**
regenerated and the reference container quality route was **not** run.

## Root cause

`metrics.measure_corpus` parsed every corpus file that has no compile-database
entry — i.e. every header — with the flags of the **first** selected file that does
have an entry. A header's include directories therefore came from an arbitrary
production unit:

* `src/MainWindow.h`, `src/NativeDocument.h`, `src/SketchProjectionPanel.h` and
  `tests/MainWindowTestHelpers.h` resolved their Qt includes only by accident of
  which unit happened to be first, and failed under the container's Qt 6.4.2
  layout (the four Qt gaps of B1-F006).
* Nine host headers produced neither a function nor a class record, and the engine
  could not say whether that was a hole or a declaration-only header, because
  libclang reports an unresolved include as a *diagnostic*, not an exception:
  `index.parse` returns a translation unit whose subtree for that file is simply
  empty. That silence is how B1-F006 survived B1.1.

Three further facts were established by execution during this task:

1. `header_inclusion_map` initially scanned quoted includes with a pattern that
   lacked `re.MULTILINE`, so it matched nothing. The regex bug was caught by the
   real-corpus probe, not by the self-tests, because the shared `compile_db`
   fixture gives every unit identical commands and cannot reproduce the gap.
2. Parsing a header as the main translation unit makes clang emit
   `#pragma once in main file` for **every** `#pragma once` header. Treating that
   as evidence of a hole put 69 of 69 headers into the hole class — the same
   failure mode in the opposite direction. It is an artifact of the measurement
   method, not of the file, and is excluded by name in
   `metrics.HEADER_MAIN_FILE_ARTIFACTS`.
3. libclang recovers from a missing include and still records the declarations it
   can parse, so record counts alone cannot prove a header was measured. The
   negative control asserts on diagnostics and classification, not on zero records.

## Implementation

All changes are inside the measurement engine; `gate.py`, `corpus.py`,
`selection.py`, `boundaries.py`, `tidy.py`, `compiler_warnings.py` and every
committed baseline are untouched.

| File | Change |
| --- | --- |
| `tools/quality/metrics.py` | `header_inclusion_map` (lexical scan of quoted `#include "..."` over the selected corpus, resolved by exact corpus-relative path then basename); `header_reference_contexts` (deterministic breadth-first search over a sorted frontier to the first includer that has a compile-database entry, reporting the `via` chain); `_parse_diagnostics` (severity ≥ 2 diagnostics located in the parsed file, deduplicated and sorted, `HEADER_MAIN_FILE_ARTIFACTS` excluded); `_measure_one`/`_call_measure` return `(relative, functions, classes, error, diagnostics)`; `measure_corpus` resolves one context per header, caches it per context TU, and keeps the old fallback for headers with no consumer; three-way classification and three new report keys `declaration_only_files`, `parse_diagnostics`, `detail.header_contexts`. |
| `tools/quality/quality.py` | `measure()` payload carries the three new keys; `print_summary` prints `DECLARATION-ONLY FILES` and `PARSE DIAGNOSTICS` blocks; the `module` command prints a `DECLARATION-ONLY:` block. |
| `tools/quality/selftest.py` | `compile_db_with_includes` helper (per-TU flags — the shared fixture cannot express the gap) plus three legs and their registrations. |

Classification rule, in this order, for a file that produced no records:

* diagnostics located in the file → `unmeasured_files`, detailed in
  `parse_diagnostics`;
* no diagnostics, a header, and a resolved consuming context →
  `declaration_only_files`;
* anything else → `unmeasured_files`.

Translation units always stay in `unmeasured_files` when they produce no records,
and a header with no consumer in the corpus keeps the old fallback path, so no
file is hidden by the new class. Gate policy is unchanged: `gate.py` still reports
only a file that *newly* stops producing records, as informational.

## Measurement, before and after (host, same compile database)

Compile database: `build-b3q4/compile_commands.json` (439 KB, configure-only tree
created with `-DOpenCASCADE_DIR=/opt/occt-7.9.3/lib/cmake/opencascade
-DQt6_DIR=/usr/lib/x86_64-linux-gnu/cmake/Qt6`). The pre-existing `build/` tree is
foreign and stale and was not used. Host: g++ 15.3.0, clang 22.1.8, cmake 4.3.4,
Python 3.14.8, `libclang-python=cursor-kinds=289`.

| Run | Command | Wall | Exit |
| --- | --- | --- | --- |
| before | `python3 tools/quality/quality.py check --compile-db build-b3q4/compile_commands.json --out /tmp/b3q4/before-metrics.json` | `2026-12-19T00:03:16.298Z` → `00:09:22.638Z` (366.3 s) | 0 |
| after | same command, `--out /tmp/b3q4/after-metrics.json` | `2026-12-19T00:41:26.414Z` → `00:44:29.483Z` (183.1 s) | 0 |

Both runs: `quality gate: 0 mandatory, 3 informational findings`
(`new_test_tolerance`, `corpus_file_count_change` test 107→109 and tooling 1→4,
all pre-existing on this host) plus the expected analyzer version-mismatch notice
against the container-built baseline.

A key-by-key diff of the two report JSONs, excluding the three new keys, shows
**exactly one** difference: `unmeasured_files` 9 → 0. Every metric is identical —
functions production 970 / test 1233 / total 2203, classes production 162 / total
276, `ccn_gt_15_production=127`, `length.gt_80_production=47`,
`nesting.gt_6_production=25`, `parameters.gt_5_production=27`, cycles 0, edges 523,
header footprint 48 357 estimated tokens over 50 headers. The correction changes
coverage attribution, not a single measured value, so the committed baselines stay
valid and no regeneration is required for this change to be correct.

After the change: `unmeasured_files` = 0, `declaration_only_files` = 9,
`parse_diagnostics` = 0 rows, `header_contexts` = 69 entries — 61 resolved through a
direct includer, 7 through an inclusion chain, 1 with no consumer
(`tests/experimental/BoxShadowObservationDetail.h`, which still produces records and
therefore stays measured).

Contexts chosen for the nine previously zero-record headers:

| Header | Context | Via |
| --- | --- | --- |
| `src/ChamferGeometry.h` | `src/ChamferGeometry.cpp` | direct |
| `src/DeleteFaceGeometry.h` | `src/DeleteFace.cpp` | direct |
| `src/FaceTransformGeometry.h` | `src/EdgeBlendFeatures.cpp` | direct |
| `src/FilletGeometry.h` | `src/EdgeBlendFeatures.cpp` | direct |
| `src/ModelingOperation.h` | `src/BooleanOperations.cpp` | `src/CadViewport.h` → `src/BooleanOperations.cpp` |
| `src/MoveFaceGeometry.h` | `src/CylindricalMoveGeometry.cpp` | direct |
| `src/PlanarFaceDeletion.h` | `src/DeleteFaceGeometry.cpp` | direct |
| `src/SketchProfileExtrusion.h` | `src/SketchProfileExtrusion.cpp` | direct |
| `src/SketchProfileRevolution.h` | `src/SketchProfileExtrusionTools.cpp` | direct |

The four B1-F006 Qt headers now get their own consuming context instead of an
arbitrary production unit: `src/MainWindow.h` → `src/MainWindow.cpp`,
`src/NativeDocument.h` → `src/MainWindow.cpp`,
`src/SketchProjectionPanel.h` → `src/SketchProjectionPanel.cpp`,
`tests/MainWindowTestHelpers.h` → `tests/ConstructionSessionTest.cpp`. On this host
no header carries a single significant diagnostic any more: the 69 rows that
appeared in the first after-run were all the `#pragma once in main file` artifact,
and after the artifact rule `parse_diagnostics` is empty.

## Regression evidence

| Command | Result |
| --- | --- |
| `python3 tools/quality/quality.py selftest` | `self-tests: 63 passed, 0 failed` (60 at branch start, +3 legs) |
| `python3 tools/quality/test_selection.py` | `Ran 28 tests in 6.894s` / `OK` |
| `python3 tools/quality/test_local_runner.py` | `Ran 8 tests in 2.728s` / `OK` |
| `bash ci/test-container-cleanup.sh` | `summary: 8 passed, 0 failed` |
| `python3 tools/quality/quality.py check --changed-from origin/develop --compile-db build-b3q4/compile_commands.json` | `0 mandatory, 3 informational`, `scoped against 0 changed files` (the three files are uncommitted, so the changed set is empty) |
| `python3 tools/quality/quality.py module --only src/FilletGeometry --compile-db build-b3q4/compile_commands.json` | prints `DECLARATION-ONLY: 9 headers measured through a consuming context, no function or class defined` |

New self-test legs:

* `header measured through its consuming context` — positive control. `src/QtLike.h`
  resolves `Support.h` only through `src/BConsumer.cpp`'s `-I`; the leg asserts the
  direct context, the transitive chain `['src/QtLike.h', 'src/BConsumer.cpp']` for
  `src/qtstub/Support.h`, that the class record appears, that the stub lands in
  `declaration_only_files`, and that `src/Orphan.h` — no consumer in the corpus —
  stays in `unmeasured_files`.
* `header without a context reports its diagnostics` — negative control. With the
  consumer excluded through `CORPUS_MANIFEST_ENV`, both headers get `context: None`,
  `declaration_only_files == []`, the stub stays in `unmeasured_files`, and
  `src/QtLike.h` carries `severity=4: 'Support.h' file not found`. This leg is what
  proves the gap is real and that the new class cannot excuse a hole.
* `include-guard artifact is not a measurement hole` — pins the artifact rule: a
  `#pragma once` header with a real context and no definitions must be
  declaration-only with no `parse_diagnostics` row.

## Review and pinned-container validation (B3-Q4.1, 2026-12-19)

A second round reviewed the uncommitted implementation and validated it inside the
pinned reference containers. **No implementation defect was demonstrated and no
source file was changed in that round**: every review question was answered by
executed evidence, listed below.

### Pinned reference-container measurement (metrics-only, configure-only)

Route: `ci/local-ci.sh stage` → `ci/local-ci.sh container-action cmake -S /work -B
/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DOPENDESIGNER_BUILD_TESTS=ON
-DCMAKE_EXPORT_COMPILE_COMMANDS=ON …` → `ci/local-ci.sh container-action bash -c
"python3 /work/tools/quality/quality.py measure --compile-db /build/compile_commands.json
--workers 4 --out /build/metrics.json"`, with
`OPENDESIGNER_QUALITY_CORPUS_MANIFEST=/work/quality-corpus-manifest.txt` and
`OPENDESIGNER_CI_RUN_ID=b3q4-review`. No compilation, no gate, no baseline access.
Driver script: `/tmp/b3q4/container-metrics.sh`.

| Run | Image | Configure flags | Result |
| --- | --- | --- | --- |
| A | `opendesigner-ci-occt793:latest` | `-DOPENDESIGNER_ENABLE_BOX_SHADOW=ON -DOPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=OFF` | exit 0; `unmeasured_files` **18** (all `tests/experimental/Section*`: 11 `.cpp` + 7 `.h`), `declaration_only_files` 9, `parse_diagnostics` 2, `header_contexts` 69 of which 62 have a context; functions 970/1124/2094, classes 162/234, `ccn_gt_15_test` 48 |
| B | `opendesigner-ci-occt793-q34d:latest` | as A plus `-DOPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=ON` | exit 0; `unmeasured_files` **0**, `declaration_only_files` 9 (identical list), `parse_diagnostics` 1, `header_contexts` 69 all with a context; functions 970/1234/2204, classes 162/276, `ccn_gt_15_test` 54 |

Measure legs, from artifact mtimes: A 225.0 s, B 169.0 s (container startup included
in both). Container toolchain: clang++ / clang-format / clang-tidy 18.1.3, cmake
3.28.3, g++ 13.3.0, Python 3.12.3, `libclang-python=cursor-kinds=209`.

Run A's configure log states `Boost.Multiprecision headers not found:
experimental-whole-section-lines is not built`, so those 18 files have no compile-database
entry in that image: the 18 remaining `unmeasured_files` are a dependency-policy
fact, not a measurement defect. Run B's image has the headers and the same engine
then measures them: 0 unmeasured. The 110-function / 42-class difference between A
and B is exactly that group.

The single `parse_diagnostics` row in both runs is
`tests/CommandPanelCrossScreenTest.cpp: severity=4: 'QApplication' file not found` —
the attested Qt < 6.11 inactive unit in the CI image, kept visible rather than excused.
Run A adds `tests/experimental/SectionVerifier.h: severity=4: 'boost/multiprecision/cpp_int.hpp
file not found`, the same Boost fact.

### The four B1-F006 Qt headers, individually, in both environments

| Header | Consumers | Context | Records | Diagnostics |
| --- | --- | --- | --- | --- |
| `src/MainWindow.h` | 34 | `src/MainWindow.cpp` | 1 fn, 2 cls (`MainWindow`, `QPrivateSignal`) | none |
| `src/NativeDocument.h` | 18 | `src/MainWindow.cpp` (no `NativeDocument.cpp` exists) | 0 fn, 4 cls (`NativeCameraState`, `NativeDocumentSnapshot`, `NativeDocumentStorage`, `NativePartState`) | none |
| `src/SketchProjectionPanel.h` | 2 | `src/SketchProjectionPanel.cpp` | 0 fn, 1 cls | none |
| `tests/MainWindowTestHelpers.h` | 2 | `tests/ConstructionSessionTest.cpp` | 7 fn, 2 cls (`PromptReport`, `UnsavedPromptGuard`) | none |

Host probe 9.429 s, container probe 6.649 s; the two outputs are identical field for
field. All four are absent from the committed baseline's `detail.per_file`, which is
the historical gap; they are now measured in both environments. `QPrivateSignal` is a
Qt macro artifact of the parse, pre-existing, and not a new finding.

### Declaration-only classification is honest

The nine files in `declaration_only_files` were censused with the engine's own
traversal (`tu.cursor.get_children` + `metrics._kind_name`) through their selected
contexts, 113.2 s over all 69 headers. Every one contains only `FUNCTION_DECL`
prototypes (`fn_definition` = 0), `NAMESPACE`, `PARM_DECL`, `TYPE_REF`,
`USING_DECLARATION`, and in two cases `ENUM_DECL` / `ENUM_CONSTANT_DECL`; none has a
function or class definition, which is exactly what the engine counts. `src/ModelingOperation.h`
is a single `enum class`, and enums are not function or class records — the class is
about the two record kinds the metrics engine measures. No header in the corpus
produced zero located declarations, so no header is silently empty.

### Context choice is measurement-neutral

The four most-consumed headers were measured through three distinct consumer contexts
each (30.3 s): `src/CadViewport.h` (58 consumers), `src/BRepReconstruction.h` (35),
`src/MainWindow.h` (34), `src/BRepCertification.h` (24). Function and class sets are
identical across contexts and diagnostics are zero, so the deterministic-but-arbitrary
pick inside a level changes no measured value. Across all 69 headers the chosen context
differs from the first sorted direct includer in 0 cases, and the 7 transitive chains
are single-node per level.

### Negative controls detect regressions

Four mutants of the changed code were run against the three new self-test legs
(`/tmp/b3q4/mutation.py`); every mutant is caught by at least one leg, and the
unmutated code passes all three.

| Mutant | Caught by |
| --- | --- |
| revert to a single reference TU (no per-header context) | legs 1 + 3 |
| `HEADER_MAIN_FILE_ARTIFACTS = frozenset()` | leg 3 |
| drop the `contexts.get(…).get("context")` guard, i.e. let any zero-record header be declaration-only | legs 1 + 2 |
| `diagnostics = []` in `_measure_one` | leg 2 |

Measurement-failure visibility is preserved separately: `measure_corpus` routes a
parse error to `failures` **before** the classification branch, so a file that cannot
be parsed can never land in `declaration_only_files`, and `quality.py` still returns
exit 2 on `measurement_failures`. Container runs A and B both report
`measurement_failures: 0, worker_failures: 0`.

### 31 / 13 / 18 reconciled

| Count | What it actually is |
| --- | --- |
| 31 | `docs/quality-baseline/metrics.json` → `unmeasured_files`: 13 headers + 18 `tests/experimental/Section*` files, measured in the container-built baseline |
| 18 | post-change container run A: the `Section*` group only, because that image has no Boost.Multiprecision headers and therefore no compile-database entries for them |
| 0 | post-change container run B, whose image has the Boost headers and quality contexts |
| 13, the other one | `docs/quality-baseline/tidy.json` → `summary.failed_files: 13` (149 files analysed, 24 760 findings, tier I 23 696 / M 1 064): files with no compile-database entry in the CI image. Numerically coincident with the 13-header count, a different quantity |

The 13 headers inside the 31 are `ChamferGeometry`, `DeleteFaceGeometry`,
`FaceTransformGeometry`, `FilletGeometry`, `MainWindow`, `ModelingOperation`,
`MoveFaceGeometry`, `NativeDocument`, `PlanarFaceDeletion`, `SketchProfileExtrusion`,
`SketchProfileRevolution`, `SketchProjectionPanel`, `tests/MainWindowTestHelpers`.
Nine became `declaration_only_files` and four became measured — the four Qt headers.

### Focused suites re-run in the review round

`quality.py selftest` 63 passed / 0 failed (1.2 s); `test_selection.py` 28 tests OK
(7.253 s); `test_local_runner.py` 8 tests OK (2.969 s); `bash ci/test-container-cleanup.sh`
8 passed / 0 failed (74.2 s). 99 quality regressions plus 8 ownership checks, all exit
0. `podman ps -a` is empty afterwards and `OPENDESIGNER_CI_RUN_ID=b3q4-review
ci/local-ci.sh cleanup` exits 0 with nothing to remove.

### One latent clarity issue, found in review and fixed in B3-Q4.3

In `header_reference_contexts`, once a level yielded a match the loop kept scanning
that level, so the winner was the **last** match in sorted order rather than the first.
The result was still deterministic and measured neutral on this corpus (0 of 69 headers
differ from the first sorted direct includer), but the docstring promised first-match
semantics. B3-Q4.3 adds the missing outer `break` and a regression leg that fails
without it; see the B3-Q4.3 section at the end of this document.

## Limitations and remaining work

* **Container behaviour is now measured** (review round above): run A leaves 18
  `tests/experimental/Section*` files unmeasured because that image has no
  Boost.Multiprecision headers, run B leaves 0. The remaining half of B1-F006 is
  therefore a dependency-policy decision, not a measurement defect, and stays open.
* **Baselines are unchanged.** `docs/quality-baseline/metrics.json` still lists 31
  `unmeasured_files`; the new `declaration_only_files` key is absent from it. B3-Q4.3
  established that no structural migration is required for the gate to pass (see
  below), so a refresh is an accuracy improvement, not a prerequisite, and stays a
  separate authorized task with the README commands.
* The header is parsed as the main translation unit with the consumer's flags, not
  as part of the consumer's own parse. Records are attributed to the header itself;
  records that only exist inside the consumer's body are not counted for the header.
  Parsing each TU once and attributing records across files would be a larger
  refactor with baseline consequences and was not attempted.
* `quality.py check --changed-from` defaults to `build-audit/compile_commands.json`;
  on this worktree that path does not exist, so `--compile-db` must be passed
  explicitly. Pre-existing behaviour, not introduced here.
* `module --only <path>` measures the module plus its include closure; the
  `DECLARATION-ONLY` block therefore lists all nine headers, not only the module's.
* Not run: the full CTest suite, GUI/HiDPI/Fedora KDE legs, sanitizers, the
  container quality and sanitizer routes. This task changed no C++ and no test
  registration, so those legs are unaffected.

## B3-Q4.3 — final acceptance and B1-F006 closure (2026-12-19)

**Scope.** Correct the documented first-match inconsistency and guard it, assess the
one remaining parse diagnostic in reference container B without suppressing it, re-verify
that declaration-only headers and inactive experimental contexts stay explicitly reported,
run the full pinned reference-container quality route plus the quality regressions and
ownership checks, decide whether a baseline migration is actually required, and record
the evidence. No production C++, no tolerance, certification, coverage or gate-policy
change; no baseline regenerated; no commit, push or PR.

### The first-match fix and its regression leg

`header_reference_contexts` stopped the inner include scan but not the outer
`for current in sorted(frontier)` loop, so within one BFS level the winner was the
**last** includer in sorted order. One statement added after the inner loop:

```python
                if found is not None:
                    break
```

and the docstring tightened to "stops at the first unit with an entry, so the shallowest
includer wins and, within one depth, the first name in sorted order". These are the only
two `metrics.py` edits in this round.

New self-test leg `t_header_reference_context_prefers_first_includer`, registered as
`header context search stops at the first includer`. The fixture needs **two frontier
nodes at the same depth** to discriminate — a single-includer fixture passes under
either semantics, which is why an earlier attempt at this leg was useless:

| fixture file | role |
| --- | --- |
| `src/AA.cpp` | `-D OD_ENABLE_API`, includes `MidA.h` |
| `src/ZB.cpp` | no define, includes `MidZ.h` |
| `src/MidA.h`, `src/MidZ.h` | both `#include "Shared.h"` |
| `src/Shared.h` | class inside `#ifdef OD_ENABLE_API` |

Assertions: context `src/AA.cpp` via `['src/MidA.h', 'src/AA.cpp']`, the class recorded,
`declaration_only_files == ['src/MidA.h', 'src/MidZ.h']`, `unmeasured_files == []`,
`parse_diagnostics == []`.

**Negative control** (`/tmp/b3q4/negctl-b3q4.3.py`, mutant tree
`/tmp/b3q4/mutant-last-match-in-level`): with the outer `break` removed the new leg
fails — `context=src/ZB.cpp via=['src/MidZ.h','src/ZB.cpp'] classes=0
declaration_only=[...,'src/Shared.h']` — while the three earlier B1-F006 legs still
pass. The new leg is therefore the specific guard for this behaviour, not a duplicate.

### The fix is measurement-neutral

Host re-measure after the fix:
`python3 tools/quality/quality.py check --compile-db build-b3q4/compile_commands.json
--out /tmp/b3q4/after-fix-metrics.json` → **0 mandatory, 3 informational**
(`new_test_tolerance`, `corpus_file_count_change` test 109 vs 107, `tooling` 4 vs 1).
Key-by-key leaf diff against the pre-fix `/tmp/b3q4/after-metrics.json`: **335 leaf
keys, exactly one differs** — `detail/header_contexts`, `src/SketchProfileSweep.h`
moved from `src/SketchProfileExtrusionTools.cpp` via
`['src/SketchProfileRevolution.h', ...]` to `src/SketchProfileExtrusion.cpp` via
`['src/SketchProfileExtrusion.h', 'src/SketchProfileExtrusion.cpp']`, i.e. the
shallower/first includer. All records, counts, `unmeasured_files`,
`declaration_only_files` and `parse_diagnostics` are identical, so no baseline value
moves.

### Full pinned reference-container quality route

```bash
OPENDESIGNER_CI_IMAGE=opendesigner-ci-occt793-q34d:latest \
OPENDESIGNER_CI_SANITIZER_LOGS=/tmp/b3q4/quality-route-logs \
ci/local-ci.sh quality          # started 2026-12-19T09:04:40.970Z
```

The `quality` action configures with `OPENDESIGNER_CI_BOX_SHADOW=ON
OPENDESIGNER_CI_QUALITY_CONTEXTS=ON` (`ci/local-ci.sh:259`), and
`cmake/QualityCoverage.cmake` refuses that configuration without
Boost.Multiprecision headers, which is why the route runs in the `q34d` image built
from the current `ci/Containerfile` (it installs `libboost-dev`, so the
`tests/experimental/Section*` target configures and supplies real contexts).

| stage | result |
| --- | --- |
| self-tests | **64 passed, 0 failed** (63 before this round's leg) |
| `check` gate | **0 mandatory, 3 informational** |
| `warnings` | 0 mandatory, 0 new findings, 1 pre-existing analysis failure |
| `tidy` | 0 mandatory, 70 new findings — all tier I, concentrated in `tests/experimental/*` — plus 1 pre-existing failure |
| `formatting` | advisory: 218 deviating files, 37 502 deviating lines |
| final line | `quality exit status: 0` |

Route metrics: `unmeasured_files []`, `declaration_only_files` 9, `parse_diagnostics`
1, **69/69 header contexts resolved**, classes 162/276, files 110/109/4,
`measurement_failures` and `worker_failures` empty. The four Qt headers resolve through
real consumers: `src/MainWindow.h` → `src/MainWindow.cpp`, `src/NativeDocument.h` →
`src/MainWindow.cpp`, `src/SketchProjectionPanel.h` → `src/SketchProjectionPanel.cpp`,
`tests/MainWindowTestHelpers.h` → `tests/ConstructionSessionTest.cpp`.

### The one remaining parse diagnostic, assessed rather than suppressed

Container B reports `tests/CommandPanelCrossScreenTest.cpp: severity=4:
'QApplication' file not found`. The chain is verified end to end: the file has **no
compile-database entry in either container** because `CMakeLists.txt:285-287` gates
`OpenDesignerCommandPanelCrossScreenTests` on Qt ≥ 6.11 and the pinned image carries
Qt 6.4.2 (the same reason AGENTS.md records CI running 187 legs); with no entry and no
header context it is parsed with the fallback reference context, which is
`src/BRepCertification.cpp` — the first corpus file with an entry — whose flags contain
no Qt include directories. Its `detail.per_file` row is intact and identical in
containers A and B (`functions=12, max_cyclomatic=6, max_lines=105, max_nesting=4,
mean_cyclomatic=2.17, total_cyclomatic=26`) and the file is **not** in
`unmeasured_files`. The condition predates B3-Q4 and is already baselined as one of the
13 `failed_files` in `docs/quality-baseline/warnings.json`
(`"tests/CommandPanelCrossScreenTest.cpp: no compile-database entry"`). Verdict: a
compile-configuration artifact, not a header-context gap and not a measurement hole.
A follow-up that would remove it — giving entry-less `.cpp` files a derived context
too — is recorded but **not implemented**, being outside the approved scope.

### Declaration-only and inactive contexts remain explicitly reported

`quality.py module --only src/FilletGeometry --compile-db build-b3q4/compile_commands.json`
prints `DECLARATION-ONLY: 9 headers measured through a consuming context, no function or
class defined`. Re-staged and re-measured in container A (default pinned image,
`OPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=OFF`, existing build tree
`/tmp/b3q4/container-build-a`, 102.7 s): **18 unmeasured** — all
`tests/experimental/Section*` — 9 declaration-only, **2 parse diagnostics**
(`CommandPanelCrossScreenTest.cpp` `QApplication`;
`tests/experimental/SectionVerifier.h` `'boost/multiprecision/cpp_int.hpp' file not
found`), 62/69 header contexts. Nothing is hidden: an inactive or dependency-less
context shows up as an unmeasured file plus its diagnostic, never as a silent zero.

Inactive configured units are reported on a separate, explicit path. `cmake/QualityCoverage.cmake`
writes `build/quality-coverage-config.json`, and **both** container build trees carry
`{"path": "tests/CommandPanelCrossScreenTest.cpp", "condition": "qt-widgets-minimum",
"minimum": "6.11", "observed": "6.4.2", "reason": "Qt Widgets 6.4.2 is below 6.11
(cross-screen target intentionally inactive)"}`. `tools/quality/configuration.py` reads
that descriptor, `selection.py` folds it into the plan and `quality.py` prints
`INACTIVE <path>: <reason>`; the host descriptor records an empty list because host
Qt ≥ 6.11 makes the target active, and `test_selection.py` (28 tests OK) asserts the
`inactive_units` paths. A container `select --only src/FilletGeometry` leg was attempted
and returned `selection: not-applicable, units=0` with
`fatal: not a git repository: /home/jeroen/OpenDesigner/.git/worktrees/OpenDesigner-develop`
- the staged tree's git metadata lives outside the container - so the print path could
not be exercised inside the image; the record itself is verified in the descriptor files.

### Baseline migration: not required

`tools/quality/gate.py` compares only `unmeasured_files` (informational
`unmeasured_corpus_file`, carried when already baselined), `detail.duplicate_blocks`,
`metrics.files` counts and complexity breaches. The new keys
`declaration_only_files`, `parse_diagnostics` and `detail.header_contexts` are never
compared, so no structural migration is needed and the route exits 0 against the
committed baseline. Stale content remains in `docs/quality-baseline/metrics.json`:
its `unmeasured_files` still lists 31 entries = the 13 headers now covered (9
declaration-only + the 4 Qt ones) + the 18 experimental files. The effect is limited
to informational carry-over. A refresh would also absorb unrelated growth (baseline
tidy M 1064 / I 23 696 and `failed_files` 13 against route M 1 077 / I 24 416 and
`failed_files` 1; `files_analysed` 149 vs 150; classes 155/220 vs 162/276; files
test 107 → 109, tooling 1 → 4), so it is recommended as its own explicitly approved
action with the README regeneration commands, not folded into B3-Q4.

### Suites re-run in this round

| command | result |
| --- | --- |
| `python3 tools/quality/quality.py selftest` | 64 passed, 0 failed (host 1.27 s; container 64/0 with clang 18.1.3) |
| `python3 tools/quality/test_selection.py` | 28 tests OK (7.98 s) |
| `python3 tools/quality/test_local_runner.py` | 8 tests OK (3.15 s) |
| `bash ci/test-container-cleanup.sh` | 8 passed, 0 failed (74.9 s) |

Logs: `/tmp/b3q4/quality-route.log`, `/tmp/b3q4/quality-route-logs/` (selftest,
metrics, warnings, tidy, formatting), `/tmp/b3q4/after-fix.log`,
`/tmp/b3q4/measure-a-fix.log`, `/tmp/b3q4/selftest-b3q4.3.log`,
`/tmp/b3q4/selection-b3q4.3.log`, `/tmp/b3q4/runner-b3q4.3.log`,
`/tmp/b3q4/ownership-b3q4.3.log`, `/tmp/b3q4/negctl-b3q4.3.out`.
`podman ps -a` is empty after the route and the run-id cleanup exits 0.

## Next recommended step

B3-Q4.3 is accepted: the header half of **B1-F006 is closed** (69/69 header contexts
in the quality route, 0 unmeasured, 9 declaration-only reported explicitly) and the
remaining half is a dependency-policy decision for the experimental group, tracked
open. Next, in separate authorized tasks: (1) commit and PR the `tools/quality/`
change set; (2) refresh `docs/quality-baseline/*.json` inside the pinned container
with the README commands, recording the measured counts (18 unmeasured in the base
image, 0 in the Boost-capable image used by the quality route); (3) decide the
`tests/experimental/Section*` dependency policy, which is what would remove the last
container coverage gap.
