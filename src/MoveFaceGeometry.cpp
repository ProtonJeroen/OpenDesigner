#include "BRepTiming.h"
#include "MoveFaceGeometry.h"
#include "BRepCertification.h"
#include "BRepReconstruction.h"
#include "CylindricalMoveGeometry.h"
#include <BRepAdaptor_Surface.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRep_Builder.hxx>
#include <BRepLib.hxx>
#include <BRep_Tool.hxx>
#include <BRepOffset_MakeOffset.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Solid.hxx>
#include <TopoDS_Compound.hxx>
#include <Standard_Failure.hxx>
#include <QDebug>
#include <QStringList>
#include <gp_Pln.hxx>
#include <cmath>

namespace {
constexpr double tolerance = 1.e-7;
int count(const TopoDS_Shape& shape, TopAbs_ShapeEnum type) {
    TopTools_IndexedMapOfShape map;
    TopExp::MapShapes(shape,type,map);
    return map.Extent();
}
QString surfaceName(const TopoDS_Face& face) {
    switch(BRepAdaptor_Surface(face).GetType()) {
    case GeomAbs_Plane:return QStringLiteral("plane");
    case GeomAbs_Cylinder:return QStringLiteral("cylinder");
    case GeomAbs_Cone:return QStringLiteral("cone");
    default:return QStringLiteral("unsupported");
    }
}
QString topologyDetails(const TopoDS_Shape& solid,const TopoDS_Face& target) {
    QStringList neighbors;
    for(TopExp_Explorer f(solid,TopAbs_FACE);f.More();f.Next()) {
        const auto candidate=TopoDS::Face(f.Current());
        if(candidate.IsSame(target)) continue;
        bool adjacent=false;
        for(TopExp_Explorer te(target,TopAbs_EDGE);te.More() && !adjacent;te.Next())
            for(TopExp_Explorer ce(candidate,TopAbs_EDGE);ce.More();ce.Next())
                if(te.Current().IsSame(ce.Current())) { adjacent=true; break; }
        if(adjacent) neighbors<<QStringLiteral("%1(wires=%2)").arg(surfaceName(candidate)).arg(count(candidate,TopAbs_WIRE));
    }
    return QStringLiteral("solids=%1 shells=%2 faces=%3 edges=%4 vertices=%5; target=%6 wires/%7 edges; neighbors=[%8]")
        .arg(count(solid,TopAbs_SOLID)).arg(count(solid,TopAbs_SHELL)).arg(count(solid,TopAbs_FACE))
        .arg(count(solid,TopAbs_EDGE)).arg(count(solid,TopAbs_VERTEX)).arg(count(target,TopAbs_WIRE))
        .arg(count(target,TopAbs_EDGE)).arg(neighbors.join(QStringLiteral(", ")));
}
bool supported(const TopoDS_Shape& shape) {
    if (count(shape,TopAbs_FACE)>64) return false;
    for (TopExp_Explorer f(shape,TopAbs_FACE); f.More(); f.Next()) {
        if (count(f.Current(),TopAbs_WIRE)<1) return false;
        const auto type = BRepAdaptor_Surface(TopoDS::Face(f.Current())).GetType();
        if (type!=GeomAbs_Plane && type!=GeomAbs_Cylinder && type!=GeomAbs_Cone) return false;
    }
    return true;
}

}
static bool planarReference(const TopoDS_Shape& solid, const TopoDS_Face& face,
                                 gp_Pnt& center, gp_Dir& outward, QString& error,bool certifySource) {
    BRepTiming::Scope timingScope("MoveFaceGeometry.MoveFaceGeometry::reference");
    error.clear();
    try {
        bool member=false;
        for (TopExp_Explorer f(solid,TopAbs_FACE);f.More();f.Next())
            if (f.Current().IsSame(face)) member=true;
        if (!member || face.IsNull() || BRepAdaptor_Surface(face).GetType()!=GeomAbs_Plane) {
            error=QStringLiteral("Select one planar face that belongs to the solid.");
            qWarning().noquote()<<"Move Face unsupported target:"<<error<<topologyDetails(solid,face);
            return false;
        }
        double volume=0;
        // Recognize the selected plane independently of unrelated surfaces.
        // Reconstruction routes certify their own local supports separately.
        if (count(solid,TopAbs_FACE)>64 || (certifySource&&!BRepReconstruction::validSolid(solid,volume))) {
            error=QStringLiteral("Move Face needs one valid solid and shell (up to 64 faces).");
            qWarning().noquote()<<"Move Face unsupported topology:"<<error<<topologyDetails(solid,face)
                               <<"valid="<<BRepCheck_Analyzer(solid).IsValid();
            return false;
        }
        GProp_GProps props;
        BRepTiming::Event centroidEvent("Integrate.Area.ReferenceCentroid",face);
        BRepGProp::SurfaceProperties(face,props);centroidEvent.finish({},props.Mass());
        center=props.CentreOfMass();
        // P3B.2.4: the support axis is the parametrisation normal only for a
        // right-handed planar frame; a Revolve cap's axis points into the material
        // and the command would sweep the cap through the solid.
        if (!BRepReconstruction::planarMaterialSide(face,solid,outward,error)) {
            qWarning().noquote()<<"Move Face unsupported target:"<<error<<topologyDetails(solid,face);
            return false;
        }
        return true;
    } catch (const Standard_Failure&) {
        error=QStringLiteral("Open CASCADE could not analyze this face safely."); return false;
    }
}
bool MoveFaceGeometry::reference(const TopoDS_Shape& solid,const TopoDS_Face& face,
                                 gp_Pnt& center,gp_Dir& outward,QString& error) {
    return planarReference(solid,face,center,outward,error,true);
}
bool MoveFaceGeometry::referenceForMove(const TopoDS_Shape& solid,const TopoDS_Face& face,
                                        gp_Pnt& center,gp_Dir& outward,QString& error) {
    bool spline=false;
    if(!BRepReconstruction::preflightPlanarSpline(solid,face,spline,error))return false;
    // Only the proven spline route validates its source in neighborhood before
    // construction. No receipt/candidate is certified by this command reference.
    return planarReference(solid,face,center,outward,error,!spline);
}

