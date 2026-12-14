# OpenDesigner — Technical development handover
**Snapshot:**2026-12-14 | **Baseline:**`94ad93f` | **Branch:**`refactor/v0.5.7-b3q3-header-analysis` | Codex CLI0.177.4, B3-Q3.4d.2.

**Observer hardening validated; B2-F003 OPEN.** Allocation-free status/catch paths,
guarded TLS initialization, atomic publication/read, typed infinity and checked
event offsets remove all3 mandatory observer identities. Final focused/model
suite5/5 PASS (geometry, receipt/history/Undo, enabled/disabled observer),96 quality
regressions PASS; real observer compiler/tidy gates0. Header selection retains4
consumers/10 contexts, full150-TU inventory and explicit inactive Qt evidence.
The14 experiment identities still gate1,23 M occurrences; sources unchanged and
[each classification/proposal awaits approval](B3_Q3_4D2_DIAGNOSTIC_CLASSIFICATION.md).

See [results/commands/limits](B3_Q3_4D2_RESULTS.md), progress §51 and refactoring §22.
The [pinned analyzer](B3_Q3_4D1_RESULTS.md) is unchanged. Select image
opendesigner-ci-occt793-q34d:latest explicitly or rebuild. Staging now copies the
tracked analyzer C++ recipe sources while retaining private-file exclusions;
--target builds require the coverage-attestation target. Run xvfb-run beneath a
parent shell, not as container PID1. No baseline/policy weakening or outside
finding fix. Next: maintainer approval, then targeted14 corrections and full
reference acceptance. No push/PR/Q4.
[Q3.4c design](B3_Q3_4C_INVESTIGATION.md) and
[Q3.4b historical full validation](B3_Q3_4B_VALIDATION.md) remain available.

> This is a navigation and engineering handover, **not** a replacement for source inspection. The code and tests on the checked-out commit are authoritative. Historical conversations and older milestone names are not proof of current behavior. Never silently mark planned features implemented.

## 1. Mission, license, reference
OpenDesigner is an open-source cross-platform **history-independent, direct-modeling CAD** application inspired by CoCreate SolidDesigner / OneSpace Modeling 15.50 and version 16.0 (2008). It aims to reproduce useful interaction workflows with modern improvements, not to clone proprietary code or assets. License: **GPL-3.0-only** (check `LICENSE`). Linux is the currently validated desktop target; Windows/macOS are targets, not certified releases. iPadOS and Android tablet support and a platform-neutral touch-mode setting are roadmap aspirations.

**Non-negotiable modeling invariant:** edit the *current B-Rep*, not primitive creation labels, feature histories or provenance. Recognize analytic geometry from faces/edges/adjacency. A Boolean, imported or transformed shape should be evaluated by geometry and a certified material/validity result. Refuse unsupported operations precisely and non-destructively; never silently approximate geometry.

## 2. Authoritative reading order
1. `AGENTS.md` and `CLAUDE.md` — standing rules, architecture principles, tolerance policy,
   build/test limits, reporting and mandatory timing rules. Keep the two in sync.
2. `README.md` — present product scope and limitations.
3. `docs/ROADMAP.md` — version status, the merged-state section for PR #79, the open
   v0.5.7/v0.5.8 acceptance gates, and the **Code Quality & Architecture Audit** phase
   checklist. Its two normative companions are `docs/CODING_STANDARDS.md` (coding
   conventions, the upstream-vs-project conflict table C1–C10, complexity and length
   thresholds) and `docs/CODE_QUALITY_AUDIT.md` (phases A1–A6 with acceptance criteria,
   the reproducible measurement methodology and the measured tool inventory). The A2
   output is `docs/ARCHITECTURE_AUDIT.md`: the layer model, module inventory, dependency
   diagrams and the stable finding IDs A2-F001…A2-F019, hypotheses A2-H001…A2-H004,
   risks R1…R7 and open questions Q1…Q7. The A3 output is
   `docs/CODE_QUALITY_BASELINE.md`: the measured complexity, duplication, warning,
   clang-tidy, formatting-drift, sanitizer and coverage baseline, the coupling
   classification, and the stable finding IDs A3-F001…A3-F020 with hypotheses
   A3-H001…A3-H005. The A4 output is `docs/REFACTORING_PLAN.md`: the consolidated findings
   register with dispositions, the P0–P3 prioritisation, the permanent quality-gate tiers,
   the reproducible measurement mechanism, the behaviour-preserving geometry designs and
   the implementation packages B0–B10 with acceptance criteria and rollback strategies.
   Read all five before proposing any refactoring.
4. `docs/SHARED_BREP_RECONSTRUCTION.md` — the v0.5.7 shared B-Rep architecture: module
   ownership, certification pipeline, provisional pipeline, F2.9G.5A seam rule.
5. `CMakeLists.txt` — exact build targets, dependencies and test registration.
6. `docs/LOCAL_AI_PROGRESS.md` — current per-task handover snapshot and history.
7. `docs/LOCAL_AI_TASK_TIMES.csv` — append-only measured task timings.
8. `docs/FAST_DIRECT_MODELING_CERTIFICATION.md` — the certification ledger, including F2.9G.5A
   and the PR #79 test-harness repairs.
9. `docs/LOCAL_AI_ENGINEERING_OPERATIONS.md`, `docs/MISTRAL_VIBE_START.md`,
   `docs/LOCAL_AI_TECHNICAL_REFERENCE.md` (anchored at v0.4.9 — see its header note).
10. `docs/COMMAND_SESSIONS.md`, `docs/SELECTION_CONTEXT.md`, `docs/NATIVE_DOCUMENTS.md`,
   `docs/BREP_RECONSTRUCTION.md`, `docs/MOVE_FACE.md`, `docs/DELETE_FACE.md`,
   `docs/EXTRUDE_PROFILE.md`, `docs/REVOLVE.md`, `docs/SKETCH_EDITOR.md`,
   `docs/SKETCH_PROJECTION.md`, `docs/FACE_HISTORY_PERSISTENCE.md`,
   `docs/CROSS_SCREEN_HIDPI.md`, `docs/GUI_TEST_PLAN.md`,
   `docs/V049_INTEGRATION_REVIEW.md` and `docs/V056_KDE_ACCEPTANCE.md` — feature-specific
   detail; read before converting a roadmap bullet into an implementation claim.
11. Current `src/`, `tests/`, `.github/workflows/`, Git history and PR status.

Some previously discussed root-level files (`ARCHITECTURE.md`, `DECISIONS.md`, `CODEX_HANDOFF.md`)
were not found at the repository root of `develop`; only `AGENTS.md`, `CLAUDE.md` and `README.md`
exist there. Do not assume they exist; discover files before citing.

## 3. Build architecture (observed in CMake)
C++20, CMake >=3.21, Qt6 Widgets >=6.4, Open CASCADE, LibArchive. Fedora OCCT builds may require VTK CommonCore/IOImage targets to be found before OpenCASCADE. Main executable `OpenDesigner` includes `src/main.cpp`, `MainWindow`, `CadViewport`, `BooleanOperations`, `BRepReconstruction`, `MoveFaceGeometry`, `MoveFace`, `FaceOperations`, `FaceTransformGeometry`, `SelectionContext`, `NativeDocument`.

Dedicated libraries/targets:
- `OpenDesignerCommandPanels`: `CommandPanelPositioner`.
- `OpenDesignerBRepTopology` (CMakeLists.txt:33): `BRepTopology` — topology indexing,
  adjacency and analytic-support lookup shared by every direct-modeling command.
- `OpenDesignerBRepCertification` (CMakeLists.txt:36): `BRepCertification`, `BRepMeasurement`
  and `BRepInvariantSupport` — validity, volume/material certificates and the
  `BRepReconstruction::SupportDescriptor` / `TopologyIndex` implementations.
- `OpenDesignerConstruction`: `ReferenceGeometry`, `SketchDisplayBounds`,
  `ConstructionGeometry`, `SketchGeometry`, `SketchSpline`, `SketchSnapping`,
  `SketchOverdraw`, `SketchConstruction`, `SketchProjection` and the profile
  validation/build/extrude/revolve interfaces declared further down the file.
- `OpenDesignerCylindricalMoveGeometry`: headless geometry with Qt Core, no Qt Widgets/visualization
  dependency; also compiles `BRepReconstruction.cpp` and `BRepInvariantExtrusion.cpp`
  (CMakeLists.txt:77-78).
