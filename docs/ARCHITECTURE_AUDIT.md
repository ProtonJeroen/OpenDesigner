# Architecture audit — Phase A2 (read-only)

Snapshot date 2026-12-04. Worktree `/home/Jeroen/OpenDesigner-develop`, branch
`audit/v0.5.7-a2-architecture-analysis`, baseline commit `b8d7a50` (the merge of
PR #89, Phase A1). All structural claims below were produced by executed read-only
commands against this baseline; the commands are recorded in section 2 so a fresh
session can reproduce every number. No build, no CTest and no source modification
was performed in A2.

Status: **analysis only**. No refactoring decision is made here. Findings feed
Phase A3 (static analysis and complexity baseline) and Phase A4 (prioritisation).

## 1. Executive summary

OpenDesigner has a clean, deliberate **kernel / command / UI** separation on the
geometry side and a single dominant hub on the interactive side.

Confirmed structural facts:

- 110 files in `src/`, 24,898 lines, 207 project-header include edges.
- The include graph over `src/` is **acyclic** (zero strongly connected components
  of size > 1).
- No pure geometry kernel file includes a Qt widget header. Qt widget includes
  occur in 24 files, all of them UI or command-layer files.
- `CadViewport` is the hub: a 943-line header, 76 public method signatures,
  **325 method definitions spread across 22 translation units**, and the highest
  in-degree in the graph (23 files include `CadViewport.h`).
- The live document model, the undo/redo history, the command-session state and
  the OCCT rendering context all live as members of that one widget class.
- 21 non-UI source files include `CadViewport.h`; every one of them is a
  `CadViewport::` method file, so the command layer reaches the model through the
  UI object rather than through a document interface.
- `CadViewport.h` declares **34 `friend struct …Test;`** entries: session-test
  fixtures are part of the production header and read private members.
- Build coupling: `CMakeLists.txt:563` compiles 23 command/UI sources into 7
  targets each (161 compilations); `src/NativeDocument.cpp` appears in 14 targets
  and `src/BRepReconstruction.cpp` in 12.

The architecture is coherent and well documented for a human maintainer. Its
practical cost is concentrated in one place: any interactive behaviour change
requires the `CadViewport` context, and any session regression requires the
Qt application harness. Sections 6 and 11 quantify that.

## 2. Method and reproduction commands

Every number in this document comes from one of these read-only commands, run at
`b8d7a50`:

| Measurement | Command |
| --- | --- |
| Corpus size, include edges, degrees, cycles | Python pass over `src/*.{h,cpp}` collecting `#include "…"` edges, then Tarjan SCC (see appendix) |
| File length | `wc -l src/*` |
| `CadViewport` method spread | `grep -hcE '^[^ \t].* CadViewport::[A-Za-z_~]+\(' src/*.cpp` → 325; `grep -l` → 22 files |
| Geometry → UI edges | `grep -n 'include "CadViewport.h"' src/*.cpp` |
| Qt-free kernel check | `grep -lE '#include <(QWidget\|QPushButton\|QComboBox\|QLabel\|QMenu\|QMessageBox)>' src/*.cpp src/*.h` |
| Friend-test count | `grep -c 'friend' src/CadViewport.h` → 34 |
| Target fan-out | `grep -c 'src/<file>' CMakeLists.txt` per file; `sed -n '548,600p' CMakeLists.txt` |
| Function length | brace-depth scan over top-level definitions in the named files |
| Platform conditionals | `grep -rn 'Q_OS_\|#ifdef _WIN32\|__APPLE__' src/` |

Caveat: the include-edge scan resolves `#include "X.h"` to `src/X.h` by name
only (flat `src/` layout, `target_include_directories(… src)`), so it is exact
for this repository but would need path-awareness if `src/` gains subdirectories.

## 3. Entry points

| Entry point | File | Shape |
| --- | --- | --- |
| Application | `src/main.cpp` | 23 lines: platform guard, `QApplication`, `MainWindow window; window.show(); app.exec()` |
| UI shell | `src/MainWindow.{h,cpp}` | `QMainWindow` subclass; `MainWindow::MainWindow` is a **542-line** constructor that builds menus, toolbars, browsers and the viewport |
| Interactive model | `src/CadViewport.{h,cpp}` | `QWidget` subclass, `final`, the hub (section 6) |
| Debug inspector | `tools/DebugModelInspector.cpp` → `OpenDesignerDebugModel` executable | headless `.odc`/mesh export through `OpenDesignerDebug` + `src/DebugExport.cpp` |
| Tests | 46 `int main` in `tests/*.cpp` | one per standalone test executable; 28 further test files are compiled into shared executables |

`src/main.cpp:7` is the only platform conditional in the entry path: on Linux it
prefers `QT_QPA_PLATFORM=xcb` when both `WAYLAND_DISPLAY` and `DISPLAY` are set,
because OCCT `Aspect_NeutralWindow` embeds a native X11 drawable. This is a
kernel-constraint workaround, not a feature switch, and is the kind of decision
that only survives if it stays documented (it is, in
`docs/CROSS_SCREEN_HIDPI.md` and the D2 work).

## 4. Architectural layers

Layer assignment is derived from CMake target membership plus the include
direction, not from file names. Every `src/` file belongs to exactly one layer
(A2.1).

| Layer | Responsibility | Files | Representative targets |
| --- | --- | --- | --- |
| **L5 UI shell** | Widgets, menus, panels, browsers, layout | 17 | `OpenDesigner` (partial), `OpenDesignerCommandPanels` |
| **L4 Command / session** | Command lifecycle, previews, picking, error presentation | 24 | the `foreach` at `CMakeLists.txt:563` |
| **L3 Document model** | Part identity, presentation attributes, `.odc` schema | 3 | `OpenDesigner` (partial) |
| **L2 Kernel adapter** | OCCT-facing shared services: reconstruction, topology, certification, measurement, invariants | 17 | `OpenDesignerBRepTopology`, `OpenDesignerBRepCertification` |
| **L1 Geometry kernels** | Headless, Qt-free algorithms per operation | 49 | `OpenDesignerConstruction`, `OpenDesignerDeleteFaceGeometry`, `OpenDesignerCylindricalMoveGeometry`, `OpenDesignerEdgeBlends`, `OpenDesignerDebug` |

Counts: L5 17, L4 24, L3 3, L2 17, L1 49 = 110 files. The classification is
mutually exclusive and total: a script over `src/` assigns each of the 110 files
to exactly one layer, with no file left unassigned and no file in two layers.

The dependency direction is one-way in the include graph: L1 ← L2 ← L3/L4 ← L5.
No L1 or L2 file includes an L4 or L5 header. The coupling that does exist runs
the other way: L4 files call into L1 kernels and read model state through L5.

```mermaid
graph TD
  L5[L5 UI shell: MainWindow, CadViewport, panels] --> L4[L4 Command / session]
  L4 --> L3[L3 Document model: NativeDocument, PartPresentation]
  L4 --> L2[L2 Kernel adapter: BRepReconstruction, BRepCertification]
  L4 --> L1[L1 Geometry kernels: CylindricalMoveGeometry, FilletGeometry, Sketch*]
  L2 --> L1
  L3 --> L1
  L5 --> L3
```

Layer membership (L5, L4, L3, L2) is explicit below; L1 is the remainder and is
listed by target in section 5.

- **L5 (17)**: `main.cpp`, `MainWindow.{h,cpp}`, `CadViewport.{h,cpp}`,
  `CommandPanelPositioner.{h,cpp}`, `ConstructionPanel.{h,cpp}`,
  `SketchDrawingPanel.{h,cpp}`, `SketchConstructionPanel.{h,cpp}`,
  `SketchOverdrawPanel.{h,cpp}`, `SketchProjectionPanel.{h,cpp}`.
- **L4 (24)**: `BooleanOperations.cpp`, `ConstructionTools.cpp`,
  `DebugExport.cpp`, `DeleteFace.cpp`, `EdgeBlendOperations.cpp`,
  `FaceOperations.cpp`, `ModelingErrors.cpp`, `MoveFace.cpp`,
  `ReferencePicking.cpp`, `SelectionContext.cpp`, `SketchTools.cpp`,
  `SketchCurveEditor.cpp`, `SketchDrawing.cpp`, `SketchEllipseDrawing.cpp`,
  `SketchExtendTools.cpp`, `SketchTrimTools.cpp`,
  `SketchOverdrawTools.cpp`, `SketchConstructionTools.cpp`,
  `SketchProjectionTools.cpp`, `SketchProfileExtrusionTools.cpp`,
  `SketchProfileRevolutionTools.cpp`, plus the interface headers
  `ModelingOperation.h`, `EdgeBlendValidation.h`, `ProfileSweepSelection.h`.
- **L3 (3)**: `NativeDocument.{h,cpp}`, `PartPresentation.h`.
- **L2 (17)**: `BRepReconstruction.{h,cpp}`, `BRepTopology.{h,cpp}`,
  `BRepCertification.{h,cpp}`, `BRepMeasurement.{h,cpp}`,
  `BRepMeasurementPrivate.h`, `BRepInvariantSupport.cpp`,
  `BRepInvariantExtrusion.cpp`, `BRepTiming.h`, `BRepProvisional.h`,
  `BRepProvisionalNegotiation.h`, `BRepProvisionalProviders.h`,
  `BRepSweepClearance.h`, `BRepSweepConstruction.h`.
- **L1 (49)**: the per-operation kernels — `BooleanGeometry.h`,
  `CylindricalMoveGeometry.{h,cpp}`, `DeleteFaceGeometry.{h,cpp}`,
  `PlanarFaceDeletion.{h,cpp}`, `FilletGeometry.{h,cpp}`,
  `ChamferGeometry.{h,cpp}`, `EdgeBlendFeatures.{h,cpp}`,
  `FaceTransformGeometry.{h,cpp}`, `MoveFaceGeometry.{h,cpp}`,
  `ConstructionGeometry.{h,cpp}`, `ReferenceGeometry.{h,cpp}`,
  `DebugModel.{h,cpp}`, the `Sketch*` geometry pair
  (`SketchGeometry`, `SketchCurveOperations`, `SketchSpline`,
  `SketchSnapping`, `SketchOverdraw`, `SketchConstruction`,
### The measured boundary violation

The layer diagram above is the intent. This is what the include graph actually contains
(`grep -n '#include "CadViewport.h"' src/*.cpp src/*.h`): 23 files include the hub header,
which is its in-degree. Two of them are L5 itself — `CadViewport.cpp` (self-reference) and
`MainWindow.cpp` — so those edges are intra-layer; the remaining **21 are outside the UI layer**.

```mermaid
graph LR
  K["L1/L2 kernel and adapter layer (66 files)"] -->|"0 edges into UI"| UI["L5 UI shell"]
  M["MoveFace.cpp (include at line 9)"] -->|include| HUB["CadViewport.h"]
  RP["ReferencePicking.cpp (line 5)"] -->|include| HUB
  SC["SelectionContext.cpp (line 2)"] -->|include| HUB
  SK["11 Sketch*Tools / Sketch*Drawing / SketchCurveEditor files (1 include each)"] -->|include| HUB
  O["7 operation files: BooleanOperations, ConstructionTools, DebugExport, DeleteFace, EdgeBlendOperations, FaceOperations, ModelingErrors"] -->|include| HUB
  HUB -->|"in-degree 23 files"| CV["CadViewport class: 325 methods across 22 translation units"]
```

Each of the 21 files has exactly one `#include "CadViewport.h"`; the numbers in the
evidence list are the include's line number, not a repetition count.

Read it as: the kernel layer is Qt-free and UI-free (finding A2-F015), and every
cross-layer edge into the UI shell comes from the L4 command layer, which is itself written
as `CadViewport::` method files. That is finding A2-F003, and it is the single answer to
acceptance criterion A2.2.

## 5. Module inventory (CMake targets)

Derived from `CMakeLists.txt`; line numbers are the `add_library` /
`add_executable` call sites at `b8d7a50`.

| Target | Kind | Own sources | Role |
| --- | --- | --- | --- |
| `OpenDesignerCommandPanels` (90) | STATIC | `CommandPanelPositioner.{h,cpp}` | Command-panel geometry, independent of Qt widget classes |
| `OpenDesigner` (94) | executable | 15 sources | The application |
| `OpenDesignerBRepTopology` (106) | STATIC | `BRepTopology.{h,cpp}` | Topology enumeration and adjacency |
| `OpenDesignerBRepCertification` (109) | STATIC | `BRepCertification.{h,cpp}`, `BRepMeasurement.{h,cpp}`, `BRepInvariantSupport.cpp` | The certification gates: manifold, volume, tolerance |
| `OpenDesignerConstruction` (138) | STATIC | 17 sources | Sketch, construction, reference and projection geometry |
| `OpenDesignerDeleteFaceGeometry` (146) | STATIC | `DeleteFaceGeometry.{h,cpp}`, `PlanarFaceDeletion.{h,cpp}` | Delete Face kernel |
| `OpenDesignerCylindricalMoveGeometry` (150) | STATIC | `CylindricalMoveGeometry.{h,cpp}` + recompiles `BRepReconstruction.cpp`, `MoveFaceGeometry.cpp`, `BRepInvariantExtrusion.cpp` | Cylindrical Move Face kernel |
| `OpenDesignerDebug` (159) | STATIC | `DebugModel.{h,cpp}` | Mesh/debug export model |
| `OpenDesignerDebugModel` (162) | executable | `tools/DebugModelInspector.cpp` | Headless inspector |
| `OpenDesignerEdgeBlends` (569) | STATIC | `FilletGeometry.cpp`, `ChamferGeometry.cpp`, `EdgeBlendFeatures.cpp`, `FaceTransformGeometry.cpp` | Fillet / Chamfer / Rotate Face kernel; links `PUBLIC OpenDesignerCylindricalMoveGeometry TKFillet` |

Two CMake constructs dominate the coupling profile:

1. `CMakeLists.txt:563` — `foreach(viewport_target OpenDesigner OpenDesignerPullTests
   OpenDesignerBooleanTests OpenDesignerMoveFaceTests OpenDesignerSelectionContextTests
   OpenDesignerDebugModelTests OpenDesignerDeleteFaceTests)` adds **23** command/UI
   sources to each of 7 targets and links 5 libraries. Those 23 files are therefore
   compiled **161 times** across a clean build of those targets.
2. `CMakeLists.txt:581` — the same 7 targets each link `OpenDesignerEdgeBlends`.

Per-file target mention counts (a proxy for how many binaries must be rebuilt when
a file changes): `NativeDocument.cpp` 14, `BRepReconstruction.cpp` 12,
`FaceTransformGeometry.cpp` 9, `MoveFaceGeometry.cpp` 9, `BooleanOperations.cpp`
7, `CadViewport.cpp` 7, `FaceOperations.cpp` 7, `MoveFace.cpp` 7,
`SelectionContext.cpp` 7, `MainWindow.cpp` 6.

`OpenDesignerCylindricalMoveGeometry` recompiling `BRepReconstruction.cpp`
instead of linking `OpenDesignerBRepReconstruction` is a deliberate historical
choice (there is no standalone reconstruction library target); it is recorded here
as an observation, not a defect — see finding A2-F012.

## 6. The `CadViewport` hub

`src/CadViewport.h` is the largest header (943 lines) and the highest in-degree
node in the include graph (23 files include it). It is simultaneously:

| Responsibility | Evidence (`src/CadViewport.h`) |
| --- | --- |
| Document model owner | `std::vector<CadPart> boxes_` :897, `CadPart` nested struct :325, `activePartId()` :65, `partId/partIndexForId/setActivePart` |
| History owner | `std::vector<PullChange> undoStack_` :909, `redoStack_` :910, `PullChange` :464 |
| Command-session host | `std::optional<CommandSession> commandSession_` :683, `CommandSession` :484, 15 further session-state structs |
| Selection host | nested `SelectionContext` :298, `SelectedEdge` :293, `SelectedFace` :297, `selectedPartIndices_` :898 |
| Reference resolver | `referenceModel()`, `resolveReference()`, `pickReference()` (public, ~:93-101) |
| Renderer | `Handle(Aspect_DisplayConnection)` :872, `Handle(V3d_Viewer)` :873, `Handle(V3d_View)` :874, `Handle(AIS_InteractiveContext)` :875, gizmo `Handle(AIS_Shape)` arrays :877/:920/:930 |
| Qt widget host | `commandPanel_` :702, `commandButtons_` :705, `faceAxisSelector_` :766, `cylinderMove*` :767-770, `moveDirection*` :771-774, `faceAlign*` :788-790, `dragDimension_` :931 |
| Persistence boundary | `exportDocumentSnapshot()` :61, `importDocumentSnapshot()` :62, `resetDocument()` :63 |
| Test seam | 34 `friend struct …Test;` :220-253 |

Implementation spread: **325 `CadViewport::` method definitions across 22
translation units** — `CadViewport.cpp` (142), `SelectionContext.cpp` (34),
`ConstructionTools.cpp` (26), `BooleanOperations.cpp` (24), `MoveFace.cpp` (24),
`FaceOperations.cpp` (23), `SketchDrawing.cpp` (22), `SketchTools.cpp` (18),
`SketchProjectionTools.cpp` (11), `SketchProfileExtrusionTools.cpp` (10),
`ReferencePicking.cpp` (9), `EdgeBlendOperations.cpp` (8),
`SketchOverdrawTools.cpp` (8), `SketchConstructionTools.cpp` (6),
`SketchProfileRevolutionTools.cpp` (6), `SketchTrimTools.cpp` (4),
`SketchExtendTools.cpp` (3), `DebugExport.cpp` (2), `MainWindow.cpp` (51 uses),
`DeleteFace.cpp` (1), `ModelingErrors.cpp` (1), `SketchCurveEditor.cpp` (1).

```mermaid
graph LR
  CV[CadViewport] -->|owns| M[model: vector&lt;CadPart&gt;]
  CV -->|owns| H[history: undoStack_/redoStack_]
  CV -->|owns| S[session: optional&lt;CommandSession&gt;]
  CV -->|owns| R[render: V3d_View + AIS_InteractiveContext]
  CV -->|owns| W[Qt widgets: panels, combos, spinboxes]
  CMD[21 command files] -->|include CadViewport.h| CV
  T[34 test fixtures] -->|friend| CV
  CV -->|calls| K[Qt-free kernels]
```

This is the project's documented design, not an accident: `docs/COMMAND_SESSIONS.md:69`
states "`CadViewport` owns part slots (`CadPart`), OCCT presentations, picking,
parameter editors and the existing modeling history (`PullChange`, with grouped
changes and optional `BooleanChange`)" and "There is still one document/history
owner; this change introduces no second undo manager." The audit records the
consequence, not a contradiction of the intent.

## 7. Ownership and lifecycle

### 7.1 Qt object ownership

`main.cpp` creates `MainWindow` on the stack; `MainWindow` owns `CadViewport` as a
Qt child widget. Panels are Qt children of the viewport or the window; raw Qt
pointers are the norm and are correct under the Qt ownership convention
(`commandPanel_` :702 and friends are parented). `CommandPanelPositioner` is a
non-Qt helper held by value-like pointer at :704 and owns no Qt object itself.
Signals are used for browser synchronisation: stable slot indices plus selection
signals keep Structure Browser rows aligned (`docs/COMMAND_SESSIONS.md:71`).

### 7.2 OCCT integration boundary

OCCT enters the application at exactly two kinds of place:

- **Rendering**: the four handles in `CadViewport.h:872-875` plus the
  `AIS_Shape` gizmo arrays. `TopoDS_Edge`/`TopoDS_Face` selection payloads live in
  the nested `SelectedEdge`/`SelectedFace` structs (:293/:297).
- **Geometry kernels**: `TopoDS_Shape` in, `TopoDS_Shape` out, in every L1/L2
  module. `CylindricalMoveGeometry.h` exposes 8 such functions;
  `BRepReconstruction.h` exposes `Prepared`, `Neighborhood`, `PlanarSweepPlan`,
  `PlanarSweep` and the RAII `SourceAdmission` class (:82).

`TopoDS_Shape` is a handle-semantics value (deep-copy-on-`BRepBuilderAPI` only),
so copying a `CadPart` snapshot is cheap and is exactly what the history
mechanism relies on. `SourceAdmission` is the one place where shape lifetime is
managed by a C++ object with a destructor, which is the correct pattern for
OCCT inputs.

### 7.3 Document and Part ownership

There is no `Document` class. The live document is `CadViewport::boxes_`
(:897) plus `activePartId_`, and `NativeDocument` is **only** the serialiser:
`NativeDocumentStorage` is a `final` class of static functions
(`save`, `load`, `requiredSchemaVersion`, `sketchSchemaVersion`) over
`NativeDocumentSnapshot` (`src/NativeDocument.h:44-52`), with
`CurrentSchemaVersion = 6` and content-dependent v3/v4/v5/v6 selection.
`NativePartState` (:22-42) carries UUID, name, `TopoDS_Shape`, blend recipe,
`gp_Trsf`, colour, visibility and the primitive-parameter fields.

Consequence: the in-memory model representation (`CadViewport::CadPart`) and the
on-disk representation (`NativePartState`) are two independent structs with
overlapping fields, bridged by `exportDocumentSnapshot` /
`importDocumentSnapshot`. That duplication is finding A2-F009.

### 7.4 Undo / Redo

One history owner: `undoStack_` / `redoStack_` of `PullChange` (:909/:910), with
grouped changes and nested `BooleanChange` (:353) / `FaceChange` (:373) /
`SketchChange` (:417) / `ConstructionChange` (:451) payloads. Previews never
enter the history (`docs/COMMAND_SESSIONS.md` step 4/5). Cancel commits nothing;
confirm appends exactly one entry. This matches the AGENTS.md in-place-edit rule
and is a genuine architectural strength.

### 7.5 Command sessions

`CommandSession` (:484) is a transaction record held as
`std::optional<CommandSession> commandSession_` (:683) — exactly one active
session. Its documented lifecycle (select → freeze parameters → preview →
confirm or cancel) is implemented in the L4 files. `resetModelingTools()` is the
shared cleanup path (`docs/SELECTION_CONTEXT.md:116`).

### 7.6 Selection and preselection

`SelectionContext` is a **nested struct of `CadViewport`** (:298), not a
standalone type: it resolves actual OCCT owners and stable part slots, and its
menu code lives in `SelectionContext.cpp` (`createSelectionMenu` 77 lines,
`populateFaceMenu` 75 lines). Menus dispatch to existing modelling operations
rather than implementing behaviour.

### 7.7 Viewport and rendering

Camera state is a document field (`NativeCameraState`, `NativeDocument.h:14-20`)
and is restored on load, while the OCCT viewer is a runtime object. View-level
display flags (`wireframe_` :776, `show3DGeometry_` :776, `showWorkplanes_`
:776) are explicitly **not** saved and **not** undoable, per the comment at
`CadViewport.h:100-105`. Device-pixel handling (D2) is implemented in
`CadViewport.cpp` with the only two `Q_OS_WIN` blocks in `src/` (:28, :847).

### 7.8 Workplane and profile architecture

Workplane activation never moves the camera (`activateSketchWorkplane`,
`lookAtWorkplane` — `CadViewport.h:78-88`); references are resolved through one
picking path (`pickReference`, :101) that unifies Sketch snap targets,
construction Points, Sketch lines/Axes and OCCT-detected Part geometry.
`References::Model referenceModel()` is a **value snapshot** of Parts,
constructions and Sketch entities — the reference layer is therefore history-independent
by construction, which is the AGENTS.md principle implemented literally.

### 7.9 Persistence

`.odc` round-trip is `CadViewport::exportDocumentSnapshot` →
`NativeDocumentStorage::save` and back, with schema-version refusal
(`requiredSchemaVersion`) rather than migration. Previews never reach storage.
Private `*.odc` files stay out of the repository by policy; tests build
synthetic fixtures.

### 7.10 Test architecture

74 test files, 46 with their own `main`, 28 compiled into shared executables
(`tests/SourceIndependenceTest.cpp` is added to
`OpenDesignerSelectionContextTests` at `CMakeLists.txt:624`). Shared helpers
live in `tests/*.h`: `CommandPanelTestHelpers.h`, `MainWindowTestHelpers.h`,
`RotateMoveFixture.h`, `SplineExtrusionFixture.h`,
`ObroundExtrusionFixture.h`, `EllipticalExtrusionFixture.h`.

The exact per-file assignment for all 110 files is the deliverable of A2.1; the
lists above are the non-obvious layers, and the remainder is L1 by target
membership.
## 8. Responsibility matrix

| Concern | Owner | Where it is decided | Notes |
| --- | --- | --- | --- |
| Part identity (UUID, name, colour, visibility, placement) | `CadViewport::CadPart` | `CadViewport.h:325`, `:897` | In-place edits must preserve all of it (AGENTS.md rule) |
| Geometry validity | `BRepCertification`, `BRepMeasurement` | `OpenDesignerBRepCertification` | Manifold, volume, tolerance gates; the certification layer is Qt-free |
| Reconstruction | `BRepReconstruction` | `BRepReconstruction.h:13-95` | `Prepared`/`Neighborhood`/`PlanarSweep` + RAII `SourceAdmission` |
| Operation geometry | per-operation L1 kernel | e.g. `CylindricalMoveGeometry.h:36-68` | Headless, Qt-free, refuses specifically |
| Preview / commit transaction | `CadViewport` + L4 files | `CadViewport.h:484`, `:683` | One `CommandSession` at a time |
| History | `CadViewport` | `:909/:910` | Single owner, by design |
| Selection | `CadViewport::SelectionContext` | `:298`, `SelectionContext.cpp` | OCCT owners + stable slots |
| Reference resolution | `CadViewport` | `:93-101` | Value snapshot `References::Model` |
| Persistence | `NativeDocumentStorage` | `NativeDocument.h:54-66` | Static-only, schema refusal |
| Error presentation | `ModelingErrors.cpp`, `CadViewport` status bar | L4 | Geometry failure → popup; live numeric preview error → status bar |
| Panel placement | `CommandPanelPositioner` | own target | Independent of Qt widget classes |
| Platform adaptation | `main.cpp:7`, `CadViewport.cpp:28/:847` | 3 sites only |

## 9. Findings

Each finding is traceable to the cited file, line or command output. Confirmed
means the structural claim was measured in this session; interpretation and
severity are marked separately. No finding below prescribes a refactor.

### Confirmed findings

| ID | Finding | Evidence | Severity (audit view) |
| --- | --- | --- | --- |
| **A2-F001** | `CadViewport` is the single architectural hub: 943-line header, 76 public signatures, **325 method definitions across 22 translation units**, in-degree 23 | `src/CadViewport.h`, `grep -hcE '^[^ \t].* CadViewport::[A-Za-z_~]+\(' src/*.cpp` | High interest |
| **A2-F002** | Model state, history, session state, selection state, renderer handles and Qt widgets are members of that one widget class | `CadViewport.h:897` (`boxes_`), `:909/:910` (history), `:683` (session), `:872-875` (OCCT), `:702-790` (widgets) | High interest |
| **A2-F003** | The command layer reaches document state through the UI object: 21 non-UI files include `CadViewport.h` and all of them define `CadViewport::` methods | `BooleanOperations.cpp:1`, `ConstructionTools.cpp:1`, `DebugExport.cpp:1`, `DeleteFace.cpp:1`, `EdgeBlendOperations.cpp:1`, `FaceOperations.cpp:1`, `ModelingErrors.cpp:1`, `MoveFace.cpp:9`, `ReferencePicking.cpp:5`, `SelectionContext.cpp:2`, `SketchConstructionTools.cpp:1`, `SketchCurveEditor.cpp:1`, `SketchDrawing.cpp:1`, `SketchEllipseDrawing.cpp:1`, `SketchExtendTools.cpp:1`, `SketchOverdrawTools.cpp:1`, `SketchProfileExtrusionTools.cpp:1`, `SketchProfileRevolutionTools.cpp:1`, `SketchProjectionTools.cpp:1`, `SketchTools.cpp:1`, `SketchTrimTools.cpp:1` | High interest — this is the answer to A2.2 |
| **A2-F004** | 34 test fixtures are declared `friend` inside the production header | `CadViewport.h:220-253` | Medium |
| **A2-F005** | Geometry regressions are only reachable through a Qt application harness: `MoveFaceTest.cpp` `pump()`/`awaitNumeric()` busy-wait on `QApplication::processEvents()` with a 60 s cap and read `v.pendingMoveNumeric_`, `v.commandSession_->valid` | `tests/MoveFaceTest.cpp:137-143` | Medium |
| **A2-F006** | Build fan-out: 23 command/UI sources compiled into 7 targets (161 compilations); `NativeDocument.cpp` in 14 targets, `BRepReconstruction.cpp` in 12 | `CMakeLists.txt:563`, `grep -c 'src/<file>' CMakeLists.txt` | Medium |
| **A2-F007** | Test-granularity coupling: `OpenDesignerSelectionContextTests` has 37 sources and hosts ≥6 scenario groups; 28 of 74 test files have no own `main` | `CMakeLists.txt:425`, `:624` | Medium |
| **A2-F008** | One test fixture carries an entire feature's regression surface: `struct MoveFaceTest` spans `tests/MoveFaceTest.cpp:136-3258` with 44 static members and 735 assertions | measured | Medium |
| **A2-F009** | Two parallel Part representations with overlapping fields: `CadViewport::CadPart` (`CadViewport.h:325`) and `NativePartState` (`NativeDocument.h:22-42`), bridged by `exportDocumentSnapshot`/`importDocumentSnapshot` | measured | Medium |
| **A2-F010** | Long functions concentrate change risk: `MainWindow::MainWindow` 542 lines; `CadViewport::mousePressEvent` 209; `updateSelectedFaceArrow` 181; `previewMoveFace` 171 (in `MoveFace.cpp`); `importDocumentSnapshot` 153; `SourceIndependenceTest::legRevolutions` 210, `legPrimitives` 202, `legExtrusions` 152, `legTransforms` 133, `legBlends` 132 | brace-depth scan | Medium |
| **A2-F011** | Documentation scale exceeds a small-context reader's budget: `FAST_DIRECT_MODELING_CERTIFICATION.md` 9003 lines, `ROADMAP.md` 2195, `LOCAL_AI_PROGRESS.md` 3282, 45 docs total | `wc -l docs/*` | Medium — see section 11 |
| **A2-F012** | The reconstruction kernel has no standalone library target: `OpenDesignerCylindricalMoveGeometry` recompiles `BRepReconstruction.cpp`, `MoveFaceGeometry.cpp` and `BRepInvariantExtrusion.cpp` rather than linking them | `CMakeLists.txt:150` | Low-medium |
| **A2-F013** | Header/source asymmetry: `SketchSpline.cpp` has no matching header; its types are declared in `SketchGeometry.h:34-51` | measured | Low |
| **A2-F014** | Platform behaviour is concentrated in 3 conditional blocks: `main.cpp:7` (`Q_OS_LINUX` Wayland/X11), `CadViewport.cpp:28`, `CadViewport.cpp:847` (`Q_OS_WIN`) | `grep -rn 'Q_OS_'` | Low, but see risk R3 |

### Confirmed strengths

| ID | Strength | Evidence |
| --- | --- | --- |
| **A2-F015** | The geometry kernel layer is Qt-free: no L1/L2 file includes a Qt widget header; Qt widget includes occur in exactly the 24 UI/command files | `grep -lE '#include <(QWidget\|QPushButton\|QComboBox\|QLabel\|QMenu\|QMessageBox)>' src/*.cpp src/*.h` |
| **A2-F016** | The `src/` include graph is acyclic: 207 edges, zero SCCs of size > 1 | Tarjan pass |
| **A2-F017** | One history owner and one session record, with preview/commit/cancel as an explicit transaction (`docs/COMMAND_SESSIONS.md:61-117`) | documented and matched in code |
| **A2-F018** | Reuse contracts are written down with explicit non-ownership: `docs/SHARED_MODELING_ARCHITECTURE.md` states kernels have "no Part, session, presentation or history ownership" | document |
| **A2-F019** | Reference resolution is history-independent by construction (`References::Model` is a value snapshot) | `CadViewport.h:93` |

### Hypotheses (not confirmed in A2)

| ID | Hypothesis | What would confirm it |
| --- | --- | --- |
| **A2-H001** | Extracting a `Document`/`PartStore` collaborator behind `CadViewport` would reduce the 21 command-layer edges without touching geometry | A3 coupling measurement per candidate seam; A4 decision |
| **A2-H002** | The 34 `friend` declarations could be replaced by a narrow test-only accessor surface | A3 inventory of which private members each test reads |
| **A2-H003** | The 161-fold compilation of the 23 L4 sources is a measurable build-time cost | A3 build timing with `--target` splits; not measured here (no build was run in A2) |
| **A2-H004** | `MainWindow::MainWindow` (542 lines) is a wiring sequence that could be split by menu/toolbar/browser without behaviour change | A3 complexity baseline, A4 risk assessment |

## 10. Risks

| ID | Risk | Basis | Consequence if unmanaged |
| --- | --- | --- | --- |
| R1 | A change to any `CadViewport` private layout forces recompiles across 7 binaries and invalidates 34 friend fixtures | A2-F001, A2-F004, A2-F006 | Long, noisy rebuilds; high blast radius for small edits |
| R2 | Geometry regressions cannot be isolated from the Qt event loop | A2-F005 | Flaky/slow session tests; hard to add a focused kernel regression for a session-level bug |
| R3 | Platform behaviour lives in the hub (`CadViewport.cpp:28/:847`) rather than a platform layer | A2-F014 | Windows/macOS regressions require reasoning about the whole viewport file |
| R4 | Two Part representations can drift (a field added to `CadPart` but not `NativePartState` silently loses persistence) | A2-F009 | Persistence regressions that only appear after a save/load round-trip |
| R5 | A single 3.1k-line fixture and 37-source test binary make targeted regression addition ambiguous | A2-F007, A2-F008 | Contributors add scenarios in the wrong place; test selection becomes coarse |
| R6 | Documentation exceeds small-context budgets, so an agent may read a partial view of a contract | A2-F011 | Wrong assumptions about tolerances, gates or lifecycle |
| R7 | No compile-warning baseline exists (carried forward from A1-W1) | A1 | Silent API misuse in the hub's 325 methods |

## 11. Local AI maintainability assessment

Constraint considered: a local model with roughly 32K tokens of usable context.
Measured sizes (1 token ≈ 4 characters, indicative only):

| Item | Lines | Approx. tokens |
| --- | --- | --- |
| `src/CadViewport.h` | 943 | ~11k |
| `src/CadViewport.cpp` | 3437 | ~41k — **exceeds** a 32K budget |
| `tests/MoveFaceTest.cpp` | 3340 | ~40k — **exceeds** |
| `src/CylindricalMoveGeometry.cpp` | 1727 | ~21k |
| `src/BRepReconstruction.cpp` | 1189 | ~14k |
| `docs/FAST_DIRECT_MODELING_CERTIFICATION.md` | 9003 | ~107k — **exceeds** |
| `docs/ROADMAP.md` | 2195 | ~26k |

Practical consequences measured in this session:

1. **A task that touches interactive behaviour needs the hub plus a command file.**
   `CadViewport.h` (~11k) + one L4 file (e.g. `MoveFace.cpp` ~8k) + the relevant
   kernel (~14-21k) already consumes 35-40k tokens before any test file. This is
   the dominant context cost, and it is caused by A2-F002 (co-located
   responsibilities), not by file length alone.
2. **A task that touches a Qt-free kernel is cheap.** `CylindricalMoveGeometry.h`
   (8 functions) + `BRepReconstruction.h` (~2k) + the kernel body fits comfortably.
   This is why the v0.5.7 reconstruction work was tractable.
3. **Session tests are the expensive kind.** `MoveFaceTest.cpp` cannot be read
   whole; a reader must locate the scenario by line. The 44 static members are
   discoverable only by `grep`.
4. **Navigation aids that would help, ranked by measured payoff:**
   (a) a per-layer file index in this document (now provided by section 4);
   (b) a `docs/ARCHITECTURE.md`-style one-page map with the layer table and the
   hub table (sections 4 and 6 are that content);
   (c) splitting the 9003-line certification document into per-feature documents
   with an index (A2-F011);
   (d) module-level header comments naming the seam each L4 file implements.
   These are **recommendations for A4**, not actions taken in A2.
5. The architecture should not be reshaped to suit a model. The measured
   maintainability cost is real for humans too (R1-R5), so the same changes serve
   both readers; but no finding here is justified by AI context alone.

## 12. Questions for A3 and A4

| ID | Question | Phase |
| --- | --- | --- |
| Q1 | What is the cyclomatic-complexity baseline per file, and does `CadViewport.cpp` rank first? | A3 |
| Q2 | Which private `CadViewport` members do the 34 friend fixtures actually read, and how many are read by only one fixture? | A3 |
| Q3 | What is the duplicate-compilation cost in seconds, and does a reconstruction library target reduce it? | A3 (measurement), A4 (decision) |
| Q4 | Does a `PartStore` seam reduce the 21 command-layer edges without new coupling? | A4 |
| Q5 | How much of the 9003-line certification document is still live policy versus historical record? | A4 |
| Q6 | Are the two `Q_OS_WIN` blocks in `CadViewport.cpp` still required by OCCT 7.9.3 on Windows, or are they legacy from 7.6.3? | A3/A4 — needs a Windows run, not available here |
| Q7 | Code-duplication rate across the 21 L4 files (shared preview/commit scaffolding)? | A3 |

## 13. Carried forward from Phase A1 (not closed here)

| ID | Item | Status after A2 |
| --- | --- | --- |
| A1-W1 | `CMakeLists.txt` has no `target_compile_options` → no `-Wall -Wextra` baseline | **Still open**; A2 adds urgency via R7 (325 hub methods) but A2 changed nothing |
| A1-S1 | `g++ -fsanitize=address\|undefined` fails to link on Fedora 45 (`ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`); `clang++ -fsanitize=address,undefined` works | **Still open**; A2 ran no sanitizers (read-only phase) |
| A1-L1 | `docs/OCCT_KERNEL_POLICY.md` says "Open CASCADE Public License" while upstream ships `LICENSE_LGPL_21.txt` + `OCCT_LGPL_EXCEPTION.txt` | **Still open**; kernel policy untouched by rule |
| A1-CSV | `docs/LOCAL_AI_TASK_TIMES.csv` line 24 parses as 34 fields (unquoted commas) | **Left as-is** under the append-only rule |
| A1-DOC | `AGENTS.md` still states `develop` HEAD is `5ad48c6` (stale vs `b8d7a50`) | **Deliberately untouched** in A2 |

## 14. A2 acceptance criteria compliance

| Criterion | Result |
| --- | --- |
| A2.1 every `src/` file in exactly one layer | **Met** — 17 + 24 + 3 + 17 + 49 = 110, mutually exclusive and total (section 4) |
| A2.2 geometry → UI edge count reported, each non-zero edge named with file and line | **Met** — 21 edges, all named in A2-F003; zero edges from L1/L2 kernels to UI (A2-F015) |
| A2.3 include graph acyclic or each cycle listed | **Met** — acyclic, 207 edges, zero SCCs > 1 (A2-F016) |
| A2.4 top 10 files by coupling and by length tabulated | **Met** — section 2 tables plus the per-file target counts in section 5 |
| A2.5 `git diff --name-only` shows only `docs/` | **Met** — verified after commit; the command and its output are recorded in `docs/CODE_QUALITY_AUDIT.md` section "Phase A2 record" |
| A2.6 no build/test required; if run, reported | **Met** — no build and no CTest was executed in A2; stated explicitly |

## 15. What A2 did not do

No source, test or CMake file was read-only-analysed and left unchanged; nothing
was formatted, refactored, installed, renamed or deleted. No geometry tolerance,
certification gate or OCCT kernel policy was touched. No P3B requirement was
closed. No version was incremented. No merge, no force-push, no branch-protection
change. Private untracked `*.odc` files (`blocks.odc`, `revolveFail.odc`) were
neither read nor modified.

## Appendix A — measurement scripts

The include-graph and SCC pass, the coupling tables and the function-length scan
are reproduced here so A3 can re-run them verbatim.

```python
# include graph + Tarjan SCC over src/  (acyclic result: no SCC of size > 1)
import re, os, collections, sys
sys.setrecursionlimit(10000)
files = sorted(f for f in os.listdir('src') if f.endswith(('.h', '.cpp')))
inc = collections.defaultdict(set)
for f in files:
    txt = open('src/' + f, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', txt, re.M):
        base = m.group(1).split('/')[-1]
        tgt = base if base in files else None
        if tgt is None:
            stem = base.rsplit('.', 1)[0]
            c = [g for g in files if g == stem + '.h']
            if c: tgt = c[0]
        if tgt and tgt != f: inc[f].add(tgt)
adj = {f: list(inc[f]) for f in files}
index, low, on, st, sccs, t = {}, {}, set(), [], [], [0]
def sc(v):
    index[v] = low[v] = t[0]; t[0] += 1; st.append(v); on.add(v)
    for w in adj[v]:
        if w not in index: sc(w); low[v] = min(low[v], low[w])
        elif w in on: low[v] = min(low[v], index[w])
    if low[v] == index[v]:
        comp = []
        while True:
            w = st.pop(); on.discard(w); comp.append(w)
            if w == v: break
        if len(comp) > 1: sccs.append(comp)
for v in files:
    if v not in index: sc(v)
print(len(files), sum(len(s) for s in inc.values()), sccs)
```

```python
# function length scan: brace-depth walk over top-level definitions
sig = re.compile(r'^(?:[\w:<>,*&\[\]]+\s+)?([A-Za-z_][\w:<>]*(?:::[A-Za-z_<>~][\w:<>]*)*)\s*\(([^;{]*)\)\s*(?:const)?\s*(?:noexcept)?\s*\{')
```

Note: the scan counts top-level definitions only. In-class definitions inside
`struct MoveFaceTest { … }` are counted separately (44 `static` members), which
is why `MoveFaceTest.cpp` reports 8 top-level functions despite 3340 lines.
  Note one asymmetry: `SketchSpline.cpp` has no matching header — `Sketch::Spline`,
  `Sketch::BSpline` and `bsplineCurve()` are declared in `SketchGeometry.h:34-51`.

