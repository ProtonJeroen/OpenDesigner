# Rotate Face (v0.3.6)

Select one planar Face and choose **Rotate Face** from its context menu or from
**Modeling**. Choose a straight boundary edge or a projected World X, Y or Z
reference axis. World axes are projected into the selected plane; an axis normal
to that plane is rejected. The orange ring marks the axis and pivot. Drag the
ring or enter a signed angle in degrees. Positive and negative values follow
the right-hand direction of the displayed axis. Existing angle snapping applies
to a drag; hold Shift to bypass it. Numeric entry is exact.

The translucent candidate is a preview. **OK/Enter** commits one operation;
**Cancel/Esc**, closing the parameter panel, or switching tools discards it.
One Undo restores the original shape and primitive parameters; Redo restores the
cached result. The part slot, name, color, visibility and Structure Browser row
remain stable. A directly edited primitive becomes GeneralBRep, as it does for
Move Face. The reference edge is selected again for each new Rotate Face command.

## Supported cases and refusal behavior (v0.3.6)

Rotate Face keeps the existing OCCT DraftAngle construction and adds the shared
[planar material-cell reconstruction path](BREP_RECONSTRUCTION.md) when that
builder cannot reliably cross a topology event. Final normalization merges safe
coplanar faces and collinear segments, with Common-confirmed material equivalence.
The expected signed target plane, valid closed single solid, analytic supports,
self-interference and intended material distribution remain acceptance conditions.
No sweep/revolve bridge is created.

The Unite staircase riser now reaches **+75° about +Y through (60,0,50)**, beyond
the v0.3.5 failure where the z=90 cap must disappear. Seven necessary faces remain,
with obsolete cap edges/vertices removed. Negative rotations preserve the existing
overhang behavior: -75° retains eight necessary faces rather than clipping the
result to the original bounding box. Independent material probes and exact
piecewise-linear volume integration cover ±60°, ±75°, 68.1° and 68.3° around the
cap-disappearance threshold. Ordinary signed Box rotations remain tested.

The new path requires all-planar supports, one target-plane patch, at most 12
planes and 32 source cells, and a target normal remaining on its original side
(approximately below 90°). The numeric command still accepts finite angles below
179° in magnitude for the existing builder; that is not a promise that all such
angles can be rebuilt. Curved targets, unsupported surfaces, ambiguous partitions,
unbounded/degenerate intersections and complete target disappearance are refused.

Final target mapping follows the requested plane after unification, rather than
an obsolete edge or face index. CommandSession still owns the immutable source,
orange ring, blue full-solid preview, Cancel/OK and one cached history entry.
The larger-angle riser cases also run through preview/cleanup/Undo/Redo tests.
Manual Fedora KDE verification of v0.3.6 is pending.

The exact Fedora +30° rotation about +X through (125,80,60) remains
material-equivalent to the user's accepted rotated B-Rep. A regression then moves
its oblique target +49 mm and verifies physical neighbor trimming, rather than
accepting a valid solid with an unintended triangular wing. See the
[exact fixture](../tests/fixtures/rotate30-move49/README.md).

## Reference-axis selection (v0.5.7 B5)

Rotate Face now offers the same geometric references the Revolve command offers
for its axis, resolved through the shared reference layer
(`Construction::resolve`, `Construction::ReferenceKind::Line`) instead of a
Rotate-Face-specific resolver:

- a straight edge bordering the selected face (the pre-B5 behaviour, kept);
- the World X, Y and Z presets (pre-B5 behaviour, kept);
- a straight Sketch line, including one drawn on a rotated Workplane;
- a Construction Line;
- a Construction Axis created by the Construction tool.

Curved Sketch entities (Circle, Arc, Ellipse, spline) and Workplane boundaries
are **not** pickable as an axis at all: they have no single axis, and a
Workplane boundary is a drafting aid rather than a modelling reference.

### Two different semantics, deliberately kept apart

| Reference | Axis used |
| --- | --- |
| World X / Y / Z preset | Direction **projected** onto the face plane, positioned at the **face centre** |
| Straight Part edge, straight Sketch line, Construction Line, Construction Axis | The **resolved geometric axis** exactly as returned: its own position and direction |