- `OpenDesignerDeleteFaceGeometry`: Delete Face and planar deletion geometry.
- `OpenDesignerEdgeBlends` (CMakeLists.txt:483): `FilletGeometry`, `ChamferGeometry`,
  `EdgeBlendFeatures`, `FaceTransformGeometry`.
- `OpenDesignerDebug`, `OpenDesignerDebugModel`: diagnostic model capture and inspection.

Header-only v0.5.7 additions with no own CMake target: `BRepTiming.h`,
`BRepMeasurementPrivate.h`, and the provisional pipeline
(`BRepProvisional.h`, `BRepProvisionalNegotiation.h`, `BRepProvisionalProviders.h`,
`ProvisionalBoxPreview.h`, `ProvisionalPlanarClearance.h`, `BRepSweepClearance.h`,
`BRepSweepConstruction.h`).

These are **build groupings**, not a claim of fully isolated architectural layers. Inspect headers/implementations to trace ownership and mutation boundaries. The large `CadViewport` and `MainWindow` translation units deserve special care when changing command lifecycle.

## 4. Functional inventory: implemented within certified scope
**3D and interaction:** Box/Cylinder/Sphere/Cone, direct Pull with exact dimensions, Move/Rotate Part, duplication, volume-centroid pivot, passive Face/Alt-Part selection with Ctrl modifiers, Structure Browser, visibility, material/color, orbit/pan/zoom, explicit command activation, manipulators, blue candidate preview, orange handles, one-step history, Boolean Unite/Subtract/Intersect, Keep Tools policy.

**Direct face edits:** Move Face on supported planar and cylindrical features, Rotate Face, Align Face (Coplanar/Parallel), Delete Face with conservative analytic reconstruction, material-preserving same-domain normalization and bounded planar-cell fallback. Cylindrical holes/bosses support lateral movement and explicit Trim/Extend policies in certified cases. Not arbitrary freeform reconstruction.

**2D / construction:** Workplanes, Axes, Points, sketch lines/circles/arcs, ellipse/elliptical arc foundation, analytic snapping, Overdraw, projection of eligible 3D vertices/edges/faces, profile validation and wire/face building, Extrude and Revolve with New Solid/Add Material/Remove Material where supported. A CMake source entry alone is not proof that Sweep is user-facing.

**Persistence:** native `.odc` BinXCAF/XCAF exact B-Rep, Part metadata, placement and camera; documented schema v1–v5 reader compatibility and version-dependent writing. Save while a preview is active must serialize *confirmed* geometry. Undo/Redo is session-local and is not persisted. Root assembly storage is not equivalent to completed nested-assembly authoring.

**Diagnostics:** ZIP debug-model export and isolated inspector; separate from `.odc` documents.

## 5. Invariants for every command
- A candidate must pass OCCT validity, expected solid/connectivity checks, topology/material occupancy certificates and operation-specific tolerances.
- The document and unrelated Parts must remain unchanged on invalid input, refusal, Cancel or failed preview.
- Explicit OK/Enter commits one chronological history transaction; Cancel/Esc commits none; Undo/Redo restores exact cached states.
- Selection, active Part, names, IDs, placements, color, visibility and browser rows must be preserved according to command semantics.
- Preview presentation must not be mistaken for canonical document geometry; clear all temporary AIS and command UI on termination.
- New/Open reset sessions/history/selection; Save/Save As preserve current session and write confirmed state.
- A topology-changing operation must not rely on primitive metadata or stale subshape IDs.
- Never broaden certified geometry scope by removing safety checks simply to pass a test.
- Command sessions go through the `CadViewport` accessors, never `commandSession_` directly:
  `engageCommandSession` is the only writer, `activeSession(site)` refuses with a diagnosis
  when no session is active, `findSession()` probes legal absence, `closeCommandSession` is
  the only closer. A `CommandSession*` handle is valid only until the next session-mutating
  call or `emit`; re-acquire it rather than caching across one.

## 6. Geometry and regression lessons
**OCCT and material equivalence:** after Boolean/face edits, remove redundant seams only when material equivalence and connectivity are certified. Shared B-Rep reconstruction has bounded planar-cell logic; unrestricted blends/freeform/complex trims remain open. Geometry and occupancy must be tested independently of triangulation.

**OCCT version behaviour differs and must be gated, not assumed.** Stacked-cylinder seam merging
is compiled only when `OCC_VERSION_HEX >= 0x070900` (`stackedCylinderMergeSupported`,
src/BRepReconstruction.cpp:244): CI's OCCT 7.6.3 keeps the previous guarded normalization
because `ShapeUpgrade_UnifySameDomain::IntUnifyFaces` loops there, while local OCCT 7.9.x merges.
Carrier identity for a shared seam is proven with 64-ulp axis/location/radius comparison, the
material side through `cylinderMaterialSide` rather than raw `TopoDS_Face` orientation, and
`stackedCylinderSeams` (src/BRepReconstruction.cpp:438). A locally green seam-merge result is
therefore not evidence for the CI toolchain, and vice versa.

**Cylindrical edits:** preserve trim edges and analytic support; use certified split-result fallback when unification is unsafe. Keep strict tolerance policy, including the historically used `1e-6` bound in affected offset cases; verify current code before relying on a numeric threshold. Test boundary holes, open notches, rotated rims, boss Trim/Extend and repeated edits.

**Qt/KDE:** native command-panel coordinates can differ from QWidget logical coordinates, especially under Wayland/XWayland and multi-monitor HiDPI. Distinguish test-fixture placement fixes from production cross-screen correctness. `docs/V049_INTEGRATION_REVIEW.md` explicitly leaves real cross-screen acceptance pending.

**Source-independent equivalence (2026-11-28, `tests/SourceIndependenceTest.cpp`):** compare
certified outcomes across creation routes — `BRepCertification::singleSolid`/`withinTolerance` at
1e-6, `BRepReconstruction::equivalent`, analytic volume, a 343-point occupancy grid and
`preservedFace` — never internal OCCT topology. Byte-exact `BRepTools::Write` stamps are only
valid for Undo and refusal atomicity. Load-bearing production semantics observed in code:
`duplicateSelectedParts` (src/CadViewport.cpp:979) keeps the source B-Rep and applies a 25 mm
world-X placement offset to `orientation`, never baking it into the shape; `importShape` replaces
the whole scene, so Part indices reset; `FaceTransformGeometry::draft` (src/FaceTransformGeometry.cpp:89)
refuses unless the axis location lies in the face plane and its direction is perpendicular to
the face normal, and `CadViewport::chooseFaceRotationAxis` leaves the default X axis when the
requested world axis is normal to the face; Delete Face on a hole or bore wall **fills** it,
increasing volume by the bore volume.

**Test environment:** GUI integration tests run against the live KDE desktop (`DISPLAY=:0`) fail
on window placement and keyboard focus (`test keyboard focus unavailable`, command-panel anchor
timeouts) rather than on geometry. Use `xvfb-run -a -s "-screen 0 1280x1024x24 +extension GLX"`
for full-suite claims, and never report those six failures as regressions without re-running them
under Xvfb.
**Xvfb alone is not sufficient on this host:** the interactive KDE Plasma session exports
`WAYLAND_DISPLAY=wayland-1` and `XDG_SESSION_TYPE=wayland` into the shell that runs the tests,
and Qt 6 prefers the Wayland backend whenever `WAYLAND_DISPLAY` is set — so the windows are
created on the live compositor instead of the Xvfb display, `activateWindow()` becomes a no-op
and `command-panel-positioning` / `-hidpi` fail with "numeric input did not acquire focus"
(0.66 s instead of 1.5 s). Reproduced with a 40-line Qt program containing no OpenDesigner
code, and cleared by `env -u WAYLAND_DISPLAY -u XDG_SESSION_TYPE` before `xvfb-run`, after
which focus is acquired in 10 ms. Correct local invocation:
`env -u WAYLAND_DISPLAY -u XDG_SESSION_TYPE xvfb-run -a -s "-screen 0 1280x1024x24 +extension GLX" ctest ...`

**Private fixtures:** locally supplied `.odc` crash/geometry cases may be untracked and confidential. Never commit, delete, alter or publish them. Use generated fixtures or explicit opt-in paths for regression replay.

