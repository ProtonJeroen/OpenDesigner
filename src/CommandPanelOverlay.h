#pragma once
#include <QColor>
#include <QWidget>

class QPainter;
class QPaintEvent;

// The command panel used to be a raster tool window, so the window manager
// drew its opaque background, its title bar and its frame. Rehosted as an
// overlay inside the viewport there is no window manager, and a plain QWidget
// paints nothing at all: model geometry stays visible behind the labels,
// selectors and numeric fields. This module draws that surface itself.
//
// Every colour is a QPalette role of the active theme, so light and dark
// themes both stay legible and no background colour is hard-coded.
namespace CommandPanelOverlay {
QColor surfaceColor();
QColor titleColor();
QColor frameColor();
// Paints the full panel surface: background, title strip over the drag
// handle, and the border treatment the tool window used to get from the
// window manager. Exposed as a free function so a test can render it into a
// pixmap and read the pixels back.
void paintSurface(const QWidget* panel, QPainter& painter);
}

// Panel host used by CadViewport in the native-Wayland build: the embedded
// QWidget that paints the surface above.
class CommandPanelOverlayPanel final : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent* event) override;
};
