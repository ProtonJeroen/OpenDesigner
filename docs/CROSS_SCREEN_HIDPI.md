# v0.4.9 Phase 9F.2 — command panels across DPI scales

Baseline: `e67e7d4`, branch `feature/v0.4.9-move-cylindrical-face`.
Environment: Lenovo, Fedora KDE/Wayland, one physical monitor, Qt 6.11.2.
OpenDesigner uses Qt/xcb through XWayland because its OCCT viewport embeds an
X11 drawable. This phase changes UI placement only, with no geometry changes.

## Root cause and production correction

The old positioner combined a `mapToGlobal()` origin with QWidget sizes and
cached frame geometry, then applied a relative QWidget move. Those values are
not necessarily one consistent snapshot: Qt's global point mapping can choose a
different screen around a logical screen gap, and native geometry, screen/DPR,
frame margins and QWidget configure delivery can change in separate event-loop
turns. A delayed configure could also be mistaken for a manual drag and disable
the default anchor. The previous 100%/200% single-screen tests did not exercise
native geometry advancing ahead of QWidget's cache.

`CommandPanelPositioner` now:

- Builds viewport bounds from native window positions along the parent chain,
  plus any non-native widget offset. Reads the native viewport size when present.
- Uses QWindow frame geometry and client size consistently for decoration sizing,
  fitting and drag clamping. Selects the owner's screen before measuring/moving
  the Tool window and submits an absolute native frame position.
- Checks both QWidget and QWindow sizes. Repairs a native size even when
  `QWidget::resize()` does nothing because its cached size already matches.
- Watches native windows' screen changes and Move/Resize events, screen geometry
  and logical-DPI changes, as well as the existing widget/layout events.
- Coalesces immediate work and re-reads current geometry every 50 ms for up to
  eight reconciliation passes after opening or a viewport/screen change. New
  geometry events initiate further work; no cached target is replayed and no
  permanent polling timer runs. Native configure moves during a screen/DPR
  transition or decoration change do not replace the saved anchor/offset. Ordinary
  native placement after opening and explicit dragging can still take over.
- Compares native move acknowledgements in client coordinates and allows one
  logical pixel of native fractional-position rounding when identifying a move.

