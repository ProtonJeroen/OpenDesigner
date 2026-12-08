#include "CadViewport.h"
#include "FaceTransformGeometry.h"
#include "MoveFaceGeometry.h"

#include <QComboBox>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QLocale>
#include <QSignalBlocker>
#include <AIS_Shape.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepGProp.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <Graphic3d_ZLayerId.hxx>
#include <StdSelect_BRepOwner.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Circ.hxx>
#include <gp_Vec.hxx>
#include <ElCLib.hxx>
#include <Quantity_Color.hxx>
#include <cmath>
#include <algorithm>
#include <variant>

namespace {
constexpr double facePi=3.14159265358979323846;
}
bool CadViewport::startRotateFace(size_t index,const TopoDS_Face& face) {
    if(!isPartVisible(index)) return false;
    gp_Pnt center; gp_Dir normal; QString error;
    if(!MoveFaceGeometry::reference(boxes_[index].shape,face,center,normal,error)) {
        emit statusMessage(tr("Rotate Face refused: select one supported planar face."));
        return false;
    }
    cancelCommandSession(); resetModelingTools();
    setSelectionMode(SelectionMode::Face);
    auto* session = beginCommandSession(CommandSession::Kind::RotateFace,{index},normal.Transformed(boxes_[index].orientation),
                        center.Transformed(boxes_[index].orientation));
    session->face=face;
    session->faceBefore=std::make_shared<CadPart>(boxes_[index]);
    session->blendSource=boxes_[index].blends;
    QString blendError;
    session->blendSupport=EdgeBlendFeatures::resolve(boxes_[index].shape,session->blendSource,blendError)
        &&EdgeBlendFeatures::selected(session->blendSource,face)<0;
    if(!session->blendSupport&&EdgeBlendFeatures::selected(session->blendSource,face)>=0) {
        keepBlends_->setEnabled(false);
        keepBlends_->setToolTip(tr("Direct Chamfer-face rotation edits its planar geometry and may cease to be equal-distance. Select a supporting face for Keep ON/OFF, or Edit Chamfer to change its distance."));
    }
    session->state=CommandSession::State::Selection;
    session->valid=false;
    commandButtons_->button(QDialogButtonBox::Ok)->setEnabled(false);
    dragDimension_->setText(QLocale().toString(0.0,'f',2));
    faceAxisPicking_=true;
    faceAxisReferenceId_.clear();
    faceAxisSelector_->setCurrentIndex(0);
    chooseFaceRotationAxis(0);
    updateFaceRotationManipulator();
    showCommandControls(previous_);
    emit statusMessage(tr("Rotate Face: choose a straight edge of the target face, a straight Sketch line or a construction axis, or pick a world reference axis, then enter degrees or drag the orange ring."));
    return true;
}

bool CadViewport::startAlignFace(size_t index,const TopoDS_Face& face) {
    if(!isPartVisible(index)) return false;
    gp_Pnt center; gp_Dir normal; QString error;
    if(!MoveFaceGeometry::reference(boxes_[index].shape,face,center,normal,error)) {
        emit statusMessage(tr("Align Face refused: select one supported planar target face."));
        return false;
    }
    cancelCommandSession(); resetModelingTools();
    setSelectionMode(SelectionMode::Face);
    auto* session = beginCommandSession(CommandSession::Kind::AlignFace,{index},normal.Transformed(boxes_[index].orientation),
                        center.Transformed(boxes_[index].orientation));
    session->face=face;
    session->faceBefore=std::make_shared<CadPart>(boxes_[index]);
    session->state=CommandSession::State::Selection;
    session->valid=false;
    session->coplanar=true;
    faceAlignSelector_->setCurrentIndex(0);
    commandButtons_->button(QDialogButtonBox::Ok)->setEnabled(false);
    alignFacePickingReference_=true;
    emit statusMessage(tr("Align Face: select a planar reference face. Target: %1; reference remains unchanged.").arg(boxes_[index].name));
    return true;
}

void CadViewport::rotateFace() {
    endSketchEditing();
    cancelCommandSession();
    const auto selection=selectionContext();
    if(selection.kind!=SelectionContext::Kind::Faces || selection.faces.size()!=1) {
        emit statusMessage(tr("Rotate Face: select one planar face first, then choose Rotate Face.")); return;
    }
    startRotateFace(selection.faces.front().partIndex,selection.faces.front().face);
}

void CadViewport::alignFace() {
    endSketchEditing();
    cancelCommandSession();
    const auto selection=selectionContext();
    if(selection.kind!=SelectionContext::Kind::Faces || selection.faces.size()!=1) {
        emit statusMessage(tr("Align Face: select one planar target face first, then choose Align Face.")); return;
    }
    startAlignFace(selection.faces.front().partIndex,selection.faces.front().face);
}

