#include "bf3xenon/diagnostic.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <array>
#include <cassert>
#include <iostream>

using namespace xenon;
using namespace xenon::portable;
namespace {
using Wire=std::array<std::uint8_t,diagnostic_bytes>;
bool equal(const Diagnostic& a,const Diagnostic& b) {
    return a.status==b.status && a.decisions==b.decisions && a.before==b.before &&
           a.after==b.after && a.fingerprint==b.fingerprint;
}
void contract() {
    const Diagnostic sample{ApplyStatus::applied,7,UINT64_C(0x0102030405060708),
        UINT64_C(0x0102030405060709),UINT64_C(0x89abcdef01234567)};
    const Wire golden{{0x42,0x58,0x44,0x31,1,1,0,7,
        1,2,3,4,5,6,7,8,1,2,3,4,5,6,7,9,0x89,0xab,0xcd,0xef,1,0x23,0x45,0x67}};
    Wire w{};assert(encode_diagnostic(sample,w.data(),w.size()) && w==golden);
    Diagnostic decoded{};assert(decode_diagnostic(w.data(),w.size(),decoded));
    assert(equal(sample,decoded));
    for(unsigned n=0;n<diagnostic_bytes;++n) {
        assert(!encode_diagnostic(sample,w.data(),n) && w==golden);
        assert(!decode_diagnostic(w.data(),n,decoded) && equal(sample,decoded));
    }
    assert(!decode_diagnostic(w.data(),w.size()+1,decoded));
    assert(!decode_diagnostic(nullptr,w.size(),decoded) && equal(sample,decoded));
    assert(!encode_diagnostic(sample,nullptr,w.size()));
    // Exhaust every byte value of header/version/status/count independently.
    unsigned rejects=0,accepts=0;
    for(unsigned i=0;i<8;++i) for(unsigned value=0;value<256;++value) {
        w=golden;w[i]=static_cast<std::uint8_t>(value);
        const bool expected=i<4?value==golden[i]:i==4?value==1:i==5?value==1:
                            i==6?value==0:value<=bot::max_agents;
        decoded=sample;
        assert(decode_diagnostic(w.data(),w.size(),decoded)==expected);
        if(expected) {Wire round{};assert(encode_diagnostic(decoded,round.data(),round.size()) && round==w);++accepts;}
        else {assert(equal(decoded,sample));++rejects;}
    }
    w=golden;
    Diagnostic bad=sample;bad.before=UINT64_MAX;bad.after=0;
    assert(!encode_diagnostic(bad,w.data(),w.size()) && w==golden);
    bad=sample;bad.status=static_cast<ApplyStatus>(255);
    assert(!encode_diagnostic(bad,w.data(),w.size()) && w==golden);
    bad=sample;bad.decisions=bot::max_agents+1;
    assert(!encode_diagnostic(bad,w.data(),w.size()) && w==golden);
    DiagnosticTrace trace;
    assert(trace.append(golden.data(),golden.size()));
    const auto old=trace.fingerprint();
    assert(old==UINT64_C(0x58b9dcb874a4a9a4));
    // Naive repeated applied record is discontinuous.
    assert(!trace.append(golden.data(),golden.size()));
    bad={ApplyStatus::wrong_tick,0,sample.after,sample.after,sample.fingerprint+1};
    assert(encode_diagnostic(bad,w.data(),w.size()));
    assert(!trace.append(w.data(),w.size()));
    assert(trace.count()==1 && trace.fingerprint()==old);
    std::cout<<"PASS: BXD1 canonical vector, "<<rejects<<" invalid and "<<accepts
             <<" valid header mutations, exact bounds, atomic rejection\n";
}
struct TraceResult {std::uint64_t hash,count,state;};
TraceResult replay(bool faults) {
    FramePipeline pipeline;
    constexpr std::size_t count=32,budget=7;
    assert(pipeline.reset(count));
    bot::Scheduler reference;
    assert(reference.reset(count));
    DiagnosticTrace trace;
    std::array<bot::Observation,bot::max_agents> observations{};
    auto apply=[&](ApplyStatus expected) {
        Diagnostic record{};
        record.before=pipeline.scheduler().tick();
        const auto result=pipeline.try_apply();
        record.status=result.status;record.decisions=result.decisions;
        record.after=pipeline.scheduler().tick();record.fingerprint=pipeline.scheduler().fingerprint();
        assert(record.status==expected);
        assert(record.after==reference.tick() && record.fingerprint==reference.fingerprint());
        assert(record.decisions==(expected==ApplyStatus::applied?budget:0));
        Wire bytes{};assert(encode_diagnostic(record,bytes.data(),bytes.size()));
        assert(trace.append(bytes.data(),bytes.size()));
    };
    for(unsigned t=0;t<256;++t) {
        for(unsigned i=0;i<count;++i) observations[i]=bot::synthetic_observation(42,t,i);
        if(faults && t%5==0) {
            apply(ApplyStatus::empty);
            assert(pipeline.try_submit(t+1,observations.data(),count,budget)==SubmitStatus::queued);
            apply(ApplyStatus::wrong_tick);
            assert(pipeline.try_submit(t,observations.data(),count-1,budget)==SubmitStatus::queued);
            apply(ApplyStatus::wrong_count);
            ObservationFrame malformed{};
            malformed.byte_count=snapshot_header_bytes;malformed.decision_budget=budget;
            assert(pipeline.try_submit_frame(malformed)==SubmitStatus::queued);
            apply(ApplyStatus::malformed);
        }
        assert(pipeline.try_submit(t,observations.data(),count,budget)==SubmitStatus::queued);
        assert(reference.step(observations.data(),count,budget).ok);
        apply(ApplyStatus::applied);
    }
    assert(pipeline.scheduler().tick()==256);
    return {trace.fingerprint(),trace.count(),pipeline.scheduler().fingerprint()};
}
}
int main() {
    contract();
    const auto clean=replay(false),faults=replay(true);
    assert(clean.count==256 && faults.count==464);
    assert(clean.state==faults.state && clean.hash!=faults.hash);
    // Freeze logical trace bytes, not host timing, enum layout or object padding.
    assert(clean.hash==UINT64_C(0xcb5dc91ef6d21bfc));
    assert(faults.hash==UINT64_C(0xccaf2c08936e3a18));
    assert(clean.state==UINT64_C(0xd1cc8d49015d008a));
    std::cout<<"PASS: deterministic clean/fault diagnostic traces, count="<<clean.count
             <<'/'<<faults.count<<", hashes="<<std::hex<<clean.hash<<'/'<<faults.hash
             <<", final_state="<<clean.state<<'\n';
}
