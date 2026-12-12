// tests/SourceIndependenceTest.cpp
//
// v0.5.7 source-independence regression matrix.
//
// OpenDesigner is a history-independent direct-modeling CAD application: two
// Parts whose current B-Reps are geometrically equivalent must support the
// same direct-modeling operations with the same certified outcome, no matter
// how the geometry was produced (primitive command, profile extrusion, blend
// recipe, revolution, Boolean, Save/Open, duplication, placement).
//
// This file is test and documentation work only. It never changes a production
// geometry algorithm, never relaxes a tolerance, never heals, suppresses or
// broadens an exception. Every cell pins one verdict up front and certifies it:
//   accept - the operation commits exactly one Undo step, the result is one
//            valid closed solid inside the 1e-6 ceiling, the analytic volume
//            delta matches the expected value, identity and placement survive,
//            and Undo/Redo restore the exact certified states; or
//   refuse - nothing at all changes: Part count, history stacks, the byte-identical
//            shape stamp, identity, and a specific reason is reported.
// Cross-route comparison is on certified geometry (validity, material
// equivalence, analytic volume, occupancy grid), never on OCCT topology counts.

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <string>
#include <memory>
#include <vector>

#include <QApplication>
#include <QAction>
#include <QMenu>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonObject>
#include <QLineEdit>
#include <QList>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPoint>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>

#include <Bnd_Box.hxx>
#include <BRepBndLib.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepTools.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepFilletAPI_MakeFillet.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCone.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <GeomAbs_SurfaceType.hxx>
#include <Quantity_Color.hxx>
#include <Standard_Failure.hxx>
#include <Standard_Version.hxx>
#include <StdSelect_BRepOwner.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Ax1.hxx>
#include <gp_Ax2.hxx>
#include <gp_Ax3.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "CadViewport.h"
#include "MainWindow.h"
#include "NativeDocument.h"
#include "BRepCertification.h"
#include "BRepMeasurement.h"
#include "BRepReconstruction.h"
#include "BooleanGeometry.h"
#include "EdgeBlendFeatures.h"
#include "EllipticalExtrusionFixture.h"
#include "ObroundExtrusionFixture.h"
#include "SplineExtrusionFixture.h"

namespace {

int failures=0;
int checks=0;

void report(bool ok,const QString& what,int line) {
    ++checks;
    if(!ok) { ++failures; std::cout<<"FAIL line "<<line<<": "<<what.toStdString()<<std::endl; }
}

#define SI_CHECK(cond, what) report((cond), (what), __LINE__)

// One machine-readable matrix line per cell, so the report can be tabulated
// without re-running anything.
void row(const QString& leg,const QString& cell,const QString& verdict,const QString& detail=QString()) {
    std::cout<<"MATRIX;"<<leg.toStdString()<<';'<<cell.toStdString()<<';'<<verdict.toStdString()<<';'
             <<detail.toStdString()<<std::endl;
}

QString lastReason(const QString& log) {
    const auto lines=log.split('\n');
    for(auto it=lines.rbegin();it!=lines.rend();++it) {
        if(it->startsWith("status: ")) return it->mid(8).trimmed();
        if(it->startsWith("error: ")) return it->mid(7).trimmed();
    }
    return {};
}

double volumeOf(const TopoDS_Shape& shape) {
    GProp_GProps properties; BRepGProp::VolumeProperties(shape,properties); return properties.Mass();
}

// Byte-exact persistence of the current B-Rep, used only to prove that a
// refusal or an Undo left the shape untouched. Never used to compare routes.
QString stampOf(const TopoDS_Shape& shape) {
    std::ostringstream stream; BRepTools::Write(shape,stream); return QString::fromStdString(stream.str());
}

bool validShape(const TopoDS_Shape& shape) {
    return !shape.IsNull() && BRepCheck_Analyzer(shape).IsValid();
}

// 343-point occupancy grid inside the shared bounds of both shapes.
int occupancyMismatches(const TopoDS_Shape& a,const TopoDS_Shape& b) {
    Bnd_Box bounds; BRepBndLib::AddOptimal(a,bounds,false,false);
    double x,y,z,X,Y,Z; bounds.Get(x,y,z,X,Y,Z);
    if(!(X>x&&Y>y&&Z>z)) return -1; // no finite shared interior to sample
    BRepClass3d_SolidClassifier ca(a),cb(b);
    int mismatch=0;
    for(int i=0;i<7;++i) for(int j=0;j<7;++j) for(int k=0;k<7;++k) {
        const gp_Pnt point(x+(X-x)*(i+.37)/7.,y+(Y-y)*(j+.41)/7.,z+(Z-z)*(k+.29)/7.);
        ca.Perform(point,1.e-7); cb.Perform(point,1.e-7);
        if(ca.State()!=cb.State()) ++mismatch;
    }
    return mismatch;
}

// Informational only: internal OCCT topology may legitimately differ per route.
int faceCount(const TopoDS_Shape& shape) {
    TopTools_IndexedMapOfShape map; TopExp::MapShapes(shape,TopAbs_FACE,map); return map.Extent();
}

TopoDS_Face findFace(const TopoDS_Shape& shape,const std::function<bool(const TopoDS_Face&)>& predicate) {
    for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
        const auto face=TopoDS::Face(it.Current());
        if(predicate(face)) return face;
    }
    return {};
}

// Planar face furthest along direction, in Part-local coordinates.
TopoDS_Face extremeFace(const TopoDS_Shape& shape,const gp_Dir& direction) {
    TopoDS_Face best; double bestValue=-1.e30;
    for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
        const auto face=TopoDS::Face(it.Current());
        if(BRepAdaptor_Surface(face).GetType()!=GeomAbs_Plane) continue;
        GProp_GProps properties; BRepGProp::SurfaceProperties(face,properties);
        const auto center=properties.CentreOfMass();
        const double value=center.X()*direction.X()+center.Y()*direction.Y()+center.Z()*direction.Z();
        if(value>bestValue) { bestValue=value; best=face; }
    }
    return best;
}

TopoDS_Face faceOfType(const TopoDS_Shape& shape,GeomAbs_SurfaceType type) {
    return findFace(shape,[type](const TopoDS_Face& face) { return BRepAdaptor_Surface(face).GetType()==type; });
}

TopoDS_Face cylindricalFaceAtRadius(const TopoDS_Shape& shape,double radius) {
    return findFace(shape,[radius](const TopoDS_Face& face) {
        const BRepAdaptor_Surface surface(face);
        return surface.GetType()==GeomAbs_Cylinder && std::abs(surface.Cylinder().Radius()-radius)<1.e-9;
    });
}

TopoDS_Edge firstVerticalEdgeOf(const TopoDS_Shape& shape,const gp_Pnt& corner) {
    for(TopExp_Explorer it(shape,TopAbs_EDGE);it.More();it.Next()) {
        const auto edge=TopoDS::Edge(it.Current());
        const BRepAdaptor_Curve curve(edge);
        if(curve.GetType()!=GeomAbs_Line) continue;
        const auto first=curve.Value(curve.FirstParameter());
        const auto second=curve.Value(curve.LastParameter());
        const auto near=[&](const gp_Pnt& point) {
            return std::abs(point.X()-corner.X())<1.e-9 && std::abs(point.Y()-corner.Y())<1.e-9;
        };
        const auto vertical=std::abs(first.X()-second.X())<1.e-9 && std::abs(first.Y()-second.Y())<1.e-9
                            && std::abs(first.Z()-second.Z())>1.e-9;
        if(vertical&&(near(first)||near(second))) return edge;
    }
    return {};
}

// Circular edge of a cylinder at the given radius and height.
TopoDS_Edge circularEdgeAt(const TopoDS_Shape& shape,double radius,double height) {
    for(TopExp_Explorer it(shape,TopAbs_EDGE);it.More();it.Next()) {
        const auto edge=TopoDS::Edge(it.Current());
        const BRepAdaptor_Curve curve(edge);
        if(curve.GetType()!=GeomAbs_Circle) continue;
        const auto circle=curve.Circle();
        if(std::abs(circle.Radius()-radius)<1.e-9&&std::abs(circle.Location().Z()-height)<1.e-9) return edge;
    }
    return {};
}

struct Identity {
    QString id,name;
    QColor color;
    bool visible=false, active=false;
    gp_Trsf orientation;
};

bool sameIdentity(const Identity& a,const Identity& b) {
    if(a.id!=b.id||a.name!=b.name||a.color!=b.color||a.visible!=b.visible||a.active!=b.active) return false;
    for(int r=1;r<=3;++r) for(int c=1;c<=4;++c)
        if(std::abs(a.orientation.Value(r,c)-b.orientation.Value(r,c))>1.e-12) return false;
    return true;
}

// Records every refusal reason a command emits while a cell runs.
struct Capture : QObject {
    QString log;
    explicit Capture(CadViewport& viewport) {
        QObject::connect(&viewport,&CadViewport::statusMessage,this,[this](const QString& message) {
            log+="status: "+message+"\n";
        });
        QObject::connect(&viewport,&CadViewport::geometryOperationFailed,this,[this](const QString& operation,const QString& reason) {
            log+="error: "+operation+": "+reason+"\n";
        });
    }
};

void finishLeg(const QString& leg) {
    std::cout<<"LEG;"<<leg.toStdString()<<";checks="<<checks<<" failures="<<failures<<std::endl;
    if(failures>0) throw std::runtime_error(leg.toStdString()+": "+std::to_string(failures)+" assertion(s) failed");
}

} // namespace

struct SourceIndependenceTest {
    struct Before {
        QString stamp;
        double volume=0;
        std::size_t undo=0, redo=0, parts=0, active=0;
        Identity identity;
    };

