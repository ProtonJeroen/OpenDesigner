#pragma once
#include <QMainWindow>
#include <QString>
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