The World presets are long-standing *direction presets*, not picked geometry,
so their projection and face-centre positioning are preserved unchanged for
backward compatibility. For every explicitly selected reference nothing is
projected, nothing is relocated to the face centre, and the direction is not
modified. The consequence is that an offset or out-of-plane reference is
**refused** rather than repaired: `CadViewport::installFaceRotationAxis` applies
the same acceptance test `FaceTransformGeometry::draft` enforces (in-plane position
within 1.e-5, direction within 1.e-6 of the face normal) and returns an
actionable message. A roadmap review of the World preset semantics and naming
is recorded in `docs/ROADMAP.md`; arbitrary 3D axes, offset axes and axes
defined by two points remain future work.

**Coordinate space.** `installFaceRotationAxis` takes an axis that is already in
Part-local space; `setFaceRotationAxis` takes a world-space axis, converts it
once with `part.orientation.Inverted()` and delegates. Geometric references
resolve in world space (`Construction::resolve` applies the instance placement
for a Part edge and the Workplane frame for a Sketch shape) and therefore go
through `setFaceRotationAxis`. The World presets build their centre and direction
from the Part-local shape, so they call `installFaceRotationAxis` directly:
converting the placement a second time would move the axis inside the face plane,
which still passes the in-plane test and silently rotates about the wrong line.
The `rotate-face-placed-part` legs pin that on a rotated and translated Part.

A Part edge's supporting-line direction follows the B-Rep edge **orientation**,
so the rotation sign of an edge-derived axis can mirror the nominal direction
of the edge as drawn. Comparisons of reference axes therefore compare the
geometric line (position on the line plus `abs(direction · expected)`), not a
signed direction.

### Overlap policy

When more than one reference answers the pick, the winner is decided by a
fixed order rather than by OCCT's internal presentation order
(`CadViewport::faceAxisCandidateRank` plus `CadViewport::faceAxisAimDistance`):

1. category: 0 a straight edge of the target face, 1 a construction axis,
   2 a straight Sketch line;
2. inside a category, the candidate whose displayed geometry is nearest the
   cursor in screen space (bounding-box corners, box centre and, for an edge,
   the mid-parameter point, projected with `projectLogical`);
3. remaining ties in document order: `Construction::Object` order,
   `Sketch::Entity` order, edge order.

The combo box lists every pickable reference by name (`Sketch: <name>`,
`Axis: <name>`), so a reference hidden behind another one can always be
chosen explicitly.

### Session routing

`CadViewport::configureFaceAxisPicking()` owns the pick set for the duration of
the reference choice: all Sketch and Construction presentations are
deactivated first, then only the axis-capable presentations are activated
(Part `TopAbs_EDGE` mode, straight Sketch lines, construction axes). Guards
keep that set from being replaced mid-session: `refreshSketchPicking()`
re-arms the axis set instead of the default set while
`faceAxisPicking_` is true, `constructionMousePress()` returns false so a
selected Construction object cannot swallow the click, and
`mousePressEvent()` routes the Rotate Face axis pick **before**
`sketchProjectionClick`, trim/extend, Workplane and Construction handling.
`armFaceAxisPicking()` runs after every refusal, so an unusable reference
never ends the command: the user picks another one in the same session.
`closeCommandSession()` hands the default pick set back when the session ends,
so Sketch and Construction picking work again after a commit or a cancel, and
`setFaceRotationAxis()` restores the passive `TopAbs_FACE` mode on the target
Part.

Mouse aiming uses `QPointF` and `pickAtF`, so Qt 6's fractional cursor position
survives until device-pixel conversion — the PR #85 HiDPI coordinate contract
(`docs/CROSS_SCREEN_HIDPI.md`) applies to this picker as it does to every other
pick in the viewport.

### Automated coverage

`tests/RotateFaceReferenceAxisTest.cpp` registers six legs plus six
`QT_SCALE_FACTOR=2` twins: `rotate-face-references`, `-refusals`,
`-part-edges`, `-sessions`, `-pixel-aim`, `-placed-part`. They assert the
resolved axis geometry, the certified modeling outcome against an independent
draft oracle, the refusals, Undo/Redo and atomic cancellation, selection-mode
restoration, and fractional aiming at odd physical device pixels. Physical
Fedora KDE/Wayland acceptance at 100% and 200% is still pending.
