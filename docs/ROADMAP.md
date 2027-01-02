# OpenDesigner roadmap

Versioned sections below record development history and the explicitly staged v0.5.x work. The older `v0.20` milestone names are retained as originally recorded. Planned and in-progress items follow separately; proposed milestone numbers and order are not release commitments.

## Cross-cutting principle — Geometry-first, history-independent B-Rep editing

This is a **project-wide architectural requirement**, not only a cylindrical
Move Face feature or a promise limited to primitive shapes.

- [ ] Model and edit solids as their **current boundary representation**:
  faces/surfaces, edges, vertices, shells, topology and material occupancy.
  A box is a closed six-face solid; a simple cylinder consists of its cylindrical
  lateral surface and planar caps. Creation commands may be conveniences,
  but stored primitive labels, Extrude/Revolve history or imported provenance
  must never determine whether a current face is eligible for direct modeling.
- [ ] Support **independent and combined selection/manipulation** of faces
  (including planar and curved faces), and where mathematically meaningful
  edges or face groups, for Move/Rotate/Pull/Resize/Delete/Align. A single
  selected face may reshape adjacent boundaries; groups must be transformed
  coherently, without assuming the entire Part is rigid.
- [ ] Infer direction, axes, constraints and the necessary local geometric
  neighborhood from current B-Rep analytic supports and adjacency. Preserve
  unselected material whenever intended, and reconstruct neighboring
  surfaces/edges and topology when faces split, merge or disappear.
- [ ] Treat a rotated plane, intersected cylinder, Boolean result, arbitrary
  trims or imported STEP solid according to the same geometric rules.
  Surface recognition must be independent of how the geometry arose, while
  operation-specific feasibility is decided by certified result geometry.
- [ ] Preserve Part identity, selections as appropriate, preview, Cancel,
  Undo/Redo and document persistence; check solid validity, connectivity,
  tolerances and material occupancy. Unsupported or ambiguous operations
  must refuse **that operation** with a precise reason, without crashing or
  disabling unrelated editable geometry.
- [ ] Implement the capability incrementally with shared geometric-neighborhood
  and reconstruction utilities and focused regressions. Do not claim that all
  arbitrary B-Reps are already editable; advanced blends, interacting trims,
  multi-face transitions and freeform surfaces require separate validation.

**Permanent invariant — Source Independence.** All direct modeling operations must depend on
the current B-Rep geometry and topology, not on how the model was created. Geometrically
equivalent valid shapes originating from STEP import, primitives, extrusion, revolution,
sweep, loft, Boolean operations or previous direct modeling operations must receive equivalent
modeling behavior. Account for differences in face splitting, seams, orientation,
parameterization and topology identifiers. Preserve and validate the existing
source-independence regression matrix during B4 and all subsequent phases. Do not introduce
construction-history dependencies or origin-specific geometric shortcuts.

## v0.1 — foundation
- Qt 6 native desktop application
- Open CASCADE 3D viewport
- Dockable structure browser
- Box creation and basic navigation
- Linux CI build

## v0.20 — primitive Pull
- Sphere creation and interactive Pull with absolute diameters are implemented on the sphere feature branch.
- Sphere and cylinder Pull show and accept absolute diameters or cylinder heights, preserving local centers, opposite caps, instance transforms and undo/redo.
- Optional viewport regression tests and manual verification steps: [Sphere Pull](SPHERE_PULL.md).

## v0.20 — cone primitive
- Create Cone adds a parametric GeneralBRep frustum (80/40 mm diameters, 80 mm height).
- Four orange Pull arrows edit absolute bottom/top diameters and height from either end; top diameter zero creates a pointed cone.
- Cone parameters survive transforms, duplication and Pull undo/redo. Equal diameters remain editable through a cylinder B-Rep.
- Transform gizmos use the current B-Rep volume centroid, including after Pull and undo/redo; multipart pivots retain unweighted averaging.
- Regression coverage and manual checks: [Create Cone and Pull](CONE_PULL.md).


## v0.3 — Boolean Operations
- Modeling > Boolean provides Unite, Subtract and Intersect for primitives and GeneralBRep solids in world coordinates.
- Subtract explicitly selects a target and lists the remaining selected parts as tools.
- Validated results replace sources transactionally; cached Boolean commands share the modeling undo/redo history.
- Stable inactive part slots synchronize browser rows and selection across Boolean undo/redo without renumbering IDs.
- Results support transforms, color, visibility, duplication and further Booleans; multi-solid disjoint unions are supported.
- Automated checks and manual smoke steps: [Boolean Operations](BOOLEAN_OPERATIONS.md).
- Follow-up: general face-offset editing, history compaction, persistent IDs and cancellable background operations.

## v0.3.1 — consistent rotation pivot
- Rotate Part and gizmo rotation share B-Rep volume centroid calculation in world coordinates.
- Groups retain the unweighted mean pivot and support menu rotation with grouped Undo/Redo.
- Existing local gizmo axes, world dialog axes and Primitive Pull anchors are preserved.
- Regression coverage and manual checks: [Rotation pivot](ROTATION_PIVOT.md).

## v0.3.2 — command sessions and preview
- Interactive Move and Rotate, including groups, use temporary presentation transforms until OK/Enter.
- Cancel/Esc and tool changes discard the preview and preserve original geometry, transforms and selection.
- Confirmation adds one operation to the existing modeling history; cancellation preserves Undo/Redo.
- At v0.3.2, Primitive Pull, Booleans and modal transform dialogs retain their confirmation behavior; Booleans migrate to sessions in v0.3.3.
- Architecture, future adapters and verification: [Command sessions](COMMAND_SESSIONS.md).

## v0.3.3 — General Move Face
- Modeling > Move Face provides signed planar face offsets with a normal arrow and exact input.
- OCCT intersection offsets rebuild adjacent plane/cylinder/cone boundaries; supported results are validated before confirmation.
- Geometry previews share command sessions; direct edits retain stable part/browser IDs and use the existing Undo/Redo history.
- Edited primitives become GeneralBRep; Undo restores their original primitive state.
- Single-solid, single-wire and unchanged-topology scope, verification and manual checks: [Move Face](MOVE_FACE.md).
- Follow-up: holes/cavities, topology transitions, blends/freeform, multiple faces and asynchronous calculation.

### v0.3.3 — selection and context workflow
- Passive Face/Alt-Part selection retains Ctrl and Ctrl+Alt controls; no selection dropdown or automatic manipulators.
- Viewport context menus dispatch to existing Part operations, supported Move Face and primitive/multi-Box Pull.
- Face selection stays explicit on GeneralBRep/Boolean geometry; incompatible Part tools are disabled and their previews cancelled.
- Move Face and Primitive Pull share orange arrow styling; unavailable face actions are omitted rather than shown as placeholders.
- Capabilities, tests and manual checks: [Selection/context menus](SELECTION_CONTEXT.md).

### v0.3.3 — tool compatibility and Boolean sessions
- Selecting new geometry cancels incompatible previews and removes old manipulators.
- Context/Modeling actions explicitly activate one tool; no combined Move/Rotate set. Normal picking always follows modifiers.
- Boolean sessions start from one explicit Target or request one, capture editable Tools via viewport/browser, and provide Keep Tools (default off), Preview, OK/Enter and Cancel/Esc.
- Preview shares existing OCCT validation and leaves document geometry intact. One confirmation creates one existing Boolean history entry; cancellation creates none.
- Keep Tools preserves tool identities and properties; only Target is consumed into a new stable result slot. Cached Undo/Redo uses the existing chronological history.
- Automated regression coverage includes selection/tool transitions, Target/Tools, both Keep Tools policies and metadata/browser/history preservation. Manual Fedora KDE retest pending.

### v0.3.3 — explicit selection-driven lifecycle
- Passive selection, ordinary right-click menus and optional default Face picking with no prior selection.
- Central tool cleanup on OK/Enter, Cancel/Esc, tool changes, one-shot operations and Undo/Redo; no persistent last-used tool.
- Explicit Primitive Pull / Resize now has rollback snapshots and deferred one-step history; existing geometry and absolute numeric dimensions are retained.
- Pull still uses its live working B-Rep calculation during preview; immutable candidate extraction is a future architecture improvement.
- Regression coverage for passive selection, explicit activation, complete termination and Boolean operand-selection exceptions. Fedora KDE retest pending.

## v0.3.4 — Rotate Face & Align Face
- Rotate Face accepts one planar target, a bordering straight edge or projected world reference axis, signed degrees and an orange rotation ring.
- Align Face keeps Target and Reference separate and supports Coplanar and Parallel against a planar face on the same or another Part.
- OCCT DraftAngle and intersecting planar offset operations rebuild supported adjacent analytic surfaces. Candidates must preserve face/edge/vertex counts, wire connectivity and neighboring supports; no sweep/revolve bridge fallback is used.
- Both adapters use the existing CommandSession preview and geometry snapshot history; part identity, metadata, browser rows and reference Parts are preserved.
- Geometry, selection, preview, cancel, confirmation and history coverage: [Rotate Face](ROTATE_FACE.md), [Align Face](ALIGN_FACE.md).
- Support remains conservative for analytic single-solid topology. Regression coverage includes safe refusal of a narrow Unite transition between overlapping Boxes of different heights, plus direct edits of topology-preserving Box and simple Subtract faces. Fedora KDE manual verification for this refinement is pending.

## v0.3.5 — Advanced B-Rep Reconstruction

- Shared isolated B-Rep normalization, OCCT face history and analytic-support
  acceptance for Move/Rotate/Align Face; redundant Boolean faces/edges may merge.
- Two overlapping Boxes of unequal height: signed riser Move and edge-axis Rotate,
  plus Coplanar/Parallel Align verified against analytical material occupancy and
  volumes. Existing transaction/identity tests also cover these topology changes.
- Plane/cylinder/cone support policy remains; no freeform, bridge volumes,
  unrestricted face disappearance or multi-shell reconstruction.
- Architecture, exact fixture, tested parameters, OCCT choices and future
  Extrude/Revolve/Sweep integration: [B-Rep reconstruction](BREP_RECONSTRUCTION.md).
- Follow-up: support-disappearing topology events, broader curved-neighbor
  reconstruction, cancellation of kernel work and persistent subshape IDs.
- Live previews explicitly tessellate the isolated candidate, use blue translucent
  shaded AIS geometry and refresh the retained viewer scene; invalid input and
  termination remove obsolete presentations.
- Empty-space context menus share the Edit/toolbar Undo and Redo actions with
  accurate availability, while existing selection and camera workflows remain.
- Manual Fedora KDE tests passed; the user confirmed all tested v0.3.5
  functionality, including geometry, live previews and context menus (2026-10-20).

## v0.3.6 — Advanced Face Topology

- Every accepted face edit now receives final same-domain normalization and
  connectivity-checked internal cleanup, with material equivalence checked by
  OCCT Common before and after normalization.
- Bounded all-planar material-cell reconstruction uses OCCT Splitter, halfspaces,
  Common and Fuse to support controlled disappearing supports and new patches on
  existing planes. Artificial target-plane partitions inside material are removed
  before editing; nonadjacent supports do not clip legitimate overhangs.
- Verified Unite-riser +75° rotation removes the former blocking high cap;
  negative rotations preserve existing overhang behavior. Move crosses the original
  overlap seam, removes a terrace at +60 mm and exposes an underside at +100 mm.
- Regressions check analytical volumes, material probes, absence of redundant
  seams, preservation of disconnected coplanar patches, final target mapping,
  Align after reconstruction and preview/Cancel/OK/Undo/Redo cleanup.
- Limits remain explicit: one target patch, up to 12 distinct planes and 32 cells
  for the new path; no unrestricted curved/freeform/multi-shell reconstruction,
  lost-target editing or persistent subshape naming. Computation is synchronous.
- File → Export Debug Model captures exact geometry/meshes, metadata, selection
  and available command parameters. An isolated inspector supports roundtrip
  checks, stored/fresh mesh comparison, wireframe and world-space material probes.
  This is diagnostic ZIP capture, not v0.3.7 `.odc` Save/Open.
- The exact supplied Rotate +30° → oblique Move +49 mm case now retains physical
  target-neighbor trims that were previously lost as redundant cell constraints.
  This removes a real 64981.2085 mm³ triangular wing; it is not a mesh-only fix.
  Exact B-Rep, independent material oracle, mapping and full preview/history
  regressions are included. Concave/ambiguous target trim decompositions remain
  refused by the planar fallback. See [B-Rep reconstruction](BREP_RECONSTRUCTION.md).

Remaining work includes broader complex Boolean/curved-neighbor topology events,
nonconvex cell partitions, persistent subshape IDs and cancellable kernel work.

### v0.3.6 — Delete Face and final integration

- Multi-Face / multi-Part deletion uses OCCT defeaturing, all-or-nothing preview
  and one cached history entry while retaining Part identity.
- Independent material certificates cover planar-rim analytic features and
  bounded convex planar support removal; ambiguous or unsupported closures fail
  safely. No arbitrary capping fallback is used.
- Bounded prismatic step reconstruction handles the supplied Unite/Rotate small
  transition triangle and front strip, including actual neighbor shortening.
  Exact user B-Reps, independent profile/volume oracles and history tests guard
  this extension; separate Parts must be united first.
- Successive deletions infer a unique section axis from the current B-Rep even
  after an earlier deletion removed the opposite-facing transition. Both orders
  and the exact exported intermediate are regression-tested with two-step history.
- Planar sections may also have oblique top/front supports when a unique family
  of station planes is available. The exact debug5 L-shaped transition is covered
  by profile/volume oracles, transformed geometry, preview/history and safe-refusal
  regressions for unbounded, ambiguous or lost-unselected-face cases.
- Shared geometry error popups cover Delete/Move/Rotate/Align Face, Boolean and
  Pull. Undo/Redo retains the existing complete selection cleanup.
- Unite/Subtract/Intersect normalize the final B-Rep before preview/history.
  Redundant same-surface divisions disappear with Common-confirmed material
  equivalence; real steps, disconnected solids and cavity shells remain intact.
- Geometry and session regressions are provided. Scope and manual Fedora KDE
  checks: [Delete Face](DELETE_FACE.md). General freeform/blend reconstruction
  remains future work.
- The user confirmed the supplied successive Delete Face cases, Unite seam
  cleanup and the inclined L-shaped deletion on 2026-10-20. These are targeted
  desktop confirmations, not a claim of exhaustive platform validation.
- v0.3.6 implementation is complete within the documented analytic scope.
  The full CMake build and the v0.3.6 regression CTests cover geometry, blue preview, transactions,
  uniform popups, diagnostic roundtrips and cached history. Windows/macOS validation,
  unrestricted freeform reconstruction and packaged distribution remain future work.
## v0.3.7 — Native documents

- File → New/Open/Save/Save As and Ctrl+N/Ctrl+O/Ctrl+S use the native `.odc`
  document format.
- BinXCAF/XCAF stores exact local B-Reps for multiple Parts in a root assembly,
  including stable IDs, names, colors, visibility and placement.
- Camera state is stored on Save without making ordinary camera navigation dirty.
- Unsaved changes are shown in the title and protected by New/Open/close prompts;
  failed loads and saves leave the current document intact.
- New and successful Open reset selection, previews, manipulators and Undo/Redo;
  Save and Save As preserve them.
- Round-trip coverage verifies multiple Parts, exact geometry metrics, metadata,
  transforms, camera state and malformed-file refusal. See
  [Native documents](NATIVE_DOCUMENTS.md).
- Pull capabilities are derived from the current B-Rep, independent of creation
  history and stored primitive flags. Complete supported analytic primitives
  require validity and material-equivalence certification; general cylindrical
  walls use face offsets. Save/Open regressions exercise visible cone/hole
  handles, manipulation and Cancel with missing flags; cut cones are not
  rebuilt as whole primitives. Activation redraws immediately and hole arrows
  remain visible over surrounding material.

- Atomic replacement uses Qt's safe-save transaction after BinXCAF completes;
  failed writes remove staging files and leave existing documents intact. Open
  stages a read-only source in the system temporary directory and rejects wrong
  formats before entering the OCCT reader.
- UI regressions verify Save/Save As history and selection preservation,
  confirmed-state saving during Pull previews, camera-only Save, dirty prompts,
  failed operations, full browser rebuilding and New/Open history/tool reset.
- The user confirmed Native Save/Open and the cone/hole Pull interaction on
  Fedora KDE on 2026-10-21. v0.3.7 is complete within schema-v1 scope: one root
  assembly, no persisted Undo/Redo or feature history, synchronous storage and
  existing documented modeling limits. Nested assemblies, Windows/macOS runtime
  validation and packaged distribution remain future work.

OpenDesigner targets Windows, Linux and macOS. Version sections record implemented
work and its limits; Next milestones and follow-up items describe planned work.

## v0.4.0 — Workplanes, Axes & Points

- [x] Context-menu Fit All without selection and Fit Selected for Faces, Parts and
  construction objects; background access preserves the existing selection.

- [x] Independent WP/AX/PT numbering, camera-facing viewport name labels,
  selection-centered Workplane displays and two-point Axis overrun; saved display
  offsets keep analytic reference origins unchanged.


- [x] Independent construction objects with stable UUIDs, names, visibility and
  selection locks; references are evaluated once with no persistent dependencies.
- [x] Workplane, Axis and Point creation methods, explicit operand roles, analytic
  B-Rep recognition and safe refusal of ambiguous/degenerate definitions.
- [x] Midplane Workplane accepts two planar Faces, Workplanes or a mixed pair:
  halfway between parallel planes or an explicitly chosen angle bisector for
  wedge-like geometry. Normal reversal is independent of bisector choice.
- [x] Workplane/Axis Move and Rotate with orange manipulators, numeric input,
  temporary blue preview and the existing OK/Enter and Cancel/Esc lifecycle.
- [x] Typed browser and viewport selection, context actions and one chronological
  Undo/Redo history shared with existing solid operations.
- [x] Single-file `.odc` schema v2 stores construction values and reads v0.3.7 v1
  documents. Save retains sessions/history; New/Open rebuild both object groups.
- [x] Geometry, metadata/migration and command/document regressions accompany the
  implementation. Fedora KDE manual verification completed by the user.
- [x] Workplane coordinate frames prepare for a future Sketch Editor; no sketches,
  associative constraints or feature history are introduced.
- Methods, definitions, storage and limits: [Construction geometry](CONSTRUCTION_GEOMETRY.md).

The v0.4.0 scope is complete. The documented limits remain intentional follow-up
work: nested assemblies, associative or persistent parametric dependencies,
non-planar Workplanes, persistent subshape references, arbitrary surface fitting
and the future Sketch Editor are not part of this release.

## v0.4.1 — 2D Modeling / Sketch Editor

- [x] Exact local-XY segments, infinite Construction lines, circles and signed
  circular arcs; stable UUIDs, Workplane ownership, Construction/Profile roles,
  names, visibility and selection locks. Extensible curve representation.
- [x] One 2D collection per Workplane, independently editable document values
  without persistent constraints or source/feature history.
- [x] Native schema v3 stores every 2D value in the same BinXCAF `.odc`; v1/v2
  documents load with an empty 2D collection. Unsupported schemas/types and
  malformed ownership/geometry are rejected transactionally.
- [x] Exact OCCT edge presentation distinguishes dashed Construction from solid
  Profile geometry; browser child rows and typed viewport selection preserve
  existing 3D picking, including Alt Part selection.
- [x] Workplane frames carry confirmed and previewed 2D geometry without rewriting
  local coordinates. Workplane deletion includes contents in one history entry.
- [x] Programmatic create/edit/delete candidates use the existing OK/Cancel
  session and chronological 3D Undo/Redo history; only confirmed values are saved.
- [x] Geometry/storage and GUI/session regressions cover precision, migration,
  transforms, selection, mixed history, Save/Open/New and failure preservation.
- [x] Explicit active Workplane, Look Normal and Finish 2D; visible toolbar and
  Workplane switching with isolated 2D picking.
- [x] Interactive/numeric finite lines, infinite Construction lines, circles and
  center/start/end arcs in Construction/Profile roles, live preview, one-element
  OK/Cancel transactions and shared Undo/Redo.
- [x] Analytic endpoint/midpoint/center/intersection and line-to-circle/arc tangent
  snapping, nearest-curve projection, screen-pixel radius and Shift bypass.
- [x] Full Release build and 22/22 CTests pass (2026-10-21), including numeric and
  mouse-driven drawing, zoom-independent snap acquisition, cancellation, mixed
  history, native roundtrips and existing 3D regressions. The user subsequently
  confirmed all eight phase-2 practice tests on Fedora KDE.
- [x] Explicit Overdraw from bounded Construction line/circle/arc portions into
  independent Profile segments/arcs, retaining sources, green/blue feedback,
  explicit ambiguity choices, Back/New start, shared transactions and schema v3.
- [x] Safe boundaries/refusal: no unbounded tails or Workplane-border cuts,
  no fabricated full-turn arcs from 0/1-cut circles; overlapping sources refuse
  the command. Tangencies and signed/trimmed arcs use phase-2 analytic geometry.
- [x] Phase-3 full Release build and 24/24 CTests pass (2026-10-23, 189.49 seconds),
  including analytic Overdraw, real GUI events/rendering, transactions, native
  roundtrips and existing 2D/3D regressions; diff/whitespace checks pass.
- [x] The user confirmed the nine latest Fedora KDE GUI regressions on
  2026-10-23, including the reported storage/Arc/Overdraw fixes.
- [x] Offset Construction Line from finite Construction/Profile and infinite
  Construction references; signed exact distance, numeric/mouse side choice,
  Infinite/Finite output and explicit finite positioning for infinite sources.
- [x] Analytic external/internal common tangent Construction lines for circles
  and domain-valid arcs; explicit solution choice, contact previews, finite
  contact-to-contact spans, infinite shared-contact solutions and safe refusal.
- [x] Both tools reuse Sketch sessions, shared Undo/Redo, schema v3,
  browser/viewport references, snapping and ordinary Overdraw sources. Sources
  remain independent; reference evidence and OpenDesigner choices are separated.
- [x] Construction-line extension: full Release build and 26/26 CTests pass
  (2026-10-23, 168.68 seconds), including analytic offset/tangent cases,
  transactions/rendering, native roundtrips, Overdraw and existing 2D/3D tests.
  Diff and new-file whitespace checks pass.
- [x] The latest user-confirmed GUI regressions cover the Construction-line
  additions; the earlier checklist is retained as a repeatable test procedure.
- [x] Storage/Arc/Overdraw bugfixes: planar orthographic camera capture without
  Parts; explicit CW/CCW mouse/numeric arcs; directed forward/reverse previews,
  labels and Profile traversal; no legacy 3D editor on 2D mouse releases.
  Full Release build and 29/29 CTests pass (2026-10-23, 195.20 seconds), including
  the new partless-document, arc-direction and Overdraw-traversal regressions.
- [x] Fedora KDE recheck of the three reported bugs passed, per the user’s
  nine-test confirmation.
- [x] Construction Axes: real local-X/local-Y infinite Construction lines, single
  or Both, duplicate prevention, shared OK/Cancel/Undo/Redo and schema-v3 storage.
- [x] Explicit XY/XZ/YZ Workplane presets with right-handed frames and optional
  signed normal offset, reusing Workplane creation even without Parts.
- [x] GitHub Actions builds Release with tests enabled and runs CTests under
  Xvfb/software OpenGL before uploading the executable.
- [x] Final release validation (2026-10-23): full CMake Release build, all
  30/30 CTests (214.47 seconds), tracked/new-file whitespace checks, backward
  compatibility and existing 3D regressions pass. No artifact/secret findings.
- [x] The user confirmed all nine additional Fedora KDE GUI tests, including
  axes and presets: 18/18 GUI regressions passed in total. The repeatable
  procedures remain in `SKETCH_EDITOR.md`.
- [ ] Closed-profile analysis and later 3D profile operations. Splines, ellipses
  and other curves remain future work.

Phases 1–3 and the release axes/presets are implemented. Full 3D-to-2D projection
is deferred to v0.4.2; existing Point projection only creates a 3D construction
Point. Overdraw does not certify closed/extrudable profiles
or detect overlaps with existing Profiles; those remain future work.
Dedicated tangent-circle construction and circle-extreme snaps are
also not implemented. Read the [model, GUI, storage and scope](SKETCH_EDITOR.md).
No proprietary reference files
or copied implementation are included.

## v0.4.2 — Project 3D Geometry foundations

### Phase 6A: exact ellipse extension

- [x] 6A.1: append exact Ellipse/EllipticalArc values without renumbering old
  types or changing UUIDs. Local evaluation/derivatives, inverse parameter,
  signed domain/endpoints/reversal, validation and exact OCCT presentation.
- [x] 6A.1: reuse typed selection, Structure Browser and SketchChange history;
  safely gate unsupported curve tools and retain existing 2D/3D behavior.
- [x] 6A.1: schema v5 for ellipses; v1–v4 reading; conditional v3/v4 output for
  old content; strict malformed/future/downgrade refusal and atomic file lifecycle.
- [x] 6A.1 validation (2026-10-24): full CMake Release build and 43/43 CTests
  pass (94.54 seconds) with isolated Xvfb 1280×1024, xcb and software OpenGL,
  including normal/200% conic sessions and existing 2D/3D regressions. New pure
  geometry/storage tests also pass without a display; diff/safety checks pass.
- [x] 6A.2: **independent drawing tools**, not only projected ellipse display.
  Ellipse: center → major axis → minor axis. Elliptical Arc: center/axes → start
  → end with explicit CW/CCW. Both roles, numeric input, preview, history and save.
- [x] 6A.2 basic snapping: ellipse/arc centers, arc endpoints/parametric midpoint,
  Euclidean nearest on complete/trimmed ellipses and analytic line/ellipse
  intersections. Respect domains, tangent degeneracy, locks, pixels and Shift.
- [ ] Remaining 6A.2 snapping: circle/ellipse and ellipse/ellipse intersections,
  coincident-support handling and elliptic tangent snaps. Full conic snapping
  is not yet claimed; unsupported combinations report an explicit status.
- [x] 6A.3: exact oblique circle/ellipse and face-boundary projection, including
  parameter mapping and shared-support duplicate/overlap comparisons. Uses the
  existing Project 3D Geometry session and native schema v5.
- [x] 6A.4: exact finite tangent generators for complete analytically cylindrical
  mantles with certified rectangular UV trims. Reuses Construction Segments,
  projection preview/history/storage and seam deduplication. Complex/partial
  trims and degenerate views are explicitly refused; general silhouettes remain
  outside this limited extension.
- [ ] Full elliptic Overdraw remains separately gated pending its graph/domain,
  reverse traversal and ambiguity tests. Ellipse Offset/Common Tangent commands
  are outside this foundation.

See [ellipse plan and delivery boundary](ELLIPSE_IMPLEMENTATION_PLAN.md).
No new Fedora KDE manual approval is implied; automated results are recorded in
the phase-6A.1 PR. Earlier milestone results below retain their historical scope.

### Phase 6B: Workplane presentation (Issue #48)

- [x] 6B.1: derived rectangular local bounds from all finite Sketch geometry,
  including analytic circular/elliptical arc extrema, per-side 10% padding,
  20 mm minimum spans and legacy empty-Workplane base extent. Outside infinite
  lines enlarge the frame by perpendicular offset, ignoring tangential origins.
- [x] 6B.1: visually clip infinite Construction Lines to the actual rectangle;
  refresh frames/labels for previews, Cancel, history, transforms and Open.
  Analytical origins, geometry, native schema and styles remain unchanged.
- [x] Issue #50: independent one-click/numeric Horizontal and Vertical Infinite
  Construction Line tools in the menu, toolbar and context menu, with H/V icons.
  Reuses exact local InfiniteLine geometry, forced Construction role, dynamic
  bounds, snapping, preview/history and native storage without a schema change.
- [x] 6B.2: one open rectangular Workplane ring, exactly 15 mm wide outside the
  existing margin, transparency 0.5, active green/inactive light gray, subtle
  corner labels and no default X/Y arrows. Explicit manipulators remain.
- [x] 6B.2: complete transient candidate sets determine display bounds before
  blue AIS construction; immediate outside-frame drawing/Offset/projection
  previews, consistent foreground visibility and clipping to the outer ring.
  Cancel/history/Open restore derived presentation without schema/model changes.
- [x] 6B.2: analytical ring topology/width/area/opening tests and normal/200%
  rendered preview, active-state, picking and lifecycle regressions.
- [x] 6B.2 validation (2026-10-26): full CMake Release build, 55/55 CTests
  (116.03 seconds, isolated Xvfb/xcb/software OpenGL), existing 2D/3D
  regressions and diff/whitespace checks pass.