// B5 reference-axis selection. Two semantics share this session and must not
// be conflated:
//
//   * World X/Y/Z are direction presets. Their direction is projected onto the
//     face plane and the axis is positioned at the face centre. This is the
//     long-standing behaviour, kept unchanged for backward compatibility.
//   * An explicitly selected geometric reference - a straight edge of the target
//     face, a straight Sketch line, a Construction Line reference or a
//     construction axis - is used exactly as Construction::resolve returns it:
//     the axis keeps the reference's own position and direction. Nothing is
//     projected onto the face plane and nothing is relocated to the face centre.
//
// A resolved reference is a world-space axis, while CommandSession::faceAxis is
// Part-local because FaceTransformGeometry works on the immutable faceBefore
// shape; one inverse instance placement converts between the two.
//
// Because the axis is not relocated, a reference that is parallel to the face
// plane but offset from it, or that is not in the face plane at all, is refused
// here with the same tolerances FaceTransformGeometry::draft enforces (1.e-5
// position, 1.e-6 direction) so the user gets an actionable message instead of
// a preview that fails for an unexplained reason.
void CadViewport::configureFaceAxisPicking() {
    if(context_.IsNull()) return;
    // The axis pick owns the pick set. Sketch and Construction presentations are
    // already pick-active from the previous refreshSketchPicking() pass, so a
    // curved Sketch entity or a Workplane boundary would otherwise still answer
    // an axis pick. Every document presentation is deactivated first and only
    // the references that can define an axis are activated again.
    for(const auto& [id,presentation]:sketchPresentations_) context_->Deactivate(presentation);
    for(const auto& [id,presentation]:constructionPresentations_) context_->Deactivate(presentation);
    // Part edges: the target face boundary is the classic axis source.
    for(size_t i=0;i<boxes_.size();++i) if(boxes_[i].active && boxes_[i].visible) {
        context_->Deactivate(boxes_[i].presentation);
        context_->Activate(boxes_[i].presentation,AIS_Shape::SelectionMode(TopAbs_EDGE),Standard_False);
    }
    // Straight Sketch lines only. A circle, arc, ellipse or spline has no single
    // axis, so it is not offered for picking at all.
    for(const auto& entity:sketchEntities_) if(straightSketchAxisReference(entity) && sketchPresentations_.contains(entity.id))
        context_->Activate(sketchPresentations_.at(entity.id),Standard_False);
    // Construction axes only. Workplane presentations are deliberately excluded:
    // a Workplane boundary is a drafting aid, never a modelling reference, and
    // must not be pickable as a rotation axis.
    for(const auto& object:constructions_) if(object.kind==Construction::Kind::Axis && constructionShown(object) && object.selectable
                                               && constructionPresentations_.contains(object.id))
        context_->Activate(constructionPresentations_.at(object.id),Standard_False);
}

// Re-arms reference picking after any refusal, so an unusable reference never
// ends the command: the user picks another one in the same session.
void CadViewport::armFaceAxisPicking() {
    faceAxisPicking_=true;
    if(commandSession_) { commandSession_->valid=false; commandSession_->state=CommandSession::State::Selection; }
    commandButtons_->button(QDialogButtonBox::Ok)->setEnabled(false);
    configureFaceAxisPicking();
    populateFaceAxisChoices();
}

void CadViewport::populateFaceAxisChoices() {
    if(!faceAxisSelector_) return;
    const QSignalBlocker blocker(faceAxisSelector_);
    // Dynamic entries carry their document id; the four fixed presets do not.
    for(int index=faceAxisSelector_->count()-1;index>=0;--index) if(!faceAxisSelector_->itemData(index).isNull()) faceAxisSelector_->removeItem(index);
    for(const auto& entity:sketchEntities_) if(straightSketchAxisReference(entity))
        faceAxisSelector_->addItem(tr("Sketch: %1").arg(entity.name),entity.id);
    for(const auto& object:constructions_) if(object.kind==Construction::Kind::Axis && constructionShown(object) && object.selectable)
        faceAxisSelector_->addItem(tr("Axis: %1").arg(object.name),object.id);
}

bool CadViewport::straightSketchAxisReference(const Sketch::Entity& entity) const {
    // sketchPickable keeps the existing visibility, selectability and active-
    // workplane rules; the geometry test adds the straight-only requirement.
    return sketchPickable(entity)
        && (std::holds_alternative<Sketch::Segment>(entity.geometry)
            || std::holds_alternative<Sketch::InfiniteLine>(entity.geometry));
}

