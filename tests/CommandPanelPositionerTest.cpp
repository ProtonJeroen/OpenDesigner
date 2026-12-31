#include "CommandPanelPositioner.h"
#include "CommandPanelOverlay.h"
#include "CommandPanelTestHelpers.h"
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QDockWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPointer>
#include <QEventLoop>
#include <QTimer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QImage>
#include <QPainter>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool ok,const char* message) {if(!ok) throw std::runtime_error(message);}
void settle() {for(int i=0;i<3;++i) {QApplication::processEvents();QGuiApplication::sync();QEventLoop loop;QTimer::singleShot(10,&loop,&QEventLoop::quit);loop.exec();}}
QRect bounds(QWidget& viewport) {return {viewport.mapToGlobal(QPoint()),viewport.size()};}
void inside(QWidget& viewport,QWidget& panel) {check(bounds(viewport).contains(panel.frameGeometry()),"panel frame escaped viewport");}
void anchored(QWidget& viewport,QWidget& panel) {
    CommandPanelTest::waitForInitialAnchor(panel,viewport,"standalone panel initial anchor");
    inside(viewport,panel);const auto b=bounds(viewport),p=panel.frameGeometry();
    check(std::abs((b.right()-p.right())-12)<=1 && std::abs((p.top()-b.top())-12)<=1,"initial position is not viewport upper-right +12 logical pixels");
}
void moveFrame(QWidget& panel,QPoint p) {panel.move(panel.pos()+p-panel.frameGeometry().topLeft());settle();}
void noScroll(QWidget& panel) {
    auto* scroll=panel.findChild<QScrollArea*>();check(scroll,"missing scroll wrapper");
    check(!scroll->horizontalScrollBar()->maximum() && !scroll->verticalScrollBar()->maximum(),"natural content fits but command form scrolls");
    for(auto* control:scroll->widget()->findChildren<QWidget*>()) if(control->isVisibleTo(&panel))
        check(scroll->viewport()->rect().contains(QRect(control->mapTo(scroll->viewport(),QPoint()),control->size())),"command content clipped despite available viewport space");
}
bool mouse(QWidget& widget,QEvent::Type type,QPoint global,Qt::MouseButton button,Qt::MouseButtons buttons) {
    QMouseEvent event(type,QPointF(widget.mapFromGlobal(global)),QPointF(global),button,buttons,Qt::NoModifier);return QApplication::sendEvent(&widget,&event);
}
void run() {
    QMainWindow main;auto* viewport=new QWidget;main.setCentralWidget(viewport);main.resize(1100,800);main.move(60,50);
    auto* dock=new QDockWidget("Structure",&main);dock->setWidget(new QLabel("Browser"));main.addDockWidget(Qt::LeftDockWidgetArea,dock);dock->setMinimumWidth(180);
    main.show();settle();CommandPanelPositioner helper(viewport);
    if(qEnvironmentVariableIntValue("QT_SCALE_FACTOR")==2) check(viewport->devicePixelRatioF()>=1.9,"HiDPI test did not activate device scaling");
    QWidget panel(viewport,Qt::Tool|Qt::FramelessWindowHint);panel.setWindowTitle("Modeling Preview");
    auto* layout=new QVBoxLayout(&panel);auto* edit=new QLineEdit;edit->setText("12.5");layout->addWidget(edit);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    helper.manage(&panel,true);helper.show(&panel);settle();anchored(*viewport,panel);noScroll(panel);
    check(panel.findChild<QScrollArea*>() && panel.isAncestorOf(edit),"wrapper lost original controls");
    panel.activateWindow();edit->setFocus();
    for(int i=0;i<50 && QApplication::focusWidget()!=edit;++i) {QEventLoop loop;QTimer::singleShot(10,&loop,&QEventLoop::quit);loop.exec();}
    auto* focus=QApplication::focusWidget();check(focus==edit,"numeric input did not acquire focus");
    auto* handle=panel.findChild<QLabel*>("commandPanelDragHandle");check(handle,"frameless panel has no drag handle");
    const auto start=handle->mapToGlobal(handle->rect().center());const auto expected=panel.frameGeometry().topLeft()+QPoint(-200,80);
    mouse(*handle,QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::LeftButton);
    mouse(*handle,QEvent::MouseMove,start+QPoint(-200,80),Qt::NoButton,Qt::LeftButton);
    mouse(*handle,QEvent::MouseButtonRelease,start+QPoint(-200,80),Qt::LeftButton,Qt::NoButton);settle();
    check(panel.frameGeometry().topLeft()==expected,"drag handle did not move frame by pointer delta");
    for(int i=0;i<5;++i) {edit->setText(QString::number(100+i));helper.show(&panel);settle();}
    check(panel.frameGeometry().topLeft()==expected && QApplication::focusWidget()==focus,"preview/show reset dragged panel or stole focus");
    // A user position near the border is valid; the default margin must not
    // pull an already visible, manually placed panel away from the border.
    const auto border=bounds(*viewport).topLeft()+QPoint(2,3);moveFrame(panel,border);helper.update();settle();
    check(panel.frameGeometry().topLeft()==border,"visible manual position was unnecessarily moved");
    auto* dynamic=new QLabel("Expanded parameters");dynamic->setMinimumHeight(160);layout->addWidget(dynamic);settle();inside(*viewport,panel);noScroll(panel);
    check(panel.frameGeometry().topLeft()==border,"parameter growth reset manual position");
    const auto grown=panel.size();dynamic->hide();settle();noScroll(panel);
    check(panel.height()<grown.height(),"hidden parameters retained an obsolete natural height");
    dynamic->show();settle();noScroll(panel);check(panel.size()==grown,"repeated content changes altered natural size");
    const auto originalFont=panel.font();auto largeFont=originalFont;largeFont.setPointSizeF(18);panel.setFont(largeFont);settle();noScroll(panel);
    check(panel.width()>grown.width(),"font change did not recompute natural input width");
    panel.setFont(originalFont);settle();noScroll(panel);check(panel.size()==grown,"font restoration retained stale form dimensions");
    const auto relative=panel.frameGeometry().topLeft()-bounds(*viewport).topLeft();main.move(main.pos()+QPoint(30,20));settle();
    check(panel.frameGeometry().topLeft()-bounds(*viewport).topLeft()==relative,"parent move changed viewport-relative user position");
    dock->hide();settle();inside(*viewport,panel);dock->show();settle();inside(*viewport,panel);
    moveFrame(panel,bounds(*viewport).bottomRight()-QPoint(100,100));inside(*viewport,panel);
    main.resize(720,500);settle();inside(*viewport,panel);
    panel.hide();helper.show(&panel);settle();anchored(*viewport,panel);
    // Overflow both axes at 210x150, but fit a 1920x1080 screen at DPR 2
    // when restored. A window manager may cap a top-level 1000x1000 request.
    QWidget small;small.resize(210,150);small.move(20,20);small.show();settle();CommandPanelPositioner tiny(&small);
    QDialog large(&small,Qt::Tool);auto* largeLayout=new QVBoxLayout(&large);
    auto* wide=new QLineEdit;wide->setMinimumWidth(350);largeLayout->addWidget(wide);
    auto* tall=new QLabel("Long form");tall->setMinimumHeight(350);largeLayout->addWidget(tall);
    auto* confirm=new QPushButton("OK");largeLayout->addWidget(confirm);tiny.show(&large);settle();anchored(small,large);
    // Native decorations and the WM's initial configure arrive asynchronously.
    // Further event processing must preserve the frame's exact default anchor.
    for(int i=0;i<3;++i) {settle();anchored(small,large);}
    auto* scroll=large.findChild<QScrollArea*>();check(scroll && scroll->horizontalScrollBar()->maximum()>0 && scroll->verticalScrollBar()->maximum()>0,"oversized content has no reachable scroll ranges");
    scroll->ensureWidgetVisible(confirm);settle();check(scroll->verticalScrollBar()->value()>0,"bottom controls cannot be reached");
    // Constrained sizes must never become the next natural-size measurement.
    small.resize(1000,1000);settle();noScroll(large);const auto natural=large.size();
    for(int i=0;i<3;++i) {small.resize(210,150);settle();inside(small,large);small.resize(1000,1000);settle();noScroll(large);check(large.size()==natural,"viewport shrink/restore ratcheted natural size down");}
    // One-dimensional overflow must not introduce an unnecessary second bar.
    const auto decorations=large.frameGeometry().size()-large.size();
    small.resize(natural.width()+decorations.width()+24+40,200);settle();inside(small,large);
    check(scroll->verticalScrollBar()->maximum()>0 && !scroll->horizontalScrollBar()->maximum(),"vertical overflow unnecessarily introduced horizontal scrolling");
    const auto manual=bounds(small).topLeft()+QPoint(3,4);moveFrame(large,manual);
    for(int i=0;i<3;++i) {tiny.show(&large);settle();check(large.frameGeometry().topLeft()==manual,"native decorated panel reset manual position");}
    large.hide();tiny.show(&large);settle();anchored(small,large);
    // Only explicitly registered nonmodal Tool windows are affected.
    QDialog modal(viewport);modal.setModal(true);modal.resize(150,100);modal.move(100,100);const auto modalPos=modal.pos();
    helper.manage(&modal);helper.update();check(!modal.findChild<QScrollArea*>() && modal.pos()==modalPos,"modal dialog was wrapped/repositioned");
    QMenu menu;menu.addAction("Fit All");helper.manage(&menu);check(!menu.findChild<QScrollArea*>(),"context menu was registered");
    auto* transient=new QDialog(viewport,Qt::Tool);transient->setLayout(new QVBoxLayout);helper.show(transient);settle();delete transient;helper.update();settle();
    panel.hide();large.hide();main.hide();small.hide();
}
// The embedded panel has no window manager to fill it, so a plain QWidget
// left model geometry visible behind the labels and the numeric fields. The
// overlay panel must paint an opaque surface whose colours all come from the
// active theme palette, including the title area and the border treatment the
// tool window used to get from the window manager.
void runSurface() {
    QWidget host;
    CommandPanelOverlayPanel panel(&host);
    auto* layout=new QVBoxLayout(&panel);
    auto* handle=new QLabel(QStringLiteral("Move Face Preview"),&panel);
    handle->setObjectName(QStringLiteral("commandPanelDragHandle"));
    layout->addWidget(handle);
    auto* edit=new QLineEdit;edit->setText(QStringLiteral("12.5"));layout->addWidget(edit);
    panel.resize(240,160);settle();
    const auto handleRect=handle->rect();
    check(handleRect.top()>=0 && handleRect.bottom()<panel.height()/2 && handleRect.height()>0,"overlay title row is not the panel's top row");
    const QColor sentinel(255,0,255);
    const auto light=QApplication::palette();
    const auto windowLight=light.color(QPalette::Window).rgba();
    const auto render=[&]{
        QImage surface(panel.size(),QImage::Format_ARGB32);surface.fill(sentinel);
        QPainter painter(&surface);
        CommandPanelOverlay::paintSurface(&panel,painter);
        painter.end();
        return surface;
    };
    const auto centre=QPoint(panel.width()/2,panel.height()-8);
    const auto surface=render();
    check(surface.pixel(centre)==windowLight,"overlay background is not the theme window colour");
    // Nothing may stay transparent inside the panel: model geometry behind it
    // must never reach the labels or the controls.
    for(int y=1;y<panel.height();y+=4)for(int x=1;x<panel.width();x+=4)
        check(surface.pixel(x,y)!=sentinel.rgba(),"overlay background left a transparent hole");
    const auto title=handle->rect();
    check(surface.pixel(title.center())!=windowLight,"title area kept the plain surface colour");
    check(surface.pixel(2,title.y())!=windowLight && surface.pixel(panel.width()-3,title.y())!=windowLight,"title band does not span the panel width");
    for(int x=0;x<panel.width();x+=5) {
        check(surface.pixel(x,0)!=sentinel.rgba(),"top border missing");
        check(surface.pixel(x,panel.height()-1)!=sentinel.rgba(),"bottom border missing");
    }
    for(int y=0;y<panel.height();y+=5) {
        check(surface.pixel(0,y)!=sentinel.rgba(),"left border missing");
        check(surface.pixel(panel.width()-1,y)!=sentinel.rgba(),"right border missing");
    }
    // A dark theme must recolour the surface: every colour is a palette role,
    // so light and dark themes are both supported without hard-coded values.
    QPalette dark=light;
    dark.setColor(QPalette::Window,QColor(28,28,32));
    dark.setColor(QPalette::WindowText,QColor(232,232,232));
    dark.setColor(QPalette::Highlight,QColor(64,120,200));
    QApplication::setPalette(dark);
    const auto darkSurface=render();
    check(darkSurface.pixel(centre)==QColor(28,28,32).rgba(),"overlay background ignored the dark theme");
    check(darkSurface.pixel(centre)!=surface.pixel(centre),"overlay surface does not follow the theme");
    QApplication::setPalette(light);
    panel.hide();
}

