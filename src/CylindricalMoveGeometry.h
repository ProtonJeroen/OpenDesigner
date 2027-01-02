#pragma once
#include "BRepReconstruction.h"
#include <TopoDS_Shape.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Ax1.hxx>
#include <gp_Vec.hxx>
#include <string>

// No viewport, Part, creation metadata or history dependencies. Coordinates are
// in the input B-Rep frame (including its TopLoc_Location).
namespace CylindricalMoveGeometry {
enum class Status { Success, Unsupported, InvalidInput, Failure };
enum class BossBoundaryMode { Trim, Extend };
enum class Code {
    Moved, Unchanged, HoleExited, InvalidDisplacement, InvalidSource,
    UnsupportedFeature, UnsupportedStock, AmbiguousMaterial, InvalidResult, KernelFailure,
    InvalidPolicy, DisconnectedBoss, InteractingFeatures
};
struct Result {
    Status status = Status::Failure;
    Code code = Code::KernelFailure;
    std::string message;
    TopoDS_Shape shape; // null on any refusal
    gp_Ax1 axis;       // translated axis, even when the hole has exited
    double radius = 0, height = 0;
    explicit operator bool() const { return status == Status::Success; }
};
// Analytic cylindrical identity is independent of creation, stock shape, rim
// curve types and adjacent plane orientation. Reconstruction is certified from
// current adjacency and material, with specific diagnostics when unavailable.
// Local hole reconstruction clips the cylinder against actual planar rim
// supports, including oblique/elliptical and certified open trims. Independent
// material and unaffected face checks protect unrelated features; no cylinder
// count or stock pattern is required. Boundary crossings/complete exit can be
// accepted when certified. Does not mutate source, including on refusal.
Result moveThroughHole(const TopoDS_Shape& source, const TopoDS_Face& mantle,
                       const gp_Vec& displacement);
// A complete, trimmed or overhanging boss on a certified planar support.
// The boundary fallback supports repeated moves across one planar side using
// the current healed support; corners and interacting features are refused.
// The local interior path
// preserves unrelated geometry without a rectangular-stock/cylinder-count rule.
// Existing boundary paths preserve independent parallel cylindrical features.
// Trim clips against certified lateral support boundaries; the local fallback
// uses the healed current planar support. Extend retains the full cylinder, including a connected
// overhang. No invented bridges or support pedestals. Policy is always explicit.
Result moveBoss(const TopoDS_Shape& source, const TopoDS_Face& mantle,
                const gp_Vec& displacement, BossBoundaryMode policy);
// Whole-feature deletion from one current planar-rim hole, notch or boundary-boss wall. Reuses the
// same material certificates as movement, including oblique/elliptical rims; includes connected split mantles and
// boss cap/underside regions. Returns immutable source-to-result correspondence.
bool removeBoundaryFeature(const TopoDS_Shape& source,const TopoDS_Face& mantle,
                           BRepReconstruction::Result& result,QString& error);
// Radial Pull on current geometry: cylindrical holes bounded by certified
// planar rims (including oblique/open trims), and current full or planar-trimmed
// bosses with a certified connected attachment, including overhangs. Actual
// cap/cut supports stay fixed; a vanished historical Trim plane is never inferred.
// No offset-kernel fallback; unsupported neighborhoods return diagnostics.
Result resizeRadius(const TopoDS_Shape& source, const TopoDS_Face& mantle,
                    double radius);
// Phase 6B: exact-diameter resize of a certified cylindrical through-hole, taken
// from the current B-Rep only. The diameter is the caller's intent and the radius
// is half of it exactly; transformed solids, split mantles and split coplanar rim
// faces are handled by the same certificates as a plain primitive hole. One
// recognition and one material certificate per call, so the expensive oblique
// void analysis is not repeated. Outward bosses, lateral notches, blind floors,
// counterbore shoulders and voids crossing existing material are refused with
// their own diagnostics and no mutation.
Result resizeHoleDiameter(const TopoDS_Shape& source, const TopoDS_Face& wall,
                          double diameter);
// Phase 6C: Move Hole. Translates a certified cylindrical through-hole by a
// complete world-space 3D vector, as produced by a geometric direction reference
// or by B - A in Point-to-Point. The vector is honoured as requested: an axial
// component is allowed and never projected away, while the radius, axis direction
// and orientation are preserved so only the axis line moves. The destination
// cutter is re-intersected with the stock's actual current planar rim supports,
// so oblique openings follow their real intersection curves and no historical
// end cap is invented. A displacement along the hole's own axis leaves the
// infinite cylinder invariant and is reported as Code::Unchanged so the caller
// can skip an Undo entry. Bosses, lateral notches, blind floors, counterbore
// shoulders and voids crossing existing material are refused with their own
// diagnostics and no mutation.
Result moveHole(const TopoDS_Shape& source, const TopoDS_Face& wall,
                const gp_Vec& displacement);
// Planar boss-cap height handles derived from current wall, attachment and cap.
// Height reconstruction reuses the certified local planar sweep, without offset.
Result bossHeightReference(const TopoDS_Shape& source,const TopoDS_Face& cap);
Result resizeBossHeight(const TopoDS_Shape& source,const TopoDS_Face& cap,double height);
// Certified paths before global offset: preserve exterior features during a
// side-plane edit, or reconstruct an outward planar cut through one boss.
// Uses actual rim/cap planes and material, not primitive history or a stock crop.
Result movePlanarPreservingExterior(const TopoDS_Shape& source,
                                    const TopoDS_Face& plane, double distance);
}