## 7. Build and verification
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DOPENDESIGNER_BUILD_TESTS=ON
cmake --build build -j2
ctest --test-dir build --output-on-failure
```
GUI integration tests require a working X11/OpenGL desktop or a suitable Xvfb/software-GL environment. Do not assume `QT_QPA_PLATFORM=offscreen` works for Open CASCADE viewer tests. Use targeted CTest regex first, then full suite; report command, environment, pass/fail counts and skipped cases. CI green is not a substitute for Fedora KDE manual UI acceptance. `README.md` notes Windows/macOS not CI-validated. Review the current workflows before claiming cross-platform support.

**Baseline evidence:** historical v0.4.9 figures in `docs/V049_INTEGRATION_REVIEW.md` describe an
initial full suite with failures, corrected targeted reruns, and 86 cases with passing results
*across full and targeted runs*, not one clean full-suite pass. Its 47/47 manual checks are
*user-reported*. PR #68 is **verified merged** (2026-11-07, merge commit
`60d4bccc16efef762f01f099a1a850151e8cb020`); its 88/88 figure belongs to that PR's own run.
Never combine these figures as if they were the same run.

PR #79's CI evidence (run `45071533024` green at `0 tests failed out of 142`, and `develop`
`fb370e5` run `45172009344` failing only because `rotation-pivot` hit its 60 s `TIMEOUT` at
60.03 s) is **historical**: the registered-test count has moved since. `CMakeLists.txt` has 172 `add_test(` calls and 173 test names (the Fillet/Chamfer `foreach`
turns one call into two names; the source-independence matrix adds 16 scenario legs and the D2
pixel-scaling group adds 9 always-registered legs plus one opt-in framebuffer leg), 171 names
register locally because `move-face-box-shadow-observation` is gated off by default and
`viewport-pixel-scaling-framebuffer` needs `-DOPENDESIGNER_ENABLE_HIDPI_FRAMEBUFFER_TEST=ON`,
and CI runs 169 because
`command-panel-cross-screen` (Qt >= 6.11), `experimental-whole-section-lines`
(Boost.Multiprecision headers) and `move-face-box-shadow-observation`
(`OPENDESIGNER_ENABLE_BOX_SHADOW`, default `OFF`) are gated out of the CI image.
Recount from `CMakeLists.txt` and `ctest --test-dir build -N` before quoting any count: the
142/144 figures above belong to the 2026-11-23 tree.

## 8. Historical development timeline (high level)
- v0.1: Qt/OCCT viewer, browser, box and Linux CI.
- v0.20: primitives, Pull, sphere and cone workflows.
- v0.3–v0.3.2: Boolean operations, pivot, explicit command sessions.
- v0.3.3–v0.3.6: face move/rotate/align/delete, B-Rep reconstruction, diagnostic export and topology-safe workflows.
- v0.3.7: native `.odc` storage.
- v0.4.0+: construction objects, sketch editor, projection, profile validation/build, Extrude/Revolve, elliptical geometry and expanded regression coverage.
- v0.4.9: cylindrical Move Face, geometry and crash fixes, persistence/history validation,
  cross-screen HiDPI qualifications.
- v0.5.0-v0.5.2 (PRs #70-#72): feature-aware Fillet and Chamfer direct editing, circular Fillets
  with intelligent selection and cap-editing recovery, conical Fillet and Chamfer.
- v0.5.3-v0.5.5 (PRs #74-#76): Workplane and reference foundation; Show/Hide Workplanes and
  Move Face by Points; Advanced Sketch Curves.
- v0.5.6 (PR #78): interactive Trim, Extend and exact curve Overdraw. **v0.5.6 is the last
  released version** (`project(OpenDesigner VERSION 0.5.6)`).
- v0.5.7 (PR #79, merged 2026-11-23 as `fb370e5`, unreleased): shared B-Rep reconstruction
  modules, F2.9G.5A stacked-cylinder seam unification, provisional pipeline, test-harness
  repairs. Follow-ups merged by 2026-11-28: PR #81 (`064194e`, `rotation-pivot` CTest budget),
  PR #82 (`020a6e4`, legacy `.odc` compatibility for F2.9G.5A) and PR #83 (`14f524b`, one
  shared import-side schema predicate). The source-independence regression matrix is open as
  PR #84 against `develop`.

Read milestone-specific documents before converting this timeline into detailed release claims. Old milestone labels in `docs/ROADMAP.md` are historical, not semantic versioning guarantees.

## 9. Roadmap: separate from implemented features
Priority areas to validate and plan: persistent subshape identity; broader history-independent curved/complex B-Rep edits; cancellable expensive OCCT operations; reliable cross-monitor UI; assemblies with hierarchical single-file structure and optional external components; geometric assembly alignment by vertex/axis/face/edge and point-to-point sketch references; materials with visual properties and density; standard parts; network file access; STEP and other CAD import/export plus GLB/glTF and FBX; Windows/macOS validation and packaging; platform-independent touch-mode option and tablet UIs. Thread modeling is **not an approved scheduled milestone**. Check current roadmap before assigning phase/version or claiming work done.

## 10. Local AI environment and resource strategy
Intended offline workflow: Lenovo Legion RTX 3070 8 GB VRAM, 48 GB RAM, Fedora KDE, Ollama + Mistral Vibe with Qwen3-Coder, VS Code; Dell laptop may be a development client. No cloud Codex/Claude/API dependency. Overnight work is acceptable; limited VRAM/context means read **relevant files only**, use small task scopes and persist compact checkpoints. MCP integration is deferred until local workflow stabilizes. Exact model tag/quantization, context size and inference performance require local verification; do not invent settings.

## 11. Autonomous development contract
1. Read `MISTRAL_VIBE_START.md`, then `git status --short --branch`, `git log -1`, `README.md`, relevant roadmap and feature docs.
2. Check for untracked/private files and active work; never reset/clean/delete them.
3. Identify a single task and acceptance criteria; list affected files and failure risks.
4. Build baseline or run targeted tests **before** changes when feasible.
5. Implement a small, reviewable change, keeping geometric certification and command lifecycle.
6. Run focused tests, full suite when appropriate, and record manual GUI steps not yet executed.
7. Produce a session report: commit SHA, changed files, reasoning, test commands/results, limitations and next action.
8. Work on a dedicated feature branch; do not push protected branches, merge PRs, rewrite history, or publish private fixtures without explicit approval.
9. On uncertain topology/material semantics, stop and document choices rather than guess.
10. At handoff, leave a clean or precisely described working tree, with no unsupported success claims.

## 12. Immediate next investigation

**Current task handoff (2026-12-13):** B3-Q3.3 header-aware selection is
implemented on `refactor/v0.5.7-b3q3-header-analysis` at `64e5015`; see the latest snapshot
in `docs/LOCAL_AI_PROGRESS.md` §50 and design/implementation record in
`docs/REFACTORING_PLAN.md` §22. The pinned container passed 60 quality selftests
and 19 selection regressions; checkout runner tests passed 8/8. A measured
149-unit leaf-header probe took 57.418 s and correctly returned an error due to
27 missing compilation/coverage entries and 16 fallback reasons. Do not treat
that probe as a passing gate. Next, review compile-database coverage against the
full CI build before Q3.4 delivery validation. No Q4 work has started.

The following package-B3 material is retained as historical engineering context.

**As of 2026-12-10 package B3 — `finishLocal` request interface — is implemented,
validated, delivered for review and accepted by the maintainer's physical round** on
`refactor/v0.5.7-b3-finishlocal-interface` (baseline `95980d2`, the maintainer's merge
of PR #96; accepted head `244c74b`). Five facts a fresh session must not re-derive. **(1) The delivered
interface is `BRepReconstruction::LocalEdit`** (`src/BRepReconstruction.h:46-54`) with
the four-parameter signature
`finishLocal(const Neighborhood& source, const LocalEdit& edit, Result& result,
QString& error)` at all **13** call sites, each field bound by a C++20 designated
initializer; every field is a reference to a caller-owned object, so a `LocalEdit`
cannot outlive the call that constructs it, and production locals are named
`localEdit` because `moveBoundaryBoss` already owns a `const BossRadiusEdit* edit`.
**(2) The `finishLocal` body is the parent's, byte-for-byte,** behind a seven-line
alias block: B3.2's body rewrite tripped the certification-hash gate (B3-F002) and
the B3.2b restore is what keeps the changed-file gate at `0 mandatory, 0 new`
without regenerating a baseline. Protected rows shift by 0, +7 or +14 lines, which
`tools/quality/gate.py:214-238` does not report at all. **(3) B3.3 is the evidence
base:** full native suite **189/189 PASS** (`908.51 s`), reference-container quality
route exit 0 with both gated legs at `0 mandatory / 0 new` and self-tests 34/34,
and the toolchain-matched container measurement gives `finishLocal` parameters
**10 → 4** with cyclomatic 21 and nesting 3 unchanged. Never run
`ci/local-ci.sh quality` concurrently with `ci/validation.sh native`: host load
13-17 on 16 cores made one HiDPI leg exceed its `TIMEOUT 120`. **(4) Two findings
were open by design at that round:** B3-F001 (the `geometric_tolerance` protected-path pattern
matched prose, not `1.e-N` literals) and B3-F003 (`ci/local-ci.sh quality` runs
`tidy` and `format` without `--gate`, so a new tier-M clang-tidy finding cannot fail
that route). B3-F001 is **closed on `refactor/v0.5.7-b3q1-tolerance-gate`** by detector
revision 2 in `tools/quality/boundaries.py` plus the B3-Q1.5 baseline migration (408
`geometric_tolerance` rows in 53 files); B3-F003 is **closed locally by B3-Q2.4**
(2026-12-12), with reference-container acceptance on `25776b9` (see §49 of
`LOCAL_AI_PROGRESS.md`). `src/EdgeBlendFeatures.cpp`
(`certifyFillet`/`certifyChamfer`) is **deferred**, not part of B3. **(5) The maintainer's physical acceptance is complete
at the accepted head `244c74b`: 6/6 PASS, no notes, across B3.01 Planar Move Face,
B3.02 Cylindrical Move, B3.03 Radial Pull, B3.04 Delete Face, B3.05 Obround and
B3.06 Undo/Redo and Cancel.** The report carried check IDs and results only, so the
per-check scope wording in `docs/CODE_QUALITY_AUDIT.md` §18 is the repository's mapping
of those labels onto the `finishLocal` call paths, not maintainer text; the elliptical-cap
site (`src/BRepInvariantExtrusion.cpp:185`) has no check ID in that round and HiDPI/200%
observation of these paths is not covered. The maintainer subsequently merged
[PR #97](https://github.com/ProtonJeroen/OpenDesigner/pull/97) at `a662322`.

**B3-Q1.7 scanner correction.** Keep detector revision 2 and its baselines together.
The two masking gaps from Q1.6 are fixed with regression coverage; the complete
selftest suite passes 60/60 and all seven protected inventories and hash multisets
match the committed baseline. See `LOCAL_AI_PROGRESS.md` §48 for execution evidence.
**B3-Q2 local acceptance.** Tidy now uses the existing gate over the full corpus.
Q2.4 reference-container quality exited 0 with 60/60 selftests, explicit tidy
**0 mandatory / 0 new**, unchanged baseline JSON bytes and successful cleanup;
checkout runner integrations passed 8/8. Formatting stays advisory and existing
analysis failures stay visible without new failures. B3-F003 is closed on this
unmerged branch; header-only analysis remains deferred to B3-Q3. Do not treat this
as GUI/HiDPI acceptance or a release. Exact commands and limitations: §49.

**B3-Q2.5 delivery.** [PR #99](https://github.com/ProtonJeroen/OpenDesigner/pull/99)
targets `develop` at `23e69e5`. Delivery review found that the runner suite had no
permanent automated caller; commit `bfd2ffb` adds an unconditional mandatory step
to the existing Quality workflow for PR, develop-push and manual events. No C++
source, gate engine or baseline JSON changed. Build and Quality verification is
recorded in `LOCAL_AI_PROGRESS.md` §49; read the PR's current head checks before
claiming a new delivery commit green. No merge or Q3 work is authorized here.
Primary delivery verification on `bfd2ffb`: Quality passed 60/60 selftests and
8/8 runner regressions; Build remained blocked after two 186/187 attempts
(HiDPI revolutions timeout, then a different selection-context popup assertion).
Both failures and the successful `develop` comparison are retained in §49.
Final bookkeeping-head checks may follow that timing cutoff; inspect the PR's
latest exact head status rather than treating historical local acceptance as CI green.

**As of 2026-12-08 package B2 — command-session invariants — is implemented, validated,
delivered for review and accepted for delivery** on
`refactor/v0.5.7-b2-command-session-invariants` (baseline `dd0ef25`, the
merge of PR #95, which the maintainer merged). It is the first production-C++ package after
B1: 36 files, +1864/-1152 at head `9aa9e4e` including the four regenerated baselines, no
geometry, tolerance,
certification, persistence, selection or Undo/Redo change. Three facts a fresh session must
not re-derive. **(1) The `commandSession_`
contract is now explicit and is the pattern to follow in later `CadViewport` packages:**
`engageCommandSession(kind)` is the only writer of the optional and writes it as
`commandSession_.emplace(CommandSession{})`; readers are `activeSession(site)` (requires a
session, diagnoses absence with the call site through `reportAbsentSession`, returns
`nullptr`, caller refuses), `findSession()` (silent probe for legal absence) and
`beginCommandSession(...)` (returns the `CommandSession*` handle); `closeCommandSession(bool)`
is the single total closer. A cached handle is valid only until the next session-mutating
call, so re-acquire after every mutation or `emit`. Per decision D6 an invalid access is
diagnosed and the operation refused — no exceptions, no silent swallow. **(2) B1-F010 is
closed as a side effect:** the committed baseline's 10 clang-18.1.3
`is_constructible_v<CadViewport::CommandSession>` compile failures are gone — the reference
container now reports `files_analysed=149, failed_files=13`, all 13 being `no compile-database
entry` — so the changed-file gates can now analyse the `CadViewport` translation units for
real, and the bare `emplace()` form must still be avoided in new code. **(3) B2-F006 is
the gate trap to remember:** those 10 units had never contributed a baseline row, so the
first GitHub Quality run of the B2 branch blocked with `8 mandatory, 12 new findings
against tidy.json` over `changed source files: 22` on code B2 did not write. The fix was
the documented B1.1 baseline regeneration in the reference container (tier M 1,093 -> 1,066,
`failed_files` 23 -> 13) plus closing the two derefs that were B2's own; the scoped
container gate then reports `0 mandatory, 0 new findings` over the changed files. A
regenerated baseline is not a wider gate: it added 6 identities while removing 17, and
the lines B2 changed are absent from it. B2 also measured the contract's cost: two new
`ccn_gt_15_production` breach identities, informational by D10. Full detail is
`docs/CODE_QUALITY_AUDIT.md` §17 and `docs/ROADMAP.md` — do not restate it here. The
manual acceptance gate is now **closed**: the maintainer's physical round on the Fedora
KDE/Wayland desktop passed **14/14** checks (B2.01-B2.14) with no observations and no
deviations on 2026-12-08, recorded as maintainer-reported. **Status correction
(2026-12-09):** the maintainer has merged PR #96 into `develop` at `95980d2`, so B2
is merged and B3 is authorised - see the B3 paragraph above. The paragraphs below
are the pre-B2 state, kept for history.

**As of 2026-12-06 package B1.1 — quality baseline alignment — is implemented and delivered
for review** on `fix/v0.5.7-b1.1-quality-baseline-alignment` (baseline `7faf609`, the merge of
PR #94). It resolves **B1-F020** and the baseline-authority problem the B1 review left open,
and it supersedes three numbers in the B1 paragraph below: quality-tool self-tests are now
**34/34** on both toolchains, the authoritative baseline is the **reference-container clang
18.1.3** set rather than the Fedora host set, and the Fedora set lives under
`docs/quality-baseline/comparison/fedora-clang-23.1.6/`. Two facts a fresh session must not
re-derive: the committed `.clang-tidy` filter is `'(^|/)(src|tests)/'` — the B1 fixture
pattern `'.*'` was a temporary diagnostic, and third-party exclusion is enforced by
`tidy.py`'s realpath post-filter, not by the config pattern alone; and analyzer-dependent
counts, tier-M totals and function identity hashes are **toolchain-dependent**, so the two
baseline sets must never be mixed and the B1-F016 version guard is the only cross-version
rule. Full detail is `docs/CODE_QUALITY_AUDIT.md` §16 and `docs/CODE_QUALITY_BASELINE.md`
§21 — do not restate it here. B2 is not authorised until the maintainer reviews and merges
the B1.1 pull request. The two paragraphs below are the pre-B1.1 state, kept for history.

**As of 2026-12-06 package B1 — permanent incremental quality controls — is delivered and
under review** on `impl/v0.5.7-b1-quality-controls` (baseline `b9790da`, the merge of PR #93).
The permanent engine is `tools/quality/` (`quality.py measure|check|selftest`, libclang
`metrics.py`, `architecture.py`, `warnings.py`, `tidy.py`, `format.py`, `sanitizer.py`), with
the versioned reference baseline in `docs/quality-baseline/` (`metrics.json`,
`warnings.json`, `tidy.json`, `sanitizer.json`, `SUMMARY.md`) and `.clang-tidy` at the repo
root. Commands, tiers and policies live in `docs/CODE_QUALITY_BASELINE.md` §10 — do not
restate them here. What a fresh session must know first: the engine refuses to run on a
worker pool unless the caller is a `__main__` with the `if __name__ == "__main__":` guard
(**B1-F011**, the 9 h 39 min / 1.5 GB orphan incident), worker stderr goes to a bounded
temporary log with a serial fallback and a `worker_failures` key (**B1-F012**, address-bearing
function identities — the committed baseline's 113 function identities are address-free and
are **not** string-comparable to A3's), the container sanitizer route now uses the pinned
Ubuntu **g++** driver because that image has no Clang sanitizer runtime (**B1-F010**), and
the container sanitizer **suite was not executed** — it OOM-killed at `[332/516]` on
`tests/MoveFaceTest.cpp`, so the authoritative sanitizer evidence remains the Fedora host
Clang run (**187/188 legs**, sole failure `command-panel-cross-screen`, gated out of CI for
Qt ≥ 6.11). Quality-tool self-tests: **24/24**. Container cleanup tests: **8/8**. B2 is
not authorised until the maintainer reviews and merges the B1 pull request. The two
paragraphs below are the pre-B1 state, kept for history.

**As of 2026-12-05 package B0 is delivered and accepted for delivery** on
`impl/v0.5.7-b0-validation-environment` (`ci/validation.sh`, the `ci/local-ci.sh` PID-1 fix,
the D9 documentation corrections, and the B0 records in `docs/CODE_QUALITY_AUDIT.md` §11 /
`docs/CODE_QUALITY_BASELINE.md` §9.4). The maintainer's physical round on Fedora KDE/Wayland
passed **10/10** manual checks (B0.01-B0.10) with no observations and no deviations, so
**B0-F005 is closed for the tested desktop configuration** — the harness signature (panel
frame `QRect(1179,485 202x110)` versus target `QPoint(946,90)`, `exposed=false`,
`WindowNoState`) stays recorded as diagnostic evidence and is not rewritten. **PR #93 is
still open and unmerged, and B1 is not authorised until the maintainer merges it.** The
carry-forward register for B1 is: B0-F002 container termination and cleanup; B0-F003 the
sanitizer report population — **93 UBSan report pairs and 140 LeakSanitizer reports from one
Clang-on-Fedora suite, which must be deduplicated and classified before any count is
quoted** (they are not 233 unique defects or 233 unique signatures), plus the unrepaired
Fedora GCC `ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0` gap; B0-F004 the four
`***Timeout` legs under sanitizers (`ctest --timeout` cannot lower a registered `TIMEOUT`
property); and an authoritative reference-container sanitizer run, which the project's
sanitizer claims must eventually rest on. Full sanitizer acceptance is **not** claimed.
GitHub Actions for the delivered head SHA `084f45a` is run `47510774123`: **success — 186/186
PASS, 0 FAIL, `Total Test time (real) = 1359.93 s`**, both command-panel legs passing on the
CI Xvfb and OCCT reported from `/opt/occt-7.9.3`. The acceptance-record commit `4ce70a7` is
covered by run `47540332998`: **success — 186/186 PASS, 0 FAIL, 1263.15 s**.
The paragraph below is the pre-B0 state, kept for history; its sanitizer and A3-F007
sentences are corrected in the two audit documents and must not be re-cited as current.

**As of 2026-12-04 the next step is implementation package B0 — Reliable Validation Environment**, on
maintainer approval of the A4 pull request. A1 is merged (PR #89), A2 is merged (PR #90,
`24ec77a`) and A3 is merged (PR #91 as `ce756f4`); A4 is delivered on
`audit/v0.5.7-a4-prioritisation-plan` as `docs/REFACTORING_PLAN.md`, whose implementation
packages **B0–B10** sit inside audit phases A5 (B0–B9) and A6 (B10). The measured baseline to
carry into B1: 198 files, 2,084
functions (954 production, 1,130 test), 251 classes; production median 9 lines / CCN 3 /
depth 2, with a tail of **47 functions > 80 lines, 87 with CCN > 15, 105 with depth > 6,
27 with > 5 parameters** and 3 files > 1,000 lines (`CadViewport.cpp` 3,437,
`CylindricalMoveGeometry.cpp` 1,727, `BRepReconstruction.cpp` 1,189). Duplication under the
approved metric is 15 windows / 348 lines, 94 % of it the shared `friend struct …Test;`
block — the named algorithm hotspots are structural echoes, not copy-paste. Warnings:
**172 unique GCC / 21 clang, zero correctness-class** (A1-W1 answered). clang-tidy: 11,139
unique findings, of which 8,262 are pure convention conflicts and the correctness-looking
checks are OCCT false positives. Sanitizers: **188 registered, 186 passed, 0 ASan/UBSan
reports** (A1-S1: the GCC link failure persists, Clang is the working route); the 2 failures
reproduce without sanitizers and in the pre-existing `build/` tree (A3-F007; the
environmental classification is an inference, the root cause is unresolved and A4 §5.2 is the
plan to discriminate it).
Coverage: production `src/` **line 93.82 %, branch 77.63 %** — not proof of geometric
correctness. A2-F001 is **reframed, not closed**: 21 of the 23 `CadViewport.h` includers are
out-of-class member-definition files, only `src/MainWindow.cpp` is a consumer, and the graph
stays acyclic. A4 has delivered that prioritisation in `docs/REFACTORING_PLAN.md`: P0 the
validation environment (B0), P1 the incremental no-new-regressions gate tiers plus a committed
metric baseline (B1), P2 the command-session invariants and the four geometry readability
designs (B2–B6), P3 `MainWindow` construction and the `CadViewport` ladder (B7–B8), B9 the
test architecture, B10 the final measurement. B1 is the first package authorised to touch
`CMakeLists.txt` and B2 the first to touch production sources, each under the existing
certification gates. Nothing outside `docs/` has changed so far. The paragraphs below are the
older history, kept for context.

`docs/LOCAL_AI_PROGRESS.md` is the current snapshot; read its last section first. As of 2026-11-29
`origin/develop` HEAD is **`d1f8733`** — the maintainer's manual squash-merge of **PR #84**, the
source-independence regression matrix (16 scenario legs: 8 standard + 8 HiDPI). The branch
`feature/v0.5.7-source-independent-regression-matrix` is closed; do not re-open, rebase or re-push
it. PR #84 CI went green on OCCT 7.6.3 (**160/160**, job 141076649255) after the cylinder wall
Pull cell was gated on `OCC_VERSION_HEX >= 0x070900`: on the split-retaining path a Move Face
cap commit leaves a seam-split half-wall that `recognizePullPrimitive` rejects, so Pull on that
wall refuses on 7.6.3 and commits on 7.9.3. Both sides of that gate now have executed evidence;
the 7.6.3 capability gap itself remains an open item.

The maintainer's manual acceptance round on `0c7bae2` recorded **15 PASS, 2 FAIL, 1 SKIP**. The
two failures are v0.5.7 release blockers, tracked separately from the merged infrastructure:

1. **D2 - HiDPI viewport rendering (blocker; fix delivered, physical acceptance pending).** At
   physical KDE scaling 200% the OCCT viewport drew only in the lower-left quarter. Root cause
   verified: `CadViewport::initializeOcctWindow()` declared a logical-pixel window to
   `Quantity_DisplayResolution` while Qt allocated the framebuffer at device pixels, so the
   quartered image was Qt's upscale of a half-size GL canvas. Fixed on
   `fix/v0.5.7-hidpi-viewport-framebuffer-size` with one shared conversion adapter
   `CadViewport` pixel adapters (`syncViewportWindow`, `toDevicePixel`/`toDevicePixelAtF`,
   `fromDevicePixel`, `projectLogical`/`unprojectLogical`/`unprojectRayLogical`, `pickAt`/`pickAtF`,
   `devicePixelTolerance`) as **PR #85** (`https://github.com/ProtonJeroen/OpenDesigner/pull/85`,
   head `7b5385c`: `b72664d` fix + `8b292cc`/`e41809b` docs + `46fe692` fractional-aim follow-up
   + `f856928`/`11a511c` probes + `1acf61e` version-independent pick assertions + `7b5385c`
   0.1 mm sensitivity-band sweep)
   with a nine-leg automated group. CI history on OCCT 7.6.3: base develop `46250973365` 160/160,
   head `8b292cc` 168/169, head `e41809b` 167/169, head `46fe692` `46311927665` 168/169, head
   `f856928` `46315747974` 168/169, head `11a511c` `46320813582` 168/169, head `1acf61e`
   `46324115852` 168/169 (`bandOffset=99.0`: a 0.25 mm sweep never reaches the narrow window
   where 7.6.3 lets the edge win), head `7b5385c` `46328137074` **169/169 PASS** (Total Test time
   1359.54 s, job wall 31m37s, `--log-failed` empty) - the first fully green CI on the branch,
   all recorded in
   `docs/LOCAL_AI_PROGRESS.md`. The red legs were **second-order effects of the fix plus one
   pre-existing test fragility it exposed**: an
   integer picking aim sits on a `1/ratio` grid, so at 200% it cannot address odd device pixels
   and a silhouette pick landed one device pixel off (`2087` projected, `2088` aimed) and flipped
   to the adjacent face; the corrected render paints the whole device-pixel framebuffer, so the
   60 s CTest bound calibrated against the quarter-frame render was exceeded; and, once the aim
   became exact, which candidate wins a pick at a face-on silhouette turned out to be decided
   inside OCCT - a measured sweep gives the edge from -0.4 mm to +0.4 mm on 7.9.3 but the
   edge-on side face from -0.2 mm to +0.4 mm on 7.6.3, so the single-point probe was only ever
   passing by landing one device pixel off. Lesson for
   every future HiDPI change: **assert the window/framebuffer geometry, not only pick results**
   - a pick test whose aim and window are both wrong agrees with itself. **Resolved 2026-11-30:**
   PR #85 (head `68d8755`) was merged manually by the maintainer at `23b900f` after a physical
   acceptance round of **12 PASS, 0 FAIL, 1 SKIP** on Fedora KDE/Wayland at OCCT 7.9.3, covering
   100/125/150/175/200% and dynamic scaling transitions. D2 is closed **for that validated
   environment only**; mixed-DPI multi-monitor (H4.3), SpaceNavigator, the opt-in framebuffer
   leg, the Windows `WNT_Window` path and macOS remain unvalidated.
