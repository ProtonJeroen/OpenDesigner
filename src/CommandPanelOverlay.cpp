#include "CommandPanelOverlay.h"
#include <QApplication>
#include <QLabel>
#include <QPainter>

namespace {
QColor withAlpha(QColor color,int alpha) { color.setAlpha(alpha);return color; }
}

namespace CommandPanelOverlay {

// QPalette::Window is the theme's surface colour: Fusion, Breeze and the
// dark variants all define it, and it is what the window manager used to
// fill a tool window with.
QColor surfaceColor()
{
    return QApplication::palette().color(QPalette::Window);
}

// The title strip takes the theme's selection accent at partial alpha over
// the already opaque surface, so it reads as chrome without washing out the
// label text drawn on top of it.
QColor titleColor()
{
    return withAlpha(QApplication::palette().color(QPalette::Highlight),96);
}

// The border treatment the tool window used to get from the window manager.
// Text-coloured rather than a fixed grey so it stays visible on both themes.
QColor frameColor()
{
    return withAlpha(QApplication::palette().color(QPalette::WindowText),160);
}

void paintSurface(const QWidget* panel,QPainter& painter)
{
    if(!panel)
        return;
    const QRect area=panel->rect();
    if(area.isEmpty())
        return;

    painter.setPen(Qt::NoPen);
    painter.setBrush(surfaceColor());
    painter.drawRect(area);

    // The drag handle QLabel is the panel's first layout row. A QLabel keeps
    // its preferred width inside the layout, so the title area is the whole
    // band from the panel top down to the bottom of that row, not just the
    // rect of the label itself.
    if(auto* handle=panel->findChild<QLabel*>(QStringLiteral("commandPanelDragHandle"))) {
        const auto handleRect=handle->rect();
        if(handleRect.height()>0) {
            const QRect strip(area.left(),area.top(),area.width(),handleRect.bottom()-area.top()+1);
            painter.setBrush(titleColor());
            painter.drawRect(strip);
        }
    }

    // Half-pixel inset keeps the 1px frame inside the panel bounds.
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(frameColor()));
    painter.drawRect(QRectF(area).adjusted(0.5,0.5,-0.5,-0.5));
}

}

void CommandPanelOverlayPanel::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    CommandPanelOverlay::paintSurface(this,painter);
}