static TopoDS_Shape offsetMove(const TopoDS_Shape& source, const TopoDS_Face& sourceFace,
                                   double distance, QString& error) {
    BRepTiming::Scope timingScope("MoveFaceGeometry.offsetMove");
    gp_Pnt center; gp_Dir normal;
    if (!std::isfinite(distance)) { error=QStringLiteral("Enter a finite face offset."); return {}; }
    if (!MoveFaceGeometry::reference(source,sourceFace,center,normal,error)) return {};
    if (std::abs(distance)<tolerance) return source;
    // This kernel route retains its existing surface budget. It is not a
    // recognition rule for the selected plane or for local reconstruction.
    if(!supported(source)) {error=QStringLiteral("The global offset route cannot certify these retained surfaces; a local reconstruction is required.");return {};}
    BRepReconstruction::Prepared prepared;
    if(!BRepReconstruction::prepare(source,sourceFace,prepared,error)) return {};
    const auto& solid=prepared.solid;
    const auto& face=prepared.target;
    try {
        // Work on a deep copy: the offset algorithm must never modify document topology.
        BRepBuilderAPI_Copy copy(solid,true,false);
        auto copiedFace=TopoDS::Face(copy.ModifiedShape(face));
        copiedFace.Orientation(face.Orientation());
        BRepOffset_MakeOffset offset;
        // Intersection mode is essential here: the neighboring face supports
        // stay fixed while their trimming curves are recomputed against the
        // translated target plane.
        // Boolean edits may wrap their single solid in a compound. The offset
        // builder requires the certified solid, not its presentation container.
        TopExp_Explorer solidInput(copy.Shape(),TopAbs_SOLID);
        offset.Initialize(solidInput.Current(),0,tolerance,BRepOffset_Skin,true,false,GeomAbs_Intersection);
        offset.SetOffsetOnFace(copiedFace,distance);
        offset.MakeOffsetShape();
        const auto fail=[&](const QString& reason) -> TopoDS_Shape {
            error=QStringLiteral("Move Face refused: ")+reason;
            qWarning().noquote()<<error<<topologyDetails(solid,face);
            return {};
        };
        if (!offset.IsDone()) {
            qWarning().noquote()<<"Move Face OCCT offset failed: error="<<static_cast<int>(offset.Error())
                               <<"face wires="<<count(face,TopAbs_WIRE)<<"face edges="<<count(face,TopAbs_EDGE)
                               <<"adjacent source topology faces="<<count(solid,TopAbs_FACE);
        }
        TopoDS_Shape result=offset.Shape();
        if(!offset.IsDone() || result.IsNull()) {
            qWarning().noquote()<<"Move Face OCCT returned a null offset result: error="<<static_cast<int>(offset.Error())
                               <<"face wires="<<count(face,TopAbs_WIRE)<<"face edges="<<count(face,TopAbs_EDGE);
            return fail(QStringLiteral("Open CASCADE could not rebuild the translated face and its adjacent intersections (kernel status %1).")
                        .arg(static_cast<int>(offset.Error())));
        }
        // OCCT sometimes returns the closed offset shell instead of its solid.
        // Promote only that single closed shell; never sew or heal an open result.
        if (!result.IsNull() && result.ShapeType()==TopAbs_SHELL && BRep_Tool::IsClosed(result)) {
            auto solidResult=BRepBuilderAPI_MakeSolid(TopoDS::Shell(result)).Solid();
            if (!BRepLib::OrientClosedSolid(solidResult)) return fail(QStringLiteral("the offset shell cannot bound a solid."));
            result=solidResult;
        }
        // Older offset builders assign coarse edge/vertex tolerances even to
        // analytic intersections. Recompute from the curve representations and
        // their endpoints; never cap tolerances to make a candidate acceptable.
        BRepLib::SameParameter(result,tolerance,true);
        TopTools_IndexedMapOfShape edges;TopExp::MapShapes(result,TopAbs_EDGE,edges);
        BRep_Builder builder;TopoDS_Compound network;builder.MakeCompound(network);
        for(int i=1;i<=edges.Extent();++i) builder.Add(network,edges(i));
        // Only the edge network: face-size heuristics in UpdateTolerances(true)
        // must not replace the existing surface tolerances.
        BRepLib::UpdateTolerances(network,true);
        if(!BRepCertification::withinTolerance(result,1.e-6))
            return fail(QStringLiteral("the offset result exceeds the local reconstruction tolerance limit."));
        double volume=0;
        if (result.IsNull() || !supported(result) || !BRepReconstruction::validSolid(result,volume)) {
            const QString details=QStringLiteral("solids=%1 shells=%2 faces=%3 edges=%4 vertices=%5 valid=%6 supported=%7")
                .arg(count(result,TopAbs_SOLID)).arg(count(result,TopAbs_SHELL)).arg(count(result,TopAbs_FACE))
                .arg(count(result,TopAbs_EDGE)).arg(count(result,TopAbs_VERTEX))
                .arg(!result.IsNull() && BRepCheck_Analyzer(result).IsValid())
                .arg(!result.IsNull() && supported(result));
            qWarning().noquote()<<"Move Face candidate rejected:"<<details;
            return fail(QStringLiteral("the offset result is not a valid supported single solid (%1). ").arg(details));
        }
        GProp_GProps before;
        BRepGProp::VolumeProperties(solid,before);
        if ((volume-before.Mass())*distance<=0) return fail(QStringLiteral("volume did not change in the requested direction."));
        gp_Pln expected=BRepAdaptor_Surface(face).Plane();
        expected.Translate(gp_Vec(normal)*distance);
        if(!BRepReconstruction::supports(solid,result,face,expected,error)) return {};
        BRepReconstruction::Result finished;
        if(!BRepReconstruction::finish(source,result,sourceFace,expected,finished,error)) return {};
        return finished.solid;
    } catch (const Standard_Failure&) {
        error=QStringLiteral("Open CASCADE could not move this face. Original geometry was kept."); return {};
    }
}

