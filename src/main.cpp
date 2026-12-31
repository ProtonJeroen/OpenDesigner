#include <QApplication>
#include <QCoreApplication>
#include <QByteArray>
#include "ApplicationVersion.h"
#include "MainWindow.h"

int main(int argc, char* argv[]) {
#if defined(Q_OS_LINUX)
#ifdef OPENDESIGNER_NATIVE_WAYLAND
    // This build links the OCCT GLES toolkit, which can only drive an EGL context,
    // and only the native Wayland back end provides one. Prefer Wayland when
    // available, without overriding an explicit choice.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") &&
        !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", QByteArray("wayland"));
    }
#else
    // OCCT's Aspect_NeutralWindow currently embeds a native X11 drawable.
    // Qt Wayland winId() is not an X11 window, resulting in X11 BadWindow.
    // Prefer XWayland when available, without overriding an explicit choice.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") &&
        !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY") &&
        !qEnvironmentVariableIsEmpty("DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", QByteArray("xcb"));
    }
#endif
#endif
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("OpenDesigner");
    QCoreApplication::setApplicationVersion(QString(OPENDESIGNER_VERSION_STRING));
    MainWindow window;
    window.show();
    return app.exec();
}