// Overlap policy, documented in docs/ROTATE_FACE.md: every candidate under the
// cursor is enumerated and the winner is decided by a fixed order instead of
// OCCT's internal presentation order.
//   1. category: 0 a straight edge bordering the target face,
//                1 a construction axis, 2 a straight Sketch line;
//   2. inside a category, the candidate whose displayed geometry is nearest
//      the cursor in screen space, so the reference the user actually sees
//      wins (this is what separates two Part edges that overlap on screen);
//   3. remaining ties in document order: Construction::Object order for
//      construction references, Sketch::Entity order for Sketch references and
//      edge order for Part edges.
// Anything else ranks -1 and is refused. The combo box dynamic entries remain
// the escape hatch when a reference is hidden behind another one.
std::pair<int,int> CadViewport::faceAxisCandidateRank(const Handle(SelectMgr_EntityOwner)& owner) const {
    if(owner.IsNull() || !commandSession_) return {-1,0};
    // Presentation identity is tested before the shape type: a construction
    // axis and a Sketch line are both AIS_Shape compounds whose owners carry
    // their sub-shape, so an edge owner alone never says which document
    // reference it belongs to.
    for(size_t i=0;i<constructions_.size();++i) {
        const auto& object=constructions_[i];
        if(!constructionPresentations_.contains(object.id) || constructionPresentations_.at(object.id)!=owner->Selectable()) continue;
        if(object.kind!=Construction::Kind::Axis || !constructionShown(object) || !object.selectable) continue;
        return {1,static_cast<int>(i)};
    }
    for(size_t i=0;i<sketchEntities_.size();++i) {
        const auto& entity=sketchEntities_[i];
        if(!sketchPresentations_.contains(entity.id) || sketchPresentations_.at(entity.id)!=owner->Selectable()) continue;
        if(!straightSketchAxisReference(entity)) continue;
        return {2,static_cast<int>(i)};
    }
    const auto brep=Handle(StdSelect_BRepOwner)::DownCast(owner);
    if(!brep.IsNull() && !brep->Shape().IsNull() && brep->Shape().ShapeType()==TopAbs_EDGE) {
        const auto edge=TopoDS::Edge(brep->Shape());
        int index=0;
        for(TopExp_Explorer it(commandSession_->face,TopAbs_EDGE);it.More();it.Next(), ++index) if(it.Current().IsSame(edge)) {
            const BRepAdaptor_Curve curve(edge);
            if(curve.GetType()!=GeomAbs_Line) return {-1,0};
            return {0,index};
        }
    }
    return {-1,0};
}

// Screen distance from the cursor to a candidate's displayed geometry, used
// only to break ties inside a category. The shape's bounding box corners and,
// for an edge, its mid-parameter point are sampled, so a long or infinite
// reference still measures near the cursor instead of near its far end.
double CadViewport::faceAxisAimDistance(const Handle(SelectMgr_EntityOwner)& owner, const QPointF& point) const {
    if(owner.IsNull()) return 1.e300;
    TopoDS_Shape shape;
    if(const auto brep=Handle(StdSelect_BRepOwner)::DownCast(owner); !brep.IsNull()) shape=brep->Shape();
    else if(const auto displayed=Handle(AIS_Shape)::DownCast(owner->Selectable()); !displayed.IsNull()) shape=displayed->Shape();
    if(shape.IsNull()) return 1.e300;
    std::vector<gp_Pnt> samples;
    Bnd_Box bounds; BRepBndLib::Add(shape,bounds);
    if(!bounds.IsVoid()) {
        double x1=0,y1=0,z1=0,x2=0,y2=0,z2=0; bounds.Get(x1,y1,z1,x2,y2,z2);
        samples.push_back(gp_Pnt(x1,y1,z1));
        samples.push_back(gp_Pnt(x2,y2,z2));
        samples.push_back(gp_Pnt((x1+x2)/2.0,(y1+y2)/2.0,(z1+z2)/2.0));
    }
    if(shape.ShapeType()==TopAbs_EDGE) {
        const BRepAdaptor_Curve curve(TopoDS::Edge(shape));
        samples.push_back(curve.Value((curve.FirstParameter()+curve.LastParameter())/2.0));
    }
    double best=1.e300;
    for(const auto& sample:samples) {
        double x=0,y=0; projectLogical(sample,x,y);
        best=std::min(best,std::hypot(x-point.x(),y-point.y()));
    }
    return best;
}

