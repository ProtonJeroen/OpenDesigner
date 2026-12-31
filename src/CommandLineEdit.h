#pragma once
#include <QKeyEvent>
#include <QLineEdit>

// Text input for command panels and numeric parameter fields.
//
// Qt 6.4.2's Wayland client installs a platform input-method handler whose
// input device stays null until the window has compositor input focus.
// QLineEdit::keyReleaseEvent reaches that handler for every field that is not
// read-only, so a key release delivered to one of these fields while its window
// is inactive dereferences the null device and takes down the process. The
// release is forwarded to QLineEdit only while the window is active, which is
// the state Qt's own deferred-focus machinery attaches the handler in. The
// skipped call only requests the software keyboard, which needs a focused
// window to be shown in, so no key handling is lost: key presses, editing,
// validators, textEdited and returnPressed are unaffected.
class CommandLineEdit final : public QLineEdit {
public:
    using QLineEdit::QLineEdit;

protected:
    void keyReleaseEvent(QKeyEvent* event) override
    {
        if (isActiveWindow())
            QLineEdit::keyReleaseEvent(event);
    }
};
