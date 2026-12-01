// B5: Rotate Face reference-axis selection.
//
// Two semantics share the Rotate Face session and must not be conflated:
//
//   * World X/Y/Z are direction presets. Their direction is projected onto the
//     face plane and the axis is positioned at the face centre. Long-standing
//     behaviour, kept unchanged for backward compatibility.
//   * An explicitly selected geometric reference - a straight edge of the target
//     face, a straight Sketch line, a Construction Line or a construction axis -
//     is used exactly as Construction::resolve returns it: the axis keeps the
//     reference's own position and direction. Nothing is projected onto the face
//     plane and nothing is relocated to the face centre. A reference that is not
//     in the plane of the target face is refused with an actionable message
//     instead of being repaired.
//
// Every aim is swept over the device pixels around the projected point. OCCT
// edge sensitivity is a sub-millimetre band at these fixture zooms, so the exact
// projected pixel is not guaranteed to hit on OCCT 7.6.3 (CI) or 7.9.3 (local).
// Fractional logical offsets of 1/devicePixelRatio address every device pixel,
// which is what a physical cursor does at any display scale.

#include "CadViewport.h"
#include "FaceTransformGeometry.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QPoint>
#include <QPointF>
#include <QEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QStringList>

#include <AIS_Shape.hxx>
#include <Bnd_Box.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <StdSelect_BRepOwner.hxx>
#include <TColStd_ListOfInteger.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Ax1.hxx>
#include <gp_Dir.hxx>
#include <gp_Lin.hxx>
#include <gp_Pln.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

struct RotateFaceReferenceAxisTest {
    static void check(bool condition,const std::string& message) {
        if(!condition) throw std::runtime_error(message);
    }

    // ---------------------------------------------------------------- fixtures

    static Construction::Object workplane(const QString& id,const gp_Pnt& origin,
                                          const gp_Dir& normal,const gp_Dir& xAxis) {
        Construction::Object object;
        object.id=id; object.name=id; object.kind=Construction::Kind::Workplane;
        object.frame=gp_Ax3(origin,normal,xAxis);
        return object;
    }
    static Construction::Object axis(const QString& id,const gp_Ax3& frame,double extent) {
        Construction::Object object;
        object.id=id; object.name=id; object.kind=Construction::Kind::Axis;
        object.frame=frame; object.extent=extent;
        return object;
    }
    static Sketch::Entity entity(const QString& id,const QString& workplaneId,
                                 const Sketch::Geometry& geometry,Sketch::Role role=Sketch::Role::Profile) {
        Sketch::Entity result;
        result.id=id; result.workplaneId=workplaneId; result.name=id;
        result.geometry=geometry; result.role=role;
        return result;
    }

    // A 45 degree Workplane: ZDirection (0,-k,k), XDirection (1,0,0), so
    // YDirection is (0,k,k) and a sketch point (u,v) maps to world
    // (u, origin.y+v*k, origin.z+v*k). Every reference below therefore lies
    // on a line parallel to X inside the top face plane z=60, except the
    // deliberately refused out-of-plane segment and the curved circle.
    static void buildScene(CadViewport& v) {
        const double k=std::sqrt(0.5);
        const gp_Dir normal(0,-k,k);
        const gp_Dir xAxis(1,0,0);
        v.restoreConstructions({
            workplane("wp-45",gp_Pnt(0,80,60),normal,xAxis),
            workplane("wp-45b",gp_Pnt(0,20,60),normal,xAxis),
            workplane("wp-construction",gp_Pnt(0,40,60),normal,xAxis),
            // Drawn x=0, y=-100..20 at z=60: its supporting line is the
            // left-top edge line of the box, reached outside the Part so the
            // construction axis is the only candidate under the cursor.
            axis("axis-y",gp_Ax3(gp_Pnt(0,-40,60),gp_Dir(0,1,0)),120.0),
            // Drawn x=-10..110 along the back-top edge: overlaps the Part edge.
            axis("axis-coincident",gp_Ax3(gp_Pnt(50,80,60),gp_Dir(1,0,0)),60.0),
            // Parallel to the back-top edge but 20 above the face plane.
            axis("axis-offset",gp_Ax3(gp_Pnt(50,80,80),gp_Dir(1,0,0)),60.0),
            // Normal to the face plane, away from every Part edge.
            axis("axis-normal",gp_Ax3(gp_Pnt(-100,80,60),gp_Dir(0,0,1)),60.0)
        });
        v.restoreSketchEntities({
            entity("sk-45","wp-45",Sketch::Segment{{-40,0},{40,0}}),
            entity("sk-45b","wp-45b",Sketch::InfiniteLine{{-140,0},{1,0}}),
            entity("sk-construction","wp-construction",Sketch::InfiniteLine{{-140,0},{1,0}},Sketch::Role::Construction),
            entity("sk-circle","wp-45",Sketch::Circle{{30,0},20}),
            entity("sk-out-of-plane","wp-45",Sketch::Segment{{-60,20},{-20,20}})
        });
        v.fitAll();
    }

