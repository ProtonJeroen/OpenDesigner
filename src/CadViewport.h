#pragma once
#include <functional>
#include "EdgeBlendFeatures.h"
#include <QWidget>
#include <QByteArray>
#include <QPointer>
#include <QPoint>
#include <QColor>
#include <QJsonObject>
#include <QJsonArray>
#include <memory>
#include <optional>
class QLineEdit;
class QTimer;
class QCheckBox;
class QVBoxLayout;
class QFormLayout;
class CommandPanelPositioner;
class QDialogButtonBox;
class QShortcut;
class QAction;
class QMenu;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QContextMenuEvent;
#include <AIS_InteractiveContext.hxx>
#include <AIS_Shape.hxx>
#include <AIS_TextLabel.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Trsf.hxx>
#include <gp_Ax1.hxx>
#include <gp_Pln.hxx>
#include <V3d_Viewer.hxx>
#include <V3d_View.hxx>
#include <Aspect_DisplayConnection.hxx>
#ifdef OPENDESIGNER_NATIVE_WAYLAND
// Native Wayland build: Qt owns the EGL context and the framebuffer OCCT
// renders into, so the viewport needs the Qt GL widget base plus OCCT's
// context and framebuffer layer. The default build needs neither.
#include <QOpenGLWidget>
#include <QGuiApplication>
#include <QOpenGLContext>
#include <OpenGl_Context.hxx>
#include <OpenGl_FrameBuffer.hxx>
#include <Aspect_NeutralWindow.hxx>
#endif
#include <vector>
#include <array>
#include <map>
#include <QStringList>
class ConstructionPanel;
#include "NativeDocument.h"
#include "SketchDisplayBounds.h"
#include "SketchDrawingPanel.h"
#include "SketchSnapping.h"
#include "SketchOverdraw.h"
#include "SketchOverdrawPanel.h"
#include "SketchConstructionPanel.h"
#include "SketchProjectionPanel.h"
#include "SketchProjection.h"
#include "SketchProfileExtrusion.h"
#include "ModelingOperation.h"
#include "ReferenceGeometry.h"

// The rendering surface is chosen at build time, never at run time: the two
// OCCT rendering toolkits (TKOpenGl for GLX, TKOpenGles for EGL) cannot be
// linked into one application. Everything above that surface - modeling,
// selection, picking, snapping, navigation, command sessions - is identical
// in both builds.
#ifdef OPENDESIGNER_NATIVE_WAYLAND
using CadViewportBase = QOpenGLWidget;
#else
using CadViewportBase = QWidget;
#endif

class CadViewport final : public CadViewportBase {
    Q_OBJECT
public:
    explicit CadViewport(QWidget* parent = nullptr);
    bool exportDebugModel(const QString& path, QString& error, const QJsonArray& browserSelection = {}) const;
    bool exportDocumentSnapshot(NativeDocumentSnapshot& snapshot) const;
    bool importDocumentSnapshot(const NativeDocumentSnapshot& snapshot, QString& error);
    void resetDocument();
    QString activePartId() const { return activePartId_; }
    QString partId(size_t index) const;
    std::optional<size_t> partIndexForId(const QString& id) const;
    bool setActivePart(const QString& id);
    // Shared single-target adapter. Empty eligibility result means eligible.
    using TargetEligibility = std::function<QString(size_t)>;
    void beginTargetPicking(TargetEligibility eligible, std::function<void(const QString&)> accepted);
    void cancelTargetPicking();
    bool targetPicking() const { return bool(targetAccepted_); }
    QString solidTargetError(size_t index) const;
    std::optional<size_t> initialTargetPart(const TargetEligibility& eligible, QString& error) const;

