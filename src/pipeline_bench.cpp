#include "bf3xenon/frame_pipeline.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <thread>

namespace {
using namespace xenon;
using namespace xenon::portable;
using Clock=std::chrono::steady_clock;
using Point=Clock::time_point;
using U64=std::uint64_t;
constexpr std::uint32_t frames=2048;
static_assert(frames%pipeline_capacity==0,"burst must end on batch boundary");
using Samples=std::array<U64,frames>;
using Observations=std::array<bot::Observation,bot::max_agents>;
struct Case {std::size_t count,budget;U64 golden;};
// Fixed-seed reference fingerprints from the original serial scheduler.
constexpr std::array<Case,7> cases{{
    {0,0,UINT64_C(0xb738e9451172d093)},
    {1,1,UINT64_C(0x29178d3334ca3930)},
    {32,7,UINT64_C(0xa4421f97d59de432)},
    {64,8,UINT64_C(0xc5a19f2fa8e72c5b)},
    {64,64,UINT64_C(0x47e68562509b4f91)},
    {128,16,UINT64_C(0x75ab2e4704886ef9)},
    {128,128,UINT64_C(0xb8d03ad691d28a93)}
}};
struct Producer {
    Samples encode{},publish{};
    U64 submitted=0,bytes=0,full=0;
};
struct Consumer {
    Samples apply{};
    U64 applied=0,decisions=0,empty=0;
};
struct Result {
    Producer producer{};
    Consumer consumer{};
    U64 elapsed=0,digest=0;
};
enum class Mode {serial,burst,threaded};
const char* mode_name(Mode mode) {
    switch(mode) {
        case Mode::serial:return "serial";
        case Mode::burst:return "burst";
        case Mode::threaded:return "threaded";
    }
    return "unknown";
}
Point begin(bool timing) {
    return timing?Clock::now():Point{};
}
U64 elapsed(Point start,bool timing) {
    return timing?static_cast<U64>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count()):0;
}
void fill(Observations& observations,const Case& c,std::uint32_t tick) {
    for(std::size_t i=0;i<c.count;++i)
        observations[i]=bot::synthetic_observation(42,tick,static_cast<std::uint32_t>(i));
}
bool encode(ObservationFrame& frame,Observations& o,const Case& c,
            std::uint32_t tick,Producer& stats,bool timing) {
    fill(o,c,tick);
    const auto start=begin(timing);
    const auto n=encode_snapshot(tick,o.data(),c.count,frame.bytes.data(),frame.bytes.size());
    stats.encode[tick]=elapsed(start,timing);
    if(n!=snapshot_header_bytes+c.count*snapshot_record_bytes) return false;
    frame.byte_count=static_cast<std::uint16_t>(n);
    frame.decision_budget=static_cast<std::uint16_t>(c.budget);
    return true;
}
bool publish(FramePipeline& pipeline,const ObservationFrame& frame,Producer& stats,
             bool timing,const std::atomic<bool>* abort=nullptr) {
    const auto start=begin(timing);
    for(;;) {
        if(abort && abort->load(std::memory_order_acquire)) return false;
        const auto result=pipeline.try_submit_frame(frame);
        if(result==SubmitStatus::queued) {
            if(stats.submitted>=frames) return false;
            stats.publish[stats.submitted++]=elapsed(start,timing);
            stats.bytes+=frame.byte_count;
            return true;
        }
        if(result!=SubmitStatus::full || !abort) return false;
        ++stats.full;
        std::this_thread::yield();
    }
}
bool consume(FramePipeline& pipeline,const Case& c,Consumer& stats,bool timing,
             const std::atomic<bool>* abort=nullptr,const std::atomic<bool>* done=nullptr) {
    bool observed_done=false;
    for(;;) {
        if(abort && abort->load(std::memory_order_acquire)) return false;
        const auto start=begin(timing);
        const auto result=pipeline.try_apply();
        const auto ns=elapsed(start,timing);
        if(result.status==ApplyStatus::applied) {
            if(stats.applied>=frames || result.decisions!=std::min(c.count,c.budget) ||
               pipeline.scheduler().tick()!=stats.applied+1) return false;
            stats.apply[stats.applied++]=ns;
            stats.decisions+=result.decisions;
            return true;
        }
        if(result.status!=ApplyStatus::empty || !done) return false;
        ++stats.empty;
        // When completion is observed, retry once with the release/acquire
        // synchronization before concluding that a publication is missing.
        if(observed_done) return false;
        observed_done=done->load(std::memory_order_acquire);
        if(!observed_done) std::this_thread::yield();
    }
}
bool run_batched(FramePipeline& pipeline,const Case& c,Mode mode,Result& result,bool timing) {
    Observations o{};
    const auto batch=mode==Mode::burst?pipeline_capacity:1;
    for(std::uint32_t t=0;t<frames;) {
        ObservationFrame frame{};
        for(std::size_t i=0;i<batch;++i,++t) {
            if(!encode(frame,o,c,t,result.producer,timing) ||
               !publish(pipeline,frame,result.producer,timing)) return false;
        }
        if(mode==Mode::burst) {
            // A deliberate extra submission must fail, not overwrite data.
            // This controlled full event is not part of the publish latency.
            if(pipeline.try_submit_frame(frame)!=SubmitStatus::full) return false;
            ++result.producer.full;
        }
        for(std::size_t i=0;i<batch;++i)
            if(!consume(pipeline,c,result.consumer,timing)) return false;
    }
    return result.producer.full==(mode==Mode::burst?frames/pipeline_capacity:0) &&
           result.consumer.empty==0;
}
bool run_threaded(FramePipeline& pipeline,const Case& c,Result& result,bool timing) {
    std::atomic<bool> abort{false},done{false};
    // Each thread exclusively writes its own statistics. No live read of the
    // producer counters, queue depth or consumer-owned scheduler from the other.
    std::thread producer([&]{
        Observations o{};
        for(std::uint32_t t=0;t<frames;++t) {
            ObservationFrame frame{};
            if(!encode(frame,o,c,t,result.producer,timing) ||
               !publish(pipeline,frame,result.producer,timing,&abort)) {
                abort.store(true,std::memory_order_release);break;
            }
        }
        done.store(true,std::memory_order_release);
    });
    for(std::uint32_t t=0;t<frames;++t) {
        if(!consume(pipeline,c,result.consumer,timing,&abort,&done)) {
            abort.store(true,std::memory_order_release);break;
        }
    }
    while(!abort.load(std::memory_order_acquire) && !done.load(std::memory_order_acquire)) {
        // Detect excess frames without leaving a producer blocked on join.
        if(pipeline.try_apply().status!=ApplyStatus::empty) {
            abort.store(true,std::memory_order_release);break;
        }
        std::this_thread::yield();
    }
    producer.join();
    return !abort.load(std::memory_order_acquire);
}
bool reference(const Case& c,U64& digest,U64& decisions) {
    bot::Scheduler s;
    if(!s.reset(c.count)) return false;
    Observations o{};
    decisions=0;
    for(std::uint32_t t=0;t<frames;++t) {
        fill(o,c,t);
        const auto step=s.step(o.data(),c.count,c.budget);
        if(!step.ok) return false;
        decisions+=step.decisions;
    }
    digest=s.fingerprint();
    return decisions==frames*std::min(c.count,c.budget);
}
bool run(const Case& c,Mode mode,Result& result,bool timing,U64 digest,U64 decisions) {
    FramePipeline pipeline;
    if(!pipeline.reset(c.count,{},UINT32_MAX-3)) return false;
    const auto start=begin(timing);
    const bool ok=mode==Mode::threaded?run_threaded(pipeline,c,result,timing):
        run_batched(pipeline,c,mode,result,timing);
    result.elapsed=elapsed(start,timing);
    if(!ok || pipeline.try_apply().status!=ApplyStatus::empty) return false;
    result.digest=pipeline.scheduler().fingerprint();
    return pipeline.scheduler().tick()==frames && result.digest==digest &&
           result.producer.submitted==frames && result.consumer.applied==frames &&
           result.consumer.decisions==decisions &&
           result.producer.bytes==frames*(snapshot_header_bytes+c.count*snapshot_record_bytes);
}
void quantiles(Samples& values) {
    std::sort(values.begin(),values.end());
    for(auto percentile:{50u,95u,99u}) std::cout << ',' << values[(percentile*frames+99)/100-1];
    std::cout << ',' << values.back();
}
void report(const Case& c,Mode mode,Result& r) {
    std::cout << mode_name(mode) << ',' << c.count << ',' << c.budget << ',' << frames
        << ',' << r.consumer.decisions << ',' << r.producer.bytes << ',' << r.producer.full
        << ',' << r.consumer.empty << ',' << r.elapsed;
    quantiles(r.producer.encode);quantiles(r.producer.publish);quantiles(r.consumer.apply);
    std::cout << ',' << std::hex << r.digest << std::dec << '\n';
}
}
int main(int argc,char** argv) {
    const bool verify=argc==2 && std::string_view(argv[1])=="--verify";
    if(argc!=1 && !verify) {
        std::cerr << "Usage: pipeline-bench [--verify]\n";return 2;
    }
    // Persistent pipeline and helper object sizes are ABI-specific. Samples
    // belong to this host harness, not to FramePipeline's runtime state.
    std::cerr << "Synthetic original pipeline only; "
        << (verify?"untimed verification":"host/emulator timing, not console performance") << "\n"
        << "pipeline_bytes=" << sizeof(FramePipeline)
        << " scheduler_bytes=" << sizeof(bot::Scheduler)
        << " queue_bytes=" << sizeof(SpscQueue<ObservationFrame,pipeline_capacity>)
        << " queue_payload_bytes=" << pipeline_capacity*sizeof(ObservationFrame)
        << " frame_bytes=" << sizeof(ObservationFrame)
        << " snapshot_bytes=" << sizeof(Snapshot)
        << " max_wire_bytes=" << snapshot_max_bytes
        << " sample_bytes=" << 3*sizeof(Samples) << "\n";
    if(!verify) std::cout << "mode,agents,budget,frames,decisions,wire_bytes,full_events,empty_polls,"
        "elapsed_ns,encode_p50_ns,encode_p95_ns,encode_p99_ns,encode_max_ns,"
        "publish_p50_ns,publish_p95_ns,publish_p99_ns,publish_max_ns,"
        "apply_p50_ns,apply_p95_ns,apply_p99_ns,apply_max_ns,final_fingerprint\n";
    U64 total=0,decisions=0,wire=0,burst_full=0;
    for(const auto& c:cases) {
        U64 digest=0,expected=0;
        if(!reference(c,digest,expected) || digest!=c.golden) {
            std::cerr << "FAILED: reference golden agents=" << c.count << " budget=" << c.budget << "\n";
            return 1;
        }
        for(const auto mode:{Mode::serial,Mode::burst,Mode::threaded}) {
            Result r{};
            if(!run(c,mode,r,!verify,digest,expected)) {
                std::cerr << "FAILED: " << mode_name(mode) << " agents=" << c.count
                    << " budget=" << c.budget << "\n";return 1;
            }
            total+=r.consumer.applied;decisions+=r.consumer.decisions;wire+=r.producer.bytes;
            if(mode==Mode::burst) burst_full+=r.producer.full;
            if(!verify) report(c,mode,r);
        }
    }
    if(total!=43008 || decisions!=1376256 || wire!=10936320 || burst_full!=1792)
        return 1;
    std::cerr << "PASS: " << cases.size()*3 << " pipeline workload profiles, "
        << total << " frames, " << decisions << " decisions, " << wire << " wire bytes, "
        << burst_full << " controlled full events; serial-reference equality\n";
}