2. **B5 - Rotate Face reference axis (implemented and accepted 2026-12-01; merged as PR #86 at
   `5ad48c6`).** Rotate Face now resolves the axis through the shared reference layer
   (`Construction::resolve`, `Construction::ReferenceKind::Line`) exactly like the Revolve picker:
   a straight edge of the target face, a straight Sketch line (including one on a rotated
   Workplane), a Construction Line or a Construction Axis. The maintainer's decision is
   implemented as written: an explicitly picked reference is used as the **actual** resolved
   axis - no projection onto the face plane, no relocation to the face centre - and an
   offset or out-of-plane reference is refused with the same 1.e-5 / 1.e-6 in-plane test
   `FaceTransformGeometry::draft` uses. The World X/Y/Z entries remain **direction presets**
   (projected direction, face-centre position) for backward compatibility; that semantic
   split is documented in `docs/ROTATE_FACE.md` and a preset naming review is a roadmap item.
   Arbitrary 3D axes, offset axes and two-point axes remain roadmap work. Automated: 12 new
   legs (6 standard + 6 `QT_SCALE_FACTOR=2`) in `tests/RotateFaceReferenceAxisTest.cpp`, green
   locally on OCCT 7.9.3 and on CI OCCT 7.6.3; **accepted** on a physical Fedora KDE/Wayland desktop
   by the maintainer at GUI commit `2b8f56d` with **19 PASS, 0 FAIL, 0 SKIP** across 125/150/175/200%
   scaling, and PR #86 was merged manually at `5ad48c6`. The offset / out-of-plane refusal was
   accepted as correct intentional behaviour, so the in-plane restriction stays.
   **Coordinate-space rule a fresh session must keep:** `installFaceRotationAxis` takes an
   already Part-local axis, `setFaceRotationAxis` takes a world axis and converts it exactly
   once with `part.orientation.Inverted()`. Geometric references resolve in world space and
   use the world variant; the World X/Y/Z presets build their centre and direction from the
   Part-local shape and must use the local variant. Converting twice passes the in-plane
   test and rotates about a wrong in-plane line, which is what broke `move-face`,
   `delete-face-session`, `edge-blend-feature-sessions` and both
   `source-independence-primitives` legs before the split.