TopoDS_Shape MoveFaceGeometry::move(const TopoDS_Shape& source,const TopoDS_Face& face,
                                  double distance,QString& error,ReconstructionPolicy policy) {
    BRepTiming::Scope timingScope("MoveFaceGeometry.MoveFaceGeometry::move");
    gp_Pnt center;gp_Dir normal;
    if(!std::isfinite(distance)) {error=QStringLiteral("Enter a finite face offset.");return {};}
    const bool nonzeroSplinePolicy=policy==ReconstructionPolicy::AxialInvariantCap&&std::abs(distance)>=tolerance;
    if(nonzeroSplinePolicy ? !referenceForMove(source,face,center,normal,error)
                           : !reference(source,face,center,normal,error)) return {};
    if(std::abs(distance)<tolerance) return source;
    BRepReconstruction::Result local;QString localError;
    if(BRepReconstruction::movePlanarLocal(source,face,distance,local,localError,policy==ReconstructionPolicy::AxialInvariantCap)) {error.clear();return local.solid;}
    // Only Move Face opts into elliptical cap reconstruction. An unsuccessful
    // certificate must not retry global offset/stock reconstruction on it.
    if(policy!=ReconstructionPolicy::Existing) for(TopExp_Explorer it(source,TopAbs_FACE);it.More();it.Next()) {
        BRepCertification::EllipticExtrusion support;
        if(!BRepCertification::ellipticExtrusion(BRepReconstruction::SupportDescriptor(TopoDS::Face(it.Current())),support)) continue;
        if(BRepReconstruction::moveEllipticalCap(source,face,gp_Vec(normal)*distance,local,error)) return local.solid;
        return {};
    }
    // Never retry unrelated global algorithms after a spline certificate fails.
    for(TopExp_Explorer it(source,TopAbs_FACE);it.More();it.Next()) {
        const auto type=BRepAdaptor_Surface(TopoDS::Face(it.Current())).GetType();
        if(type==GeomAbs_BSplineSurface||type==GeomAbs_SurfaceOfExtrusion) {
            error=localError;return {};
        }
    }
    const auto preserved=CylindricalMoveGeometry::movePlanarPreservingExterior(source,face,distance);
    if(preserved) {error.clear();return preserved.shape;}
    // OCCT 7.9's global offset intersection can SIGSEGV at a planar cut through
    // a cylinder. A failed local certificate must refuse, never retry that path.
    BRepReconstruction::Neighborhood contact;QString contactError;
    if(!BRepReconstruction::neighborhood(source,face,contact,contactError)) {
        error=QStringLiteral("Cannot certify the selected neighborhood for offset fallback: %1").arg(contactError);return {};
    }
    for(const auto& adjacent:contact.neighbors) {
        const BRepAdaptor_Surface s(adjacent);
        if(s.GetType()!=GeomAbs_Cylinder||s.Cylinder().Axis().Direction().IsParallel(normal,1.e-8)) continue;
        error=QStringLiteral("Move Face refused at a transverse cylindrical intersection. %1 %2")
            .arg(localError,QString::fromStdString(preserved.message));return {};
    }
    const auto offset=offsetMove(source,face,distance,error);
    if(!offset.IsNull()) return offset;
    const QString offsetError=error;
    auto expected=BRepAdaptor_Surface(face).Plane();expected.Translate(gp_Vec(normal)*distance);
    BRepReconstruction::Result rebuilt;
    if(!BRepReconstruction::rebuildPlanar(source,face,expected,rebuilt,error)) {
        error=QStringLiteral("%1 Local route: %2 Planar-cell route: %3").arg(offsetError,localError,error);return {};
    }
    GProp_GProps before,after;BRepGProp::VolumeProperties(source,before);BRepGProp::VolumeProperties(rebuilt.solid,after);
    if((after.Mass()-before.Mass())*distance<=0) {
        error=QStringLiteral("Reconstructed volume did not change in the requested direction.");return {};
    }
    return rebuilt.solid;
}