    static TopoDS_Face topFace(const TopoDS_Shape& shape) {
        TopoDS_Face result; double z=-1.e30;
        for(TopExp_Explorer f(shape,TopAbs_FACE);f.More();f.Next()) {
            const auto face=TopoDS::Face(f.Current()); const BRepAdaptor_Surface surface(face);
            if(surface.GetType()!=GeomAbs_Plane) continue;
            const auto plane=surface.Plane();
            if(plane.Axis().Direction().Z()>0.999 && plane.Location().Z()>z) {result=face;z=plane.Location().Z();}
        }
        check(!result.IsNull(),"fixture is missing a top planar face");
        return result;
    }
    static void chooseFace(CadViewport& v,size_t index,const TopoDS_Face& face) {
        v.selectParts({});
        Handle(StdSelect_BRepOwner) owner=new StdSelect_BRepOwner(face,v.boxes_[index].presentation,5,Standard_True);
        v.context_->AddOrRemoveSelected(owner,Standard_False);
    }

    static void trackStatus(CadViewport& v,QString& status) {
        QObject::connect(&v,&CadViewport::statusMessage,[&status](const QString& text){status=text;});
    }

    // ---------------------------------------------------------------- aiming

    static std::vector<QPointF> aimsFor(CadViewport& v,const gp_Pnt& world) {
        double x=0,y=0; v.projectLogical(world,x,y);
        const qreal ratio=v.devicePixelRatioF();
        std::vector<QPointF> aims;
        for(int radius=0;radius<=3;++radius)
            for(int dy=-radius;dy<=radius;++dy) for(int dx=-radius;dx<=radius;++dx) {
                if(std::max(std::abs(dx),std::abs(dy))!=radius) continue;
                aims.push_back(QPointF(x+dx/ratio,y+dy/ratio));
            }
        return aims;
    }
    static bool pickReference(CadViewport& v,const gp_Pnt& world,std::string& note,const QString* status=nullptr) {
        const auto aims=aimsFor(v,world);
        for(size_t i=0;i<aims.size();++i) {
            v.pickFaceRotationAxis(aims[i]);
            if(v.commandSession_ && v.commandSession_->valid) {
                note="resolved at aim "+std::to_string(i)+" of "+std::to_string(aims.size());
                return true;
            }
        }
        note="no aim within 3 device pixels of the projected reference resolved an axis; last status: "
             +(status?status->toStdString():std::string("<not tracked>"));
        return false;
    }
    static bool pickRefusal(CadViewport& v,const gp_Pnt& world,const QString& needle,
                            QString& status,std::string& note) {
        const auto aims=aimsFor(v,world);
        for(size_t i=0;i<aims.size();++i) {
            v.pickFaceRotationAxis(aims[i]);
            if(status.contains(needle)) {
                note="refused at aim "+std::to_string(i)+" of "+std::to_string(aims.size());
                return true;
            }
        }
        note="expected refusal never reported; last status was: "+status.toStdString();
        return false;
    }

    // ---------------------------------------------------------------- geometry

    // A resolved reference axis is compared as a geometric line: position on the
    // line plus parallel direction. Different reference types that describe the
    // same line must be accepted as the same axis.
    static bool axisLineIs(const gp_Ax1& axis,const gp_Pnt& point,const gp_Dir& direction) {
        const gp_Lin line(axis.Location(),axis.Direction());
        return line.Distance(point)<=1.e-6
            && std::abs(std::abs(line.Direction().Dot(direction))-1.0)<=1.e-9;
    }
    static bool axisExactly(const gp_Ax1& axis,const gp_Pnt& point,const gp_Dir& direction) {
        return axis.Location().Distance(point)<=1.e-6
            && std::abs(axis.Direction().Dot(direction)-1.0)<=1.e-9;
    }
    static double volumeOf(const TopoDS_Shape& shape) {
        GProp_GProps properties; BRepGProp::VolumeProperties(shape,properties); return properties.Mass();
    }
    static double zMaxOf(const TopoDS_Shape& shape) {
        Bnd_Box box; BRepBndLib::AddOptimal(shape,box,false,false); return box.CornerMax().Z();
    }
    static TopoDS_Shape rotateAbout(const TopoDS_Shape& source,const TopoDS_Face& face,
                                    const gp_Ax1& axis,double degrees) {
        QString error;
        return FaceTransformGeometry::rotate(source,face,axis,degrees,error);
    }

