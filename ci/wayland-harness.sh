#!/usr/bin/env bash
# Native Wayland test environment for OpenDesigner.
#
# Starts a headless weston compositor, verifies the EGL/GLES context that a Qt
# Wayland client actually receives, then runs the given command with DISPLAY
# unset and QT_QPA_PLATFORM=wayland. Used by the ci/local-ci.sh wayland-* actions
# inside the image built from ci/Containerfile.wayland.
#
#   ci/wayland-harness.sh [--width N] [--height N] [--seat-focus] -- <command> [args...]
#
# --seat-focus additionally gives the compositor an input seat carrying keyboard
# focus, which the keyboard legs need. The headless backend has no focus source
# at all, so a Qt Wayland window never receives focus_begin: measured on weston
# 13.0.0, QGuiApplication::focusWindow() stays null and QWidget::isActiveWindow()
# stays false for the whole 4 s probe window. Qt then reaches
# QWaylandInputDevice::textInput() with no input device, which is what segfaults
# the two keyboard legs. With --seat-focus weston runs its x11 backend against a
# private Xvfb, and that backend does report focus changes, so weston assigns
# seat keyboard focus and the client window becomes active and focused.
#
# The client side is not substituted: the tests still run with DISPLAY unset,
# QT_QPA_PLATFORM=wayland and a weston Wayland socket, so only the compositor's
# own output device differs. When --seat-focus is given, a seat-focus probe must
# pass before the command is allowed to run.
#
# There is no fallback path in this script. If weston or the Qt Wayland client
# plugin is missing the run is refused with an actionable error: substituting
# Xvfb as the application's display, QT_QPA_PLATFORM=offscreen or XWayland would
# stop testing native Wayland while still looking like a pass. Under --seat-focus
# Xvfb is the compositor's output device only, never the application's display.
# See docs/LOCAL_CI.md.
set -euo pipefail

# The desktop is deliberately large: the -hidpi legs run with QT_SCALE_FACTOR=2,
# so a 1000x800 logical viewport asks the compositor for a 2000x1600 drawable.
# A 1280x1024 desktop cannot hand one out, and the leg then fails for a reason
# that has nothing to do with the code under test.
width=3840
height=2160

# Off by default: without it the compositor is started exactly as before, so
# the legs that do not type keep running against the headless backend.
seat_focus=0

while [ $# -gt 0 ]; do
    case "$1" in
        --width) width="${2:?--width needs a value}"; shift 2 ;;
        --height) height="${2:?--height needs a value}"; shift 2 ;;
        --seat-focus) seat_focus=1; shift ;;
        --) shift; break ;;
        *) break ;;
    esac
done

if [ "$#" -eq 0 ]; then
    echo "usage: ci/wayland-harness.sh [--width N] [--height N] [--seat-focus] -- <command> [args...]" >&2
    exit 2
fi

# Both halves of the native stack must exist. weston provides the compositor
# and its headless backend; qt6-wayland provides the client plugin that lets a
# Qt application open a Wayland window at all.
if ! command -v weston >/dev/null 2>&1; then
    echo "wayland-harness: weston is not installed; run this inside the image built from ci/Containerfile.wayland (ci/local-ci.sh wayland-test)." >&2
    exit 1
fi
if ! command -v qmake6 >/dev/null 2>&1; then
    echo "wayland-harness: qmake6 is not installed; the Qt 6 toolchain is missing." >&2
    exit 1
fi

qt_plugin_dir="$(qmake6 -query QT_INSTALL_PLUGINS)"
if [ ! -f "${qt_plugin_dir}/platforms/libqwayland-egl.so" ]; then
    echo "wayland-harness: Qt Wayland client plugin missing: ${qt_plugin_dir}/platforms/libqwayland-egl.so (install qt6-wayland)." >&2
    exit 1
fi

# --seat-focus needs an X server for the compositor's own output device. The
# pinned wayland image installs xvfb for exactly this reason, so a missing Xvfb
# means the image is not the one built from ci/Containerfile.wayland.
if [ "${seat_focus}" -eq 1 ] && ! command -v Xvfb >/dev/null 2>&1; then
    echo "wayland-harness: --seat-focus needs Xvfb (the xvfb package, installed by ci/Containerfile.wayland); refusing to run keyboard legs with no compositor focus source." >&2
    exit 1
fi

weston_version="$(weston --version 2>&1 | head -1)"