    // ---- friend-only plumbing -------------------------------------------------
    static QPoint project(CadViewport& v,const gp_Pnt& point) {
        double x,y; v.projectLogical(point,x,y); return QPoint(qRound(x),qRound(y));
    }
    static void chooseFace(CadViewport& v,std::size_t index,const TopoDS_Face& face) {
        // A missing fixture Face must abort the leg with a clear message rather than
        // reach the viewport with a null Face: production selection never hands one over.
        if(face.IsNull()) throw std::runtime_error(
            "fixture error: the requested Face type is absent from the Part, so this cell cannot run");
        v.selectParts({});
        Handle(StdSelect_BRepOwner) owner=new StdSelect_BRepOwner(face,v.boxes_[index].presentation,5,Standard_True);
        v.context_->AddOrRemoveSelected(owner,Standard_False);
    }
    static Identity identityOf(CadViewport& v,std::size_t index) {
        Identity identity;
        if(index>=v.boxes_.size()) return identity;
        const auto& part=v.boxes_[index];
        identity.id=part.persistentId; identity.name=part.name; identity.color=part.color;
        identity.visible=part.visible; identity.active=v.activePartId()==part.persistentId;
        identity.orientation=part.orientation;
        return identity;
    }
    static Before beforeOf(CadViewport& v,std::size_t index) {
        Before before;
        before.undo=v.undoStack_.size(); before.redo=v.redoStack_.size(); before.parts=v.boxes_.size();
        before.active=activeCount(v);
        if(index>=v.boxes_.size()) return before;
        before.stamp=stampOf(v.boxes_[index].shape);
        before.volume=volumeOf(v.boxes_[index].shape);
        before.identity=identityOf(v,index);
        return before;
    }
    static void importShape(CadViewport& v,const TopoDS_Shape& shape,const QString& id,const QString& name,
                            const QJsonObject& recipe=QJsonObject(),const gp_Trsf& transform=gp_Trsf()) {
        NativePartState part; part.id=id; part.name=name; part.shape=shape;
        part.edgeBlendRecipe=recipe; part.transform=transform;
        NativeDocumentSnapshot snapshot; snapshot.parts={part}; QString error;
        SI_CHECK(v.importDocumentSnapshot(snapshot,error),"import route failed ("+error+")");
        v.fitAll(); QApplication::processEvents();
    }
    // Production OK path for a numeric session: the dimension editor carries the
    // value and Enter submits it. An empty editor invalidates the session instead
    // of committing, so every accept cell must supply the text.
    static void commitValue(CadViewport& v,double value) {
        // Pressing OK is a no-op once the command has already refused: the guard keeps
        // the refusal cells on the same user path (preview, then OK) as the accept cells.
        if(!v.commandSession_) return;
        const QString text=QLocale().toString(value,'f',2);
        v.dragDimension_->setText(text);
        SI_CHECK(v.dragDimension_->hasAcceptableInput(),"commit text \""+text+"\" is acceptable input");
        QMetaObject::invokeMethod(v.dragDimension_,"returnPressed",Qt::DirectConnection);
    }
    // A Pull session takes the absolute dimension the arrow started from
    // (diameter or height); the applied delta is derived from it.
    static void commitPullDimension(CadViewport& v,double dimension) {
        const QString text=QLocale().toString(dimension,'f',2);
        v.dragDimension_->setText(text);
        SI_CHECK(v.dragDimension_->hasAcceptableInput(),"pull dimension text \""+text+"\" is acceptable input");
        QMetaObject::invokeMethod(v.dragDimension_,"returnPressed",Qt::DirectConnection);
    }
    // Delete Face commits from its own preview: OK applies when the preview
    // changed the solid, and the numeric editor is hidden for this command.
    static void commitDelete(CadViewport& v) {
        if(v.commandSession_ && v.commandSession_->changed) v.confirmCommandSession();
    }
    // A refused preview must name the session's own geometry error, so the
    // matrix row records why the operation stopped rather than only that it did.
    static void previewOk(CadViewport& v,double value,const QString& context) {
        const bool ok=v.previewCommand(value);
        QString detail="session=";
        if(v.commandSession_) detail+=QString("valid=%1 error=%2").arg(v.commandSession_->valid?'1':'0')
                                      .arg(v.commandSession_->geometryError.isEmpty()?"-":v.commandSession_->geometryError);
        else detail+="closed";
        SI_CHECK(ok,context+" ("+detail+")");
    }
    // Production Pull entry point: the context menu action offered for the
    // selected face. A missing or disabled action means the route has no Pull
    // command at all, which is itself a matrix result.
    static bool startPull(CadViewport& v,const QPoint& anchor=QPoint(400,300)) {
        std::unique_ptr<QMenu> menu(v.createSelectionMenu(anchor));
        auto* resize=menu->findChild<QAction*>("context.resize");
        if(!resize||!resize->isEnabled()) return false;
        resize->trigger();
        return v.pullMode_;
    }
    static std::size_t browserRows(MainWindow& window) { return window.root_?window.root_->childCount():-1; }
    static QString staleSelectionKind(CadViewport& v) {
        return v.selectionContext().kind==CadViewport::SelectionContext::Kind::None
               ?QString("None"):QString("NotNone");
    }

    // ---- certified outcome assertions ---------------------------------------
    static void checkCommit(CadViewport& v,std::size_t index,const Before& before,Capture& capture,
                            const QString& leg,const QString& cell,double expectedDelta,
                            double tolerance,bool created,const QString& resultStamp,double resultVolume) {
        const QString tag=leg+" / "+cell;
        SI_CHECK(index<v.boxes_.size(),tag+": the Part is present after the commit");
        if(index>=v.boxes_.size()) return;
        SI_CHECK(validShape(v.boxes_[index].shape),tag+": result passes BRepCheck_Analyzer");
        double volume=0;
        SI_CHECK(BRepCertification::singleSolid(v.boxes_[index].shape,volume),
                 tag+": result is one valid closed solid without self-interference");
        SI_CHECK(BRepCertification::withinTolerance(v.boxes_[index].shape,1e-6),
                 tag+": result stays inside the 1e-6 reconstruction ceiling");
        SI_CHECK(v.undoStack_.size()==before.undo+1,tag+": commit adds exactly one Undo step");
        SI_CHECK(v.redoStack_.empty(),tag+": commit clears the Redo stack");
        if(created) SI_CHECK(activeCount(v)==before.active+1,tag+": a New Solid activates exactly one Part (observed "
                 +namesOf(v)+")");
        else SI_CHECK(v.boxes_.size()==before.parts,tag+": in-place edit keeps the Part count (observed "+namesOf(v)+")");
        const double delta=resultVolume-before.volume;
        SI_CHECK(std::abs(delta-expectedDelta)<=tolerance*std::max(1.0,std::abs(resultVolume)),
                 tag+": analytic volume delta is "+QString::number(expectedDelta,'f',3)
                     +" but observed "+QString::number(delta,'f',3));
        if(!created) SI_CHECK(sameIdentity(before.identity,identityOf(v,index)),
                 tag+": UUID, name, colour, visibility and placement preserved");
        SI_CHECK(!capture.log.contains("error:"),tag+": commit reported no geometry failure");
        SI_CHECK(v.undoAction()->isEnabled(),tag+": Undo available after the commit");
        v.undoAction()->trigger(); QApplication::processEvents();
        SI_CHECK(activeCount(v)==before.active,tag+": Undo restores the active Part set (observed "+namesOf(v)+")");
        if(!created && index<v.boxes_.size()) {
            SI_CHECK(stampOf(v.boxes_[index].shape)==before.stamp,tag+": Undo restores the source B-Rep byte-for-byte");
            SI_CHECK(sameIdentity(before.identity,identityOf(v,index)),tag+": Undo preserves identity and placement");
        }
        if(created && index<v.boxes_.size())
            SI_CHECK(!v.boxes_[index].active,tag+": Undo deactivates the created Part slot (observed "+namesOf(v)+")");
        SI_CHECK(v.redoAction()->isEnabled(),tag+": Redo available after Undo");
        v.redoAction()->trigger(); QApplication::processEvents();
        if(!created && index<v.boxes_.size())
            SI_CHECK(stampOf(v.boxes_[index].shape)==resultStamp,tag+": Redo restores the committed result byte-for-byte");
        if(created) SI_CHECK(activeCount(v)==before.active+1,tag+": Redo re-activates the created Part (observed "+namesOf(v)+")");
        row(leg,cell,"accept",QString("delta=%1 volume=%2 faces=%3")
            .arg(delta,0,'f',3).arg(resultVolume,0,'f',3).arg(faceCount(v.boxes_[index].shape)));
    }

    static void checkRefusal(CadViewport& v,std::size_t index,const Before& before,Capture& capture,
                             const QString& leg,const QString& cell,const QString& fragment,
                             bool silent=false) {
        const QString tag=leg+" / "+cell;
        SI_CHECK(v.boxes_.size()==before.parts,tag+": refusal added or removed no Part");
        SI_CHECK(index<v.boxes_.size(),tag+": the Part is still present");
        if(index<v.boxes_.size()) {
            SI_CHECK(stampOf(v.boxes_[index].shape)==before.stamp,tag+": refusal left the B-Rep byte-identical");
            SI_CHECK(sameIdentity(before.identity,identityOf(v,index)),tag+": refusal preserved identity and placement");
        }
        SI_CHECK(v.undoStack_.size()==before.undo&&v.redoStack_.size()==before.redo,
                 tag+": refusal left the Undo/Redo history untouched");
        SI_CHECK(silent?capture.log.isEmpty():!capture.log.isEmpty(),
                 tag+": refusal "+(silent?"stayed silent, as observed for a hidden Part":"reported a reason"));
        if(!fragment.isEmpty())
            SI_CHECK(capture.log.contains(fragment),tag+": reason must contain \""+fragment+"\"");
        row(leg,cell,"refuse",lastReason(capture.log));
        v.cancelCommandSession();
    }

    // Every cell pins its verdict up front: an unexpected flip of a supported
    // operation, or of a refusal, is a regression and fails here.
    static void verdict(CadViewport& v,std::size_t index,const Before& before,Capture& capture,
                        const QString& leg,const QString& cell,const QString& expected,
                        double expectedDelta=0,double tolerance=1e-6,bool created=false,
                        const QString& fragment=QString(),bool silent=false) {
        const QString tag=leg+" / "+cell;
        const bool committed=v.undoStack_.size()==before.undo+1;
        SI_CHECK(expected=="accept"?committed:!committed,
                 tag+": verdict must be \""+expected+"\", observed "+QString(committed?"commit":"refuse"));
        if(committed) checkCommit(v,index,before,capture,leg,cell,expectedDelta,tolerance,created,
                                 stampOf(v.boxes_[index].shape),volumeOf(v.boxes_[index].shape));
        else checkRefusal(v,index,before,capture,leg,cell,fragment,silent);
    }

    // Unaffected geometry must survive an edit: the untouched source face keeps
    // its trimmed region inside the certified result.
    static void preserved(const QString& leg,const QString& cell,const TopoDS_Shape& source,
                          const TopoDS_Shape& result,const TopoDS_Face& untouched) {
        const QString tag=leg+" / "+cell+" / preserved";
        BRepReconstruction::TopologyIndex index; QString error;
        SI_CHECK(BRepReconstruction::TopologyIndex::build(result,index,error),
                 tag+": result topology index built ("+error+")");
        if(index.faces().empty()) return;
        SI_CHECK(BRepCertification::preservedFace(untouched,index,1e-6),
                 tag+": unaffected source face is preserved in the result");
        row(leg,cell+"/preserved","accept",QString("faces=%1").arg(index.faces().size()));
    }

    // Certified geometric equivalence between two creation routes.
    static void compare(const QString& leg,const QString& cell,const TopoDS_Shape& a,const TopoDS_Shape& b) {
        const QString tag=leg+" / "+cell;
        double va=0,vb=0;
        SI_CHECK(BRepCertification::singleSolid(a,va),tag+": route A is one valid closed solid");
        SI_CHECK(BRepCertification::singleSolid(b,vb),tag+": route B is one valid closed solid");
        SI_CHECK(BRepReconstruction::equivalent(a,b),tag+": material occupancy equivalent across routes");
        SI_CHECK(std::abs(va-vb)<=1e-6*std::max(1.0,va),tag+": analytic volumes agree");
        SI_CHECK(occupancyMismatches(a,b)==0,tag+": 343-point occupancy grid agrees");
        double offendingA=0,offendingB=0;
        const bool toleranceA=BRepCertification::withinTolerance(a,1e-6,&offendingA);
        const bool toleranceB=BRepCertification::withinTolerance(b,1e-6,&offendingB);
        SI_CHECK(toleranceA&&toleranceB,tag+": both routes inside the 1e-6 ceiling (A offending "
                 +QString::number(offendingA,'g',6)+(toleranceA?" ok":" over")+", B offending "
                 +QString::number(offendingB,'g',6)+(toleranceB?" ok":" over")+")");
        row(leg,cell+"/equivalence","accept",QString("volume=%1 faces=%2/%3")
            .arg(va,0,'f',3).arg(faceCount(a)).arg(faceCount(b)));
    }

