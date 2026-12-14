#include "BoxShadowObservation.h"
#include "BoxShadowObservationDetail.h"
#include "BRepTiming.h"
#include <BRepAdaptor_Surface.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepTools.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <thread>

namespace AllocationProbe {
constinit thread_local bool failing=false;
constinit thread_local unsigned blocked=0;
class Fail {
public:
    Fail() noexcept {blocked=0;failing=true;}
    ~Fail() {failing=false;}
};
}
void* operator new(std::size_t size) {
    if(AllocationProbe::failing){++AllocationProbe::blocked;throw std::bad_alloc();}
    if(void* result=std::malloc(size?size:1))return result;
    throw std::bad_alloc();
}
void operator delete(void* pointer) noexcept {std::free(pointer);}
void operator delete(void* pointer,std::size_t) noexcept {std::free(pointer);}

namespace {
namespace O=BoxShadowObservation;
void require(bool condition,const char* message) {if(!condition)throw std::runtime_error(message);}
bool failed(O::Failure failure) {return (O::status().failures&static_cast<unsigned>(failure))!=0;}
void inject(const char* fault) {
    if(fault)setenv("OPENDESIGNER_BOX_SHADOW_TEST_FAULT",fault,1);
    else unsetenv("OPENDESIGNER_BOX_SHADOW_TEST_FAULT");
}
std::string stamp(const TopoDS_Shape& shape) {std::ostringstream out;BRepTools::Write(shape,out);return out.str();}
TopoDS_Face top(const TopoDS_Shape& shape) {
    for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
        const auto face=TopoDS::Face(it.Current());BRepAdaptor_Surface surface(face);
        if(surface.GetType()==GeomAbs_Plane&&surface.Plane().Location().Z()==20.)return face;
    }
    throw std::runtime_error("missing fixture top");
}
void sample(const TopoDS_Shape& source,const TopoDS_Face& face,const TopoDS_Shape& candidate) {
    O::Trace trace(source,face,true,BRepTiming::Clock::now());
    trace.observe(source,face,5.,candidate,true);
}
class FailedBuffer : public std::streambuf {
    int_type overflow(int_type) override {return traits_type::eof();}
};
class FailedDelivery {
    FailedBuffer buffer;
    std::streambuf* previous;
    std::ios::iostate exceptions;
public:
    explicit FailedDelivery(bool throwing):previous(std::cerr.rdbuf(&buffer)),exceptions(std::cerr.exceptions()) {
        std::cerr.exceptions(throwing?std::ios::badbit:std::ios::goodbit);
    }
    ~FailedDelivery() {
        std::cerr.exceptions(std::ios::goodbit);std::cerr.clear();std::cerr.rdbuf(previous);std::cerr.exceptions(exceptions);
    }
};
}
int main() {
    try {
        setenv("OPENDESIGNER_BOX_SHADOW","1",1);inject(nullptr);
        const TopoDS_Shape source=BRepPrimAPI_MakeBox(40,30,20).Shape();
        const auto face=top(source);const TopoDS_Shape candidate=BRepPrimAPI_MakeBox(40,30,25).Shape();
        const auto before=stamp(source);const auto candidateBefore=stamp(candidate);
        sample(source,face,candidate);
        O::Record output;require(O::last(output)&&output.shadow=="Certified"&&output.productionAccepted,"normal sample");
        require(O::status().available&&O::status().failures==0,"normal status");
        const auto initial=O::count();

        // True allocation denial: the catch/status path must not allocate again.
        O::clearFailures();
        {
            AllocationProbe::Fail allocations;
            {O::Trace trace(source,face,true,BRepTiming::Clock::now());}
            require(failed(O::Failure::Construction)&&!O::status().available,"allocation-free construction status");
            require(AllocationProbe::blocked==1&&O::count()==initial,"construction fallback allocated");
        }
        require(!BRepTiming::enabled&&!BRepTiming::detailed,"constructor allocation failure timing restoration");

        // Inject after changing timing flags, including a borrowed timing session.
        for(bool borrowed:{false,true}) {
            BRepTiming::enabled=borrowed;BRepTiming::detailed=false;
            BRepTiming::stats["existing"]={7,1.,1.};
            O::clearFailures();inject("construction");
            {O::Trace trace(source,face,true,BRepTiming::Clock::now());}
            inject(nullptr);
            require(failed(O::Failure::Construction)&&BRepTiming::enabled==borrowed&&!BRepTiming::detailed,"constructor timing restoration");
            if(borrowed)require(BRepTiming::stats.at("existing").calls==7,"borrowed diagnostics lost");
            BRepTiming::enabled=false;BRepTiming::reset();
        }

        // Observation catch must not attempt any further allocation for failure reporting.
        O::clearFailures();
        {
            O::Trace trace(source,face,true,BRepTiming::Clock::now());
            {
                AllocationProbe::Fail allocations;
                trace.observe(source,face,5.,candidate,true);
                require(failed(O::Failure::Observation)&&!failed(O::Failure::Reporting),"allocation-free observation reporting");
                require(AllocationProbe::blocked==1,"observation catch attempted another allocation");
            }
        }
        require(O::count()==initial+1&&O::last(output)&&output.shadow=="Unresolved"&&!BRepTiming::enabled,"prebuilt fallback publication");
        O::clearFailures();inject("throw");sample(source,face,candidate);inject(nullptr);
        require(O::last(output)&&output.shadow=="Unresolved"&&output.productionAccepted,"recoverable observer exception");
        require(failed(O::Failure::Observation)&&O::count()==initial+2,"observer exception publication");

        // A consumed failure reserve cannot publish a misleading second fallback.
        O::clearFailures();const auto reportingBefore=O::count();inject("throw");
        {
            O::Trace trace(source,face,true,BRepTiming::Clock::now());
            trace.observe(source,face,5.,candidate,true);trace.observe(source,face,5.,candidate,true);
        }
        inject(nullptr);
        require(failed(O::Failure::Reporting)&&O::count()==reportingBefore&&!O::status().available,"consumed fallback reserve");

        // Copy failure cannot publish part of a long diagnostic or increment count.
        O::clearFailures();const auto publicationBefore=O::count();
        auto trace=std::make_unique<O::Trace>(source,face,true,BRepTiming::Clock::now());
        trace->observe(source,face,5.,candidate,false);
        {
            AllocationProbe::Fail allocations;
            trace.reset();
            require(AllocationProbe::blocked==1&&failed(O::Failure::Publication),"publication failure status");
        }
        require(O::count()==publicationBefore&&!O::status().available,"partial publication advanced count");
        output.reason="caller sentinel";require(!O::last(output)&&output.reason=="caller sentinel","unavailable read mutated output");

        // Retrying publication/read succeeds; read copy failure is atomic as well.
        O::clearFailures();
        {O::Trace trace(source,face,true,BRepTiming::Clock::now());trace.observe(source,face,5.,candidate,false);}
        const auto readBefore=O::count();const O::Record readSnapshot=output;
        {
            AllocationProbe::Fail allocations;
            require(!O::last(output)&&output.eligible==readSnapshot.eligible
                &&output.productionAccepted==readSnapshot.productionAccepted
                &&output.disagreement==readSnapshot.disagreement&&output.shadow==readSnapshot.shadow
                &&output.reason==readSnapshot.reason&&output.previewMs==readSnapshot.previewMs
                &&output.productionMs==readSnapshot.productionMs&&output.shadowMs==readSnapshot.shadowMs
                &&output.observerMs==readSnapshot.observerMs,"failed read mutated output");
            require(AllocationProbe::blocked==1&&failed(O::Failure::Read),"allocation-free read fallback");
        }
        require(O::status().available&&O::count()==readBefore&&O::last(output),"read retry");

        // Boundary arithmetic, including an impossible-to-allocate vector extent.
        std::ptrdiff_t offset=42;
        require(O::detail::checkedEventOffset(0,O::detail::EventExtent{0},offset)&&offset==0,"zero offset");
        require(O::detail::checkedEventOffset(3,O::detail::EventExtent{3},offset)&&offset==3,"end offset");
        require(!O::detail::checkedEventOffset(4,O::detail::EventExtent{3},offset)&&offset==3,"past-end offset");
        const auto huge=std::numeric_limits<std::size_t>::max();
        require(!O::detail::checkedEventOffset(huge,O::detail::EventExtent{huge},offset)&&offset==3,"nonrepresentable offset");
        BRepTiming::enabled=true;BRepTiming::detailed=true;BRepTiming::details.emplace_back();
        O::clearFailures();const auto offsetBefore=O::count();
        {
            O::Trace trace(source,face,true,BRepTiming::Clock::now());BRepTiming::details.clear();
            trace.observe(source,face,5.,candidate,true);
        }
        require(failed(O::Failure::InvalidOffset)&&O::count()==offsetBefore&&!O::status().available,"truncated details not refused");
        require(BRepTiming::enabled&&BRepTiming::detailed,"offset refusal lost borrowed flags");
        BRepTiming::enabled=false;BRepTiming::detailed=false;BRepTiming::reset();

        for(bool throwing:{false,true}) {
            O::clearFailures();const auto count=O::count();
            {FailedDelivery delivery(throwing);sample(source,face,candidate);}
            require(failed(O::Failure::Delivery)&&O::count()==count+1&&O::last(output),"delivery lost committed record");
        }

        // Deterministic failure points also cover short-string/nonallocating samples.
        for(const char* stage:{"reporting","publication"}) {
            O::clearFailures();const auto count=O::count();inject(stage);
            sample(source,face,candidate);inject(nullptr);
            require(!O::status().available&&O::count()==count,"injected failure published a sample");
            require(failed(stage[0]=='r'?O::Failure::Reporting:O::Failure::Publication),"wrong injected failure stage");
        }
        O::clearFailures();sample(source,face,candidate);const auto readCount=O::count();
        output.reason="short sentinel";inject("read");
        require(!O::last(output)&&output.reason=="short sentinel"&&failed(O::Failure::Read),"injected read was not atomic");
        inject(nullptr);require(O::last(output)&&O::count()==readCount,"injected read retry");

        O::clearFailures();const auto mainStatus=O::status();bool workerPassed=false;
        std::thread worker([&] {
            try {
                require(O::count()==0&&!O::status().available&&O::status().failures==0,"TLS shared initial state");
                inject("storage");sample(source,face,candidate);inject(nullptr);
                require(failed(O::Failure::StorageInitialization)&&O::count()==0&&!O::status().available,"TLS initialization failure");
                sample(source,face,candidate);O::Record record;
                require(O::count()==1&&O::last(record)&&record.shadow=="Certified","TLS initialization retry");
                O::clearFailures();require(O::status().available&&O::count()==1&&O::status().failures==0,"clear failures lost data");
                workerPassed=true;
            } catch(...) {workerPassed=false;}
        });
        worker.join();inject(nullptr);
        require(workerPassed&&O::count()==mainStatus.completed&&O::status().failures==mainStatus.failures,"thread isolation");
        require(stamp(source)==before&&stamp(candidate)==candidateBefore,"observer changed B-Rep bytes");
        std::cout<<"Observer allocation, timing restoration, publication/read atomicity, offset, delivery and TLS checks passed\n";
        return 0;
    } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
