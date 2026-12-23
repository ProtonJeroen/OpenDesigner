#pragma once
#include <QMainWindow>
#include <QString>
class QMenu;
class QTreeWidget;
class QTreeWidgetItem;
class QAction;
class QCloseEvent;
class QComboBox;
class CadViewport;
class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
private:
    friend struct NativeDocumentSessionTest;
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
    friend struct DeletePartSessionTest;
    friend struct ActivePartSessionTest;
    friend struct WorkplaneReferenceSessionTest;
    friend struct SourceIndependenceTest;
    friend struct CommandSessionInvariantTest;
    // Construction stages, called by the constructor in the original order.
    // The structs below are wiring carriers only: the menu that created an
    // action owns it, and the stage that builds a toolbar needs the pointer
    // handed on. Nothing here changes Qt ownership or signal timing.
    struct EditMenuActions {
        QAction* undo = nullptr;
        QAction* redo = nullptr;
    };
    struct SketchMenuActions {
        QAction* editSketch = nullptr;
        QAction* normalSketch = nullptr;
        QAction* finishSketch = nullptr;
        QAction* construction2D = nullptr;
        QAction* line2D = nullptr;
        QAction* infinite2D = nullptr;
        QAction* horizontal2D = nullptr;
        QAction* vertical2D = nullptr;
        QAction* circle2D = nullptr;
        QAction* arc2D = nullptr;
        QAction* ellipse2D = nullptr;
        QAction* ellipticalArc2D = nullptr;
        QAction* overdraw = nullptr;
        QAction* trim2D = nullptr;
        QAction* extend2D = nullptr;
        QMenu* axes2D = nullptr;
        QAction* offset2D = nullptr;
        QAction* tangent2D = nullptr;
        QAction* projection2D = nullptr;
        QAction* snap2D = nullptr;
    };
    struct ModelingMenuActions {
        QAction* extrude = nullptr;
        QAction* revolve = nullptr;
        QAction* boxAction = nullptr;
        QAction* duplicateAction = nullptr;
        QAction* pullAction = nullptr;
        QAction* moveFaceAction = nullptr;
        QAction* rotateFaceAction = nullptr;
        QAction* alignFaceAction = nullptr;
        QAction* movePartAction = nullptr;
        QAction* rotatePartAction = nullptr;
        QAction* interactiveMove = nullptr;
        QAction* interactiveRotate = nullptr;
        QAction* directMove = nullptr;
    };
    struct ViewMenuActions {
        QAction* fitAction = nullptr;
        QAction* shaded = nullptr;
        QAction* wireframe = nullptr;
        QAction* show3D = nullptr;
        QAction* showWorkplanes = nullptr;
    };
    void configureWindow();
    void integrateViewport();
    void buildStructureBrowser();
    void buildFileMenu();
    EditMenuActions buildEditMenu();
    SketchMenuActions build2DModelingMenu(QMenu* model);
    void buildConstructionGeometryMenu(QMenu* model);
    ModelingMenuActions build3DModelingMenu(QMenu* model);
    ViewMenuActions buildViewMenu();
    void buildHelpMenu();
    void buildModelingToolbar(const EditMenuActions& editActions,
                              const ModelingMenuActions& modelingActions,
                              const ViewMenuActions& viewActions);
    void buildSketchToolbar(const SketchMenuActions& sketchActions);
    void connectViewportBrowserSignals();
    void connectStructureBrowserEditing();
    void connectStructureBrowserContextMenu();
    void connectStatusReporting();
    bool maybeSave();
    bool saveDocument();
    bool saveDocumentAs();
    void newDocument();
    void openDocument();
    void markDocumentDirty();
    void updateWindowTitle();
    void rebuildStructureBrowser();
    void rebuildConstructionBrowser();
    void rebuildSketchControls();
    QComboBox* sketchWorkplane_ = nullptr;
    CadViewport* viewport_ = nullptr;
    QTreeWidget* structure_ = nullptr;
    QTreeWidgetItem* root_ = nullptr;
    QTreeWidgetItem* constructionRoot_ = nullptr;
    QString documentPath_;
    bool documentDirty_ = false;
    bool documentTransition_ = false;
    QAction* saveAction_ = nullptr;
    QAction* saveAsAction_ = nullptr;
protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched,QEvent* event) override;
};