// Feedback for a candidate that cannot define an axis, kept as specific as the
// pre-B5 picker was so an invalid pick still explains itself.
QString CadViewport::faceAxisRefusal(const Handle(SelectMgr_EntityOwner)& owner) const {
    if(owner.IsNull() || !commandSession_) return {};
    // A Sketch or Construction presentation is a document reference, not a
    // Part edge: its own message route explains it, so no edge-specific text
    // is invented here.
    for(const auto& object:constructions_) if(constructionPresentations_.contains(object.id)
        && constructionPresentations_.at(object.id)==owner->Selectable()) return {};
    for(const auto& entity:sketchEntities_) if(sketchPresentations_.contains(entity.id)
        && sketchPresentations_.at(entity.id)==owner->Selectable()) return {};
    const auto brep=Handle(StdSelect_BRepOwner)::DownCast(owner);
    if(brep.IsNull() || brep->Shape().IsNull() || brep->Shape().ShapeType()!=TopAbs_EDGE) return {};
    const auto targetIndex=commandSession_->changes.front().partIndex;
    if(boxes_[targetIndex].presentation!=owner->Selectable()) return tr("Choose a straight edge on the target face.");
    const auto edge=TopoDS::Edge(brep->Shape());
    for(TopExp_Explorer it(commandSession_->face,TopAbs_EDGE);it.More();it.Next()) if(it.Current().IsSame(edge)) {
        const BRepAdaptor_Curve curve(edge);
        if(curve.GetType()!=GeomAbs_Line) return tr("Rotate Face currently requires a straight edge axis.");
        return {};
    }
    return tr("The rotation axis edge must border the selected face.");
}

// Installs an already Part-local axis into the session: apply the in-plane
// acceptance test, then make the preview live. Shared by the presets, the combo
// box ids and the mouse picker so no route can drift.
bool CadViewport::installFaceRotationAxis(const gp_Ax1& localAxis, QString& error) {
    if(!commandSession_ || commandSession_->kind!=CommandSession::Kind::RotateFace) return false;
    auto& session=*commandSession_;
    const auto& part=*session.faceBefore;
    gp_Pnt center; gp_Dir normal; QString referenceError;
    if(!MoveFaceGeometry::reference(part.shape,session.face,center,normal,referenceError)) { error=referenceError; return false; }
    const gp_Pln facePlane=BRepAdaptor_Surface(session.face).Plane();
    if(std::abs(facePlane.Distance(localAxis.Location()))>1.e-5 || std::abs(localAxis.Direction().Dot(normal))>1.e-6) {
        error=tr("Rotate Face refuses this reference: the rotation axis must be a straight line in the plane of the selected face. Offset and out-of-plane axes are not supported yet; choose another reference or Cancel.");
        return false;
    }
    session.faceAxis=localAxis;
    session.valid=true;
    session.state=CommandSession::State::Parameters;
    commandButtons_->button(QDialogButtonBox::Ok)->setEnabled(true);
    faceAxisPicking_=false;
    if(!context_.IsNull()) for(size_t i=0;i<boxes_.size();++i) if(boxes_[i].active && boxes_[i].visible) {
        context_->Deactivate(boxes_[i].presentation);
        context_->Activate(boxes_[i].presentation,AIS_Shape::SelectionMode(TopAbs_FACE),Standard_False);
    }
    updateFaceRotationManipulator();
    previewFaceTransform(session.value);
    return true;
}

// Converts a world-space reference axis into Part-local space and installs it.
// Geometric references (Part edges, Sketch lines, construction axes) resolve in
// world coordinates; the World X/Y/Z presets build an already local axis and
// call installFaceRotationAxis directly, so the placement is applied exactly
// once.
bool CadViewport::setFaceRotationAxis(const gp_Ax1& worldAxis, QString& error) {
    if(!commandSession_ || commandSession_->kind!=CommandSession::Kind::RotateFace) return false;
    gp_Ax1 local=worldAxis;
    local.Transform(commandSession_->faceBefore->orientation.Inverted());
    return installFaceRotationAxis(local,error);
}