3. **D3 - multi-monitor command panel (SKIP).** Still pending a real two-screen KDE session.

Open items in priority order: (1) the outstanding desktop/HiDPI validations (mixed-DPI multi-monitor,
SpaceNavigator, opt-in framebuffer leg, Windows, macOS) - **D2 and B5 are closed for the validated
Fedora KDE/Wayland environment only**, so no further Rotate Face work is authorized by this handover;
(2) **D3** two-screen acceptance; (3) **P3B review and sign-off - automated evidence complete,
   spline sign-off items still pending** (see
   `docs/LOCAL_AI_PROGRESS.md` section 21, the P3B sign-off record and the PR #88
   physical acceptance round in `docs/ROADMAP.md`). The
   correspondence-reuse implementation and its focused checks are merged; `test/v0.5.7-p3b-correspondence-signoff`
   adds the production-route legs `move-face-spline-correspondence-reuse` and
   `move-face-correspondence-scope`, a reproducible enabled-vs-disabled measurement
   (18 vs 26 Booleans, 726.737 ms vs 789.131 ms median on OCCT 7.9.3) and a mutation check. The
   `docs/ROADMAP.md` P3B box stays open until the maintainer reports the **spline** items
   of that round: the eight scenario families at 100%, the principal spline Move Face
   scenario at 200% and three preview trials for latency. The F2.9G.5A GUI item is
   **covered** by the 2026-12-04 round, and "CI on OCCT 7.6.3" is no longer a gate: that
   kernel is unsupported under the approved policy and CI on 7.9.3 is green. Reuse stays
   limited to the spline Move Face route: analytic Move Face and Delete Face keep their table-less coverage path
   by design, pinned by `move-face-correspondence-scope`;
