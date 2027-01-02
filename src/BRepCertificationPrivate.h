#pragma once

#include <TopoDS_Face.hxx>

namespace CylindricalHoleRecognition {
struct Result;
Result recognize(const TopoDS_Shape& source, const TopoDS_Face& selected);
}

namespace BRepCertification::detail {
// Private lexical handoff from the recognition evaluation only. Never expose
// an equivalence API accepting caller-provided masses as a public certificate.
class RimVolume final {
    friend CylindricalHoleRecognition::Result CylindricalHoleRecognition::recognize(
        const TopoDS_Shape& source, const TopoDS_Face& selected);
    static bool equivalent(const TopoDS_Shape& candidate, const TopoDS_Shape& reference,
                           double checkedVolume);
};
}
