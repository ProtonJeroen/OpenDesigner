#pragma once
// Development diagnostics only. No candidate/result is returned to production.
#include <TopoDS_Shape.hxx>
#include <TopoDS_Face.hxx>
#include <memory>
#include <chrono>
#include <string>
namespace BoxShadowObservation {
struct Record {
    bool eligible=false,productionAccepted=false,disagreement=false;
    std::string shadow="Bypassed",reason;
    double previewMs=0,productionMs=0,shadowMs=0,observerMs=0;
};
// Failures are sticky until explicitly cleared; status access never allocates.
enum class Failure : unsigned {
    StorageInitialization=1U, Construction=2U, Observation=4U, Reporting=8U,
    InvalidOffset=16U, Publication=32U, Delivery=64U, Read=128U
};
struct Status { unsigned failures=0,completed=0; bool available=false; };
Status status() noexcept;
void clearFailures() noexcept;
// A failed read leaves output untouched. No retained B-Rep or revision cache.
bool last(Record& output) noexcept;
unsigned count() noexcept;
class Trace {
    struct State;std::unique_ptr<State> state;
public:
    Trace(const TopoDS_Shape& source,const TopoDS_Face& selected,bool operationScope,std::chrono::steady_clock::time_point started) noexcept;
    ~Trace() noexcept;
    void observe(const TopoDS_Shape& source,const TopoDS_Face& selected,double delta,
                 const TopoDS_Shape& result,bool sourceBindingCurrent) noexcept;
};
}