# A private XDG_RUNTIME_DIR keeps this compositor, its socket and its lock file
# away from any other session's, and makes the socket path predictable for Qt,
# which resolves the default wayland-0 server under XDG_RUNTIME_DIR.
runtime_dir="$(mktemp -d "${TMPDIR:-/tmp}/opendesigner-wayland.XXXXXX")"
chmod 700 "${runtime_dir}"
# weston refuses to start without XDG_RUNTIME_DIR in its own environment (measured
# on weston 13.0.0: "fatal: environment variable XDG_RUNTIME_DIR is not set"),
# and it puts its lock file there, so the variable is exported rather than only
# passed to the child.
export XDG_RUNTIME_DIR="${runtime_dir}"
wayland_socket="${runtime_dir}/wayland-0"
weston_log="${runtime_dir}/weston.log"
weston_pid=""
xvfb_log="${runtime_dir}/xvfb.log"
xvfb_pid=""
xvfb_display=""

cleanup() {
    if [ -n "${weston_pid}" ] && kill -0 "${weston_pid}" 2>/dev/null; then
        kill -TERM "${weston_pid}" 2>/dev/null || true
        wait "${weston_pid}" 2>/dev/null || true
    fi
    if [ -n "${xvfb_pid}" ] && kill -0 "${xvfb_pid}" 2>/dev/null; then
        kill -TERM "${xvfb_pid}" 2>/dev/null || true
        wait "${xvfb_pid}" 2>/dev/null || true
    fi
    if [ -n "${xvfb_display}" ]; then
        # Only the display this run selected is cleaned up: a display whose lock
        # file already existed was never selected in the first place.
        rm -f "/tmp/.X${xvfb_display#:}-lock" "/tmp/.X11-unix/X${xvfb_display#:}"
    fi
    rm -rf "${runtime_dir}"
}
trap cleanup EXIT INT TERM

if [ "${seat_focus}" -eq 1 ]; then
    # A private X display for the compositor. :90-:99 sits outside the range a
    # desktop session uses, and a display whose lock file exists is skipped, so
    # this never attaches to another session's X server.
    for candidate in $(seq 90 99); do
        if [ ! -e "/tmp/.X${candidate}-lock" ]; then
            xvfb_display=":${candidate}"
            break
        fi
    done
    if [ -z "${xvfb_display}" ]; then
        echo "wayland-harness: --seat-focus found no free X display in :90-:99." >&2
        exit 1
    fi

    Xvfb "${xvfb_display}" -screen 0 "${width}x${height}x24" >"${xvfb_log}" 2>&1 &
    xvfb_pid=$!

    xvfb_ready=0
    for _ in $(seq 1 100); do
        if [ -e "/tmp/.X11-unix/X${xvfb_display#:}" ]; then
            xvfb_ready=1
            break
        fi
        if ! kill -0 "${xvfb_pid}" 2>/dev/null; then
            break
        fi
        sleep 0.1
    done

    if [ "${xvfb_ready}" -ne 1 ]; then
        echo "wayland-harness: Xvfb did not create /tmp/.X11-unix/X${xvfb_display#:}; its log follows." >&2
        cat "${xvfb_log}" >&2
        exit 1
    fi

    # -B x11 is the backend that gives weston a focus source: it follows focus
    # changes on its own X window and turns them into seat keyboard focus, which
    # is what makes weston send focus_begin to the client window. --width/--height
    # are headless-only options this backend rejects, so the desktop comes from
    # the Xvfb screen; measured on weston 13.0.0 the x11 output stays 1024x600
    # in this build whatever the config says, and that does not clamp a client
    # window: a 1400x1000 window is still reported 1400x1000 by the client.
    DISPLAY="${xvfb_display}" weston -B x11 \
        --renderer=pixman \
        --socket="${wayland_socket}" \
        >"${weston_log}" 2>&1 &
    weston_pid=$!
else
    # -B headless selects the backend that needs no display device; --renderer=pixman
    # is required with it, because the headless backend otherwise defaults to a GL
    # renderer that still wants a GPU. Measured on weston 13.0.0: --headless alone
    # loads the drm backend and fails with "no drm device found", and --socket must
    # be passed explicitly or the compositor names its server wayland-1.
    weston -B headless \
        --renderer=pixman \
        --socket="${wayland_socket}" \
        --width="${width}" --height="${height}" \
        >"${weston_log}" 2>&1 &
    weston_pid=$!
fi

socket_ready=0
for _ in $(seq 1 100); do
    if [ -S "${wayland_socket}" ]; then
        socket_ready=1
        break
    fi
    if ! kill -0 "${weston_pid}" 2>/dev/null; then
        break
    fi
    sleep 0.1
done

if [ "${socket_ready}" -ne 1 ]; then
    echo "wayland-harness: weston did not create ${wayland_socket}; its log follows." >&2
    cat "${weston_log}" >&2
    exit 1
fi

if [ "${seat_focus}" -eq 1 ]; then
    echo "wayland compositor: weston ${weston_version} backend=x11 renderer=pixman xvfb_display=${xvfb_display} socket=${wayland_socket}"
    grep -m1 "x11 output" "${weston_log}" || true
