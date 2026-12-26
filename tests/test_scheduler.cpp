#include "bf3xenon/bot_scheduler.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <array>
#include <cassert>
#include <iostream>

using namespace xenon::bot;

static std::uint64_t replay(std::uint32_t seed, std::size_t budget) {
    Scheduler s;
    assert(s.reset(32));
    std::array<Observation,max_agents> o{};
    for (std::uint32_t t=0;t<512;++t) {
        for (std::size_t j=0;j<s.size();++j)
            o[j]=synthetic_observation(seed,t,static_cast<std::uint32_t>(j));
        const auto r=s.step(o.data(),s.size(),budget);
        assert(r.ok && r.decisions==budget);
    }
    return s.fingerprint();
}

int main() {
    Scheduler s;
    std::array<Observation,max_agents> o{};
    assert(s.reset(17));
    o[0].ammo=1; o[0].opponent_visible=true;
    auto r=s.step(o.data(),17,5);
    assert(r.ok && r.decisions==5 && s.cursor()==5 && s.tick()==1);
    assert(s.state(0)->intent==Intent::engage && s.state(0)->last_tick==1);
    assert(!s.state(5)->has_decision && !s.state(17));
    const auto before=s.fingerprint();
    // Invalid input must not mutate the scheduler.
    assert(!s.step(nullptr,17,5).ok && s.fingerprint()==before);
    assert(!s.step(o.data(),16,5).ok && s.fingerprint()==before);
    assert(!s.reset(max_agents+1) && s.fingerprint()==before);
    assert(!s.reset(17,Config{101}) && s.fingerprint()==before);
    o[6].health_pct=101;
    assert(!s.step(o.data(),17,5).ok && s.fingerprint()==before);
    o[6].health_pct=100;
    assert(s.step(o.data(),17,0).ok && s.cursor()==5 && s.tick()==2);
    assert(s.state(0)->last_tick==1);

    // Exhaustive population/budget grid: fairness, deterministic bounded work,
    // cursor wrapping, and no agent refreshed twice in the same tick.
    for (std::size_t n=1;n<=max_agents;++n) {
        for (std::size_t b=1;b<=n;++b) {
            assert(s.reset(n));
            const auto period=(n+b-1)/b;
            std::uint64_t total=0;
            for (std::size_t t=1;t<=2*period+2;++t) {
                auto rr=s.step(o.data(),n,b);
                assert(rr.ok && rr.decisions==b);
                total+=b;
                assert(s.cursor()==(total%n));
                std::uint64_t counted=0;
                for (std::size_t i=0;i<n;++i) {
                    const auto& a=*s.state(i);
                    counted+=a.decision_count;
                    if (t>=period) {
                        assert(a.has_decision && a.last_tick<=t);
                        assert(t-a.last_tick<period);
                    }
                    assert(a.decision_count<=t);
                }
                assert(counted==total);
            }
        }
    }

    // Oversized budget is clamped; zero-agent roster remains valid.
    assert(s.reset(3));
    r=s.step(o.data(),3,1000);
    assert(r.ok && r.decisions==3 && s.cursor()==0);
    assert(s.reset(0));
    r=s.step(nullptr,0,5);
    assert(r.ok && r.decisions==0 && s.tick()==1);
    const auto a=replay(42,7), b=replay(42,7), c=replay(43,7);
    assert(a==b && a!=c && a!=replay(42,8));
    assert(a==UINT64_C(0xce6a390fd9c7d8af)); // cross-host golden replay
    std::cout << "PASS: 8,256 population/budget combinations; replay, fairness and rejection tests\n"
              << "Replay fingerprint: " << std::hex << a << "\n";
}