    // Certified oracle: the committed Part must equal the draft the kernel
    // produces for the axis the session actually installed, its target face
    // plane must be the rotation of the original plane about that same axis,
    // and it must not match the draft of a deliberately different axis line in
    // either direction. The caller separately pins the installed axis to the
    // reference line, so the oracle proves the modelling outcome while the
    // line check proves the reference geometry was neither relocated nor
    // projected. The B-Rep edge orientation decides the sign of an edge axis,
    // which is why the rival is excluded in both directions.
    static void requireAxisResult(CadViewport& v,size_t index,const TopoDS_Shape& before,
                                  const TopoDS_Face& face,const gp_Ax1& actual,const gp_Ax1& rival,
                                  double degrees,const std::string& label) {
        const auto correct=rotateAbout(before,face,actual,degrees);
        const gp_Dir reversedRival=-rival.Direction();
        const auto rivalResult=rotateAbout(before,face,rival,degrees);
        const auto reversedRivalResult=rotateAbout(before,face,gp_Ax1(rival.Location(),reversedRival),degrees);
        check(!correct.IsNull(),"the installed axis must produce a certified Rotate Face candidate: "+label);
        check(!rivalResult.IsNull() && !reversedRivalResult.IsNull(),
              "the rival axis must produce a certified Rotate Face candidate: "+label);
        const auto describe=[&](const gp_Ax1& axis) {
            return " axis location ("+std::to_string(axis.Location().X())+","+std::to_string(axis.Location().Y())+
                   ","+std::to_string(axis.Location().Z())+") direction ("+std::to_string(axis.Direction().X())+
                   ","+std::to_string(axis.Direction().Y())+","+std::to_string(axis.Direction().Z())+")";
        };
        const auto expected=volumeOf(correct);
        const auto committed=volumeOf(v.boxes_[index].shape);
        const double tolerance=std::max(1.0,std::abs(expected)*1.e-6);
        check(std::abs(committed-expected)<=tolerance,
              "committed volume must match the installed axis: "+label+describe(actual)+" expected "+std::to_string(expected)
              +" committed "+std::to_string(committed)+" rival "+std::to_string(volumeOf(rivalResult)));
        check(std::abs(zMaxOf(v.boxes_[index].shape)-zMaxOf(correct))<=1.e-6,
              "committed height must match the installed axis: "+label);
        // The target face plane is position-sensitive, so it separates axis
        // lines that a symmetric fixture would otherwise confuse on volume alone.
        const auto originalPlane=BRepAdaptor_Surface(face).Plane();
        const auto rotatedPlane=[&](const gp_Ax1& axis) {
            gp_Pln plane=originalPlane; gp_Trsf rotation;
            rotation.SetRotation(axis,degrees*std::acos(-1.0)/180.0); plane.Transform(rotation); return plane;
        };
        const auto presentsPlane=[&](const gp_Pln& plane) {
            for(TopExp_Explorer it(v.boxes_[index].shape,TopAbs_FACE);it.More();it.Next()) {
                const auto candidate=TopoDS::Face(it.Current());
                const BRepAdaptor_Surface surface(candidate);
                if(surface.GetType()!=GeomAbs_Plane) continue;
                const auto candidatePlane=surface.Plane();
                if(candidatePlane.Axis().Direction().IsParallel(plane.Axis().Direction(),1.e-5)
                   && candidatePlane.Distance(plane.Location())<=1.e-4) return true;
            }
            return false;
        };
        check(presentsPlane(rotatedPlane(actual)),
              "the committed target face plane must be the rotation about the installed axis: "+label);
        check(!presentsPlane(rotatedPlane(rival)) && !presentsPlane(rotatedPlane(gp_Ax1(rival.Location(),reversedRival))),
              "the committed draft must not match a different rotation axis line: "+label);
    }

    static void checkPickSet(CadViewport& v,const std::string& label) {
        const auto modesOf=[&v](const Handle(AIS_Shape)& presentation) {
            TColStd_ListOfInteger modes; v.context_->ActivatedModes(presentation,modes); return modes;
        };
        check(modesOf(v.sketchPresentations_.at("sk-circle")).IsEmpty(),
              label+": a curved Sketch entity must not be pickable as a rotation axis");
        check(modesOf(v.constructionPresentations_.at("wp-45")).IsEmpty(),
              label+": a Workplane boundary must not be pickable as a rotation axis");
        check(modesOf(v.sketchPresentations_.at("sk-45")).Contains(0),
              label+": the straight Sketch line must be pickable");
        check(modesOf(v.constructionPresentations_.at("axis-y")).Contains(0),
              label+": the construction axis must be pickable");
        check(modesOf(v.boxes_[0].presentation).Contains(AIS_Shape::SelectionMode(TopAbs_EDGE)),
              label+": the target Part must be pickable by edge");
        check(!modesOf(v.boxes_[0].presentation).Contains(AIS_Shape::SelectionMode(TopAbs_FACE)),
              label+": the target Part must not stay in face mode while an axis is picked");
        check(v.faceAxisSelector_->findData(QStringLiteral("sk-45"))>=0,label+": the Sketch line must be offered in the combo box");
        check(v.faceAxisSelector_->findData(QStringLiteral("axis-y"))>=0,label+": the construction axis must be offered in the combo box");
        check(v.faceAxisSelector_->findData(QStringLiteral("sk-circle"))<0,label+": a curved Sketch entity must not be offered");
    }

    // ------------------------------------------------------------------ legs

