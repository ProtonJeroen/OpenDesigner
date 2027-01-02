#pragma once

#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Ax1.hxx>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace CylindricalHoleRecognition {
enum class Kind { ThroughHole, Boss, Notch, BlindHole, Ambiguous, NonCylinder, InvalidInput };

struct Opening {
    TopoDS_Face support; // Representative face, also first in supports.
    TopoDS_Wire loop;
    std::vector<TopoDS_Face> supports; // All planar faces incident on this rim.
};

// Topology belongs to the isolated neighborhood copy in the input frame.
// Axis starts at the first rim's center. Depth is center-to-center along
// the axis, including when oblique planes produce elliptical openings.
struct ThroughHole {
    gp_Ax1 axis;
    double radius;
    double depth;
    std::vector<TopoDS_Face> walls;
    std::array<Opening, 2> openings;
};

struct Result {
    Kind kind;
    std::string message;
    std::optional<ThroughHole> hole = std::nullopt;
};

// Only ThroughHole supplies certified geometry. Other kinds diagnose refusal.
Result recognize(const TopoDS_Shape& source, const TopoDS_Face& selected);
}