    // Material equivalence for a pair whose own B-Rep tolerance is itself the finding.
    // The 1e-6 ceiling stays asserted by compare() for every other pair; here the
    // measured source tolerance is reported as a limitation row, because the
    // reconstruction gate refuses that route rather than producing wrong geometry.
    static void compareMaterial(const QString& leg,const QString& cell,const TopoDS_Shape& a,
                                const TopoDS_Shape& b) {
        const QString tag=leg+" / "+cell;
        double va=0,vb=0;
        SI_CHECK(BRepCertification::singleSolid(a,va),tag+": route A is one valid closed solid");
        SI_CHECK(BRepCertification::singleSolid(b,vb),tag+": route B is one valid closed solid");
        SI_CHECK(BRepReconstruction::equivalent(a,b),tag+": material occupancy equivalent across routes");
        SI_CHECK(std::abs(va-vb)<=1e-6*std::max(1.0,va),tag+": analytic volumes agree");
        SI_CHECK(occupancyMismatches(a,b)==0,tag+": 343-point occupancy grid agrees");
        double offendingA=0,offendingB=0;
        const bool toleranceA=BRepCertification::withinTolerance(a,1e-6,&offendingA);
        const bool toleranceB=BRepCertification::withinTolerance(b,1e-6,&offendingB);
        row(leg,cell+"/material",toleranceA&&toleranceB?"accept":"limitation",
            QString("volume=%1 faces=%2/%3 source tolerance=%4/%5 %6")
                .arg(va,0,'f',3).arg(faceCount(a)).arg(faceCount(b))
                .arg(QString::number(offendingA,'g',3)).arg(QString::number(offendingB,'g',3))
                .arg(toleranceA&&toleranceB?"within the 1e-6 ceiling"
                                           :"over the 1e-6 ceiling, so the reconstruction gate refuses it"));
    }

    // Multi-Part commit (Boolean): the Part set changes, so every Part stamp and
    // the Part count are certified instead of one identity.
    struct MultiBefore { std::vector<QString> stamps; std::size_t undo=0, redo=0, parts=0, active=0; };
    // Part inventory for a multi-Part failure message: index, name and volume.
    static QString namesOf(CadViewport& v) {
        QString text;
        for(std::size_t i=0;i<v.boxes_.size();++i) {
            if(i) text+=", ";
            text+=QString("%1:%2(%3mm3)%4").arg(i).arg(v.boxes_[i].name).arg(volumeOf(v.boxes_[i].shape),0,'f',0)
                  .arg(v.boxes_[i].active?'a':'-');
        }
        return text;
    }
    static std::size_t activeCount(CadViewport& v) {
        std::size_t n=0; for(const auto& part:v.boxes_) if(part.active) ++n; return n;
    }
    static std::size_t activeIndex(CadViewport& v) {
        for(std::size_t i=0;i<v.boxes_.size();++i) if(v.boxes_[i].active) return i;
        return static_cast<std::size_t>(-1);
    }
    static MultiBefore multiBeforeOf(CadViewport& v) {
        MultiBefore before; before.undo=v.undoStack_.size(); before.redo=v.redoStack_.size();
        before.parts=v.boxes_.size(); before.active=activeCount(v);
        for(std::size_t i=0;i<v.boxes_.size();++i) before.stamps.push_back(stampOf(v.boxes_[i].shape));
        return before;
    }
    // A Boolean consumes its sources by deactivating them and appends the result
    // in a new slot, so the slot count and the active set are certified separately.
    static void commitMulti(CadViewport& v,const MultiBefore& before,Capture& capture,const QString& leg,
                            const QString& cell,std::size_t expectedSlots,std::size_t expectedActive,double expectedVolume) {
        const QString tag=leg+" / "+cell;
        SI_CHECK(v.undoStack_.size()==before.undo+1,tag+": commit adds exactly one Undo step (observed "
                 +QString::number(static_cast<long long>(v.undoStack_.size()))+"/"+QString::number(static_cast<long long>(before.undo))+")");
        SI_CHECK(v.redoStack_.empty(),tag+": commit clears the Redo stack");
        SI_CHECK(v.boxes_.size()==expectedSlots,tag+": commit leaves the expected Part slots (expected "
                 +QString::number(static_cast<long long>(expectedSlots))+", observed "+namesOf(v)+")");
        SI_CHECK(activeCount(v)==expectedActive,tag+": commit leaves the expected active Part count (expected "
                 +QString::number(static_cast<long long>(expectedActive))+", observed "+namesOf(v)+")");
        const auto result=activeIndex(v);
        QString resultId;
        if(result!=static_cast<std::size_t>(-1)) {
            SI_CHECK(validShape(v.boxes_[result].shape),tag+": result passes BRepCheck_Analyzer");
            resultId=v.partId(result);
            SI_CHECK(!resultId.isEmpty(),tag+": the Boolean result Part has a persistent UUID");
            double volume=0;
            SI_CHECK(BRepCertification::singleSolid(v.boxes_[result].shape,volume),tag+": result is one valid closed solid");
            SI_CHECK(BRepCertification::withinTolerance(v.boxes_[result].shape,1e-6),tag+": result inside the 1e-6 ceiling");
            SI_CHECK(std::abs(volume-expectedVolume)<=1e-6*std::max(1.0,volume),
                     tag+": analytic volume is "+QString::number(expectedVolume,'f',3)+" but observed "+QString::number(volume,'f',3));
        }
        SI_CHECK(!capture.log.contains("error:"),tag+": commit reported no geometry failure");
        v.undoAction()->trigger(); QApplication::processEvents();
        SI_CHECK(activeCount(v)==before.active,tag+": Undo restores the active Part set (expected "
                 +QString::number(static_cast<long long>(before.active))+", observed "+namesOf(v)+")");
        for(std::size_t i=0;i<before.stamps.size()&&i<v.boxes_.size();++i)
            SI_CHECK(stampOf(v.boxes_[i].shape)==before.stamps[i],tag+": Undo restores every source B-Rep byte-for-byte");
        SI_CHECK(v.redoAction()->isEnabled(),tag+": Redo available after Undo");
        v.redoAction()->trigger(); QApplication::processEvents();
        SI_CHECK(activeCount(v)==expectedActive,tag+": Redo restores the committed active Part set (observed "
                 +namesOf(v)+")");
        const auto redone=activeIndex(v);
        if(redone!=static_cast<std::size_t>(-1)) {
            SI_CHECK(v.partId(redone)==resultId,tag+": Redo restores the committed result Part identity");
            SI_CHECK(std::abs(volumeOf(v.boxes_[redone].shape)-expectedVolume)<=1e-6*std::max(1.0,expectedVolume),
                     tag+": Redo restores the committed result volume");
        }
        row(leg,cell,"accept",QString("volume=%1 slots=%2 active=%3 id=%4")
            .arg(redone==static_cast<std::size_t>(-1)?0:volumeOf(v.boxes_[redone].shape),0,'f',3)
            .arg(v.boxes_.size()).arg(activeCount(v))
            .arg(redone==static_cast<std::size_t>(-1)?QString():v.partId(redone).left(8)));
    }

    // ---- scenario legs -----------------------------------------------------
    static void legPrimitives();
    static void legExtrusions();
    static void legBlends();
    static void legRevolutions();
    static void legBooleans();
    static void legPersistence();
    static void legTransforms();
    static void legRefusals();
};