(3b) **P3B.2.4 source-independent corrective implementation** on branch
`fix/v0.5.7-p3b24-source-independent-reconstruction` from `39702ce`: shared
`planarParametricNormal`, `planarMaterialSide` and `canonicalizeCylindricalCarriers` in
`src/BRepReconstruction.h`/`.cpp`, widened `stackedCylindricalSeams`, Boolean result UUID and
Active Part policy in `src/BooleanOperations.cpp` and `CadViewport.h`, three new
`move-face-*` legs plus extended `boolean-operations` coverage. Local suite 188/188 on OCCT
7.9.3; the reference-kernel CI is green (186/186 on OCCT 7.9.3, run `47224542217`) and the
maintainer's 2026-12-04 physical round passed 19/19 on Fedora KDE/Wayland, so the **P3B.2.4
corrective physical acceptance is complete**; **P3B stays unchecked** because its spline
sign-off items are still open
(see `docs/LOCAL_AI_PROGRESS.md` section 23, the P3B.2.4 record and the PR #88 physical
acceptance round in `docs/ROADMAP.md`);
(4) the **functional expansion of Move / Rotate / Delete
Face** listed in `docs/ROADMAP.md`, which the matrix pins as concrete refusal boundaries (cylindrical
walls carrying circular Fillets, elliptical caps, toroidal blend transitions without a certified
recipe, the tangent-Fuse Boolean at 3.688e-05 source tolerance, reversed-orientation solids, silent
hidden-Part refusals, Pull on a seam-split wall under a pre-7.9.3 kernel, which is out of
scope under the approved kernel policy) and which must stay in the v0.5.7 sequence **before** release; (5) the v0.5.8 Advanced Hole Editing track (circular cylindrical hole
recognition, then Resize, Move and Delete from the current B-Rep only); (6) the stale `v0.5.6`
product string in the CI artifact README text. The `rotation-pivot` 60 s CI timeout is resolved:
`CMakeLists.txt:298` sets `TIMEOUT 120` with the measured 58.35 s / 60.03 s evidence in the comment
above it. No implementation work is authorized merely by reading this handover.