    QString activeSketchWorkplane() const { return activeSketchWorkplaneId_; }
    // Activation never moves the camera (v0.5.3); use lookAtWorkplane explicitly.
    bool activateSketchWorkplane(const QString& id = {});
    void endSketchEditing();
    void lookNormalToSketch();
    // Eye on the +normal side, up = Workplane +Y, fitted to the frame. Uses the
    // given Workplane, else the active one, else the single selected one.
    bool lookAtWorkplane(const QString& id = {});
    QString lookAtWorkplaneCandidate() const;
    // v0.5.3 unified references (docs/WORKPLANE_REFERENCES.md). The model is a
    // value snapshot of current Parts, constructions and Sketch entities.
    References::Model referenceModel() const;
    bool resolveReference(const References::Target& target, References::Resolved& result, QString& error) const;
    // One picking path for every command that asks for a reference: Sketch
    // points use the Sketch snap targets and radius; then construction Points,
    // Sketch lines and Axes by screen distance; then OCCT-detected Part
    // Vertices, Edges, Faces and Workplanes.
    std::optional<References::Target> pickReference(const QPoint& pixel, const std::vector<References::Kind>& accepted, QString& error);
    // v0.5.3 view-level display settings: never stored in Parts, Undo or .odc.
    // Hidden 3D geometry keeps every CadPart::visible flag and is neither drawn
    // nor pickable; Sketches, Workplanes, Axes and Points stay available.
    void setWireframe(bool wireframe);
    bool wireframe() const { return wireframe_; }
    void setShow3DGeometry(bool show);
    bool show3DGeometry() const { return show3DGeometry_; }
    // v0.5.4 view-level Show/Hide Workplanes: Workplane frames, active rings,
    // labels and every Sketch on a Workplane are neither drawn, pickable nor
    // snap/reference sources while hidden. Construction::Object::visible and
    // Sketch::Entity::visible are untouched; not saved, not undoable. Axes and
    // Points are not Workplane geometry and stay available. Activating a
    // Workplane, Edit Sketch and creating/editing a Workplane show them again.
    void setShowWorkplanes(bool show);
    bool showWorkplanes() const { return showWorkplanes_; }
    // FaceNormal/Reference/PointToPoint give a direction (typed distance);
    // ByPoints (v0.5.4) gives the full displacement B - A without input.
    enum class MoveDirectionSource { FaceNormal, Reference, PointToPoint, ByPoints };
    // Move Face direction input; a FaceNormal source ignores references.
    bool setMoveFaceDirection(MoveDirectionSource source, const std::vector<References::Target>& references, bool reverse);
    void startSketchDrawing(Sketch::DrawTool tool, Sketch::Role role = Sketch::Role::Profile);
    void startSketchOverdraw();
    void startSketchTrim();
    void startSketchExtend();
    void editSketchCurve(bool createSpline=false,Sketch::Role role=Sketch::Role::Profile);
    void startSketchConstruction(Sketch::ConstructionTool tool);
    void startSketchProjection();
    void startProfileExtrusion();
    void startProfileRevolution();
    void startSketchAxes(bool localX,bool localY);
    void populateSketchAxesMenu(QMenu& menu);
    void setSketchSnapPixels(int pixels);
    int sketchSnapPixels() const { return sketchSnapPixels_; }
    void setSketchSnapping(bool enabled);
    bool sketchSnapping() const { return sketchSnapping_; }
    const std::vector<Sketch::Entity>& sketchEntities() const { return sketchEntities_; }
    const QStringList& sketchSelection() const { return selectedSketchIds_; }
    // Phase-1 transaction adapter for future drawing tools (complete candidate set).
    bool previewSketchEntities(const std::vector<Sketch::Entity>& entities, QString& error, bool showControls=true);
    void finishSketchEdit(bool confirm);
    void selectSketchEntities(const QStringList& ids);
    bool updateSketchEntity(const Sketch::Entity& entity, QString& error);
    bool deleteSketchEntities(const QStringList& ids, QString& error);
    void populateSketchMenu(QMenu& menu);
    const std::vector<Construction::Object>& constructionObjects() const { return constructions_; }
    const QStringList& constructionSelection() const { return selectedConstructionIds_; }
    void startConstruction(Construction::Method method,const QString& targetId = {});
    void selectConstructions(const QStringList& ids);
    bool updateConstruction(const Construction::Object& object);
    void deleteConstructions(const QStringList& ids);
    void fitConstructions(const QStringList& ids);
    void populateConstructionMenu(QMenu& menu);
    size_t partSlotCount() const { return boxes_.size(); }
    void addBox();
    void addCylinder();
    void addSphere();
    void addCone();
    void duplicateSelectedParts();
    enum class BooleanOperation { Unite, Subtract, Intersect };
    void uniteSelectedParts();
    void subtractSelectedParts();
    void intersectSelectedParts();
    bool applyBoolean(BooleanOperation operation, const std::vector<size_t>& parts,
                      std::optional<size_t> target = std::nullopt, bool keepTools = false);
    bool isPartActive(size_t index) const;
    QString partName(size_t index) const;
    void renamePart(size_t index, const QString& name);
    QColor partColor(size_t index) const;
    void setPartColor(size_t index, const QColor& color);
    void fitAll();
    void pullSelectedFace();
    void startPrimitivePull();
    void fillet();
    void chamfer();
    void moveFace();
    void rotateFace();
    void alignFace();
    void deleteFace();
    bool canDeleteParts() const;
    bool deleteParts(const std::vector<size_t>& indices);
    bool deleteSelectedParts();
    enum class SelectionMode { Face, Part };
    void setSelectionMode(SelectionMode mode);
    SelectionMode selectionMode() const { return selectionMode_; }
    void movePartAlongSelectedFace();
    void rotateSelectedPart();
    void undoPull();
    void redoPull();
    QAction* undoAction() const { return undoAction_; }
    QAction* redoAction() const { return redoAction_; }
    void setSnapStep(double stepMm);
    void setMovePartMode(bool enabled);
    void setRotateMode(bool enabled);
    void setDirectMoveMode(bool enabled);
    void setAngleSnap(double degrees);
    void selectParts(const std::vector<size_t>& indices);
    void setPartVisible(size_t index, bool visible);
    bool isPartVisible(size_t index) const;
    void fitSelection(const std::vector<size_t>& indices);
signals:
    void partCreated(const QString& name);
    void partsChanged();
    void activePartChanged();
    void partSelectionChanged(const std::vector<size_t>& indices);
    void statusMessage(const QString& message);
    void geometryOperationFailed(const QString& operation, const QString& reason);
    void selectionModeChanged(SelectionMode mode);
    void transformModesChanged(bool faceNormalMove, bool move, bool rotate);
    void documentReplaced();
    void activeSketchWorkplaneChanged(const QString& id);
    void sketchEntitiesChanged();
    void sketchSelectionChanged(const QStringList& ids);
    void constructionsChanged();
    void constructionSelectionChanged(const QStringList& ids);
    void viewModesChanged();
protected:
#ifdef OPENDESIGNER_NATIVE_WAYLAND
    // QOpenGLWidget drives the paint cycle itself: initializeGL() adopts Qt's
    // EGL context, resizeGL()/paintGL() re-wrap Qt's framebuffer before the
    // OCCT render. paintEvent(), resizeEvent() and paintEngine() are
    // deliberately not overridden in this build - QOpenGLWidget's own
    // implementations manage the framebuffer and the compositor, and shadowing
    // them would leave the widget uncomposited.
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
#else
    QPaintEngine* paintEngine() const override;
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
#endif
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;
    bool eventFilter(QObject*, QEvent*) override;
private:
    friend struct ConstructionSessionTest;
    friend struct SketchSessionTest;
    friend struct SketchDisplayBoundsSessionTest;
    friend struct WorkplaneRenderingTest;
    friend struct SketchDrawingTest;
    friend struct SketchOrthogonalLineTest;
    friend struct SketchOverdrawSessionTest;
    friend struct SketchTrimSessionTest;
    friend struct SketchExtendSessionTest;
    friend struct SketchConstructionSessionTest;
    friend struct SketchReleaseSessionTest;
    friend struct SketchPointSessionTest;
    friend struct SketchEllipseSessionTest;
    friend struct SketchAdvancedCurveSessionTest;
    friend struct SketchEllipseDrawingTest;
    friend struct CommandPanelSessionTest;
    friend struct SketchProjectionSessionTest;
    friend struct ProfileExtrusionSessionTest;
    friend struct ProfileRevolutionSessionTest;
    friend struct ActivePartSessionTest;
    friend struct CadViewportPullTest;
    friend struct NativeDocumentSessionTest;
    friend struct BooleanOperationsTest;
    friend struct MoveFaceTest;
    friend struct CylindricalMoveFaceSessionTest;
    friend struct SelectionContextTest;
    friend struct DebugModelTest;
    friend struct DeleteFaceTest;
    friend struct DeletePartSessionTest;
    friend struct EdgeBlendSessionTest;
    friend struct WorkplaneReferenceSessionTest;
    friend struct SourceIndependenceTest;
    friend struct ViewportPixelScalingTest;
    friend struct RotateFaceReferenceAxisTest;
    friend struct CommandSessionInvariantTest;
    // --- HiDPI pixel adapters (D2, docs/CROSS_SCREEN_HIDPI.md) -----------------
    // The OCCT neutral window is declared in device pixels: Qt creates the X11
    // drawable at logical size x devicePixelRatio, so every OCCT pixel value
    // (MoveTo, Convert, ConvertWithProj, Pan, Rotation, pixel tolerance) is a
    // device pixel, while Qt events, hit tolerances, snap radii and panel
    // placement stay logical. These helpers are the only place a logical<->device
    // conversion may happen; call sites must never multiply by a ratio themselves.
    static QSize deviceWindowPixelSize(const QSize& logical, qreal ratio);
    void syncViewportWindow();  // declares the OCCT window in device pixels
    // The single paint body, shared by the GLX paintEvent() and the native
    // Wayland paintGL(). Modeling, selection and navigation operations schedule
    // their repaint through requestRedraw()/requestViewerUpdate() instead of
    // drawing directly: in the native Wayland build the visible image is Qt's
    // framebuffer, which only the compositor presents during a paint, so an
    // out-of-paint draw stays invisible unless a repaint is scheduled. In the
    // default build both entry points are exactly the OCCT calls they replace.
    void renderFrame();
    void requestRedraw();
    void requestViewerUpdate();
#ifdef OPENDESIGNER_NATIVE_WAYLAND
    // Native Wayland render target lifecycle. adoptEglContext() runs once from
    // initializeGL(); syncRenderTarget() re-wraps Qt's currently bound
    // framebuffer before every OCCT render, because Qt recreates it on resize.
    void adoptEglContext();
    void syncRenderTarget();
    void resetGlStateBeforeOcct();
    void resetGlStateAfterOcct();
    Handle(OpenGl_FrameBuffer) renderTarget_;
    // The virtual OCCT window. Created with the viewer, but installed on the
    // view only in adoptEglContext(): OpenGl_Window::Create() refuses to run
    // until the driver already holds an EGL display, context and configuration.
    Handle(Aspect_NeutralWindow) eglWindow_;
    bool eglAdopted_ = false;
#endif
    qreal deviceRatio() const { return devicePixelRatioF(); }
    // Pure ratio-explicit form of every conversion, so fractional scaling can be
    // checked for 1.0/1.25/1.5/1.75/2.0 in one process (Qt 6.11 has no per-window
    // device pixel ratio setter). The member forms below are the only call-site
    // spelling and simply pass the widget's current ratio.
    static QPoint toDevicePixelAt(const QPoint& logical, qreal ratio);
    // Qt 6 reports the cursor in fractional logical pixels (QMouseEvent::position
    // on a 200% display carries half-pixel positions). A picking aim has to keep
    // that fraction: rounding to whole logical pixels moves the click by up to
    // one device pixel, and at a silhouette boundary that flips the pick from
    // the edge to the adjacent face.
    static QPoint toDevicePixelAtF(const QPointF& logical, qreal ratio);
    static QPointF fromDevicePixelAt(const QPoint& device, qreal ratio);
    static int deviceToleranceAt(double logicalPixels, qreal ratio);
    QPoint toDevicePixel(const QPoint& logical) const { return toDevicePixelAt(logical, devicePixelRatioF()); }
    QSize toDevicePixels(const QSize& logical) const { return deviceWindowPixelSize(logical, devicePixelRatioF()); }
    QPointF fromDevicePixel(const QPoint& device) const { return fromDevicePixelAt(device, devicePixelRatioF()); }
    void projectLogical(const gp_Pnt& world, double& x, double& y) const;  // world -> logical pixels
    void unprojectLogical(const QPoint& logical, double& x, double& y, double& z) const;
    void unprojectRayLogical(const QPoint& logical, double& x, double& y, double& z,
                             double& dx, double& dy, double& dz) const;  // logical pixel -> eye + ray
    double worldLengthForPixels(double logicalPixels) const;
    int devicePixelTolerance(double logicalPixels) const { return deviceToleranceAt(logicalPixels, devicePixelRatioF()); }
    void pickAt(const QPoint& logical, bool extend);  // hover/extend picking
    void pickAtF(const QPointF& logical, bool extend);  // hover pick at Qt's fractional position
    void clearHoverPick();  // MoveTo(-1,-1) sentinel, never scaled
    void panViewBy(const QPoint& logicalDelta);
    void startViewRotationAt(const QPoint& logical);
    void rotateViewTo(const QPoint& logical);
    qreal windowPixelRatio_ = 1.0;  // ratio the declared OCCT window size was built from
    struct SelectedEdge { size_t partIndex; TopoDS_Edge edge; };
    void activateAutomaticSelection(bool parts=false);
    void configureSelectionHighlights();
    void leaveEvent(QEvent*) override;
    struct SelectedFace { size_t partIndex; TopoDS_Face face; };
    struct SelectionContext {
        enum class Kind { None, Parts, Faces, Edges, Constructions, Sketches };
        Kind kind = Kind::None;
        std::vector<size_t> parts;
        std::vector<SelectedFace> faces;
        std::vector<SelectedEdge> edges;
        QStringList constructions, sketches;
    };
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    void updateHistoryActions();
    void clearHistorySelection();
    SelectionMode selectionMode_ = SelectionMode::Face;
    SelectionContext selectionContext() const;
    QMenu* createSelectionMenu(const QPoint& anchor);
    void populatePartMenu(QMenu& menu, const SelectionContext& selection);
    std::vector<size_t> partsForDeletion() const;
    void populateFaceMenu(QMenu& menu, const SelectionContext& selection, const QPoint& anchor);
    bool supportsResize(const SelectionContext& selection) const;
    void updateSelectedFaceArrow(const QPoint& point);
    struct ConeParameters {
        double bottomRadius = 40.0;
        double topRadius = 20.0;
        double height = 80.0;
        double baseOffset = 0.0;
    };
    enum class ConePullTarget { BottomDiameter, TopDiameter, BottomHeight, TopHeight };
    struct CadPart {
        enum class GeometryKind { Box, GeneralBRep };
        GeometryKind geometryKind = GeometryKind::Box;
        // Canonical local-space B-Rep. Box bounds are temporary editing metadata.
        TopoDS_Shape shape;
        EdgeBlendFeatures::State blends;
        Handle(AIS_Shape) presentation;
        std::array<double, 3> min;
        std::array<double, 3> max;
        // Original local bounds for general B-Rep; movement changes instance transform.
        std::array<double, 3> baseMin{};
        std::array<double, 3> baseMax{};
        gp_Trsf orientation;
        bool cylinderPrimitive = false;
        bool spherePrimitive = false;
        bool conePrimitive = false;
        ConeParameters cone;
        double sphereRadius = 0.0;
        double cylinderRadius = 0.0;
        double cylinderHeight = 0.0;
        double cylinderBaseOffset = 0.0;
        bool visible = true;
        bool active = true;
        QString name;
        QString persistentId;
        QColor color = QColor(211,211,211);
    };
    bool recognizePullPrimitive(CadPart& part) const;
    struct BooleanChange {
        // Source-only transactions implement Delete Part using the same stable
        // slots, full snapshots and restoration path as consumed Boolean parts.
        bool createsResult = true;
        std::vector<size_t> sources;
        std::vector<CadPart> sourceStates;
        size_t resultIndex = 0;
        CadPart resultState;
        std::vector<size_t> beforeSelection;
        // Active Part is part of the transaction: Undo restores the exact
        // identity that was active before the operation was applied, Redo
        // restores the approved post-operation one. A Delete Part transaction
        // does not restore it: removing a Part clears the reference at the
        // partsChanged boundary, and restoring the Part must not reactivate
        // it, so such a transaction sets tracksActivePart to false.
        QString activePartBefore;
        QString activePartAfter;
        bool tracksActivePart = true;
        QJsonObject debugOperation;
    };
    struct FaceChange { CadPart before, after; };
    struct ProfileSweepState {
        Construction::Object workplane;
        std::vector<Sketch::Entity> sketches;
        std::vector<CadPart> originals;
        SketchProfileBuilder::Result faces;
        QString sourceError;
        QStringList sketchSelection, constructionSelection;
        std::optional<gp_Ax1> axis;
        bool axisPicking=false;
        QString axisPartId;
        TopoDS_Shape axisRoot;
        gp_Trsf axisPlacement;
        std::optional<Construction::Object> axisConstruction;
        ModelingOperation operation=ModelingOperation::NewSolid;
        std::optional<size_t> target;
        std::shared_ptr<CadPart> after;
    };
    QWidget* sweepControls_=nullptr;
    void startProfileSweep(bool revolving);
    void createRevolutionControls(QFormLayout* form);
    void configureRevolutionPicking();
    void beginRevolutionAxisPick();
    bool chooseRevolutionAxis(const Handle(SelectMgr_EntityOwner)& owner);
    void chooseRevolutionAxisId(const QString& id);
    bool validateRevolutionAxis() const;
    void setExtrusionOperation(ModelingOperation operation);
    QString extrusionTargetError(size_t index) const;
    void pickExtrusionTarget();
    void refreshProfileSweep();
    void finishProfileSweep(bool confirm);
    void chooseExtrusionTarget(const std::vector<size_t>& indices);
    struct SketchDrawingState {
        Sketch::DrawTool tool = Sketch::DrawTool::Segment;
        Sketch::Entity candidate;
        std::vector<Sketch::Point> points;
        std::optional<Sketch::Point> cursor;
        std::optional<Sketch::SnapTarget> snap;
        std::vector<Sketch::SnapTarget> intersections;
        std::optional<double> radius, startAngle, sweep;
        Sketch::Ellipse ellipse{{},10,5,0};
        std::optional<double> ellipseStart,ellipseEnd;
        bool complete=false;
    };
    struct SketchChange { std::vector<Sketch::Entity> before, after; };
    struct SketchProjectionState {
        struct Reference {
            size_t partIndex;
            QString partId;
            TopoDS_Shape root,shape;
            gp_Trsf placement;
            Handle(SelectMgr_EntityOwner) owner;
        };
        Construction::Object workplane;
        SketchProjectionPanel::Mode mode=SketchProjectionPanel::Mode::Mixed;
        std::vector<Reference> sources;
        QStringList previousSketchSelection;
        SketchProjection::Result result;
    };
    struct SketchConstructionState {
        Sketch::ConstructionTool tool=Sketch::ConstructionTool::OffsetLine;
        Sketch::Entity candidate;
        std::vector<Sketch::CommonTangent> solutions;
        std::vector<Sketch::Geometry> lines;
        QStringList referenceHits;
        std::vector<size_t> solutionHits;
        int pickRole=0,selected=-1;
        QString error,notice;
    };
    struct SketchExtendState { QString sourceId; bool atStart=false; };
    struct SketchOverdrawState {
        struct Pick {size_t piece,from,to;Sketch::Entity profile;};
        Sketch::OverdrawGraph graph;
        std::vector<Pick> picks;
        std::vector<size_t> hits;
        std::optional<size_t> currentNode,nodeHover,hover;
        QString error,feedback;
    };
    struct ConstructionChange {
        std::vector<Construction::Object> before, after;
        std::vector<Sketch::Entity> sketchesBefore, sketchesAfter;
    };
    struct ConstructionChoice { QString key, label, objectId; Construction::Reference reference; };
    struct ConstructionSessionState {
        Construction::Request request;
        Construction::Object candidate;
        QString targetId;
        QStringList selection;
        std::vector<std::vector<ConstructionChoice>> choices;
        int pickRole = -1;
    };
    struct PullChange {
        // Optional diagnostic data; history remains authoritative for Undo/Redo.
        size_t partIndex = 0;
        std::array<double, 3> beforeMin, beforeMax;
        std::array<double, 3> afterMin, afterMax;
        gp_Trsf beforeOrientation, afterOrientation;
        TopoDS_Shape beforeShape, afterShape;
        double beforeRadius = 0.0, afterRadius = 0.0;
        double beforeHeight = 0.0, afterHeight = 0.0;
        double beforeBaseOffset = 0.0, afterBaseOffset = 0.0;
        ConeParameters beforeCone, afterCone;
        std::vector<PullChange> groupedChanges;
        std::shared_ptr<ConstructionChange> constructionChange;
        std::shared_ptr<SketchChange> sketchChange;
        std::shared_ptr<BooleanChange> booleanChange;
        std::shared_ptr<FaceChange> faceChange;
        QJsonObject debugOperation;
    };
    // Transaction state only: confirmed changes use the existing modeling history.
    enum class MoveFaceFeature { Planar, ThroughHole, Boss };
    struct CommandSession {
        enum class State { Selection, Parameters, Preview, Confirmed, Cancelled };
        enum class Kind { Move, Rotate, MoveFace, RotateFace, AlignFace, Boolean, Pull, DeleteFace, Construction, Sketch, Extrude, Revolve, Fillet, Chamfer };
        std::shared_ptr<ConstructionSessionState> construction;
        std::shared_ptr<SketchChange> sketch;
        std::vector<Sketch::Entity> sketchDisplayCandidates; // Transient view overlay, never saved/committed.
        std::shared_ptr<SketchDrawingState> drawing;
        std::shared_ptr<SketchOverdrawState> overdraw;
        std::shared_ptr<SketchExtendState> extend;
        bool trim=false; // One click-to-remove candidate in the existing Sketch transaction.
        std::shared_ptr<SketchConstructionState> lineConstruction;
        std::shared_ptr<SketchProjectionState> projection;
        std::shared_ptr<ProfileSweepState> sweep;
        State state = State::Selection;
        Kind kind = Kind::Move;
        std::vector<PullChange> changes;
        std::vector<size_t> selection;
        std::vector<Handle(SelectMgr_EntityOwner)> owners;
        gp_Pnt pivot;
        gp_Dir direction = gp_Dir(1,0,0);
        gp_Trsf delta;
        double value = 0;
        EdgeBlendFeatures::State blendSource;
        QString editBlendId;
        bool blendSupport=false;
        TopoDS_Edge edge;
        TopoDS_Face face;
        MoveFaceFeature moveFeature = MoveFaceFeature::Planar;
        gp_Dir cylinderAxisLocal = gp_Dir(0,0,1);
        bool lateralDirectionReady = false;
        bool bossTrim = false; // Extend is the visible default for each new session.
        gp_Ax1 faceAxis = gp_Ax1(gp_Pnt(0,0,0),gp_Dir(1,0,0));
        gp_Pln referencePlane = gp_Pln(gp_Pnt(0,0,0),gp_Dir(0,0,1));
        size_t referencePart = 0;
        TopoDS_Face referenceFace;
        bool hasReference = false;
        bool coplanar = true;
        bool changed = false;
        std::shared_ptr<CadPart> faceBefore;
        TopoDS_Shape candidate;
        Handle(AIS_Shape) preview;
        std::vector<Handle(AIS_Shape)> facePreviews;
        std::vector<SelectedFace> deletedFaces;
        QString geometryError;
        bool valid = true;
        BooleanOperation operation = BooleanOperation::Unite;
        std::optional<size_t> target;
        std::vector<size_t> tools, initialParts;
        bool keepTools = false, chooseTarget = false;
        std::shared_ptr<BooleanChange> booleanChange;
        // v0.5.3 Move Face direction: resolved again on every preview and OK.
        MoveDirectionSource directionSource = MoveDirectionSource::FaceNormal;
        std::vector<References::Target> directionReferences;
        bool directionReverse = false;
        bool allowEllipticalCapMove = false; // Move Face opts in; Pull keeps its existing policy.
        gp_Dir faceNormal = gp_Dir(0,0,1); // outward world normal at session start
        // P2: exact, session-only content guards; never a persistent revision ID.
        // Opt-in display-only geometry: never candidate/FaceChange/P2.
        enum class MovePreviewPhase { Idle, Provisional, Certifying, Certified, Failed, Cancelled };
        MovePreviewPhase movePreviewPhase=MovePreviewPhase::Idle;
        bool provisionalPreviewEnabled=false;
        // F2.9E.2: one session-owned provisional binding. Present from the first
        // provisional publication until full certification retires it (F2.9D.3:
        // a certified fallback, e.g. at 0 mm, keeps the rebinding owners).
        // Source identity stays in faceBefore/moveSourceSnapshot; the phase
        // stays movePreviewPhase. candidate is display-only, null whenever the
        // provisional overlay is not shown, and never enters candidate,
        // FaceChange, movePreviewCertificate, history or Save.
        struct ProvisionalBinding {
            TopoDS_Face face;        // selected Face at publication
            quint64 revision=0;      // moveNumericRevision_ of the published input
            double value=0;          // published input value
            std::vector<Handle(SelectMgr_EntityOwner)> owners; // renderer-adjusted selection
            TopoDS_Shape candidate;  // Ready Provisional::Candidate shape (shared with preview AIS)
        };
        std::optional<ProvisionalBinding> provisional;
        TopoDS_Shape provisionalCandidate() const {return provisional?provisional->candidate:TopoDS_Shape();}
        // MovePreviewPhase is a second, smaller state machine over the same record.
        // These names state the decisions the phase already encodes; they add no
        // state and change no transition.
        // A provisional Move Face session may commit only once it is valid, has
        // no provisional overlay still standing in for the candidate, and is not
        // still certifying. Non-provisional sessions are always committable.
        bool movePreviewMayCommit() const {
            if(!provisionalPreviewEnabled) return true;
            return valid && provisionalCandidate().IsNull()
                && movePreviewPhase!=MovePreviewPhase::Certifying;
        }
        // Only a provisional session tracks a failed preview: a full-path failure
        // leaves the phase alone because nothing provisional is standing in.
        void failMovePreview() { if(provisionalPreviewEnabled) movePreviewPhase=MovePreviewPhase::Failed; }
        void beginMovePreviewCertification() { if(provisionalPreviewEnabled) movePreviewPhase=MovePreviewPhase::Certifying; }
        QByteArray moveSourceSnapshot;
        bool moveSourceInvalidated=false;
        bool moveNumericContextInvalidated=false;
        struct MovePreviewCertificate {
            TopoDS_Face face;
            TopoDS_Shape candidate;
            std::shared_ptr<FaceChange> change;
            QByteArray inputs, after;
            std::vector<Handle(SelectMgr_EntityOwner)> owners;
            std::vector<size_t> selection;
        };
        std::optional<MovePreviewCertificate> movePreviewCertificate;
    };
    QString activeSketchWorkplaneId_;
    int sketchSnapPixels_ = 10;
    bool sketchSnapping_ = true;
    SketchDrawingPanel* sketchDrawingPanel_ = nullptr;
    SketchOverdrawPanel* sketchOverdrawPanel_ = nullptr;
    SketchConstructionPanel* sketchConstructionPanel_ = nullptr;
    SketchProjectionPanel* sketchProjectionPanel_ = nullptr;
    void configureSketchProjectionPicking();
    void changeSketchProjectionMode();
    bool sketchProjectionClick(const QPoint& pixel,Qt::KeyboardModifiers modifiers);
    bool captureSketchProjectionSelection();
    bool projectionReference(const Handle(SelectMgr_EntityOwner)& owner,SketchProjectionState::Reference& result) const;
    bool validateSketchProjectionSources();
    void refreshSketchProjection();
    bool confirmSketchProjection();
    void clearSketchProjectionSources();
    void closeSketchProjectionPanel();
    std::vector<Handle(AIS_Shape)> constructionLineAlternatives_;
    void refreshSketchConstruction(bool recompute=true);
    void closeSketchConstructionPanel();
    bool acceptSketchConstructionReference(const QString& id);
    bool sketchConstructionMove(const QPoint& pixel);
    bool sketchConstructionClick(const QPoint& pixel);
    Handle(AIS_Shape) overdrawHover_;
    QLabel* sketchTrimPrompt_ = nullptr;
    QLabel* sketchExtendPrompt_ = nullptr;
    QStringList sketchCurveHits(const QPoint& pixel);
    bool sketchExtendClick(const QPoint& pixel);
    bool sketchExtendMove(const QPoint& pixel);
    bool sketchTrimClick(const QPoint& pixel);
    bool sketchTrimMove(const QPoint& pixel);
    bool overdrawMove(const QPoint& pixel);
    bool overdrawClick(const QPoint& pixel);
    void chooseOverdrawPiece();
    void backOverdrawPiece();
    void newOverdrawStart();
    void refreshOverdraw();
    void closeOverdrawPanel();
    void showSketchMarker(Handle(AIS_Shape)& presentation,Sketch::Point point,const Quantity_Color& color);
    Handle(AIS_Shape) sketchSnapMarker_, sketchAnchorMarker_;
    Handle(AIS_TextLabel) sketchCursorLabel_;
    void refreshSketchPicking(bool restore3D=false);
    void stabilizeViewCamera();
    void validateActiveSketchContext();
    std::optional<Sketch::Point> sketchPlanePoint(const QPoint& pixel) const;
    bool sketchDrawingMove(const QPoint& pixel, Qt::KeyboardModifiers modifiers);
    bool sketchDrawingClick(const QPoint& pixel, Qt::KeyboardModifiers modifiers);
    void acceptSketchPoint(Sketch::Point point);
    void useSketchNumeric(bool polar);
    void backSketchPoint();
    void refreshSketchDrawing();
    void refreshSketchSplineDrawing();
    void acceptSketchEllipsePoint(Sketch::Point point);
    void useSketchEllipseNumeric();
    void refreshSketchEllipseDrawing();
    void editSketchEllipseParameters();
    void changeSketchEllipseDirection();
    void updateSketchFeedback();
    void clearSketchFeedback();
    void closeSketchDrawingPanel();
    std::vector<Sketch::Entity> sketchEntities_;
    QStringList selectedSketchIds_;
    std::map<QString,Handle(AIS_Shape)> sketchPresentations_, sketchPreviews_;
    Handle(AIS_Shape) sketchPresentation(const Sketch::Entity& entity, const Construction::Object& owner, bool preview=false, const std::vector<Sketch::Entity>* displayEntities=nullptr) const;
    void displaySketchPresentation(const Sketch::Entity& entity, const Construction::Object& owner, const Handle(AIS_Shape)& presentation, bool preview=false);
    Sketch::DisplayRectangle workplaneDisplayRectangle(const Construction::Object& owner, const std::vector<Sketch::Entity>* entities=nullptr) const;
    std::vector<gp_Pnt> constructionDisplayCorners(const Construction::Object& object) const;
    void refreshWorkplaneDisplay();
    std::map<QString,Sketch::DisplayRectangle> workplaneDisplayRectangles_;
    void rebuildSketchPresentations();
    void restoreSketchEntities(const std::vector<Sketch::Entity>& entities);
    bool sketchMousePress(const QPoint& point, Qt::KeyboardModifiers modifiers);
    bool sketchPickable(const Sketch::Entity& entity) const;
    void clearSketchSelection();
    std::vector<Construction::Object> constructions_;
    std::map<QString,Handle(AIS_Shape)> constructionPresentations_;
    std::map<QString,Handle(AIS_TextLabel)> constructionLabels_;
    Handle(AIS_TextLabel) constructionPreviewLabel_;
    std::array<int,3> constructionNameCounters_{};
    QStringList selectedConstructionIds_;
    ConstructionPanel* constructionPanel_ = nullptr;
    std::vector<Handle(AIS_Shape)> constructionHandles_;
    int constructionDragAxis_ = -1;
    QPoint constructionDragStart_;
    gp_Vec constructionDragBefore_;
    double constructionDragValue_ = 0.0, constructionLastAngle_ = 0.0, constructionAccumulatedAngle_ = 0.0;
    double constructionHandleLength_ = 30.0;
    bool constructionRotating_ = false;
    const Construction::Object* constructionObject(const QString& id) const;
    Handle(AIS_Shape) constructionPresentation(const Construction::Object& object,bool preview=false, const std::vector<Sketch::Entity>* displayEntities=nullptr) const;
    Quantity_Color workplaneColor(const QString& id) const;
    Handle(AIS_TextLabel) constructionLabel(const Construction::Object& object,bool preview=false) const;
    void updateConstructionLabels();
    void rebuildConstructionPresentations();
    void restoreConstructions(const std::vector<Construction::Object>& objects);
    bool commitConstructions(const std::vector<Construction::Object>& objects);
    bool previewConstruction();
    void closeConstructionSession(bool confirm);
    bool constructionMousePress(const QPoint& point,Qt::KeyboardModifiers modifiers);
    bool constructionMouseMove(const QPoint& point,Qt::KeyboardModifiers modifiers);
    void constructionMouseRelease();
    void chooseConstructionRole(size_t role);
    bool captureConstructionReference(const QPoint& point);
    bool acceptConstructionChoice(size_t role,const QString& key);
    void displayConstructionHandles();
    void clearConstructionHandles();
    double constructionCursorAngle(const QPoint& point) const;
    void restoreConstructionPicker();
    QJsonObject debugCommand(const CommandSession& session) const;
    std::optional<CommandSession> commandSession_;
    // --- Command-session access contract (package B2) -------------------------
    // A session exists only between engageCommandSession()/beginCommandSession()
    // and closeCommandSession(). Handlers that require one obtain it through
    // activeSession(): the accessor is the single place that states the
    // precondition, diagnoses a violation and lets the caller refuse without
    // touching the model. Handlers for which an absent session is a legal state
    // keep probing the optional directly, so the two cases stay distinguishable.
    // Never keep a session handle across a call that can cancel or re-engage:
    // re-acquire instead. See docs/REFACTORING_PLAN.md section 8.2.
    bool hasActiveSession() const { return commandSession_.has_value(); }
    [[nodiscard]] CommandSession* activeSession(const char* site);
    [[nodiscard]] const CommandSession* activeSession(const char* site) const;
    // Handlers for which an absent session is a legal state probe through
    // findSession(): no diagnostic, and the caller keeps its own no-op path.
    [[nodiscard]] CommandSession* findSession();
    [[nodiscard]] const CommandSession* findSession() const;
    [[nodiscard]] CommandSession* engageCommandSession(CommandSession::Kind kind);
    // Input scheduling only. This is never a geometry/certification cache.
    struct PendingMoveNumeric {
        quint64 revision;
        QString text;
        TopoDS_Face face;
        std::shared_ptr<CadPart> before;
        QByteArray source;
        std::vector<Handle(SelectMgr_EntityOwner)> owners;
        std::vector<size_t> selection;
    };
    bool forceCertifiedMovePreview_ = false; // lexical OK evaluation only
    QTimer* moveNumericTimer_ = nullptr;
    quint64 moveNumericRevision_ = 0;
    std::optional<PendingMoveNumeric> pendingMoveNumeric_;
    bool scheduleMoveNumericPreview();
    void stopMoveNumericPreview();
    bool consumeMoveNumericPreview();
    void invalidateMoveNumericContext();
    QWidget* commandPanel_ = nullptr;
    QString commandPanelTitle_;   // last title routed to the command panel
    QVBoxLayout* commandLayout_ = nullptr;
    CommandPanelPositioner* commandPanelPositioner_ = nullptr;
    QDialogButtonBox* commandButtons_ = nullptr;
    QShortcut* cancelDimension_ = nullptr;
    // Creates the session and returns it, so a command handler never re-reads
    // the member to obtain the session it has just started.
    CommandSession* beginCommandSession(CommandSession::Kind kind, const std::vector<size_t>& indices,
                                        const gp_Dir& direction, const gp_Pnt& pivot = gp_Pnt());
    bool previewCommand(double value);
    QCheckBox* keepBlends_ = nullptr;
    bool startEditEdgeBlend(size_t index,const TopoDS_Face& face);
    void updateEdgeBlendArrow();
    void startEdgeBlend(bool chamfer);
    bool pickEdgeBlend(const QPoint& point);
    bool adoptEdgeBlend(size_t index, const TopoDS_Edge& edge);
    bool previewEdgeBlend(double value);
    bool startMoveFace(size_t index, const TopoDS_Face& face, bool allowEllipticalCapMove = true);
    bool previewMoveFace(double value);
    QByteArray movePartSnapshot(const CadPart& part) const;
    QByteArray moveInputSnapshot(double value) const;
    bool moveSourceUnchanged() const;
    bool moveProvisionalSelectionUnchanged() const;
    void certifyMovePreview(double value);
    bool reuseMovePreview(double value);
    bool moveFaceReference(const TopoDS_Shape& shape, const TopoDS_Face& face,
                           MoveFaceFeature& feature, gp_Pnt& center, gp_Dir& axis, QString& error) const;
    void initializeCylindricalMoveControls();
    void updateCylindricalMoveParameters();
    bool presentFacePreview(const CadPart& before, bool changed, QString& error);
    Handle(AIS_Shape) createFacePreview(const CadPart& before, const TopoDS_Shape& candidate, QString& error);
    void reportGeometryFailure(const QString& operation, const QString& reason, bool popup);
    void redrawFacePreview();
    bool startRotateFace(size_t index, const TopoDS_Face& face);
    bool startAlignFace(size_t index, const TopoDS_Face& face);
    bool previewFaceTransform(double value);
    // B5 reference-axis selection. World X/Y/Z remain direction presets: their
    // direction is projected onto the face plane and the axis is positioned at
    // the face centre. An explicitly picked reference (a straight Part edge, a
    // straight Sketch line - including a Construction Line - or a construction
    // axis) is used as the resolved geometric axis: no projection, no relocation,
    // no repositioning.
    void configureFaceAxisPicking();
    void populateFaceAxisChoices();
    void armFaceAxisPicking();
    void chooseFaceRotationAxis(int choice);
    void chooseFaceRotationAxisId(const QString& id);
    void updateFaceRotationManipulator();
    bool beginFaceRotationDrag(const QPoint& point);
    double faceRotationCursorAngle(const QPoint& point) const;
    bool pickFaceRotationAxis(const QPointF& point);
    bool chooseFaceRotationAxisOwner(const Handle(SelectMgr_EntityOwner)& owner);
    bool setFaceRotationAxis(const gp_Ax1& worldAxis, QString& error);
    bool installFaceRotationAxis(const gp_Ax1& localAxis, QString& error);
    std::pair<int,int> faceAxisCandidateRank(const Handle(SelectMgr_EntityOwner)& owner) const;
    double faceAxisAimDistance(const Handle(SelectMgr_EntityOwner)& owner, const QPointF& point) const;
    QString faceAxisRefusal(const Handle(SelectMgr_EntityOwner)& owner) const;
    bool straightSketchAxisReference(const Sketch::Entity& entity) const;
    void syncFaceAxisChoice(const QString& id);
    bool pickAlignReference(const QPoint& point);
    bool beginMoveFaceDrag(const QPoint& point);
    void applyFaceState(size_t index, const CadPart& state);
    bool moveFacePicking_ = false;
    double moveFaceDragStart_ = 0;
    Handle(AIS_Shape) moveFaceArrow_;
    Handle(AIS_Shape) faceRotationManipulator_;
    QComboBox* faceAxisSelector_ = nullptr;
    QLabel* cylinderMoveLabel_ = nullptr;
    QComboBox* cylinderMoveDirection_ = nullptr;
    QDoubleSpinBox* cylinderMoveAngle_ = nullptr;
    QComboBox* cylinderBossBoundary_ = nullptr;
    QComboBox* moveDirectionSource_ = nullptr;
    QPushButton* moveDirectionPick_ = nullptr;
    QCheckBox* moveDirectionReverse_ = nullptr;
    QLabel* moveDirectionLabel_ = nullptr;
    bool moveDirectionPicking_ = false;
    bool wireframe_ = false, show3DGeometry_ = true, showWorkplanes_ = true;
    // Visible flag combined with the view-level Show/Hide Workplanes setting.
    bool constructionShown(const Construction::Object& object) const;
    int partDisplayMode() const;
    void applyViewModes();
    void initializeMoveDirectionControls();
    void updateMoveDirectionControls();
    bool pickMoveDirection(const QPoint& point);
    // length: |B - A| for ByPoints (the displacement length), else unused.
    bool moveFaceDirection(const CommandSession& session, gp_Dir& direction, double& normalFactor, QString& error, double* length = nullptr) const;
    bool moveFaceByPoints() const;
    QPushButton* moveDirectionRestart_ = nullptr;
    QComboBox* faceAlignSelector_ = nullptr;
    QLabel* faceAlignTargetLabel_ = nullptr;
    QLabel* faceAlignReferenceLabel_ = nullptr;
    bool faceAxisPicking_ = false;
    // Document id of the Sketch entity or Construction object currently
    // driving the Rotate Face axis; empty for a Part edge or a World preset.
    QString faceAxisReferenceId_;
    bool alignFacePickingReference_ = false;
    bool draggingFaceRotation_ = false;
    double faceRotationPreviousAngle_ = 0.0;
    double faceRotationAccumulatedAngle_ = 0.0;
    gp_Pnt faceRotationPivotWorld_;
    gp_Dir faceRotationAxisWorld_ = gp_Dir(0,0,1);
    double faceRotationRadius_ = 40.0;
    bool updateCommandParameter(bool reportError = true);
    void confirmCommandSession();
    void cancelCommandSession();
    void closeCommandSession(bool confirm);
    void showCommandControls(const QPoint& position);
    void showCommandPanel(QWidget* panel);
    // The command panel's title, kept here because a native Wayland panel is an
    // in-viewport overlay: QWidget::setWindowTitle on an overlay renames the
    // application window, so the title is routed to the positioner's drag handle
    // and only written to the window when the panel owns one.
    void setCommandPanelTitle(const QString& title);
    // Brings the panel to the front: activateWindow() when the panel owns a
    // window, raise() when it is embedded in the viewport.
    void raiseCommandPanel();
    void announcePartCreated(const QString& name);
    std::vector<size_t> selectedBooleanParts() const;
    void restoreBooleanChange(const BooleanChange& change, bool after);
    // Approved Boolean Active Part policy: a consumed Active Part transfers to
    // the Boolean result, a surviving Active Part stays, and no Active Part is
    // ever introduced when none was active.
    QString booleanActivePartAfter(const BooleanChange& change) const;
    void finishModelingInteraction();
    void resetModelingTools();
    void beginPullSession();
    bool previewPrimitivePull(double value);
    bool applyCylindricalFacePull(double distance);
    // Hole route of the radial Pull: classify once at Pull activation, evaluate
    // a certified resize at most once per distinct requested radius.
    void resetHolePullRoute();
    bool evaluateHolePull(double radius);
    bool pullMode_ = false;
    bool calculateBoolean(BooleanOperation operation, const std::vector<size_t>& parts,
                          std::optional<size_t> target, bool keepTools, bool previewOnly);
    QWidget* booleanControls_ = nullptr;
    void beginBooleanSession(BooleanOperation operation);
    void selectBooleanParts(const std::vector<size_t>& indices, bool toggle);
    void updateBooleanControls();
    bool previewBooleanSession();
    void commitBooleanChange(const std::shared_ptr<BooleanChange>& command);
    gp_Pnt partLocalCenter(const CadPart& part) const;
    gp_Pnt partLocalGizmoCenter(const CadPart& part) const;
    void applyPartState(size_t index, const std::array<double, 3>& min,
                        const std::array<double, 3>& max, const gp_Trsf& orientation);
    bool applyPrimitivePull(double distance);
    void restorePullChange(const PullChange& change, bool after);
    bool prepareMultiFaceDrag();
    bool applyMultiFaceDrag(double distance);
    void updateMultiFaceHighlight();
    void clearMultiFaceHighlight();
    void refreshPartSelection();
    QString activePartId_;
    TargetEligibility targetEligibility_;
    std::function<void(const QString&)> targetAccepted_;
    void refreshActivePart(bool redraw=true);
    std::optional<size_t> detectedPart(const QPoint& position);