// ---------------------------------------------------------------------------
// Leg 1: Box and cylinder primitives, plus duplication.
// ---------------------------------------------------------------------------
void SourceIndependenceTest::legPrimitives() {
    CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents(); v.initializeViewer();
    v.addBox();       // 0: 100 x 80 x 60
    v.addCylinder();  // 1: R40 H80
    v.addCone();      // 2: bottom R40, top R20, H80
    v.addSphere();    // 3: R40
    v.selectParts({0}); v.duplicateSelectedParts();   // 4: duplicate of the box
    SI_CHECK(v.boxes_.size()==5,"primitives: five Parts created");
    SI_CHECK(v.boxes_[4].persistentId!=v.boxes_[0].persistentId,"primitives: duplicate owns a new UUID");
    SI_CHECK(std::abs(volumeOf(v.boxes_[4].shape)-volumeOf(v.boxes_[0].shape))<1e-9,
             "primitives: duplicate geometry volume equals the source");

    const double boxArea=100.0*80.0;
    const double discArea=std::numbers::pi*40.0*40.0;
    const QString planarFragment="planar face that belongs to the solid";
    const QString leg="primitives";

    // Move Face on the box top face, from the primitive route and the duplicate route.
    auto moveTop=[&](std::size_t index,const QString& cell)->TopoDS_Shape {
        Capture capture(v);
        const auto before=beforeOf(v,index);
        const auto face=extremeFace(v.boxes_[index].shape,gp_Dir(0,0,1));
        chooseFace(v,index,face);
        SI_CHECK(v.startMoveFace(index,face),cell+": Move Face session starts");
        SI_CHECK(v.previewCommand(20),cell+": Move Face preview at 20 mm");
        SI_CHECK(v.commandSession_&&v.commandSession_->valid,cell+": preview is valid");
        commitValue(v,20);
        verdict(v,index,before,capture,leg,cell,"accept",boxArea*20.0);
        return v.boxes_[index].shape;
    };
    const auto boxRoute=moveTop(0,"box Move Face top +20");
    const auto duplicateRoute=moveTop(4,"duplicate Move Face top +20");
    compare(leg,"box vs duplicate Move Face result",boxRoute,duplicateRoute);
    preserved(leg,"box Move Face top +20",boxRoute,boxRoute,extremeFace(boxRoute,gp_Dir(0,0,-1)));

    // Rotate Face on the duplicate's cap about an in-plane world axis: the cap
    // tilts about its own centroid, so the analytic volume is unchanged. The
    // duplicate is used so the pristine box keeps an untilted cap for the cells
    // that follow.
    {
        Capture capture(v);
        const auto before=beforeOf(v,4);
        const auto face=extremeFace(v.boxes_[4].shape,gp_Dir(0,0,1));
        chooseFace(v,4,face);
        SI_CHECK(v.startRotateFace(4,face),"duplicate Rotate Face session starts");
        v.chooseFaceRotationAxis(2);
        SI_CHECK(v.previewCommand(12),"Rotate Face preview at 12 degrees");
        commitValue(v,12);
        verdict(v,4,before,capture,leg,"duplicate Rotate Face cap 12 deg","accept",0.0);
    }
    // A reference axis normal to the face must be refused specifically.
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startRotateFace(0,face),"Rotate Face restarts");
        v.chooseFaceRotationAxis(3);
        verdict(v,0,before,capture,leg,"box Rotate Face axis normal to face","refuse",0.0,1e-6,false,
                "normal to this face");
    }

    // Cylinder cap Move Face: analytic delta is the disc area times the offset.
    {
        Capture capture(v);
        const auto before=beforeOf(v,1);
        const auto face=extremeFace(v.boxes_[1].shape,gp_Dir(0,0,1));
        chooseFace(v,1,face);
        SI_CHECK(v.startMoveFace(1,face),"cylinder Move Face cap starts");
        SI_CHECK(v.previewCommand(10),"cylinder Move Face cap preview");
        commitValue(v,10);
        verdict(v,1,before,capture,leg,"cylinder Move Face cap +10","accept",discArea*10.0);
    }
    // A plain cylindrical wall has no certified Move Face recipe: the Hole and
    // Boss reconstructions both refuse it and the diagnostic names both routes.
    // This is the pinned behaviour on either side of the OCCT seam gate; the
    // supported route for a cylindrical wall is Pull / Resize, covered below.
    {
        Capture capture(v);
        const auto before=beforeOf(v,1);
        const auto wall=cylindricalFaceAtRadius(v.boxes_[1].shape,40.0);
        chooseFace(v,1,wall);
        SI_CHECK(!v.startMoveFace(1,wall),"cylinder Move Face wall must be refused");
        verdict(v,1,before,capture,leg,"cylinder Move Face wall","refuse",0.0,1e-6,false,
                "Move Face reconstruction unavailable");
    }
    // Unsupported primitive faces: specific, atomic refusals.
    {
        Capture capture(v);
        const auto before=beforeOf(v,2);
        const auto cone=faceOfType(v.boxes_[2].shape,GeomAbs_Cone);
        chooseFace(v,2,cone);
        SI_CHECK(!v.startMoveFace(2,cone),"cone Move Face wall must be refused");
        verdict(v,2,before,capture,leg,"cone Move Face wall","refuse",0.0,1e-6,false,
                "conical wall");
    }
    {
        Capture capture(v);
        const auto before=beforeOf(v,3);
        const auto sphere=faceOfType(v.boxes_[3].shape,GeomAbs_Sphere);
        chooseFace(v,3,sphere);
        SI_CHECK(!v.startMoveFace(3,sphere),"sphere Move Face must be refused");
        verdict(v,3,before,capture,leg,"sphere Move Face","refuse",0.0,1e-6,false,planarFragment);
    }
    // Pull / Resize on a Box cap resizes the bounding box along the arrow axis:
    // the arrow is the bbox-face arrow rather than a primitive radial arrow, and
    // the dimension editor carries the displacement.
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        chooseFace(v,0,extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1)));
        SI_CHECK(startPull(v),"box cap offers Pull / Resize");
        SI_CHECK(v.pullMode_&&v.arrowVisible_&&v.arrowPartIndex_==0,"box resize arrow created");
        const auto& part=v.boxes_[0];
        gp_Pnt center((part.min[0]+part.max[0])*0.5,(part.min[1]+part.max[1])*0.5,(part.min[2]+part.max[2])*0.5);
        center.SetCoord(v.arrowAxis_+1,v.arrowMax_?part.max[v.arrowAxis_]:part.min[v.arrowAxis_]);
        gp_Vec outward; outward.SetCoord(v.arrowAxis_+1,v.arrowMax_?1.0:-1.0);
        const auto grab=project(v,center.Translated(outward.Multiplied(15.0)).Transformed(part.orientation));
        SI_CHECK(v.beginArrowDrag(grab),"box resize arrow grabbed");
        SI_CHECK(v.previewCommand(15),"box resize preview at +15 mm");
        commitPullDimension(v,15.0);
        verdict(v,0,before,capture,leg,"box Pull cap +15","accept",boxArea*15.0);
    }
    // Cylinder wall Pull: the radial arrow is the supported route for a cylindrical
    // wall, and the dimension editor carries the absolute diameter. The Move Face
    // cap commit above leaves one merged cylindrical wall because the canonical
    // carrier reconstruction runs on every supported kernel (Open CASCADE 7.9.3
    // and newer); on the retired split-retaining OCCT 7.6.3 path it left a half-wall
    // face that recognizePullPrimitive does not accept, which is why this leg used
    // to branch on the kernel version.
    {
        Capture capture(v);
        const auto before=beforeOf(v,1);
        const auto wall=cylindricalFaceAtRadius(v.boxes_[1].shape,40.0);
        chooseFace(v,1,wall);
        SI_CHECK(startPull(v),"cylinder wall offers Pull / Resize");
        SI_CHECK(v.arrowVisible_&&v.arrowPartIndex_==1,"cylinder Pull arrow created");
        const auto& part=v.boxes_[v.arrowPartIndex_];
        const auto grab=project(v,v.primitiveArrowOrigin_.Translated(
            gp_Vec(v.primitiveArrowDirection_)*15.0).Transformed(part.orientation));
        SI_CHECK(v.beginArrowDrag(grab),"cylinder Pull arrow grabbed");
        const auto start=v.primitivePullStartDimension();
        SI_CHECK(std::abs(start-80.0)<1e-9,"cylinder Pull start dimension is the diameter");
        const auto height=v.boxes_[1].max[2]-v.boxes_[1].min[2];
        commitPullDimension(v,start+10.0);
        verdict(v,1,before,capture,leg,"cylinder Pull radius +5","accept",
                std::numbers::pi*(45.0*45.0-40.0*40.0)*height);
    }
    // Sphere Pull follows the same radial rule on a different primitive source.
    {
        Capture capture(v);
        const auto before=beforeOf(v,3);
        chooseFace(v,3,faceOfType(v.boxes_[3].shape,GeomAbs_Sphere));
        SI_CHECK(startPull(v),"sphere offers Pull / Resize");
        SI_CHECK(v.arrowVisible_&&v.arrowPartIndex_==3,"sphere Pull arrow created");
        const auto& part=v.boxes_[v.arrowPartIndex_];
        const auto grab=project(v,v.primitiveArrowOrigin_.Translated(
            gp_Vec(v.primitiveArrowDirection_)*15.0).Transformed(part.orientation));
        SI_CHECK(v.beginArrowDrag(grab),"sphere Pull arrow grabbed");
        const auto start=v.primitivePullStartDimension();
        commitPullDimension(v,start+20.0);
        verdict(v,3,before,capture,leg,"sphere Pull radius +10","accept",
                std::numbers::pi/6.0*(100.0*100.0*100.0-80.0*80.0*80.0));
    }
    // Cone Pull on the top diameter: the analytic cone volume grows by the
    // certified amount while the base and height stay put.
    {
        Capture capture(v);
        const auto before=beforeOf(v,2);
        chooseFace(v,2,faceOfType(v.boxes_[2].shape,GeomAbs_Cone));
        SI_CHECK(startPull(v),"cone offers Pull / Resize");
        SI_CHECK(!v.coneArrows_.empty(),"cone Pull arrows created");
        const auto target=CadViewport::ConePullTarget::TopDiameter;
        const auto& part=v.boxes_[2];
        const auto grab=project(v,v.coneArrowOrigin(part,target).Translated(
            gp_Vec(v.coneArrowDirection(target))*22.0).Transformed(part.orientation));
        SI_CHECK(v.beginArrowDrag(grab),"cone Pull top-diameter arrow grabbed");
        const auto start=v.primitivePullStartDimension();
        SI_CHECK(std::abs(start-40.0)<1e-9,"cone Pull start dimension is the top diameter");
        commitPullDimension(v,start+10.0);
        verdict(v,2,before,capture,leg,"cone Pull top diameter +10","accept",
                std::numbers::pi*80.0/3.0*(3225.0-2800.0));
    }
    // Delete Face on a closed six-face box: removing a face would open the solid.
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        chooseFace(v,0,extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1)));
        v.deleteFace();
        commitDelete(v);
        verdict(v,0,before,capture,leg,"box Delete Face top","refuse");
    }
    {
        Capture capture(v);
        const auto before=beforeOf(v,3);
        chooseFace(v,3,faceOfType(v.boxes_[3].shape,GeomAbs_Sphere));
        v.deleteFace();
        commitDelete(v);
        verdict(v,3,before,capture,leg,"sphere Delete Face","refuse");
    }
    finishLeg("primitives");
}

// Direct OCCT Boolean used as the comparison route. BooleanGeometry::combine
// throws on failure, so the failure is reported as an assertion rather than
// aborting the leg.
static TopoDS_Shape siCombineCut(const TopoDS_Shape& argument,const TopoDS_Shape& tool) {
    try { return BooleanGeometry::combine<BRepAlgoAPI_Cut>(argument,tool); }
    catch(const std::exception& error) { SI_CHECK(false,QString("direct OCCT Cut failed: %1").arg(error.what())); return {}; }
}
static TopoDS_Shape siCombineFuse(const TopoDS_Shape& argument,const TopoDS_Shape& tool) {
    try { return BooleanGeometry::combine<BRepAlgoAPI_Fuse>(argument,tool); }
    catch(const std::exception& error) { SI_CHECK(false,QString("direct OCCT Fuse failed: %1").arg(error.what())); return {}; }
}

// ---------------------------------------------------------------------------
// Leg 2: Profile extrusions, including oblique Workplanes and the synthetic
// extrusion fixtures (obround, spline, elliptical).
// ---------------------------------------------------------------------------
void SourceIndependenceTest::legExtrusions() {
    const QString leg="extrusions";
    CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents(); v.initializeViewer();
    const double angle=std::numbers::pi/6;

    // Route A: the application profile extrusion on an oblique Workplane.
    Construction::Object wp; wp.id="si-extrude-wp"; wp.name="Oblique Workplane"; wp.kind=Construction::Kind::Workplane;
    wp.frame=gp_Ax3(gp_Pnt(0,0,0),gp_Dir(0,-std::sin(angle),std::cos(angle)),gp_Dir(1,0,0));
    v.restoreConstructions({wp});
    std::vector<Sketch::Entity> sketch;
    const Sketch::Point corner[]{{0,0},{100,0},{100,50},{0,50}};
    for(int i=0;i<4;++i) {
        Sketch::Entity entity; entity.id=QString("si-profile-%1").arg(i); entity.name=entity.id;
        entity.workplaneId=wp.id; entity.role=Sketch::Role::Profile;
        entity.geometry=Sketch::Segment{corner[i],corner[(i+1)%4]}; sketch.push_back(entity);
    }
    v.restoreSketchEntities(sketch);
    SI_CHECK(v.activateSketchWorkplane(wp.id)&&v.lookAtWorkplane(wp.id),"oblique Workplane activated");
    v.selectSketchEntities({sketch.front().id});
    Capture capture(v);
    const auto before=beforeOf(v,0);
    v.startProfileExtrusion();
    auto* depth=v.sweepControls_->findChild<QLineEdit*>("extrusionDistance");
    SI_CHECK(depth,"extrusionDistance control present");
    depth->setText("20");
    SI_CHECK(v.commandSession_&&v.commandSession_->valid,"New Solid preview ready");
    v.confirmCommandSession();
    verdict(v,0,before,capture,leg,"profile extrusion New Solid on oblique Workplane","accept",
            100.0*50.0*20.0,1e-6,true);
    const auto appRoute=v.boxes_[0].shape;

    // Route B: the same solid built by OCCT and imported through the snapshot route.
    gp_Trsf tilt; tilt.SetRotation(gp_Ax1(gp_Pnt(0,0,0),gp_Dir(1,0,0)),angle);
    const auto importedTilt=BRepBuilderAPI_Transform(BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,50,20).Shape(),tilt,true).Shape();
    importShape(v,appRoute,"si-app-extrusion","App extrusion");
    const auto appReimported=v.boxes_[0].shape;
    compare(leg,"extrusion survives snapshot round-trip",appRoute,appReimported);
    importShape(v,importedTilt,"si-imported-tilt","Imported tilted box");
    compare(leg,"profile extrusion vs imported tilt",appRoute,importedTilt);

    // The same Move Face on both routes must certify the same outcome.
    auto moveTop=[&](const QString& cell)->TopoDS_Shape {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,-std::sin(angle),std::cos(angle)));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),cell+": Move Face session starts");
        SI_CHECK(v.previewCommand(10),cell+": Move Face preview at 10 mm");
        commitValue(v,10);
        verdict(v,0,before,capture,leg,cell,"accept",100.0*50.0*10.0);
        return v.boxes_[0].shape;
    };
    const auto appMoved=moveTop("app extrusion Move Face cap +10");
    importShape(v,importedTilt,"si-imported-tilt","Imported tilted box");
    const auto importedMoved=moveTop("imported tilt Move Face cap +10");
    compare(leg,"app extrusion vs imported tilt after Move Face",appMoved,importedMoved);

    // Obround profile: three independent construction routes for one material.
    const double obroundArea=ObroundFixture::area();
    const auto obroundPrism=ObroundFixture::prism(20);
    const auto obroundAssembled=ObroundFixture::assembled(20);
    const auto obroundBoolean=ObroundFixture::booleanSolid(20);
    compare(leg,"obround prism vs assembled",obroundPrism,obroundAssembled);
    // The Boolean oracle of a tangent Fuse (rectangle plus two tangent cylinders)
    // carries a 3.7e-5 source tolerance, above the 1e-6 reconstruction ceiling: the
    // material is identical, but the gate refuses to edit that route.
    compareMaterial(leg,"obround assembled vs Boolean oracle",obroundAssembled,obroundBoolean);
    auto moveObroundCap=[&](const TopoDS_Shape& source,const QString& cell,const QString& expected,
                            const QString& fragment)->TopoDS_Shape {
        importShape(v,source,"si-obround","Obround");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,ObroundFixture::axis());
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),cell+": Move Face session starts");
        v.previewCommand(5);
        commitValue(v,5);
        verdict(v,0,before,capture,leg,cell,expected,
                expected==QString("accept")?obroundArea*5.0:0.0,1e-6,false,fragment);
        return v.boxes_[0].shape;
    };
    const auto prismMoved=moveObroundCap(obroundPrism,"obround prism Move Face cap +5","accept",QString());
    const auto assembledMoved=moveObroundCap(obroundAssembled,"obround assembled Move Face cap +5","accept",QString());
    const auto booleanMoved=moveObroundCap(obroundBoolean,"obround Boolean Move Face cap +5","refuse",
                                           "exceeds the local reconstruction limit");
    compare(leg,"obround prism vs assembled after Move Face",prismMoved,assembledMoved);
    // The refused route must be untouched: same stamp, same volume, same face
    // count. The Boolean oracle itself carries a tangent-Fuse tolerance above
    // the 1e-6 ceiling, so this pair is certified on material, not on the
    // strict ceiling (see the compareMaterial row above).
    compareMaterial(leg,"obround Boolean route unchanged after the refusal",obroundBoolean,booleanMoved);
    // The R10 through-hole wall: Delete Face closes the bore on every route,
    // adding exactly the bore volume pi*r^2*h to the material.
    for(const auto& pair:std::vector<std::pair<QString,TopoDS_Shape>>{
        {"prism",obroundPrism},{"assembled",obroundAssembled},{"Boolean",obroundBoolean}}) {
        importShape(v,pair.second,"si-obround","Obround");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto wall=cylindricalFaceAtRadius(v.boxes_[0].shape,10.0);
        chooseFace(v,0,wall);
        v.deleteFace();
        commitDelete(v);
        verdict(v,0,before,capture,leg,QString("obround %1 Delete Face hole wall").arg(pair.first),"accept",
                std::numbers::pi*10.0*10.0*20.0);
    }

    // Spline-bounded profile: the cap Move Face must not depend on the profile curve type.
    const auto splineSolid=SplineFixture::solid(20);
    {
        importShape(v,splineSolid,"si-spline","Spline prism");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=SplineFixture::cap(v.boxes_[0].shape,20);
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"spline cap Move Face starts");
        SI_CHECK(v.previewCommand(5),"spline cap Move Face preview");
        commitValue(v,5);
        verdict(v,0,before,capture,leg,"spline cap Move Face +5","accept",SplineFixture::area*5.0);
    }
    // Elliptical profile: two independent routes, then the elliptical cap Move Face.
    const auto ellipticalPrism=EllipticalFixture::prism(20);
    const auto ellipticalAssembled=EllipticalFixture::assembled();
    compare(leg,"elliptical prism vs assembled",ellipticalPrism,ellipticalAssembled);
    {
        importShape(v,ellipticalPrism,"si-elliptical","Elliptical prism");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"elliptical cap Move Face starts");
        SI_CHECK(v.previewCommand(5),"elliptical cap Move Face preview");
        commitValue(v,5);
        verdict(v,0,before,capture,leg,"elliptical cap Move Face +5","accept",
                std::numbers::pi*50.0*30.0*5.0);
    }
    // The same cap with the invariant-cap policy disabled (allowEllipticalCapMove=false).
    // That flag selects the reconstruction policy, not support: with policy=Existing the
    // local planar reconstruction is refused because the adjacent elliptical wall changes
    // cross section, so the AxialInvariantCap policy is what makes this edit work at all.
    {
        importShape(v,ellipticalPrism,"si-elliptical","Elliptical prism");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face,false),"elliptical cap Move Face with policy=Existing starts");
        v.previewCommand(5);
        verdict(v,0,before,capture,leg,"elliptical cap Move Face +5 policy=Existing","refuse",
                0.0,1e-6,false,"adjacent support changes cross section");
    }
    finishLeg("extrusions");
}