void CadViewport::chooseFaceRotationAxis(int choice) {
    if(!commandSession_ || commandSession_->kind!=CommandSession::Kind::RotateFace) return;
    if(choice==0) {
        if(commandSession_->valid) previewFaceTransform(0.0);
        faceAxisReferenceId_.clear();
        armFaceAxisPicking();
        emit statusMessage(tr("Select a straight edge of the target face, a straight Sketch line or a construction axis to define the rotation axis."));
        return;
    }
    if(choice<1 || choice>3) return;
    faceAxisReferenceId_.clear();
    const auto& part=*commandSession_->faceBefore;
    gp_Pnt center; gp_Dir normal; QString error;
    if(!MoveFaceGeometry::reference(part.shape,commandSession_->face,center,normal,error)) {
        armFaceAxisPicking();
        emit statusMessage(tr("Rotate Face: the target face is no longer a supported planar face. Choose another reference or Cancel."));
        return;
    }
    const gp_Dir world(choice==1?1:0,choice==2?1:0,choice==3?1:0);
    gp_Vec projected(world);
    projected.Transform(part.orientation.Inverted());
    const double component=gp_Vec(normal).Dot(projected);
    projected-=gp_Vec(normal)*component;
    if(projected.Magnitude()<1.e-7) {
        armFaceAxisPicking();
        emit statusMessage(tr("That reference axis is normal to this face. Choose another axis."));
        return;
    }
    // The preset keeps its projected direction and face-centre position, both
    // already Part-local, so it installs without a second placement conversion.
    if(installFaceRotationAxis(gp_Ax1(center,gp_Dir(projected)),error)) return;
    armFaceAxisPicking();
    emit statusMessage(error);
}

void CadViewport::chooseFaceRotationAxisId(const QString& id) {
    if(!commandSession_ || commandSession_->kind!=CommandSession::Kind::RotateFace) return;
    std::optional<gp_Ax1> axis;
    QString label;
    QString error;
    Construction::Reference reference;
    try {
        for(const auto& entity:sketchEntities_) if(entity.id==id && straightSketchAxisReference(entity)) {
            const auto* workplane=constructionObject(entity.workplaneId);
            if(workplane && Construction::resolve(Sketch::shape(entity,workplane->frame),gp_Trsf(),Construction::ReferenceKind::Line,reference,error)) {
                axis=gp_Ax1(reference.frame.Location(),reference.frame.Direction());
                label=entity.name;
            }
            break;
        }
        if(!axis) if(const auto* object=constructionObject(id);object && object->kind==Construction::Kind::Axis && constructionShown(*object) && object->selectable) {
            axis=gp_Ax1(object->frame.Location(),object->frame.Direction());
            label=object->name;
        }
    } catch(const Standard_Failure& failure) { error=QString::fromUtf8(failure.GetMessageString()); axis.reset(); }
    if(axis && setFaceRotationAxis(*axis,error)) {
        faceAxisReferenceId_=id;
        syncFaceAxisChoice(id);
        emit statusMessage(tr("Rotate Face axis: %1. Enter degrees or drag the orange ring.").arg(label));
        return;
    }
    // A refused reference must not end the command: the user picks again.
    faceAxisReferenceId_.clear();
    armFaceAxisPicking();
    emit statusMessage(error.isEmpty()? tr("Rotate Face: choose a straight Sketch line, a construction axis or a straight edge of the target face.") : error);
}

void CadViewport::syncFaceAxisChoice(const QString& id) {
    if(!faceAxisSelector_) return;
    const QSignalBlocker blocker(faceAxisSelector_);
    const int index=faceAxisSelector_->findData(id);
    faceAxisSelector_->setCurrentIndex(index<0?0:index);
}

bool CadViewport::chooseFaceRotationAxisOwner(const Handle(SelectMgr_EntityOwner)& owner) {
    if(!commandSession_ || commandSession_->kind!=CommandSession::Kind::RotateFace || owner.IsNull()) return false;
    // A picked presentation is mapped back to its document id and resolved
    // through the same path as the combo box, so a pick and an explicit choice
    // can never disagree.
    for(const auto& entity:sketchEntities_) if(sketchPresentations_.contains(entity.id) && sketchPresentations_.at(entity.id)==owner->Selectable() && straightSketchAxisReference(entity)) {
        chooseFaceRotationAxisId(entity.id);
        return faceAxisReferenceId_==entity.id;
    }
    for(const auto& object:constructions_) if(constructionPresentations_.contains(object.id) && constructionPresentations_.at(object.id)==owner->Selectable()
        && object.kind==Construction::Kind::Axis && constructionShown(object) && object.selectable) {
        chooseFaceRotationAxisId(object.id);
        return faceAxisReferenceId_==object.id;
    }
    const auto brep=Handle(StdSelect_BRepOwner)::DownCast(owner);
    if(!brep.IsNull() && !brep->Shape().IsNull() && brep->Shape().ShapeType()==TopAbs_EDGE) {
        const auto edge=TopoDS::Edge(brep->Shape());
        const auto targetIndex=commandSession_->changes.front().partIndex;
        if(boxes_[targetIndex].presentation!=owner->Selectable()) { emit statusMessage(tr("Choose a straight edge on the target face.")); return false; }
        bool belongs=false;
        for(TopExp_Explorer it(commandSession_->face,TopAbs_EDGE);it.More();it.Next()) if(it.Current().IsSame(edge)) { belongs=true; break; }
        if(!belongs) { emit statusMessage(tr("The rotation axis edge must border the selected face.")); return false; }
        const BRepAdaptor_Curve curve(edge);
        if(curve.GetType()!=GeomAbs_Line) { emit statusMessage(tr("Rotate Face currently requires a straight edge axis.")); return false; }
        Construction::Reference reference; QString error;
        // Part edges resolve through the shared reference layer: canonical
        // Part-local topology plus exactly one instance placement, as in the
        // Revolve picker. The axis is the edge's supporting line.
        if(!Construction::resolve(edge,boxes_[targetIndex].orientation,Construction::ReferenceKind::Line,reference,error)) {
            emit statusMessage(error.isEmpty()? tr("Rotate Face currently requires a straight edge axis.") : error); return false;
        }
        QString axisError;
        if(!setFaceRotationAxis(gp_Ax1(reference.frame.Location(),reference.frame.Direction()),axisError)) { emit statusMessage(axisError); return false; }
        faceAxisReferenceId_.clear();
        syncFaceAxisChoice(QString());
        return true;
    }
    emit statusMessage(tr("Rotate Face: that reference cannot define a rotation axis. Choose a straight edge of the target face, a construction axis or a straight Sketch line."));
    return false;
}