else
    echo "wayland compositor: weston ${weston_version} backend=headless renderer=pixman socket=${wayland_socket}"
fi

# The probe is compiled at run time on purpose: it is a diagnostic of the
# environment, not a repository target, so it stays out of the quality corpus
# while still reporting the strings only a real Wayland client can read.
qt_headers="$(qmake6 -query QT_INSTALL_HEADERS)"
qt_libs="$(qmake6 -query QT_INSTALL_LIBS)"
probe_src="${runtime_dir}/glprobe.cpp"
probe_bin="${runtime_dir}/glprobe"

cat >"${probe_src}" <<'CPP'
#include <QApplication>
#include <QOpenGLWidget>
#include <QOpenGLContext>
#include <QSurfaceFormat>
#include <QTimer>

#include <EGL/egl.h>
#include <GLES2/gl2.h>

#include <cstdio>

static const char *gs(GLenum name)
{
    const GLubyte *value = glGetString(name);
    return value != nullptr ? reinterpret_cast<const char *>(value) : "(none)";
}

class Probe final : public QOpenGLWidget {
public:
    void initializeGL() override
    {
        std::printf("qt_platform=%s\n", qgetenv("QT_QPA_PLATFORM").constData());
        std::printf("display_env=%s\n",
                    qgetenv("DISPLAY").isEmpty() ? "(unset)" : qgetenv("DISPLAY").constData());
        std::printf("egl_vendor=%s\n", eglQueryString(eglGetCurrentDisplay(), EGL_VENDOR));
        std::printf("egl_version=%s\n", eglQueryString(EGL_NO_DISPLAY, EGL_VERSION));
        std::printf("egl_context=%p egl_display=%p egl_draw_surface=%p\n",
                    static_cast<void *>(eglGetCurrentContext()),
                    static_cast<void *>(eglGetCurrentDisplay()),
                    static_cast<void *>(eglGetCurrentSurface(EGL_DRAW)));
    }

    void paintGL() override
    {
        std::printf("gl_vendor=%s\n", gs(GL_VENDOR));
        std::printf("gl_renderer=%s\n", gs(GL_RENDERER));
        std::printf("gl_version=%s\n", gs(GL_VERSION));
        // There is no GL_ES_VERSION string token in the GLES headers (checked
        // /usr/include/GLES2/gl2.h and GLES3/gl3.h): the ES level is carried by
        // the GL_VERSION string, e.g. "OpenGL ES 3.0 (Mesa ...)", and the EGL
        // version line above names the EGL side of the same context.
        std::printf("fbo_id=%u fbo_status=0x%x\n",
                    defaultFramebufferObject(),
                    static_cast<unsigned>(glCheckFramebufferStatus(GL_FRAMEBUFFER)));
        std::printf("widget_size=%dx%d device_pixel_ratio=%.2f\n",
                    width(), height(), static_cast<double>(devicePixelRatio()));
        std::fflush(stdout);
    }
};

int main(int argc, char **argv)
{
    // Request an OpenGL ES 3.0 surface explicitly. Qt's default surface format
    // is platform dependent: on this pinned Qt 6.4.2 + Mesa stack the Wayland
    // platform hands a QOpenGLWidget a desktop GL 4.5 compatibility context,
    // which the OCCT TKOpenGles toolkit rejects. An explicit request makes the
    // context deterministic across Qt versions and compositors.
    QSurfaceFormat requested;
    requested.setVersion(3, 0);
    requested.setRenderableType(QSurfaceFormat::OpenGLES);
    QSurfaceFormat::setDefaultFormat(requested);

    QApplication app(argc, argv);
    Probe widget;
    widget.setWindowTitle("OpenDesigner Wayland harness probe");
    widget.move(120, 120);
    widget.resize(320, 240);
    widget.show();
    QTimer::singleShot(2000, []() { QApplication::exit(0); });
    return app.exec();
}
CPP

# The probe must reach the compositor, so it runs with the same environment the
# tests get: no DISPLAY, the wayland platform plugin, and the private runtime
# directory holding the socket.
if ! g++ -std=c++17 -fPIC "${probe_src}" -o "${probe_bin}" \
    -I"${qt_headers}" -I"${qt_headers}/QtCore" -I"${qt_headers}/QtGui" \
    -I"${qt_headers}/QtWidgets" -I"${qt_headers}/QtOpenGL" -I"${qt_headers}/QtOpenGLWidgets" \
    -L"${qt_libs}" -lQt6Widgets -lQt6Gui -lQt6Core -lQt6OpenGL -lQt6OpenGLWidgets \
    -lEGL -lGLESv2; then
    echo "wayland-harness: could not compile the GL evidence probe." >&2
    exit 1