// ---------------------------------------------------------------------------
// Leg 3: Extrusions with circular Fillets, with and without a blend recipe.
// ---------------------------------------------------------------------------
void SourceIndependenceTest::legBlends() {
    const QString leg="blends";
    CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents(); v.initializeViewer();
    const double radius=20.0;
    const auto sharp=BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,80,60).Shape();
    const auto edge=firstVerticalEdgeOf(sharp,gp_Pnt(0,0,0));
    SI_CHECK(!edge.IsNull(),"the vertical edge at the origin was found");

    // Route A: a bare OCCT Fillet, no recipe attached.
    BRepFilletAPI_MakeFillet fillet(sharp); fillet.Add(radius,edge); fillet.Build();
    SI_CHECK(fillet.IsDone(),"OCCT fillet built");
    const auto bareFillet=fillet.Shape();

    // Route B: the application's own certified blend recipe.
    EdgeBlendFeatures::State prior; prior.sharp=sharp; prior.certified=sharp;
    EdgeBlendFeatures::State after; TopoDS_Shape recipeResult; QString error;
    SI_CHECK(EdgeBlendFeatures::create(sharp,prior,edge,EdgeBlendFeatures::Kind::Fillet,radius,after,recipeResult,error),
             QString("EdgeBlendFeatures::create built the Fillet (%1)").arg(error));
    const auto recipe=EdgeBlendFeatures::encode(after);

    compare(leg,"bare OCCT Fillet vs certified blend recipe",bareFillet,recipeResult);

    // Move Face on the planar +X face, which is not adjacent to the blend.
    auto movePlusX=[&](const QString& cell)->TopoDS_Shape {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(1,0,0));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),cell+": Move Face session starts");
        SI_CHECK(v.previewCommand(10),cell+": Move Face preview at 10 mm");
        commitValue(v,10);
        verdict(v,0,before,capture,leg,cell,"accept",80.0*60.0*10.0);
        return v.boxes_[0].shape;
    };
    importShape(v,bareFillet,"si-bare-fillet","Bare filleted box");
    const auto bareMoved=movePlusX("bare Fillet Move Face +X +10");
    importShape(v,recipeResult,"si-recipe-fillet","Recipe filleted box",recipe);
    const auto recipeMoved=movePlusX("blend recipe Move Face +X +10");
    compare(leg,"bare Fillet vs recipe after Move Face",bareMoved,recipeMoved);

    // A cylindrical support with a circular Fillet on its top rim. This is the
    // fixture that actually carries a toroidal transition face: a single vertical
    // edge Fillet on a box produces a cylindrical blend face, not a toroidal one.
    const double wallRadius=20.0, rimRadius=10.0;
    const auto cylinderSharp=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,0,0),gp_Dir(0,0,1)),wallRadius,60.0).Shape();
    const auto rim=circularEdgeAt(cylinderSharp,wallRadius,60.0);
    SI_CHECK(!rim.IsNull(),"the top rim edge of the cylinder was found");
    BRepFilletAPI_MakeFillet rimFillet(cylinderSharp); rimFillet.Add(rimRadius,rim); rimFillet.Build();
    SI_CHECK(rimFillet.IsDone(),"bare OCCT rim Fillet built");
    const auto cylinderBare=rimFillet.Shape();
    EdgeBlendFeatures::State cylinderPrior; cylinderPrior.sharp=cylinderSharp; cylinderPrior.certified=cylinderSharp;
    EdgeBlendFeatures::State cylinderAfter; TopoDS_Shape cylinderRecipeResult; QString cylinderError;
    SI_CHECK(EdgeBlendFeatures::create(cylinderSharp,cylinderPrior,rim,EdgeBlendFeatures::Kind::Fillet,rimRadius,
                                       cylinderAfter,cylinderRecipeResult,cylinderError),
             QString("EdgeBlendFeatures::create built the rim Fillet (%1)").arg(cylinderError));
    const auto cylinderRecipe=EdgeBlendFeatures::encode(cylinderAfter);
    compare(leg,"bare rim Fillet vs certified rim blend recipe",cylinderBare,cylinderRecipeResult);

    // The toroidal transition itself: the two routes differ by design. Without a
    // recipe the transition is refused specifically; with a certified recipe Move
    // Face on the blend face opens the Edit Fillet session instead, which Cancel
    // must leave untouched.
    for(const auto& pair:std::vector<std::pair<QString,TopoDS_Shape>>{
        {"bare rim Fillet",cylinderBare},{"rim blend recipe",cylinderRecipeResult}}) {
        const bool hasRecipe=pair.first==QString("rim blend recipe");
        importShape(v,pair.second,"si-rim","Rim blend Part",hasRecipe?cylinderRecipe:QJsonObject());
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto torus=faceOfType(v.boxes_[0].shape,GeomAbs_Torus);
        chooseFace(v,0,torus);
        const bool started=v.startMoveFace(0,torus);
        if(hasRecipe) {
            SI_CHECK(started,"Move Face on a certified blend face opens the Edit Fillet session");
            SI_CHECK(v.commandSession_&&v.commandSession_->kind==CadViewport::CommandSession::Kind::Fillet,
                     "the session opened on the blend face is a Fillet edit");
            v.cancelCommandSession();
            SI_CHECK(!v.commandSession_,"Cancel leaves no session behind");
            verdict(v,0,before,capture,leg,"rim blend recipe Move Face on blend face, Cancelled","refuse");
        } else {
            SI_CHECK(!started,"bare rim Fillet Move Face on the toroidal transition must be refused");
            verdict(v,0,before,capture,leg,"bare rim Fillet Move Face toroidal transition","refuse",
                    0.0,1e-6,false,"no certified Fillet recipe or sharp source");
        }
    }
    // The cylindrical wall of the same Part: a support edit with a circular Fillet
    // is refused on both routes, each with its own specific reason.
    for(const auto& pair:std::vector<std::pair<QString,TopoDS_Shape>>{
        {"bare rim Fillet",cylinderBare},{"rim blend recipe",cylinderRecipeResult}}) {
        const bool hasRecipe=pair.first==QString("rim blend recipe");
        importShape(v,pair.second,"si-rim","Rim blend Part",hasRecipe?cylinderRecipe:QJsonObject());
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto wall=cylindricalFaceAtRadius(v.boxes_[0].shape,wallRadius);
        chooseFace(v,0,wall);
        SI_CHECK(!v.startMoveFace(0,wall),QString("%1 Move Face on the cylindrical wall must be refused").arg(pair.first));
        verdict(v,0,before,capture,leg,QString("%1 Move Face cylindrical wall with Fillet").arg(pair.first),"refuse",
                0.0,1e-6,false,hasRecipe?"not yet certified":"Move Face reconstruction unavailable");
    }
    // Rotate Face on the planar +X face of a blended Part.
    {
        importShape(v,recipeResult,"si-recipe-fillet","Recipe filleted box",recipe);
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(1,0,0));
        chooseFace(v,0,face);
        SI_CHECK(v.startRotateFace(0,face),"Rotate Face on a blended Part starts");
        v.chooseFaceRotationAxis(3);
        SI_CHECK(v.commandSession_&&v.commandSession_->valid,
                 "the world Z axis was accepted as a rotation axis in that face");
        v.previewCommand(8);
        commitValue(v,8);
        verdict(v,0,before,capture,leg,"blend recipe Rotate Face +X 8 deg","accept",0.0);
    }
    // Delete Face on the toroidal transition: the recipe route can remove the
    // blend and restore the sharp support; the bare route has no recipe and must
    // refuse atomically. The expected volume for the recipe route is the exact
    // restoration of the sharp cylinder.
    const double sharpVolume=volumeOf(cylinderSharp);
    for(const auto& pair:std::vector<std::pair<QString,TopoDS_Shape>>{
        {"bare rim Fillet",cylinderBare},{"rim blend recipe",cylinderRecipeResult}}) {
        const bool hasRecipe=pair.first==QString("rim blend recipe");
        importShape(v,pair.second,"si-rim","Rim blend Part",hasRecipe?cylinderRecipe:QJsonObject());
        Capture capture(v);
        const auto before=beforeOf(v,0);
        chooseFace(v,0,faceOfType(v.boxes_[0].shape,GeomAbs_Torus));
        v.deleteFace();
        commitDelete(v);
        verdict(v,0,before,capture,leg,QString("%1 Delete Face toroidal transition").arg(pair.first),
                hasRecipe?"accept":"refuse",hasRecipe?sharpVolume-before.volume:0.0);
    }
    finishLeg("blends");
}