bool CadViewport::pickFaceRotationAxis(const QPointF& point) {
    if(!faceAxisPicking_ || !commandSession_ || commandSession_->kind!=CommandSession::Kind::RotateFace || context_.IsNull()) return false;
    configureFaceAxisPicking();
    // Qt's fractional position is kept so the aim lands on the exact device
    // pixel the cursor occupies at any display scale.
    pickAtF(point,true);
    if(!context_->HasDetected()) {
        emit statusMessage(tr("Rotate Face: no reference under the cursor. Choose a straight edge of the target face, a construction axis or a straight Sketch line."));
        return true;
    }
    // Enumerate the detected set so the winner never depends on OCCT's
    // presentation order, then put the pre-pick selection back so a Rotate
    // Face pick cannot leave a stray Sketch or Construction highlight behind.
    std::vector<Handle(SelectMgr_EntityOwner)> previous;
    for(context_->InitSelected();context_->MoreSelected();context_->NextSelected()) previous.push_back(context_->SelectedOwner());
    context_->SelectDetected(AIS_SelectionScheme_Replace);
    QString refusal;
    struct Candidate { int rank; double distance; int order; Handle(SelectMgr_EntityOwner) owner; };
    std::vector<Candidate> candidates;
    for(context_->InitSelected();context_->MoreSelected();context_->NextSelected()) {
        const auto owner=context_->SelectedOwner();
        const auto ranked=faceAxisCandidateRank(owner);
        if(ranked.first>=0) candidates.push_back({ranked.first,faceAxisAimDistance(owner,point),ranked.second,owner});
        else if(refusal.isEmpty()) refusal=faceAxisRefusal(owner);
    }
    std::sort(candidates.begin(),candidates.end(),[](const Candidate& a,const Candidate& b) {
        if(a.rank!=b.rank) return a.rank<b.rank;
        if(std::abs(a.distance-b.distance)>0.5) return a.distance<b.distance;
        return a.order<b.order;
    });
    const Handle(SelectMgr_EntityOwner) winner=candidates.empty()? Handle(SelectMgr_EntityOwner)():candidates.front().owner;
    context_->ClearSelected(Standard_False);
    for(const auto& owner:previous) if(!owner.IsNull() && context_->IsDisplayed(Handle(AIS_InteractiveObject)::DownCast(owner->Selectable())))
        context_->AddOrRemoveSelected(owner,Standard_False);
    if(!winner.IsNull()) return chooseFaceRotationAxisOwner(winner);
    emit statusMessage(refusal.isEmpty()? tr("Rotate Face: that reference cannot define a rotation axis. Choose a straight edge of the target face, a construction axis or a straight Sketch line.") : refusal);
    return true;
}