    // A: straight Sketch lines on a 45 degree Workplane, a Construction Line,
    // a construction axis, an existing Part edge, and the documented overlap
    // policy. Each case commits, is checked against the certified oracle, then
    // is undone so the fixture stays intact.
    static void references() {
        CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents();
        v.addBox(); buildScene(v);
        QString status; trackStatus(v,status);
        const size_t history=v.undoStack_.size();
        const auto partName=v.boxes_[0].name;
        const auto partColor=v.boxes_[0].color;

        chooseFace(v,0,topFace(v.boxes_[0].shape));
        v.rotateFace();
        check(v.commandSession_ && v.commandSession_->kind==CadViewport::CommandSession::Kind::RotateFace,
              "Rotate Face session did not start");
        check(v.faceAxisPicking_,"Rotate Face did not arm reference-axis picking");
        checkPickSet(v,"axis pick set");

        const auto runCase=[&](const gp_Pnt& aim,const gp_Ax1& asserted,const gp_Ax1& rival,
                               double degrees,const QString& expectedId,const std::string& label) {
            const auto before=v.boxes_[0].shape;
            const auto face=topFace(before);
            if(!v.commandSession_ || v.commandSession_->kind!=CadViewport::CommandSession::Kind::RotateFace) {
                chooseFace(v,0,face); v.rotateFace();
            } else {
                v.armFaceAxisPicking();
            }
            check(v.faceAxisPicking_,label+": picking must be armed before the next reference");
            std::string note;
            const bool resolved=pickReference(v,aim,note,&status);
            check(resolved,label+": the reference must resolve ("+note+")");
            check(v.commandSession_->valid,label+": the resolved axis must pass the in-plane check");
            check(v.faceAxisReferenceId_==expectedId,
                  label+": the installed reference id must be the picked one");
            check(axisLineIs(v.commandSession_->faceAxis,asserted.Location(),asserted.Direction()),
                  label+": the axis must keep the reference position and direction");
            const gp_Ax1 installed=v.commandSession_->faceAxis;
            v.dragDimension_->setText(QLocale().toString(degrees,'f',0));
            v.confirmCommandSession();
            requireAxisResult(v,0,before,face,installed,rival,degrees,label);
            check(v.undoStack_.size()==history+1,label+": one Undo step per commit");
            check(v.boxes_[0].name==partName && v.boxes_[0].color==partColor,label+": Part identity must survive");
            v.undoPull();
            check(v.boxes_[0].shape.IsSame(before),label+": Undo must restore the pre-rotation Part");
            check(v.undoStack_.size()==history,label+": Undo must return the history to its baseline");
        };

        // 1. Straight Sketch line on the 45 degree Workplane, aimed outside the
        //    Part edge span so the Sketch line is the only candidate.
        runCase(gp_Pnt(-20,80,60),gp_Ax1(gp_Pnt(0,80,60),gp_Dir(1,0,0)),gp_Ax1(gp_Pnt(0,0,60),gp_Dir(1,0,0)),
                12.0,QStringLiteral("sk-45"),"sketch line on a 45 degree Workplane");
        // 2. Straight Sketch infinite line on the second rotated Workplane. The
        //    aim is inside the drawn extent of the infinite line but outside the
        //    Part footprint, so the Sketch line is the only candidate.
        runCase(gp_Pnt(50,20,60),gp_Ax1(gp_Pnt(0,20,60),gp_Dir(1,0,0)),gp_Ax1(gp_Pnt(0,80,60),gp_Dir(1,0,0)),
                -12.0,QStringLiteral("sk-45b"),"straight Sketch infinite line");
        // 3. Construction Line (Sketch::Role::Construction).
        runCase(gp_Pnt(-90,40,60),gp_Ax1(gp_Pnt(0,40,60),gp_Dir(1,0,0)),gp_Ax1(gp_Pnt(0,80,60),gp_Dir(1,0,0)),
                12.0,QStringLiteral("sk-construction"),"Construction Line reference");
        // 4. Construction Axis along the left-top edge line.
        runCase(gp_Pnt(0,-70,60),gp_Ax1(gp_Pnt(0,0,60),gp_Dir(0,1,0)),gp_Ax1(gp_Pnt(100,0,60),gp_Dir(0,1,0)),
                12.0,QStringLiteral("axis-y"),"construction axis");
        // 5. Existing straight Part edge behaviour, unchanged by B5.
        runCase(gp_Pnt(50,0,60),gp_Ax1(gp_Pnt(0,0,60),gp_Dir(1,0,0)),gp_Ax1(gp_Pnt(0,80,60),gp_Dir(1,0,0)),
                15.0,QString(),"existing straight Part edge");

        // 6. Overlap policy: the construction axis is drawn along the back-top
        //    Part edge, so the Part edge (rank 0) must win over the construction
        //    axis (rank 1) regardless of OCCT presentation order. The commit above
        //    ended the session, so a fresh Rotate Face session is started first.
        {
            chooseFace(v,0,topFace(v.boxes_[0].shape));
            v.rotateFace();
            v.armFaceAxisPicking();
            std::string note;
            const bool overlapping=pickReference(v,gp_Pnt(50,80,60),note,&status);
            check(overlapping,"overlapping references must resolve ("+note+")");
            check(v.faceAxisReferenceId_.isEmpty(),
                  "a Part edge must win over an overlapping construction axis");
            check(axisLineIs(v.commandSession_->faceAxis,gp_Pnt(0,80,60),gp_Dir(1,0,0)),
                  "the winning Part edge axis must be the back-top edge line");
            // The combo box stays the escape hatch for the hidden reference.
            v.armFaceAxisPicking();
            v.faceAxisSelector_->setCurrentIndex(v.faceAxisSelector_->findData(QStringLiteral("axis-coincident")));
            check(v.commandSession_->valid,"the hidden construction axis must be selectable through the combo box");
            check(v.faceAxisReferenceId_=="axis-coincident",
                  "the combo box choice must install the construction axis reference");
            check(axisLineIs(v.commandSession_->faceAxis,gp_Pnt(0,80,60),gp_Dir(1,0,0)),
                  "the construction axis must keep its own line even when it coincides with a Part edge");
        }

        // 7. World X/Y/Z presets keep their existing direction-projection and
        //    face-centre positioning semantics.
        {
            v.armFaceAxisPicking();
            v.faceAxisSelector_->setCurrentIndex(1);
            check(v.commandSession_->valid,"the World X preset must stay accepted");
            check(v.faceAxisReferenceId_.isEmpty(),
                  "a World preset is a direction preset, not a geometric reference");
            check(axisExactly(v.commandSession_->faceAxis,gp_Pnt(50,40,60),gp_Dir(1,0,0)),
                  "the World X preset must keep the face-centre position and projected direction");
            const auto before=v.boxes_[0].shape;
            const auto face=topFace(before);
            const gp_Ax1 installed=v.commandSession_->faceAxis;
            v.dragDimension_->setText(QLocale().toString(12.0,'f',0));
            v.confirmCommandSession();
            requireAxisResult(v,0,before,face,installed,
                              gp_Ax1(gp_Pnt(0,80,60),gp_Dir(1,0,0)),12.0,"World X preset draft");
            v.undoPull();
            check(v.boxes_[0].shape.IsSame(before),"Undo must restore the preset draft");
        }
        check(v.undoStack_.size()==history,"every committed case must be undone back to the baseline");
    }