// ---------------------------------------------------------------------------
// Leg 4: Revolved geometry.
// ---------------------------------------------------------------------------
void SourceIndependenceTest::legRevolutions() {
    const QString leg="revolutions";
    const bool timed=qEnvironmentVariableIntValue("QT_SCALE_FACTOR")==2;
    QElapsedTimer clock;
    clock.start();
    qint64 previous=0;
    const auto stage=[&](const char* next) {
        if(!timed) return;
        const auto now=clock.elapsed();
        // Flush each boundary so a timeout leaves the active stage in the CI log.
        std::cerr<<"revolutions-hidpi previous_ms="<<(now-previous)
                 <<" total_ms="<<now<<" entering="<<next<<std::endl;
        previous=now;
    };
    stage("viewer");
    CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents(); v.initializeViewer();

    stage("revolve");
    // Route A: the application Revolve session on a rectangular profile.
    Construction::Object wp; wp.id="si-revolve-wp"; wp.name="Revolve Workplane"; wp.kind=Construction::Kind::Workplane;
    Construction::Object axis; axis.id="si-revolve-axis"; axis.name="Revolve axis"; axis.kind=Construction::Kind::Axis;
    axis.frame=gp_Ax3(gp_Pnt(),gp_Dir(0,1,0));
    v.restoreConstructions({wp,axis});
    std::vector<Sketch::Entity> sketch;
    const Sketch::Point corner[]{{40,10},{60,10},{60,30},{40,30}};
    for(int i=0;i<4;++i) {
        Sketch::Entity entity; entity.id=QString("si-revolve-profile-%1").arg(i); entity.name=entity.id;
        entity.workplaneId=wp.id; entity.role=Sketch::Role::Profile;
        entity.geometry=Sketch::Segment{corner[i],corner[(i+1)%4]}; sketch.push_back(entity);
    }
    {
        Sketch::Entity entity; entity.id="si-revolve-axis-entity"; entity.name=entity.id;
        entity.workplaneId=wp.id; entity.role=Sketch::Role::Construction;
        entity.geometry=Sketch::InfiniteLine{{0,0},{0,1}}; sketch.push_back(entity);
    }
    v.restoreSketchEntities(sketch);
    SI_CHECK(v.activateSketchWorkplane(wp.id)&&v.lookAtWorkplane(wp.id),"revolve Workplane activated");
    v.selectSketchEntities({sketch.front().id});
    Capture capture(v);
    const auto before=beforeOf(v,0);
    v.startProfileRevolution();
    auto* combo=v.sweepControls_->findChild<QComboBox*>("revolutionAxis");
    auto* revolveAngle=v.sweepControls_->findChild<QLineEdit*>("revolutionAngle");
    SI_CHECK(combo&&revolveAngle,"Revolve controls present");
    combo->setCurrentIndex(combo->findData("si-revolve-axis-entity"));
    SI_CHECK(combo->currentData().toString()=="si-revolve-axis-entity","Revolve axis resolved from the sketch");
    revolveAngle->setText("360");
    SI_CHECK(v.commandSession_&&v.commandSession_->valid,"Revolve preview ready");
    v.confirmCommandSession();
    const double tubeArea=std::numbers::pi*(60.0*60.0-40.0*40.0);
    verdict(v,0,before,capture,leg,"Revolve 360 deg of an offset rectangle","accept",tubeArea*20.0,1e-6,true);
    const auto revolved=v.boxes_[0].shape;

    stage("boolean");
    // Route B: the same tube from a Boolean subtraction of two cylinders.
    const auto axisFrame=gp_Ax2(gp_Pnt(0,10,0),gp_Dir(0,1,0));
    const auto outer=BRepPrimAPI_MakeCylinder(axisFrame,60,20).Shape();
    const auto inner=BRepPrimAPI_MakeCylinder(axisFrame,40,20).Shape();
    const auto booleanTube=siCombineCut(outer,inner);
    compare(leg,"Revolve vs Boolean tube",revolved,booleanTube);

    stage("move-cap");
    // Move Face on the end cap of each route.
    auto moveCap=[&](const QString& cell)->TopoDS_Shape {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,1,0));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),cell+": Move Face session starts");
        SI_CHECK(v.previewCommand(10),cell+": Move Face preview at 10 mm");
        commitValue(v,10);
        verdict(v,0,before,capture,leg,cell,"accept",tubeArea*10.0);
        return v.boxes_[0].shape;
    };
    const auto revolvedMoved=moveCap("Revolve Move Face end cap +10");
    importShape(v,booleanTube,"si-boolean-tube","Boolean tube");
    const auto booleanMoved=moveCap("Boolean tube Move Face end cap +10");
    compare(leg,"Revolve vs Boolean tube after Move Face",revolvedMoved,booleanMoved);

    stage("cap-and-placement-matrix");
    // P3B.2.4: the reported failure was one of the two planar end caps, so both
    // caps in both directions must be exercised on both routes. The original
    // leg only ever moved the cap furthest along the axis by +10, which is
    // exactly the direction whose material side agrees with the support axis.
    auto bandsAt=[](const TopoDS_Shape& shape,double radius) {
        std::size_t count=0;
        for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
            const BRepAdaptor_Surface surface(TopoDS::Face(it.Current()));
            if(surface.GetType()!=GeomAbs_Cylinder) continue;
            if(std::abs(surface.Cylinder().Radius()-radius)>1e-9) continue;
            ++count;
        }
        return count;
    };
    auto moveTubeFace=[&](const QString& cell,const TopoDS_Face& face,double value) {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),cell+": Move Face session starts");
        SI_CHECK(v.previewCommand(value),cell+": Move Face preview at "+
                 QString::number(value,'f',0)+" mm");
        commitValue(v,value);
        verdict(v,0,before,capture,leg,cell,"accept",tubeArea*value);
    };
    for(const auto& route:std::vector<std::pair<QString,TopoDS_Shape>>{
            {"Revolve",revolved},{"Boolean",booleanTube}}) {
        for(const auto& cap:std::vector<std::pair<QString,gp_Dir>>{
                {"+axis cap",gp_Dir(0,1,0)},{"-axis cap",gp_Dir(0,-1,0)}}) {
            for(const double value:{10.0,-10.0}) {
                importShape(v,route.second,"si-tube","Tube");
                // Qt 6.4.2 has no QString::arg(double,int,int) overload, so the
                // three-argument call is ambiguous against the integer overloads there.
                // QString::number is explicit about the double and compiles on both
                // Qt 6.4.2 (CI) and Qt 6.11.2 (local Fedora).
                const auto cell=QString("%1 Move Face %2 %3 mm")
                                    .arg(route.first)
                                    .arg(cap.first)
                                    .arg(QString::number(value,'f',0));
                moveTubeFace(cell,extremeFace(v.boxes_[0].shape,cap.second),value);
            }
        }
        // The same tube placed away from the origin and at an angle: the
        // material side must follow the instance transform, not the support.
        gp_Trsf placed; placed.SetRotation(gp_Ax1(gp_Pnt(0,0,0),gp_Dir(0,0,1)),0.5);
        gp_Trsf offset; offset.SetTranslation(gp_Vec(120,-40,75));
        placed.Multiply(offset);
        for(const auto& cap:std::vector<std::pair<QString,gp_Dir>>{
                {"+axis cap",gp_Dir(0,1,0)},{"-axis cap",gp_Dir(0,-1,0)}}) {
            importShape(v,route.second,"si-placed-tube","Placed tube",QJsonObject(),placed);
            moveTubeFace(route.first+" placed Move Face "+cap.first+" +10",
                         extremeFace(v.boxes_[0].shape,cap.second),10.0);
        }
    }

    stage("split-profile");
    // Route C: the same tube from a Revolve whose profile carries an extra
    // collinear vertex on the outer axial edge, which is the shape the reported
    // document produces: two stacked bands on one analytic carrier. The premise
    // is asserted first, then reconstruction must remove the unnecessary
    // circumferential seam instead of inheriting it.
    std::vector<Sketch::Entity> split;
    const Sketch::Point ring[]{{40,10},{60,10},{60,20},{60,30},{40,30}};
    for(int i=0;i<5;++i) {
        Sketch::Entity entity; entity.id=QString("si-revolve-split-%1").arg(i); entity.name=entity.id;
        entity.workplaneId=wp.id; entity.role=Sketch::Role::Profile;
        entity.geometry=Sketch::Segment{ring[i],ring[(i+1)%5]};
        split.push_back(entity);
    }
    {
        Sketch::Entity entity; entity.id="si-revolve-split-axis"; entity.name=entity.id;
        entity.workplaneId=wp.id; entity.role=Sketch::Role::Construction;
        entity.geometry=Sketch::InfiniteLine{{0,0},{0,1}};
        split.push_back(entity);
    }
    v.restoreConstructions({wp,axis});
    v.restoreSketchEntities(split);
    SI_CHECK(v.activateSketchWorkplane(wp.id)&&v.lookAtWorkplane(wp.id),
             "split profile Workplane activated");
    v.selectSketchEntities({split.front().id});
    {
        Capture capture(v);
        const auto before=beforeOf(v,1);
        v.startProfileRevolution();
        auto* combo=v.sweepControls_->findChild<QComboBox*>("revolutionAxis");
        auto* angle=v.sweepControls_->findChild<QLineEdit*>("revolutionAngle");
        SI_CHECK(combo&&angle,"split profile Revolve controls present");
        combo->setCurrentIndex(combo->findData("si-revolve-split-axis"));
        SI_CHECK(combo->currentData().toString()=="si-revolve-split-axis",
                 "split profile Revolve axis resolved from the sketch");
        angle->setText("360");
        SI_CHECK(v.commandSession_&&v.commandSession_->valid,
                 "Revolve 360 deg of a profile with a collinear vertex previews");
        v.confirmCommandSession();
        verdict(v,1,before,capture,leg,"Revolve 360 deg of a profile with a collinear vertex",
                "accept",tubeArea*20.0,1e-6,true);
    }
    const auto splitRevolved=v.boxes_[1].shape;
    compare(leg,"Revolve with collinear vertex vs Boolean tube",splitRevolved,booleanTube);
    SI_CHECK(bandsAt(splitRevolved,60.0)==2,
             "split profile Revolve leaves two stacked outer bands (fixture premise)");
    importShape(v,splitRevolved,"si-split-tube","Split tube");
    moveTubeFace("Revolve with collinear vertex Move Face +axis cap +10",
                 extremeFace(v.boxes_[0].shape,gp_Dir(0,1,0)),10.0);
    const auto splitMoved=v.boxes_[0].shape;
    SI_CHECK(bandsAt(splitMoved,60.0)==1,
             "unnecessary stacked cylindrical band survives Move Face reconstruction");
    SI_CHECK(bandsAt(splitMoved,40.0)==1,
             "inner carrier split during Move Face reconstruction");
    compare(leg,"Revolve with collinear vertex vs Boolean tube after Move Face",
            splitMoved,booleanMoved);
    row(leg,"Revolve with collinear vertex/cylindrical bands",
        bandsAt(splitMoved,60.0)==1&&bandsAt(splitMoved,40.0)==1?"accept":"refuse",
        QString("before=%1 after=%2/%3 faces=%4")
            .arg(bandsAt(splitRevolved,60.0)).arg(bandsAt(splitMoved,60.0))
            .arg(bandsAt(splitMoved,40.0)).arg(faceCount(splitMoved)));


    stage("rotate-face");
    // Rotate Face on the end cap, and Delete Face on the inner wall: both must
    // behave the same whichever route produced the tube.
    for(const auto& pair:std::vector<std::pair<QString,TopoDS_Shape>>{
        {"Revolve",revolved},{"Boolean",booleanTube}}) {
        importShape(v,pair.second,"si-tube","Tube");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,1,0));
        chooseFace(v,0,face);
        SI_CHECK(v.startRotateFace(0,face),QString("%1 Rotate Face end cap starts").arg(pair.first));
        v.chooseFaceRotationAxis(1);
        SI_CHECK(v.previewCommand(10),QString("%1 Rotate Face end cap preview").arg(pair.first));
        commitValue(v,10);
        verdict(v,0,before,capture,leg,QString("%1 Rotate Face end cap 10 deg").arg(pair.first),"accept",0.0);
    }
    stage("delete-face");
    // Delete Face on the inner wall closes the hole: the healed solid is the
    // full outer cylinder, so the analytic delta is the volume of the removed
    // bore. Both routes must reach the same certified material.
    for(const auto& pair:std::vector<std::pair<QString,TopoDS_Shape>>{
        {"Revolve",revolved},{"Boolean",booleanTube}}) {
        importShape(v,pair.second,"si-tube","Tube");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        chooseFace(v,0,cylindricalFaceAtRadius(v.boxes_[0].shape,40.0));
        v.deleteFace();
        commitDelete(v);
        verdict(v,0,before,capture,leg,QString("%1 Delete Face inner wall").arg(pair.first),"accept",
                std::numbers::pi*40.0*40.0*20.0);
    }
    finishLeg("revolutions");
    stage("complete");
}