## 13. Provenance / confidence
**Repository-observed (2026-11-23, re-verified 2026-11-29):** `AGENTS.md`, `CLAUDE.md`, `README.md`, `CMakeLists.txt`,
`docs/ROADMAP.md`, `docs/SHARED_BREP_RECONSTRUCTION.md`, `docs/LOCAL_AI_HANDOVER.md`,
`docs/LOCAL_AI_PROGRESS.md`, `docs/LOCAL_AI_TASK_TIMES.csv` and `.github/workflows/build.yml`
on `develop` `fb370e5` were inspected while synchronizing the documentation after PR #79.
PR #68 merge status, PR #79 head/merge SHAs and the CI pass/fail counts were read from Git and
GitHub Actions in that session. **Not re-executed:** no C++ build or CTest run was performed in
the documentation session; the local full-suite figures quoted in `docs/LOCAL_AI_PROGRESS.md`
come from earlier development sessions. **Unverified:** real multi-monitor behaviour (D3 remains
SKIP), and whether
the `rotation-pivot` timeout reproduces on a re-run. Treat these as tasks for direct repository,
CI and local inspection, not as facts. **Executed in the 2026-11-29 session:** the D2 pixel-scaling
group (9 legs at DPR 1 and DPR 2), the two coordinate-mutation checks, the `CadViewport`
window-declaration mutation check, and the full local suite on `d1f8733` + the D2 worktree.
**Executed in the 2026-11-30 session:** the physical Fedora KDE/Wayland HiDPI round on PR #85
head `68d8755` (**12 PASS, 0 FAIL, 1 SKIP**, H4.3 mixed-DPI SKIP for want of a second monitor),
which closes the D2 acceptance gate **for that environment only**; PR #85 merge state, merge SHA
`23b900f` and the CI check on head `68d8755` were read from the GitHub API. **Not re-executed**
in that session: no build or CTest run, and the post-merge CI run on `23b900f` was still in
progress when checked, so it was not claimed green then. **Resolved 2026-12-01:** the post-merge
`develop` CI check on `23b900f` is **success** (run `46519738992`, job wall 30m51s); the per-leg
count is not exposed through the GitHub API, so only the conclusion is claimed. **Executed in the
2026-12-01 B5 session:** incremental build of `OpenDesignerSelectionContextTests`, the 12 new
`rotate-face-*` legs, the 46-leg targeted reference/selection/pixel-scaling group, the 48-leg
`sketch` group and the full local suite, all on OCCT 7.9.3 / Qt 6.11.2 under Xvfb; CI on the
B5 branch head is **green on PR #86** (run `46576710204`, job `142400901225`, 30m5s wall):
**181/181 PASS, 0 failed** in 1284.75 s on OCCT 7.6.3, including all 12 `rotate-face-*` legs.
**Not executed in that session:** the opt-in
`viewport-pixel-scaling-framebuffer` leg, the three CI-gated legs, and Windows, macOS, SpaceNavigator
or multi-monitor acceptance of B5.
**Executed in the 2026-12-01 PR #86 acceptance session:** `gh pr view 86`, `gh pr checks 86` and
`gh run view 46580974185` (merge `5ad48c6`, merged at `2026-12-01T17:01:11Z`, post-merge `develop`
run **181/181 PASS, 0 failed** in 1310.31 s on OCCT 7.6.3), `git diff --stat 2b8f56d 5ad48c6` empty,
a no-op incremental build (`ninja: no work to do`, 0.077 s) proving the accepted GUI tree equals
current `develop`, the six correspondence/certification/spline legs (**6/6 PASS**, 15.86 s) and the
sixteen source-independence legs (**16/16 PASS**, 67.97 s) on OCCT 7.9.3 / Qt 6.11.2 under Xvfb.
**Executed in the 2026-12-04 PR #88 acceptance session:** read-only verification only -
`git status --porcelain`, `git rev-parse HEAD`, `git rev-list --left-right --count @{u}...HEAD`
(`0 0`), `gh pr view 88` (state OPEN, base `develop` @ `864531d`, head `e71a543`,
`mergeable=MERGEABLE`, `mergeStateStatus=CLEAN`) and `gh pr checks 88` (`linux pass 26m34s`).
**Not re-executed in that session:** no build and no CTest run, so the 188/188, 186/186 and
186/186 figures quoted there are carried from the earlier P3B.2.4 and CI sessions. The 19/19
physical acceptance results are **maintainer-reported** on Fedora KDE/Wayland at commit
`e71a543`; they were not re-performed by the agent, and no B-Rep face count was measured for
the maintainer's private obround document in any session.
**Executed in the 2026-12-04 audit A1 session:** `git fetch --prune origin`
(`864531d..2198cc7`), `gh pr view 88 --json state,mergedAt,mergeCommitOid,baseRefName,changedFiles,additions,deletions`
(`MERGED`, `2026-12-04T09:39:51Z`, `2198cc794a27…`, `develop`, 28 files, +2842/−133),
`git checkout -b audit/v0.5.7-a1-coding-standards 2198cc7`, the source-convention
counts and the tool-availability probe recorded in `docs/CODE_QUALITY_AUDIT.md`, and a
`g++` versus `clang++` sanitizer link probe (finding **A1-S1**: GCC sanitizers do not
link on this Fedora host, clang++ sanitizers do). **Not executed in that session:**
no build and no CTest command, so no test result is claimed there, and the
complexity, duplication, warning, coverage and clang-tidy figures deliberately stay
**unmeasured** until phase A3.
**Executed in the 2026-12-04 audit A3 session:** the libclang 23.1.6 complexity engine over
all 198 `src/` and `tests/` files, three isolated analysis builds (`build-audit` with
`-Wall -Wextra -Wpedantic`, `build-san` with `-fsanitize=address,undefined`, `build-cov`
with coverage instrumentation, all `-j2`), two full CTest runs (188 registered, 186 passed,
2 failed each) plus two 2-test control runs in the pre-existing `build/` tree, clang-tidy
over the 60 production translation units, `clang-format --dry-run` over the tracked
`src/` files, and the `llvm-profdata`/`llvm-cov` report. **Not executed there:** `cppcheck`,
`lizard`, `doxygen` and gcovr (absent from the host), the opt-in framebuffer leg and the
three CI-gated legs, and any GUI or physical Fedora KDE/Wayland acceptance.
**Reported by the maintainer, not re-executed here:** the physical Fedora KDE/Wayland round at GUI
commit `2b8f56d` - **19 PASS, 0 FAIL, 0 SKIP**, which closes B5 for that environment.
**Still not executed:** the opt-in framebuffer leg, the three CI-gated legs, the F2.9G.5A GUI round,
and any Windows, macOS, SpaceNavigator or mixed-DPI multi-monitor acceptance.
**Executed in the 2026-12-04 audit A4 session:** `git fetch origin` and `git rev-parse
origin/develop` (`ce756f4`), `gh pr view 91 --json state,mergedAt,mergeCommit` (`MERGED`,
`2026-12-04T19:03:24Z`), `git checkout -b audit/v0.5.7-a4-prioritisation-plan ce756f4`, and
read-only source inspection of `src/BRepReconstruction.cpp` (`finishLocal` at `:206-247`,
10 parameters, 5 call sites), `src/CylindricalMoveGeometry.cpp` (`moveFeature` at `:70`,
291 lines), `src/CadViewport.{h,cpp}` (`closeCommandSession` at `:480` with unguarded
dereferences at `:482/:485/:488` against 5 guarded call sites; 34 `friend struct …Test;`
declarations at `src/CadViewport.h:220-253`), `src/MainWindow.cpp` (`MainWindow::MainWindow`
at `:31`, 542 lines, 80 `connect(`, 99 `addAction`/`setShortcut`) and
`tests/CommandPanelPositionerTest.cpp` (the failing `numeric input did not acquire focus`
assertion plus the three other environment-sensitive assertion families).
**Not executed in that session:** no `cmake` configure, no build and no `ctest` command, so
every complexity, duplication, warning, clang-tidy, coverage and sanitizer figure in
`docs/REFACTORING_PLAN.md` is a re-citation of the A3 executed runs, not a new measurement,
and no test result is claimed there. A4 also deliberately does **not** resolve A3-F007: its
root cause stays unknown, and the plan's §5.2 matrix is the instrument for resolving it in
package B0.

