// B2 regression tests: the command-session access contract.
//
// These cases pin the invariants that the session accessors make explicit:
// a handler that requires a session refuses when none is active, a session
// is replaced rather than reused across a new command, closing is idempotent,
// and a wrong-kind handler leaves the live session untouched. Geometry,
// tolerances and command semantics are covered by the existing session suites;
// this file only covers the lifecycle contract.
//
// The legs read the session through findSession() rather than through the
// optional itself, and re-acquire the handle after every call that can replace
// or disengage the session: that is the handle-lifetime rule the contract
// states, exercised here.

#include "CadViewport.h"
#include "MainWindow.h"
#include <QApplication>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QEventLoop>
#include <QTimer>
#include <stdexcept>

namespace {
void check(bool ok,const char* message) {if(!ok) throw std::runtime_error(message);}
void settle() {for(int i=0;i<3;++i) {QApplication::processEvents();QGuiApplication::sync();QEventLoop loop;QTimer::singleShot(10,&loop,&QEventLoop::quit);loop.exec();}}
void key(QWidget& widget,int code) {QKeyEvent event(QEvent::KeyPress,code,Qt::NoModifier);QApplication::sendEvent(&widget,&event);settle();}
}

struct CommandSessionInvariantTest {
    using Session = CadViewport::CommandSession;  // private nested type, reachable from this friend
    static void absentSessionRefused() {
        MainWindow window;window.show();QApplication::processEvents();settle();
        auto& v=*window.viewport_;
        check(!v.findSession(),"a fresh viewport must not carry a command session");
        const auto undo=v.undoStack_.size();
        const auto redo=v.redoStack_.size();
        const auto parts=v.boxes_.size();
        const auto sketch=v.sketchEntities_.size();
        // Every handler that requires a session must refuse it: the diagnostic
        // goes to qWarning and the model stays untouched.
        check(!v.previewCommand(1.0),"previewCommand ran without an active session");
        v.confirmCommandSession();
        check(!v.scheduleMoveNumericPreview(),"numeric preview scheduled without an active session");
        check(!v.pendingMoveNumeric_,"a refusal must not queue a numeric preview");
        check(v.consumeMoveNumericPreview(),"consume with nothing pending must stay a no-op");
        v.invalidateMoveNumericContext();
        v.cancelCommandSession();v.cancelCommandSession();
        v.closeConstructionSession(false);
        v.finishSketchEdit(false);
        check(!v.findSession() && v.undoStack_.size()==undo && v.redoStack_.size()==redo
            && v.boxes_.size()==parts && v.sketchEntities_.size()==sketch,
            "session-less handlers must refuse without touching history or the model");
    }

    static void creationReplacementAndCancellation() {
        MainWindow window;window.show();QApplication::processEvents();settle();
        auto& v=*window.viewport_;
        v.beginCommandSession(Session::Kind::Pull,{},gp_Dir(1,0,0));
        auto* engaged=v.findSession();
        check(engaged && engaged->kind==Session::Kind::Pull
            && engaged->state==Session::State::Parameters,"begin did not engage a Pull session");
        check(engaged==v.activeSession("creationReplacementAndCancellation"),
            "activeSession did not return the engaged session");
        // A new command replaces the session instead of reusing the previous one.
        v.beginCommandSession(Session::Kind::Move,{},gp_Dir(1,0,0));
        auto* replaced=v.findSession();
        check(replaced && replaced->kind==Session::Kind::Move
            && replaced->changes.empty() && replaced->state==Session::State::Parameters
            && replaced->value==0.0 && !replaced->changed,
            "replacement kept state from the previous command");
        // Escape closes the session exactly as Cancel does.
        key(v,Qt::Key_Escape);
        check(!v.findSession(),"Escape left a command session active");
        // Repeated execution: the same command started again is a fresh session.
        v.beginCommandSession(Session::Kind::Move,{},gp_Dir(1,0,0));
        auto* restarted=v.findSession();
        check(restarted && restarted->kind==Session::Kind::Move,"restart lost the session");
        v.cancelCommandSession();
        check(!v.findSession(),"cancel did not disengage the session");
        v.cancelCommandSession();
        check(!v.findSession(),"a second cancel must stay inert");
    }

    static void wrongKindLeavesSessionAlone() {
        MainWindow window;window.show();QApplication::processEvents();settle();
        auto& v=*window.viewport_;
        v.beginCommandSession(Session::Kind::Move,{},gp_Dir(1,0,0));
        // A Sketch handler must not consume or mutate a Move session.
        v.finishSketchEdit(false);
        // The handle is re-acquired after the call that could have replaced it.
        auto* live=v.findSession();
        check(live && live->kind==Session::Kind::Move
            && v.undoStack_.empty() && v.sketchEntities_.empty(),
            "a wrong-kind handler consumed or mutated the live session");
        v.cancelCommandSession();
    }

    static void closingIsIdempotent() {
        MainWindow window;window.show();QApplication::processEvents();settle();
        auto& v=*window.viewport_;
        v.startConstruction(Construction::Method::PointXYZ);
        check(v.findSession() && v.constructionPanel_,"construction session was not started");
        v.closeConstructionSession(false);
        check(!v.findSession() && !v.constructionPanel_,"the first close did not disengage the session");
        // The session is gone: a second close must not move out of an empty optional.
        v.closeConstructionSession(false);
        check(!v.findSession() && v.constructions_.empty() && v.undoStack_.empty(),
            "a repeated close must stay inert and must not commit anything");
    }
};

void runCommandSessionInvariants() {
    CommandSessionInvariantTest::absentSessionRefused();
    CommandSessionInvariantTest::creationReplacementAndCancellation();
    CommandSessionInvariantTest::wrongKindLeavesSessionAlone();
    CommandSessionInvariantTest::closingIsIdempotent();
}
