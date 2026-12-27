#include "bf3xenon/match_adapter.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <cassert>
#include <iostream>

using namespace xenon;
using namespace xenon::portable;
namespace {
enum class Fault { none, begin, roster_id, roster_count, roster_duplicate,
    roster_session, observe, session, tick, count, identity, invalid_health,
    missing_health, delivery, cleanup };
struct Mock {
    Fault fault=Fault::none;
    std::size_t count=0,budget=0;
    std::uint64_t session=0,tick=0;
    unsigned begins=0,observes=0,deliveries=0,ends=0;
    std::uint64_t decisions=0;
    bool active=false;
    bot::Scheduler reference{};
    bot::Config config{};
    std::array<bot::Observation,bot::max_agents> last{};
    static AgentId id(std::size_t i) {return static_cast<AgentId>(1000+i*11);}
    static Mock& from(void* p){return *static_cast<Mock*>(p);}
    static bool begin(void* p,std::size_t n,Roster& r) noexcept {
        auto& m=from(p);++m.begins;
        assert(!m.active);
        if(m.fault==Fault::begin)return false;
        m.active=true;m.count=n;m.tick=0;
        assert(m.reference.reset(n,m.config));
        r.session=++m.session;r.count=n;
        for(std::size_t i=0;i<n;++i)r.ids[i]=id(i);
        if(m.fault==Fault::roster_id)r.ids[0]=0;
        if(m.fault==Fault::roster_count)r.count=bot::max_agents+1;
        if(m.fault==Fault::roster_duplicate)r.ids[1]=r.ids[0];
        if(m.fault==Fault::roster_session)r.session=0;
        return true;
    }
    static bool observe(void* p,std::uint64_t tick,ObservationBatch& batch) noexcept {
        auto& m=from(p);++m.observes;
        assert(m.active && tick==m.tick);
        if(m.fault==Fault::observe)return false;
        batch.session=m.session;batch.tick=tick;batch.count=m.count;
        for(std::size_t i=0;i<m.count;++i) {
            batch.ids[i]=id(i);
            m.last[i]=bot::synthetic_observation(42,static_cast<std::uint32_t>(tick),static_cast<unsigned>(i));
            if(m.fault!=Fault::missing_health || i!=0)batch.values[i]=m.last[i];
        }
        if(m.fault==Fault::session)++batch.session;
        if(m.fault==Fault::tick)++batch.tick;
        if(m.fault==Fault::count)batch.count=bot::max_agents+1;
        if(m.fault==Fault::identity)batch.ids[0]=id(1);
        if(m.fault==Fault::invalid_health)batch.values[0].health_pct=101;
        return true;
    }
    static bool deliver(void* p,const CommandBatch& commands) noexcept {
        auto& m=from(p);++m.deliveries;
        assert(m.active && commands.session==m.session && commands.tick==m.tick);
        assert(commands.count==m.budget);
        const auto first=m.reference.cursor();
        assert(m.reference.step(m.last.data(),m.count,m.budget).ok);
        for(std::size_t i=0;i<commands.count;++i) {
            const auto index=(first+i)%m.count;
            assert(commands.commands[i].id==id(index));
            assert(commands.commands[i].intent==m.reference.state(index)->intent);
        }
        if(m.fault==Fault::delivery)return false;
        ++m.tick;m.decisions+=commands.count;
        return true;
    }
    static bool end(void* p) noexcept {
        auto& m=from(p);++m.ends;assert(m.active);
        if(m.fault==Fault::cleanup)return false;
        m.active=false;return true;
    }
    MatchProvider provider() noexcept {
        return {adapter_version,required_capabilities,this,begin,observe,deliver,end};
    }
};
void negotiation() {
    MatchAdapter a;Mock m;m.budget=1;
    auto p=m.provider();
    for(unsigned i=0;i<5;++i) {
        p.capabilities=required_capabilities&~(1u<<i);
        assert(a.start(p,{2,1})==MatchStatus::unsupported);
    }
    p=m.provider();p.version=adapter_version+1;
    assert(a.start(p,{2,1})==MatchStatus::unsupported);
    p=m.provider();p.begin=nullptr;assert(a.start(p,{2,1})==MatchStatus::unsupported);
    p=m.provider();p.observe=nullptr;assert(a.start(p,{2,1})==MatchStatus::unsupported);
    p=m.provider();p.deliver=nullptr;assert(a.start(p,{2,1})==MatchStatus::unsupported);
    p=m.provider();p.end=nullptr;assert(a.start(p,{2,1})==MatchStatus::unsupported);
    p=m.provider();
    for(const auto req:{MatchRequest{0,1},MatchRequest{bot::max_agents+1,1},
                       MatchRequest{2,0},MatchRequest{2,3},MatchRequest{2,1,{101}}})
        assert(a.start(p,req)==MatchStatus::bad_request);
    assert(a.advance()==MatchStatus::not_active && a.stop()==MatchStatus::ok);
    assert(!m.begins && !m.observes && !m.deliveries && !m.ends);
    m.fault=Fault::begin;
    assert(a.start(p,{2,1})==MatchStatus::begin_failed && a.state()==MatchState::idle);
    assert(!m.active && !m.ends);
}
void failures() {
    for(const auto f:{Fault::roster_id,Fault::roster_count,Fault::roster_duplicate,Fault::roster_session}) {
        MatchAdapter a;Mock m;m.fault=f;
        assert(a.start(m.provider(),{2,1})==MatchStatus::bad_roster);
        assert(a.state()==MatchState::faulted && a.advance()==MatchStatus::not_active);
        assert(!m.observes&&!m.deliveries && a.stop()==MatchStatus::ok && m.ends==1);
    }
    for(const auto f:{Fault::observe,Fault::session,Fault::tick,Fault::count,Fault::identity,
                      Fault::invalid_health,Fault::missing_health,Fault::delivery}) {
        MatchAdapter a;Mock m;m.budget=1;
        assert(a.start(m.provider(),{2,1})==MatchStatus::ok);
        assert(a.advance()==MatchStatus::ok);
        const auto before=a.scheduler().fingerprint();
        m.fault=f;
        const auto expected=f==Fault::observe?MatchStatus::observation_failed:
            f==Fault::delivery?MatchStatus::delivery_failed:MatchStatus::bad_observation;
        assert(a.advance()==expected && a.state()==MatchState::faulted && a.delivered_ticks()==1);
        if(f!=Fault::delivery)assert(a.scheduler().fingerprint()==before && m.deliveries==1);
        else assert(a.scheduler().tick()==2 && m.deliveries==2);
        assert(a.advance()==MatchStatus::not_active && m.observes==2);
        assert(a.start(m.provider(),{2,1})==MatchStatus::already_started);
        m.fault=Fault::cleanup;
        assert(a.stop()==MatchStatus::cleanup_failed && a.state()==MatchState::faulted);
        m.fault=Fault::none;
        assert(a.stop()==MatchStatus::ok && m.ends==2 && !m.active);
        assert(a.stop()==MatchStatus::ok && m.ends==2);
        assert(a.start(m.provider(),{2,1})==MatchStatus::ok && a.delivered_ticks()==0);
        assert(a.advance()==MatchStatus::ok && a.stop()==MatchStatus::ok);
    }
}
}
int main() {
    negotiation();failures();
    std::uint64_t ticks=0,decisions=0;unsigned sessions=0;
    for(unsigned count:{1u,2u,7u,32u,64u,128u}) for(unsigned budget:{1u,4u,16u,128u}) {
        if(budget>count)continue;
        Mock m;m.budget=budget;m.config.low_health_pct=static_cast<std::uint8_t>((count+budget)%101);
        MatchAdapter adapter;
        for(unsigned iteration=0;iteration<2;++iteration) {
            assert(adapter.start(m.provider(),{count,budget,m.config})==MatchStatus::ok);
            assert(adapter.start(m.provider(),{count,budget,m.config})==MatchStatus::already_started);
            for(unsigned tick=0;tick<256;++tick) {
                assert(adapter.advance()==MatchStatus::ok);
                assert(adapter.scheduler().fingerprint()==m.reference.fingerprint());
                assert(adapter.delivered_ticks()==tick+1);
                ++ticks;decisions+=budget;
            }
            assert(adapter.stop()==MatchStatus::ok && !m.active);++sessions;
        }
        assert(m.begins==2 && m.ends==2 && m.observes==512 && m.deliveries==512);
    }
    std::cout<<"PASS: "<<sessions<<" independent mock sessions, "<<ticks<<" delivered ticks, "
             <<decisions<<" validated commands, capability/roster/fault/cleanup gates\n"
             <<"adapter_bytes="<<sizeof(MatchAdapter)<<" (host or emulator ABI; not native console measurement)\n";
}