// ---------------------------------------------------------------------------
// Leg 5: Boolean Cut and Fuse results.
// ---------------------------------------------------------------------------
void SourceIndependenceTest::legBooleans() {
    const QString leg="booleans";
    CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents(); v.initializeViewer();
    const auto box=BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,80,60).Shape();
    const double holeVolume=std::numbers::pi*20.0*20.0*60.0;
    const auto cutter=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(50,40,-10),gp_Dir(0,0,1)),20,80).Shape();

    // Route A: the application Boolean command on target Part 0. The command
    // appends the result in a new slot and deactivates both sources.
    NativePartState target; target.id="si-bool-target"; target.name="Box"; target.shape=box;
    NativePartState tool; tool.id="si-bool-tool"; tool.name="Cutter"; tool.shape=cutter;
    {
        NativeDocumentSnapshot snapshot; snapshot.parts={target,tool}; QString error;
        SI_CHECK(v.importDocumentSnapshot(snapshot,error),"two-Part Boolean fixture import failed");
        v.fitAll(); QApplication::processEvents();
        Capture capture(v);
        const auto before=multiBeforeOf(v);
        SI_CHECK(v.applyBoolean(CadViewport::BooleanOperation::Subtract,{0,1},0,false),"Boolean Subtract committed");
        commitMulti(v,before,capture,leg,"Boolean Subtract command",3,1,480000.0-holeVolume);
    }
    const auto commandCut=v.boxes_[activeIndex(v)].shape;

    // Route B: the same material from a direct OCCT Boolean, imported.
    const auto directCut=siCombineCut(box,cutter);
    compare(leg,"Boolean command vs direct OCCT Cut",commandCut,directCut);

    // Move Face on the top face of each route: the hole must survive identically.
    auto moveTop=[&](const QString& cell)->TopoDS_Shape {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),cell+": Move Face session starts");
        SI_CHECK(v.previewCommand(10),cell+": Move Face preview at 10 mm");
        commitValue(v,10);
        verdict(v,0,before,capture,leg,cell,"accept",(100.0*80.0-std::numbers::pi*400.0)*10.0);
        return v.boxes_[0].shape;
    };
    importShape(v,commandCut,"si-cut","Cut box");
    const auto commandCutMoved=moveTop("Boolean command Move Face top +10");
    importShape(v,directCut,"si-cut","Cut box");
    const auto directCutMoved=moveTop("direct OCCT Cut Move Face top +10");
    compare(leg,"Boolean routes after Move Face",commandCutMoved,directCutMoved);

    // Delete Face on the through-hole wall: the hole closes and the result must
    // be the plain box on both routes.
    for(const auto& pair:std::vector<std::pair<QString,TopoDS_Shape>>{
        {"Boolean command",commandCut},{"direct OCCT Cut",directCut}}) {
        importShape(v,pair.second,"si-cut","Cut box");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        chooseFace(v,0,cylindricalFaceAtRadius(v.boxes_[0].shape,20.0));
        v.deleteFace();
        commitDelete(v);
        // Deleting a through-hole wall closes the hole, so the material grows
        // by exactly the hole volume on both routes.
        verdict(v,0,before,capture,leg,QString("%1 Delete Face through-hole wall").arg(pair.first),"accept",holeVolume);
        compare(leg,QString("%1 Delete Face result is the plain box").arg(pair.first),v.boxes_[0].shape,box);
    }

    // Fuse route: a cylindrical boss added to the box.
    const auto boss=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(50,40,50),gp_Dir(0,0,1)),20,20).Shape();
    const double fuseVolume=480000.0+std::numbers::pi*20.0*20.0*10.0;
    {
        NativePartState fuseTool; fuseTool.id="si-fuse-tool"; fuseTool.name="Boss"; fuseTool.shape=boss;
        NativeDocumentSnapshot snapshot; snapshot.parts={target,fuseTool}; QString error;
        SI_CHECK(v.importDocumentSnapshot(snapshot,error),"two-Part Fuse fixture import failed");
        v.fitAll(); QApplication::processEvents();
        Capture capture(v);
        const auto before=multiBeforeOf(v);
        SI_CHECK(v.applyBoolean(CadViewport::BooleanOperation::Unite,{0,1},0,false),"Boolean Unite committed");
        commitMulti(v,before,capture,leg,"Boolean Unite command",3,1,fuseVolume);
    }
    const auto commandFuse=v.boxes_[activeIndex(v)].shape;
    const auto directFuse=siCombineFuse(box,boss);
    compare(leg,"Boolean command vs direct OCCT Fuse",commandFuse,directFuse);
    {
        importShape(v,commandFuse,"si-fuse","Fused box");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"fused boss cap Move Face starts");
        SI_CHECK(v.previewCommand(5),"fused boss cap Move Face preview");
        commitValue(v,5);
        verdict(v,0,before,capture,leg,"fused boss cap Move Face +5","accept",std::numbers::pi*400.0*5.0);
    }
    finishLeg("booleans");
}

// Drives the modal file dialog used by Save/Open, mirroring the established
// NativeDocumentSessionTest helper.
static void chooseFile(const QString& path) {
    QTimer::singleShot(50,[path] {
        for(auto* widget:QApplication::topLevelWidgets()) if(auto* dialog=qobject_cast<QFileDialog*>(widget)) {
            if(!dialog->isVisible()) continue;
            dialog->setDirectory(QFileInfo(path).absolutePath());
            dialog->selectFile(QFileInfo(path).fileName());
            if(auto* edit=dialog->findChild<QLineEdit*>("fileNameEdit")) edit->setText(QFileInfo(path).fileName());
            QTimer::singleShot(50,dialog,[dialog] { QMetaObject::invokeMethod(dialog,"accept",Qt::DirectConnection); });
            return;
        }
    });
}

// ---------------------------------------------------------------------------
// Leg 6: Synthetic native .odc Save/Open round-trips.
// ---------------------------------------------------------------------------
void SourceIndependenceTest::legPersistence() {
    const QString leg="persistence";
    QTemporaryDir temp; SI_CHECK(temp.isValid(),"temporary directory for the .odc round-trip");
    const auto path=temp.filePath("source-independence.odc");
    MainWindow window; window.resize(1400,1000); window.show(); QApplication::processEvents();
    auto& v=*window.viewport_; v.initializeViewer();

    v.addBox();
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"persistence Move Face starts");
        SI_CHECK(v.previewCommand(20),"persistence Move Face preview");
        commitValue(v,20);
        verdict(v,0,before,capture,leg,"Move Face before Save","accept",100.0*80.0*20.0);
    }
    Construction::Object wp; wp.id="si-persist-wp"; wp.name="Saved Workplane"; wp.kind=Construction::Kind::Workplane;
    v.restoreConstructions({wp});
    std::vector<Sketch::Entity> entities;
    Sketch::Entity line; line.id="si-persist-sketch"; line.name=line.id; line.workplaneId=wp.id;
    line.role=Sketch::Role::Profile; line.geometry=Sketch::Segment{{10,10},{40,10}}; entities.push_back(line);
    v.restoreSketchEntities(entities);
    const auto savedShape=v.boxes_[0].shape;
    const auto savedStamp=stampOf(savedShape);
    const auto savedId=v.boxes_[0].persistentId;
    const auto savedName=v.boxes_[0].name;
    const auto savedColor=v.boxes_[0].color;
    const auto rowsBefore=browserRows(window);

    window.documentPath_=path; window.documentDirty_=true;
    SI_CHECK(window.saveDocument(),"Save wrote the document");
    SI_CHECK(QFileInfo(path).exists()&&QFileInfo(path).size()>0,"the .odc file exists and is non-empty");
    SI_CHECK(!window.documentDirty_,"Save cleared the dirty flag");

    chooseFile(path); window.openDocument(); QApplication::processEvents();
    SI_CHECK(v.boxes_.size()==1,"Open restored exactly one Part");
    SI_CHECK(v.boxes_[0].persistentId==savedId,"Open preserved the Part UUID");
    SI_CHECK(v.boxes_[0].name==savedName&&v.boxes_[0].color==savedColor,"Open preserved name and colour");
    const bool reopenedByteIdentical=stampOf(v.boxes_[0].shape)==savedStamp;
    SI_CHECK(BRepReconstruction::equivalent(v.boxes_[0].shape,savedShape),"Open geometry is materially identical");
    SI_CHECK(occupancyMismatches(v.boxes_[0].shape,savedShape)==0,"Open occupancy grid is identical");
    SI_CHECK(v.undoStack_.empty()&&v.redoStack_.empty(),"Open reset the Undo/Redo history");
    SI_CHECK(!v.commandSession_,"Open left no pending command session");
    SI_CHECK(!window.documentDirty_,"Open left the document clean");
    SI_CHECK(browserRows(window)==rowsBefore,"Open rebuilt the browser rows");
    SI_CHECK(v.constructions_.size()==1&&v.sketchEntities_.size()==1,"Open restored construction and sketch sources");
    row(leg,"Save/Open round-trip","accept",QString("faces=%1 volume=%2 bytes=%3").arg(faceCount(v.boxes_[0].shape))
        .arg(volumeOf(v.boxes_[0].shape),0,'f',3)
        .arg(reopenedByteIdentical?"identical":"normalised by the round-trip"));

    // Direct modeling must work on the reopened Part exactly as before Save.
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"Move Face on the reopened Part starts");
        SI_CHECK(v.previewCommand(10),"Move Face on the reopened Part preview");
        commitValue(v,10);
        verdict(v,0,before,capture,leg,"Move Face after Open +10","accept",100.0*80.0*10.0);
    }
    const auto reopenedMoved=v.boxes_[0].shape;

    // The same edit on a Part imported directly, with no document at all.
    const auto bare=BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,80,80).Shape();
    importShape(v,bare,"si-bare-box","Bare box");
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"Move Face on the imported Part starts");
        SI_CHECK(v.previewCommand(10),"Move Face on the imported Part preview");
        commitValue(v,10);
        verdict(v,0,before,capture,leg,"imported Part Move Face +10","accept",100.0*80.0*10.0);
        compare(leg,"reopened Part vs freshly imported Part after Move Face",reopenedMoved,v.boxes_[0].shape);
    }

    // A second Save/Open must be idempotent.
    window.documentDirty_=true;
    SI_CHECK(window.saveDocument(),"second Save wrote the document");
    chooseFile(path); window.openDocument(); QApplication::processEvents();
    compare(leg,"Save/Open idempotence",v.boxes_[0].shape,reopenedMoved);
    window.documentDirty_=false;
    finishLeg("persistence");
}