bool CadViewport::pickAlignReference(const QPoint& point) {
    auto* session = activeSession("pickAlignReference");
    if(!session || !alignFacePickingReference_ || context_.IsNull()) return false;
    for(size_t i=0;i<boxes_.size();++i) if(boxes_[i].active && boxes_[i].visible) {
        context_->Deactivate(boxes_[i].presentation);
        context_->Activate(boxes_[i].presentation,AIS_Shape::SelectionMode(TopAbs_FACE),Standard_False);
    }
    pickAt(point,true);
    if(!context_->HasDetected()) return true;
    const auto owner=Handle(StdSelect_BRepOwner)::DownCast(context_->DetectedOwner());
    const auto object=context_->DetectedInteractive();
    if(owner.IsNull() || owner->Shape().IsNull() || owner->Shape().ShapeType()!=TopAbs_FACE) {
        emit statusMessage(tr("Align Face reference must be a planar face.")); return true;
    }
    size_t referenceIndex=boxes_.size();
    for(size_t i=0;i<boxes_.size();++i) if(boxes_[i].presentation==object) referenceIndex=i;
    if(referenceIndex==boxes_.size() || !isPartVisible(referenceIndex)) return true;
    const auto referenceFace=TopoDS::Face(owner->Shape());
    if(BRepAdaptor_Surface(referenceFace).GetType()!=GeomAbs_Plane) {
        emit statusMessage(tr("Align Face supports planar reference faces only.")); return true;
    }
    const auto& targetPart=*session->faceBefore;
    gp_Pln worldPlane=BRepAdaptor_Surface(referenceFace).Plane();
    worldPlane.Transform(boxes_[referenceIndex].orientation);
    worldPlane.Transform(targetPart.orientation.Inverted());
    session->referencePlane=worldPlane;
    session->referencePart=referenceIndex;
    session->referenceFace=referenceFace;
    session->hasReference=true;
    faceAlignReferenceLabel_->setText(tr("Reference: %1 — planar Face").arg(boxes_[referenceIndex].name));
    session->coplanar=faceAlignSelector_->currentIndex()==0;
    alignFacePickingReference_=false;
    commandButtons_->button(QDialogButtonBox::Ok)->setEnabled(true);
    const bool valid=previewFaceTransform(0.0);
    alignFacePickingReference_=!valid;
    session = activeSession("pickAlignReference");
    if(!session) return false;
    if(!valid) session->state=CommandSession::State::Selection;
    emit statusMessage(valid
        ? tr("Align Face preview ready. Target: %1; Reference: %2.").arg(boxes_[session->changes.front().partIndex].name,boxes_[referenceIndex].name)
        : tr("Align Face could not make a valid preview; choose another reference or Cancel."));
    return true;
}

bool CadViewport::previewFaceTransform(double value) {
    if(!commandSession_ || (commandSession_->kind!=CommandSession::Kind::RotateFace
                            && commandSession_->kind!=CommandSession::Kind::AlignFace)) return false;
    auto& session=*commandSession_;
    session.value=value;
    session.geometryError.clear();
    if(session.kind==CommandSession::Kind::RotateFace && faceAxisPicking_) {
        emit statusMessage(tr("Choose a valid rotation axis before previewing.")); return false;
    }
    if(session.kind==CommandSession::Kind::AlignFace && !session.hasReference) {
        emit statusMessage(tr("Select a planar reference face before previewing.")); return false;
    }
    const auto& before=*session.faceBefore;
    QString error;
    TopoDS_Shape candidate;
    EdgeBlendFeatures::State candidateBlends;
    if(session.kind==CommandSession::Kind::RotateFace&&session.blendSupport) {
        if(std::abs(value)<1.e-8) {candidate=before.shape;candidateBlends=before.blends;}
        else EdgeBlendFeatures::rotate(before.shape,session.blendSource,session.face,session.faceAxis,value,
            keepBlends_->isChecked(),candidateBlends,candidate,error);
    }
    else if(session.kind==CommandSession::Kind::RotateFace)
        candidate=FaceTransformGeometry::rotate(before.shape,session.face,session.faceAxis,value,error);
    else candidate=FaceTransformGeometry::align(before.shape,session.face,session.referencePlane,session.coplanar,error);
    bool valid=!candidate.IsNull();
    if(session.kind==CommandSession::Kind::RotateFace) session.changed=valid && std::abs(value)>1.e-8;
    else {
        BRepAdaptor_Surface targetSurface(session.face);
        const auto targetPlane=targetSurface.Plane();
        const auto targetNormal=targetPlane.Axis().Direction();
        const auto referenceNormal=session.referencePlane.Axis().Direction();
        const double angle=std::acos(std::clamp(std::abs(targetNormal.Dot(referenceNormal)),0.0,1.0));
        const double gap=session.referencePlane.Distance(targetPlane.Location());
        session.changed=valid && (angle>1.e-7 || (session.coplanar && gap>1.e-6));
    }
    auto& change=session.changes.front();
    change.faceChange.reset();
    session.candidate=candidate;
    session.valid=valid;
    commandButtons_->button(QDialogButtonBox::Ok)->setEnabled(valid);
    if(valid && session.changed) {
        CadPart after=before;
        after.shape=candidate;
        after.blends=session.blendSupport?candidateBlends:EdgeBlendFeatures::State{};
        after.geometryKind=CadPart::GeometryKind::GeneralBRep;
        after.cylinderPrimitive=after.spherePrimitive=after.conePrimitive=false;
        Bnd_Box bounds;
        BRepBndLib::AddOptimal(candidate,bounds,false,false);
        bounds.Get(after.min[0],after.min[1],after.min[2],after.max[0],after.max[1],after.max[2]);
        after.baseMin=after.min; after.baseMax=after.max;
        change.afterMin=after.min; change.afterMax=after.max;
        change.faceChange=std::make_shared<FaceChange>(FaceChange{before,after});
    } else if(valid) session.candidate=before.shape;
    valid=presentFacePreview(before,session.changed,error);
    session.state=valid?CommandSession::State::Preview:CommandSession::State::Parameters;
    if(!valid) reportGeometryFailure(session.kind==CommandSession::Kind::RotateFace?tr("Rotate Face"):tr("Align Face"),error,false);
    redrawFacePreview();
    return valid;
}

