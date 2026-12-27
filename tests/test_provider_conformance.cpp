#include "bf3xenon/provider_conformance.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <cassert>
#include <iostream>

using namespace xenon;
using namespace xenon::portable;
namespace {
enum class Fault {
    none, preflight_unavailable, preflight_busy, begin_false, begin_leak,bad_roster,
    session_unavailable,session_mismatch,session_duplicate,session_oversized,drop_event,wrong_generation,wrong_intent,
    duplicate_event,stale_event,wrong_event_id,wrong_event_session,events_unavailable,missing_events,oversized_events,empty_event,
    delivery_false,bad_receipt,cleanup_fail,cleanup_lie,cleanup_witness
};
struct Actor {
    ActorGeneration generation=0;
    bot::Intent last=bot::Intent::hold;
};
struct World {
    std::uint64_t session=0,tick=0;
    std::size_t count=0;
    bool active=false;
    std::array<Actor,bot::max_agents> actors{};
    CommandBatch ledger{};
    static AgentId id(std::size_t i) noexcept {return static_cast<AgentId>(100+13*i);}
    bool apply(const Command& cmd) noexcept {
        for(std::size_t i=0;i<count;++i) {
            auto& actor=actors[i];
            if(id(i)==cmd.id && actor.generation!=0 && actor.generation==cmd.generation) {
                actor.last=cmd.intent;
                // Record accepted action from changed world state, not receipt.
                ledger.commands[ledger.count++]={id(i),actor.generation,actor.last};
                return true;
            }
        }
        return false;
    }
};
struct Producer {
    World* world=nullptr;Fault fault=Fault::none;
    unsigned begins=0,observes=0,deliveries=0,ends=0;
    static Producer& from(void* p) noexcept {return *static_cast<Producer*>(p);}
    static bool begin(void* p,std::size_t n,Roster& r) noexcept {
        auto& s=from(p);auto& w=*s.world;++s.begins;
        assert(!w.active);
        if(s.fault==Fault::begin_false)return false;
        w.active=true;w.count=n;w.tick=0;++w.session;
        if(s.fault==Fault::begin_leak)return false;
        r.session=w.session;r.count=n;
        for(std::size_t i=0;i<n;++i)r.ids[i]=World::id(i);
        if(s.fault==Fault::bad_roster)r.ids[0]=0;
        return true;
    }
    static bool observe(void* p,std::uint64_t tick,ObservationBatch& b) noexcept {
        auto& s=from(p);auto& w=*s.world;++s.observes;
        assert(w.active && tick==w.tick);
        b.session=w.session;b.tick=tick;b.count=w.count;
        for(std::size_t i=0;i<w.count;++i) {
            const auto slot=w.count-1-i;
            auto& a=w.actors[slot];
            a.generation=tick%4?static_cast<ActorGeneration>(tick/4+1):0;
            b.ids[i]=World::id(slot);b.generations[i]=a.generation;
            if(a.generation)b.values[i]=bot::synthetic_observation(13,static_cast<std::uint32_t>(tick),static_cast<unsigned>(slot));
        }
        return true;
    }
    static bool deliver(void* p,const CommandBatch& b,DeliveryReceipt& r) noexcept {
        auto& s=from(p);auto& w=*s.world;++s.deliveries;
        assert(w.active && b.session==w.session && b.tick==w.tick);
        w.ledger={};w.ledger.session=w.session;w.ledger.tick=w.tick;
        for(std::size_t i=0;i<b.count;++i) {
            if(w.tick==1 && s.fault==Fault::drop_event && i==0)continue;
            auto cmd=b.commands[i];
            if(w.tick==1 && s.fault==Fault::wrong_intent && i==0)
                cmd.intent=cmd.intent==bot::Intent::hold?bot::Intent::engage:bot::Intent::hold;
            assert(w.apply(cmd));
        }
        if(w.tick==1 && s.fault==Fault::delivery_false)return false;
        r={b.session,b.tick,b.count};
        if(w.tick==1 && s.fault==Fault::bad_receipt)++r.accepted;
        ++w.tick;
        return true;
    }
    static bool end(void* p) noexcept {
        auto& s=from(p);auto& w=*s.world;++s.ends;assert(w.active);
        if(s.fault==Fault::cleanup_fail)return false;
        if(s.fault!=Fault::cleanup_lie)w.active=false;
        return true;
    }
    MatchProvider provider() noexcept {return {adapter_version,required_capabilities,this,begin,observe,deliver,end};}
};
struct Observer {
    World* world=nullptr;Producer* producer=nullptr;Fault fault=Fault::none;
    unsigned sessions=0,events=0;
    static Observer& from(void* p) noexcept {return *static_cast<Observer*>(p);}
    static bool session(void* p,SessionEvidence& e) noexcept {
        auto& s=from(p);auto& w=*s.world;++s.sessions;
        if(s.fault==Fault::preflight_unavailable ||
           (s.fault==Fault::session_unavailable && w.active) ||
           (s.fault==Fault::cleanup_witness && s.producer->ends && !w.active))return false;
        e.state=w.active?WitnessState::active:WitnessState::idle;
        e.roster.session=w.active?w.session:0;e.roster.count=w.active?w.count:0;
        if(s.fault==Fault::preflight_busy && !s.producer->begins)e.state=WitnessState::active;
        for(std::size_t i=0;i<e.roster.count;++i)e.roster.ids[i]=World::id(e.roster.count-1-i);
        if(w.active) {
            if(s.fault==Fault::session_mismatch)++e.roster.session;
            if(s.fault==Fault::session_duplicate)e.roster.ids[1]=e.roster.ids[0];
            if(s.fault==Fault::session_oversized)e.roster.count=bot::max_agents+1;
        }
        return true;
    }
    static bool events_read(void* p,std::uint64_t session,std::uint64_t tick,CommandBatch& b) noexcept {
        auto& s=from(p);auto& w=*s.world;++s.events;
        assert(session==w.session && tick==w.ledger.tick && w.active);
        if(s.fault==Fault::events_unavailable && tick==1)return false;
        if(s.fault==Fault::missing_events && tick==1)return true;
        b.session=w.ledger.session;b.tick=w.ledger.tick;b.count=w.ledger.count;
        for(std::size_t i=0;i<b.count;++i)b.commands[i]=w.ledger.commands[b.count-1-i];
        if(tick==1) {
            if(s.fault==Fault::wrong_generation)++b.commands[0].generation;
            if(s.fault==Fault::duplicate_event)b.commands[1]=b.commands[0];
            if(s.fault==Fault::stale_event)--b.tick;
            if(s.fault==Fault::wrong_event_id)b.commands[0].id=1;
            if(s.fault==Fault::wrong_event_session)++b.session;
            if(s.fault==Fault::oversized_events)b.count=bot::max_agents+1;
        }
        if(tick==0 && s.fault==Fault::empty_event)b.count=1;
        return true;
    }
    ProviderWitness witness() noexcept {return {this,session,events_read};}
};
struct Fixture {
    World world{};
    Producer producer{&world};
    Observer observer{&world,&producer};
    ProviderConformance probe{};
    void fault(Fault f) noexcept {producer.fault=f;observer.fault=f;}
    bool run(std::size_t n=4,std::size_t budget=2,std::size_t ticks=4) noexcept {
        return probe.run(producer.provider(),observer.witness(),{n,budget},ticks);
    }
    const ConformanceReport& report() const noexcept {return probe.report();}
};
void success() {
    std::uint64_t ticks=0,commands=0;unsigned sessions=0;
    for(unsigned n:{1u,4u,16u,64u,128u})for(unsigned budget:{1u,4u,16u,128u}) {
        if(budget>n)continue;
        Fixture f;
        for(unsigned pass=0;pass<2;++pass) {
            assert(f.run(n,budget,128));
            const auto& r=f.report();
            assert(r.passed() && r.verified_ticks==128 && r.verified_commands==96*budget);
            assert(!f.world.active && !f.probe.retry_cleanup());
            ticks+=r.verified_ticks;commands+=r.verified_commands;++sessions;
        }
        assert(f.producer.begins==2 && f.producer.ends==2 && f.producer.deliveries==256);
        assert(f.observer.sessions==6 && f.observer.events==256);
    }
    std::cout<<"PASS: "<<sessions<<" witness-checked sessions, "<<ticks
             <<" ticks, "<<commands<<" independently read-back events (synthetic world)\n";
}
void negotiation() {
    Fixture f;
    assert(!f.run(4,2,0) && f.report().status==ConformanceStatus::bad_request);
    assert(!f.run(4,2,max_conformance_ticks+1));
    assert(!f.run(0,0,1));
    auto p=f.producer.provider();p.deliver=nullptr;
    assert(!f.probe.run(p,f.observer.witness(),{4,2},1));
    auto w=f.observer.witness();w.events=nullptr;
    assert(!f.probe.run(f.producer.provider(),w,{4,2},1));
    assert(!f.producer.begins && !f.observer.sessions);
    p=f.producer.provider();p.version=adapter_version-1;
    assert(!f.probe.run(p,f.observer.witness(),{4,2},1) &&
           f.report().adapter_status==MatchStatus::unsupported);
    p=f.producer.provider();p.capabilities=0;
    assert(!f.probe.run(p,f.observer.witness(),{4,2},1) && !f.producer.begins);
    f.fault(Fault::preflight_unavailable);
    assert(!f.run() && f.report().status==ConformanceStatus::preflight_unavailable);
    f.fault(Fault::preflight_busy);
    assert(!f.run() && f.report().status==ConformanceStatus::preflight_busy);
    assert(!f.producer.begins && !f.producer.ends);
    f.fault(Fault::none);
    assert(f.run());
}
void failures() {
    for(auto fault:{Fault::begin_false,Fault::bad_roster,Fault::session_unavailable,Fault::session_mismatch,
                    Fault::session_duplicate,Fault::session_oversized,Fault::drop_event,Fault::wrong_generation,
                    Fault::wrong_intent,Fault::duplicate_event,Fault::stale_event,Fault::wrong_event_id,
                    Fault::wrong_event_session,Fault::events_unavailable,Fault::missing_events,
                    Fault::oversized_events,Fault::empty_event,
                    Fault::delivery_false,Fault::bad_receipt}) {
        Fixture f;f.fault(fault);assert(!f.run());
        const auto& r=f.report();
        assert(!r.passed() && r.cleanup==CleanupStatus::verified && !f.world.active);
        const bool session_mismatch=fault==Fault::session_mismatch || fault==Fault::session_duplicate ||
            fault==Fault::session_oversized;
        const auto status=fault==Fault::session_unavailable?ConformanceStatus::session_unavailable:
            session_mismatch?ConformanceStatus::session_mismatch:
            fault==Fault::events_unavailable?ConformanceStatus::events_unavailable:
            (fault==Fault::begin_false || fault==Fault::bad_roster || fault==Fault::delivery_false ||
             fault==Fault::bad_receipt)?ConformanceStatus::adapter_failed:ConformanceStatus::events_mismatch;
        assert(r.status==status);
        if(fault==Fault::begin_false)assert(f.producer.ends==0 && f.producer.deliveries==0);
        else assert(f.producer.ends==1);
        if(fault==Fault::begin_false || fault==Fault::bad_roster ||
           session_mismatch || fault==Fault::session_unavailable)
            assert(f.producer.observes==0 && f.producer.deliveries==0 && f.observer.events==0);
        else if(fault==Fault::empty_event)
            assert(f.producer.deliveries==1 && r.verified_ticks==0 && f.observer.events==1);
        else {
            assert(f.producer.deliveries==2 && r.verified_ticks==1 && r.verified_commands==0);
            assert(f.observer.events==((fault==Fault::delivery_false || fault==Fault::bad_receipt)?1:2));
        }
    }
}
void cleanup_failures() {
    for(auto fault:{Fault::begin_leak,Fault::cleanup_fail,Fault::cleanup_lie,Fault::cleanup_witness}) {
        Fixture f;f.fault(fault);assert(!f.run());
        const auto expected=fault==Fault::cleanup_fail?CleanupStatus::provider_failed:
            fault==Fault::cleanup_witness?CleanupStatus::witness_unavailable:CleanupStatus::witness_mismatch;
        assert(f.report().cleanup==expected);
        const auto begins=f.producer.begins,ends=f.producer.ends;
        assert(!f.run() && f.producer.begins==begins && f.producer.ends==ends);
        f.fault(Fault::none);
        if(fault==Fault::begin_leak || fault==Fault::cleanup_lie)f.world.active=false; // independent resolution
        assert(f.probe.retry_cleanup() && f.report().cleanup==CleanupStatus::verified);
        assert(f.producer.ends==ends+(fault==Fault::cleanup_fail?1u:0u));
        assert(!f.probe.retry_cleanup());
        assert(f.run());
    }
}
}
int main() {
    negotiation();failures();cleanup_failures();success();
    std::cout<<"PASS: request/preflight gates, missing/false/stale/duplicate/altered event readback, empty tick, receipt and cleanup disagreement; no automatic retries\n"
             <<"conformance_bytes="<<sizeof(ProviderConformance)<<" (host or emulator ABI; not native console measurement)\n";
}