    void applyBoxBounds(size_t index, const std::array<double, 3>& min,
                        const std::array<double, 3>& max);
    bool beginFaceDrag(const QPoint& origin);
    bool beginArrowDrag(const QPoint& origin);
    void updateFaceArrow();
    void hideFaceArrow();
    gp_Pnt coneArrowOrigin(const CadPart& part, ConePullTarget target) const;
    gp_Dir coneArrowDirection(ConePullTarget target) const;
    void displayPullArrow(Handle(AIS_Shape)& arrow, gp_Pnt origin, gp_Vec direction);
    bool pickConeArrow(const QPoint& point);
    double primitivePullStartDimension() const;
    bool primitivePullIsDiameter() const;
    QString primitivePullDimensionText() const;
    void initializeViewer();
    void updateRotationRings();
    void updateMoveAxes();
    gp_Pnt selectionCenter() const;
    gp_Pnt rotationCenter(const std::vector<size_t>& indices) const;
    gp_Pnt partWorldRotationCenter(const CadPart& part, const gp_Trsf& orientation) const;
    void setTransformSelectionMode();
    void hideMoveAxes();
    bool beginMoveAxisDrag(const QPoint& point);
    void hideRotationRings();
    bool beginRotationDrag(const QPoint& point);
    void applyRotationAngle(double angleDegrees);
    double rotationCursorAngle(const QPoint& point, int axis, const gp_Trsf& orientation) const;
    Handle(Aspect_DisplayConnection) display_;
    Handle(V3d_Viewer) viewer_;
    Handle(V3d_View) view_;
    Handle(AIS_InteractiveContext) context_;
    Handle(AIS_Shape) faceArrow_;
    std::array<Handle(AIS_Shape),4> coneArrows_;
    ConePullTarget conePullTarget_ = ConePullTarget::TopHeight;
    gp_Dir coneRadialDirection_ = gp_Dir(1,0,0);
    Handle(AIS_Shape) multiFaceHighlight_;
    size_t arrowPartIndex_ = 0;
    int arrowAxis_ = 0;
    bool arrowMax_ = true;
    bool arrowVisible_ = false;
    bool cylinderRadialArrow_ = false;
    gp_Pnt primitiveArrowOrigin_;
    gp_Dir primitiveArrowDirection_ = gp_Dir(1,0,0);
    bool primitivePullDragging_ = false;
    bool primitivePullEditing_ = false;
    bool cylindricalFacePull_ = false;
    bool bossHeightPull_ = false;
    double bossPullHeight_ = 0.0;
    TopoDS_Face cylindricalPullFace_;
    double cylindricalPullRadius_ = 0.0;
    // Phase 6B.2: the hole route of the same radial Pull. A wall certified as a
    // cylindrical through-hole resizes by exact diameter. The evaluation cache
    // holds only the last request of the current Pull session and is pinned to
    // the pre-drag B-Rep and wall it was built from, so a selection change, a
    // new drag or a committed edit invalidates it. Nothing persists across
    // sessions and no modeling feature or construction history is recorded.
    bool holeResizePull_ = false;
    TopoDS_Face holePullWall_;
    bool holePullExactInput_ = false;
    double holePullRequestedRadius_ = 0.0;
    struct HolePullEvaluation {
        bool valid = false;
        TopoDS_Shape source;
        TopoDS_Face wall;
        double radius = 0.0;
        TopoDS_Shape shape;
        QString message;
    } holePullEvaluation_;
    PullChange primitivePullBefore_;