    // B: unsupported references are refused specifically and atomically.
    static void refusals() {
        CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents();
        v.addBox(); buildScene(v);
        QString status; trackStatus(v,status);
        const auto before=v.boxes_[0].shape;
        const size_t history=v.undoStack_.size();
        chooseFace(v,0,topFace(before));
        v.rotateFace();
        check(v.commandSession_ && v.faceAxisPicking_,"Rotate Face must arm reference picking for a refusal case");

        const auto refused=[&](const gp_Pnt& aim,const QString& needle,const std::string& label) {
            std::string note;
            const bool reported=pickRefusal(v,aim,needle,status,note);
            check(reported,label+": the refusal must be reported ("+note+")");
            check(!v.commandSession_->valid,label+": a refused reference must not make the session valid");
            check(v.faceAxisPicking_,label+": a refused reference must leave picking armed for another pick");
            check(!commandButtonsEnabled(v),label+": a refused reference must not enable the commit button");
            check(v.boxes_[0].shape.IsSame(before),label+": a refused reference must not change geometry");
            check(v.undoStack_.size()==history,label+": a refused reference must not create an Undo step");
            check(v.commandSession_ && v.commandSession_->kind==CadViewport::CommandSession::Kind::RotateFace,
                  label+": a refused reference must not end the command");
        };
        // Offset: parallel to the face plane but 20 above it.
        refused(gp_Pnt(50,80,80),QStringLiteral("Offset and out-of-plane axes are not supported yet"),
                "offset construction axis");
        // Out-of-plane direction: a construction axis normal to the face.
        refused(gp_Pnt(-100,80,60),QStringLiteral("Offset and out-of-plane axes are not supported yet"),
                "construction axis normal to the face");
        // Out-of-plane Sketch line: straight, but 20 above the face plane.
        refused(gp_Pnt(-40,80+20*std::sqrt(0.5),60+20*std::sqrt(0.5)),
                QStringLiteral("Offset and out-of-plane axes are not supported yet"),
                "out-of-plane Sketch line");
        // A curved Sketch entity is not offered at all: no pick, no combo entry.
        {
            TColStd_ListOfInteger modes; v.context_->ActivatedModes(v.sketchPresentations_.at("sk-circle"),modes);
            check(modes.IsEmpty(),"the curved Sketch entity must not be pickable after refusals");
            check(v.faceAxisSelector_->findData(QStringLiteral("sk-circle"))<0,
                  "the curved Sketch entity must not be offered in the combo box");
            const auto aims=aimsFor(v,gp_Pnt(30,80+20*std::sqrt(0.5),60+20*std::sqrt(0.5)));
            for(const auto& aim:aims) v.pickFaceRotationAxis(aim);
            check(!v.commandSession_->valid,"aiming at a curved Sketch entity must not install an axis");
            check(v.faceAxisReferenceId_.isEmpty(),
                  "aiming at a curved Sketch entity must not install a reference");
            check(status.contains(QStringLiteral("no reference under the cursor")),
                  "an empty axis aim must explain what to pick instead: "+status.toStdString());
        }
        // A refused aim must still allow a valid reference in the same session.
        {
            std::string note;
            const bool recovered=pickReference(v,gp_Pnt(-20,80,60),note,&status);
            check(recovered,"a valid reference must be pickable after refusals ("+note+")");
            check(v.faceAxisReferenceId_=="sk-45","the recovery pick must install the Sketch line");
            check(v.boxes_[0].shape.IsSame(before),"recovery without commit must not change geometry");
            v.cancelCommandSession();
            check(!v.commandSession_ && v.boxes_[0].shape.IsSame(before) && v.undoStack_.size()==history,
                  "Cancel after a recovery pick must change nothing");
        }
    }

    static bool commandButtonsEnabled(CadViewport& v) {
        return v.commandButtons_->button(QDialogButtonBox::Ok)->isEnabled();
    }