fi

echo "wayland environment evidence:"
env -u DISPLAY QT_QPA_PLATFORM=wayland WAYLAND_DISPLAY=wayland-0 \
    XDG_RUNTIME_DIR="${runtime_dir}" "${probe_bin}" || {
    echo "wayland-harness: the GL evidence probe failed; refusing to run tests that would not have a verified EGL context." >&2
    exit 1
}

# Seat focus is verified before any test is allowed to type, so a compositor
# that cannot grant keyboard focus stops the run instead of letting the keyboard
# legs crash inside Qt. The probe opens the same window shape the keyboard legs
# use (MainWindow window; window.resize(1400, 1000)) with an editable field in
# it, and waits for the compositor to make that window the focused one.
if [ "${seat_focus}" -eq 1 ]; then
    seat_probe_src="${runtime_dir}/seatprobe.cpp"
    seat_probe_bin="${runtime_dir}/seatprobe"

    cat >"${seat_probe_src}" <<'CPP'
#include <QApplication>
#include <QLineEdit>
#include <QTimer>
#include <QGuiApplication>
#include <QWindow>

#include <cstdio>

// State is file static so the scheduled callbacks stay nullary lambdas.
static QLineEdit *field = nullptr;
static void *printed_window = nullptr;
static int printed_active = -1;
static int printed_widget = -1;
static bool decided = false;

static void report(int elapsed_ms)
{
    if (decided) {
        return;
    }

    QWindow *focused = QGuiApplication::focusWindow();
    const int active = field != nullptr && field->isActiveWindow() ? 1 : 0;
    const int widget = QApplication::focusWidget() != nullptr ? 1 : 0;

    // One line per state change, so the evidence stays readable on a compositor
    // that never focuses the window.
    if (focused != printed_window || active != printed_active || widget != printed_widget) {
        std::printf("t=%dms focus_window=%p size=%dx%d active_window=%d focus_widget=%d\n",
                    elapsed_ms,
                    static_cast<void *>(focused),
                    focused != nullptr ? focused->width() : 0,
                    focused != nullptr ? focused->height() : 0,
                    active,
                    widget);
        std::fflush(stdout);
        printed_window = focused;
        printed_active = active;
        printed_widget = widget;
    }

    if (focused != nullptr && active == 1 && widget == 1) {
        decided = true;
        std::printf("seat_focus=verified at %d ms\n", elapsed_ms);
        std::fflush(stdout);
        QApplication::exit(0);
    }
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    QWidget top;
    top.setWindowTitle("OpenDesigner seat focus probe");
    top.move(0, 0);
    top.resize(1400, 1000);

    QLineEdit edit(&top);
    field = &edit;
    edit.move(40, 40);
    edit.resize(300, 24);
    top.show();
    edit.setFocus();

    // QTimer::tick is not a public signal in Qt 6 (measured: "'tick' is not a
    // member of 'QTimer'"), so the polls are scheduled up front instead of
    // driven by a repeating timer.
    for (int i = 0; i <= 16; ++i) {
        QTimer::singleShot(250 * i, [i]() { report(250 * i); });
    }
    QTimer::singleShot(4250, []() {
        if (decided) {
            return;
        }
        decided = true;
        std::printf("seat_focus=absent after 4000 ms\n");
        std::fflush(stdout);
        QApplication::exit(1);
    });
    return app.exec();
}
CPP

    if ! g++ -std=c++17 -fPIC "${seat_probe_src}" -o "${seat_probe_bin}" \
        -I"${qt_headers}" -I"${qt_headers}/QtCore" -I"${qt_headers}/QtGui" \
        -I"${qt_headers}/QtWidgets" \
        -L"${qt_libs}" -lQt6Widgets -lQt6Gui -lQt6Core; then
        echo "wayland-harness: could not compile the seat focus probe." >&2
        exit 1
    fi

    echo "wayland seat focus evidence:"
    env -u DISPLAY QT_QPA_PLATFORM=wayland WAYLAND_DISPLAY=wayland-0 \
        XDG_RUNTIME_DIR="${runtime_dir}" "${seat_probe_bin}" || {
        echo "wayland-harness: the compositor gave no keyboard focus to a Qt Wayland window; refusing to run keyboard legs, because Qt would call QWaylandInputDevice::textInput() with no input device." >&2
        exit 1
    }
fi

echo "wayland-harness: running: $*"
status=0
env -u DISPLAY QT_QPA_PLATFORM=wayland WAYLAND_DISPLAY=wayland-0 \
    XDG_RUNTIME_DIR="${runtime_dir}" "$@"
status=$?

echo "wayland-harness: weston log:"
cat "${weston_log}"
exit "${status}"