// ---------------------------------------------------------------------------
// Leg 7: Translated and rotated Parts, duplication, reversed orientation,
// stale topology references, hidden Parts.
// ---------------------------------------------------------------------------
void SourceIndependenceTest::legTransforms() {
    const QString leg="transforms";
    CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents(); v.initializeViewer();
    gp_Trsf placement;
    placement.SetRotation(gp_Ax1(gp_Pnt(0,0,0),gp_Dir(1,2,3)),0.31);
    placement.SetTranslationPart(gp_Vec(45,-20,15));
    const auto rotatedBox=BRepBuilderAPI_Transform(BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,80,60).Shape(),placement,true).Shape();
    importShape(v,rotatedBox,"si-rotated-box","Rotated box");
    SI_CHECK(std::abs(volumeOf(v.boxes_[0].shape)-480000.0)<1e-9,"rotated Part volume preserved");

    // Move Face on the local top face of a placed Part: the analytic delta is
    // the same as for an unplaced Part.
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"placed Part Move Face starts");
        SI_CHECK(v.previewCommand(20),"placed Part Move Face preview");
        commitValue(v,20);
        verdict(v,0,before,capture,leg,"placed Part Move Face local top +20","accept",100.0*80.0*20.0);
    }
    const auto placedMoved=v.boxes_[0].shape;

    // The identical edit on an unplaced Part, compared in Part-local space.
    importShape(v,BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,80,60).Shape(),"si-plain-box","Plain box");
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"unplaced Part Move Face starts");
        SI_CHECK(v.previewCommand(20),"unplaced Part Move Face preview");
        commitValue(v,20);
        verdict(v,0,before,capture,leg,"unplaced Part Move Face top +20","accept",100.0*80.0*20.0);
        compare(leg,"placed vs unplaced Part after Move Face",
                BRepBuilderAPI_Transform(placedMoved,placement.Inverted(),true).Shape(),v.boxes_[0].shape);
    }

    // A duplicate of a placed Part must model identically. importShape replaces
    // the scene, so the placed Part is re-imported first: the copy then carries
    // the same B-Rep and only the documented 25 mm world X placement offset.
    importShape(v,rotatedBox,"si-rotated-box","Rotated box");
    v.selectParts({0}); v.duplicateSelectedParts();
    SI_CHECK(v.boxes_.size()==2&&v.boxes_[1].persistentId!=v.boxes_[0].persistentId,
             "placed Part duplicated with a new UUID");
    {
        Capture capture(v);
        const auto before=beforeOf(v,1);
        const auto face=extremeFace(v.boxes_[1].shape,gp_Dir(0,0,1));
        chooseFace(v,1,face);
        SI_CHECK(v.startMoveFace(1,face),"duplicate of a placed Part Move Face starts");
        SI_CHECK(v.previewCommand(20),"duplicate of a placed Part Move Face preview");
        commitValue(v,20);
        verdict(v,1,before,capture,leg,"duplicate of placed Part Move Face +20","accept",100.0*80.0*20.0);
        // DuplicateSelectedParts keeps the source B-Rep and offsets the copy by
        // 25 mm in world X through the Part placement, so the two local shapes
        // must be identical and the placement difference must be exactly that
        // offset. Comparing local shapes is the history-independent statement:
        // the edit result does not depend on where the Part sits in the scene.
        compare(leg,"placed Part vs its duplicate after Move Face",v.boxes_[1].shape,placedMoved);
        {
            gp_Trsf relative=v.boxes_[1].orientation;
            relative.Multiply(v.boxes_[0].orientation.Inverted());
            SI_CHECK(std::abs(relative.TranslationPart().X()-25.0)<1e-9&&
                     std::abs(relative.TranslationPart().Y())<1e-9&&std::abs(relative.TranslationPart().Z())<1e-9,
                     "the duplicate differs from its source by the documented 25 mm world X offset");
        }
    }

    // Reversed solid orientation: the reconstruction layer certifies the source
    // before it edits, and a reversed shell fails that certification, so the
    // edit is refused specifically and atomically rather than silently
    // normalising the orientation. Documented limitation of the current
    // pipeline: nothing in Save/Open produces this orientation, it is only
    // reachable through a hand-built B-Rep.
    {
        importShape(v,rotatedBox.Reversed(),"si-reversed-box","Reversed box");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(!v.startMoveFace(0,face),"reversed Part Move Face must be refused");
        verdict(v,0,before,capture,leg,"reversed Part Move Face +20","refuse",0.0,1e-6,false,
                "valid solid and shell");
    }

    // Stale topology reference: a face handle from the pre-commit shape must never
    // be offered for an edit, and must not mutate anything.
    {
        importShape(v,BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,80,60).Shape(),"si-stale-box","Stale box");
        const auto staleFace=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        {
            Capture capture(v);
            const auto before=beforeOf(v,0);
            const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
            chooseFace(v,0,face);
            SI_CHECK(v.startMoveFace(0,face),"commit before the stale reuse starts");
            SI_CHECK(v.previewCommand(10),"commit before the stale reuse preview");
            commitValue(v,10);
            verdict(v,0,before,capture,leg,"Move Face commit before stale reuse","accept",100.0*80.0*10.0);
        }
        Capture capture(v);
        const auto before=beforeOf(v,0);
        chooseFace(v,0,staleFace);
        SI_CHECK(staleSelectionKind(v)=="None","stale face yields no selection context");
        SI_CHECK(!v.startMoveFace(0,staleFace),"stale face must not start Move Face");
        verdict(v,0,before,capture,leg,"stale face Move Face reference","refuse",0.0,1e-6,false,
                "planar face that belongs to the solid");
        chooseFace(v,0,staleFace);
        v.deleteFace();
        commitDelete(v);
        verdict(v,0,before,capture,leg,"stale face Delete Face reference","refuse",0.0,1e-6,false,
                "select one or more faces first");
    }

    // A hidden Part must refuse every face edit without touching geometry.
    {
        importShape(v,BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,80,60).Shape(),"si-hidden-box","Hidden box");
        v.setPartVisible(0,false);
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        SI_CHECK(!v.startMoveFace(0,face),"hidden Part Move Face must be refused");
        // Observed behaviour: the visibility guard returns before any status
        // message, so the refusal is silent. Geometry is untouched, but the
        // user gets no feedback - recorded as a UX limitation to fix in the
        // v0.5.7 functional expansion, not papered over here.
        verdict(v,0,before,capture,leg,"hidden Part Move Face","refuse",0.0,1e-6,false,QString(),true);
        v.setPartVisible(0,true);
    }
    finishLeg("transforms");
}

// ---------------------------------------------------------------------------
// Leg 8: Unsupported and gated cases, certified as atomic refusals.
// ---------------------------------------------------------------------------
void SourceIndependenceTest::legRefusals() {
    const QString leg="refusals";
    CadViewport v; v.resize(1000,800); v.show(); QApplication::processEvents(); v.initializeViewer();

    // Pull on a planar cap of a general B-Rep Part: startPrimitivePull routes it to
    // Move Face with the invariant-cap policy disabled, so no Pull arrow exists by design
    // and the value is entered numerically instead of by arrow drag.
    {
        importShape(v,EllipticalFixture::prism(20),"si-elliptical","Elliptical prism");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        v.startPrimitivePull();
        SI_CHECK(!v.arrowVisible_,"Pull on a general B-Rep planar cap creates no arrow by design");
        SI_CHECK(v.commandSession_&&v.commandSession_->kind==CadViewport::CommandSession::Kind::MoveFace,
                 "Pull on that face starts a Move Face session");
        SI_CHECK(v.commandPanel_&&v.commandPanel_->windowTitle()==QString("Pull / Resize Preview"),
                 "the command panel keeps the Pull / Resize title");
        SI_CHECK(v.commandSession_&&!v.commandSession_->allowEllipticalCapMove,
                 "the invariant-cap policy is disabled on the Pull route");
        v.previewCommand(10);
        verdict(v,0,before,capture,leg,"Pull on an elliptical cap +10 via the Move Face route","refuse",
                0.0,1e-6,false,"adjacent support changes cross section");
    }
    // Pull on a toroidal transition: refused specifically and atomically, with no arrow.
    {
        const auto cylinder=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,0,0),gp_Dir(0,0,1)),20.0,60.0).Shape();
        const auto rim=circularEdgeAt(cylinder,20.0,60.0);
        SI_CHECK(!rim.IsNull(),"cylinder rim edge for the Pull refusal fixture");
        BRepFilletAPI_MakeFillet rimFillet(cylinder); rimFillet.Add(10.0,rim); rimFillet.Build();
        SI_CHECK(rimFillet.IsDone(),"rim Fillet for the Pull refusal fixture built");
        importShape(v,rimFillet.Shape(),"si-rim-pull","Rim filleted cylinder");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        chooseFace(v,0,faceOfType(v.boxes_[0].shape,GeomAbs_Torus));
        v.startPrimitivePull();
        verdict(v,0,before,capture,leg,"Pull on a toroidal transition","refuse");
    }
    // Rotate Face with no face selected at all.
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        v.selectParts({});
        SI_CHECK(!v.startRotateFace(0,TopoDS_Face()),"Rotate Face without a face must be refused");
        verdict(v,0,before,capture,leg,"Rotate Face without a face","refuse",0.0,1e-6,false,
                "select one supported planar face");
    }
    // Move Face with no face selected at all.
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        v.selectParts({});
        SI_CHECK(!v.startMoveFace(0,TopoDS_Face()),"Move Face without a face must be refused");
        verdict(v,0,before,capture,leg,"Move Face without a face","refuse",0.0,1e-6,false,
                "Select one member face");
    }
    // Delete Face with no face selected at all.
    {
        Capture capture(v);
        const auto before=beforeOf(v,0);
        v.selectParts({});
        v.deleteFace();
        commitDelete(v);
        verdict(v,0,before,capture,leg,"Delete Face without a face","refuse",0.0,1e-6,false,
                "select one or more faces first");
    }
    // Cancel must commit nothing after a valid preview.
    {
        importShape(v,BRepPrimAPI_MakeBox(gp_Pnt(0,0,0),100,80,60).Shape(),"si-cancel-box","Cancel box");
        Capture capture(v);
        const auto before=beforeOf(v,0);
        const auto face=extremeFace(v.boxes_[0].shape,gp_Dir(0,0,1));
        chooseFace(v,0,face);
        SI_CHECK(v.startMoveFace(0,face),"cancellable Move Face starts");
        SI_CHECK(v.previewCommand(25),"cancellable Move Face preview");
        v.cancelCommandSession();
        verdict(v,0,before,capture,leg,"Cancel after a valid Move Face preview","refuse");
    }
    finishLeg("refusals");
}

// Entry points dispatched by tests/SelectionContextTest.cpp.
void runSourceIndependencePrimitives() { SourceIndependenceTest::legPrimitives(); }
void runSourceIndependenceExtrusions() { SourceIndependenceTest::legExtrusions(); }
void runSourceIndependenceBlends() { SourceIndependenceTest::legBlends(); }
void runSourceIndependenceRevolutions() { SourceIndependenceTest::legRevolutions(); }
void runSourceIndependenceBooleans() { SourceIndependenceTest::legBooleans(); }
void runSourceIndependencePersistence() { SourceIndependenceTest::legPersistence(); }
void runSourceIndependenceTransforms() { SourceIndependenceTest::legTransforms(); }
void runSourceIndependenceRefusals() { SourceIndependenceTest::legRefusals(); }


