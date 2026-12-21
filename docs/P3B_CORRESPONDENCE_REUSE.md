# P3B — roadmap clarification and scoped Face-pair overlap reuse

2026-11-15, `feature/v0.5.7-shared-brep-reconstruction`.

## Roadmap update first

Read ROADMAP, shared B-Rep/reconstruction/modeling architecture, and the blend
scope documentation before editing. Updated ROADMAP before application changes:

- Current v0.5.7 ledger: completed topology/support, certification/correspondence,
  measurement, accepted ellipse/obround/no-hole spline cap Move, P1/P2 and P3A;
  P3B implementation evidence with sign-off pending; one- and two-hole spline
  work and release/manual/CI gates remain pending.
- Current unsupported carrier/basis/trim/motion cases and atomic refusal rules.
- Existing straight/circular/conical Fillet/Chamfer scopes separated from pending
  elliptical/spline-edge, complex, variable-radius and advanced Chamfer work.
- Imported STEP recognition and history-independent Edit/Delete goals require
  exact geometry, continuity, trims, neighbors and material proof; optional
  recipes cannot establish parity. Chamfers retain ordinary Face eligibility
  with optional specialized feature recognition. Blended Move/Rotate/Pull/Delete
  regression expansion remains open.
- Foundation and future references explicitly retain Workplanes/Axes/Points,
  Sketch/projection, bounded ellipse/2D-spline scopes versus pending 3D paths,
  Sweep before Loft, v0.5.8 advanced Hole Editing, assemblies/alignment,
  STEP/IGES/STL then GLB/glTF/FBX, Linux/Windows/macOS and iPadOS/Android technical
  builds, and optional cross-platform touch with conventional controls retained.