- [ ] Native Fedora KDE acceptance of 6B.2 visuals and preview behavior; see
  [checklist](SKETCH_EDITOR.md#phase-6b2-open-workplane-border-and-immediate-blue-previews).
  Grid, separate front/back colors and visual Settings are outside this fixed
  6B.2 delivery and remain future options.

### Completed phases 1–5

- [x] Phase 1: independent local 2D Construction Points with stable UUIDs,
  Workplane ownership, exact XY, names, visibility and selection locks. Points
  cannot be Profile curves or enter curve-only tools.
- [x] Fixed-screen-size markers, typed viewport/browser selection, exact point
  snapping and shared SketchChange OK/Cancel/Undo/Redo. Owner transforms carry
  markers without rewriting local coordinates; owner deletion includes points.
- [x] Single-file native schema v4 for documents containing points; current
  documents without points retain v3 output. Readers accept v1/v2/v3/v4;
  incompatible downgrade requests and malformed/future records fail safely.
- [x] Analytic/storage and GUI/session regressions cover point values, zoom,
  selection/locks, curve isolation, history, file lifecycle and legacy migration.
- [x] Phase-1 validation (2026-10-23): complete Release build, 32/32 CTests
  (185.87 seconds), existing 2D/3D regressions and diff/whitespace checks pass.
- [ ] Native Fedora KDE visual/focus verification of the new point markers and
  snapping. Existing v0.4.1 user confirmations do not cover this addition.

- [x] Phase 2: standalone exact vertex/analytic-straight-edge projection core,
  independent Construction results and source diagnostics, one-time nested
  subshape/Part placements and arbitrary valid Workplane frames.
- [x] Atomic batch refusal, orientation-independent deduplication, no-op batches
  and explicit finite/infinite Construction-line overlap refusal without trimming.
  No interactive Project command or popup-positioning changes are introduced.
  See [projection API, policies and tests](SKETCH_PROJECTION.md).
- [x] Phase-2 validation (2026-10-23): complete Release build, 33/33 CTests
  (207.21 seconds), headless projection tests, v1–v4 compatibility and existing
  2D/3D regressions pass; diff/new-file whitespace and safety checks pass.

- [x] Project 3D vertices, edges and face boundaries into independent local 2D
  references on a Workplane, with explicit supported curve types and safe refusal.
  This is outside the approved v0.4.1 release scope. Existing 3D Point projection
  remains available and does not create 2D sketch entities or dependencies.
  Phases 1–2 add no interactive point-creation or Project 3D Geometry command.
  Phases 3–4 add circular/arc edges and actual face boundaries to the computation
  core. Phase 5 adds the interactive selection/session UI below.

- [x] Phase 3: analytic circular edges parallel to the target Workplane project
  to independent Construction Circles/Arcs. Preserve signed traversal, reversed
  edges/normals and composed placements; refuse oblique elliptical projections.
  Circular duplicate/domain-overlap checks retain all-or-nothing batch behavior.
  See [circular projection rules and tests](SKETCH_PROJECTION.md#phase-3-exact-circles-and-circular-arcs).

- [x] Phase 4: project every actual outer/inner wire of a valid bounded face,
  including multiple holes and mixed straight/circular boundaries. Verify full
  wire traversal and projected closure before shared/reversed/seam deduplication.
  Certify spherical/conical collapsed pole edges before omitting them; refuse
  unsupported, unverified or collapsed ordinary edges atomically. Preserve
  independent Construction values, Part/subshape placements and schemas v1–v4.
  This is boundary geometry, not a silhouette or a convex hull, and adds no UI.
  See [face-boundary rules and limitations](SKETCH_PROJECTION.md#phase-4-actual-face-boundaries).
- [x] Phase-4 validation: complete Release build and 38/38 CTests pass
  (85.43 seconds), including existing 2D/3D/history and v1–v4 storage regressions.
  All three projection suites also pass without a display; diff and reviewed-file
  safety checks pass. That milestone did not include the phase-5 UI.

- [x] Phase 5: Project 3D Geometry in 2D Modeling menu/toolbar/context, requiring
  an active visible/unlocked Workplane. One existing Sketch command session owns
  temporary Vertex/Edge/Face/Mixed OCCT selection, source list/clear/remove,
  live blue preview and kernel diagnostics. OK validates again and commits one
  SketchChange; Cancel/Escape/close discard, restore picking and safely retained
  Sketch selection. Duplicate-only confirmation creates no history/dirty change.
- [x] Projection panel uses CommandPanelPositioner at viewport upper-right +12;
  viewport navigation, dragging, resize/docking, small-view scrolling and HiDPI
  reuse existing mechanisms. Save excludes preview while preserving the session;
  successful Open/New, target/source invalidation and accepted close clean up.
  Exact curve/point values keep native v3/v4 output and v1–v4 reading.
- [ ] Phase-5 native Fedora KDE GUI verification and explicit merge permission.
  The existing v0.4.1 confirmations do not cover this command. Follow
  [tests A–H](GUI_TEST_PLAN.md); record results before merging the UI PR.
- [x] Phase-5 automated validation: complete Release build, 40/40 CTests
  (92.48 seconds) under isolated Xvfb/xcb/software OpenGL, including normal/200%
  projection sessions and existing 2D/3D/history/v1–v4 regressions. Both new UI
  tests also pass at the CI display size 1280×1024 (6.43 seconds). Diff and
  explicit changed/new-file safety checks pass; no GUI confirmation is implied.

### UI: Command Pop-up Positioning

- [x] Separate UI helper after the phase-2 geometric projection core, without
  coupling to projection math, document schemas or history changes.
- [x] Default nonmodal command/parameter panels to the CAD viewport's upper-right
  corner with approximately 12 logical pixels of margin. Use viewport coordinates,
  not the application window or screen; keep the central modeling/picking area free.
- [x] Keep panels draggable. Preserve a user's moved position during the command;
  clamp to viewport bounds on viewport resize, panel content-size changes and
  viewport/window movement. Keep controls reachable on small viewports.
- [x] Centralize placement for 2D and 3D command panels, retaining selection,
  previews, numeric focus, OK/Cancel and Undo/Redo. Exclude genuine modal dialogs
  and ordinary cursor context menus from this placement policy.
- [x] Automated placement, drag/resize/scrolling, HiDPI and actual CAD-panel
  integration regressions accompany the helper.
- [x] Measure natural content dimensions independently of cached outer window
  hints and viewport constraints. Regress complete Move Face, 2D Drawing and
  From planar face forms, dynamic prompts, font changes and shrink/restore;
  enable scrolling only when the natural form genuinely exceeds the viewport.
- [x] Validation (2026-10-23): complete Release build and 36/36 CTests pass
  (192.77 seconds), including strengthened panel-sizing tests and existing
  2D/3D/document regressions; diff and file checks pass.
- [ ] Complete the native Fedora KDE GUI checklist in
  [Command sessions: popup positioning](COMMAND_SESSIONS.md#command-panel-positioning).

The implementation and repeatable manual checks are recorded there. Native KDE
decoration/focus and mixed-monitor scaling verification remain manual checks.

## v0.4.3 — Closed Profile analysis (6C.1 / 6C.2)

- [x] Headless Profile-only analysis on one Workplane: ordered exact Segment/Arc
  traversal, CW/CCW, full Circles, analytic area and intersections.
- [x] Even-odd nesting: material regions with direct holes, islands and multiple
  disconnected regions; atomic refusal of open, overlapping, branching,
  crossing, touching or numerically ambiguous boundaries.
- [x] Source IDs and values remain unchanged; no healing or document/schema changes.
- [x] Explicit construction-readiness diagnostics: tolerance-connected analysis
  does **not** certify an exact closed OCCT wire.
- [x] Extrude/Add/Cut GUI, delivered through the unified v0.4.8 Extrude command.
- [ ] Ellipse/EllipticalArc profiles.

See [closed profile validation](CLOSED_PROFILES.md) for output and limitations.

## v0.4.4 — OCCT Wire & Face Construction (6D.0)

- [x] Headless `SketchProfileBuilder`: exact Segment/Arc/Circle wires and planar
  faces on arbitrary Workplanes, including holes, islands and disjoint regions.
- [x] Explicit bounded vertex policy capped by recorded Sketch tolerance;
  independent OCCT connectivity, closure, orientation, validity, plane and area
  checks. No healing or source-coordinate changes; atomic failure diagnostics.
- [x] Source entity/contour/region references and effective tolerance reporting;
  focused headless construction regressions. `.odc` and GUI remain unchanged.
- [x] 6D.1: **Extrude Profile → New Solid / Add Material** with exact signed
  depth, blue preview, target selection, one-step history and native storage.
  Certified prism solids/compounds; shared Boolean normalization; stable target
  identity/local placement. Source Workplanes and Sketches remain independent.
- [x] Headless extrusion/fusion and normal/200% viewport-session regressions.
- [x] The former 6D.1 desktop gate is superseded by v0.4.8 Unified Extrude
  acceptance (7/7 reported passed); see [Extrude](EXTRUDE_PROFILE.md).
- [x] Profile Cut (6D.2), now the unified Extrude Remove Material mode.
- [ ] Advanced extrusion options and elliptical profiles.

See [closure policy and construction checks](CLOSED_PROFILES.md).

## v0.4.5 — Cut Extrude

- In-place Blind and directional Through All subtraction reuse certified Profile
  faces, extrusion prisms and the shared OCCT Boolean utilities.
- Command Panel region/target selection, reverse direction and live result preview;
  cancellation preserves the target and confirmation records one Undo operation.
- Part identity, properties, placement, browser slot and native persistence retained.
- Numerical geometry and session regressions extend existing extrusion tests,
  including HiDPI panel placement. See [Cut Extrude](CUT_EXTRUDE.md).

## v0.4.6 — Active Part and viewport target picking

- Stable document-level Active Part independent of selection, with optional native
  metadata, green browser indicator and native AIS silhouette (boundary fallback on older OCCT).
- Browser and geometry context activation/deactivation; shared eligible-target
  resolution and viewport picking integrated with Cut Extrude.
- Temporary target changes preserve activation; geometry history keeps valid IDs.
- See [architecture, workflow and pending desktop acceptance](ACTIVE_PART.md).
- Older-OCCT boundary fallback and absent nested assembly UI remain limitations.

## v0.4.7 — Delete Part

- Single/multiple whole-Part deletion from Delete and viewport/browser menus.
- One atomic history operation preserves stable identities, properties and order
  on Undo; hidden browser Parts are supported.
- Local subshape selections, text editing and active tools are protected.
- Reuses existing AIS cleanup, Active Part lifecycle and native persistence.
- See [workflow, architecture and pending desktop acceptance](DELETE_PART.md).

## v0.4.8 — Unified Extrude & Revolve

- [x] Phases 8A–8E: shared certified Profile Builder, sweep results, material
  application, target resolution, Command Panel sessions, preview and history.
- [x] One **Extrude** and one **Revolve** action in 3D Modeling, each shared by
  menu and toolbar. Both offer **New Solid**, **Add Material**, **Remove Material**;
  the separate Cut Extrude UI is replaced by Extrude → Remove Material.
- [x] Add/Remove use an eligible Active Part or direct viewport target picking;
  explicit overrides retain Active Part. New Solid ignores Active Part.
- [x] Extrude retains signed distance and Remove's Blind/Through All/Reverse.
  Revolve supports signed 1°–360° sweeps, Reverse and supported linear axes.
- [x] Actual result previews, safe Cancel/Escape, one-step Undo/Redo, stable Part
  identity/properties/placement/browser slot and native Save/Open.
- [x] Phase 8E targeted automated checks: **6/6 passed** (geometry and normal/HiDPI
  sessions). No full-suite rerun is required for the final publication review.
- [x] User-reported manual Fedora KDE acceptance, recorded 2026-11-01:
  **Unified Extrude 7/7**, **Revolve New Solid 13/13**, **Revolve Add/Remove 15/15**;
  **35/35 total passed**.
- [x] Phase 8F: integration and documentation review; release labels aligned to
  v0.4.8. Ready for publication within this documented scope; publication itself
  remains a separate action.

Limits remain: Segment/Arc/Circle profiles only; one target; Add requires a
connected target and result; Remove refuses unchanged or empty material results
but can leave multiple solids in one Part. Revolve requires a coplanar axis and
same-side profiles, refusing crossing/pinched/self-intersecting sweeps. No healing,
advanced extrusion options, persistent feature links or Revolve Through All mode.

See [Extrude](EXTRUDE_PROFILE.md), [Revolve](REVOLVE.md),
[Revolve geometry](REVOLVE_GEOMETRY.md) and
[shared architecture](SHARED_MODELING_ARCHITECTURE.md).

## v0.4.9 — Cylindrical Move Face and certified boundary editing

- [x] Geometry-first cylindrical hole/boss movement from current analytic
  supports, connected face patches, adjacency and material occupancy, independent
  of creation metadata or feature history. Explicit lateral directions/angles,
  manipulator or numeric input and boss **Trim / Extend** reuse Command Panels.
- [x] Certified repeated open-notch/boundary-boss moves, independent features and
  local planar-neighborhood reconstruction preserve unrelated material. See
  [Move Face](MOVE_FACE.md), [local reconstruction](GEOMETRY_DRIVEN_MOVE_FACE.md),
  [open notches](OPEN_CYLINDRICAL_NOTCH_MOVE.md),
  [boundary follow-up](BOSS_BOUNDARY_FOLLOW_UP.md) and
  [repeated boundary bosses](REPEATED_BOUNDARY_BOSS_MOVE.md).
- [x] Certified diameter/height Pull and boundary Delete Face derive capability
  from current geometry; unsafe global cylindrical-offset paths are avoided.
  See [post-Trim Pull](PULL_AFTER_BOSS_TRIM.md),
  [Pull/Resize scope](PULL_RESIZE_GAPS.md), [Delete Face](DELETE_FACE.md) and the
  [reproduced planar/cylindrical crash correction](CRASH_03112026.md).
- [x] Phase 9F.1: Delete Face on certified sloped planar-rim cylindrical openings.
  Phase 9F.1B: normal movement of a certified planar face containing openings
  recomputes elliptical boundaries while cylinder axes/radii stay fixed. See
  [sloped-opening deletion](SLOPED_OPENING_DELETE_FACE.md),
  [planar opening movement](SLOPED_PLANAR_OPENING_MOVE.md) and
  [rotated-rim movement/Pull](ROTATED_RIM_CYLINDER.md).
- [x] Shared live preview, numeric input, Cancel, one-step cached Undo/Redo,
  Part identity/appearance/placement/browser continuity and native Save/Open.
  Phase 9E verifies confirmed-only Save and fresh editing after Open; history
  remains session-local. See [history/persistence](FACE_HISTORY_PERSISTENCE.md).
- [x] Existing integration validation: complete Release build passed; the single
  full CTest run initially passed **82/86**, followed by targeted corrections and
  passing results for **all 86 cases across those runs**. This is not one clean
  full-suite pass on every later commit. User-reported geometry/crash-phase
  desktop acceptance: **47/47 passed**. See the
  [integration review](V049_INTEGRATION_REVIEW.md) for dated scope and limitations.
- [x] Phase 9F.1B documented **5/5** focused passes. Phase 9F.2 corrects production
  panel positioning for asynchronous native/widget geometry and screen/DPR
  changes, with **8/8** focused passes, synthetic **100%, 125%, 150%, 200%** Qt
  screens and available single-monitor KDE/xcb verification. See
  [cross-screen HiDPI results](CROSS_SCREEN_HIDPI.md). These are existing results;
  roadmap conflict resolution does not rerun builds, tests or manual acceptance.
- [ ] Physical mixed-DPI multi-monitor acceptance: real KWin boundary/spanning
  behavior, decoration timing, focus, scale changes and hotplug remain pending.
  Native Wayland positioning, Windows/macOS and a standalone bundled distribution
  are not certified by this phase.

Implementation is complete within the documented analytic certificates; broader
blind/unproved closures, interacting or freeform geometry and reconstruction
outside numerical/topology budgets remain safe diagnostic refusals. Advanced
joint Pull/Resize and boss-transition extensions remain planned below.

### Original cylindrical-face requirements (Issue #51)

The following retains the original Workplane/Sketch-to-9A–9E rollout requirements,
including the boundary-policy design. These historical requirements are not a
claim of unrestricted implementation; the delivered scope and acceptance are
recorded above. Blind holes and uncertified analytic/Boolean extensions remain
future work.

- **Move Cylindrical Face:** extend direct face editing beyond existing
  planar Move Face and cylinder Pull/Resize. Translate a selected **internal
  cylindrical face (hole)** or **external cylindrical face (boss / cylindrical
  protrusion on a planar face)** laterally, perpendicular to its own axis, by
  manipulator or exact numeric input; preserve diameter, direction and height.
- **Reposition holes:** move the complete hole axis/inner wall and openings
  without changing the exterior Part or other features. Rebuild the adjacent
  planar faces and any affected edges to obtain a valid B-Rep solid.
- **Reposition bosses:** move a complete **attached cylinder on a face**,
  including its cylindrical mantle, cap and footprint on the support face, so
  the support face closes at the old location and opens at the new one. The
  cylinder remains attached to the Part, not a detached separate solid.
- **Boss boundary policy:** offer explicit **Trim / Extend** in the existing
  Move Face Command Panel. Trim clips against extended original exterior
  boundary surfaces; Extend preserves the complete translated cylinder and
  reconstructs connected supporting material. Allow legitimate topology changes,
  validate B-Rep and material connectivity, and refuse ambiguous/invalid results
  atomically without switching modes. Plan geometry, live preview and transaction/
  Save/Open tests in **9C–9E**, with no implementation during architecture **9A**;
  see the [phase 9 boundary reconstruction plan](CYLINDRICAL_MOVE_PLAN.md).
- Start with exact and tractable examples: a complete circular **through-hole
  in a block** and a complete circular **boss on a planar block face**.
  Subsequently consider blind holes, multiple features and more complex analytic
  Boolean B-Reps. Refuse ambiguous trims, collisions or invalid transitions
  atomically and preserve the original solid.
- Reuse CoCreate SolidDesigner/Modeling 2008 v16.0 selection/workflow as a
  reference, OpenDesigner's live preview, exact numeric input, OK/Cancel,
  Undo/Redo, native Save/Open and Part-placement handling.
- Add tests for moved holes **and** moved attached bosses, exact geometry,
  connected/manifold solids, unaffected faces, transformed Parts, safe refusal
  and GUI/history regressions. Plan this **after** Workplane (6B) and Sketch
  improvements, not as part of the current v0.4.2 delivery.

See [planned cylindrical-face move: holes and bosses](https://github.com/ProtonJeroen/OpenDesigner/issues/51).

## Planned — Advanced geometry-driven Pull/Resize and multi-face reconstruction

These are **known remaining capability gaps after v0.4.9 phase 9D.7D**, not
completed functionality. Apply the project-wide geometry-first, history-independent
B-Rep principle: recognize all faces from their current surfaces and topology
regardless of creation method, trims or neighboring geometry.

- [ ] **Independent-feature joint Pull:** allow compatible faces belonging to
  multiple distinct features on one or more Parts to be selected and resized
  together with an explicit, coherent operation policy; preserve each feature's
  geometric relationships and reject incompatible or ambiguous combinations safely.
- [ ] **Mixed cap/wall joint Pull:** support coordinated Pull/Resize of planar
  cylinder caps and cylindrical mantles in one selection, with well-defined
  diameter-versus-height behavior, direction, reference geometry and result
  reconstruction. Existing joint selection of split faces belonging to the
  same cap must continue to work.
- [ ] **Complex boss attachments:** reconstruct bosses supported by multiple,
  intersecting or otherwise complex neighboring faces rather than requiring
  simple planar stock interfaces. Preserve unrelated material and allow valid
  topology changes, with explicit refusal for uncertifiable cases.
- [ ] **Nonconstant-section boss caps and transitions:** extend support beyond
  constant-section cylindrical boss cap patterns; infer the actual geometric
  supports and boundaries and handle valid varying/oblique transitions without
  requiring primitive history or circular rim assumptions.
- [ ] Reuse shared B-Rep neighborhood, topology correspondence and independent
  material/volume certification for Move/Rotate/Pull/Resize/Delete. Preserve
  preview, numeric input, Cancel, Undo/Redo, Part identity and Save/Open.
  Add targeted geometry/session regressions and manual Fedora KDE acceptance
  for each independently scoped extension; avoid duplicating algorithms.

## Priority — Workplane, reference and Sketch geometry foundations (v0.5.3)

Priority decision (2026-11-12): **v0.5.2 = conical edge blends** (see below);
this Workplane, Axis, Point, Sketch and reference foundation moves to **v0.5.3**.

Agreed priority (2026-11-11): finish the current Fillet/Chamfer
acceptance first, then strengthen these foundations **before Sweep, Loft and
broader geometric alignment**. This is planned work, not an implementation claim.
Every new modeling tool must explicitly assess applicable Workplane, Axis, Point,
Sketch and projected-geometry references during design and acceptance.

- [x] Complete the planned Workplane activation, frame visibility, minimum
  extent and Move/Rotate preview improvements below. Keep camera alignment an
  explicit action independent of Workplane activation. (v0.5.3)
- [x] Share consistent target/reference picking and snapping for construction
  objects, Sketch entities and solid geometry. Support points, endpoints,
  centers and unambiguous intersections/relevant curve points; state each
  operation's supported reference types explicitly. (v0.5.3: `References`
  resolver and `CadViewport::pickReference`, used by Move Face direction and
  construction role picking; see [Workplane references](WORKPLANE_REFERENCES.md).
  Other commands, e.g. Rotate/Align Face axes and Revolve axes, still use their
  own pickers and migrate later.)
- [x] Resolve directions, axes and positions in world coordinates after Part
  and Workplane transforms, including references from other Parts/Workplanes.
  Integrate the planned Move Face geometric-direction controls below. (v0.5.3)
- [ ] Extend Sketch geometry to **ellipses and elliptical arcs**, including
  editing/trimming and downstream profile construction; existing ellipse
  drawing alone does not establish complete modeling support.
- [ ] Preserve **exact projected curves** where representable, including
  elliptical and spline/B-spline results from solid edges. Define supported
  projection modes and clear diagnostics for ambiguous/degenerate results.
  Do not silently replace exact curves with polyline approximations.
- [ ] Add **2D multipoint interpolating splines** on a Workplane: initially
  curves passing through supplied points, with point insertion, movement and
  removal, and open/closed modes. Define closure and tangent behavior.
  Control-point B-spline editing is a separately scoped follow-up.
- [ ] Extend trimming, connectivity, closure/self-intersection diagnostics and
  the shared certified Profile Builder for supported mixed contours containing
  lines, arcs, circles, ellipses/elliptical arcs and spline curves, including
  holes and disjoint regions where certified.
- [ ] Carry supported curves through Extrude and Revolve and subsequently
  Sweep/Loft; display-only support is insufficient. Document operation-specific
  limits and refuse unsupported profiles atomically with useful diagnostics.
- [ ] Preserve exact geometry, reference coordinates and editability through
  duplication, transforms, native Save/Open and Undo/Redo, with focused
  geometry/session regressions and manual acceptance.
- [x] Evaluate geometric references at operation time without introducing
  persistent parametric dependencies; associativity is a separate future scope.
  (v0.5.3: stale/deleted/hidden references are refused, never rebound.)

## Next milestones

- v0.5.5: advanced Sketch curves — **implemented and merged** (PR #76);
  7/7 user-reported manual acceptance categories passed; 110/110 Linux CI
  tests passed. Known limits of projected coefficient B-splines, interactive
  Trim/Extend and elliptical/spline intersection-based Overdraw remained at that
  release; see the scoped v0.5.6 implementation below.
- **v0.5.6: interactive Trim, Extend and exact Overdraw — merged** (PR #78,
  locally available `origin/develop` at `98ed414`). Historical manual checklist
  entries below remain unverified here; merging alone is not evidence that every
  manual/platform acceptance category passed.
- **v0.5.7: shared geometry-first B-Rep reconstruction foundation**
  for Move Face, Rotate Face, Pull/Resize and Delete Face, including complex
  extruded ellipse/spline profiles and holes; consolidate proven specialized
  reconstruction paths without reducing certified coverage. **Merged into `develop`
  by PR #79** (squash commit `fb370e5`, 2026-11-23): shared infrastructure, scoped
  ellipse/obround/no-hole spline cap Move, P1/P2 and F2.9G.5A stacked-cylinder seam
  unification are on `develop`. v0.5.7 is still unreleased and its acceptance and
  release gates below remain open; a merged foundation is not a completed milestone.
- **v0.5.8: native Wayland rendering** (W1-W3e): Qt6::OpenGLWidgets plus the pinned
  Open CASCADE egl-gles kernel behind `-DOPENDESIGNER_ENABLE_NATIVE_WAYLAND=ON`, with
  the GLX desktop path kept as the default build. Delivered in the worktree on
  `feature/v0.5.8-native-wayland`; not committed or merged yet. See the delivered
  section below.
- **v0.6.0: advanced Hole Editing** on current B-Reps, regardless of whether
  the opening originated from Sketch/Remove Material, Boolean or STEP import.
- Sweep (including 3D spline paths), then Loft, after the interactive curve
  editing and B-Rep reconstruction foundation is sufficiently validated.
- Broader cylindrical-face movement (holes and bosses) beyond the certified
  v0.4.9 scope, coordinated with v0.5.7–v0.6.0.
- Assemblies, exact geometry-based alignment and 3D copilot.
- STEP, IGES, STL; subsequently GLB/glTF and FBX import/export.
- Cross-platform desktop packaging; initial iPadOS/Android mouse-and-keyboard
  technical builds, then opt-in touch/stylus mode.

Version 0.5.6 is the last released milestone and the version declared in `CMakeLists.txt`.
The v0.5.7 foundation is merged into `develop` at `fb370e5` by PR #79 but remains an
unreleased development milestone, and v0.5.8 remains planned. All retain the geometry-first,
current-B-Rep and conservative-certification principles. No milestone number or capability
target is reassigned by this status update.

### Scheduling boundaries and decisions (2026-11-15)

- The original v0.5.7 checklist covers Move, Rotate, Pull/Resize and Delete on
  broader mixed profiles and holes. Completed scoped axial Move Face work does
  **not** close that checklist. Proposed resolution: retain the open requirements
  and define explicit release acceptance before declaring v0.5.7 complete; any
  narrower release or carry-over requires a separate decision, not an implicit
  move to v0.5.8.
- Preserving an existing hole during cap translation (v0.5.7) is distinct from
  independently recognizing, moving, resizing or deleting that hole (v0.5.8).
  One- and two-hole spline extrusions remain v0.5.7 work; advanced Hole Editing
  keeps its established v0.5.8 assignment.
- The v0.5.0 Fillet/Chamfer heading records the delivered creation foundation,
  not completion of its broader multi-edge/advanced checklist. v0.5.1/v0.5.2
  circular/conical scopes remain as recorded. Elliptical/spline/variable-radius
  and general imported-transition increments have no agreed release number.
  Proposed resolution: scope and assign those increments explicitly against the
  shared foundation, while retaining v0.5.8 and Sweep-before-Loft ordering until
  a priority/version decision is approved.
- The earlier v0.5.3 curve-foundation list records original requirements;
  bounded ellipses/2D splines were delivered in v0.5.5 and interactive exact
  editing in v0.5.6 within their documented limits. This does not complete
  arbitrary projected/freeform curves or the **3D spline paths** required by
  Sweep. Preserve Workplanes, Axes, Points and live geometric references as
  foundations for all later commands, including assemblies/alignment.
- Assemblies/Structure Browser and geometric alignment remain future work.
  STEP/IGES/STL precede the planned GLB/glTF/FBX exchange increments. Desktop
  Linux/Windows/macOS packaging and validation, initial iPadOS/Android technical
  builds, and optional cross-platform touch/stylus mode retain their existing
  scopes below; desktop controls remain available.

### Scheduling decision (2026-12-30)

- **v0.5.8 is assigned to native Wayland rendering** (W1-W3e). It is a platform
  and rendering-backend milestone rather than a modeling capability, and it unblocks
  Wayland-first desktops (Fedora KDE) that the GLX-only path cannot serve.
- **Advanced Hole Editing moves from v0.5.8 to v0.6.0.** Its checklist below is
  unchanged and remains fully open; only the release number is reassigned. This
  supersedes the 2026-11-15 note that Hole Editing "keeps its established v0.5.8
  assignment"; the distinction that cap translation preserving a hole is v0.5.7 work
  while independent hole recognition and editing is not still holds.
- Sweep-before-Loft ordering, assemblies/alignment and the packaging/tablet scopes
  keep their existing assignments.

## v0.5.6 — Interactive Trim, Extend and Exact Overdraw

- [x] **Trim:** click an unwanted span of a segment, circular/elliptical arc,
  circle/ellipse or certified spline; preview exact remaining portions and
  confirm one SketchChange. Periodic seams and directed traversal are preserved.
  Interpolating fragments become exact coefficient B-splines without refitting.
- [x] **Extend:** select the endpoint and an explicit boundary; extend exact
  line/conic support to a unique certified crossing. Coefficient B-splines can
  reveal only their existing knot domain. Unsupported extrapolation is refused.
- [x] **Overdraw:** extend the existing finite-piece graph to exact ellipses and
  supported B-splines. Split at certified intersections and common-support
  endpoints, preserve traversal, and reuse existing Profiles without duplicates.
- [x] Validate exact oblique circle-to-ellipse projection through the existing
  SketchProjection path, including axes, transformed placement and reversal.
  Projection geometry remains independent of its source; no tessellation is used.
- [x] Reuse Profile Validation intersection adapters/certification through a small
  geometry-only SketchCurveOperations layer. Distinguish crossings, tangencies,
  overlaps and unresolved geometry without loosening 1e-7 Sketch or applicable
  1e-6 certification tolerances.
- [x] Reuse existing picking, Sketch sessions, blue preview, OK/Cancel,
  Undo/Redo and native persistence. Add focused geometry and real-click session
  coverage at normal/200% Qt scaling, including command cleanup and role/ID reuse.
- [x] Accept bounded nonrational coefficient B-spline Profile fragments of degree
  at most 3, with exact polynomial area integration and existing wire/face checks.
  Focused coverage includes mixed contours, holes and disjoint regions.
- [ ] Manual Fedora KDE/Wayland acceptance at 100% and 200% remains **pending**.
  Automated xcb sessions do not replace this checklist or certify every downstream
  Extrude/Revolve case.

**Remaining limits:** one Trim or Extend operation per confirmation; tangential,
ambiguous and uncertifiable geometry may be refused atomically. No invented
spline extrapolation. Rational, higher-degree and whole closed coefficient
B-spline Profiles remain unsupported. B-spline overlap requires exact support
proof, not sampled similarity. Partial Profile Overdraw reuse retains complete
original Profile entities, including portions outside the selected route; these
may prevent later profile construction. Source tails are never silently removed.
Existing v0.5.5 curve editing remains available.

See [Trim](INTERACTIVE_TRIM.md), [Extend](INTERACTIVE_EXTEND.md),
[exact Overdraw](EXACT_OVERDRAW.md) and the consolidated
[Fedora KDE/Wayland acceptance checklist](V056_KDE_ACCEPTANCE.md).

## In progress — v0.5.7 Shared B-Rep Reconstruction Architecture & Advanced Face Editing

**Architectural priority:** new Sketch curves or solid types must not require
five independent direct-modeling implementations. Introduce a shared, geometry-
first reconstruction infrastructure reused by Move Face, Rotate Face,
Pull/Resize and Delete Face. It must operate on the current B-Rep, independent
of original primitives, Sketch/Extrude history and imported provenance. This
is a staged, conservative capability target: no claim that every arbitrary
freeform or multi-shell B-Rep can be modified.

### Merged state on develop (PR #79, 2026-11-23)

PR #79 squash-merged `feature/v0.5.7-shared-brep-reconstruction` (head `63ff9a6`) into `develop`
as `fb370e5` on 2026-11-23. The merge carried the complete build closure the branch needed: the
shared modules `BRepTopology`, `BRepCertification`, `BRepMeasurement`, `BRepInvariantSupport`,
`BRepInvariantExtrusion`, `BRepTiming` and the provisional pipeline
(`BRepProvisional*`, `ProvisionalBoxPreview`, `ProvisionalPlanarClearance`,
`BRepSweepClearance`, `BRepSweepConstruction`), their `CMakeLists.txt` targets,
test sources, synthetic fixtures and the design documents referenced from this roadmap.
Branch commit `46d2f9b` did not build from a clean checkout; the merge added the sources,
headers and CMake registrations it had left uncommitted.

Delivered with the merge:

- [x] **F2.9G.5A — construction-independent stacked cylinder seams.** A certified
  planar Move Face releases only the seam edges that `stackedCylinderSeams` proves
  share a carrier: 64-ulp axis/location/radius identity, same material side through
  `cylinderMaterialSide` instead of raw `TopoDS_Face` orientation, full-width abutment
  and a circular seam on the axis inside the moved Face's original plane. The obround
  with two holes reaches 8 Faces / 4 cylinders / 0 seams whether the holes are in the
  extruded profile or added by a separate Cut. Originally gated by `stackedCylinderMergeSupported`
  (`OCC_VERSION_HEX >= 0x070900`) because `ShapeUpgrade_UnifySameDomain::IntUnifyFaces` loops on
  OCCT 7.6.3; that gate was retired with the OCCT 7.9.3 minimum kernel policy below, so the merge
  now runs on every supported kernel. Manual DellJV
  Fedora KDE acceptance **PASS** for newly constructed obround models; legacy `.odc`
  compatibility **not tested**.
- [x] **Test-harness repairs.** The four Move Face failures recorded in
  `docs/FAST_DIRECT_MODELING_CERTIFICATION.md` (`cylindrical-move-face-boundary`,
  `sloped-planar-opening-move`, `cylindrical-open-notch-sessions`,
  `cylindrical-move-face-recognition`) were repaired inside PR #79: awaits for the
  300 ms planar numeric-preview debounce, a shared RAII `UnsavedPromptGuard` in
  `MainWindowTestHelpers.h` that answers the blocking "Unsaved changes" prompt with
  Discard, locale-independent decimal literals in `EdgeBlendSessionTest`, a
  `compound()` copy fix in `BRepCertificationTest` that stopped clearing the caller's
  `Free` flag, and one production fix in `CadViewport::movePartSnapshot` that
  serializes a `BRepBuilderAPI_Copy` and re-carries the seven root shape flags. No
  assertion, message, tolerance or timeout was weakened. Residual risk recorded in the
  merge message and still open: `BRepMesh_IncrementalMesh` clears `Checked` on subshapes
  without changing geometry, so tessellation between the two
  `moveSourceUnchanged()` snapshots can still read as a source change.

CI evidence, re-read from GitHub Actions in this session:

| Scope | Result |
| --- | --- |
| PR #79 head `63ff9a6`, run `45071533024` | success, `100% tests passed, 0 tests failed out of 142`; `rotation-pivot` (#51) `Passed 58.35 sec` |
| `develop` `fb370e5`, run `45172009344` | **failure**, `99% tests passed, 1 tests failed out of 142`; `rotation-pivot` (#51) `***Timeout 60.03 sec` |

`git diff --name-only fb370e5 63ff9a6` is empty: the two trees are byte-identical, so the
`develop` failure is **not attributable to a code change in the merge**. `rotation-pivot`
passed in 58.35 s against its 60 s `TIMEOUT` on the green run, so it sits within ~1.7 s of
its budget and is a flake risk, not a v0.5.7 capability claim. Re-running CI or raising that
test's budget is a test-registry decision outside this documentation task.

Test registry reconciled against `CMakeLists.txt` on `fb370e5`: there are 144 `add_test(`
calls, and the `foreach(blend Fillet Chamfer)` loop at line 486 registers two names
(`Fillet-geometry`, `Chamfer-geometry`), so 145 test names exist statically. Three are
configure-time gated and absent from the CI image: `command-panel-cross-screen` (Qt ≥ 6.11,
line 211), `experimental-whole-section-lines` (Boost.Multiprecision headers, line 130) and
`move-face-box-shadow-observation` (`OPENDESIGNER_ENABLE_BOX_SHADOW`, default `OFF`, line 550).
That yields the 142 CI tests; the local Fedora suite recorded in `docs/LOCAL_AI_PROGRESS.md`
section 7 registered 144, i.e. only the development-only Box observer test was absent there.
Of the 145 names, 118 set a `TIMEOUT` and **27 do not** — among them `brep-support-topology`,
`construction-geometry`, `reference-geometry`, `selection-contours`, `sketch-snapping`,
`Fillet-geometry` and `Chamfer-geometry`. A test without `TIMEOUT` inherits CTest's 1500 s
default, so
`rotation-pivot`'s 60 s ceiling comes from the shared `set_tests_properties` list at line 295,
not from a per-test entry.

### Scoped implementation and acceptance status (2026-11-15)

This ledger describes the approved work on the feature branch, **not a shipped
release or general freeform capability**. The broader requirements below remain
open wherever their full operation/geometry scope is not yet certified.

- [x] **Shared topology/support infrastructure:** SupportDescriptor and
  TopologyIndex retain exact carriers, trims, oriented edge uses, inner wires
  and adjacency. Existing BRepReconstruction remains the one reconstruction
  engine; no parallel command or transaction system.
- [x] **Shared certification/correspondence and measurement:** BRepCertification
  and BRepMeasurement consolidate validity, closure/manifold policies,
  material-set comparison, protected regions and trimmed-Face correspondence,
  including bounded invariant spline supports. Carrier identity is not trimmed
  region identity; split/merge/removal/new/ambiguous cases remain distinct.
- [x] **Elliptical extrusion Move Face:** certified axial cap growth/shortening,
  including the central cylindrical through-hole case; automatic and user
  manual acceptance reported. This does not enable arbitrary cap rotation.
- [x] **Obround extrusion Move Face:** exact straight/circular outer boundary,
  circular through-hole and 30-degree rotated Workplane geometry passed
  automatic and user manual acceptance, using the existing local planar route.
- [x] **No-hole spline extrusion Move Face:** Phase 5B.3 approved with focused
  geometry/session acceptance, exact cubic coefficients/knots, growth/shortening,
  placement, material occupancy, history and persistence. No broad manual/CI or
  arbitrary B-spline-surface acceptance is inferred from this scoped approval.
- [x] **P1:** remove duplicate successful planar menu availability validation
  within one synchronous call; command startup still validates current geometry.
- [x] **P2:** session-local reuse of an already certified planar Face-normal Move
  preview on identical OK. Exact source/candidate/Face/frame/input/options guards
  and invalidation are retained; reference-driven, blend and cylindrical-feature
  operations keep full confirmation. No persistent/global modeling cache.
- [x] **P3A:** individual Boolean/copy/integration analysis completed; eight
  repeated spline Face-pair Commons within correspondence invocations measured
  at 106–121 ms. Independent 3D material certificates must remain.
- [ ] **P3B optimization and review:** scoped implementation and focused checks
  completed; **automated sign-off evidence complete, spline sign-off round still
  pending** (see the P3B sign-off acceptance record below; the PR #88 physical round
  covered the F2.9G.5A obround-document item but not the spline scenario families).
  Each identical **ordered, oriented,
  trimmed Face pair** is evaluated once per correspondence invocation, retaining
  coverage, region, split/merge, ambiguity and error checks. The synthetic spline
  trace has 26 → 18 Booleans and 8 → 0 within-invocation repeats; observed preview
  medians are 1624 → 1482 ms, not a general speed guarantee. No unrelated ellipse
  Boolean, tolerance or material-certificate optimization. Reuse is now proven on the
  production spline Move Face route by `move-face-spline-correspondence-reuse`, and
  its scope boundary — analytic Move Face and Delete Face keep their current, table-less
  coverage path — by `move-face-correspondence-scope`. See
  [P3B evidence](P3B_CORRESPONDENCE_REUSE.md).
- [ ] **Spline with one circular through-hole:** next separately approved
  synthetic geometry/eligibility, exact support and material regression stage.
- [ ] **Spline with two separate circular through-holes:** subsequent stage;
  prove both remain open and unchanged, including rotated Part/Workplane frames.
  No implementation is authorized merely by this roadmap entry.
- [ ] **v0.5.7 release validation and CI:** review scoped changes, compatibility
  and safe refusals; required manual desktop/HiDPI acceptance and release CI
  remain pending. Focused test passes are not a full-suite or cross-platform claim.

Current refusal boundaries: the spline path requires exact bounded linear-
extrusion carriers with eligible nonperiodic, nonrational B-spline bases of
degree at most 3, planar/regular certified sections, consistent finite rectangular
trims, a complete invariant boundary, one selected unsplit planar cap and no
holes. A single closed/periodic basis segment, collinear bases awaiting analytic
plane canonicalization, and nonmonotone/discontinuous or otherwise unproven
bases remain refused; a closed contour assembled from supported open segments
is a different supported case. Rational/higher-degree bases, generic
Geom_BSplineSurface equivalents, unproven knot-insertion/degree-elevation
correspondence, inconsistent axes, nonrectangular/ambiguous trims, non-axial
spline edits and collapsed/inverted heights remain unsupported. General cap
rotation, spline Pull/Resize/Delete and arbitrary freeform reconstruction are
not enabled by the Move Face acceptance. Existing analytic/blend operations
retain their own certified scopes. Unsupported or numerically uncertifiable
results refuse atomically; no feature is healed away to obtain acceptance.

Keep the existing 1e-6 topology ceiling, material/region tolerance policies and
1e-12 adaptive integration precision. Equal volume never proves equal material.
Reuse the existing previews, references, history, Part identity and native .odc
persistence; native/imported source labels cannot establish geometric eligibility.
Details: [shared B-Rep architecture](SHARED_BREP_RECONSTRUCTION.md),
[P1/P2](MOVE_FACE_STARTUP_TIMINGS.md), [P3A](PREVIEW_BOOLEAN_CERTIFICATION_ANALYSIS.md).

### Reusable reconstruction pipeline

- [ ] **Recognition:** identify the actual selected Faces/Edges, underlying
  planes/cylinders/cones/ruled/extruded/elliptic and supported B-spline surfaces,
  orientations, trims, inner wires, material side and adjacency. Separate the
  user operation's intent from reconstruction mechanics and feature provenance.
- [ ] **Affected neighborhood:** derive the minimal support and topology region
  affected by a change, including adjacent curved walls, holes, blends, and
  nearby boundaries. Preserve unselected material and other features.
- [ ] **Surface transformation and intersection:** move/rotate/offset/resize or
  remove the selected support; construct intersections with surviving or
  suitably extended neighboring supports using exact OCCT curves/surfaces
  where certifiable, including oblique trims; never silently polygonize.
- [ ] **Topology reconstruction:** rebuild valid wires, bounded Faces, shells
  and solids; permit certified face splits, merges and disappearance; map
  surviving topology to source geometry for selection, identifiers, appearance
  and later edits. Refuse ambiguous alternatives rather than guessing.
- [ ] **Independent material/shape certification:** check B-Rep validity,
  orientation, manifold closure, tolerance, volume/material occupancy,
  unchanged regions and operation-specific geometric intent. No broad,
  uncontrolled shape healing or relaxation of established tolerances.
- [ ] **Shared transaction adapter:** all four command families reuse the
  existing blue candidate preview, exact numeric/geometry-reference input,
  Cancel/OK, history and native persistence. Failed or unsupported operations
  leave model, identities, references and Undo history unchanged.

### Consolidation and required regression geometry

- [ ] Audit existing `BRepReconstruction`, `MoveFaceGeometry`, cylindrical
  hole/boss adapters, conical/blend recipes, Rotate/Delete paths and
  `ModelingOperation`. Identify transferable algorithms and duplicated
  recognition, adjacency, certification and topology-mapping logic; migrate
  incrementally with compatibility tests instead of wholesale rewrites.
- [x] Independently test each supported operation on equivalent current B-Reps
  from different creation routes (Sketch Extrude/Remove Material, Booleans,
  imported B-Reps when available), without reliance on feature-history tags.
  Delivered as the `source-independence-*` matrix: 8 scenario legs plus 8 HiDPI
  legs, 91 pinned cells, 1244 assertions, each cell comparing certified
  geometric outcomes rather than internal OCCT topology.
- [ ] Include five synthetic scenario families: (1) six-face box;
  (2) cylinder with/without a hole; (3) elliptical extrusion;
  (4) rounded extrusion with an inner cylindrical hole on oblique Workplanes
  matching the user-reported case; (5) spline-profile extrusion with multiple
  inner wires. Exercise Move Face, Rotate Face, Pull/Resize and Delete Face,
  and distinguish independently certified results from precise safe refusals.
  Families 1-4 and a no-hole spline extrusion are covered by the matrix;
  spline profiles with one or more inner wires stay open in the stages above,
  so this item remains open until those families are covered.
- [x] Guard transforms, duplication, reversed edges, different Workplanes,
  HiDPI selection, Save/Open, Undo/Redo, stale references and failure atomicity.
  Track coverage *by operation and geometry family*, not a single feature-wide
  PASS label; avoid promising unsupported general spline-surface reconstruction.
  Reported per cell with its verdict and refusal reason by the matrix legs
  `primitives`, `extrusions`, `blends`, `revolutions`, `booleans`,
  `persistence`, `transforms` and `refusals`. The physical HiDPI and desktop
  acceptance below is a separate, still-pending gate.
- [ ] Retain all previously certified special-case behavior while extracting
  reusable infrastructure. Any dropped case is a regression and must be fixed
  before declaring the migration done.
- [ ] Manual Fedora KDE/Wayland acceptance at 100% and 200%, especially on the
  user's rounded extrusion/hole and rotated Workplane reproduction.

**Source-independence regression matrix (2026-11-28, branch
`feature/v0.5.7-source-independent-regression-matrix`).** `tests/SourceIndependenceTest.cpp` drives
the real command sessions on equivalent current B-Reps built by different routes (primitives,
profile extrusions on a rotated Workplane, in-app extrusion versus imported B-Rep, obround
prism/assembled/Boolean, revolved tube versus Boolean tube, `BRepAlgoAPI_Cut`/`Fuse` versus
direct OCCT, native `.odc` Save/Open, placed/rotated/duplicated Parts, reversed orientation,
stale references, hidden Parts). 16 registered CTest legs (`source-independence-<leg>` and
`…-hidpi`), 91 cells, 1244 assertions (corrected from the 1184 printed here earlier:
the per-leg sums measured on 2026-12-01 are 230 primitives + 264 extrusions + 154 blends
+ 150 revolutions + 163 booleans + 88 persistence + 136 transforms + 59 refusals = 1244,
matching `docs/LOCAL_AI_PROGRESS.md` section 16.6), 0 failures locally at `QT_SCALE_FACTOR=1` and `2`.
Equivalence is asserted through `BRepCertification`/`BRepReconstruction` (validity, 1e-6
tolerance ceiling, analytic volume, 343-point material occupancy, preserved unaffected face)
plus byte-exact stamps only for Undo/refusal atomicity. The matrix is evidence for the
automated gates above; it does **not** close the manual Fedora KDE/Wayland or physical-HiDPI
items, and it does not certify the operations listed as refusals below.

Refusal boundaries the matrix pinned as current behaviour (documented, not fixed):
tangent-Fuse Boolean obround source tolerance 3.688e-05 exceeds the 1e-6 ceiling, so Move
Face on that route refuses; a reversed-orientation solid refuses instead of being
normalised; a hidden Part refuses **silently**, with no status message; cylindrical walls
carrying circular Fillets refuse until the Fillet is removed; elliptical caps refuse Pull
("adjacent support changes cross section"); a toroidal transition without a certified
Fillet recipe refuses Move Face and Pull; Rotate Face needs an axis in the face plane,
and only straight-edge picking (mouse-driven) or a world axis is offered headlessly.
Delete Face on a hole or bore wall **fills** it (volume grows by the bore volume) on the
obround and tube fixtures; that is the current certified semantics, asserted as such.

### PR #84 manual acceptance round and the D2 HiDPI blocker (2026-11-29)

PR #84 (source-independence regression matrix, OCCT-gated cylinder wall Pull cell) was
**manually merged by the maintainer** as `d1f8733` on `develop`. The acceptance round ran
on Fedora KDE against the freshly built GUI at `0c7bae2`: **15 PASS, 2 FAIL, 1 SKIP**.

| Test | Result |
| --- | --- |
| A1 current branch and GUI build | PASS |
| A2 application startup | PASS |
| B1 Move Face on primitive | PASS |
| B2 Move Face on extrusion | PASS |
| B3 Move Face on obround with two holes | PASS |
| B4 Move Face on Boolean geometry | PASS |
| B5 Rotate Face using rotated Workplane sketch line | **FAIL** |
| B6 Cylindrical Pull after Move Face | PASS |
| B7 Delete Face preserving unrelated hole | PASS |
| C1 sequential Undo/Redo | PASS |
| C2 Save/Open and subsequent modeling | PASS |
| C3 real legacy `hole.odc` compatibility | PASS |
| C4 translated and rotated Parts | PASS |
| C5 duplicated Parts | PASS |
| D1 selection and manipulators at 100% | PASS |
| D2 physical KDE HiDPI at 200% | **FAIL** |
| D3 multi-monitor command panel | SKIP |
| D4 mouse-driven Rotate Face axis selection | PASS |

**D2 — release blocker; fix implemented, physical acceptance pending.** At physical KDE
display scaling of 200% the Qt interface scales correctly but the OCCT viewport paints only
the lower-left quarter of the widget; the rest is black. Root cause: `CadViewport::initializeViewer()`
declared the `Aspect_NeutralWindow` in Qt logical pixels while Qt/xcb creates the drawable and
its GLX framebuffer at logical size x `devicePixelRatioF()`, so OCCT set a GL viewport of the
declared size inside a larger framebuffer. 24 `MoveTo` sites fed logical coordinates into
device-pixel space and 35 `Convert`/`ConvertWithProj` results were consumed as logical.
Implemented on `fix/v0.5.7-hidpi-viewport-framebuffer-size` (baseline `d1f8733`, **PR #85**
`https://github.com/ProtonJeroen/OpenDesigner/pull/85`): the neutral
window is declared in device pixels by `CadViewport::syncViewportWindow()` from
`initializeViewer()`, `paintEvent` and `resizeEvent`, and one adapter block in `CadViewport`
(`pickAt`, `projectLogical`/`unprojectLogical`/`unprojectRayLogical`, `worldLengthForPixels`,
`devicePixelTolerance`, `panViewBy`, `startViewRotationAt`, `rotateViewTo`) is the only place a
logical<->device conversion happens — the raw `MoveTo` sites are down to 2 and the raw
`Convert` sites outside `CadViewport.cpp` to 0. Qt widget and Command Panel placement stays
logical. `tests/ViewportPixelScalingTest.cpp` adds **9 always-registered legs** (DPR 1 and DPR 2)
plus one opt-in physical framebuffer leg behind `-DOPENDESIGNER_ENABLE_HIDPI_FRAMEBUFFER_TEST=ON`,
because the CI runner has no GLX for rendered-pixel validation (documented in
`docs/CROSS_SCREEN_HIDPI.md`). Measured locally on OCCT 7.9.3 / Qt 6.11.2: 9/9 PASS at both
ratios, and two mutation checks confirm the legs fail when the window declaration or the pick
aperture is reverted. The defect predates PR #84 and PR #79: the HiDPI legs never read rendered
pixels and picking was self-consistently wrong. **D2 stays open** until the maintainer re-runs
the physical 200% round on the fix branch; automated legs are not acceptance.

**CI on PR #85 (measured, OCCT 7.6.3 / Qt 6.4.2).** Base `develop` run `46250973365`: **160/160 PASS**.
Head `8b292cc` run `46298528563`: **168/169**; head `e41809b` run `46298597680`: **167/169**. The two
failing legs were second-order effects of the fix, not of the original defect, and all four
`viewport-pixel-scaling-*-hidpi` legs were green on every run. `sketch-curve-workflows-hidpi` failed
because the picking aim was quantised to whole logical pixels: the edge point projects to raw
device pixel `2087,439` at ratio 2.0, the test rounded the logical `1043.5` to `1044` and the pick
re-derived `2088`, one device pixel off, which flips a silhouette pick to the adjacent face on the
CI toolchain. `source-independence-extrusions-hidpi` exceeded its 60 s bound (46.85 s against the
27.65 s baseline) because the corrected render paints the whole device-pixel framebuffer instead
of the pre-fix quarter-frame. Both fixed in `46fe692`: `CadViewport::pickAtF` preserves Qt 6's
fractional cursor position, and the CTest bounds were rebalanced (heavy `-hidpi` legs 120 s) with
no assertion, tolerance or scenario changed. Post-fix local suite **171/171 PASS** in 1007.13 s. Run `46311927665` on head `46fe692`
is **168/169**: the extrusions leg is green, `sketch-curve-workflows-hidpi` is not, and
run `46315747974` (head `f856928`) shows the aim is now exact (`aimDevice=2116,455
projected=2116,455`). The remaining failure is a pre-existing test fragility the fix
exposed, not a coordinate defect: which candidate wins a pick at a face-on silhouette
is decided inside OCCT, and a measured sweep across the projected edge midpoint returns
the edge from -0.4 mm to +0.4 mm on OCCT 7.9.3 but the edge-on side face from -0.2 mm
to +0.4 mm on OCCT 7.6.3. The single-point assertion passed on `develop` only because
its rounded aim landed one device pixel off the exact projection. Head `1acf61e`
replaces it with two version-independent assertions — `FACE` and `EDGE` modes re-activated
on the part, and an `EDGE` pick inside ±0.6 mm of the projected edge with none 5 mm
away — recorded in `docs/CROSS_SCREEN_HIDPI.md`. Run `46324115852` on head `1acf61e` is
still **168/169** with `bandOffset=99.000000`: the 0.25 mm sweep never lands on the narrow
window where 7.6.3 lets the edge win. Head `7b5385c` samples every 0.1 mm across ±0.6 mm,
which puts -0.4 mm on the grid for 7.6.3 and covers the -0.4 mm .. +0.4 mm band on 7.9.3. CI
run `46328137074` on head `7b5385c` is **169/169 PASS, 0 failed**, Total Test time 1359.54 s
(job wall 31m37s, `--log-failed` empty) — the first fully green CI on the branch, 160 base legs
plus the 9 new pixel-scaling legs. Local suite on the same head: **171/171 PASS** in 1034.79 s.

**B5 — open, deliberately not implemented in this task.** A straight Sketch line drawn on
a rotated Workplane cannot be selected as the Rotate Face axis, while an existing straight
Part edge can (D4 PASS). Decision recorded for the implementation: the selected reference
must represent the **actual** rotation axis, so no implicit projection of the axis onto the
target face plane; the current in-plane restriction stays, with an explicit,
understandable refusal for unsupported axes. Roadmap follow-ups: arbitrary 3D axes, offset
axes and axes defined by two points.

**D3 — still SKIP**, pending the physical multi-monitor round described above.

**B7 PASS is not proof** that the previously documented Delete Face defects are resolved:
Delete Face on a hole or bore wall still **fills** it (volume grows by the bore volume) on
the obround and tube fixtures, asserted as current certified semantics in the matrix.

### PR #85 merged and the physical HiDPI acceptance round (2026-11-30)

PR #85 "fix(v0.5.7): declare the OCCT viewport window in device pixels (D2 HiDPI blocker)"
was merged **manually by the maintainer** at `23b900f` (squash of head `68d8755`, base
`d1f8733`). CI on the PR head `68d8755`: **success** (run `46362622478`, job wall 31m37s).
The post-merge run on `23b900f` was still in progress when this was recorded; it is not
claimed green here.

Physical acceptance on the maintainer's Fedora KDE/Wayland desktop, OCCT 7.9.3, GUI built
from `68d8755`: **12 PASS, 0 FAIL, 1 SKIP** — H1.1/H1.2 baseline, H2.1-H2.5 at 200%,
H3.1-H3.3 at 125/150/175%, H4.1 window resizing, H4.2 dynamic scaling without restart,
H4.3 mixed-DPI multi-monitor **SKIP** (no second monitor). Full table in
`docs/CROSS_SCREEN_HIDPI.md`.

**D2 is resolved for the validated Fedora KDE/Wayland environment**: the lower-left-quarter
viewport defect no longer reproduces at 100%, 125%, 150%, 175% or 200%. The FAIL row in the
2026-11-29 acceptance table above is kept as history.

Not claimed as passed: mixed-DPI multi-monitor (SKIP), SpaceNavigator (SKIP), the opt-in
`viewport-pixel-scaling-framebuffer` leg (not executed), the Windows `WNT_Window` path
(not validated) and macOS (not validated). **D3 therefore stays SKIP** — the multi-monitor
round has still not been run.

**B5 — was still open at this point.** PR #85 closed the D2 pixel defect; it did not touch Rotate Face axis
selection. The proposal for B5 (Sketch lines, Construction Lines and Construction Axes as
rotation references, reusing the Revolve axis-selection infrastructure and
`Construction::resolve`) is prepared separately and has not been implemented; the
architectural decision above stands. B5 is implemented on
`feature/v0.5.7-rotate-face-reference-axis` — see the section below.

### B5 Rotate Face reference-axis selection (2026-12-01, implemented; accepted — see the PR #86 round below)

**Scope closed.** Rotate Face can now take its axis from an explicitly selected
geometric reference instead of only a straight edge of the target face or a World
X/Y/Z preset: a straight edge bordering the target face, a straight Sketch line
(including one drawn on a rotated Workplane), a Construction Line, and a
construction Axis, plus the existing World X/Y/Z presets. Implemented on
`feature/v0.5.7-rotate-face-reference-axis` (base `23b900f`, post-merge develop).

**Two semantics, deliberately kept apart.** The World X/Y/Z presets are *direction*
presets: their direction is projected onto the target face plane and the axis is
positioned at the face centre. That is long-standing behaviour, kept unchanged for
backward compatibility. An explicitly selected geometric reference is used exactly
as `Construction::resolve` returns it: the reference's own position and direction,
with no projection, no relocation and no repositioning. A reference that is not
in the plane of the target face is refused with an actionable message rather than
repaired, so the in-plane restriction stays and the selected reference remains the
actual rotation axis.

**Architecture reused, not duplicated.** `Construction::resolve` is the single
resolver for every geometric reference (Part edge with its instance placement,
Sketch shape with its Workplane frame, construction frame). The Revolve picker's
presentation-activation pattern is reused by `configureFaceAxisPicking()`, which
activates only straight Sketch lines, selectable construction axes and target-Part
edges, and deliberately excludes Workplane boundaries. Mouse aiming keeps Qt's
fractional `QPointF` and goes through `pickAtF`, so the PR #85 logical-to-device
pixel contract holds for the new picker as well. Overlapping candidates are
resolved by a documented three-level policy (category, then screen distance to the
displayed geometry, then document order) instead of OCCT's internal presentation
order; the combo box entries remain the escape hatch when a reference is hidden.

**Regression found while validating.** The shared installer split exposed that the
preset path had been computing an already Part-local axis and then converting the
instance placement a second time. Harmless for identity placements, wrong for
placed Parts: the axis moved inside the face plane and the solid rotated about the
wrong line (a -42511.312 volume delta on a translated duplicate box), and a refused
preset left the session in axis-picking state so later commands lost their preview
and error popup. `installFaceRotationAxis` (Part-local) and `setFaceRotationAxis`
(world, converts once) now separate the two spaces, and the `rotate-face-placed-part`
legs pin it: the same leg fails with the double conversion restored.

**Coverage.** 12 new legs, 6 standard + 6 HiDPI at `QT_SCALE_FACTOR=2`:
`rotate-face-references`, `-refusals`, `-part-edges`, `-sessions`, `-pixel-aim`,
`-placed-part`. They assert the resolved axis geometry (position on the line plus
parallel direction, so equivalent references of different types compare equal), the
certified modelling outcome against a kernel draft for the installed axis with a
deliberately different rival axis excluded in both directions, atomic refusal with
no document mutation, re-picking after a refusal without restarting the command,
Undo/Redo, exactly one Undo step on OK/Enter and none on Cancel/Escape, selection
mode restoration after commit/cancel/termination, and fractional device-pixel aiming
at 100% and 200%.

**Validation state.** Targeted groups (rotate-face, Revolve, construction, Workplane,
selection, viewport pixel scaling, FaceTransformGeometry, rotation pivot, reference
geometry): **46/46 PASS** in 108.76 s. The five legs that the double conversion broke
(`move-face`, `delete-face-session`, `edge-blend-feature-sessions`,
`source-independence-primitives` and its `-hidpi` leg) pass again after the fix.
Complete local suite on the final tree: **183/183 PASS, 0 failed** in 846.54 s on OCCT 7.9.3 /
Qt 6.11.2 under Xvfb (185 names register in total; `move-face-box-shadow-observation` and the
opt-in `viewport-pixel-scaling-framebuffer` leg are not enabled locally). CI on OCCT 7.6.3 is
**green on PR #86** (run `46576710204`, job `142400901225`, 30m5s wall): **181/181 PASS, 0 failed**
in 1284.75 s, all 12 `rotate-face-*` legs passing on 7.6.3. Physical manual acceptance at 100% and
200% on Fedora KDE/Wayland had **not** been run when this was written, so B5 was implemented but not
accepted at that point; it has since completed — see the PR #86 acceptance round recorded below.

**Still open for v0.5.7.** Arbitrary 3D rotation axes, offset axes and axes defined
by two points stay roadmap requirements, as does a review of the World X/Y/Z preset
semantics and naming. Release gates unchanged: mixed-DPI multi-monitor (D3 SKIP),
SpaceNavigator, the opt-in `viewport-pixel-scaling-framebuffer` leg, Windows
`WNT_Window` and macOS validation, P3B sign-off, spline extrusions with one and two
circular through-holes, and the remaining Move/Delete/Rotate functional expansion
below.

### PR #86 merged and the B5 physical acceptance round (2026-12-01, accepted)

**Merge state (read from GitHub).** PR #86 "feat(v0.5.7): pick Rotate Face axes from explicit
geometric references" was merged **manually by the maintainer** at `5ad48c6104f7eef495eac2e4b55834303bb45dd1`
(squash of head `a930891`, base `develop`, head branch `feature/v0.5.7-rotate-face-reference-axis`,
merged at `2026-12-01T17:01:11Z`, +1802/−86 over 16 files). The PR-head check `linux` was **pass**
(30m45s). The post-merge `develop` run on `5ad48c6` is **green**: run `46580974185`,
**100% tests passed, 0 tests failed out of 181**, Total Test time **1310.31 s** on OCCT 7.6.3 / Qt 6.4.2,
with all 12 `rotate-face-*` legs passing (standard 4.78 / 0.72 / 0.95 / 2.11 / 0.80 / 1.48 s,
HiDPI 8.13 / 1.17 / 1.71 / 3.86 / 1.33 / 3.07 s).

**Tree equivalence.** `git diff --stat 2b8f56d 5ad48c6` is **empty**: the merged `develop` tree is
byte-identical to `2b8f56d`, the commit whose GUI build the maintainer tested. The acceptance round
therefore applies to current `develop` without a rebuild.

**Manual acceptance report (maintainer, Fedora KDE/Wayland, GUI built from `2b8f56d`): 19 PASS, 0 FAIL, 0 SKIP.**

- **R1 baseline** — branch and GUI build, Rotate Face driven by an existing Part edge, World X/Y/Z presets: PASS.
- **R2 new geometric references** — straight Sketch line, Construction Line, Construction Axis, a Sketch line
  drawn on a 45-degree rotated Workplane, and the Active Workplane selected before Rotate Face: PASS.
- **R3 validation and integrity** — invalid and curved references, offset and out-of-plane references,
  overlapping references with combo-box selection, Undo/Redo and Cancel/Escape, restoration of normal
  selection modes, translated and rotated Parts, rotation direction and angle sign: PASS.
- **R4 physical HiDPI** — 200%, 125%, 150% and 175% display scaling: PASS.

The refusal of offset and out-of-plane axes was **accepted as correct intentional behaviour**, matching the
maintainer's constraint that the in-plane restriction stay in force and no implicit projection or tolerance
change be introduced. The original B5 failure recorded during the PR #84 acceptance round (2026-11-29,
15 PASS / 2 FAIL / 1 SKIP) is **resolved**. The historical FAIL rows for D2 and B5 in that round are kept
unchanged: they record what was observed at the time, not the current state.

**B5 is resolved for the validated environment only.** The round covered one Fedora KDE/Wayland desktop at
fractional and 200% scaling. SpaceNavigator, mixed-DPI multi-monitor (D3, still SKIP for want of a second
screen), the opt-in `viewport-pixel-scaling-framebuffer` leg, the Windows `WNT_Window` path and macOS
remain unvalidated, as do the remaining v0.5.7 gates listed above.

### P3B correspondence-reuse sign-off acceptance (2026-12-01, automated evidence complete; sign-off round still pending)

**What this step is.** Test, measurement and documentation only, on branch
`test/v0.5.7-p3b-correspondence-signoff` from `origin/develop` `5ad48c6` plus the PR #86
acceptance record `3f884c5`. No production geometry, tolerance, certification or caching
behaviour changed: `src/` is byte-identical to `origin/develop` in the delivered commit.
P3B is signed off **only** for the correspondence-reuse contract (ordered/oriented/trimmed
Face identity, invocation-local reuse, all coverage/ambiguity/split/merge/region checks,
source and result preservation, atomic refusal, demonstrable reuse on the production spline
Move Face route). The unrelated v0.5.7 geometry defects below stay separate gates.

**New regression legs** (`tests/MoveFaceTest.cpp`, registered in `CMakeLists.txt`):

| Leg | Contract |
| --- | --- |
| `move-face-spline-correspondence-reuse` | Production spline Move Face preview through `updateCommandParameter`/`previewCommand`: reuse occurs (`regionOverlap=14`, `reused=8`, `correspondImpl=13`), 8 Common + 3 Cut + 1 Fuse, detailed Boolean trace `events=18 material_common=6`, trial-to-trial determinism, source shape unchanged, receipt reuse on OK with exactly one Undo step, a fresh second invocation re-queries (no leak), Undo/Redo. |
| `move-face-correspondence-scope` | Analytic planar Move Face still runs `regionOverlap` with `reused=0 correspondImpl=0`; the elliptical policy=Existing refusal stays atomic (`move=1`, zero Booleans, source stamp and Undo stack unchanged). |
| `spline-move-face-session` (extended) | Same counts asserted inside the existing session leg, so the contract is checked on both the dedicated and the session route. |

**Reproducible performance evidence.** Same synthetic fixture (`SplineFixture::solid()`,
60 mm x 420 mm² profile x 20 mm, no inner wires, +15 mm along the cap normal), same host
(Fedora 45, OCCT 7.9.3, Qt 6.11.2, Release, single Xvfb display, idle machine), three trials:
reuse enabled median **726.737 ms** with 18 Booleans; reuse disabled (temporary mutation of
`BRepCertification::regionOverlap`) median **789.131 ms** with 26 Booleans. 8 eliminated
Commons, −62.4 ms (−7.9%). The historical 26 → 18 and 1624.373 → 1482.236 ms figures are
kept as historical: their `/tmp/opendesigner-p3a-detail.log` and
`/tmp/opendesigner-p3b-detail.log` sources no longer exist. This is information, not a
performance guarantee.

**Mutation check.** With reuse disabled, `move-face-spline-correspondence-reuse` fails with
"production spline preview performed no overlap reuse" and
`invariant-spline-support-correspondence` fails with "same ordered pair rebuilt more than
once". The patch was reverted byte-for-byte and both legs re-run green before committing.

**Local validation.** Targeted groups 8/8 PASS (20.68 s); source-independence 16/16 PASS
(69.92 s); complete local suite on the final tree **185/185 PASS, 0 failed, 0 not-run** in
**1241.46 s** on OCCT 7.9.3 / Qt 6.11.2 under Xvfb (187 names register in `CMakeLists.txt`,
185 locally; `move-face-box-shadow-observation` and the opt-in
`viewport-pixel-scaling-framebuffer` leg are not enabled locally). The new legs measured
`move-face-spline-correspondence-reuse` 5.02 s and `move-face-correspondence-scope` 0.51 s.
Exact counts are pinned only for `OCC_VERSION_HEX >= 0x070900`; the contract assertions run
on every version.

**Still pending after the PR #88 round (2026-12-04).** CI on OCCT 7.6.3 is no longer a
gate: the approved kernel policy makes that kernel unsupported, and CI on the reference
kernel is green (run `47224542217`, **186/186 PASS**). The maintainer's physical round
covered the **F2.9G.5A obround-document GUI regression** item (three PASS on the
maintainer's own document), but **P3B stays unchecked** because the round did not report
the remaining sign-off items: the eight source-independence scenario families at 100%
physical scaling, the principal no-hole spline Move Face scenario at 200% scaling, and
the three spline preview trials for informational latency. D3 mixed-DPI multi-monitor,
SpaceNavigator, the opt-in framebuffer leg, Windows `WNT_Window` and macOS remain open.

### P3B.2.4 corrective implementation (2026-12-02, implemented and locally validated; physical acceptance completed 2026-12-04)

**What this step is.** Corrective implementation of the five actions approved after the
PR #87 P3B.2.4 Revolutions investigation, on branch
`fix/v0.5.7-p3b24-source-independent-reconstruction` from `39702ce` (`origin/develop`
`5ad48c6`). PR #87 `53eccb6` stays unmerged, no PR was created, and **P3B stays unchecked**:
this record closes no acceptance gate, it only records that the reported defects have
automated evidence of correction.

**Root causes corrected.** (1) `BRepPrimAPI_MakeRevol` emits one planar cap with a
left-handed `gp_Pln` frame, so the `Plane().Axis().Direction()` idiom returns the negation
of the parametrisation normal `du x dv`; Move Face then read an inward material side and
refused that cap. (2) A revolved wall can be two stacked cylindrical bands on one analytic
carrier with antiparallel axes, and `ShapeUpgrade_UnifySameDomain` cannot merge them, so the
unnecessary circumferential edge survived every later reconstruction. (3) `stackedCylindricalSeams`
only released seams at the moved face's own axial height. (4) `restoreBooleanChange` overwrote
the UUID that `announcePartCreated` had minted, so the Boolean result part persisted as
`slot-%1`. (5) Booleans never touched `activePartId_`.

**Shared mechanisms added** (`src/BRepReconstruction.h`/`.cpp`, no Revolve-specific path):
`planarParametricNormal` (du x dv plus `TopAbs_REVERSED`), `planarMaterialSide` (occupancy
cross-check through `BRepCertification::occupancy`, refuses when frame and occupancy disagree)
and `canonicalizeCylindricalCarriers` (certified union-find of abutting bands on one
`gp_Cylinder`, rebuilt band by band, sewn at 1e-7, `MakeSolid` + `OrientClosedSolid`, then the
existing unifier; refuses and leaves the input untouched unless validSolid, single solid,
manifold, 1e-6 deviation, 1e-8 area, `equivalent` and a strict face-count reduction all hold).
Call sites corrected: `MoveFaceGeometry::planarReference`, `planPlanarSweep`,
`preflightPlanarSpline`, `BRepInvariantExtrusion::normal`. The canonicalisation stage runs
ungated in `normalize`; the `stackedCylinderSeams` release stays gated at
`OCC_VERSION_HEX >= 0x070900`, and the 7.6.3 `IntUnifyFaces` hang gate still protects the
unifier rather than the certified rebuild. Boolean identity and Active Part policy live in
`src/BooleanOperations.cpp` and `CadViewport::booleanActivePartAfter`, on a separate track.

**New regression legs** (`tests/MoveFaceTest.cpp`, `tests/SourceIndependenceTest.cpp`,
`tests/BooleanOperationsTest.cpp`, registered in `CMakeLists.txt`):

| Leg | Contract |
| --- | --- |
| `move-face-revolve-tube-source-independence` | Revolve-360 tube and Boolean-cut tube of identical dimensions: both planar caps, +10 and -10 mm, translated and rotated placements, material-side direction proven by occupancy, and a third revolve route whose premise is two 60 mm cylindrical bands and whose conclusion is one outer plus one inner band after Move Face. |
| `move-face-planar-frame-handedness` | Right-handed and left-handed `gp_Pln` frames agree on one parametrisation normal and one certified material side, on inner and outer boundaries, with `paramNormalDotSupportAxis` recorded. |
| `move-face-stacked-cylindrical-carrier` | Same-direction, opposite-direction and different-origin bands merge; seams outside the moved-face plane release; holes, multiple bands and the F2.9G.5 obround reach the expected continuous band count; different radii, non-collinear axes and disconnected bands stay refused. |
| `boolean-operations` (extended) | Result part carries a non-empty persistent UUID that survives three Undo/Redo cycles and Save/Open, and the Active Part policy holds for consumed target, consumed tool, retained operand, unrelated bystander, no active part, refused and cancelled sessions. |

**Local validation.** Full build 145/145 targets (202 s, exit 0) and complete local suite
**188/188 PASS, 0 failed, 0 skipped** in **136.9 s** on OCCT 7.9.3 / Qt 6.11.2 under Xvfb
(190 names register in `CMakeLists.txt`, 188 locally). Baseline proof by restoring
`git show HEAD:` copies of the changed sources and rebuilding: the revolutions matrix leg
failed with 7 FAILs including the revolve cap refusal and "unnecessary stacked cylindrical
band survives Move Face reconstruction", and `OpenDesignerBooleanOperationsTests` failed with
"Boolean result has no persistent UUID"; both pass on the fixed tree. Tolerances stay at
1e-6 / 1e-7 / 1e-8 / 1e-12, no assertion was weakened, and no seam is hidden by rendering,
selection or display filtering.

**Pending at the time of this record (2026-12-02).** CI on OCCT 7.6.3 had not run this
branch, so the canonical carrier rebuild was unverified there and a 7.6.3 refusal would
have had to be reported rather than hidden. The physical round was not done: Revolve tube
both caps, Move Face +10 and -10 mm, the F2.9G.5 obround with two holes, removal of the
circumferential edge, Boolean-created equivalents, Boolean Active Part, Undo/Redo,
Save/Open, normal and HiDPI scaling, preview versus committed geometry.

**Closed 2026-12-04.** The OCCT 7.9.3 minimum kernel policy made the 7.6.3 question
out of scope rather than unresolved, and GitHub Actions on the reference kernel is green
(run `47224542217`, **186/186 PASS**). The maintainer's physical round on the Fedora
KDE/Wayland desktop at head `e71a543` reported **19/19 PASS** across exactly the items
listed above, so **P3B.2.4 corrective physical acceptance is complete** — see the PR #88
physical acceptance round below. **P3B stays unchecked**: its sign-off list has spline
items that this round did not cover. D3 mixed-DPI multi-monitor, SpaceNavigator, the
opt-in framebuffer leg, Windows `WNT_Window` and macOS remain open.

### OCCT 7.9.3 minimum kernel policy (2026-12-03, implemented; validated on the reference kernel, physical acceptance 19/19 on 2026-12-04)

**Decision (approved by the maintainer).** Open CASCADE Technology **7.9.3** is both the
minimum supported and the pinned reference geometry kernel. Versions below 7.9.3 are
unsupported and `CMakeLists.txt` refuses them with an actionable error; newer versions
configure with a warning until they have been validated; OCCT 8.x is roadmap-only. C++20
and Qt 6 remain unchanged. Full record: [kernel policy](OCCT_KERNEL_POLICY.md).

**Consequences implemented on PR #88.**

- [x] CMake dependency check: package metadata cross-checked against
  `OCC_VERSION_COMPLETE` in `Standard_Version.hxx`, `FATAL_ERROR` below 7.9.3,
  `WARNING` above 7.9.3.
- [x] GitHub Actions builds OCCT 7.9.3 from the pinned upstream tag with a verified
  source archive, caches the archive and the installed kernel, and fails if the built
  binary links any `libTK*.so` outside the pinned prefix. Ubuntu's
  `libocct-*-dev` (7.6.3) is no longer installed.
- [x] Reproducible local reference environment: `ci/Containerfile` plus
  `ci/local-ci.sh` (rootless Podman, separate build tree, private `.odc` files never
  staged), documented in [local CI](LOCAL_CI.md).
- [x] Obsolete kernel gates removed: `stackedCylinderMergeSupported` and
  `canonicalCarrierMergeSupported` are gone, so the canonical cylindrical carrier
  merge and the stacked-seam release run on every supported kernel, and the
  version-split expectations in `tests/MoveFaceTest.cpp` and the split-retaining
  refusal branch in `tests/SourceIndependenceTest.cpp` are now unconditional.
- [x] Kept safety controls: `SetSafeInputMode(true)`, the pinned-edge policy, the
  cylindrical-trim `allowValidSplits` guard, the scoping of `stackedCylinderSeams`
  and every certification gate at 1e-6 / 1e-7 / 1e-8 / 1e-12.

**Reporting rule.** The three PR #88 CI legs that failed on OCCT 7.6.3 are **out of the
supported kernel scope**, not repaired. They must not be described as fixed, and no
tolerance, assertion or mandatory test was changed to obtain green CI.

**Kernel policy status.** The policy itself is **validated**: automated evidence on the
reference kernel is complete in three environments (native Fedora **188/188**, the
container reference **186/186**, GitHub Actions run `47224542217` **186/186**), and the
maintainer's physical acceptance round on the Fedora KDE/Wayland desktop passed
**19/19** on PR #88 head `e71a543` — see the PR #88 physical acceptance round below.
The physical round also closed the P3B.2.4 corrective acceptance gate; P3B itself
stays unchecked.

### PR #88 physical acceptance round (2026-12-04, 19/19 PASS on Fedora KDE/Wayland)

**What this round is.** The maintainer's physical acceptance of PR #88 head `e71a543`
on the Fedora KDE/Wayland desktop, on the approved reference kernel OCCT 7.9.3. All
**19** manual checks passed. The results are **maintainer-reported**: the session that
recorded them ran no build, no CTest and no geometry measurement of its own, so these
are acceptance observations, not measurements taken here.

| Family | Checks | Result |
| --- | ---: | ---: |
| Revolve and Move Face | 6 | **6 PASS** |
| Obround with two holes | 3 | **3 PASS** |
| Boolean and Active Part | 6 | **6 PASS** |
| User interface | 4 | **4 PASS** |
| **Total** | **19** | **19 PASS, 0 FAIL, 0 SKIP** |

**Revolve and Move Face — 6/6 PASS.** First end cap +10 mm; first end cap −10 mm;
second end cap +10 mm; second end cap −10 mm; the unnecessary circumferential
cylindrical edges disappeared; the translated and rotated Part behaved correctly. This
is the physical counterpart of `move-face-revolve-tube-source-independence` and of the
P3B.2.4 root causes (left-handed `gp_Pln` cap material side, stacked bands on one
analytic carrier, over-scoped seam release).

**Obround with two holes — 3/3 PASS.** Move Face +10 mm; the unnecessary cylindrical
segmentation disappeared; both holes and the intended geometry were preserved. The
maintainer's original problematic obround document now behaves correctly during physical
testing. **Evidence boundary:** no independently measured B-Rep face count was recorded
for that private document, so the claim is the observed behaviour — segmentation gone,
holes intact — and **not** a numeric topology census. The synthetic repository fixture
is still already canonical before Move Face (`docs/LOCAL_AI_PROGRESS.md` section 26),
so a document-derived fixture would be needed to reproduce the eight-band state end
to end.

**Boolean and Active Part — 6/6 PASS.** Correct Boolean geometry; correct Active Part
transfer; an unrelated Active Part remained active; Undo/Redo restored the Active Part;
Delete Part behaved correctly; Save/Open behaved correctly. Physical counterpart of the
extended `boolean-operations` UUID and Active Part coverage, of `active-part-sessions`
and of `delete-part-sessions`.

**User interface — 4/4 PASS.** Preview agreed with the committed geometry; Cancel left
the model unchanged; normal 100% scaling; HiDPI 200% scaling.

**Gates closed by this round.**

- [x] **P3B.2.4 corrective physical acceptance — complete.** Every item of the physical
  checklist recorded as pending in the P3B.2.4 record above was reported PASS.
- [x] The **F2.9G.5A obround-document GUI regression** item of the P3B sign-off list,
  covered by the three obround checks above on the maintainer's own document.
- [x] Physical acceptance of the OCCT 7.9.3 reference kernel **for this environment**
  (Fedora KDE/Wayland, 100% and 200% scaling).

**Gates that stay open.** P3B correspondence-reuse sign-off remains **unchecked**: this
round did not report the eight source-independence scenario families at 100% physical
scaling, the principal no-hole spline Move Face scenario at 200% scaling, or the three
spline preview trials for informational latency. Still open as well: D3 mixed-DPI
multi-monitor, SpaceNavigator, the opt-in `viewport-pixel-scaling-framebuffer` leg, the
Windows `WNT_Window` path and macOS, the functional Move/Rotate/Delete Face expansion
list below, and the v0.5.7 release and packaging gates. PR #88 was **not merged** by
this round and branch protection was not touched.

**Automated validation on the same head** (recorded in earlier sections and re-read from
GitHub): native Fedora **188/188 PASS**, local reference CI container **186/186 PASS**,
GitHub Actions run `47224542217` **186/186 PASS** (`100% tests passed, 0 tests failed
out of 186`, 1787.62 s). PR #88 after the documentation push: `state=OPEN`,
`mergeable=MERGEABLE`, `mergeStateStatus=CLEAN`.

### Functional expansion of Move / Rotate / Delete Face


**Goal:** edit the *current B-Rep* of solids produced from mixed
elliptical/spline profiles, especially flat caps adjacent to noncircular
extruded side surfaces and inner hole walls. No primitive or Sketch-history
dependence; the same eligible topology should work after Boolean or STEP
import. Expand existing certified operations, not parallel command engines.

**Status after the source-independence matrix (2026-11-28):** every item below
stays open and remains in the v0.5.7 sequence **before** release; the matrix
records which of these cases currently refuse, it certifies none of them. The
concrete expansion work it identified: Move/Pull on cylindrical walls that carry
circular Fillets, Move/Pull on elliptical caps, Move/Delete on toroidal blend
transitions without a certified recipe, Move Face on a tangent-Fuse Boolean
whose own tolerance is 3.688e-05, normalising a reversed-orientation solid, and
a status message for a hidden-Part refusal. The matrix also pinned an OCCT-version
gap that belongs in the same sequence: Pull on a cylindrical wall that the OCCT
7.6.3 reconstruction path leaves seam-split after a Move Face commit refuses there,
while the same Pull commits on OCCT >= 7.9.0.

- [ ] **Move Face**: offset supported planar end faces of arbitrary certified
  extrusions with ellipse/spline outer boundaries and holes, reconstructing
  adjacent ruled/extruded supports and preserving valid material occupancy.
  Reuse reference-direction and By Points workflows with existing Keep
  Fillet/Chamfer rules where certified.
- [ ] **Rotate Face**: rotate planar targets about a picked valid reference
  (Edge/Axis/Sketch/Workplane direction as supported) while reconstructing
  affected curved neighboring surfaces and trims; refuse impossible
  intersections or invalid/ambiguous topological transitions.
- [ ] **Delete Face**: remove supported end/side Faces and close or extend
  neighboring supports only when the resulting material and manifold boundary
  are independently certifiable. Never fill an unrelated inner hole or
  silently alter unaffected material.
- [ ] Handle trimmed elliptic/spline boundaries, compound wires and multiple
  holes conservatively, including transitions where faces split, merge or
  disappear. Preserve unaffected Faces/features, Part identity, placements,
  Preview, Cancel, Undo/Redo, native documents and numeric/reference input.
- [ ] Distinguish feature-wall picking from cap picking. Explicitly report
  limitations of curved Face reconstruction, blends, self-intersections,
  junctions and unsupported OCCT surface types rather than silently refusing.
- [ ] Focused geometry and session tests against independently computed
  material/volume oracles, analytic boundaries, unchanged-source and atomic
  failure. Use a **synthetic source-independent replica** of the user's
  rounded extruded profile with an inner circular hole on oblique Workplanes;
  do not add private .odc files to the repository.
- [ ] User acceptance for Move/Rotate/Delete Face on that shape at 100%/200%
  scaling, across transforms, duplication and Save/Open.

## Code Quality & Architecture Audit (in progress, unreleased)

**Goal:** measure the v0.5.7 code base against explicit standards before v0.5.8 builds on
it, then raise maintainability through behaviour-preserving changes only. The audit changes
no geometry semantics: tolerances, certification gates, the OCCT 7.9.3 kernel policy and
the outstanding P3B requirements are frozen for every phase.

**Baseline for the audit:** `develop` @ `2198cc7` — PR #88 (P3B.2.4 corrective physical
acceptance, 19/19 PASS) merged 2026-12-04T09:39:51Z. Branch
`audit/v0.5.7-a1-coding-standards`.

**Phase sequence and gates** — see `docs/CODE_QUALITY_AUDIT.md` for the acceptance criteria
of each phase. A phase does not start until the previous phase's criteria are answered with
evidence **and** the maintainer approves it.

- [x] **A1 — Coding Standards and Audit Preparation** (this record).
- [x] **A2 — Read-only Architecture and Source Code Analysis** (this record).
- [x] **A3 — Static Analysis and Complexity Baseline** (this record).
- [x] **A4 — Findings, Priorities and Refactoring Roadmap** (this record).
- [ ] **A5 — Controlled Behaviour-Preserving Refactoring.** Work packages B0–B10 are
  specified in `docs/REFACTORING_PLAN.md` §14. **B0 is delivered, accepted and merged**
  (PR #93); **B1 and its corrective package B1.1 are delivered, accepted and merged**
  (PR #94, #95); **B2 is delivered, accepted and merged** (PR #96, `develop` at
  `95980d2`); **B3 is delivered, validated and accepted by the maintainer's physical
  round (6/6 PASS, B3.01-B3.06) on PR #97 head `244c74b`, merged into `develop` at `a662322`**.
  B3-Q1 is under review. B3-Q2 is implemented and reference-container validated
  locally (B3-Q2.4, 2026-12-12); its feature branch is not merged.
  **B4 is delivered on branch `refactor/v0.5.7-b4-planar-rim-hole` and open as a draft PR
  against `develop` (not merged; the Fedora KDE/Wayland physical round, the pinned-container
  quality route and B4-EX1's 23 deferred arms are still outstanding).** B5-B10 are not started.
- [ ] **A6 — Regression Testing and Certification.** Package B9 (refusal-path coverage) and
  package B10 (final measurement) are the planned A6 deliverables.

### A1 — Coding Standards and Audit Preparation (2026-12-04)

**Deliverables.** `docs/CODING_STANDARDS.md` (naming, file and class organisation,
formatting, ownership and RAII, const correctness, error handling, Qt signals and lifetime,
OCCT shape ownership, UI/command/document/kernel separation, platform independence,
testing, documentation, AI-generated-code rules) and `docs/CODE_QUALITY_AUDIT.md`
(phases A1–A6, measurable acceptance criteria, reproducible methodology, tool inventory).

**Upstream sources consulted.** ISO C++ (`isocpp.org/std/the-standard`); C++ Core
Guidelines (P/I/C/E/F/T/CP rules, fetched and rule IDs verified from the page itself);
OCCT official coding rules (`Open-Cascade-SAS/OCCT` `dox/contribution/coding_rules.md`,
which marks its own mandatory rules explicitly); the OCCT repository `.clang-format`;
Qt 6 "Qt Coding Style" and "Coding Conventions" (`wiki.qt.io`); Modern CMake
(`cmake-buildsystem.7`, `target_link_libraries`, `cliutils.gitlab.io/modern-cmake`);
Clang-Tidy check catalogue; Clang-Format style options; Clang AddressSanitizer,
UndefinedBehaviorSanitizer and ThreadSanitizer documentation; cppcheck; Lizard
(`github.com/terryyin/lizard`). Not cited because unreachable in this session:
`modern-cmake.dev`, the Qt Quire guidelines (`contribute.qt-project.org/quide/*`, 404)
and the GCC sanitizer manual pages (404).

**Established conventions preserved.** 4-space indentation (19,542 of 19,579 leading-space
runs are multiples of 4), zero tabs, attached braces on every construct (0 files put a
function brace on its own line), `#pragma once` in all 50 headers, trailing-underscore
private members (203 unique in `src/*.h`), module namespaces of free functions for the
geometry layer, `statusMessage` as the diagnostic channel (179 occurrences), Qt 6
function-pointer/lambda `connect` (215 calls, zero `slots:` sections), `TopoDS_Shape`
by value (121) and `Handle(T)` (37), `QStringLiteral`, `std::optional` (117).

**Recorded deviations from upstream (decision, not oversight).** OCCT naming
(`theXxx`/`myXxx`/`aXxx`, `Package_ClassName`), OCCT `.cxx`/`.hxx` extensions, OCCT's
2-space `BasedOnStyle: Microsoft` `.clang-format`, OCCT's dedicated-line braces, Qt's
next-line function brace, Qt's `m_` prefix, and Core Guidelines' C++23 `std::expected`
are **not** adopted; see the conflict table C1–C10 in `docs/CODING_STANDARDS.md`.

**Findings recorded by A1.**

- **A1-W1** — `CMakeLists.txt` contains **zero** `target_compile_options` calls: there is
  no `-Wall -Wextra` baseline anywhere in the build. The true warning count is unmeasured
  until A3.
- **A1-S1** — GCC sanitizers do not link on the Fedora 45 host
  (`ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`); `clang++ -fsanitize=address,undefined`
  compiles and runs. Local sanitizer work uses clang++; the reproducible path is the
  Ubuntu 24.04 `ci/local-ci.sh` container.
- **A1-L1** — upstream OCCT ships `LICENSE_LGPL_21.txt` plus `OCCT_LGPL_EXCEPTION.txt`
  while `docs/OCCT_KERNEL_POLICY.md` says "Open CASCADE Public License". Recorded as an
  A4 documentation question for maintainer review; the kernel policy itself is unchanged.
- Length outliers: `src/CadViewport.cpp` 3,437 lines, `tests/MoveFaceTest.cpp` 3,340,
  `tests/SourceIndependenceTest.cpp` 1,734, `src/CylindricalMoveGeometry.cpp` 1,727,
  `src/BRepReconstruction.cpp` 1,189. Line-length outliers: 7,334 lines over 80 columns,
  2,146 over 120, maximum 376.

**Tool inventory (measured, nothing installed).** Present: `clang-tidy` 23.1.6,
`clang-format` 23.1.6, `gcov` (GCC 16.2.1), `llvm-cov`, `llvm-profdata`, `python3` 3.15.2
with libclang and pycparser. Missing: `cppcheck`, `lizard`, `doxygen`, `astyle`,
`include-what-you-use`, `oclint`, `radon`, `gcovr`, `lcov`, `genhtml`, `ccache`.
Tool-free fallbacks for complexity, length, duplication and coupling are defined in
`docs/CODE_QUALITY_AUDIT.md` so A2/A3 can run without new software.

**Restrictions honoured in A1.** No source file, test, `CMakeLists.txt`, tolerance,
certification gate or kernel policy was modified; no formatting was applied; no refactoring;
no version increment; no merge; no force-push; no branch-protection change; no software
installed; `blocks.odc` and `revolveFail.odc` remain untracked and untouched. No build and
no CTest run was executed in this session — A1 is documentation-only, and `build_seconds`
and `test_seconds` are recorded as `not measured`.

**Next step.** A2 (read-only architecture and source survey) on maintainer approval.

### A2 — Read-only Architecture and Source Code Analysis (2026-12-04)

- **Branch:** `audit/v0.5.7-a2-architecture-analysis`, baseline `b8d7a50` — the merge commit of
  PR #89 (A1), verified merged at `2026-12-04T11:53:00Z`.
- **Deliverable:** `docs/ARCHITECTURE_AUDIT.md` (15 sections + appendix, 19 numbered findings
  A2-F001…A2-F019, hypotheses A2-H001…A2-H004, risks R1…R7, questions Q1…Q7, the A1 carry-forward
  table and the A2.1–A2.6 compliance table). `docs/CODE_QUALITY_AUDIT.md` gained section 8 "Phase
  A2 record".
- **Coverage.** All 190 registered test names and all 189 `add_test(` calls mapped to their
  sources; the full `src/` tree classified into layers (UI, commands, document model, geometry
  kernel, shared B-Rep layer, persistence, platform). The five files named by the phase brief
  (`CadViewport.cpp`, `MoveFaceTest.cpp`, `SourceIndependenceTest.cpp`, `CylindricalMoveGeometry.cpp`,
  `BRepReconstruction.cpp`) were analysed member by member.
- **Headline result.** The layering is real and the `src/` include graph is acyclic (207 edges,
  no strongly connected component larger than one), but the boundary is not enforced: **21
  command-layer source files include `CadViewport.h`**, each listed with its line number in the
  audit document (A2-F003). `CadViewport` is the single hub: a 943-line header with 76 public
  signatures, **325 method definitions spread across 22 translation units**, in-degree 23, and
  document state, history, session state, selection state, OCCT renderer handles and Qt widgets
  all as members of one widget class (A2-F001, A2-F002).
- **Confirmed findings** (stable IDs, source-referenced): the `CadViewport` hub and its
  member-state concentration, the 21 command-layer includes and the 34 `friend struct …Test`
  declarations in the production header (A2-F001…F004); Qt-application harness coupling in
  geometry regressions, CMake build fan-out, test-executable granularity and the single-file
  Move Face fixture (A2-F005…F008); two parallel Part representations, long-function change
  risk and documentation scale (A2-F009…F011); no standalone reconstruction target, header/source
  asymmetry and the three platform conditional blocks (A2-F012…F014). Strengths are recorded
  separately as A2-F015…F019 (Qt-free kernel layer, acyclic include graph, one history owner with
  an explicit preview/commit/cancel transaction, written-down non-ownership contracts,
  history-independent reference resolution).
- **Local-AI maintainability.** Assessed against the 32K-token local-model constraint: the files
  that force the largest context are named, and the module-level documentation that would reduce
  it is proposed as documentation only. No architecture change was made to accommodate a model.
- **No refactoring decisions.** A2 records measurements and findings only; prioritisation belongs
  to A4 and measurement depth to A3.
- **Build and tests.** None run. The phase is read-only by design, so `build_seconds` and
  `test_seconds` are `not measured` in `docs/LOCAL_AI_TASK_TIMES.csv`; no test is claimed to have
  passed in this session.
- **Restrictions held.** Documentation only; no source, test, CMake, tolerance, certification-gate
  or kernel-policy change; no version increment; no P3B requirement closed; private untracked
  `.odc` files preserved; no merge, no force-push, no branch-protection change.

**Next step.** A3 (static analysis and complexity baseline) on maintainer approval.

### A3 — Static Analysis and Complexity Baseline (2026-12-04)

- **Branch:** `audit/v0.5.7-a3-static-analysis-baseline`, baseline `24ec77a` — the merge
  commit of PR #90 (A2), verified as `origin/develop` HEAD at session start.
- **Deliverable:** `docs/CODE_QUALITY_BASELINE.md` (19 sections: methodology with the
  exact commands, corpus and size baseline, complexity distributions and rankings,
  duplication, warning baseline, clang-tidy baseline with a false-positive review,
  formatting drift, sanitizer feasibility, coverage, coupling classification, six
  deep dives, local-AI maintainability, findings A3-F001…A3-F020 and hypotheses
  A3-H001…A3-H005, the A3.1–A3.7 compliance table, the A4 question list and the
  carry-forward register). `docs/CODE_QUALITY_AUDIT.md` gained section 9 "Phase A3
  record" plus corrections to recipes §4.3–§4.5; `docs/CODING_STANDARDS.md` §11 and
  §13 were annotated with the measured numbers.
- **Corpus.** 198 files measured: 110 in `src/` (24,898 physical / 22,993 code lines) and
  88 in `tests/` (27,343 / 25,582); 2,084 functions (954 production, 1,130 test) and 251
  classes. Production and test code are reported separately throughout; there is no
  vendored or generated source in the repository, and Qt autogen is separated out
  explicitly in the coverage tables.
- **Complexity.** Median production function: 9 lines, cyclomatic complexity 3, depth 2,
  1 parameter. Threshold breaches: 47 functions > 80 lines, 87 with complexity > 15,
  105 with depth > 6, 27 with > 5 parameters; 3 files > 1,000 lines
  (`CadViewport.cpp` 3,437, `CylindricalMoveGeometry.cpp` 1,727,
  `BRepReconstruction.cpp` 1,189). The 30 most complex and 30 longest production
  functions, the 20 largest files and the complex test heads are tabulated with
  `file:line-range`. The document separates **necessary mathematical complexity**
  (`canonicalizeCylindricalCarriers` 169 lines / CCN 30, `SketchProfileValidation::validate`
  depth 14, `moveFeature` CCN 73) from **avoidable implementation complexity**
  (`MainWindow::MainWindow` 542 lines, `CadViewport::mousePressEvent`, `readSketches`).
- **Duplication.** Under the approved A1 §4.2 metric: 15 cross-file windows / 348 lines
  out of 52,241, 94 % of them the `friend struct …Test;` block shared by
  `src/CadViewport.h` and `src/MainWindow.h` plus identical test `#include` blocks. A
  code-only sweep at N = 6/8/12/16 shows the named hotspots are 6-line structural
  echoes, not copy-pasted algorithms; `certifyFillet`/`certifyChamfer` is the only
  genuine near-mirror. A2's conclusion is confirmed quantitatively.
- **Warnings (A1-W1).** Reconfirmed: zero `add_compile_options` / `target_compile_options`
  in `CMakeLists.txt`. In a separate `build-audit` tree with `-Wall -Wextra -Wpedantic`:
  **172 unique** GCC 16.2.1 diagnostics (129 tests, 40 `src/`, 3 `tools/`; raw 963,
  ratio 5.506 from translation-unit multiplication) and **21** clang++ 23.1.6 diagnostics
  in `src/`. **Zero correctness-class findings.** No permanent flags, no `-Werror`.
- **Static analysis.** clang-tidy 23.1.6 over all 60 production translation units:
  11,139 unique findings (raw 24,552) across 109 files, 40 checks fired. Four checks
  account for 8,262 findings and are pure conflicts with project convention
  (braces-around-statements, identifier-length, trailing-return-type, magic-numbers).
  `bugprone-std-exception-baseclass` (67) is a **false-positive class against OCCT**
  — `Standard_Failure` is not `std::exception`-derived and every affected file already
  catches it; `bugprone-unchecked-optional-access` (166, 23 TUs) is a structural false
  positive that evidences the implicit `commandSession_` engagement invariant.
- **Sanitizers (A1-S1).** The Fedora GCC libasan link failure persists and was not
  touched. The Clang route works: `build-san` with
  `-fsanitize=address,undefined` built in 816.6 s and ran the full registered suite —
  **188 registered, 186 passed, 0 ASan/UBSan/LeakSanitizer reports** in 1,502.7 s.
  The two failures (`command-panel-positioning`, `command-panel-positioning-hidpi`)
  reproduce identically in the pre-existing `build/` tree and in `build-audit` without
  sanitizers, so they are environmental (A3-F007) and no existing test result changed.
- **Coverage.** `build-cov` with clang instrumentation profiles: production `src/`
  **line 93.82 %, branch 77.63 %, function 94.92 %** (19,698 branches, 4,406 uncovered);
  tests 95.82 % line / 63.13 % branch; Qt autogen 40.43 % line. Line and branch coverage
  are reported separately, and the document states that coverage is **not** proof of
  geometric correctness — the certification gates remain the correctness mechanism.
  The least-covered production code is the small geometry-helper layer
  (`FaceTransformGeometry.cpp` 71.60 %, `BRepSweepClearance.h` 77.94 %).
- **Coupling.** A2-F001 is **reframed, not closed**: 21 of the 23 files including
  `src/CadViewport.h` are out-of-class `CadViewport::` member-definition files
  (232 definitions across 21 files), and `src/MainWindow.cpp` is the only real consumer
  (5 references). The include graph stays acyclic (207 edges, 91 nodes). Candidate
  extraction boundaries are listed and **none was implemented**.
- **Methodology corrections minted in A3:** `clang-tidy --compile-commands-dir` is
  rejected (use `-p`), `run-clang-tidy` rejects `--header-filter`, `clang-format
  --dry-run -W` is rejected, a tidy run without a compilation database yields artefact
  findings, raw warning/tidy counts must be deduplicated for TU multiplication, and the
  proposed clang-format key `SpaceAroundOperators` does not exist in 23.1.6.
- **Build and tests.** Build: `build-audit` 903.6 s, `build-san` 816.6 s, `build-cov`
  479.8 s, all rc=0. CTest: `build-san` 1,502.7 s and `build-cov` 800.1 s, each 188
  registered / 186 passed / 2 failed, plus two 2-test control runs. All builds and
  test runs used `-j2` rather than the planned `-j4` because host memory was tight;
  the deviation is recorded and affects durations only.
- **Restrictions honoured.** No production source, test or `CMakeLists.txt` change;
  no formatting or clang-tidy fix applied; no tolerance, certification-gate, kernel-policy
  or version change; no new functionality; no permanent warning flags or quality gates;
  no software installed; `git diff --name-only 24ec77a..HEAD | grep -v '^docs/'` is
  empty; `build/`, `build-audit/`, `build-san/` and `build-cov/` stay untracked and no
  analyzer log, `.profraw` file or build artifact was committed; `blocks.odc` and
  `revolveFail.odc` untouched and untracked; `stash@{0}` untouched; no merge, no
  force-push, no branch-protection change; no P3B requirement closed.

**Next step.** Superseded below: A4 is delivered. B0 begins on maintainer approval of the
A4 pull request.

### A4 — Findings, Priorities and Refactoring Roadmap (2026-12-04)

**Branch** `audit/v0.5.7-a4-prioritisation-plan`, baseline `develop` @ `ce756f4` (PR #91,
A3 merge). **Deliverable** `docs/REFACTORING_PLAN.md` (935 lines, 19 sections). A4 is
planning only: **no build and no CTest command was executed in the A4 session**, so every
number in the plan is cited from an A3 executed run and labelled as such.

**Naming.** The audit plan's A4 row named `docs/CODE_QUALITY_FINDINGS.md`; the delivered
name is `docs/REFACTORING_PLAN.md` and the plan row was updated rather than a second file
created (same convention as A2). The implementation packages are named **B0–B10** and sit
inside the audit plan's A5 (controlled refactoring) and A6 (regression testing and
certification) phases: B0–B8 are A5 work, B9 is A6 work, B10 closes both by re-measurement.

**Prioritisation rule (A4.2).** Risk to geometry semantics descending, then maintainability
gain, with validation reliability promoted above both because it gates the measurement of
everything else. Consequence: A3-F007 is **P0** and the `CadViewport` split is **P3**.

**Headline conclusions.**

- **No correctness defect was found by the audit.** 172 unique GCC + 21 unique clang
  diagnostics contain zero correctness-class findings; the clang ASan+UBSan+Leak run over
  188 registered tests produced zero sanitizer reports; the include graph is acyclic; the
  geometry kernel is Qt-free. The programme's purpose is maintainability and validation
  reliability. *(B0 correction, finding B0-F003: the "zero sanitizer reports" half of this
  sentence was measured from a console log that cannot contain passing-test output. The
  corrected measurement keeps the conclusion — 0 AddressSanitizer errors, and every UBSan
  pair sits inside OCCT's own `libTKMesh` path — but the count is not zero. See the B0
  record below.)*
- **One open validation defect blocks confidence**: `command-panel-positioning` and
  `command-panel-positioning-hidpi` fail with `numeric input did not acquire focus` in four
  environments (A3-F007). A4 could not establish the root cause either; it recorded an
  eight-candidate discrimination matrix (C1–C8) and a decision rule separating product
  defect, harness defect and environment limit. D3 stays open.
- **The dominant maintainability cost is one class, not many modules.** A2-F001 is
  reframed by A3-F013: 21 of 23 includers of `src/CadViewport.h` are out-of-class
  definition files, so the remedy is collaborator extraction (B8), not module decoupling.
- **The biggest measurable gap is branch coverage: 77.63 %** (4,406 uncovered production
  branches) against 93.82 % line coverage. Those branches are the refusal and fallback
  paths the architecture principles require, so B9's refusal-path tests are worth more
  than any complexity reduction.
- **Quality gates are incremental, never blanket**: a no-new-regressions policy with a
  shrinking committed baseline, four clang-tidy checks disabled by documented convention
  conflict, no `-Werror`, no bulk reformat (68,409-line drift), and a separate quality
  CI job off the critical path of normal builds.

**Refactoring designs delivered** (planning only, none implemented): command-session
invariants (B2), `BRepReconstruction::finishLocal` request struct - delivered in B3.2 as
`LocalEdit` with a 4-parameter signature (B3),
`canonicalizeCylindricalCarriers` responsibility boundaries (B5), `reconstructPlanarRimHole`
refusal-predicate extraction (B4), `moveFeature` shared validation (B6), `MainWindow`
initialisation split (B7), `CadViewport` extraction ladder E1→E2→E4→E5→E3 (B8), test
architecture and friend policy (B9).

**Decisions reserved for the maintainer** (plan §17, D1–D10): A3-F007 route, sanitizer
environment of authority, clang-format adoption, friend-declaration policy, branch-coverage
floor, command-session failure policy, how far the `CadViewport` split goes, whether
`PartStore` lands at all, documentation/licence wording, whether the quality job blocks
merges.

**Restrictions honoured.** No production source, test or `CMakeLists.txt` change; no
formatting or clang-tidy fix; no tolerance, certification-gate, kernel-policy or version
change; no new functionality; no permanent warning flags or quality gates; no software
installed; no refactoring implemented; `git diff --name-only ce756f4..HEAD | grep -v
'^docs/'` is empty; `blocks.odc` and `revolveFail.odc` untouched and untracked;
`stash@{0}` untouched; no merge, no force-push, no branch-protection change; no P3B or
D3 requirement closed; no B-phase started.

### B0 — Reliable Validation Environment (2026-12-05)

**Branch** `impl/v0.5.7-b0-validation-environment`, baseline `origin/develop` @ `80a23e0`
(PR #92, A4 merge). **Deliverables** `ci/validation.sh` (new host validation runner:
`diagnostics | native | gui | sanitizer | container`), a `ci/local-ci.sh` test-invocation
fix, `docs/LOCAL_CI.md` "Host validation runner", the D9 corrections to `AGENTS.md`,
`CLAUDE.md` and `docs/OCCT_KERNEL_POLICY.md`, and the B0 records in
`docs/CODE_QUALITY_AUDIT.md` §11 and `docs/REFACTORING_PLAN.md` §5.5. **No `src/`,
`tests/` or `CMakeLists.txt` file was modified.** **Delivered as PR #93 against `develop`**
(created 2026-12-05, not merged; the maintainer reviews it before B1 is authorised).

**Maintainer decisions D1–D10 approved the direction, not the later packages.** D1:
investigate A3-F007, do not assume environment. D2: Clang sanitizers locally, the pinned
container as the CI authority. D3: no repository-wide clang-format rewrite. D4: keep the
friend-test declarations for now. D5: branch coverage informational, 85 % a target. D6:
diagnostic logging and safe refusal for invalid command sessions, no new exception type.
D7: CadViewport extraction approved in principle, stop after E4. D8: PartStore deferred.
D9: stale agent-instruction state corrected and the OCCT licence wording verified. D10:
proportional quality-control strategy approved, not activated during B0.

**A3-F007 is resolved to the standard the plan set.** The C1–C8 matrix in
`docs/REFACTORING_PLAN.md` §5.2 was executed: C1, C2, C3, C4, C6, C7 and C3′ (screen
geometry) are refuted, C5 is not the discriminator, C8 is unnecessary. **Proven root cause:**
the harness inherits the invoking shell's `DISPLAY`; against a live KDE/Wayland compositor
the frameless `Qt::Tool` panel is repositioned and never reported exposed, so
`waitForInitialAnchor` fails (`panel frame=QRect(1179,485 202x110)` vs
`expected top-left QPoint(946,90)`, `exposed=false`). Classification: **test-harness defect**
(the launch recipe does not pin the display session) plus an **environment-configuration
defect** (`xvfb-run` without `-a` always takes `:99`). A3's exact message
`numeric input did not acquire focus` did **not** reproduce in any B0 configuration and
stays an unreproduced signature. `ci/validation.sh` now starts its own Xvfb on the first
display with no socket and no lock file. No test body was weakened, deleted or skipped.

**New B0 findings.** B0-F001: `ci/local-ci.sh test` made `xvfb-run` the container's PID 1;
Podman never delivers Xvfb's readiness `SIGUSR1` to the container init, so CTest never
started — four containers were found in that state, up to 26 hours old. `bash -c '<one
command>'` is not a fix because bash exec's the last command of `-c`; the trailing `exit`
in the fix is load-bearing. B0-F002: `timeout N podman run` bounds only the client and
leaves the container running; the runner now bounds the run and stops the named container.
B0-F003: A3's "0 sanitizer reports" was measured from a console log that
`--output-on-failure` cannot fill for passing tests; the corrected measurement is 0
AddressSanitizer errors, 93 UBSan pairs inside OCCT's own `libTKMesh` →
`NCollection_TListNode` path, and 140 LeakSanitizer reports dominated by process-lifetime
OCCT singletons. B0-F004: under sanitizers four cylindrical legs exceed their CTest
`TIMEOUT` (measured 202 s vs a 120 s budget, 4.55 × native) — overhead, not a defect.
B0-F005 (**closed for the tested desktop configuration, 2026-12-05**): on the Fedora
KDE/Wayland desktop the command panel is placed wrongly and never reported exposed **to the
automated harness**; that signature is preserved as diagnostic evidence for the display-pinning
fix and is not rewritten. The maintainer's physical round on the same desktop passed **10/10**
with no observations and no deviations, so the acceptance requirement is closed for that
configuration; no production code was changed and the harness-versus-live-compositor difference
is not claimed to be a product defect.

**Validation executed.** Native host `ci/validation.sh native`: **188/188 passed, 0 failed**,
1534.56 s. `ci/validation.sh gui` ×10: **10/10 both legs passed**. Reference container
`ci/local-ci.sh test`: **186/186 passed, 0 failed**, 1185.52 s, rc=0. Clang sanitizer
`ci/validation.sh sanitizer`: **184/188 passed, 4 Timeout**, 1951.84 s, rc=8. GitHub Actions
for this branch: run `47506424025` (SHA `a6c2126`, PR #93) **completed with success — 186/186
passed, 0 failed**, `Total Test time (real) = 1718.26 s`, with `command-panel-positioning`
and `command-panel-positioning-hidpi` both passing on the CI Xvfb. Fedora GCC sanitizers: **not repaired**, `/usr/bin/ld.bfd: cannot find
/usr/lib64/libasan.so.8.0.0`; no host package installed and no system-library symlink
created, so A1-S1 stays a documented host limitation with two supported routes.

**Physical acceptance (2026-12-05, maintainer round on Fedora KDE/Wayland).** All ten manual
checks passed with no observations and no deviations: B0.01 initial command-panel positioning,
B0.02 window resizing, B0.03 window maximisation, B0.04 automatic numeric-input focus, B0.05
direct numeric input, B0.06 Enter confirms the operation, B0.07 Escape cancels the operation,
B0.08 repeated command execution, B0.09 100 % scaling, B0.10 200 % scaling. This is the
maintainer's own desktop session rather than an agent run, and it is what closes B0-F005 for
the tested configuration. GitHub Actions for the delivered head SHA `084f45a` is run
`47510774123`: `linux` **success** in 31m49s, `100% tests passed, 0 tests failed out of 186`,
`Total Test time (real) = 1359.93 sec`, `command-panel-positioning` 1.43 s and
`command-panel-positioning-hidpi` 1.50 s, kernel line `Open CASCADE Technology 7.9.3 (minimum
7.9.3, reference 7.9.3) from /opt/occt-7.9.3`.

**Next step.** PR #93 stays open for maintainer review and merge; B1 is not authorised until
then. B1's first deliverable is the sanitizer carry-forward register, not a code change:
(a) robust container termination and cleanup so an interrupted run leaves no orphan process
(B0-F002); (b) a reproducible classification of the sanitizer reports — 93 UBSan report pairs
and 140 LeakSanitizer reports from one Clang-on-Fedora suite, grouped by first application
frame and deduplicated — with the Fedora GCC `ld.bfd: cannot find /usr/lib64/libasan.so.8.0.0`
linker gap recorded as unrepaired (B0-F003); (c) the four `***Timeout` legs under the
sanitizer build (B0-F004); (d) an authoritative reference-container sanitizer run, which is
the environment the project's sanitizer claims must eventually rest on. None of these counts
may be presented as 233 unique defects or 233 unique signatures without deduplication, and
B0 does not claim full sanitizer acceptance.

### B1 - Permanent Incremental Quality Controls (2026-12-06)

**Branch** `impl/v0.5.7-b1-quality-controls`, baseline `origin/develop` @ `b9790da94b6cfab0af6256fa7fc64005226bb43a`
(PR #93, B0 merge, merged by the maintainer). **Deliverables:** the measurement engine
`tools/quality/` (`corpus`, `metrics`, `include_graph`, `boundaries`, `duplication`,
`formatting`, `compiler_warnings`, `tidy`, `sanitizer_log`, `gate`, `certify_index`,
`quality.py`, `selftest.py`, `config/clang-format.yaml`), the committed baseline
`docs/quality-baseline/` (`README.md`, `metrics.json`, `warnings.json`, `tidy.json`,
`formatting.json`, `sanitizer.json`), `.clang-tidy`, the permanent CI jobs
`.github/workflows/quality.yml` and `.github/workflows/sanitizer.yml`, task-owned container
identity `ci/container-ownership.sh` with `ci/test-container-cleanup.sh`, the `quality`,
`sanitizer` and `cleanup` stages of `ci/local-ci.sh`, `OPENDESIGNER_TEST_TIMEOUT_SCALE` in
`CMakeLists.txt`, and the certification section index in
`docs/FAST_DIRECT_MODELING_CERTIFICATION.md`. **No `src/` or `tests/` file was modified**;
`git diff --name-only b9790da..HEAD` contains no production source.

**What the controls do.** Tier M (correctness-class clang-tidy and compiler warnings) is
mandatory for **new** code only; tier I is informational; the disabled checks and their
justification are listed in `docs/quality-baseline/README.md`. Historical findings stay in
the baseline so unchanged code is never blocked, and the analyzer version is part of the
measurement: a cross-version comparison is reported as version-sensitive rather than
blocking (B1-F005). Formatting is advisory - the measured deviation set is
`files=216 corpus_lines=53415 deviating_files=215 deviating_lines=37144`, which is why no
formatting gate is on the merge path. Architecture protection is measured, not asserted:
`cycles=0`, `nodes=216`, `edges=516`, layer sizes `L1=49 L2=17 L3=3 L4=24 L5=17`, and the
tolerance/certification paths are tracked by occurrence digests
(`atomic_refusal=11 certification_gate=88 geometric_tolerance=18 kernel_safety=9
validity_requirement=29`) so a change to a protected path is a reviewable finding rather
than a silent edit.

**Validation executed.** Native host `ci/validation.sh native`: **188/188 passed, 0 failed**,
CTest 1,195.68 s. Reference container `bash ci/local-ci.sh test`: **186/186 passed, 0 failed**,
CTest 838.55 s, and the `quality` stage in the same image exits 0. Host measurement
`python3 tools/quality/quality.py measure --workers 2 --out docs/quality-baseline/metrics.json`
162.1 s; `check --changed-from origin/develop` 92.3 s with **0 mandatory, 0 informational
findings** scoped against 31 changed files; `selftest` **31/31 legs passing** in 60.88 s and
then 62.26 s on two runs of the fixed host tree and in 1.04 s inside the reference container (the
24-leg run at 67.2 s predates the five gate-identity legs).
The changed-file gates re-run against the committed baselines over `src/CadViewport.cpp`
and `src/MoveFace.cpp` both exit 0 with **0 mandatory, 0 new findings** (compiler warnings
7.11 s, clang-tidy 42.91 s), after `docs/quality-baseline/tidy.json` was regenerated with
the corpus-independent `(file, check)` identity (148 files, 9,498 findings, 1,367 signatures,
tiers I 8,292 / M 1,206, 847.36 s). Container clang-tidy: `files=148 findings=3559 unique=759 tiers{I:2647,M:902,unclassified:10}
failed_files=23`. Container cleanup: `bash ci/test-container-cleanup.sh` **8/8**.
Fedora host Clang sanitizer `ci/validation.sh sanitizer`: **187/188 legs passed** in
2,887.52 s, the sole failure being `command-panel-cross-screen`, which is gated out of the
CI image for Qt >= 6.11.

**Sanitizer findings (B0-F003 closed at signature level).** From the complete
`build-san/Testing/Temporary/LastTest.log`: **1,292 report occurrences -> 80 unique stack
signatures -> 48 distinct issues**. LeakSanitizer 1,106 occurrences / 1,235,558 bytes,
dominated by process-lifetime OCCT and Qt singletons; UBSan 186 occurrences / 2 signatures,
both at `/usr/include/opencascade/NCollection_TListNode.hxx:52:6` inside
`BRepMesh_DataStructureOfDelaun::cleanLink`; AddressSanitizer **0 errors**. No stack has an
OpenDesigner application frame, no suppression was introduced, and **no confirmed OpenDesigner
production defect** exists in this evidence. `src/NativeDocument.cpp:390`
(`XCAFApp_Application::GetApplication()`) is the *caller* of an OCCT singleton allocation,
not a leak site. Only OpenDesigner translation units are instrumented, so no claim of
dependency-level sanitizer coverage is made.

**Sanitizer timeout policy (B0-F004 closed).** `OPENDESIGNER_TEST_TIMEOUT_SCALE` (default
`1`, validated as `^[1-9][0-9]*$`) multiplies every registered `TIMEOUT` property; the
sanitizer trees configure `=5` against the measured 4.55x overhead. The container reports
`159 registered TIMEOUT budgets multiplied by 5` against the host's 161, because three
opt-in legs are not registered in that tree. `ctest --timeout` does not override a per-test
`TIMEOUT`, which is why the multiplier is applied at configure time.

**Open and documented limits.** B1-F006: the reference container cannot measure the whole
corpus (no compile database for headers it does not build), so the container quality stage
runs a manifest-defined corpus. The header half was closed in B3-Q4.3: `metrics.py` now
parses each header with the flags of a translation unit that actually includes it, reports
the chosen context per header under `header_contexts`, and classifies definition-less
headers under `declaration_only_files` with libclang evidence under `parse_diagnostics`.
The pinned-container quality route therefore measures `unmeasured_files []` with 69/69
header contexts and exits 0 against the unchanged baseline, while an
`OPENDESIGNER_REQUIRE_QUALITY_CONTEXTS=OFF` configure still leaves the 18
`tests/experimental/Section*` files unmeasured - the remaining half of B1-F006 is that
group's dependency policy, tracked open. B1-F009: a raw `ctest` on the developer's desktop
fails 15
GUI legs against the live compositor and is not a valid native result. B1-F010: apt's clang
18.1.3 in the reference image rejects valid `std::optional` + NSDMI `emplace()` code, so
the container and CI sanitizer driver is `g++` (`OPENDESIGNER_CI_SANITIZER_CC`), with Clang
kept on the Fedora host route. B1-F011: the engine's worker pool is now bounded - entry-point
guard, 30 s probe, at most two pools, per-result `--worker-timeout`, serial fallback,
`worker_failures` reported - after a temporary analysis script without a `__main__` guard
ran 9 h 39 min and grew a 1.5 GB log under Python 3.15's `forkserver` default. B1-F012:
function identities embedded a memory address in the A3 methodology and are now built from
`Type.spelling`, so the committed identities are stable from B1 on and are not comparable
to A3 identity strings. B1-F013: the bounded worker stderr log was not removed on the
non-retryable worker-failure path, so a run left `od-quality-workers-*.log` files in the
temporary directory; the `os.unlink` now runs in a `finally` and a self-test leg asserts
zero leftovers on both the clean and the failing path. `B1-F014`: the committed B0 row of
`docs/LOCAL_AI_TASK_TIMES.csv` left its `notes` field unterminated, so appending the B1
row merged the two records under a strict CSV parser; the closing quote was added without
changing any recorded character, and the separate malformed row 24 remains untouched.
`B1-F015`, `B1-F016` and `B1-F017` were all found only by pushing to CI: a root-level
`timeout-minutes` is not valid workflow syntax and produced two zero-job failed runs with
no log; the worker entry-point self-test leg had encoded the Fedora `forkserver` default
and failed on the `fork`-defaulting CI image although the engine was correct on both; and
`actions/checkout@v4` defaults to `fetch-depth: 1`, so the three changed-file gates could
not resolve the merge base, printed `fatal: bad object` and exited 0 having analysed
nothing. The gates now resolve one changed-file list and fail loudly when the base object
is missing, and a workflow-structure self-test leg encodes both shapes. `B1-F018` and
`B1-F019` were found by running those fixed gates over a real changed-file list: a clang-tidy
signature whose digest covered the whole message set of the analysed corpus made a historical
`src/CadViewport.h` finding look new in a two-file run, so signatures are now `file:check`
with the message set compared as a set; and neither gate distinguished an unanalysable corpus
from a clean one, so `tidy` now exits 2 when no file was analysed and an analysis failure
absent from the baseline exits 2, while a baselined failure stays visible without blocking.
A third shape came from the CI toolchain itself: quality run `47645991543` for head `1c9142e`
failed at the scoped clang-tidy self-test leg with `fixture produced no clang-tidy finding`
although the same suite passed on the host, because clang-tidy 18.1.3 hides diagnostics that
live inside headers unless `HeaderFilterRegex` matches the path passed while 23.1.6 prints
them regardless. The fixture now sets `HeaderFilterRegex: '(^|/)(src|tests)/'`, which matches
the absolute paths `tidy.py` passes on both supported toolchains, and the project's own
`'^(src|tests)/'` entry - which matched none of those paths - is recorded as `B1-F020`;
**package B1.1 applies that pattern to the project `.clang-tidy` and regenerates the
reference-container tidy baseline with it**. The
**reference-container sanitizer suite was not executed**: the
build was killed by the host at `[332/516]` (`cc1plus` OOM) with ~3 GB of memory available;
the configuration step succeeded, and the Fedora host Clang run stays the authoritative
sanitizer evidence. The six `docs/architecture/<module>.md` files from the A4 plan's §13
row are **not delivered** and remain a follow-up documentation task.
The reference-container sanitizer suite **did** complete in CI: manual run `47638600746` of
`sanitizer.yml` (pinned Ubuntu 24.04 image, OCCT 7.9.3, `clang++ 18.1.3`,
`-fsanitize=address,undefined`, `OPENDESIGNER_TEST_TIMEOUT_SCALE: 5`) finished in 1 h 58 m 19 s
with **186/186 tests passed** and `Total Test time (real) = 2541.65 sec`, including the four
previously timed-out cylindrical legs at 94 s, 132 s, 60 s and 104 s. Its own classification
counts **2,266 occurrences, 13 unique stacks, 10 distinct issues** (LeakSanitizer 555
occurrences / 5 signatures / 1,151,608 bytes; UBSan 1,711 / 8 signatures; AddressSanitizer
0), and one leak cluster carries an application frame at `src/CommandPanelPositioner.cpp:273`
(260 occurrences, 2,080 bytes, 130 tests) which is recorded as an unresolved ownership
question for a later package rather than fixed or suppressed. The CI UBSan clusters report
`<no application frame>` where the Fedora host attributed them to
`NCollection_TListNode.hxx:52:6`, consistent with the CI OCCT build carrying no debug
information, so the classification is environment-specific. After the B1-F020 fix, **both
PR checks are green on head `55eb081`**: quality run `47655703711` (15 m 48 s,
`self-tests: 31 passed, 0 failed`, corpus gate reporting `0 mandatory, 34 informational
findings` with every finding marked `version_sensitive=True` because the CI analyzer versions
differ from the committed baseline) and Build run `47655703773` (41 m 10 s,
`100% tests passed, 0 tests failed out of 186`, `Total Test time (real) = 1737.82 sec`).

**Next step.** Open the PR against `develop` for maintainer review; do not merge and do not
enable the quality job as a required check until the maintainer confirms the recommendation
in `docs/quality-baseline/README.md`. B2 (explicit command-session invariants, the 166
`bugprone-unchecked-optional-access` findings) starts only after B1 is reviewed and approved.

### Package B1.1 — quality baseline alignment (2026-12-06)

**Branch `fix/v0.5.7-b1.1-quality-baseline-alignment`, baseline `7faf609` (the merge of PR
#94).** A focused follow-up to the merged B1: two tasks, no production C++ change.

- **B1-F020 resolved.** The project `.clang-tidy` `HeaderFilterRegex` is now
  `'(^|/)(src|tests)/'`. The B1 fixture pattern `'.*'` was a temporary diagnostic and is
  not committed; the chosen pattern matches both the absolute paths `tidy.py` passes and a
  repository-relative path, without matching a third-party path that merely contains `/src/`.
  Measured on the real corpus: header signatures went from **7 rows in 7 headers** (Fedora
  clang 23.1.6, old filter) to **118 rows in 44 headers** (reference container clang 18.1.3,
  new filter), largest `src/BRepSweepClearance.h` at 9. Third-party exclusion is enforced
  independently by `tidy.py`'s realpath post-filter, and is now covered by a self-test leg
  that asserts a Qt header produces no record.
- **Baseline authority moved to the reference container.** The committed B1 baseline had been
  generated on the Fedora 45 host (clang 23.1.6) while CI and the reference container run
  clang 18.1.3, so every CI run fired the B1-F016 version guard and downgraded every
  complexity and tier-M clang-tidy delta to `version_sensitive=True` information: the
  mandatory half of the static-analysis gate verified nothing in the reviewing environment.
  `metrics.json`, `warnings.json`, `tidy.json` and `formatting.json` are regenerated inside
  `ci/local-ci.sh quality`; the Fedora set is kept under
  `docs/quality-baseline/comparison/fedora-clang-23.1.6/`. `sanitizer.json` stays a Fedora
  host artifact, since the reference-container sanitizer suite was never executed.
- **Three engine findings closed.** `B1.1-F002`: `corpus.tool_versions()` probed `python`
  on `PATH`, which the Ubuntu 24.04 image does not have, so the container baseline recorded
  `python: "missing"`; it now probes `sys.executable`. `B1.1-F004`: files with neither a
  function nor a class record were invisible; `metrics.measure_corpus` now returns
  `unmeasured_files`, reported as **31** in the container against **9** on the host, and a
  newly unmeasured file is an informational gate finding. `B1.1-F003` records that libclang
  traversal itself diverges between the two toolchains - `src/SketchOverdrawTools.cpp` yields
  **18** `overdrawCandidates` under clang 18.1.3 against **47** under 23.1.6, with 908
  `UNKNOWN_CURSOR_KIND:Unknown template argument kind 153|154` skips on the older libclang -
  so function identity hashes are toolchain-dependent and the two baseline sets must never
  be mixed. `B1.1-F005` records the **23** files unanalysable in the container (10 of them
  the B1-F010 clang 18.1.3 `std::is_constructible_v` defect) as carried baseline context.
- **Validation.** Quality-tool self-tests **34/34** on the Fedora host and **34/34** in the
  reference container; the container corpus gate against the regenerated baseline reports
  **0 mandatory, 0 informational findings** with `unmeasured corpus files: 31 (carried from
  the baseline: 31)`; the Fedora host measuring against the container baseline also exits
  **0** with the version guard firing as designed. Container cleanup re-verified: `podman
  ps` empty after every run.

**Remaining B1.1 limitations.** 22 of the 31 zero-record container files are a genuine
coverage gap against the host; the first genuine changed-file CI validation of the mandatory
gates still needs a real production-code change and is an explicit **B2 acceptance
requirement**. **Next step:** push, open the PR, confirm `Build` and `Quality` green on the
final head, and hand the review to the maintainer; B2 starts only after B1.1 is merged.

### Package B2 — command-session invariants (2026-12-07)

**Branch `refactor/v0.5.7-b2-command-session-invariants`, baseline `dd0ef25` (the merge of
PR #95).** The first production-C++ package after B1: 23 files, +684/-435. No geometry,
tolerance, certification, persistence, selection or Undo/Redo behaviour changed.

- **The implicit `commandSession_` contract is now explicit.** `CadViewport` owns one
  engagement writer, `engageCommandSession(kind)`, which is the only place the optional is
  constructed; it writes with `commandSession_.emplace(CommandSession{})`. Every other
  access goes through one of three named readers: `activeSession(site)` for paths that
  require a session (it diagnoses a missing session through `reportAbsentSession` with the
  call site and returns `nullptr`, and the caller refuses the operation), `findSession()`
  as a silent probe for the legal-absence cases, and `beginCommandSession(...)` which
  returns the `CommandSession*` handle for the callers that engage and then use it.
  `closeCommandSession(bool)` is the single total closer. No new exception-based control
  flow, no weakened assertion, no silent swallow: an invalid access is diagnosed and the
  operation is refused, per approved decision D6.
- **B1-F010 is closed as a side effect (B2-F001).** The committed baseline recorded
  `failed_files: 23`, ten of them production translation units that clang 18.1.3 failed to
  compile with `is_constructible_v<CadViewport::CommandSession>` not satisfied. In the
  reference container after B2, `files_analysed` is **149** and `failed_files` is **13**, and
  all 13 are `no compile-database entry`: none of the ten production units fails any more,
  because the `emplace(CommandSession{})` shape is the form clang 18.1.3 accepts. The
  upstream defect is unchanged and the B1-F010 reproducer stays valid for a bare `emplace()`.
- **First genuine changed-file CI validation (B2-F002).** Rehearsed on the host with the
  exact CI command shapes over the 22 changed `src/` and `tests/` files: warnings
  `files_analysed=20, failed_files=0, correctness_class=0` exit **0**; tidy
  `files_analysed=20, failed_files=0, findings=7574, by_tier {'I': 7239, 'M': 335}` exit
  **0** with 154 new findings reported as informational only, which is the B1-F016 host-versus-
  container version guard working as designed. Neither gate printed `not applicable`, and
  no selected file failed to analyse. Changed-header coverage was measured: 36 header files
  produced findings, including both changed headers `src/CadViewport.h` (9) and
  `src/MainWindow.h` (1). **B2-F003** originally recorded the residual header-only gap:
  the B2-era `--only` filtered to `.cpp`. B3-Q3 subsequently implements dependency expansion
  and explicit inactive-Qt evidence (`e9d5039`). **Closed 2026-12-15.**
  [B3-Q3.4e.2 acceptance](B3_Q3_4E_ACCEPTANCE.md#approved-migration-and-final-acceptance)
  passed the pinned quality route after the approved one-row metrics migration.
  All 96 quality regressions and eight ownership checks passed. The report
  distinguishes prior CAD evidence from this quality run and records the
  remaining platform limits.
- **Cost of the contract, measured and not gated (B2-F004).** Host like-for-like corpus-wide:
  `ccn_gt_15_production` **85 -> 87**, with two new breach identities
  `src/MoveFace.cpp:startMoveFace` (16) and `src/SketchProfileExtrusionTools.cpp:finishProfileSweep`
  (16), both pushed over the threshold by the added refusal branches; `functions.production`
  960 -> 970; `classes_size.max_methods_production` 375 -> 381 and
  `max_physical_lines_production` 888 -> 923, the `CadViewport` class carrying the accessor
  layer. Both functions were already breaches in the container baseline (17 and 20), and
  new breach identities plus aggregate size metrics are informational by policy D10, so the
  container corpus gate printed `0 mandatory, 1 informational findings` - the informational
  being `corpus_file_count_change: class=test, new=107, old=106` from the new test unit.
  Mandatory metric classes (include cycles, upward include edges, kernel-boundary Qt includes,
  protected-path changes) stayed at zero.
- **Optional-access evidence.** Host clang-tidy 23.1.6, same 21-file command-session
  corpus and same `.clang-tidy` config on both sides: `bugprone-unchecked-optional-access`
  instances **163 -> 65** and tier-M findings **436 -> 338**, total findings 7679 -> 7646.
  At identity level, **7 identities disappeared, all tier M** - the check no longer fires
  at all in `src/BooleanOperations.cpp` (4), `src/DeleteFace.cpp` (1),
  `src/EdgeBlendOperations.cpp` (3), `src/FaceOperations.cpp` (4),
  `src/SelectionContext.cpp` (2), `src/SketchProjectionTools.cpp` (6) and
  `src/SketchTools.cpp` (17) - and **7 new identities appeared, all tier I**
  (`readability-qualified-auto`, `misc-const-correctness`, `misc-use-anonymous-namespace`),
  i.e. **no new correctness-class finding**. Of the 65 remaining instances, **33** sit on
  `commandSession_` lines inside functions that already guard the session at entry -
  `sketchExtendClick` returns on `!commandSession_` at `src/SketchExtendTools.cpp:34` before
  the access at line 41, `previewConstruction` guards at `src/ConstructionTools.cpp:385`
  before lines 405-434, `applyFaceState` guards at `src/MoveFace.cpp:635` before 639-641,
  and the drag handlers guard inline at `src/CadViewport.cpp:3284` - where clang-tidy cannot
  carry the guard across the intervening presentation calls. Those were deliberately left
  as they are: the package is a contract, not a mechanical check sweep.
- **Regression coverage.** `tests/CommandSessionInvariantTest.cpp` (wired into
  `OpenDesignerSelectionContextTests` behind `--session-invariants`, registered as the
  `command-session-invariants` leg) asserts that every session-requiring handler refuses
  when no session is active - including the numeric-preview schedule, consume and
  invalidate path, which must leave `pendingMoveNumeric_` clear and history untouched -
  that a new command replaces rather than reuses the live session, that Escape and a
  repeated cancel leave no session, that a wrong-kind handler leaves the live session
  untouched, and that closing a session is idempotent. Existing assertions preserved;
  no delays added, no GUI assertion weakened.
- **Validation.** Fedora host: `cmake --build build -j4` exit 0; `command-session-invariants`
  1/1 PASS; `command-|session` 48/48 PASS; `ci/validation.sh native` **189/189 PASS, 0 failed**
  (1343.32 s of test time); focused `ci/validation.sh sanitizer` over the session-lifetime
  legs **8/8 PASS** with no sanitizer diagnostics (33.13 s of test time); `quality.py selftest`
  34/34; `check --changed-from origin/develop` exit 0; scoped
  warnings and tidy gates exit 0. Reference container: `ci/local-ci.sh quality` exit 0 in
  25m49.6s with `0 mandatory, 1 informational findings`, and `ci/local-ci.sh cleanup` leaving
  `podman ps` empty. GitHub: the first Quality run of the pushed head (run `47897863005`)
  exited 1 with `8 mandatory, 12 new findings against tidy.json` over `changed source files:
  22`, while `Build` (run `47897863027`) exited 0. 8 of the 9 source findings sit on pre-B2
  lines, in the 10 translation units that had never contributed a baseline row because clang
  18.1.3 could not compile them (B2-F006); the findings in B2 code were closed in the source.
  The four baselines were regenerated in the reference container, and the scoped container
  gate over the changed files then reports `0 mandatory, 0 new findings` for warnings and
  tidy alike. `ci/validation.sh gui "command-|session|drawing"` is 51/51 PASS serially; under
  `-j2` one leg (`delete-part-sessions`) fails on X-server keyboard-focus contention and
  passes in isolation. The re-run on the delivered head `37feeff` is green: Quality run
  `47925516118` exit 0 in 16m11s with `merge base: dd0ef254125e7fc6a63796d25dbecf969c600db2`,
  `changed source or test files: 22`, warnings `files_analysed=20 failed_files=0` and
  clang-tidy `files_analysed=20 failed_files=0 findings=6691 unique_signatures=174`, both
  gates `0 mandatory, 0 new findings`, and Build run `47925516126` exit 0 in 24m51s. The
  delivery-records push re-triggered both workflows on the final PR head `292a00f` with the
  same outcome: Quality run `47935247294` exit 0 in 27m58s, Build run `47935247408` exit 0
  in 31m37s.

**Remaining B2 limitations.** 13 corpus files stay unanalysable in the reference container
(11 `tests/experimental/Section*` units, `tests/CommandPanelCrossScreenTest.cpp` gated on
Qt >= 6.11, `tests/experimental/BoxShadowObservation.cpp` gated on
`-DOPENDESIGNER_ENABLE_BOX_SHADOW=ON`); 31 zero-record container files against 9 on the
host (B1.1-F004 unchanged); a cached `CommandSession*` handle is valid only until the next
session-mutating call, and Qt signal callbacks reaching handlers outside the 22 audited
translation units are the known residual, mitigated by re-acquiring the handle after every
mutation or `emit`. The committed baselines were regenerated in the reference container at
B2-F006: tier M 1,093 -> 1,066, tier I 23,283 -> 23,696, `failed_files` 23 -> 13, and the
10 `clang-diagnostic-error` rows that had hidden those files from the baseline are gone.
**Maintainer physical acceptance (2026-12-08, PR #96 @ `9aa9e4e`).** The maintainer
completed the manual round on the Fedora KDE/Wayland desktop: **14/14 PASS, no
observations, no deviations** across checks **B2.01-B2.14**. The round was run by the
maintainer and is recorded as maintainer-reported; the scope it covered is the B2 manual
acceptance scope on record in this document and in PR #96 - the reviewer checklist
(numeric move-face preview with Tab and Escape, Enter committing exactly one Undo step
and Cancel committing none, a wrong-kind handler refused with the live session intact,
a second command replacing the live session without a crash or stale preview, command
-panel positioning under HiDPI scaling), the behaviours asserted by the
`command-session-invariants` leg, and the B0 carry-forward panel, focus and scaling
checks. This closes the package's outstanding manual acceptance requirement **for the
tested desktop configuration**; it does not close any of the limitations below.

**Next step:** the acceptance records are committed and pushed (documentation only),
`Quality` and `Build` are green on the acceptance head `9aa9e4e` (runs `47941299643`
and `47941299511`, `100% tests passed, 0 tests failed out of 187`, `Total Test time
(real) = 1383.78 sec`, both changed-file gates `0 mandatory, 0 new findings`), and
package B2 is **accepted for delivery**. The remaining step was the maintainer's merge
of PR #96; B3 (the `finishLocal` interface refactoring) starts only after that merge.
**Status correction (2026-12-09):** the maintainer has merged PR #96 into `develop` at
`95980d2`, so B2 is merged and B3 is authorised - see the B3 section below.

### Package B3 — `finishLocal` request interface (2026-12-09 delivery, 2026-12-10 acceptance: B3.1 design + B3.2/B3.2b implementation + B3.3 validation + B3.4 delivery + B3.5 maintainer physical acceptance)

Snapshot: branch `refactor/v0.5.7-b3-finishlocal-interface`, baseline `95980d2f16b6`
= `origin/develop` after the maintainer merged PR #96. Worktree
`/home/Jeroen/OpenDesigner-develop`. B3.1 is the approved interface decision; B3.2
implements it and B3.2b restores the `finishLocal` algorithm body byte-for-byte from
`95980d2` behind local aliases. The change is interface-only: no algorithm, tolerance,
certification gate or refusal message in `BRepReconstruction::finishLocal` changed.

- **Design (B3.1).** `BRepReconstruction::LocalEdit` (`src/BRepReconstruction.h:46-54`)
  carries the proposed candidate, the certified edit scope (`editRegion`, `affected`,
  `moved`), the `displacement` transform and the two defaulted policy switches
  (`allowSpline`, `stackedCylinderSeamPlane`). Every field is a reference to a
  caller-owned object, so a `LocalEdit` is call-scoped by construction: it cannot be
  stored in a plan, session, cache or member. The signature becomes
  `finishLocal(const Neighborhood& source, const LocalEdit& edit, Result& result,
  QString& error)` - **4** parameters instead of 10, with `source` kept separate because
  it is the certified input being compared against rather than part of the request.
  Call sites name each field with a C++20 designated initializer, which is what makes
  the empty-`moved`/identity-transform sites readable without a positional argument
  audit.
- **Conversion (B3.2).** All **13** call sites converted: 8 in
  `src/CylindricalMoveGeometry.cpp`, 1 in `src/BRepInvariantExtrusion.cpp`
  (`moveEllipticalCap`), 1 internal in `movePlanarLocal`'s `certify` lambda (the only
  site that sets both policy switches), 3 in `tests/CylindricalMoveGeometryTest.cpp`
  (`identityEdit`, `outsideEdit`, `looseEdit`). Production locals are named `localEdit`
  because `moveBoundaryBoss` already owns a `const BossRadiusEdit* edit` parameter.
  The changed regions were normalised with the project clang-format configuration over
  the changed line ranges only; no repository-wide formatting. B3.2b then reverted
  that normalisation inside `finishLocal`: the signature and a seven-line alias block
  are the only new text there, and the body is the parent's, character for character.
- **Lifetime, verified not assumed.** A standalone C++20 probe compiled with
  `clang++ -std=c++20 -fsanitize=address,undefined` showed reference members bound to
  braced-init-list and `gp_Trsf` temporaries inside a designated initializer are
  lifetime-extended to the `LocalEdit` object, so `.moved = {}` and `.moved = {local.target}`
  are safe.
- **B3-F001 (open, registered in `docs/CODE_QUALITY_AUDIT.md` §18).** The mandatory
  protected-path tolerance check cannot see the C++ literal form of the project's
  tolerances: `PROTECTED["geometric_tolerance"]` matches 18 lines in `src/`, 17 of them
  comments or refusal text, while `1.e-N` occurs on 324 lines in 49 files,
  `BRep_Tool::Tolerance` on 11 lines in 4 files and `Precision::Confusion` on 49 lines
  (50 occurrences) - none matched, and the `Tolerance(Angular|Linear|::Set)` alternation
  matches **0** lines. A relaxation of the `1.e-8` unaffected-area check (`areaMatches`
  on `coverage.positiveArea`) at `src/BRepReconstruction.cpp:246` would pass the gate
  silently. Registered as a measurement-engine gap; no gate code changed in B3.
- **B3-F002 (closed by B3.2b, not by baseline regeneration).** `quality.py check
  --changed-from origin/develop` on the B3.2 tree (`5016fb1`) exited 1 with one
  mandatory `protected_path_change` finding (`certification_gate`, `added=2`). Two
  certification lines changed text: `preservedOutside` because the rename reached it,
  and the `splineCoverage`/`coverage` ternary by clang-format reflow alone - its
  arguments are locals, so no `edit.` reference was involved. The gate keys protected
  occurrences on `(file, line, hash)` (`gate.py:214-238`), so either text change is
  substantive. B3.2b restores the parent body byte-for-byte behind seven local aliases,
  so every certification row carries its baseline hash again and the gate exits 0 with
  `0 mandatory, 0 informational findings`; the +7 line shift against the baseline rows
  is `line_shift_only`, which the gate does not report at all. No baseline was
  regenerated and no gate code changed.
- **B3-F003 (closed locally by B3-Q2.4 on 2026-12-12; historical finding registered
  in `docs/CODE_QUALITY_AUDIT.md` §18, found by B3.3, not caused by B3).** At B3.3,
  the reference-container quality route was not a clang-tidy gate.
  `ci/local-ci.sh run_quality` (script lines 219-235) runs `selftest`, then `check …
  --gate`, then `warnings … --gate`, then `tidy` and `format` with **no** `--gate`, so
  `tidy` and `format` are reports: a new tier-M clang-tidy finding in production code
  cannot fail the container route, and the run prints no gate verdict for tidy (the
  container report measured 24760 findings / 859 unique signatures, tier M 1064, tier
  I 23696). The GitHub `Quality` workflow does gate tidy on changed files, so the gap
  is route-specific rather than total. Registered as a finding; no gate changed.

**Validation executed (B3.2/B3.2b, targeted).** `cmake --build build -j4 --target
OpenDesignerCylindricalMoveTests OpenDesignerMoveFaceTests OpenDesignerEllipticalMoveTests
OpenDesignerInvariantSplineTests OpenDesignerSplineMoveTests` - exit 0, 39/39 steps,
0 errors, 0 warnings. `ctest -j2 -R` over the 17 direct `finishLocal` legs
(`cylindrical-move-geometry`, `local-neighborhood-move-geometry`,
`cylindrical-repeated-boss-imported`, `cylindrical-repeated-boss-geometry`,
`cylindrical-open-notch-geometry`, `cylindrical-pull-gap-geometry`,
`cylindrical-radius-geometry`, `cylindrical-independent-features`,
`cylindrical-boundary-follow-up-geometry`, `move-face-geometry`,
`move-face-spline-correspondence-reuse`, `elliptical-move-face-session`,
`cylindrical-open-notch-sessions`, `obround-move-face-geometry`,
`elliptical-move-face-geometry`, `invariant-spline-support-correspondence`,
`spline-move-face-geometry`) - **17/17 PASS, 0 failed**, `Total Test time (real) =
94.10 sec`. B3.2b re-ran the same three commands on the restored tree: the build
exited 0 with 12/12 steps, 0 errors and 0 warnings in 10.3 s; the same 17 legs
**17/17 PASS, 0 failed**, `Total Test time (real) = 91.88 sec`; and
`python3 tools/quality/quality.py check --changed-from origin/develop` exited **0**
with `0 mandatory, 0 informational findings`, `scoped against 10 changed files`,
`unmeasured corpus files: 9 (carried from the baseline: 9)` and the B1-F016 version
guard firing as a banner, in 38.4 s. Not run in that session: the remaining 172
local legs, the reference-container suite, the sanitizer suite, `quality.py selftest`,
and every manual GUI (Fedora KDE/Wayland, HiDPI) check.

**Validation executed (B3.3, full).** Incremental build `cmake --build build -j4`
exit 0, 129/129 steps, 0 errors, 0 warnings, 139.897 s. Full native suite
`ci/validation.sh native`: run 1 exit 8 at **188/189** with the single failure
`151 - source-independence-revolutions-hidpi (Timeout)` at 120.13 s against the
`TIMEOUT 120` registered at `CMakeLists.txt:651`, `Total Test time (real) = 1425.26
sec`; three isolated re-runs of that leg passed at 31.57 s, 32.33 s and 31.44 s, and
the clean re-run was **189/189 PASS** with `Total Test time (real) = 908.51 sec` and
a slowest leg of 67.48 s. Root cause of the timeout is CPU contention with the
concurrent container run (host load 13-17 on 16 cores), not a regression: the
operational rule is never to run `ci/local-ci.sh quality` concurrently with
`ci/validation.sh native`. Reference-container quality route `ci/local-ci.sh quality`
exit 0 in 1887 s: self-tests **34/34**, `check` gate **0 mandatory / 0 new** with
31 unmeasured corpus files carried, `warnings --gate` **0 mandatory / 0 new** with
`correctness_class=0` (123 warnings / 41 unique, 13 pre-existing
`no compile-database entry` failures carried), `format` advisory over 216/217 files
and 37184 lines. `python3 tools/quality/quality.py selftest` on the host: **34
passed, 0 failed**. `quality.py --changed-from origin/develop check` exit 0, **0
mandatory / 0 informational** across 10 changed files.

**Measurements against the committed baseline (toolchain-matched).** Baseline and
head were both measured in the pinned container (Ubuntu clang 18.1.3, Python 3.12.3)
because host clang 23.1.6 reports lower cyclomatic for untouched functions and yields
a spurious corpus delta. `finishLocal`: parameters **10 → 4**, cyclomatic **21 →
21**, nesting **3 → 3**, physical lines 42 → 49 (the alias block only). Corpus:
`parameters.gt_5_production` **28 → 27** while `parameters.max_production` stays
**10**, held by the untouched `EdgeBlendFeatures::changeSupport` - the deferred
item; `classes.production` **154 → 155** (`LocalEdit`); `complexity.ccn_gt_15_production`
**127 → 127** (`finishLocal` 21 replaced by `finishImpl` 19); `nesting.gt_6_production`
**25 → 25**; `length.gt_80_production` **47 → 47**. clang-tidy in
`src/BRepReconstruction.*`: tier M **19 → 17**, both removed findings from
`bugprone-easily-swappable-parameters` (4 → 2), tier I **430 → 430**,
`readability-function-cognitive-complexity` **11 → 11**. Protected certification:
all 30 baseline `certification_gate` rows for `src/BRepReconstruction.cpp` are
present at HEAD with identical hash sets, the three B3.2-disturbed lines keeping
`233 985c7cff75bc`, `242 2fb095d3064c` and `246 778862a04573` at line shifts 0,
+7 and +14.

**Not run in B3.3, and still outstanding:** the sanitizer suite, the opt-in legs
`viewport-pixel-scaling-framebuffer` (`-DOPENDESIGNER_ENABLE_HIDPI_FRAMEBUFFER_TEST=OFF`)
and `move-face-box-shadow-observation` (`OPENDESIGNER_ENABLE_BOX_SHADOW=OFF`), the
CI-gated `command-panel-cross-screen` and `experimental-whole-section-lines`, and
every manual GUI check on the Fedora KDE/Wayland desktop and on HiDPI displays.
189 test names register locally, CI runs 187. **Status correction (B3.5, 2026-12-10):**
the manual-GUI clause held until the maintainer's physical round recorded below; the
sanitizer suite, the opt-in and CI-gated legs and HiDPI/200% observation of the
`finishLocal` paths stay outstanding.

**Deferred by design.** `src/EdgeBlendFeatures.cpp` (`certifyFillet`, `certifyChamfer`,
§A3-F011) is **not** part of B3: no B3 commit touches it, and `parameters.max_production`
stays at 10 because of its `changeSupport` signature. B3-F001 and B3-F003 stay open.

**Delivered for review (B3.4, 2026-12-09).** The B3 commits are pushed on
`refactor/v0.5.7-b3-finishlocal-interface` and pull request
[ProtonJeroen/OpenDesigner#97](https://github.com/ProtonJeroen/OpenDesigner/pull/97)
was opened against `develop` at head `d4a4c1c` (13 files, `+850/-48`: 4 production
sources, 1 test, 8 documentation and handover files). Both required GitHub workflows
pass on that head: `Build` run `48422810553` **pass** in `26m33s` with
`100% tests passed, 0 tests failed out of 187` and
`Total Test time (real) = 1153.49 sec`; `quality.yml` run `48422810589` **pass** in
`15m27s` with self-tests `34 passed, 0 failed`, the no-new-regressions gate at
`0 mandatory, 0 informational findings`, changed-file warnings at `0 mandatory, 0
new findings`, and changed-file clang-tidy at `0 mandatory, 0 new findings against
tidy.json` over `files_analysed=4, findings=460, unique_signatures=49`. The changed-file
gate is green, so no baseline regeneration is required and the four committed baselines
stay untouched.

**Maintainer physical acceptance (B3.5, 2026-12-10, PR #97 @ `244c74b`).** The maintainer
completed the manual round against the accepted commit: **6/6 PASS, no notes, no
deviations** across checks **B3.01-B3.06** - B3.01 Planar Move Face, B3.02 Cylindrical
Move, B3.03 Radial Pull, B3.04 Delete Face, B3.05 Obround, B3.06 Undo/Redo and Cancel.
The round was run by the maintainer and is recorded as maintainer-reported: the report
carried check IDs, labels and results only, with no per-check procedure, no display-scaling
note and no environment line, so the scope wording in `docs/CODE_QUALITY_AUDIT.md` §18
is this repository's mapping of those labels onto the `finishLocal` call paths converted
in B3.2 - planar Move Face (`src/BRepReconstruction.cpp:654`), cylindrical Move
(`src/CylindricalMoveGeometry.cpp:795`), Radial Pull (`src/CylindricalMoveGeometry.cpp:1662`),
Delete Face (`CylindricalMoveGeometry::removeBoundaryFeature` at `:1549` →
`moveLocalNotch` / `moveBoundaryBoss` / `reconstructPlanarRimHole`), Obround
(`tests/ObroundMoveFaceTest.cpp`) and the OK/Enter-commits-one-Undo-step,
Cancel-commits-none session lifecycle. With this round the package's outstanding
manual acceptance requirement is **closed for the six paths above on the maintainer's
desktop**, and package B3 is **accepted for delivery**. Not closed: HiDPI/200%
observation of those paths, the reference-container sanitizer suite, the opt-in and
CI-gated legs, **B3-F001**, **B3-F003** and the `src/EdgeBlendFeatures.cpp` deferral;
the elliptical-cap site (`src/BRepInvariantExtrusion.cpp:185`, `moveEllipticalCap`) is
the one converted production call site with **no** check ID in this round.

**CI on the accepted head `244c74b`.** Both required workflows pass: `Build` run
`48429349758` **pass** in `27m23s` with `100% tests passed, 0 tests failed out of 187`
and `Total Test time (real) = 1195.03 sec` on `Open CASCADE Technology 7.9.3 (minimum
7.9.3, reference 7.9.3)`; `quality.yml` run `48429349781` **pass** in `15m9s` with
`merge base: 95980d2f16b6`, `changed source or test files: 5`, self-tests `34 passed,
0 failed`, the no-new-regressions gate at `0 mandatory, 0 informational findings`,
changed-file warnings at `0 mandatory, 0 new findings against warnings.json` with
`correctness_class=0`, changed-file clang-tidy at `files_analysed=4, findings=460,
unique_signatures=49, by_tier: {'I': 421, 'M': 39}` then `0 mandatory, 0 new findings
against tidy.json`, and formatting advisory `deviating_files=5, deviating_lines=3165,
errors=0`.

**Merge.** PR #97 was squash-merged into `develop` at `a662322`.

### B3 quality follow-up

- [ ] **B3-Q1 — geometric tolerance gate (B3-F001).** Review detector revision 2,
  removal checks and the matching baselines together. B3-Q1.7 fixes the two scanner
  gaps found in cloud review; 60/60 selftests pass and all seven revision-2 protected
  inventories and hash multisets are unchanged. See `LOCAL_AI_PROGRESS.md` §48.
- [x] **B3-Q2 — local container clang-tidy gate enforcement (B3-F003).** Implemented
  in `25776b9` and accepted locally by Q2.4 on 2026-12-12: pinned container quality
  exit 0, selftests **60/60 PASS**, checkout runner integrations **8/8 PASS**, explicit
  tidy gate **0 mandatory / 0 new**, no new analysis failures, unchanged baseline
  bytes and successful cleanup. Full-corpus scope, existing exit semantics and
  advisory formatting retained. Negative control passed in Q2.3; see
  `LOCAL_AI_PROGRESS.md` §49. Feature branch remains unmerged; header-only analysis
  is deferred to B3-Q3, which this task did not start. Delivered for review in
  [PR #99](https://github.com/ProtonJeroen/OpenDesigner/pull/99); Q2.5 adds permanent
  runner-test coverage to the Quality workflow. Actual workflow attempts and
  results are recorded in §49.

### B4 — Planar rim/hole readability (2026-12-21, delivered; open draft PR)

**Branch and baseline.** `refactor/v0.5.7-b4-planar-rim-hole`, baseline `c909fa2` — the
`origin/develop` tip when the round started; the B4 work was uncommitted in the working
tree until this record was written.

**Deliverable.** Design C (§9.3 of `docs/REFACTORING_PLAN.md`) applied to
`src/CylindricalMoveGeometry.cpp`: the inline refusal lambdas and evidence blocks inside
`reconstructPlanarRimHole` were extracted into named file-scope predicates and small
request/evidence types — `unsupported`, `HoleRequest`, `PlanarRimEdit`,
`WallNormalEvidence`/`wallNormalEvidence`, `RimSupportEvidence`/`rimSupportEvidence`,
`rimBoundedVoid`, `endsOnExteriorRims`, `RimEditOutcome`/`applyPlanarRimEdit` — and the
four rim-edit call sites (`movePlaneWithStationaryHoles`, `moveThroughHole`,
`removeBoundaryFeature`, `resizeRadius`) now pass a `HoleRequest` plus optional
`PlanarRimEdit` and `BRepReconstruction::Result` out-parameters. No algorithm change,
no new engine, no persistence or tolerance change.

**Measured complexity (B1 engine, host).** `reconstructPlanarRimHole` 167 → 88 lines,
CCN 77 → 40, parameters 8 → 6, block nesting 4 on both sides; the extracted
`applyPlanarRimEdit` measures 45 lines / CCN 19 / nesting 2 / 9 parameters and
`rimBoundedVoid` 22 / 7 / 2 / 7. The file has 32 functions, max nesting 6, mean CCN
22.5 and 12 functions over the module threshold. The §9.3 target "Depth 9 → ≤5" was
set with the A3 keyword counter and is recorded as a measurement discrepancy
(`docs/LOCAL_AI_PROGRESS.md` §59).

**Refusal lattice unchanged (B4's hard constraint).** Census over
`src/CylindricalMoveGeometry.cpp` HEAD vs working tree: **191 arms on both sides**, the
`(status, code, message)` multiset identical, 0 added and 0 removed. B4-path arms:
26, of which 3 carry verbatim-message assertions and 23 do not — see B4-EX1 below.

**Tests executed in this round.** `ci/validation.sh native` with
`OPENDESIGNER_VALIDATION_BUILD` pointing at the incremental build directory and the
filter `^cylindrical-|local-neighborhood-move-geometry$|move-face-(planar-frame-handedness|stacked-cylindrical-carrier)$|^source-independence-`:
**35/35 PASS**, total test time **291.77 s**, on a task-owned `Xvfb` display. The new
leg `cylindrical-planar-rim-contract` (2 s) passed, as did all **16 source-independence
legs** (8 standard + 8 HiDPI), re-executed here for the first time in this programme.

**Maintainer manual round — Kubuntu KDE.** PASS on all four checks: moving a planar
outer face adjacent to a through-hole, moving the hole, changing its radius, and
Undo/Redo. This is the only manual round completed for B4.

**Not completed.** The separate **Fedora KDE/Wayland** physical round for B4 has **not**
been run and must not be recorded as accepted. Still outstanding: the sanitizer suite,
the full CTest suite, GitHub Actions CI, physical HiDPI acceptance, and B4-EX1's 23
deferred arms (package B9).

**Pinned-container quality route on the final tree: PASS.** `ci/local-ci.sh quality`
in the reference image `localhost/opendesigner-ci-occt793-q34d:latest` exited **0**:
pinned clang-tidy 18.1.3 with 243 checks over 150 files, gate **0 mandatory / 73
new** findings with all 73 informational, compiler warnings **0 mandatory / 0
new**, architecture **0 mandatory / 0 new**, engine self-tests **64 passed / 0
failed**. The only informational complexity breaches are the two extracted helpers
(`applyPlanarRimEdit` 45 lines / CCN 19 / 9 params / nesting 2 and `rimBoundedVoid`
22 lines / CCN 7 / 7 params / nesting 2), identical to the host measurements. One
analysis failure is pre-existing and unrelated to B4: `tests/CommandPanelCrossScreenTest.cpp`
has no compile-database entry because that leg is gated out of the pinned image.

**HiDPI display behaviour (unresolved, pre-existing).** The HiDPI legs exit 139 with
`glXMakeCurrent() has failed!` when run against the live KDE/Wayland desktop and pass
under a task-owned `Xvfb` display; the causal link to the live compositor stays a
hypothesis, with no OCCT-side post-mortem and no debug information in the Release
test binary. The 8 HiDPI source-independence legs in the run above were executed under
the task-owned display.

**HiDPI failure, cause unresolved.** With `DISPLAY` pointing at the live KDE/Wayland
desktop the HiDPI legs exit 139 with `glXMakeCurrent() has failed!`; under a task-owned
Xvfb they pass. The link to the live compositor remains a **hypothesis** — the Release
test binary carries no debug info and no OCCT-side post-mortem was obtained — which is
why `ci/validation.sh` starts its own verified-free display.

### B4-EX1 — deferred refusal-message coverage (B9 debt, measured 2026-12-20)

B4 (planar rim/hole recognition in `src/CylindricalMoveGeometry.cpp`) is recorded
in `docs/REFACTORING_PLAN.md` §15 as exception **B4-EX1**: the criterion "every
refusal predicate covered by a named test" is met at **status** level only, and
the verbatim refusal-message assertions for **23 of the 26** refusal arms in the
B4 path are deferred to **B9** (package B9 = refusal-path coverage and test
architecture, plan §14; test maintainability §12). B4 is **not** recorded as
fully compliant.

Census as measured (re-measured 2026-12-21 with `census.py`-style line/brace
attribution over `src/CylindricalMoveGeometry.cpp` HEAD vs working tree, cross-referenced
against the string literals in `tests/CylindricalMoveGeometryTest.cpp`; the script is a
measurement aid, not part of `tools/quality/`, and the baseline was not touched):

| Scope | Arms | Asserted | Unasserted |
| --- | --- | --- | --- |
| `src/CylindricalMoveGeometry.cpp` HEAD vs working tree | 191 vs 191 | multiset identical | 0 added, 0 removed |
| B4-path functions | 26 | 3 | 23 |

- Asserted: 2 verbatim in `rimSupportEvidence`, 1 composed-message prefix in
  `reconstructPlanarRimHole` (`Cylinder recognized, but its current neighborhood cannot be
  certified: `, asserted with its appended neighbourhood error at
  `tests/CylindricalMoveGeometryTest.cpp:937`).
- `rimBoundedVoid` contributes 0 refusal arms and 2 `throw std::runtime_error`
  internal guards; `endsOnExteriorRims` contributes 0 arms.
- The identical HEAD/worktree multiset is what substantiates B4's
  no-refusal-change guarantee. It says nothing about per-arm coverage.

**Not established:** runtime reachability of the 23 arms. The Release test binary
carries no debug info and the probe produced no usable frames, so no arm below
may be assumed reachable, and no claim is made that each arm already has an
end-to-end status test — the contract test asserts specific statuses for specific
scenarios, which is not per-arm coverage.

B9 must, for each arm: (1) assess reachability from the current B-Rep; (2) add an
exact-message test where appropriate; (3) otherwise document why another approach
is used (status-only assertion, invariant check, or removal of an unreachable
guard). Rows are open by default.

| # | Function | Refusal message (verbatim) | Reachability | Exact-message test |
| --- | --- | --- | --- | --- |
| 1 | `wallNormalEvidence` | `Cylindrical wall material normal is undefined.` | not assessed | not added |
| 2 | `wallNormalEvidence` | `The current cylindrical patch has an ambiguous material normal.` | not assessed | not added |
| 3 | `applyPlanarRimEdit` | `Cannot resolve the selected planar patch in the hole neighborhood.` | not assessed | not added |
| 4 | `applyPlanarRimEdit` | `The selected plane is not one unique physical rim support.` | not assessed | not added |
| 5 | `applyPlanarRimEdit` | `The certified fill lost the selected planar support.` | not assessed | not added |
| 6 | `applyPlanarRimEdit` | `Moving the healed planar support failed: ` | not assessed | not added |
| 7 | `applyPlanarRimEdit` | `The planar edit changed material beyond its signed growth/shrink region.` | not assessed | not added |
| 8 | `reconstructPlanarRimHole` | `Hole movement must be finite and perpendicular to its cylinder axis.` | not assessed | not added |
| 9 | `reconstructPlanarRimHole` | `The rim planes do not bound one finite cylindrical void.` | not assessed | not added |
| 10 | `reconstructPlanarRimHole` | `The inferred cylindrical void crosses existing material.` | not assessed | not added |
| 11 | `reconstructPlanarRimHole` | `Current hole wall does not cover the cylinder bounded by its actual rim planes.` | not assessed | not added |
| 12 | `reconstructPlanarRimHole` | `The hole has additional cylindrical trims outside its rim supports.` | not assessed | not added |
| 13 | `reconstructPlanarRimHole` | `Filling the planar-rim cylindrical void failed independent material reconstruction.` | not assessed | not added |
| 14 | `reconstructPlanarRimHole` | `The current cylindrical void does not terminate on exterior rim surfaces; blind/interacting material is preserved.` | not assessed | not added |
| 15 | `reconstructPlanarRimHole` | `Requested cylinder and rim planes have no reliable finite intersection.` | not assessed | not added |
| 16 | `reconstructPlanarRimHole` | `The moved rim span intersects an unrelated void or leaves its certified surrounding material.` | not assessed | not added |
| 17 | `reconstructPlanarRimHole` | `Requested hole would end inside material beyond its current rim supports.` | not assessed | not added |
| 18 | `reconstructPlanarRimHole` | `Cylindrical reconstruction cannot preserve unrelated material or trimmed faces: ` | not assessed | not added |
| 19 | `reconstructPlanarRimHole` | `Reconstructed hole failed independent removed-material verification.` | not assessed | not added |
| 20 | `reconstructPlanarRimHole` | `Requested hole introduced an unintended analytic boundary surface.` | not assessed | not added |
| 21 | `reconstructPlanarRimHole` | `The moved planar support or stationary cylindrical opening disappeared.` | not assessed | not added |
| 22 | `reconstructPlanarRimHole` | `OCCT could not certify the requested cylinder/plane intersection: ` | not assessed | not added |
| 23 | `reconstructPlanarRimHole` | `Current rim planes could not certify the cylindrical material reconstruction: ` | not assessed | not added |

The 3 arms already asserted (`rimSupportEvidence` both, and the composed
neighbourhood-certification message in `reconstructPlanarRimHole`) stay asserted; B4's
tests must not be weakened while B9 closes the other 23.

## Delivered — v0.5.8 Native Wayland rendering (W1-W3e, unreleased)

**Goal:** render OpenDesigner on a Wayland compositor without an X11/GLX
dependency, using Qt6::OpenGLWidgets and the pinned Open CASCADE egl-gles kernel,
while keeping the existing GLX desktop path as the default build. Source Independence,
the 1e-6 reconstruction/topology tolerance ceiling and the certification gates are
unchanged by this work.

- [x] `CadViewportBase` is `QOpenGLWidget` under `-DOPENDESIGNER_ENABLE_NATIVE_WAYLAND=ON`
  and `QWidget` otherwise; one paint body (`renderFrame()`) serves `paintEvent()` in the
  GLX build and `paintGL()` in the EGL build, so the two backends cannot drift apart.
- [x] `paintEvent()`, `resizeEvent()` and `paintEngine()` and the
  `WA_PaintOnScreen`/`WA_NativeWindow`/`WA_NoSystemBackground` attributes exist only in
  the GLX build; the EGL build overrides `initializeGL()`/`resizeGL()`/`paintGL()` and
  lets `QOpenGLWidget` own the widget, its FBO and its paint lifecycle.
- [x] The kernel choice is a build contract, not a preference: the option is accepted
  only by a kernel exporting `OpenCASCADE_WITH_GLES2`, links `TKOpenGles` and otherwise
  refuses with an actionable error. Measured in the pinned Wayland container:
  `TKOpenGles count: 1`, `TKOpenGl count: 0`, `Qt OpenGLWidgets: 1`.
- [x] `WaylandFrameBuffer` (forces `SetFrameBufferSRGB(true,false)`), `WaylandWindow`
  (`Aspect_NeutralWindow` with `setDevicePixelRatio`), `chooseEglConfig()` over
  `eglGetConfigs`, `adoptEglContext()` and the `resetGlStateBeforeOcct()`/
  `resetGlStateAfterOcct()` bracket; the ES 3.0 default `QSurfaceFormat` is set at
  namespace scope before any window exists, and `initializeViewer()` refuses a non-wayland
  Qt platform with an actionable message.
- [x] `src/main.cpp` prefers `QT_QPA_PLATFORM=wayland` when `WAYLAND_DISPLAY` is set in
  the EGL build, and `xcb` in the GLX build when both `WAYLAND_DISPLAY` and `DISPLAY`
  exist, so the default build keeps its X11 behaviour on a mixed desktop.
- [x] Command panel surface repainted from theme colours only
  (`src/CommandPanelOverlay.cpp`): `QPalette::Window` fill, a title strip of
  `QPalette::Highlight` at alpha 96 down to the drag-handle label, and a 1 px
  `QPalette::WindowText` frame at alpha 160. No hard-coded colour; GLX-versus-Wayland
  colour differences are deferred to the future UI redesign.
- [x] Keyboard routing to the command-panel line edit is Wayland-gated in
  `eventFilter` with a `keyRoutingInProgress_` reentrancy guard and a
  `QPointer<QLineEdit> panelInput_` fed by a `FocusIn` branch; `src/CommandLineEdit.h`
  forwards `keyReleaseEvent` only when the window is active, which is the Qt 6.4.2
  Wayland input-method guard.
- [x] Reference environment: `ci/Containerfile.wayland` (OCCT 7.9.3 built with the
  egl-gles profile plus headless weston) and `ci/wayland-harness.sh`, which starts
  weston, prints the EGL/GL evidence and refuses to run tests without a verified EGL
  context. `ci/local-ci.sh` gained `wayland-image`, `wayland-versions`, `wayland-test`
  and `wayland-shell`.
- [x] Pinned-container Wayland suite at `-j1`: **31/31 PASS** (measured 2026-12-30)
  across viewport pixel scaling including HiDPI, rotate-face, selection, reference
  geometry, command sessions, command-session invariants and
  `window-close-lifecycle`. Environment evidence: weston 13.0.0 headless/pixman,
  Qt 6.4.2 `libqwayland-egl`, EGL 1.5 glvnd, OpenGL ES 3.2 Mesa/llvmpipe,
  FBO status `0x8cd5` (complete).
- [x] Maintainer physical acceptance on Fedora KDE/Wayland: opaque command panel
  background and border, Extrude numeric input with Ctrl+A and live preview, Enter
  confirming and Undo restoring the previous state, Move Face numeric input, Escape
  cancelling without geometry change, command panel dragging and resize, native Wayland
  rendering with normal window closure, and screenshots from both Wayland and GLX
  builds when Strata is not running.

### Validation and remaining items

- Wayland: 33/33 PASS, with 31 headless and 2 with verified seat focus.
- GLX: 190/190 PASS. Quality gate: PASS.
- D3 (mixed-DPI multi-monitor) stays open, and GLX-versus-Wayland colour differences
  remain deferred to the UI redesign.

## Planned — v0.6.0 Advanced Hole Editing

**Goal:** recognize and independently edit holes from current solid
geometry regardless of creation method. Begin with true circular cylindrical
holes and broaden to certified noncircular openings only in explicitly
separate increments; a visible elliptical rim may be a projection of a
circular hole, not necessarily an elliptic hole.

**Phase 6A — Cylindrical Hole Recognition (in progress).**
`CylindricalHoleRecognition::recognize` accepts a solid and one wall Face.
The initial scope requires two complete inner loops on planar supports,
including oblique rims and split cylindrical walls. It shares the planar
rim fill and exterior material checks with Move, Pull and Delete. Only a
certified through-hole returns wall and opening topology, axis, radius and
centerline depth.

**Phase 6A.2** also handles one or both openings split across coplanar
support Faces. Each group must agree across the rim within the existing
linear and angular limits. Its oriented boundary edges must form exactly
one cycle by shared vertices, followed by the same wall coverage, fill,
material equivalence and exterior checks. The result lists every incident
support Face on the isolated copy. Noncoplanar steps and intersecting cuts
remain outside this through-hole certificate.

**Phase 6A.3 — adaptive volume investigation (local implementation).**
The recognizer passes the isolated source and bounded void volumes from
their single-solid checks into the two material proofs within one evaluation.
Both Cuts and both Common results are measured independently. The oblique
fixture now needs six adaptive volume integrations, down from eight. The
remaining cost still precludes interactive use on this case. Protected-path
review, editing and UI integration remain open.

**Phase 6B — exact-diameter hole resize (local implementation, unmerged).**
`CylindricalMoveGeometry::resizeHoleDiameter(source, wall, diameter)` reuses
the Phase 6A recognition and the shared rim material certificate rather than
adding a second engine: `reconstructPlanarRimHole` is split into
`gatherHoleEvidence`, `certifyHoleEvidence` and `applyRimHoleEdit` over one
call-scoped `HoleEvidence`, and lateral Move, radial Pull and exact-diameter
resize all share it. A resize therefore pays one neighborhood isolation and
one material certificate. On the axis-aligned fixtures it pays **no** adaptive
volume integration at all (37 analytic measurements, 1 `neighborhood`, 1
`finishLocal`), asserted by the `cylindrical-hole-resize` leg; the oblique
recognition baseline still pays six. Input is an exact diameter, with
`radius = diameter/2` exact. Transformed (`TopLoc_Location`) and baked
(`BRepBuilderAPI_Transform`) solids, split cylindrical mantles and split
coplanar rim supports are supported. Outward bosses, lateral notches, blind
floors and crossing voids are refused with their existing named diagnostics.
A counterbore is a stack of certified cylindrical segments: the approved 6A
recognizer certifies the narrow lower wall, so that segment resizes on its own
and the shoulder is preserved exactly, while a request whose diameter crosses a
coaxial cylindrical wall adjoining a rim support is refused before any candidate
is built. Physical Fedora KDE/Wayland acceptance remains open.

Delivered on top of that geometry as **Phase 6B.2 — Resize Hole UI** (same
branch, still unmerged): the exact-diameter resize is an additive branch of the
existing cylindrical radial Pull, not a second command. Selecting a certified
hole wall in the Pull interaction takes the hole route at arrow creation
(`updateSelectedFaceArrow` probes `resizeHoleDiameter` at the wall's own current
diameter, so eligibility and the refusal diagnostic come from the evaluation the
operation would perform); boss, notch and uncertified walls keep the pre-existing
radial route and their own diagnostics. The command panel shows the final
diameter in mm (`Ø … mm` readout, "Final diameter in mm" tooltip), a typed value
is authoritative for the whole evaluation (`radius = diameter/2` exact, never
rebuilt from the round-tripped drag delta), and drag input keeps the existing
`2*(beforeRadius+delta)` canonical form. Live preview, OK/Enter commits exactly
one Undo step, Cancel/Esc commits none, and Part UUID, name, colour, visibility,
placement and browser position are preserved. Evaluation-local reuse is
session-scoped: the last certified candidate is keyed on the immutable pre-drag
B-Rep, the wall and the requested radius, so a repeated identical request re-applies
that candidate instead of paying the oblique void analysis again, while a
changed radius, a changed selection or a new session misses. No construction
history or persistent feature is introduced. Verified by the executed
`cylindrical-hole-resize-pull` leg (activation, drag, exact typed input,
cache hit/miss, confirm, Undo/Redo, selection change, atomic refusal below the
0.02 mm minimum, Cancel) plus 31/31 executed Pull, command-session and
cylindrical regression legs.

Phase 6C.1 adds the Move Hole geometry on the same branch, delivered as
`CylindricalMoveGeometry::moveHole(source, wall, displacement)`. It honours
the complete world-space vector: an axial component is never projected away,
and the destination cutter is re-intersected against the stock's actual
current planar rim supports, so an oblique move rebuilds the real elliptical
opening instead of inventing a historical end cap. The radius, the axis
direction and its orientation are preserved by construction, and the result
passes through the same through-hole evidence gate as resize. A displacement
that leaves the void unchanged — a pure axial move of a through-hole, or a
zero vector — is reported as `Code::Unchanged` with the source shape returned
untouched, which is what lets the interaction skip an Undo entry. The
executed `cylindrical-hole-move` leg proves exact translation against an
independent plain-Boolean expectation for mixed lateral and axial vectors,
axial inertness against the existing lateral `moveThroughHole`, transformed
solids in both baked and live-placement forms, split cylindrical walls and
split coplanar rim supports, an independent second hole, oblique openings,
near-boundary moves that stay inside the stock, the named refusals for
bosses, notches, blind floors, crossing voids and counterbore segments,
invalid input, source immutability and the evaluation-local performance
contract. Phase 6C.2 — the direction-reference and Point-to-Point
interaction — is not implemented yet.

- [ ] Identify complete or trimmed cylindrical inner walls, entrance/exit
  loops, axis, radius, depth and attachment topology directly from current
  B-Rep and adjacency; distinguish through-holes, blind holes, bores,
  notches and bosses and refuse ambiguous classifications.
- [x] **Resize hole** with exact diameter/radius, preserving valid neighboring
  material and unrelated openings. Support both original and transformed
  solids; no dependency on primitive metadata or stored Sketch history.
  Verified in source and behavior by the executed `cylindrical-hole-resize`
  geometry legs and the executed `cylindrical-hole-resize-pull` UI/session leg;
  merge into `develop` and physical Fedora KDE/Wayland acceptance at 100% and
  200% remain open, so this stays unreleased.
- [ ] **Move hole** by a complete world-space 3D displacement: a geometric
  direction reference (straight solid Edge, straight Sketch line, Construction
  Axis, planar Face normal or Workplane normal) with an exact signed distance
  and Reverse Direction, or Point-to-Point `B - A` from picked references.
  Integrate shared v0.5.3/0.5.4 picking and reference handling.
  **Phase 6C.1 geometry is delivered and verified** on branch
  `feature/v0.6.0-hole-recognition` by the executed `cylindrical-hole-move`
  leg: `CylindricalMoveGeometry::moveHole(source, wall, displacement)` honours
  an axial component instead of projecting it, preserves the radius, the axis
  direction and its orientation, re-intersects the destination cutter with the
  stock's actual current planar rim supports (oblique elliptical openings
  included, no invented end cap), reports a certified unchanged result as
  `Code::Unchanged` so no Undo entry is needed, and refuses bosses, notches,
  blind floors, crossing voids and counterbore segments atomically with their
  named diagnostics. The 6C.2 interaction, merge into `develop` and physical
  Fedora KDE/Wayland acceptance remain open, so this stays unreleased.
- [ ] **Delete hole** by reconstructing certified surrounding supports,
  restoring material accurately without changing unrelated Faces or holes;
  address filleted/chamfered entrances through existing Keep ON/OFF policy
  only where geometry supports it.
- [ ] Use the same behaviors on equivalent holes introduced by
  Sketch/Extrude Remove Material, Boolean Subtract and imported exact
  B-Reps (STEP capability subject to importer delivery).
- [ ] Distinguish straight cylindrical holes from noncircular spline/ellipse
  openings; plan noncircular opening Move/Resize/Delete as separately
  certified future work, never label it complete after cylindrical tests.
- [ ] Add geometry-first tests for mixed-profile solids with one/multiple
  holes, rotated Workplanes, near-boundary and interacting cases, persistence,
  Undo/Redo, invalid geometry and source-independent atomic refusal. Manual
  Fedora KDE/Wayland acceptance at 100% and 200%.

## Planned — Move Face direction from geometric references

- [x] Extend **3D Modeling > Move Face** with an explicit **Direction** reference
  selector. Preserve the current face-normal/manipulator direction as the default.
- [x] Allow direction from a selected **Face** (its normal, with explicit
  orientation), a straight **Edge** (tangent/axis), a **Sketch line**
  (line direction), an **Axis** or a **Workplane** normal, independent of how
  the target Part was created.
- [x] Allow **Point-to-Point** direction from two picked Sketch points;
  calculate the signed 3D vector from the first point to the second. Support
  construction points, Part vertices and snapped Sketch points where their
  positions are unambiguous.
- [x] Support **Reverse Direction**, signed exact distance, and live arrow/blue
  preview. Keep the **target Face** separate from the **direction reference**;
  references may belong to another Part or Workplane without editing them.
- [x] Resolve references in world coordinates, respecting Part and Workplane
  transforms; avoid reliance on primitive metadata or feature history.
  Reject zero-length vectors, ambiguous curved-face normals/curved-edge tangents
  and unsupported reconstruction with clear diagnostics.
- [x] Preserve existing OK/Cancel, Undo/Redo, Part identity and native Save/Open;
  test transformed geometry, all reference types, reverse/signed input,
  reference independence and safe refusal. (v0.5.3, planar Faces.)
- [x] **Move Face by Points**: displacement = full vector from a picked start
  point A to an end point B (Vertex, Point, Sketch point, center,
  intersection), no numeric input, no Reverse; a planar Face moves by
  `(B − A)·n`, so with A on the Face it lands in the plane through B. Coincident,
  parallel, stale/deleted/hidden and unsupported cases refused atomically.
  (v0.5.4, `move-face-by-points-sessions`.)
- [ ] Direction references for cylindrical hole/notch/boss walls (currently
  refused; they keep the v0.4.9 lateral reference controls).

## Planned — View display modes and Workplane activation workflow

- [x] Add **View > Wireframe** and **View > Shaded** display modes, with
  corresponding toolbar actions to switch the current 3D viewport mode.
  Keep the chosen display mode independent of Part selection and editing tools.
- [x] Add a **Show/Hide 3D Geometry** toggle to the View menu and toolbar.
  Temporarily hide or show all 3D solid geometry without changing individual
  Part visibility flags or deleting geometry. Keep Sketches, Workplanes and
  construction references available while solids are hidden.
- [x] Change **Edit Sketch** to activate the Sketch's Workplane (WP) and enter
  the sketch-editing context **without automatically rotating the camera**.
  Preserve the current camera position, orientation and zoom.
- [x] Provide a separate explicit **Look at Workplane / Normal to WP** view
  action, so users may choose when to align the camera to the Workplane.
  Activating a WP and rotating the view must be independent operations.
- [x] Preserve viewport mode, temporary 3D-geometry visibility and user-chosen
  camera orientation across appropriate tool changes; define any Save/Open
  persistence behavior explicitly (view modes are not saved). Selection/picking
  respects hidden solids. Fedora KDE consistency is part of manual acceptance.
- [x] Add focused viewport, Sketch session and UI regressions, including
  switching Wireframe/Shaded, toggling 3D solids and Edit Sketch without
  camera rotation (`workplane-reference-sessions`, `sketch-drawing`).
- [x] Add a **Show/Hide Workplanes** view toggle next to Show/Hide 3D Geometry:
  Workplane frames, rings and their Sketches are not drawn, pickable or snap
  targets; Axes/Points/solids unaffected; flags, `.odc` and Undo untouched;
  activation, Edit Sketch and new Workplanes show them again. (v0.5.4,
  `workplane-visibility-sessions`.)

## Planned — Workplane frame visibility and minimum extent

- [x] **Fix WP Move/Rotate preview:** the Workplane frame/ring must remain
  visible throughout translation and rotation previews, including active and
  inactive appearance, without flicker or disappearing behind the manipulator.
  Keep the preview aligned with the transformed WP and restore the original on Cancel.
- [x] **Minimum Workplane frame extent:** enforce at least **100 × 100 mm** in
  Workplane-local coordinates, centered around the content-derived frame when
  smaller. Larger Sketch contents must continue to expand the frame dynamically;
  never clip them or change underlying Sketch/Workplane geometry.
- [x] **Reduce active green frame ring width from 15 mm to 10 mm**; keep its
  open-ring styling and existing transparency unless separately changed.
  Apply consistent geometry to active/inactive and transformed previews.
- [x] Keep these as presentation-only changes; preserve picking, transforms,
  Undo/Redo, active-WP state and native Save/Open. Add focused normal/HiDPI
  viewport checks for small/empty WPs, Move/Rotate previews and Cancel. (v0.5.3)

## Planned — Sweep, Loft, and Materials & Colors

These are **future milestones, not yet implemented**. Proposed numbering and order
are provisional and should be agreed before implementation. The shared
`ModelingOperation` contract from v0.4.8 (New Solid, Add Material, Remove
Material), existing certified Profile Builder, OCCT Boolean utilities,
Command Panels, target picking and history should be reused rather than
duplicated.

### Sweep — profile along a path (after Sketch/reference foundations)

- [ ] **3D Modeling > Sweep**: sweep one certified, closed 2D profile along a
  selectable continuous path; start with lines, circular arcs and connected
  segment/arc paths, including transformed Sketch/workplane references.
- [ ] Support **New Solid**, **Add Material** and **Remove Material** with the same
  operation selection and eligible Active Part / explicit viewport target override
  semantics as Extrude and Revolve.
- [ ] Add **3D multipoint interpolating spline paths** through spatial points
  not restricted to one Workplane. Support creating/editing path points and
  using construction/Sketch/solid references where unambiguous; persist exact
  curves through transforms, duplication, Save/Open and Undo/Redo.
- [ ] Support both planar and spatial Sweep paths, including certified spline/
  B-spline paths, in addition to the initial line/arc rollout. Explicitly stage
  delivery; 3D spline support is required for the completed Sweep milestone.
- [ ] Define deterministic section orientation along the path, path direction,
  closed-path handling, corner transitions and self-intersection refusal before
  implementation. For 3D paths, specify the moving frame and predictable
  profile rotation/twist behavior, including inflections and near-zero curvature;
  reject undefined frames or offer an explicit, documented reference.
  Reject invalid/non-manifold or ambiguous results atomically.
- [ ] Live result preview; exact inputs where applicable; OK/Cancel/Escape,
  one-step Undo/Redo, stable target Part identity/properties and native Save/Open.
- [ ] Focused kernel, session, Boolean, history and persistence tests; native
  Fedora KDE acceptance before publication.
- [ ] Future extensions: controlled twist, variable scale and guide rails,
  separately scoped rather than promised in the initial milestone.

### Loft — solid through multiple sections (after Sweep)

- [ ] **3D Modeling > Loft**: create a valid solid between at least two ordered,
  certified closed Sketch profiles on different Workplanes; support more than
  two sections when geometrically valid.
- [ ] Support **New Solid**, **Add Material** and **Remove Material**, reusing
  existing target selection, Boolean result validation and history.
- [ ] Define section ordering, orientation, matching/correspondence of vertices
  and edges, periodic seams and transitions between different profile shapes.
  Support circular-to-rectangular and other mixed-section examples only where
  OCCT can produce a certified valid solid; do not silently repair ambiguity.
- [ ] Live result preview, stable target identity, safe Cancel/Escape,
  Undo/Redo and native Save/Open.
- [ ] Focused geometry, session, Boolean and persistence regressions; native
  Fedora KDE acceptance before publication.
- [ ] Future extensions: guide rails, tangent/continuity constraints and
  advanced surface lofts.

### Fillet & Chamfer — v0.5.0 creation and feature-aware editing

Single-edge constant-radius Fillet and equal-distance Chamfer are implemented
through the existing command panel, blue previews and FaceChange history.
Separated transitions now support certified geometric recognition, Edit commands,
orange dimension dragging, sharp Delete Face restoration and Keep ON/OFF during
supported planar Move/Pull and supporting-cap Rotate. Optional native recipes
retain sharp support geometry and are checked against the current B-Rep.
Initial creation was manually accepted on Fedora KDE; new feature-aware controls
still require manual acceptance. Targeted tests only were run for this update.
See [implementation, limitations and Fedora KDE checklist](FILLET_CHAMFER.md).
The broader multi-edge milestone below remains future work.

- [x] Add separate **3D Modeling > Fillet** and **3D Modeling > Chamfer**
  commands, accessible from toolbar and appropriate edge context menus.
- [ ] **Fillet (round)**: apply a constant-radius blend to one or multiple
  selected solid edges; support internal/concave and external/convex edges
  where the resulting B-Rep is valid. Provide exact radius input (mm).
- [ ] **Chamfer (bevel)**: bevel one or multiple solid edges with exact
  equal-distance input initially; later add asymmetric two-distance and
  distance-angle modes, with an unambiguous face-side convention.
- [ ] Reuse typed Edge selection and allow multi-edge selection on the same
  Part; explicitly handle or reject adjacent-edge junctions, tangencies,
  short edges and overlapping treatments without corrupting geometry.
- [ ] Show a live, non-destructive blue result preview with OK/Cancel/Escape;
  preserve Part UUID, appearance, placement, browser order, single-command
  Undo/Redo and native Save/Open.
- [ ] Reuse OCCT B-Rep fillet/chamfer algorithms and existing shape validation
  and normalization. Refuse failed, degenerate or non-manifold results safely,
  leaving the original Part unchanged.
- [ ] Cover box edges, internal/outer edges, multiple edges, transformed Parts,
  valid/invalid radii or distances, edge junctions, preview cleanup,
  Undo/Redo and persistence with focused headless and session tests.
- [ ] Stage development for efficiency: **(A)** constant-radius single-edge
  Fillet, **(B)** equal-distance single-edge Chamfer, **(C)** multi-edge/junction
  handling and expanded modes, followed by manual Fedora KDE acceptance.
- [ ] Advanced variable-radius fillets, face-to-face blends, setback corners,
  and complex freeform transitions remain future work; no blanket claim that
  all OCCT-valid geometry is editable.

### Blend priorities and geometry-first acceptance

Existing narrowly certified capabilities (see v0.5.0–v0.5.2 and
[FILLET_CHAMFER.md](FILLET_CHAMFER.md)):

- [x] Single straight-edge constant-radius Fillet and equal-distance Chamfer
  creation; documented separated planar-support transition Edit/Delete and
  applicable Keep ON/OFF via the existing sessions and sharp reconstruction.
- [x] Supported complete circular plane/cylinder rim, hole-rim and boss-foot
  Fillets with certified recipes; supported plane/cone circular Fillets and
  equal-distance conical Chamfers, including narrow recipe-free conical recovery.
- [x] Supported absolute Edit Fillet/Edit Chamfer and sharp Delete, with
  certified Keep ON/OFF for the documented planar cap Move/Pull cases and
  separated planar supporting-cap Rotate cases. These are automated certified
  scopes, not a claim of completed manual acceptance for every blend variant.
  Circular/conical cap Rotate and unsupported body-wall edits still refuse.

Future priority requirements, **not completed and not assigned new versions**:

- [ ] **Elliptical edge Fillets:** exact noncircular rims, support continuity,
  trim/adjacency and sharp-support reconstruction with independent material proof.
- [ ] **Spline-edge Fillets:** certified exact curve/support classes, not mesh
  approximations or a blanket promise that any spline boundary is editable.
- [ ] **Complex surface transitions:** multi-edge junctions, interacting blends,
  face-to-face/freeform transitions, setback corners and controlled topology changes.
- [ ] **Variable-radius Fillets:** defined radius law, exact support/continuity,
  safe range/refusal policy and independent regression oracles.
- [ ] **Advanced Chamfers:** asymmetric two-distance, distance-angle and other
  separately certified modes, with explicit face-side and junction semantics.
- [ ] **Imported STEP Fillets:** recognize supported features from exact surface
  geometry, continuity, adjacent Faces, trims, orientation and material side.
  A cylinder/torus alone is not a Fillet. Reuse the existing v0.5.1/v0.5.2
  recognition and sharp-support infrastructure. Optional native recipes may
  accelerate/hint, but must not be mandatory for equivalent certified B-Reps.
  Generic imported circular transition recovery is still pending; narrow
  recipe-free conical/rectangular-stock cases do not establish general parity.
- [ ] **History-independent Edit/Delete Fillet wherever certified:** the same
  geometric criteria and material certificates must govern equivalent native
  and imported B-Reps; prove ambiguity/refusal and unsupported representations.
  Synthetic source-independent cases may precede the STEP importer milestone;
  actual STEP roundtrip acceptance remains tied to CAD interoperability delivery.
- [ ] **Chamfers as ordinary B-Rep Faces:** preserve ordinary certified Move,
  Rotate, Pull/Resize or Delete eligibility without mandatory Chamfer identity.
  Optional specialized recognition may enable Edit distance, sharp Delete and
  Keep ON/OFF; never classify every planar transition as a Chamfer. Apply the
  same rules to native and imported geometry, with unsupported operations refused.
- [ ] **Blended-solid regressions across Move, Rotate, Pull and Delete:** extend
  existing straight/circular/conical cases to supported new profiles and imports,
  both Keep states, unrelated holes/blends/material, reversed/transformed topology,
  failure atomicity, Part identity, preview, Undo/Redo and native persistence.
  Test supported outcomes and expected safe refusals separately; surface type,
  recipes or equal volume alone never certify success.

No future blend item replaces the preserved Sweep, Loft, advanced Hole Editing,
assembly, reference, Sketch, interoperability or platform milestones. Agree any
new version/priority allocation explicitly (see scheduling boundaries above).

### Materials & Colors — Part and Face appearance (future milestone)

- [ ] **Part-level appearance**: edit an individual Part's default color and
  visual finish through the Structure Browser, viewport context menu and/or a
  properties panel. Existing Part color and native persistence are the starting
  point; preserve backward compatibility.
- [ ] **Part-level engineering material**: choose a built-in material (e.g.
  steel, stainless steel, aluminum, plastics) or define a custom material with
  density and appearance attributes. Compute volume and mass from the certified
  solid and material density, with explicit units.
- [ ] **Per-Face appearance overrides**: select one or multiple Faces and assign
  a color and/or surface finish independent of the Part's engineering material.
  Unassigned Faces inherit the Part appearance. Provide **Reset to Part
  Appearance**; an appearance override must not silently change mass/density.
- [ ] Support color, transparency, metallic/roughness and other feasible OCCT
  viewport properties consistently, while distinguishing engineering material
  from display appearance.
- [ ] Ensure Undo/Redo, duplication, transforms, visibility, Structure Browser
  updates and native Save/Open preserve both Part-level and Face-level values.
- [ ] Define a **topology-change policy** for Extrude, Revolve, Boolean and
  Move/Rotate/Align/Delete Face: keep a Face override only where mapping to the
  resulting Face is reliably established; new or ambiguous Faces inherit the
  Part appearance instead of misassigning a stored color. Test split/merged/
  deleted Faces, Undo/Redo and Save/Open.
- [ ] Implement incrementally: **(A)** Part colors/material library and mass,
  **(B)** Face overrides/inheritance/reset, **(C)** topology-safe transfer.
  Focused tests and manual Fedora KDE acceptance at each stage.

### Related future milestones (provisional ordering)

- [ ] **Broader Move Cylindrical Face reconstruction:** extend the certified
  v0.4.9 hole/boss implementation to the remaining Issue #51 cases described above.
- [ ] **Assemblies and Structure Browser**:
  hierarchical single-file Parts/subassemblies with optional externally stored
  components and explicit assembly-level transforms.
- [ ] **Geometric Align**: align Parts and assemblies using
  Face-to-Face, Axis-to-Axis, Vertex-to-Vertex and Point-to-Point references,
  including points derived from Sketch/Workplane geometry.
- [ ] **CAD exchange**: STEP/IGES/STL, followed by GLB/glTF
  and FBX import/export, with documented geometry/material/assembly fidelity.
- [ ] **Standard Parts library** and wider technical material presets; evaluate
  library integration with Assemblies and Materials & Colors.
- [ ] **Platform-independent Touch Mode** in Settings for desktop and future
  iPadOS/Android tablet targets; keep conventional desktop controls available.
- [ ] **OCCT 8.x kernel evaluation**: after 7.9.3 is the settled reference, build and
  run the full registered suite against 8.x in a dedicated branch, record the
  reconstruction, certification and topology-count differences, and only then raise
  the minimum/reference version. See the validation procedure in
  [the kernel policy](OCCT_KERNEL_POLICY.md).
- [ ] **Code Quality & Architecture Audit** — **the next planned development phase**,
  approved to follow PR #88 (recorded 2026-12-04; A1 merged as PR #89, A2 merged as PR
  #90, A3 merged as PR #91, A4 delivered as the prioritisation plan, merged as PR #92;
  implementation package **B0 is delivered as PR #93, physically accepted 10/10 and merged
  by the maintainer**, **package B1 (permanent quality controls) is delivered and merged as
  PR #94**, and **B1.1, B2 and B3 merged via PRs #95–#97**; **B4 is delivered and open as a
  draft PR against `develop`, not merged**. B5–B10 are not started). Scope: official
  `CODING_STANDARDS.md`, readability and maintainability assessment, architectural
  separation and dependency review, static analysis (clang-tidy) and formatting
  (clang-format) integrated as automated quality gates, function and file
  **complexity measurement**, code-duplication assessment, and **controlled
  behaviour-preserving refactoring** under the existing certification gates — every
  refactor keeps the registered suite green and the 1e-6 / 1e-7 / 1e-8 / 1e-12
  tolerances untouched, plus permanent code-review requirements for AI-assisted
  development. `BRepReconstruction.cpp` now carries carrier recognition,
  reconstruction and certification responsibilities that should be separated; record
  it as audit input rather than refactoring it during a feature task. A4 does record it —
  as design B, package B5 — and implements nothing: the audit's next action is package
  **B0**, the reliable validation environment, because A3-F007 currently makes every
  headless full-suite run carry two permanent failures.
- [ ] **3D copilot/local AI** as a later, separately scoped milestone.

## Planned — Platform builds, packaging and tablet validation

Agreed targets (2026-11-11); these are planned deliverables, not certified builds.

- [ ] Use shared CMake presets and pinned compatible Qt/OCCT dependencies for
  Linux x86_64, Windows x64 and macOS Apple Silicon ARM64 (local Mac M1).
  Establish native build/test workflows and automated platform artifacts. The
  pinned kernel is OCCT 7.9.3 (see [the kernel policy](OCCT_KERNEL_POLICY.md)):
  packages ship their own OCCT runtime, so the user's installed system OCCT must
  not decide whether a packaged OpenDesigner runs, and OCCT's Public License
  redistribution terms must be complied with.
- [ ] Package Linux AppImage, Windows portable ZIP and macOS app/DMG with
  required libraries/plugins/resources. Select an older supported Linux build
  baseline and publish tested distro/graphics/runtime requirements; do not
  imply universal AppImage compatibility. Intel macOS is a later target.
- [ ] Test Linux releases on Ubuntu, Fedora KDE and Debian; separately validate
  relevant X11/Wayland, graphics and HiDPI behavior. Add clean-machine Windows
  and macOS installation/runtime checks.
- [ ] After desktop build foundations, create iPadOS and Android proof builds
  for startup, viewport, model opening/saving and basic modeling. Validate
  mobile Qt/OCCT builds and graphics compatibility.
- [ ] **Mouse and keyboard are acceptable for initial iPadOS/Android testing**;
  resolve platform input shortcuts, pointer behavior and file access as needed.
  Touch/stylus UI optimization is not a prerequisite for these technical builds.
- [ ] Later implement platform-independent Touch Mode in Settings and optimized
  tablet/stylus interaction, retaining conventional mouse/keyboard controls.

### v0.5.1 — circular-edge Fillets

- [x] Extend the existing constant-radius OCCT engine to complete circular contours.
- [x] Plane/cylinder recipes for outer rims, through-hole rims and boss feet;
  unique toroidal transition recognition, absolute Edit Fillet and sharp deletion.
- [x] Reuse orange radius Pull, blue preview, native recipes and history.
- [x] Certified perpendicular planar cap Move/Pull with circular recipes and Keep ON/OFF; preserve unaffected transitions.
- [ ] Circular cylindrical-wall radial/lateral edits and supporting-face Rotate.
- [ ] Imported circular transition recovery without native recipes.
- [ ] Editable split supporting/transition face sets and general analytic carriers.
- [ ] Manual DellJV Fedora KDE/Wayland acceptance (see FILLET_CHAMFER.md).

Elliptical, spline and freeform fillets remain future work. Circular contour
creation does not imply arbitrary curved support reconstruction is available.

### v0.5.2 — conical edge blends

- [x] Analytic certification of plane/cone Fillets (coaxial torus, G1 on full
  circles) and equal-distance Chamfers (coaxial cone band, distance measured
  along each support from the sharp edge); ambiguity rule and body-cone guard.
- [x] Recipe-free recognition of conical solids (two planar caps, one body cone,
  one transition per cap) with sharp frustum replay and material equivalence.
- [x] Conical Fillet and Chamfer creation through existing kernel paths; recipe
  `cones` support persisted as edge-blend recipe version 3 (document schema unchanged).
- [x] Edit Fillet / Edit Chamfer, Delete with sharp reconstruction, Undo/Redo,
  Save/Open, Duplicate (v0.5.1 recipe-copy convention).
- [x] Planar cap Pull/Move with Keep ON/OFF; unrelated transitions preserved.
- [x] Safe refusals: cap Rotate (coaxiality), body-cone Pull/Move/Delete,
  stepped/ambiguous/unequal geometry.
- [ ] Manual DellJV Fedora KDE/Wayland acceptance (normal and HiDPI).
- [ ] Optional/future: cap rotation with circular transitions, pointed cones,
  conical holes with blends, plane/cylinder rim Chamfer recipes, recipe-free
  cylinder recognition.

### v0.5.3 — Workplane and reference foundation

See [Workplane references](WORKPLANE_REFERENCES.md) for the design.

- [x] Synthetic `direct-modeling-recovery-document` fixture, no private `.odc`
  dependency (separate PR, work package 0).
- [x] Camera decoupling: Workplane activation / Edit Sketch never move the
  camera; explicit **View → Look at Workplane** (+ 2D toolbar and context menu).
- [x] Workplane frame: 10 mm ring, 100 × 100 mm minimum opening, visible blue
  frame during Move/Rotate previews.
- [x] Axes and Points: Axis from conical faces, Axis normal to a Face/Workplane
  at a point, Point from Sketch point/center/intersection and Axis from Sketch
  line through shared reference picking.
- [x] Unified reference resolution (`References`), picking and snapping for
  Part, Face, Edge, Vertex, Axis, Workplane, Point, Sketch line and Sketch
  points (endpoint, midpoint, center, construction point, intersection), with
  stale/hidden/deleted refusal.
- [x] Move Face direction from Edge, Sketch line, Axis, Face, Workplane and
  Point to Point, with Reverse and exact distance (planar Faces).
- [x] View → Wireframe / Shaded and Show/Hide 3D Geometry (view-level, unsaved).
- [ ] Manual DellJV Fedora KDE/Wayland acceptance at 100 % and 200 %
  ([checklist](WORKPLANE_REFERENCES.md#10-manual-acceptance-fedora-kdewayland-100--and-qt_scale_factor2)).
- [ ] Open: reference picking for Rotate/Align Face and Revolve axes through the
  shared picker; direction references for cylindrical walls; solid-edge
  intersection points; persistent (associative) references remain out of scope.

### v0.5.4 — Show/Hide Workplanes and Move Face by Points

- [x] **View → Show Workplanes** toggle (menu and 3D toolbar): hides Workplane
  frames, active rings, labels and all Sketches on Workplanes for drawing,
  picking, snapping and reference resolution; Axes, Points and solids stay.
  View state only (no flags, `.odc`, Undo or dirty change); exact restore,
  individually hidden objects stay hidden; independent of Show/Hide 3D Geometry
  and Wireframe/Shaded. Activating a Workplane, Edit Sketch and creating or
  editing a Workplane switch it back on
  ([details](WORKPLANE_REFERENCES.md#56-showhide-workplanes-v054)).
- [x] **Move Face by Points**: A → B displacement through the shared reference
  picker/resolver and the certified planar Move Face path with offset
  `(B − A)·n`; read-only `|AB|` and normal offset; picking again replaces B,
  *Pick start point again* restarts A; one Undo step on OK
  ([details](MOVE_FACE.md#move-face-by-points-v054)).
- [ ] Manual DellJV Fedora KDE/Wayland acceptance at 100 % and 200 %
  (WORKPLANE_REFERENCES.md §10 items 8–12, MOVE_FACE.md By Points checklist).
- Moved to **v0.5.5**: exact ellipse/elliptical arc Sketch modeling, exact
  projection and 2D interpolating splines.