All placement distances remain Qt logical pixels, including the 12-pixel margin.
There is no multiplication or division by screen/window DPR and no physical-pixel
screen-origin conversion in application code. Qt owns those conversions. See
[Qt's coordinate model and screen gaps](https://doc.qt.io/qt-6/highdpi.html#device-independent-screen-geometry)
and [QWindow frame geometry](https://doc.qt.io/qt-6/qwindow.html#frameGeometry).
The existing content wrapper, field pointers, callbacks, focus and command-session
lifecycle remain in use. No position is persisted in native documents.

## Synthetic validation

`command-panel-cross-screen` links the same `OpenDesignerCommandPanels` library
as the application. It uses Qt 6.11's configurable offscreen platform; it does
not replace the positioner or add a production test override/private Qt API.
Older supported Qt builds retain the existing positioning tests; this additional
test is registered only with Qt 6.11 or newer.

The fixture's native geometries and `QT_SCREEN_SCALE_FACTORS` create actual
synthetic QScreen/QWindow instances with these reported logical geometries:

| Screen | Scale | Logical geometry (x, y, width, height) |
| --- | --- | --- |
| s100 | 100% | 0, 0, 1920, 1080 |
| s125 | 125% | 1920, 160, 2048, 1152 |
| s150 | 150% | -2560, -200, 1707, 960 |
| s200 | 200% | 0, -2160, 1920, 1080 |

Coverage includes all 12 directed screen pairs in screen-first and automatic
geometry-first order, native and non-native viewport widgets, negative origins,
vertical offsets and logical screen gaps, anchored decorated panels, frameless
handle dragging, title-bar drag events, window movement, docking, shrink/restore,
scroll recovery, delayed sizes and screen-before-geometry delivery.

A configure-event gate in the test delays QWidget Move/Resize delivery while
native geometry advances. Assertions inspect native panel geometry and actual
native viewport bounds. They cover a stale panel position/size and a stale native
viewport position/size. The baseline positioner fails the stale native panel
case: native frame `(464,-1989,122,82)` while the cached QWidget frame remains
`(539,-2046,340,301)`. The corrected production
positioner converges while configure delivery is still held. Queued work also
covers command destruction and hide/reopen anchoring.

## Validation results

The Release builds of `OpenDesigner`, `OpenDesignerCommandPanelTests`,
`OpenDesignerCommandPanelCrossScreenTests`, `OpenDesignerSelectionContextTests`
and `OpenDesignerMoveFaceTests` succeeded, including their dependencies. No
compiler/linker errors or warnings were reported; Ninja printed a build-log
recovery warning. No full CTest suite was run.

All **8 focused cases passed** on the final production code across three final
batches (65.79 seconds total):

| Test | Result | Seconds |
| --- | --- | ---: |
| command-panel-positioning | PASS | 1.48 |
| command-panel-positioning-hidpi | PASS | 1.56 |
| command-panel-cross-screen | PASS, synthetic | 27.67 |
| cylindrical-move-face-sessions | PASS | 2.96 |
| cylindrical-move-face-sessions-hidpi | PASS | 2.94 |
| sketch-projection-sessions | PASS | 11.54 |
| sketch-projection-sessions-hidpi | PASS | 11.85 |
| command-panel-sessions | PASS | 5.78 |

The initial focused run found an overbroad settling guard that rejected the
projection test's explicit native manual placement. The production guard was
narrowed to screen/DPR transitions and decoration changes; the original
projection assertions were retained. The synthetic test also checks native
manual placement immediately after opening.

Single-monitor GUI sessions ran on the real KDE/xcb desktop, reporting one
`HDMI-A-1` Qt screen at `(0,0,2560,1080)`, DPR 1. Existing HiDPI cases use
`QT_SCALE_FACTOR=2`; the KDE display setting was not changed. The Move Face
numeric field, drag handle and full OK/Cancel controls were visually inspected
in Qt-rendered captures. Native XWayland screen readback was black, so those
captures use QWidget rendering and **do not capture OCCT's native drawable** or
certify compositor decoration placement. Session assertions separately check
live frame geometry, focus, preview/confirm/cancel and docking/resize behavior.
This is automated single-monitor GUI verification, not human or multi-monitor
acceptance.

Local ignored evidence: `build/phase9f2-build-final.log`,
`build/phase9f2-cross-screen-build.log`, `build/phase9f2-cross-screen-final.log`,
`build/phase9f2-native-final.log`, `build/phase9f2-positioning-final.log`,
`build/phase9f2-baseline.log`, and `build/phase9f2-gui-{window,panel}.png`.

Both supplied private files stayed byte-identical and untracked:

| File | SHA-256 |
| --- | --- |
| hole.odc | d68a40d0b0ab4f22bf4097383c84979a8144d736ef73b7cadb56dfde12f9a05d |
| hole.zip | f0b6303f099f2853e15c5cb208fe60e25f7ba1284058681fe8b9a01c5cc6b323 |

No push, merge or pull request is part of this phase.

## Remaining hardware verification

Physical multi-monitor acceptance is **pending**. On Fedora KDE/KWin with two or
more real displays, repeat transitions in both directions between 100%, 125%,
150% and 200% where supported, including left/above arrangements and different
native resolutions. Exercise anchored and manually dragged native/frameless
panels while dragging the application across the boundary, spanning displays,
maximizing/restoring, resizing and toggling docks. Confirm complete frames stay
inside the visible CAD viewport, scrollbars recover, native decorations settle,
input focus and Enter/Escape remain correct, and no screen-change loop occurs.
Also check scale changes while a command is open and monitor unplug/reconnect.

The offscreen backend does not reproduce KWin's decoration timing, fractional
Wayland compositor protocol, interactive cross-boundary dragging or hotplug.
Native Wayland window positioning is not certified; the current application
continues to use xcb/XWayland. Windows/macOS remain unverified by this phase.

## v0.5.7 D2 — the OCCT drawable bypasses Qt's HiDPI conversion

Baseline: `d1f8733` (PR #84 squash merge on `develop`), branch
`fix/v0.5.7-hidpi-viewport-framebuffer-size`. Environment: Fedora KDE/xcb, Qt 6.11.2,
OCCT 7.9.3 locally and OCCT 7.6.3 on CI.

### Symptom

From the maintainer's manual acceptance round at `0c7bae2` (15 PASS, 2 FAIL, 1 SKIP), test
D2 failed: at physical KDE display scaling of 200% the Qt interface scales correctly, but
the OCCT viewport renders only into the lower-left quarter of the widget — about half the
width and half the height — with the remaining area black. At 100% scaling the viewport is
correct.

### Root cause

The Command Panel rules above are correct for Qt widgets: Qt owns logical-to-physical
conversion, and application code must not multiply panel placement by a device pixel
ratio. The defect is that the OCCT drawable sits *outside* that model.

`CadViewport::initializeViewer()` hands OCCT an `Aspect_NeutralWindow` whose native handle
is the Qt window id, and declared its size as `width() x height()` — Qt **logical** pixels.
Qt/xcb creates the drawable, and therefore the GLX framebuffer, at
`logical size x devicePixelRatioF()`. OCCT then sets a GL viewport of the declared size
inside a larger framebuffer, so at DPR 2 the model occupies the lower-left quarter anchored
at the GL origin, and every pixel-to-world mapping is off by the ratio.

The mismatch was systemic rather than one line: 24 `context_->MoveTo(...)` sites fed Qt
logical coordinates into a device-pixel space, and 35 `view_->Convert(...)` /
`ConvertWithProj` results were consumed as logical coordinates by manipulator handles,
arrow hit-tests, workplane labels and sketch snapping. `SetPixelTolerance(4)` carried a
comment asserting the same logical assumption.

### Coordinate contract now enforced

| Layer | Unit |
| --- | --- |
| Qt widgets, Command Panel placement, `QMouseEvent` positions, snap radii, drag distances, hit tolerances as authored, manipulator distances | logical pixels |
| OCCT neutral window size, `MoveTo`, `Convert`, `ConvertWithProj`, `Pan`, `StartRotation`, `Rotation`, `SetPixelTolerance`, highlight line widths | device pixels |

`CadViewport` owns the only conversions (no scattered DPR formulas):
`deviceWindowPixelSize`, `syncViewportWindow`, `toDevicePixel`/`toDevicePixels`,
`fromDevicePixel`, `projectLogical`, `unprojectLogical`, `unprojectRayLogical`,
`worldLengthForPixels`, `devicePixelTolerance`, `pickAt`, `clearHoverPick`,
`panViewBy`, `startViewRotationAt`, `rotateViewTo`. Call sites pass logical values and
receive logical values; the ratio-explicit static forms exist so fractional ratios can be
tested without a per-ratio process (Qt 6.11 has no per-window DPR setter).
`windowPixelRatio_` records the ratio the declared window was built from, so a screen
change re-declares the window and scales the orthographic zoom by the ratio instead of
changing the model's apparent size. Highlight widths already multiplied by
`devicePixelRatioF()` and are kept as device-pixel values, not scaled twice.
The Windows `WNT_Window` branch is untouched and remains unverified.

Aim must stay fractional: `pickAtF(QPointF, bool)` and the ratio-explicit
`toDevicePixelAtF(QPointF, qreal)` are the pick path, and `pickAt(QPoint, bool)` is only
the integer convenience wrapper around it. Qt 6 delivers `QMouseEvent::position()` as a
fractional logical position, and `qRound(x * ratio)` is not invertible for odd device
pixels, so an integer aim moves the click up to one device pixel.

### Why the existing automated HiDPI legs could not see it

- The `-hidpi` legs set `QT_SCALE_FACTOR=2`, which does create the 2x physical drawable
  (measured with a Qt probe: screen dpr 2.0, widget 400x300 logical, `grabWindow` pixmap
  800x600), so the environment was right.
- No test in `tests/` or `src/` ever read rendered pixels; the legs assert Qt widget
  geometry and pick results only.
- Picking was self-consistently wrong: both the `MoveTo` coordinates and the declared
  window size were logical, so hit-tests agreed with themselves and interaction tests
  passed. A pick-parity test alone cannot detect this defect.
- `QT_SCREEN_SCALE_FACTORS=:2` is ignored on xcb; it only affects the offscreen platform
  used by `command-panel-cross-screen`, which has no OCCT GL drawable.

### What CI can and cannot assert

`tests/ViewportPixelScalingTest.cpp` registers five leg families as **nine test names**
(`window`, `conversions`, `projection`, `picking`, `resize`; all but `conversions` also have a
`-hidpi` name at `QT_SCALE_FACTOR=2`, since `conversions` is ratio-explicit pure math):
`viewport-pixel-scaling-window` (declared neutral window equals
logical size x ratio), `-conversions` (pure ratio math for 1.0/1.25/1.5/1.75/2.0,
round trips, injectivity, aperture scaling), `-projection` (FitAll fills and centres the
model in the *logical* viewport, pixel-to-world-to-pixel round trip within one device
pixel), `-picking` (hover pick at a projected face centre, parity), `-resize` (resize and
simulated screen change re-declare the window and compensate the orthographic scale).

The structural detectors are `window`, `projection` and `resize`: reverting the window
declaration to the logical size makes all three fail at `QT_SCALE_FACTOR=2` while
`picking` stays green, which is the measured proof that interaction tests alone are
insufficient.

A physical on-screen framebuffer assertion is not possible in CI: under `xvfb`,
`QScreen::grabWindow(winId())` returns a 0x0 image; the application runs on xcb/XWayland
where `winId()` is not an X11 window resolvable by `XGetWindowAttributes`; and
`V3d_View::ToPixMap` renders into an offscreen buffer of the requested size, so it can
never expose a declared-window versus drawable mismatch. The physical leg
`viewport-pixel-scaling-framebuffer` is therefore opt-in
(`-DOPENDESIGNER_ENABLE_HIDPI_FRAMEBUFFER_TEST=ON`) and self-skipping with the reason
printed. It asserts that no quadrant of the real drawable is black, which is the direct
signature of the lower-left-quarter defect.

### The second-order defect the fix exposed on CI

The first CI round of PR #85 (run `46298597680`, OCCT 7.6.3 / Qt 6.4.2) failed two legs
that pass on the local OCCT 7.9.3 / Qt 6.11.2 toolchain. Both were consequences of the
fix, not of the original defect, and both were measured rather than assumed.

**`sketch-curve-workflows-hidpi` — aim quantization.** The session leg failed at
`tests/SketchTrimSessionTest.cpp:199` ("Edge picking not restored after Sketch command")
while its DPR 1 twin passed. A temporary probe in the test showed the aim point for
edge `(100, 40, 60)` of the 100x60x40 box projects to raw device pixel `2087, 439` at
ratio 2.0. The test fed that through `projectLogical` (logical `1043.5`), rounded to
`1044`, and the pick re-derived device pixel `2088` — one device pixel away from the
true projection. Locally the pick still returned the edge; on CI the offset lands on the
adjacent face at a boundary point. Before the fix this could not happen because OCCT's
pixel space equalled Qt's logical space, so the round trip was exact. The production
fix is to preserve Qt's fractional cursor position through the pick (`pickAtF`), used
at the five mouse-driven pick sites in `src/CadViewport.cpp`; the test now dispatches
the fractional `QPointF` from `projectLogical` directly instead of rounding it.
`src/SelectionContext.cpp` keeps the integer wrapper because `QContextMenuEvent` has
no `position()`.

Deterministic local detector for this class: the `conversions` leg walks the whole
device-pixel grid for each ratio and requires `toDevicePixelAtF(QPointF(d / ratio, d /
ratio))` to reproduce `(d, d)`, counting the device pixels an integer aim cannot reach
and asserting at ratio 2.0 that this count equals `(width + 1) / 2` — half the grid.
The `picking` leg additionally aims at the raw `view_->Convert` device pixel of the
longest projected box edge and requires a `TopAbs_EDGE` shape, which is the pick-parity
assertion that does not depend on the test's own conversion.

**The aim fix was necessary, but it did not make that leg pass.** Run `46311927665`
(head `46fe692`) still failed `sketch-curve-workflows-hidpi`, and run `46315747974`
(head `f856928`) printed the aim state: the aim now reproduces the projected device
pixel exactly (`aimDevice=2116,455 projected=2116,455`), so quantization was solved.
The remaining failure is a different one. Sweeping the cursor across the projected
midpoint of the top-face edge of the 100x80x60 fixture box in `V3d_Zpos` measures
which candidate wins the pick:

| Offset from the projected edge | OCCT 7.9.3 (local) | OCCT 7.6.3 (CI) |
|---|---|---|
| -0.6 mm | top face, z=[60,60] | top face, z=[60,60] |
| -0.4 mm | edge, z=[59.6,60.4] | edge, z=[59.6,60.4] |
| -0.2 mm to +0.4 mm | edge, z=[59.6,60.4] | edge-on side face, z=[0,60] |
| +0.6 mm | nothing | nothing |

At a face-on silhouette in an axis-aligned view OCCT decides internally between the
edge and the adjacent faces, and 7.6.3 keeps the edge-on side face sensitive where
7.9.3 does not. The single-point assertion passed on `develop` only because its
rounded aim landed one device pixel off the exact projection, so it is not a usable
regression target across the two OCCT versions the project supports.

The check now asserts the two facts that do not depend on that tie-break: `FACE` and
`EDGE` selection modes are re-activated on the part after a Sketch command, and an
`EDGE` pick occurs somewhere within ±0.5 mm of the projected edge while no `EDGE` pick
occurs 5 mm away. A wrong logical-to-device conversion cannot satisfy the band
assertion, because it moves the aim by hundreds of device pixels rather than by a
fraction of a millimetre.

`AIS_InteractiveContext::PixelTolerance()` does not report what the application set:
measured on both versions it returns the set value plus three (4 → 7 at 100%, 8 → 11
at 200%), so the guard in `src/SelectionContext.cpp` re-applies the aperture on every
hover and the getter cannot be used to verify the aperture. Aperture verification
stays behavioural: the `picking` leg requires detection 3 logical pixels off a
silhouette and no detection 12 logical pixels off.

**`source-independence-extrusions-hidpi` — timeout.** The leg exceeded its 60 s bound
(measured 46.85 s on the PR head against 27.65 s on the base develop run). The fix makes
the HiDPI legs paint the whole device-pixel framebuffer instead of the pre-fix quarter,
so the bound that was calibrated against the defective render no longer holds under
`-j2`. The response was to rebalance `set_tests_properties` timeouts only (heavy
`-hidpi` legs 120 s, lighter legs 60 s, standard legs 30 s); no assertion, tolerance or
scenario was changed.

**`sketch-curve-workflows-hidpi` — sweep resolution.** Replacing the single-point pick with a
sweep across the edge's sensitivity band is not enough on its own: the 0.25 mm sweep on head
`1acf61e` (CI run `46324115852`) reported `bandOffset=99.000000`, because on OCCT 7.6.3 the
window in which the edge itself wins at a face-on silhouette lies between the sampled points
(the 0.2 mm diagnostic sweep found it only at -0.4 mm). Head `7b5385c` samples every 0.1 mm
across ±0.6 mm and accepts a winner inside ±0.6 mm, which is on the grid for the 7.6.3
measurement and inside the -0.4 mm .. +0.4 mm band on 7.9.3. The bound still rejects a
coordinate defect: a wrong logical-to-device conversion displaces the aim by hundreds of
device pixels, and the far probe 5 mm away must not report an edge on either toolchain. CI run
`46328137074` on head `7b5385c` is **169/169 PASS, 0 failed** (Total Test time 1359.54 s, job
wall 31m37s, `--log-failed` empty): the first fully green CI on this branch.

### Manual acceptance procedure (run 2026-11-30 on PR #85 — 12 PASS, 0 FAIL, 1 SKIP)

On the maintainer's Fedora KDE desktop with the freshly built branch:

1. Set the KDE/Wayland display scaling to 200% and start the application.
2. Confirm the CAD viewport paints the full widget with no black quadrant, at 100%,
   125%, 150%, 175% and 200% where the compositor supports them.
3. Hover, select and drag at both 100% and 200%: the highlight and manipulator must land
   under the cursor, Move Face drag distance must read the same millimetres at every
   scale, and Workplane labels must sit at the same offset.
4. Resize the window and drag it across screens; the viewport must re-render fully and
   the model must keep its apparent size.
5. Confirm no regression at 100% against the pre-fix build.

Automated legs are not physical HiDPI acceptance; D2 stays open until this round passes.
The round was run on 2026-11-30 against PR #85 and is recorded below.

### Manual acceptance result — PR #85 (2026-11-30)

Environment: Fedora KDE/Wayland, OCCT 7.9.3, GUI built from PR #85 head `68d8755`
(`fix/v0.5.7-hidpi-viewport-framebuffer-size`, "declare the OCCT viewport window in device
pixels (D2 HiDPI blocker)"). PR #85 was merged manually by the maintainer at
`23b900f` after this round.

Result: **12 PASS, 0 FAIL, 1 SKIP.**

| Check | Result |
| --- | --- |
| H1.1 Current branch and GUI build | PASS |
| H1.2 Baseline at 100% | PASS |
| H2.1 Full viewport rendering at 200% | PASS |
| H2.2 Hover and selection at 200% | PASS |
| H2.3 Manipulators at 200% | PASS |
| H2.4 Workplane and Sketch at 200% | PASS |
| H2.5 Zoom, Pan and Rotate at 200% | PASS |
| H3.1 Fractional scaling at 125% | PASS |
| H3.2 Fractional scaling at 150% | PASS |
| H3.3 Fractional scaling at 175% | PASS |
| H4.1 Window resizing | PASS |
| H4.2 Dynamic display scaling without restarting | PASS |
| H4.3 Mixed-DPI multi-monitor | SKIP |

**D2 is resolved on the tested Fedora KDE/Wayland environment**: the original lower-left-quarter
viewport defect no longer reproduces at 100%, 125%, 150%, 175% or 200%, and the scaling
transitions without a restart keep the model's apparent size.

Outstanding validations, explicitly **not** claimed as passed:

- Mixed-DPI multi-monitor (H4.3): SKIP, no second monitor available.
- SpaceNavigator: SKIP.
- The opt-in `viewport-pixel-scaling-framebuffer` leg: not executed.
- Windows `WNT_Window` path: not validated.
- macOS: not validated.


## B5 Rotate Face reference-axis picker under the same contract (2026-12-01)

The B5 reference-axis picker was written after the D2 correction, so it inherits
the coordinate contract instead of re-deriving one:

- `CadViewport::pickFaceRotationAxis` takes a `QPointF` and calls `pickAtF`, so
  Qt 6's fractional cursor position is preserved until the device-pixel conversion
  inside the adapter block; no `QPoint` truncation on the axis route.
- The screen-space tie-break (`CadViewport::faceAxisAimDistance`) measures
  distances in **logical** pixels via `projectLogical`, the same space the cursor
  is in, so the tie-break is scale-independent.
- `configureFaceAxisPicking()` changes only selection *modes*, never the neutral
  window declaration made by `syncViewportWindow()`.

`tests/RotateFaceReferenceAxisTest.cpp` registers six legs and six
`QT_SCALE_FACTOR=2` twins (`rotate-face-*` and `rotate-face-*-hidpi`). Each
mouse aim is swept over the device pixels around the projected reference, using
fractional logical offsets of `1/devicePixelRatio`, because OCCT edge sensitivity
at these fixture zooms is a sub-millimetre band that differs between OCCT 7.6.3
(CI) and OCCT 7.9.3 (local) — the same lesson recorded in
"The second-order defect the fix exposed on CI". The `-pixel-aim` leg additionally
aims at odd physical device pixels so a lost half-pixel cannot cancel out.

Measured locally on OCCT 7.9.3 / Qt 6.11.2 under Xvfb: **12/12 PASS**
(6 standard + 6 HiDPI). CI on OCCT 7.6.3 runs the same 12 legs; the result is
recorded with the PR, not here. Physical Fedora KDE/Wayland acceptance of
reference-axis selection at 100% and 200% is **still pending** and is part of the
B5 acceptance procedure in `docs/ROTATE_FACE.md`.