- Corrected obsolete v0.5.6 candidate status from locally available merged
  `origin/develop` commit `98ed414` (#78); did not infer unrecorded manual/CI passes.

Every original version heading identifier and checklist capability line was
checked to remain present (normalizing only checkbox state). No milestone was
renumbered, silently removed, postponed or reassigned. Single-edge menu creation
is marked complete without closing the broader multi-edge/advanced checklist.

**Decisions still open:** the original v0.5.7 all-operation mixed-profile target
is broader than current scoped Move Face delivery. Retain the outstanding
requirements; any narrower release or carry-over requires explicit approval.
Advanced blend increments have no agreed release number: scope/version them
explicitly without displacing v0.5.8 or Sweep-before-Loft unilaterally. Preserving
existing holes during cap motion is v0.5.7; independently editing holes remains
v0.5.8. Spline-hole implementation has not begun.

## Exact code change and guarantees

`BRepCertification.cpp` owns a private OverlapTable on the stack of **one**
`correspondImpl` invocation. Its entries retain ordered original Face handles and
a successfully calculated overlap area. A lookup requires `IsEqual` for both
Faces: same TShape, location and orientation, with immutable current trim data
for that synchronous invocation. The matcher/copy/measurement policy is fixed
for the invocation. A/B and B/A are distinct; matching geometric carriers,
control coefficients, dimensions or volumes are never keys.

The first query executes the existing Common path, including spline operand
isolation, Boolean status/error checks and BRepMeasurement area certification.
Only after success is the area stored. Exceptions propagate to the original
atomic mapping/error path; no failed operation is installed as a default zero.
A successful zero-area contact can be reused. The table is destroyed on return
or refusal; no persistent, session-wide or cross-invocation cache exists.

The same table serves both ambiguity scans, source coverage, target coverage
and SameRegion evaluation. Every matching, coverage, area comparison,
owner-count, split/merge, ambiguity, removal/new-region and refusal predicate
remains in place. Only their identical overlap calculation is reused.
Standalone `coverage`/`sameTrimmedRegion` calls have no table and keep their
previous behavior. Material Common/Cut/Fuse, reconstruction, normalization,
topology tolerance and precision policies, P2 receipt/invalidation, and the
existing UI/history/persistence architecture are unchanged. Equal volume/area
alone is never substituted for actual material/region intersection.

Changed files for this assignment:

- `docs/ROADMAP.md`.
- `src/BRepCertification.cpp` (only application optimization).
- `tests/InvariantSplineSupportTest.cpp` (existing target, focused additions).
- This report and `P3B_PREVIEW_BOOLEAN_OPERATIONS.csv`.

## Focused validation

Incrementally built only OpenDesignerInvariantSplineTests,
OpenDesignerBRepCertificationTests, OpenDesignerSplineMoveTests and
OpenDesignerMoveFaceTests, maximum `-j4`. CTest used `-j2`:

| Test | Result | Seconds |
| --- | --- | ---: |
| `invariant-spline-support-correspondence` | PASS | 0.67 |
| `brep-certification-correspondence` | PASS | 0.35 |
| `spline-move-face-geometry` | PASS | 7.34 |
| `spline-move-face-session` | PASS | 8.09 |
| `move-face-preview-reuse` | PASS | 21.02 |

The existing tests retain trimmed-region, split/merge, ambiguity, material,
source-independent geometry, unsupported carrier/trim, source immutability,
world/Part placement, preview, Undo/Redo and persistence coverage.

New focused cases verify one Common and two reuse hits for an extended spline
Face pair; fresh evaluation in the next invocation; zero-area contact and
separate A/B versus B/A queries; distinct locations on the same TShape; reversed
Faces and different oriented query identities; small positive overlap; atomic
ambiguity refusal after an overlap is calculated, followed by a fresh successful
invocation. Source and target serialization must remain unchanged. The final
orientation-identity case was added after the first pass; only that changed
headless target was rebuilt/rerun. No application code changed after that pass.

No new CTest target, full suite, unrelated command test, CI run or private document
fixture. `git diff --check` passed.

## Measurements and actual Common counts

Before: preserved complete approved P3A run,
`/tmp/opendesigner-p3a-detail.log`. After:
`/tmp/opendesigner-p3b-detail.log`. Same detailed scenario, Release / OCCT 7.9.3,
three trials per synthetic solid, X11/OpenGL. Baseline was verified rather than
rerun unnecessarily. [Individual after-change Boolean calls](P3B_PREVIEW_BOOLEAN_OPERATIONS.csv)
contains 231 records, compared with 255 in the P3A artifact.

For the **tested no-hole two-cubic spline extrusion**, +15 mm axial Move:

| Metric per preview | Before | After |
| --- | ---: | ---: |
| Preview median, ms | 1624.373 | 1482.236 |
| Preview min–max, ms | 1602.932–1733.852 | 1459.409–1515.081 |
| Total Booleans | 26 | 18 |
| Total Commons | 22 | 14 |
| Face/set Commons outside material-equivalence helper | 16 | 8 |
| Repeated ordered Commons within correspondence invocation | 8 | 0 |
| Table reuse hits | 0 | 8 |
| All-preview repeated ordered pairs, including separate invocations | 10 | 2 |
| Independent material-equivalence Commons | 6 | 6 |
| Cuts / Fuses | 3 / 1 | 3 / 1 |
| Single-solid / self-interference checks | 6 / 6 | 6 / 6 |
| Explicit application copies | 181 | 157 |
| Volume / area measurements | 30 / 96 | 30 / 88 |
| GK volume / adaptive area integrations | 29 / 96 | 29 / 88 |

All counts were identical across the three trials. Two cross-invocation repeats
remain deliberately: each call establishes its own immutable source/result
context. No sharing with the later, separate boundary-validation invocation.

Median timed work, milliseconds:

| Work | Before | After |
| --- | ---: | ---: |
| Face/set Commons | 222.255 | 105.403 |
| Independent material Commons | 690.806 | 679.161 |
| Cuts | 263.489 | 257.169 |
| Fuse | 46.281 | 41.220 |

The sampled spline median is 142.137 ms lower (about 8.8%). This is an observed
three-trial result, not a universal or fixed improvement. The deterministic gain
is eight eliminated redundant Commons and their associated isolation copies and
area integrations. Full source/region/result certification still runs.

Controls were also recorded:

| Solid | Preview median before → after, ms | Boolean count before → after | Reuse hits |
| --- | ---: | ---: | ---: |
| Box | 188.364 → 146.909 | 15 → 15 | 0 |
| Ellipse | 908.846 → 637.706 | 25 → 25 | 0 |
| Obround-hole | 416.405 → 264.513 | 19 → 19 | 0 |

Their lower timings are **not attributed to P3B**: their work/call counts did not
change. Run-to-run host/load/allocator/display variation limits causal claims
about all of the spline wall-time difference too. No extrapolation to other
profiles, curve representations, hole counts, transforms or platforms.

All 12 after-change confirmations retained exactly one P2 reuse and zero Move
Face reconstruction calls. Timing trials passed source immutability and exact
source Undo checks.

## Remaining work and stop

The tested spline still performs six independent material Commons, three Cuts,
one Fuse and six self-interference checks. Those dominate the residual preview;
no evidence here permits removing them. Ellipse Booleans remain untouched.
Repeated property/source validation could be investigated next with a separately
approved immutable per-evaluation proof and compatibility plan; do not infer safe
reuse from equal volume, matching carriers or a passed tolerant equivalence.

Recommended next action is review/sign-off of P3B and its roadmap scope. Any next
performance investigation, release validation/CI, or spline one-/two-hole
implementation needs its own approval. All ten private .odc files, other user data
and prior uncommitted work remain preserved. No reset, clean, commit, push, PR or
merge. This assignment stops here.

---

# P3B sign-off acceptance work (2026-12-01)

Branch `test/v0.5.7-p3b-correspondence-signoff`, based on `origin/develop`
`5ad48c6` (merged PR #86) plus the PR #86 acceptance documentation commit
`3f884c5`. This step is **test, measurement and documentation only**: no
production geometry, tolerance, certification or caching behaviour changed, and
`src/` is byte-identical to `origin/develop` in the delivered commit
(`md5 da25ecdb8e72694e69f83fd17ad5f7ad` for `src/BRepCertification.cpp`).

## Scope of the sign-off claim

P3B is signed off only for the correspondence-reuse contract:

- ordered, oriented, trimmed Face-pair identity (`IsEqual` on both operands);
- invocation-local overlap reuse, destroyed on return or refusal;
- coverage, ambiguity, split/merge, region, owner-count and refusal checks intact;
- source and result geometry unchanged;
- atomic refusal and exception handling;
- demonstrable reuse inside the **actual production spline Move Face route**;
- no expansion into the analytic Move Face or Delete Face routes.

Nothing here resolves the unrelated v0.5.7 geometry defects listed in
`docs/ROADMAP.md`; they stay separate functional-expansion and release gates.

## Production-route evidence (measured, OCCT 7.9.3, Release, Xvfb/X11)

`tests/MoveFaceTest.cpp --spline-correspondence-reuse` drives the real command
session (`CadViewport::updateCommandParameter` → `previewCommand` →
`previewMoveFace` → `MoveFaceGeometry::move` → `BRepReconstruction::movePlanarLocal`
→ `splineExtrusion` / `finishLocal` / `splineCoverage` →
`BRepCertification::correspondImpl` → `coverageImpl` → `regionOverlap`).

| Phase | regionOverlap | reuse hits | correspondImpl | Common | Cut | Fuse | move | receipt |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `spline-preview/1..3` (+15 mm) | 14 | 8 | 13 | 8 | 3 | 1 | 1 | 0 |
| `spline-confirm` (OK after preview) | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 |
| `spline-preview-shorten` (−5 mm, committed cap) | 14 | 8 | 13 | 8 | 4 | 0 | 1 | 0 |
| `spline-session-preview` / `-confirm` (`--spline` leg, placed Part) | 14 | 8 | 13 | 8 | 3 | 1 | 1 | 0 |
| `planar-preview` (analytic box) | 6 | 0 | 0 | 8 | 3 | 1 | 1 | 0 |
| `elliptical-refusal` (policy=Existing) | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 |

The detailed Boolean trace of the principal preview reports
`events=18 material_common=6`, i.e. the same composition as the historical
after-state: 8 `BRepAlgoAPI_Common` (6 through `BRepCertification.regionOverlap`,
2 direct), 3 Cut, 1 Fuse and 6 independent material-equivalence Commons.
`Boolean.MaterialCommon` is an `Event`, not a `Scope`, so it is counted only in
the detailed trace; the scope counters above deliberately exclude it.

The counts reproduce the historical P3B after-state exactly (14 queries, 8 reuse
hits, 8 executed Commons, 18 total Booleans). Two discrepancies were investigated
rather than accepted:

- A preview issued **after** a commit (`−5 mm` on the committed cap) traces
  19 Boolean events with 7 material Commons, one more than the principal
  preview. The extra Common sits in the post-commit normalisation path
  (`finishLocal > normalize > BRepCertification.equivalent`), not in
  correspondence, and the reuse counts are unchanged (14/8). The strict
  18/6 pin is therefore applied to the principal preview only.
- `spline-confirm` after a preview shows `receipt=1, move=0` (P2 receipt reuse),
  while the `--spline` leg confirms **without** a preceding preview and so
  recomputes (`move=1, receipt=0`). Both are existing behaviour; the new
  assertions state each explicitly instead of assuming one path.

## Reproducible performance measurement

No private `.odc` file is required. Fixture: `SplineFixture::solid()` — a
spline-profile extrusion, x = 60 mm, y = 20 ± (12t + 6t² − 18t³) mm, cross-section
area 420 mm², height 20 mm, no inner wires, moved +15 mm along the cap normal.
Environment: Fedora 45, OCCT 7.9.3, Qt 6.11.2, CMake Release, single Xvfb display
`1280x1024x24 +extension GLX` with `WAYLAND_DISPLAY` and `XDG_SESSION_TYPE`
unset, machine otherwise idle.

```bash
cmake --build build --config Release --target OpenDesignerMoveFaceTests -j4
env -u WAYLAND_DISPLAY -u XDG_SESSION_TYPE xvfb-run -a \
  -s "-screen 0 1280x1024x24 +extension GLX" \
  ./build/OpenDesignerMoveFaceTests --spline-correspondence-reuse
```

| Condition | Preview median, ms (3 trials) | Total Booleans | Reuse hits |
| --- | ---: | ---: | ---: |
| Correspondence reuse enabled | 726.737 (718.737–729.489) | 18 | 8 |
| Reuse disabled (temporary mutation, see below) | 789.131 (780.874–794.749) | 26 | 0 |

Measured difference: 8 eliminated `BRepAlgoAPI_Common` calls and −62.4 ms median
(−7.9%). This is one synthetic fixture on one host, recorded as information.
It is **not** a performance guarantee and must not be extrapolated to other
profiles, hole counts, transforms, OCCT versions or platforms.

## Mutation check

The new tests detect disabled reuse. Temporary patch to
`src/BRepCertification.cpp` inside `regionOverlap`:

```cpp
const bool p3bMutationDisableReuse=true;
if(overlaps&&!p3bMutationDisableReuse) for(const auto& entry:overlaps->entries)
```

Results with the patch applied (both legs exit 1):

- `move-face-spline-correspondence-reuse` → `production spline preview performed
  no overlap reuse`, counts `regionOverlap=14 reused=0 Common=16`.
- `invariant-spline-support-correspondence` → `same ordered pair rebuilt more than once`.

The patch was reverted by restoring the pre-patch file byte-for-byte
(`md5sum` identical, `git status --porcelain src/` empty) and both legs were
rebuilt and re-run green before committing.

## Kernel scope

| Kernel | Evidence |
| --- | --- |
| 7.9.3 (GitHub CI reference kernel and native Fedora 45) | Measured; exact counts pinned unconditionally. |

OpenDesigner's minimum supported kernel is OCCT 7.9.3 (see
`docs/OCCT_KERNEL_POLICY.md`), so the exact-count pins above are unconditional and the
earlier `OCC_VERSION_HEX >= 0x070900` split that let an older kernel measure without
pinning has been retired. The spline fixture has no cylindrical faces, so the stacked-seam
release path in `src/BRepReconstruction.cpp` is not on this route; the CI leg confirms
that rather than assuming it.

## Scope boundary

`--correspondence-scope` pins the boundary: the analytic planar Move Face route
still runs `regionOverlap` through the table-less coverage helper
(`regionOverlap=6, reused=0, correspondImpl=0`) and the elliptical
policy=Existing refusal stays atomic (`move=1`, zero Booleans, source stamp and
Undo stack unchanged). Correspondence reuse therefore remains limited to the
spline Move Face route.

## Historical evidence provenance

`/tmp/opendesigner-p3a-detail.log` and `/tmp/opendesigner-p3b-detail.log` no
longer exist, so the 26 → 18 Boolean and 1624.373 → 1482.236 ms figures above
are **historical** records whose per-event detail logs are missing. The
procedure in this section reproduces the same Boolean composition and the same
direction and magnitude of the latency change from repository fixtures alone.
`P3B_PREVIEW_BOOLEAN_OPERATIONS.csv` keeps the 231 historical per-event records
unchanged; the new evidence is phase-level and is recorded here instead, because
the new legs do not emit per-event CSV rows.

## Manual acceptance still required

Automated evidence is complete for the contract above. Physical acceptance has
**not** been performed by this session and must not be claimed:

1. All eight source-independence scenario families at 100% physical display
   scaling on Fedora KDE/Wayland.
2. The principal no-hole spline Move Face scenario at 200% scaling.
3. Additional HiDPI scenarios only where directly relevant to correspondence
   reuse or to a newly discovered defect.
4. Three reproducible spline preview trials for informational latency.
5. The separate F2.9G.5A GUI regression using a temporary copy of the relevant
   private `.odc` file.

The multi-monitor (D3), SpaceNavigator, opt-in framebuffer, Windows
`WNT_Window` and macOS gates stay open. **P3B stays unchecked in
`docs/ROADMAP.md` until the maintainer completes the manual round.**

### Status after the PR #88 physical round (2026-12-04)

The maintainer completed a physical acceptance round of PR #88 head `e71a543` on the
Fedora KDE/Wayland desktop at OCCT 7.9.3: **19 PASS, 0 FAIL, 0 SKIP** (Revolve and
Move Face 6, obround with two holes 3, Boolean and Active Part 6, user interface 4).
Against the list above:

| Item | Status |
| --- | --- |
| 5. F2.9G.5A GUI regression on the private `.odc` obround document | **Covered — PASS.** Move Face +10 mm, unnecessary cylindrical segmentation gone, both holes and intended geometry preserved. |
| 1. Eight source-independence scenario families at 100% scaling | **Open** — not reported in that round. |
| 2. Principal no-hole spline Move Face at 200% scaling | **Open** — the round's HiDPI check was a general 200% scaling pass, not this spline scenario. |
| 4. Three spline preview trials for informational latency | **Open** — no preview latency trials were reported. |

So the **P3B.2.4 corrective physical acceptance gate is complete**, while **P3B
correspondence-reuse sign-off stays unchecked** and its checkbox in `docs/ROADMAP.md`
remains open. No B-Rep face count was independently measured for the private obround
document in that round, and none is claimed here.
