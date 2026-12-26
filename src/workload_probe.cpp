#include "bf3xenon/workload_probe.hpp"
#include <new>
#include <type_traits>

namespace xenon::portable {
namespace {
using U64=std::uint64_t;
constexpr unsigned agents=32,budget=7,frames=256;
constexpr U64 clean_golden=UINT64_C(0xcb5dc91ef6d21bfc);
constexpr U64 fault_golden=UINT64_C(0xccaf2c08936e3a18);
constexpr U64 state_golden=UINT64_C(0xd1cc8d49015d008a);
struct Result { U64 hash=0,state=0; unsigned count=0,decisions=0,applied=0,faults=0; };

bool apply(WorkloadWorkspace& w,DiagnosticTrace& trace,Result& stats,
           ApplyStatus expected) noexcept {
    const auto before=w.pipeline.scheduler().tick();
    const auto r=w.pipeline.try_apply();
    const auto& scheduler=w.pipeline.scheduler();
    if(r.status!=expected ||
       r.decisions!=(expected==ApplyStatus::applied?budget:0)) return false;
    const Diagnostic record{r.status,r.decisions,before,scheduler.tick(),scheduler.fingerprint()};
    std::array<std::uint8_t,diagnostic_bytes> bytes{};
    if(!encode_diagnostic(record,bytes.data(),bytes.size()) ||
       !trace.append(bytes.data(),bytes.size())) return false;
    if(expected==ApplyStatus::applied) ++stats.applied;
    else ++stats.faults;
    stats.decisions+=static_cast<unsigned>(r.decisions);
    return true;
}
bool run(WorkloadWorkspace& w,bool faults,Result& stats) noexcept {
    // Deliberately start near uint32 ticket rollover on each replay.
    if(!w.pipeline.reset(agents,{},UINT32_MAX-3)) return false;
    DiagnosticTrace trace;
    for(unsigned t=0;t<frames;++t) {
        for(unsigned i=0;i<agents;++i) w.observations[i]=bot::synthetic_observation(42,t,i);
        if(faults && t%5==0) {
            if(!apply(w,trace,stats,ApplyStatus::empty)) return false;
            if(w.pipeline.try_submit(t+1,w.observations.data(),agents,budget)!=SubmitStatus::queued ||
               !apply(w,trace,stats,ApplyStatus::wrong_tick)) return false;
            if(w.pipeline.try_submit(t,w.observations.data(),agents-1,budget)!=SubmitStatus::queued ||
               !apply(w,trace,stats,ApplyStatus::wrong_count)) return false;
            ObservationFrame malformed{};
            malformed.byte_count=snapshot_header_bytes;malformed.decision_budget=budget;
            if(w.pipeline.try_submit_frame(malformed)!=SubmitStatus::queued ||
               !apply(w,trace,stats,ApplyStatus::malformed)) return false;
        }
        if(w.pipeline.try_submit(t,w.observations.data(),agents,budget)!=SubmitStatus::queued ||
           !apply(w,trace,stats,ApplyStatus::applied)) return false;
    }
    stats.count=static_cast<unsigned>(trace.count());
    stats.hash=trace.fingerprint();stats.state=w.pipeline.scheduler().fingerprint();
    return w.pipeline.scheduler().tick()==frames && stats.applied==frames &&
           stats.decisions==frames*budget && stats.count==(faults?464u:256u) &&
           stats.faults==(faults?208u:0u) && stats.state==state_golden &&
           stats.hash==(faults?fault_golden:clean_golden);
}
void put(std::uint8_t* p,U64 n,unsigned bytes) noexcept {
    for(unsigned i=0;i<bytes;++i) p[i]=static_cast<std::uint8_t>(n>>(8*(bytes-i-1)));
}
}
extern "C" WorkloadStatus bx_workload_probe(WorkloadWorkspace* workspace,
                            std::uint8_t* output,std::size_t capacity) noexcept {
    if(!workspace || !output || capacity<workload_report_bytes) return WorkloadStatus::invalid;
    Result clean{},fault{};
    if(!run(*workspace,false,clean) || !run(*workspace,true,fault)) return WorkloadStatus::failed;
    std::array<std::uint8_t,workload_report_bytes> r{};
    static_assert(sizeof(WorkloadWorkspace)<=UINT32_MAX,"workspace report size");
    r[0]='B';r[1]='X';r[2]='P';r[3]='1';r[4]=1;
    put(r.data()+8,sizeof(FramePipeline),4);put(r.data()+12,sizeof(bot::Scheduler),4);
    put(r.data()+16,sizeof(WorkloadWorkspace),4);put(r.data()+20,sizeof(ObservationFrame),4);
    put(r.data()+24,fault.applied,4);put(r.data()+28,fault.decisions,4);
    put(r.data()+32,fault.faults,4);put(r.data()+36,fault.count,4);
    put(r.data()+40,clean.hash,8);put(r.data()+48,fault.hash,8);put(r.data()+56,fault.state,8);
    for(unsigned i=0;i<r.size();++i) output[i]=r[i];
    return WorkloadStatus::ok;
}
extern "C" std::size_t bx_workload_workspace_size() noexcept {
    return sizeof(WorkloadWorkspace);
}
extern "C" std::size_t bx_workload_workspace_alignment() noexcept {
    return alignof(WorkloadWorkspace);
}
extern "C" WorkloadStatus bx_workload_entry(void* storage,std::size_t storage_size,
                           std::uint8_t* output,std::size_t capacity) noexcept {
    static_assert(std::is_trivially_destructible<WorkloadWorkspace>::value,
                  "caller-owned storage must not require destruction");
    if(!storage || storage_size<sizeof(WorkloadWorkspace) ||
       reinterpret_cast<std::uintptr_t>(storage)%alignof(WorkloadWorkspace) != 0 ||
       !output || capacity<workload_report_bytes) return WorkloadStatus::invalid;
    // Reject overlapping output and workspace spans without overflowing address
    // arithmetic. Caller is responsible for validity of each supplied span.
    const auto ws=reinterpret_cast<std::uintptr_t>(storage);
    const auto out=reinterpret_cast<std::uintptr_t>(output);
    if((out>=ws && out-ws<sizeof(WorkloadWorkspace)) ||
       (out<ws && ws-out<workload_report_bytes)) return WorkloadStatus::invalid;
    auto* w=::new(storage) WorkloadWorkspace{};
    return bx_workload_probe(w,output,capacity);
}

}