// The native Wayland command panel is not a tool window: it is embedded in the
// viewport, so the compositor neither places nor decorates it and cannot drag
// it. The positioner must anchor, clamp and drag it in the viewport's own
// coordinate space, from ordinary mouse events and without grabbing the mouse.
void anchoredOverlay(QWidget& viewport,QWidget& panel) {
    CommandPanelTest::waitForInitialAnchor(panel,viewport,"embedded panel initial anchor");
    const auto b=bounds(viewport),p=CommandPanelTest::globalFrame(panel);
    check(b.contains(p),"embedded panel frame escaped viewport");
    check(std::abs((b.right()-p.right())-12)<=1 && std::abs((p.top()-b.top())-12)<=1,
        "embedded panel initial position is not viewport upper-right +12 logical pixels");
}
void runOverlay() {
    QMainWindow main;auto* viewport=new QWidget;main.setCentralWidget(viewport);main.resize(900,700);main.move(80,60);
    main.show();settle();CommandPanelPositioner helper(viewport);
    QWidget panel(viewport);
    check(!panel.isWindow() && panel.parentWidget()==viewport,"embedded panel is not a child of the viewport");
    auto* layout=new QVBoxLayout(&panel);auto* edit=new QLineEdit;edit->setText("12.5");layout->addWidget(edit);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    helper.manage(&panel,true);helper.setTitle(&panel,"Move Face Preview");helper.show(&panel);settle();
    anchoredOverlay(*viewport,panel);noScroll(panel);
    check(panel.findChild<QScrollArea*>() && panel.isAncestorOf(edit),"wrapper lost original controls");
    auto* handle=panel.findChild<QLabel*>("commandPanelDragHandle");check(handle,"embedded panel has no drag handle");
    check(handle->text()==QString("Move Face Preview"),"embedded panel handle does not carry the command name");
    // Xvfb has no window manager to activate the host window, so a programmatic
    // setFocus() is dropped until the window is made active. The standalone
    // section above does the same before its focus contract.
    main.activateWindow();
    edit->setFocus();
    for(int i=0;i<50 && QApplication::focusWidget()!=edit;++i) {QEventLoop loop;QTimer::singleShot(10,&loop,&QEventLoop::quit);loop.exec();}
    check(QApplication::focusWidget()==edit,"embedded panel numeric input did not acquire focus");
    const auto start=handle->mapToGlobal(handle->rect().center());
    mouse(*handle,QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::LeftButton);
    check(!QWidget::mouseGrabber(),"embedded panel drag grabbed the mouse");
    // The frame clamps at the viewport edge, so the pointer leaves the panel
    // and travels over the viewport. The same gesture must keep following it
    // there, and must not reach the viewport as selection or navigation.
    const bool swallowed=mouse(*viewport,QEvent::MouseMove,start+QPoint(-1000,-1000),Qt::NoButton,Qt::LeftButton);
    check(swallowed,"drag gesture over the viewport reached the viewport");
    mouse(*handle,QEvent::MouseButtonRelease,start+QPoint(-1000,-1000),Qt::LeftButton,Qt::NoButton);settle();
    check(!QWidget::mouseGrabber(),"embedded panel drag left the mouse grabbed");
    check(CommandPanelTest::globalFrame(panel).topLeft()==bounds(*viewport).topLeft(),
        "clamped embedded panel did not follow the pointer beyond the viewport corner");
    const auto clamped=CommandPanelTest::globalFrame(panel).topLeft();
    const auto centre=handle->mapToGlobal(handle->rect().center());
    mouse(*handle,QEvent::MouseButtonPress,centre,Qt::LeftButton,Qt::LeftButton);
    mouse(*handle,QEvent::MouseMove,centre+QPoint(120,60),Qt::NoButton,Qt::LeftButton);
    mouse(*handle,QEvent::MouseButtonRelease,centre+QPoint(120,60),Qt::LeftButton,Qt::NoButton);settle();
    check(CommandPanelTest::globalFrame(panel).topLeft()==clamped+QPoint(120,60),"drag handle did not move embedded panel by pointer delta");
    check(QApplication::focusWidget()==edit,"dragging the embedded panel stole numeric focus");
    // A shown panel keeps the user's position; only a hidden one re-anchors.
    helper.show(&panel);settle();
    check(CommandPanelTest::globalFrame(panel).topLeft()==clamped+QPoint(120,60),"show reset dragged embedded panel");
    noScroll(panel);
    main.resize(520,420);settle();
    check(bounds(*viewport).contains(CommandPanelTest::globalFrame(panel)),"resized viewport left embedded panel outside");
    auto* dynamic=new QLabel("Expanded parameters");dynamic->setMinimumHeight(160);layout->addWidget(dynamic);settle();
    check(bounds(*viewport).contains(CommandPanelTest::globalFrame(panel)),"parameter growth pushed embedded panel outside viewport");
    noScroll(panel);
    panel.hide();helper.show(&panel);settle();anchoredOverlay(*viewport,panel);
    panel.hide();main.hide();
}
}
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    // The overlay section runs first: a live Wayland compositor never grants
    // programmatic keyboard focus, so the window-mode focus check below aborts
    // the run. Running the embedded contract first keeps its positioning
    // evidence reachable in that environment.
    try {runSurface();runOverlay();run();std::cout<<"Viewport-relative placement, drag, resize, scrolling, exclusions, embedded overlay and HiDPI passed.\n";return 0;}
    catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