    std::vector<CadPart> boxes_;
    std::vector<size_t> selectedPartIndices_;
    bool multiFaceDragging_ = false;
    bool multiFaceEditing_ = false;
    struct FaceDragPart {
        PullChange before;
        std::array<bool, 6> sides{};
    };
    std::vector<FaceDragPart> multiFaceParts_;
    bool batchingPartUpdates_ = false;
    bool groupRotationDragging_ = false;
    gp_Pnt groupRotationCenter_;
    std::vector<PullChange> undoStack_;
    std::vector<PullChange> redoStack_;
    QPoint previous_;
    bool rotating_ = false;
    bool panning_ = false;
    bool draggingFace_ = false;
    bool movePartMode_ = false;
    bool dragMovesPart_ = false;
    bool rotateMode_ = false;
    bool directMoveMode_ = false;
    size_t moveIndex_ = 0;
    std::array<Handle(AIS_Shape), 3> moveAxes_;
    bool draggingRotation_ = false;
    size_t rotationIndex_ = 0;
    int rotationAxis_ = 0;
    double rotationAngle_ = 0.0;
    double rotationSnap_ = 15.0;
    double rotationStartAngle_ = 0.0;
    double rotationPreviousAngle_ = 0.0;
    double rotationAccumulatedAngle_ = 0.0;
    gp_Trsf rotationBefore_;
    std::array<Handle(AIS_Shape), 3> rotationRings_;
    QLineEdit* dragDimension_ = nullptr;
    bool dimensionEditing_ = false;
    // Set only while CadViewport::eventFilter re-dispatches a key event to
    // the session's parameter field, so the re-dispatch cannot recurse.
    bool keyRoutingInProgress_ = false;
#ifdef OPENDESIGNER_NATIVE_WAYLAND
    // The panel field that last held keyboard focus. In this build every
    // parameter field lives in the viewport window, so a setFocus() on the
    // viewport can otherwise lose the field the user is typing into.
    QPointer<QLineEdit> panelInput_;
    // The field the active session takes its value from.
    QLineEdit* sessionInputField() const;
#endif
    size_t dragIndex_ = 0;
    int dragAxis_ = 0;
    bool dragMax_ = true;
    QPoint dragStart_;
    std::array<double, 3> dragMin_{}, dragMaxBounds_{};
    double dragDistance_ = 0.0;
    double dragScreenX_ = 0.0, dragScreenY_ = 0.0;
    double dragMmPerPixel_ = 0.5;
    double snapStepMm_ = 1.0;
    int partCount_ = 0;
};