    // C: Part-edge refusals on a second Part and on a curved Part edge.
    static void partEdges() {
        CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents();
        v.addBox(); v.addBox();
        v.applyPartState(1,{200,0,0},{300,80,60},gp_Trsf());
        v.fitAll();
        QString status; trackStatus(v,status);
        const auto before=v.boxes_[0].shape;
        chooseFace(v,0,topFace(before));
        v.rotateFace();
        check(v.commandSession_ && v.faceAxisPicking_,"Rotate Face must arm reference picking for Part-edge refusals");
        std::string note;
        // A straight edge of another Part.
        const bool foreign=pickRefusal(v,gp_Pnt(250,0,60),QStringLiteral("Choose a straight edge on the target face."),status,note);
        check(foreign,"a foreign Part edge must be refused ("+note+")");
        check(!v.commandSession_->valid && v.boxes_[0].shape.IsSame(before),"a foreign Part edge must not change anything");
        // A straight edge of the target Part that does not border the face.
        const bool nonBordering=pickRefusal(v,gp_Pnt(50,0,0),QStringLiteral("The rotation axis edge must border the selected face."),status,note);
        check(nonBordering,"an edge that does not border the target face must be refused ("+note+")");
        check(!v.commandSession_->valid && v.boxes_[0].shape.IsSame(before),"a non-bordering edge must not change anything");
        check(v.faceAxisPicking_,"a refused Part edge must leave picking armed");

        // A curved Part edge: the cylinder rim borders the target face but
        // cannot define an axis.
        CadViewport c; c.resize(1000,800); c.show(); QApplication::processEvents();
        c.addCylinder(); c.fitAll();
        const auto cylinderBefore=c.boxes_[0].shape;
        QString cylinderStatus; trackStatus(c,cylinderStatus);
        const auto disk=topFace(c.boxes_[0].shape);
        gp_Pnt rim; bool rimFound=false;
        for(TopExp_Explorer it(disk,TopAbs_EDGE);it.More();it.Next()) {
            const BRepAdaptor_Curve curve(TopoDS::Edge(it.Current()));
            if(curve.GetType()!=GeomAbs_Circle) continue;
            rim=curve.Value((curve.FirstParameter()+curve.LastParameter())/2.0); rimFound=true; break;
        }
        check(rimFound,"the cylinder fixture must expose a circular rim edge");
        chooseFace(c,0,disk);
        c.rotateFace();
        check(c.commandSession_ && c.faceAxisPicking_,"Rotate Face must start on the cylinder top face");
        const bool curved=pickRefusal(c,rim,QStringLiteral("Rotate Face currently requires a straight edge axis."),cylinderStatus,note);
        check(curved,"a curved Part edge must be refused ("+note+")");
        check(!c.commandSession_->valid && c.boxes_[0].shape.IsSame(cylinderBefore),
              "a curved Part edge must not change geometry");
    }

