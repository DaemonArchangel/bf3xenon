#include "bf3xenon/frame_pipeline.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <thread>

using namespace xenon;
using namespace xenon::portable;
namespace {
void fill(std::array<bot::Observation,bot::max_agents>& o,std::size_t count,
          std::uint32_t seed,std::uint32_t tick) {
    for(std::size_t i=0;i<count;++i)
        o[i]=bot::synthetic_observation(seed,tick,static_cast<std::uint32_t>(i));
}
void require_reject(FramePipeline& p,ApplyStatus expected) {
    const auto before=p.scheduler().fingerprint();
    const auto tick=p.scheduler().tick();
    const auto r=p.try_apply();
    assert(r.status==expected && r.decisions==0);
    assert(p.scheduler().fingerprint()==before && p.scheduler().tick()==tick);
}
void test_faults_and_backpressure() {
    FramePipeline p;
    assert(p.reset(2,{},UINT32_MAX-3));
    std::array<bot::Observation,bot::max_agents> o{};
    fill(o,2,42,0);
    require_reject(p,ApplyStatus::empty);
    const auto baseline=p.scheduler().fingerprint();
    assert(!p.reset(bot::max_agents+1) && p.scheduler().fingerprint()==baseline);
    assert(!p.reset(2,bot::Config{101}) && p.scheduler().fingerprint()==baseline);
    assert(p.try_submit(0,nullptr,2,1)==SubmitStatus::invalid);
    assert(p.try_submit(0,o.data(),2,bot::max_agents+1)==SubmitStatus::invalid);
    o[0].health_pct=101;
    assert(p.try_submit(0,o.data(),2,1)==SubmitStatus::invalid);
    fill(o,2,42,0);
    require_reject(p,ApplyStatus::empty);

    ObservationFrame bad{};
    assert(p.try_submit_frame(bad)==SubmitStatus::invalid);
    bad.byte_count=static_cast<std::uint16_t>(snapshot_max_bytes+1);
    assert(p.try_submit_frame(bad)==SubmitStatus::invalid);
    bad.byte_count=static_cast<std::uint16_t>(
        encode_snapshot(0,o.data(),2,bad.bytes.data(),bad.bytes.size()));
    assert(bad.byte_count);
    bad.decision_budget=static_cast<std::uint16_t>(bot::max_agents+1);
    assert(p.try_submit_frame(bad)==SubmitStatus::invalid);
    bad.decision_budget=1;
    bad.bytes[4]=255; // invalid version; envelope itself is well bounded
    assert(p.try_submit_frame(bad)==SubmitStatus::queued);
    require_reject(p,ApplyStatus::malformed);
    assert(p.try_submit(0,o.data(),1,1)==SubmitStatus::queued);
    require_reject(p,ApplyStatus::wrong_count);
    assert(p.try_submit(1,o.data(),2,1)==SubmitStatus::queued);
    require_reject(p,ApplyStatus::wrong_tick);
    assert(p.try_submit(0,o.data(),2,0)==SubmitStatus::queued);
    auto r=p.try_apply();
    assert(r.status==ApplyStatus::applied && r.decisions==0 && p.scheduler().tick()==1);
    assert(p.try_submit(0,o.data(),2,1)==SubmitStatus::queued);
    require_reject(p,ApplyStatus::wrong_tick); // duplicate/stale
    for(std::uint64_t i=1;i<=pipeline_capacity;++i)
        assert(p.try_submit(i,o.data(),2,1)==SubmitStatus::queued);
    assert(p.try_submit(pipeline_capacity+1,o.data(),2,1)==SubmitStatus::full);
    r=p.try_apply();
    assert(r.status==ApplyStatus::applied && r.decisions==1 && p.scheduler().tick()==2);
    assert(p.try_submit(pipeline_capacity+1,o.data(),2,128)==SubmitStatus::queued);
    for(std::uint64_t i=2;i<=pipeline_capacity+1;++i) {
        r=p.try_apply();
        assert(r.status==ApplyStatus::applied && r.decisions==(i==pipeline_capacity+1?2:1));
        assert(p.scheduler().tick()==i+1);
    }
    require_reject(p,ApplyStatus::empty);
    // A failed reset leaves queued work intact; a valid stopped-world reset discards it.
    assert(p.try_submit(p.scheduler().tick(),o.data(),2,1)==SubmitStatus::queued);
    assert(!p.reset(bot::max_agents+1));
    assert(p.try_apply().status==ApplyStatus::applied);
    assert(p.try_submit(p.scheduler().tick(),o.data(),2,1)==SubmitStatus::queued);
    assert(p.reset(0));
    require_reject(p,ApplyStatus::empty);
    assert(p.try_submit(0,nullptr,0,128)==SubmitStatus::queued);
    r=p.try_apply();
    assert(r.status==ApplyStatus::applied && r.decisions==0 && p.scheduler().tick()==1);
}

// Reconfigure only with workers stopped. Exhaust all supported population
// sizes and health thresholds while deliberately leaving queued work behind.
void test_repeated_lifecycle() {
    FramePipeline p;
    bot::Scheduler direct;
    std::array<bot::Observation,bot::max_agents> o{};
    constexpr std::uint32_t epochs=129,ticks=32,discard=3;
    std::uint64_t decisions=0,invalid_resets=0;
    for(std::uint32_t e=0;e<epochs;++e) {
        const auto count=std::size_t((e*29)%129);
        const bot::Config config{static_cast<std::uint8_t>((e*17)%101)};
        assert(p.reset(count,config,UINT32_MAX-e%8));
        assert(direct.reset(count,config));
        require_reject(p,ApplyStatus::empty);
        assert(p.scheduler().fingerprint()==direct.fingerprint());
        for(std::uint32_t t=0;t<ticks;++t) {
            fill(o,count,e+1,t);
            const auto budget=std::size_t((e*3+t*7)%129);
            assert(p.try_submit(t,o.data(),count,budget)==SubmitStatus::queued);
            if(t%5==0) {
                const auto before=p.scheduler().fingerprint();
                assert(!p.reset(bot::max_agents+1,config));
                assert(!p.reset(count,bot::Config{101}));
                assert(p.scheduler().fingerprint()==before);
                invalid_resets+=2;
            }
            const auto expected=direct.step(o.data(),count,budget);
            const auto actual=p.try_apply();
            assert(expected.ok && actual.status==ApplyStatus::applied &&
                   actual.decisions==expected.decisions);
            assert(p.scheduler().fingerprint()==direct.fingerprint());
            decisions+=actual.decisions;
        }
        // These pending frames must not appear in the next epoch.
        for(std::uint32_t i=0;i<discard;++i)
            assert(p.try_submit(ticks+i,o.data(),count,1)==SubmitStatus::queued);
    }
    assert(p.reset(0));
    require_reject(p,ApplyStatus::empty);
    assert(p.scheduler().tick()==0 && p.scheduler().size()==0);
    assert(invalid_resets==epochs*14 && decisions==175291);
    std::cout << "PASS: stopped-world lifecycle, " << epochs << " epochs, "
              << epochs*ticks << " frames, " << decisions << " decisions, "
              << invalid_resets << " invalid resets, "
              << epochs*discard << " pending frames discarded\n";
}

// Deterministic variable work budget, including no-work frames and the cap.
std::size_t budget_at(std::uint32_t i,std::size_t base,bool variable) {
    if(!variable) return base;
    if(i%17==0) return 0;
    if(i%23==0) return bot::max_agents;
    return base;
}
struct Outcome {
    std::uint64_t digest=0,decisions=0,trace=UINT64_C(14695981039346656037);
};
void append_trace(Outcome& out,std::uint64_t state_digest) noexcept {
    // Fingerprint every intermediate logical state, not just the final state.
    for(unsigned i=0;i<8;++i) {
        out.trace^=state_digest&255;
        out.trace*=UINT64_C(1099511628211);
        state_digest>>=8;
    }
}
struct Case {
    std::size_t count,budget;
    std::uint32_t ticks,seed;
    bool variable;
};
Outcome reference(const Case& c) {
    bot::Scheduler s;
    assert(s.reset(c.count));
    std::array<bot::Observation,bot::max_agents> o{};
    Outcome out{};
    for(std::uint32_t t=0;t<c.ticks;++t) {
        fill(o,c.count,c.seed,t);
        const auto r=s.step(o.data(),c.count,budget_at(t,c.budget,c.variable));
        assert(r.ok);
        out.decisions+=r.decisions;
        append_trace(out,s.fingerprint());
    }
    out.digest=s.fingerprint();
    return out;
}
Outcome run_threaded(const Case& c) {
    FramePipeline p;
    assert(p.reset(c.count,{},UINT32_MAX-7));
    std::atomic<bool> abort{false};
    std::uint64_t submitted=0; // producer-owned; read only after join
    std::thread producer([&] {
        std::array<bot::Observation,bot::max_agents> o{};
        for(std::uint32_t t=0;t<c.ticks;++t) {
            if(abort.load(std::memory_order_acquire)) return;
            fill(o,c.count,c.seed,t);
            // Encode once; retry publication of exactly the same frame on backpressure.
            ObservationFrame f{};
            const auto n=encode_snapshot(t,o.data(),c.count,f.bytes.data(),f.bytes.size());
            if(!n) {abort.store(true,std::memory_order_release);return;}
            f.byte_count=static_cast<std::uint16_t>(n);
            f.decision_budget=static_cast<std::uint16_t>(budget_at(t,c.budget,c.variable));
            for (;;) {
                if(abort.load(std::memory_order_acquire)) return;
                const auto r=p.try_submit_frame(f);
                if(r==SubmitStatus::queued) {++submitted;break;}
                if(r==SubmitStatus::invalid) {abort.store(true,std::memory_order_release);return;}
                std::this_thread::yield();
            }
        }
    });
    Outcome out{};
    std::uint32_t applied=0;
    while(applied<c.ticks && !abort.load(std::memory_order_acquire)) {
        const auto r=p.try_apply();
        if(r.status==ApplyStatus::empty) {std::this_thread::yield();continue;}
        const auto budget=budget_at(applied,c.budget,c.variable);
        const auto want=budget<c.count?budget:c.count;
        if(r.status!=ApplyStatus::applied || r.decisions!=want ||
           p.scheduler().tick()!=std::uint64_t(applied)+1) {
            abort.store(true,std::memory_order_release);break;
        }
        ++applied;
        out.decisions+=r.decisions;
        append_trace(out,p.scheduler().fingerprint());
    }
    producer.join();
    assert(!abort.load(std::memory_order_acquire) && submitted==c.ticks && applied==c.ticks);
    require_reject(p,ApplyStatus::empty);
    out.digest=p.scheduler().fingerprint();
    return out;
}

struct FaultCounts {
    std::uint64_t ingress=0,malformed=0,count=0,future=0,stale=0;
};
struct FaultedOutcome {
    Outcome outcome{};
    FaultCounts faults{};
};

// Exercise recovery while the original single producer and single consumer
// operate concurrently. Every rejected item is followed by the correct tick.
FaultedOutcome run_faulted(const Case& c) {
    FramePipeline p;
    assert(p.reset(c.count,{},UINT32_MAX-3));
    std::atomic<bool> abort{false},done{false};
    std::uint64_t submitted=0,ingress_rejected=0;
    std::thread producer([&] {
        std::array<bot::Observation,bot::max_agents> o{};
        auto publish=[&](const ObservationFrame& f) {
            while(!abort.load(std::memory_order_acquire)) {
                const auto status=p.try_submit_frame(f);
                if(status==SubmitStatus::queued) {++submitted;return true;}
                if(status==SubmitStatus::invalid) break;
                std::this_thread::yield();
            }
            abort.store(true,std::memory_order_release);
            return false;
        };
        auto frame=[&](std::uint64_t tick,std::size_t count,std::size_t budget) {
            ObservationFrame f{};
            f.byte_count=static_cast<std::uint16_t>(
                encode_snapshot(tick,o.data(),count,f.bytes.data(),f.bytes.size()));
            f.decision_budget=static_cast<std::uint16_t>(budget);
            return f;
        };
        for(std::uint32_t t=0;t<c.ticks && !abort.load(std::memory_order_acquire);++t) {
            // Populate an extra observation for injected wrong-count packets.
            fill(o,c.count<bot::max_agents?c.count+1:c.count,c.seed,t);
            const auto budget=budget_at(t,c.budget,c.variable);
            const auto valid=frame(t,c.count,budget);
            if(t%29==0) {
                auto invalid=valid;
                invalid.decision_budget=static_cast<std::uint16_t>(bot::max_agents+1);
                if(p.try_submit_frame(invalid)!=SubmitStatus::invalid) {
                    abort.store(true,std::memory_order_release);break;
                }
                ++ingress_rejected;
            }
            if(t%13==0) {
                auto malformed=valid;
                malformed.bytes[5]=1; // reserved bit, not a valid BXO1 frame
                if(!publish(malformed)) break;
            }
            if(t%17==0) {
                const auto wrong_count=c.count<bot::max_agents?c.count+1:c.count-1;
                if(!publish(frame(t,wrong_count,budget))) break;
            }
            if(t%19==0 && !publish(frame(std::uint64_t(t)+1,c.count,budget))) break;
            if(t>0 && t%23==0 && !publish(frame(t-1,c.count,budget))) break;
            if(!publish(valid)) break;
        }
        done.store(true,std::memory_order_release);
    });

    FaultedOutcome out{};
    // After observing producer completion, retry an empty read once so a
    // transient empty observation cannot be mistaken for a lost publication.
    auto next=[&](ApplyResult& result) {
        while(!abort.load(std::memory_order_acquire)) {
            result=p.try_apply();
            if(result.status!=ApplyStatus::empty) return true;
            if(done.load(std::memory_order_acquire)) {
                result=p.try_apply();
                if(result.status!=ApplyStatus::empty) return true;
                break;
            }
            std::this_thread::yield();
        }
        abort.store(true,std::memory_order_release);
        return false;
    };
    auto reject=[&](ApplyStatus expected,std::uint64_t& n) {
        const auto before=p.scheduler().fingerprint();
        const auto tick=p.scheduler().tick();
        ApplyResult r{};
        if(!next(r) || r.status!=expected || r.decisions!=0 ||
           p.scheduler().fingerprint()!=before || p.scheduler().tick()!=tick) {
            abort.store(true,std::memory_order_release);return false;
        }
        ++n;
        return true;
    };
    std::uint64_t applied=0;
    for(std::uint32_t t=0;t<c.ticks && !abort.load(std::memory_order_acquire);++t) {
        if(t%13==0 && !reject(ApplyStatus::malformed,out.faults.malformed)) break;
        if(t%17==0 && !reject(ApplyStatus::wrong_count,out.faults.count)) break;
        if(t%19==0 && !reject(ApplyStatus::wrong_tick,out.faults.future)) break;
        if(t>0 && t%23==0 && !reject(ApplyStatus::wrong_tick,out.faults.stale)) break;
        ApplyResult r{};
        const auto want=budget_at(t,c.budget,c.variable);
        if(!next(r) || r.status!=ApplyStatus::applied ||
           r.decisions!=(want<c.count?want:c.count) ||
           p.scheduler().tick()!=std::uint64_t(t)+1) {
            abort.store(true,std::memory_order_release);break;
        }
        ++applied;
        out.outcome.decisions+=r.decisions;
        append_trace(out.outcome,p.scheduler().fingerprint());
    }
    // If an unexpected extra publication occurs, fail without leaving the
    // producer stuck on a full queue while the consumer waits in join().
    while(!abort.load(std::memory_order_acquire) &&
          !done.load(std::memory_order_acquire)) {
        if(p.try_apply().status!=ApplyStatus::empty) {
            abort.store(true,std::memory_order_release);break;
        }
        std::this_thread::yield();
    }
    producer.join();
    assert(!abort.load(std::memory_order_acquire) && applied==c.ticks);
    out.faults.ingress=ingress_rejected;
    const auto& f=out.faults;
    assert(f.ingress==(c.ticks-1)/29+1);
    assert(f.malformed==(c.ticks-1)/13+1);
    assert(f.count==(c.ticks-1)/17+1);
    assert(f.future==(c.ticks-1)/19+1);
    assert(f.stale==(c.ticks-1)/23);
    assert(submitted==applied+f.malformed+f.count+f.future+f.stale);
    require_reject(p,ApplyStatus::empty);
    out.outcome.digest=p.scheduler().fingerprint();
    return out;
}
}
int main() {
    test_faults_and_backpressure();
    test_repeated_lifecycle();
    // Original workloads, not retail player counts. Golden M1 case plus
    // variable-work scenarios at width/budget boundaries.
    const std::array<Case,13> cases{{
        {32,7,512,42,false},
        {0,0,2048,1,true},{1,0,2048,2,true},{1,1,2048,3,true},
        {8,1,2048,4,true},{16,4,2048,5,true},{32,7,2048,6,true},
        {32,32,2048,7,true},{64,8,2048,8,true},{64,64,2048,9,true},
        {128,1,2048,10,true},{128,16,2048,11,true},{128,128,2048,12,true}
    }};
    // Stable logical-state fingerprints and decision totals generated by the
    // original x86-64 reference, asserted on every host/emulated target.
    constexpr std::array<Outcome,13> golden{{
        {UINT64_C(0xce6a390fd9c7d8af),3584,UINT64_C(0x75e839b64e00a0ae)},
        {UINT64_C(0xb738e9451172d093),0,UINT64_C(0xe8c39405976937ec)},
        {UINT64_C(0x6d80c7fe6f3cd8cd),84,UINT64_C(0x4a427b6d43e6f194)},
        {UINT64_C(0xb1634269554fda9e),1927,UINT64_C(0xdd91d873051c7d34)},
        {UINT64_C(0x0459829365cad8c7),2515,UINT64_C(0x064f375f2151e53)},
        {UINT64_C(0xddf11342b5f576a8),8716,UINT64_C(0x6887a042930b74a4)},
        {UINT64_C(0x14e14ff9774d611e),15589,UINT64_C(0x7d9e3a855efc334e)},
        {UINT64_C(0x2ed7fdfccc5aabef),61664,UINT64_C(0x35d529bc299705ba)},
        {UINT64_C(0x2ba6befb721a71f),20120,UINT64_C(0x0400ae038d9d5820)},
        {UINT64_C(0xaacd18fe93724284),123328,UINT64_C(0x18ac59844a163c74)},
        {UINT64_C(0x8dd141dd8bf3a152),12595,UINT64_C(0xf1ac10bcaa09322b)},
        {UINT64_C(0xa8ff2755ac97fecd),40240,UINT64_C(0xba29f818e6c2aa3f)},
        {UINT64_C(0xb045cacea60cba1a),246656,UINT64_C(0xbdf4fae83eea2445)}
    }};
    std::uint64_t frames=0,decisions=0,total_ns=0;
    FaultCounts total_faults{};
    for(std::size_t i=0;i<cases.size();++i) {
        const auto& c=cases[i];
        const auto expected=reference(c);
        const auto start=std::chrono::steady_clock::now();
        const auto actual=run_threaded(c);
        const auto end=std::chrono::steady_clock::now();
        assert(actual.digest==expected.digest && actual.decisions==expected.decisions && actual.trace==expected.trace);
        assert(actual.digest==golden[i].digest && actual.decisions==golden[i].decisions && actual.trace==golden[i].trace);
        const auto faulted=run_faulted(c);
        assert(faulted.outcome.digest==golden[i].digest &&
               faulted.outcome.decisions==golden[i].decisions &&
               faulted.outcome.trace==golden[i].trace);
        total_faults.ingress+=faulted.faults.ingress;
        total_faults.malformed+=faulted.faults.malformed;
        total_faults.count+=faulted.faults.count;
        total_faults.future+=faulted.faults.future;
        total_faults.stale+=faulted.faults.stale;
        frames+=c.ticks;decisions+=actual.decisions;
        total_ns+=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count());
        std::cout << "case=" << i << " agents=" << c.count << " frames=" << c.ticks
                  << " decisions=" << actual.decisions << " digest=" << std::hex << actual.digest
                  << " trace=" << actual.trace << std::dec << "\n";
    }
    assert(frames==25088 && decisions==537018);
    assert(total_faults.ingress==870 && total_faults.malformed==1936 &&
           total_faults.count==1483 && total_faults.future==1323 && total_faults.stale==1090);
    std::cout << "PASS: " << cases.size() << " threaded pipeline cases, " << frames
              << " frames, " << decisions << " decisions, direct/threaded/golden replay equality\n"
              << "PASS: bounded ingress, malformed/order/count rejection, backpressure, reset and rollover\n"
              << "PASS: concurrent fault recovery, " << frames << " recovered frames, "
              << decisions << " replayed decisions, ingress=" << total_faults.ingress
              << " malformed=" << total_faults.malformed << " wrong_count=" << total_faults.count
              << " future=" << total_faults.future << " stale=" << total_faults.stale << "\n"
              << "pipeline_bytes=" << sizeof(FramePipeline) << " frame_bytes=" << sizeof(ObservationFrame)
              << " host_or_emulator_threaded_ns=" << total_ns << "\n";
}