void CadViewport::updateFaceRotationManipulator() {
    if(!commandSession_ || commandSession_->kind!=CommandSession::Kind::RotateFace || context_.IsNull()) return;
    if(!faceRotationManipulator_.IsNull()) { context_->Remove(faceRotationManipulator_,Standard_False); faceRotationManipulator_.Nullify(); }
    if(!commandSession_->valid) return;
    const auto& part=*commandSession_->faceBefore;
    const gp_Pnt center=commandSession_->faceAxis.Location().Transformed(part.orientation);
    faceRotationPivotWorld_=center;
    faceRotationAxisWorld_=commandSession_->faceAxis.Direction().Transformed(part.orientation);
    faceRotationRadius_=std::max(18.0,0.38*std::min({part.max[0]-part.min[0],part.max[1]-part.min[1],part.max[2]-part.min[2]}));
    gp_Dir x(1,0,0);
    if(std::abs(gp_Vec(x).Dot(gp_Vec(faceRotationAxisWorld_)))>0.9) x=gp_Dir(0,1,0);
    const gp_Circ circle(gp_Ax2(center,faceRotationAxisWorld_,x),faceRotationRadius_);
    BRepBuilderAPI_MakeEdge edge(circle);
    faceRotationManipulator_=new AIS_Shape(edge.Edge());
    faceRotationManipulator_->SetColor(Quantity_NOC_ORANGE);
    faceRotationManipulator_->SetWidth(3.0);
    context_->Display(faceRotationManipulator_,Standard_False);
    context_->Deactivate(faceRotationManipulator_);
    context_->SetZLayer(faceRotationManipulator_,Graphic3d_ZLayerId_Topmost);
    view_->Redraw();
}

double CadViewport::faceRotationCursorAngle(const QPoint& point) const {
    gp_Dir x(1,0,0);
    if(std::abs(gp_Vec(x).Dot(gp_Vec(faceRotationAxisWorld_)))>0.9) x=gp_Dir(0,1,0);
    const gp_Circ circle(gp_Ax2(faceRotationPivotWorld_,faceRotationAxisWorld_,x),faceRotationRadius_);
    double best=1.e100,angle=0;
    for(int i=0;i<360;++i) {
        const double a=i*2.0*facePi/360.0;
        const auto p=ElCLib::Value(a,circle);
        double sx = 0, sy = 0; projectLogical(p, sx, sy);
        const double d=std::hypot(point.x()-sx,point.y()-sy);
        if(d<best) { best=d; angle=a; }
    }
    return angle;
}

bool CadViewport::beginFaceRotationDrag(const QPoint& point) {
    if(!commandSession_ || commandSession_->kind!=CommandSession::Kind::RotateFace
       || !commandSession_->valid || faceRotationManipulator_.IsNull() || view_.IsNull()) return false;
    gp_Dir x(1,0,0);
    if(std::abs(gp_Vec(x).Dot(gp_Vec(faceRotationAxisWorld_)))>0.9) x=gp_Dir(0,1,0);
    const gp_Circ circle(gp_Ax2(faceRotationPivotWorld_,faceRotationAxisWorld_,x),faceRotationRadius_);
    double best=15.0;
    for(int i=0;i<=128;++i) {
        const auto p=ElCLib::Value(i*2.0*facePi/128.0,circle);
        double sx = 0, sy = 0; projectLogical(p, sx, sy);
        best=std::min(best,std::hypot(point.x()-sx,point.y()-sy));
    }
    if(best>15.0) return false;
    faceRotationPreviousAngle_=faceRotationCursorAngle(point);
    faceRotationAccumulatedAngle_=commandSession_->value*facePi/180.0;
    draggingFaceRotation_=true;
    return true;
}