**Executed in the 2026-12-05 package B0 session:** `git fetch origin` and `git rev-parse
origin/develop` (`80a23e0`, the PR #92 merge) followed by `git checkout -b
impl/v0.5.7-b0-validation-environment 80a23e0`; `ci/validation.sh diagnostics`;
`ci/validation.sh native` (**188/188 PASS**, 1534.56 s); `ci/validation.sh gui` **ten
times** (**10/10 both command-panel legs PASS**, dedicated display `:100`); the fixed
container path `ci/local-ci.sh test` (**186/186 PASS**, 1185.52 s, rc 0); `ci/validation.sh
sanitizer` (**184/188 PASS, 4 `***Timeout`**, 1951.84 s, rc 8); a direct
`timeout 900` run of `build-san/OpenDesignerCylindricalMoveTests` under the sanitizer
environment (**rc 0, 202 s**, i.e. 4.55 × the native 44.41 s); `ctest --timeout 60` on
that leg (still 120.23 s, proving `--timeout` cannot override the registered `TIMEOUT`
property); and the A/B container probe that proved the PID-1 `xvfb-run` hang. Sanitizer
evidence was read from `build-san/Testing/Temporary/LastTest.log` (40,388 lines): **0
AddressSanitizer errors, 93 UBSan pairs, 140 LeakSanitizer reports totalling 1,233,270
bytes** — which corrects A3's "0 sanitizer reports", a claim based on the console log.
**Not executed in that session:** the Fedora GCC sanitizer route (still failing at
`ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`, no host package installed and no
system-library symlink created), Windows and macOS, and any physical KDE/Wayland acceptance.
GitHub Actions for the B0 branch had not been pushed when this snapshot was first written;
it has since been verified: run `47506424025` (SHA `a6c2126`, PR #93) **completed with
success — 186/186 PASS, 0 FAIL, `Total Test time (real) = 1718.26 s`**, zero `***Timeout`
or `***Failed` lines in the 300,280-byte job log, `command-panel-positioning` at 1.41 s
and `command-panel-positioning-hidpi` at 1.52 s, kernel line
`Open CASCADE Technology 7.9.3 (minimum 7.9.3, reference 7.9.3) from /opt/occt-7.9.3`.

**B1 provenance (2026-12-06).** Executed in this session family and read from the recorded
logs: the native full suite `ci/validation.sh native` (**188/188 PASS**, ctest 1,195.68 s);
the container full suite `bash ci/local-ci.sh test` (**186/186 PASS**, ctest 838.55 s) with
the container quality stage at exit 0; the container clang-tidy run (**148 files, 3,559
findings, 759 unique signatures, M 902 / I 2,647 / unclassified 10, 23 files with parse
errors**) and clang-format scan (**216 files, 53,415 corpus lines, 215 deviating files,
37,144 deviating lines**); the container cleanup tests `bash ci/test-container-cleanup.sh`
(**8/8**); the Fedora host Clang sanitizer suite `ci/validation.sh sanitizer` (**187/188
legs passed**, 2,887.52 s) with the four previously timed cylindrical legs passing at 202.05
/ 202.05 / 202.05 / 202.06 s against budgets of 600 / 600 / 600 / 300 s; the full sanitizer
log classification (**1,292 occurrences → 80 signatures → 48 issues**, LeakSanitizer 1,106
reports / 1,235,558 bytes, UBSan 186 reports / 2 signatures at
`NCollection_TListNode.hxx:52:6` inside `BRepMesh_DataStructureOfDelaun::cleanLink`,
AddressSanitizer 0, no suppression file, no confirmed OpenDesigner defect); the quality
engine at `--workers 2` (**162.1 s**, and a dedicated serial-versus-parallel proof on the
final tree: `--workers 1` **330.65 s** versus `--workers 2` **137.02 s**, both exit 0, with
the two whole JSON documents equal apart from `generated_utc`, `tool_versions`,
`duration_seconds` and `elapsed_seconds`), `check --changed-from origin/develop` (**92.3 s,
0 mandatory / 0 informational findings**, re-run in 37.8 s after the B1-F013 fix) and
`selftest` (**31/31 legs**, 60.88 s then 62.26 s on two runs of the fixed tree; the 24-leg run
took 67.2 s), plus
the same suite inside the pinned reference container (**31/31 legs**, 1.04 s). The
clang-tidy baseline was regenerated after the B1-F018 identity change (**847.36 s**, 148
files, 9,498 findings, 1,367 signatures, tiers I 8,292 / M 1,206, one unanalysable file),
and the two changed-file gates were then demonstrated over `src/CadViewport.cpp` and
`src/MoveFace.cpp`: both exit 0 with **0 mandatory, 0 new findings** (warnings 7.11 s,
clang-tidy 42.91 s), where the tidy gate had reported one false new finding before the
fix. **Not
executed locally:** the reference-container sanitizer suite (configured cleanly with 159 multiplied
`TIMEOUT` budgets, then OOM-killed at `[332/516]` on `tests/MoveFaceTest.cpp` — the
pipeline's exit 0 came from `tee`, not from the build), the Fedora GCC sanitizer route
(still unsupported by design), Windows and macOS, and any physical KDE/Wayland acceptance
of the quality tooling. The same pinned dependency set did run the complete sanitizer suite
in CI (run `47638600746`, 186/186 legs, 2,541.65 s), so the remaining gap is host memory
rather than the route itself. The multiprocessing incident itself is third-party-confirmed by
the maintainer's report of `/tmp/split-fn.out` (1.5 GB) and the `forkserver` bootstrapping
`RuntimeError`; the permanent engine's guard was then demonstrated by the self-test leg
`worker_pool_refuses_unguarded_caller` (60.2 s cap, 70 bytes of output, refused twice,
measured once).

**GitHub Actions for the B1 branch (2026-12-06, read from `gh run list` / `gh run view`
and the downloaded logs).**
Three workflows run on every push to the PR branch. Run `47638371282` (`Build`, the
unchanged `linux` workflow) **completed with success in 31 m 22 s** (10:25:30Z → 10:56:52Z).
Run `47638371289` (`quality`) **completed with success in 21 m 14 s**: audit-tree build
658 s, measurement 283 s, the `check` gate 285 s, self-tests 4 s, and the three changed-file
gates 0 s because PR #94 changes no `src/` or `tests/` file — so the gates are demonstrated
locally, not in CI, and that gap is listed in `docs/LOCAL_AI_PROGRESS.md` 35.7. Run
`47638600746` (`sanitizer`) **completed with success in 1 h 58 m 19 s** (10:28:14Z →
12:26:33Z): `-fsanitize=address,undefined`, `OPENDESIGNER_TEST_TIMEOUT_SCALE: 5`, the
registered suite at **100% tests passed, 0 tests failed out of 186** with `Total Test time
(real) = 2541.65 sec`, and the four previously timed cylindrical legs passing at 94 / 132 /
60 / 104 s. Its own classification step reported **2,266 report occurrences, 13 unique
stacks, 10 distinct issues** (LeakSanitizer 555 / 5 signatures / 2 clusters / 1,151,608 B,
UBSan 1,711 / 8 signatures). One LeakSanitizer cluster carries an application frame:
`CommandPanelPositioner::eventFilter(QObject*, QEvent*) src/CommandPanelPositioner.cpp:273`
(x260, 2,080 B, 130 tests) — a candidate for a later corrective package, not fixed in B1.
The CI UBSan clusters show `<no application frame>` where the Fedora host run attributed
them to `NCollection_TListNode.hxx:52:6`, which is consistent with the CI OCCT build
carrying no debug information; that correspondence is an observation, not a verified
mapping, and it means the sanitizer classification is environment-specific.
The next push (head `1c9142e`) produced Build run `47645991546` **success** and quality
run `47645991543` **failure**: 30 of 31 self-test legs passed and the sole failure was
`FAIL scoped clang-tidy run is a subset of the baseline: fixture produced no clang-tidy
finding`, after which the remaining quality steps were skipped. The cause is **B1-F020**
(header-findings depend on `HeaderFilterRegex` and clang-tidy 18.1.3 hides them), and the
fixture in `tools/quality/selftest.py` now sets `HeaderFilterRegex: '(^|/)(src|tests)/'` with the measured
truth table in a comment; the leg passes in both supported environments. The fix landed as
`fbfee86` (with the timing row as `55eb081`), and on that head both PR checks are green:
quality run `47655703711` **success in 15 m 48 s** with `self-tests: 31 passed, 0 failed`,
and Build run `47655703773` **success in 41 m 10 s** with **100% tests passed, 0 tests
failed out of 186** and `Total Test time (real) = 1737.82 sec`. That quality run is also the
first direct evidence of the B1-F016 version guard doing its job on a cross-toolchain diff:
the corpus gate printed `analyzer versions differ from the baseline` (`libclang-python:
baseline=cursor-kinds=290 current=cursor-kinds=209`, `clang++: baseline=clang version 23.1.6
current=Ubuntu clang version 18.1.3`, `g++: baseline=g++ (GCC) 16.2.1 current=g++ (Ubuntu
13.3.0)`) and then **0 mandatory, 34 informational findings**, every one of them
`new_complexity_breach ... version_sensitive=True`.