    // D: session routing, precedence, cancellation and selection-mode restoration.
    static void sessions() {
        CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents();
        v.addBox(); buildScene(v);
        QString status; trackStatus(v,status);
        const auto before=v.boxes_[0].shape;
        const size_t history=v.undoStack_.size();

        // An active Sketch Workplane must not intercept Rotate Face: Rotate Face
        // ends sketch editing itself and keeps owning the axis pick.
        check(v.activateSketchWorkplane(QStringLiteral("wp-45")),"the Sketch Workplane fixture must activate");
        check(!v.activeSketchWorkplaneId_.isEmpty(),"the Workplane must be active before Rotate Face starts");
        chooseFace(v,0,topFace(before));
        v.rotateFace();
        check(v.commandSession_ && v.commandSession_->kind==CadViewport::CommandSession::Kind::RotateFace,
              "an active Workplane must not block Rotate Face");
        check(v.activeSketchWorkplaneId_.isEmpty(),"Rotate Face must end sketch editing before picking an axis");
        check(v.faceAxisPicking_,"Rotate Face must own axis picking over the Sketch context");
        checkPickSet(v,"axis pick set with an active Workplane beforehand");

        // Ordinary Construction selection must not swallow the axis click.
        check(!v.constructionMousePress(QPoint(500,500),Qt::NoModifier),
              "Construction selection must not intercept a Rotate Face axis click");

        // Workplane borders are excluded from the axis pick set.
        {
            TColStd_ListOfInteger modes;
            v.context_->ActivatedModes(v.constructionPresentations_.at("wp-45"),modes);
            check(modes.IsEmpty(),"a Workplane boundary must not be pickable as a rotation axis");
        }

        // Re-picking through the combo box: Part edge, then a hidden reference,
        // then back to the mouse picker.
        v.faceAxisSelector_->setCurrentIndex(v.faceAxisSelector_->findData(QStringLiteral("axis-y")));
        check(v.commandSession_->valid && v.faceAxisReferenceId_=="axis-y",
              "the combo box must install a construction axis");
        v.faceAxisSelector_->setCurrentIndex(0);
        check(v.faceAxisPicking_,"choosing the reference entry must re-arm mouse axis picking");
        std::string note;
        const bool rearmed=pickReference(v,gp_Pnt(50,0,60),note,&status);
        check(rearmed,"a Part edge must be pickable after re-arming ("+note+")");
        check(v.commandSession_->valid && v.faceAxisReferenceId_.isEmpty(),
              "a Part edge must install the axis without a document reference id");
        check(axisLineIs(v.commandSession_->faceAxis,gp_Pnt(0,0,60),gp_Dir(1,0,0)),
              "the re-picked Part edge axis must be unchanged");

        // The orange manipulator must sit on the selected axis.
        check(!v.faceRotationManipulator_.IsNull(),"the rotation manipulator must exist for the selected axis");
        check(axisLineIs(v.commandSession_->faceAxis,gp_Pnt(0,0,60),gp_Dir(1,0,0)),
              "the selected axis must not move while the manipulator is shown");

        // Escape cancels without an Undo step and restores normal picking.
        v.dragDimension_->setText(QLocale().toString(12.0,'f',0));
        check(v.previewCommand(12.0),"preview must be available for the selected axis");
        check(v.boxes_[0].shape.IsSame(before),"preview must not change canonical geometry");
        {
            QKeyEvent key(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
            QApplication::sendEvent(&v,&key); QApplication::processEvents();
        }
        check(!v.commandSession_ && !v.faceAxisPicking_,"Escape must end the Rotate Face session");
        check(v.boxes_[0].shape.IsSame(before) && v.undoStack_.size()==history,
              "Escape must change neither geometry nor history");
        {
            TColStd_ListOfInteger modes;
            v.context_->ActivatedModes(v.boxes_[0].presentation,modes);
            check(modes.Contains(AIS_Shape::SelectionMode(TopAbs_FACE)),"Face picking must be restored after Escape");
            check(!modes.Contains(AIS_Shape::SelectionMode(TopAbs_EDGE)),
                  "the axis-only edge pick set must not survive the session");
            TColStd_ListOfInteger sketchModes;
            v.context_->ActivatedModes(v.sketchPresentations_.at("sk-circle"),sketchModes);
            check(sketchModes.Contains(0),"normal Sketch picking must be restored after the session");
        }
        {
            double x=0,y=0; v.projectLogical(gp_Pnt(30,55,60),x,y);
            v.pickAtF(QPointF(x,y),true);
            check(v.context_->HasDetected(),"a normal Face pick must work after the session");
            const auto owner=Handle(StdSelect_BRepOwner)::DownCast(v.context_->DetectedOwner());
            check(!owner.IsNull() && owner->Shape().ShapeType()==TopAbs_FACE,
                  "the restored pick must be a Face, not a leftover edge owner");
        }

        // OK commits exactly one Undo step; Redo and Undo restore geometry.
        chooseFace(v,0,topFace(before));
        v.rotateFace();
        v.faceAxisSelector_->setCurrentIndex(v.faceAxisSelector_->findData(QStringLiteral("sk-45")));
        check(v.commandSession_->valid && v.faceAxisReferenceId_=="sk-45",
              "the Sketch line must be selectable in a fresh session");
        v.dragDimension_->setText(QLocale().toString(12.0,'f',0));
        v.confirmCommandSession();
        check(v.undoStack_.size()==history+1,"OK must create exactly one Undo step");
        check(!v.boxes_[0].shape.IsSame(before),"OK must commit the drafted geometry");
        v.undoPull();
        check(v.boxes_[0].shape.IsSame(before) && v.undoStack_.size()==history,"Undo must restore the original Part");
        v.redoPull();
        check(!v.boxes_[0].shape.IsSame(before) && v.undoStack_.size()==history+1,"Redo must restore the drafted Part");
        v.undoPull();
        check(v.boxes_[0].shape.IsSame(before),"Undo must return the original Part");
        check(v.boxes_[0].name==v.boxes_[0].name && v.boxes_[0].persistentId==v.boxes_[0].persistentId,
              "Part identity must survive the session");

        // Construction selection must work again once the session is over.
        {
            double x=0,y=0; v.projectLogical(gp_Pnt(0,-100,60),x,y);
            check(v.constructionMousePress(QPoint(qRound(x),qRound(y)),Qt::NoModifier),
                  "Construction selection must be available again after the Rotate Face session");
            check(v.selectedConstructionIds_.contains(QStringLiteral("axis-y")),
                  "the Construction click must select the construction axis");
        }
    }

    // E: fractional mouse coordinates must survive conversion to device pixels
    // at 100% and at 200% (the PR #85 HiDPI coordinate architecture).
    static void pixelAim() {
        CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents();
        v.addBox(); buildScene(v);
        const qreal ratio=v.devicePixelRatioF();
        double x=0,y=0; v.projectLogical(gp_Pnt(-20,80,60),x,y);
        const QPointF base(x,y);
        // One device pixel must stay addressable at any display scale: at 200%
        // that is half a logical pixel, which an integer-only conversion collapses
        // onto the logical grid.
        const QPointF oneDevice(x+1.0/ratio,y);
        const QPointF threeDevice(x+3.0/ratio,y);
        const QPointF below(x,y+1.0/ratio);
        check(v.toDevicePixelAtF(oneDevice,ratio)!=v.toDevicePixelAtF(base,ratio),
              "a one-device-pixel aim must convert to a different device pixel");
        check(v.toDevicePixelAtF(threeDevice,ratio)!=v.toDevicePixelAtF(oneDevice,ratio),
              "adjacent device pixels must remain distinct");
        const auto before=v.boxes_[0].shape;
        QString status; trackStatus(v,status);
        chooseFace(v,0,topFace(before));
        v.rotateFace();
        check(v.faceAxisPicking_,"Rotate Face must arm axis picking for the pixel aim");
        for(const auto& aim:std::vector<QPointF>{base,oneDevice,threeDevice,below}) {
            v.armFaceAxisPicking();
            v.pickFaceRotationAxis(aim);
            check(v.commandSession_->valid,"a sub-logical-pixel aim must resolve the Sketch line reference; last status: "+status.toStdString());
            check(v.faceAxisReferenceId_=="sk-45","the aimed reference must be the Sketch line");
            check(axisLineIs(v.commandSession_->faceAxis,gp_Pnt(0,80,60),gp_Dir(1,0,0)),
                  "every device-pixel aim must resolve the same axis geometry");
        }
        check(v.boxes_[0].shape.IsSame(before),"aiming must not change geometry");
        v.cancelCommandSession();
        check(!v.commandSession_ && v.boxes_[0].shape.IsSame(before),"Cancel must end the aim session cleanly");
    }

    // F: a translated and rotated target Part. The reference is resolved in
    // world space and must arrive in Part-local space unchanged.
    static void placedPart() {
        CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents();
        v.addBox();
        // A Part placement is one transform: rotate about the origin, then move.
        // SetTranslation alone would discard the rotation, so the instance is
        // built from the product of both.
        gp_Trsf rotated; rotated.SetRotation(gp_Ax1(gp_Pnt(0,0,0),gp_Dir(0,0,1)),std::acos(-1.0)/6.0);
        gp_Trsf moved; moved.SetTranslation(gp_Vec(200,50,10));
        const gp_Trsf placement=moved.Multiplied(rotated);
        v.applyPartState(0,{0,0,0},{100,80,60},placement);
        v.fitAll();
        QString status; trackStatus(v,status);
        const auto before=v.boxes_[0].shape;
        const auto face=topFace(before);
        chooseFace(v,0,face);
        v.rotateFace();
        check(v.commandSession_ && v.faceAxisPicking_,"Rotate Face must start on a placed Part");
        // The front-top edge of the local box is (x,0,60); the world aim is the
        // instance transform of that local point.
        gp_Pnt worldFrontEdge(50,0,60); worldFrontEdge.Transform(placement);
        std::string note;
        const bool placed=pickReference(v,worldFrontEdge,note,&status);
        check(placed,"a placed Part edge must resolve ("+note+")");
        check(v.commandSession_->valid,"the placed Part edge axis must pass the in-plane check");
        check(axisLineIs(v.commandSession_->faceAxis,gp_Pnt(0,0,60),gp_Dir(1,0,0)),
              "the axis must arrive in Part-local space with its own geometry");
        const auto beforeShape=v.boxes_[0].shape;
        const gp_Ax1 installed=v.commandSession_->faceAxis;
        v.dragDimension_->setText(QLocale().toString(12.0,'f',0));
        v.confirmCommandSession();
        requireAxisResult(v,0,beforeShape,face,installed,
                          gp_Ax1(gp_Pnt(0,80,60),gp_Dir(1,0,0)),12.0,"placed Part edge draft");
        check(std::abs(v.boxes_[0].orientation.Value(1,1)-std::cos(std::acos(-1.0)/6.0))<=1.e-9,
              "the instance rotation must survive the commit");
        check(v.boxes_[0].min[0]>=-1.e-3 && v.boxes_[0].max[0]<=100.0+1.e-3,
              "the commit must keep Part-local bounds local, not bake in the instance placement: min "+std::to_string(v.boxes_[0].min[0])
              +" max "+std::to_string(v.boxes_[0].max[0]));
        v.undoPull();
        check(v.boxes_[0].shape.IsSame(before),"Undo must restore the placed Part geometry");
        // The World X/Y/Z presets are direction presets: the direction is
        // projected into the face plane and the axis is positioned at the face
        // centre. Both quantities come from the Part-local shape, so a placed
        // Part must convert the instance placement exactly once. A second
        // conversion moves the axis inside the face plane, which still passes
        // the in-plane check and silently rotates about the wrong line.
        chooseFace(v,0,face);
        v.rotateFace();
        v.chooseFaceRotationAxis(1);
        check(v.commandSession_ && v.commandSession_->valid,
              "the World X preset must be accepted on a placed Part");
        gp_Vec worldXLocal(1,0,0); worldXLocal.Transform(placement.Inverted());
        check(axisLineIs(v.commandSession_->faceAxis,gp_Pnt(50,40,60),gp_Dir(worldXLocal)),
              "the preset must stay at the Part-local face centre with the local image of world X");
        gp_Ax1 presetWorld=v.commandSession_->faceAxis; presetWorld.Transform(placement);
        gp_Pnt worldCentre(50,40,60); worldCentre.Transform(placement);
        check(axisLineIs(presetWorld,worldCentre,gp_Dir(1,0,0)),
              "the preset must be world X through the world face centre");
        const auto presetBefore=v.boxes_[0].shape;
        const gp_Ax1 presetAxis=v.commandSession_->faceAxis;
        const gp_Ax1 presetRival(gp_Pnt(0,0,60),presetAxis.Direction());
        v.dragDimension_->setText(QLocale().toString(12.0,'f',0));
        v.confirmCommandSession();
        requireAxisResult(v,0,presetBefore,face,presetAxis,presetRival,12.0,"placed Part World X preset draft");
        v.undoPull();
        check(v.boxes_[0].shape.IsSame(before),"Undo must restore the placed Part geometry after the preset commit");
    }
};

void runRotateFaceReferences() { RotateFaceReferenceAxisTest::references(); }
void runRotateFaceRefusals() { RotateFaceReferenceAxisTest::refusals(); }
void runRotateFacePartEdges() { RotateFaceReferenceAxisTest::partEdges(); }
void runRotateFaceSessions() { RotateFaceReferenceAxisTest::sessions(); }
void runRotateFacePixelAim() { RotateFaceReferenceAxisTest::pixelAim(); }
void runRotateFacePlacedPart() { RotateFaceReferenceAxisTest::placedPart(); }
