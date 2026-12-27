#include "bf3xenon/match_adapter.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <algorithm>
#include <cassert>
#include <iostream>

using namespace xenon;
using namespace xenon::portable;
namespace {
enum class Fault { none, begin, roster_id, roster_count, roster_duplicate,
    roster_session, observe, session, tick, missing_tick, count, identity, unknown_id,
    invalid_health, missing_health, delivery, delivery_after_accept, receipt_missing,
    receipt_session, receipt_tick, receipt_partial, receipt_excess, cleanup };
struct Mock {
    Fault fault=Fault::none;
    std::size_t count=0,budget=0;
    std::uint64_t session=0,tick=0;
    unsigned begins=0,observes=0,deliveries=0,ends=0;
    std::uint64_t decisions=0;
    bool active=false,shuffle=false,explicit_order=false;
    std::array<std::size_t,bot::max_agents> order{};
    bot::Scheduler reference{};
    bot::Config config{};
    std::array<bot::Observation,bot::max_agents> last{};
    static AgentId id(std::size_t i) {
        // Unsorted IDs, including extremes, distinct from ordinal positions.
        if(i==0)return UINT32_MAX;
        if(i==1)return 1;
        return static_cast<AgentId>(1000+((i*73)%128)*11);
    }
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
        batch.session=m.session;batch.count=m.count;
        if(m.fault!=Fault::missing_tick)batch.tick=tick;
        for(std::size_t i=0;i<m.count;++i)
            m.last[i]=bot::synthetic_observation(42,static_cast<std::uint32_t>(tick),static_cast<unsigned>(i));
        for(std::size_t i=0;i<m.count;++i) {
            const auto slot=m.explicit_order?m.order[i]:m.shuffle?
                ((tick%2?m.count-1-i:i)+tick%m.count)%m.count:i;
            batch.ids[i]=id(slot);
            batch.generations[i]=1;
            if(m.fault!=Fault::missing_health || i!=0)batch.values[i]=m.last[slot];
        }
        if(m.fault==Fault::session)++batch.session;
        if(m.fault==Fault::tick)++batch.tick;
        if(m.fault==Fault::count)batch.count=bot::max_agents+1;
        if(m.fault==Fault::identity)batch.ids[0]=batch.ids[1];
        if(m.fault==Fault::unknown_id)batch.ids[0]=42;
        if(m.fault==Fault::invalid_health)batch.values[0].health_pct=101;
        return true;
    }
    static bool deliver(void* p,const CommandBatch& commands,DeliveryReceipt& receipt) noexcept {
        auto& m=from(p);++m.deliveries;
        assert(m.active && commands.session==m.session && commands.tick==m.tick);
        assert(commands.count==m.budget);
        const auto first=m.reference.cursor();
        assert(m.reference.step(m.last.data(),m.count,m.budget).ok);
        for(std::size_t i=0;i<commands.count;++i) {
            const auto index=(first+i)%m.count;
            assert(commands.commands[i].id==id(index));
            assert(commands.commands[i].generation==1);
            assert(commands.commands[i].intent==m.reference.state(index)->intent);
        }
        if(m.fault==Fault::delivery)return false;
        ++m.tick;m.decisions+=commands.count;
        // Even with bad or missing receipts, external acceptance may already
        // have happened. Never allow the adapter to retry this batch.
        if(m.fault==Fault::delivery_after_accept)return false;
        if(m.fault==Fault::receipt_missing)return true;
        receipt={commands.session,commands.tick,commands.count};
        if(m.fault==Fault::receipt_session)++receipt.session;
        if(m.fault==Fault::receipt_tick)++receipt.tick;
        if(m.fault==Fault::receipt_partial)--receipt.accepted;
        if(m.fault==Fault::receipt_excess)++receipt.accepted;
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
    for(const auto old:{1u,2u}) {
        p=m.provider();p.version=old;
        assert(a.start(p,{2,1})==MatchStatus::unsupported);
    }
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
    for(const auto f:{Fault::observe,Fault::session,Fault::tick,Fault::missing_tick,
                      Fault::count,Fault::identity,Fault::unknown_id,Fault::invalid_health,
                      Fault::missing_health,Fault::delivery,Fault::delivery_after_accept,
                      Fault::receipt_missing,Fault::receipt_session,Fault::receipt_tick,
                      Fault::receipt_partial,Fault::receipt_excess}) {
        MatchAdapter a;Mock m;m.budget=1;
        assert(a.start(m.provider(),{2,1})==MatchStatus::ok);
        assert(a.advance()==MatchStatus::ok);
        const auto before=a.scheduler().fingerprint();
        m.fault=f;
        const bool delivery=f==Fault::delivery || f==Fault::delivery_after_accept;
        const bool receipt=f==Fault::receipt_missing || f==Fault::receipt_session ||
            f==Fault::receipt_tick || f==Fault::receipt_partial || f==Fault::receipt_excess;
        const auto expected=f==Fault::observe?MatchStatus::observation_failed:
            delivery?MatchStatus::delivery_failed:receipt?MatchStatus::bad_receipt:MatchStatus::bad_observation;
        assert(a.advance()==expected && a.state()==MatchState::faulted && a.delivered_ticks()==1);
        if(!delivery && !receipt)assert(a.scheduler().fingerprint()==before && m.deliveries==1);
        else assert(a.scheduler().tick()==2 && m.deliveries==2);
        if(receipt || f==Fault::delivery_after_accept)assert(m.tick==2 && m.decisions==2);
        const auto deliveries=m.deliveries;
        assert(a.advance()==MatchStatus::not_active && m.observes==2 && m.deliveries==deliveries);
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
void initial_tick_sentinels() {
    for(const auto f:{Fault::missing_tick,Fault::receipt_missing}) {
        MatchAdapter a;Mock m;m.budget=1;m.fault=f;
        assert(a.start(m.provider(),{2,1})==MatchStatus::ok);
        assert(a.advance()==(f==Fault::missing_tick?MatchStatus::bad_observation:MatchStatus::bad_receipt));
        assert(a.delivered_ticks()==0 && a.state()==MatchState::faulted);
        assert(a.stop()==MatchStatus::ok);
    }
}
void permutations() {
    constexpr unsigned count=5;
    MatchAdapter a;Mock m;m.budget=3;m.explicit_order=true;
    for(unsigned i=0;i<count;++i)m.order[i]=i;
    assert(a.start(m.provider(),{count,m.budget})==MatchStatus::ok);
    unsigned permutations=0;
    do {
        assert(a.advance()==MatchStatus::ok);
        assert(a.scheduler().fingerprint()==m.reference.fingerprint());
        ++permutations;
    } while(std::next_permutation(m.order.begin(),m.order.begin()+count));
    assert(permutations==120 && m.deliveries==120 && a.delivered_ticks()==120);
    assert(m.decisions==360 && a.stop()==MatchStatus::ok);
}
// Independent lifecycle provider: its generation table represents current
// command-addressable instances, and its scheduler reference uses canonical
// observations for unavailable slots. No actual engine calls or game data.
struct LifecycleMock {
    std::size_t count=0,budget=0;
    std::uint64_t session=0,tick=0,commands=0,suppressed=0,empty=0,attempts=0;
    bool active=false,scripted=false,race=false,missing_receipt=false;
    std::array<ActorGeneration,bot::max_agents> manual{},current{};
    std::array<bot::Observation,bot::max_agents> expected{};
    bot::Scheduler reference{};
    static LifecycleMock& from(void* p){return *static_cast<LifecycleMock*>(p);}
    static bool begin(void* p,std::size_t count,Roster& roster) noexcept {
        auto& m=from(p);assert(!m.active);
        m.active=true;m.count=count;m.tick=0;
        m.commands=m.suppressed=m.empty=m.attempts=0;
        assert(m.reference.reset(count));
        roster.session=++m.session;roster.count=count;
        for(std::size_t i=0;i<count;++i)roster.ids[i]=Mock::id(i);
        return true;
    }
    static ActorGeneration scheduled_generation(std::uint64_t tick,std::size_t slot) noexcept {
        // All unavailable every eighth tick. Staggered first appearance,
        // disappearance and replacement without an intervening absent tick.
        const auto phase=tick%8;
        if(!phase || (phase<=3 && slot%3==0) || (phase==4 && slot%2==0))return 0;
        return static_cast<ActorGeneration>(2*(tick/8)+(phase<5?1:2));
    }
    static bool observe(void* p,std::uint64_t tick,ObservationBatch& batch) noexcept {
        auto& m=from(p);assert(m.active && tick==m.tick);
        batch.session=m.session;batch.tick=tick;batch.count=m.count;
        for(std::size_t i=0;i<m.count;++i) {
            m.current[i]=m.scripted?m.manual[i]:scheduled_generation(tick,i);
            m.expected[i]=m.current[i]?bot::synthetic_observation(79,static_cast<std::uint32_t>(tick),
                                                                  static_cast<unsigned>(i)):bot::Observation{};
            if(!m.current[i])m.expected[i].health_pct=0;
        }
        for(std::size_t i=0;i<m.count;++i) {
            const auto slot=((tick%2?m.count-1-i:i)+tick%m.count)%m.count;
            batch.ids[i]=Mock::id(slot);
            // On an unavailable actor deliberately leave the observation
            // payload unset; the adapter, not the provider, canonicalizes it.
            if(m.current[slot]!=actor_generation_missing)batch.generations[i]=m.current[slot];
            if(m.current[slot])batch.values[i]=m.expected[slot];
        }
        return true;
    }
    static bool deliver(void* p,const CommandBatch& batch,DeliveryReceipt& receipt) noexcept {
        auto& m=from(p);++m.attempts;
        assert(m.active && batch.session==m.session && batch.tick==m.tick);
        const auto first=m.reference.cursor();
        assert(m.reference.step(m.expected.data(),m.count,m.budget).ok);
        std::size_t emitted=0;
        for(std::size_t i=0;i<m.budget;++i) {
            const auto index=(first+i)%m.count;
            if(!m.current[index])continue;
            assert(emitted<batch.count);
            const auto& command=batch.commands[emitted++];
            assert(command.id==Mock::id(index));
            assert(command.generation==m.current[index]);
            assert(command.intent==m.reference.state(index)->intent);
            // Simulate a replacement between observe and application. A
            // stale command must be rejected by the authoritative provider.
            if(m.race) {++m.current[index];return false;}
        }
        assert(emitted==batch.count);
        for(std::size_t i=emitted;i<bot::max_agents;++i)
            assert(batch.commands[i].id==0 && batch.commands[i].generation==actor_unavailable);
        ++m.tick;m.commands+=emitted;m.suppressed+=m.budget-emitted;
        if(!emitted)++m.empty;
        if(!m.missing_receipt)receipt={batch.session,batch.tick,emitted};
        return true;
    }
    static bool end(void* p) noexcept {auto& m=from(p);assert(m.active);m.active=false;return true;}
    MatchProvider provider() noexcept {return {adapter_version,required_capabilities,this,begin,observe,deliver,end};}
};
void lifecycle_failures() {
    for(const auto invalid:{actor_generation_missing,ActorGeneration{2},ActorGeneration{3}}) {
        MatchAdapter a;LifecycleMock m;m.budget=1;m.scripted=true;
        m.manual[0]=4;m.manual[1]=3;
        assert(a.start(m.provider(),{2,1})==MatchStatus::ok);
        assert(a.advance()==MatchStatus::ok);
        m.manual[1]=0;
        assert(a.advance()==MatchStatus::ok);
        // Slot 1 is not scheduled now, so stale or omitted data on even
        // an unscheduled slot must be detected before advancing anything.
        m.manual[1]=invalid;
        const auto before=a.scheduler().fingerprint();
        assert(a.advance()==(invalid==actor_generation_missing?MatchStatus::bad_observation:MatchStatus::bad_lifecycle));
        assert(a.state()==MatchState::faulted && a.delivered_ticks()==2);
        assert(a.scheduler().fingerprint()==before && m.attempts==2);
        assert(a.advance()==MatchStatus::not_active && m.attempts==2);
        assert(a.stop()==MatchStatus::ok);
    }
    // An available actor may be replaced with an increasing generation
    // without an observed absence, but can never regress.
    {
        MatchAdapter a;LifecycleMock m;m.budget=1;m.scripted=true;
        m.manual[0]=UINT32_MAX-2;
        assert(a.start(m.provider(),{1,1})==MatchStatus::ok);
        assert(a.advance()==MatchStatus::ok);
        m.manual[0]=UINT32_MAX-1;
        assert(a.advance()==MatchStatus::ok);
        m.manual[0]=UINT32_MAX-2;
        assert(a.advance()==MatchStatus::bad_lifecycle && m.attempts==2);
        assert(a.stop()==MatchStatus::ok);
        // A new session may start with a new generation numbering scheme.
        m.manual[0]=1;
        assert(a.start(m.provider(),{1,1})==MatchStatus::ok);
        assert(a.advance()==MatchStatus::ok && a.stop()==MatchStatus::ok);
    }
    {
        MatchAdapter a;LifecycleMock m;m.budget=1;m.scripted=true;
        m.manual[0]=actor_generation_missing;
        assert(a.start(m.provider(),{1,1})==MatchStatus::ok);
        assert(a.advance()==MatchStatus::bad_observation && m.attempts==0);
        assert(a.stop()==MatchStatus::ok);
    }
    {
        MatchAdapter a;LifecycleMock m;m.budget=1;m.scripted=true;
        m.manual[0]=7;m.race=true;
        assert(a.start(m.provider(),{1,1})==MatchStatus::ok);
        assert(a.advance()==MatchStatus::delivery_failed && a.delivered_ticks()==0);
        assert(a.scheduler().tick()==1 && m.attempts==1 && m.commands==0);
        assert(a.advance()==MatchStatus::not_active && m.attempts==1);
        assert(a.stop()==MatchStatus::ok);
    }
    {
        MatchAdapter a;LifecycleMock m;m.budget=1;m.scripted=true;m.missing_receipt=true;
        assert(a.start(m.provider(),{1,1})==MatchStatus::ok);
        assert(a.advance()==MatchStatus::bad_receipt && a.delivered_ticks()==0);
        assert(m.empty==1 && m.attempts==1 && m.commands==0);
        assert(a.advance()==MatchStatus::not_active && m.attempts==1);
        assert(a.stop()==MatchStatus::ok);
    }
}
void lifecycle_workloads() {
    std::uint64_t ticks=0,commands=0,suppressed=0,empty=0;unsigned sessions=0;
    for(unsigned count:{1u,2u,7u,32u,64u,128u}) for(unsigned budget:{1u,4u,16u,128u}) {
        if(budget>count)continue;
        MatchAdapter a;LifecycleMock m;m.budget=budget;
        for(unsigned iteration=0;iteration<2;++iteration) {
            assert(a.start(m.provider(),{count,budget})==MatchStatus::ok);
            for(unsigned tick=0;tick<256;++tick) {
                assert(a.advance()==MatchStatus::ok);
                assert(a.delivered_ticks()==tick+1);
                assert(a.scheduler().fingerprint()==m.reference.fingerprint());
            }
            assert(m.commands+m.suppressed==256*budget);
            assert(m.empty>=32 && m.attempts==256);
            assert(a.stop()==MatchStatus::ok && !m.active);
            ++sessions;ticks+=m.tick;commands+=m.commands;suppressed+=m.suppressed;empty+=m.empty;
        }
    }
    std::cout<<"PASS: "<<sessions<<" lifecycle sessions, "<<ticks<<" acknowledged ticks, "
             <<commands<<" generation-addressed commands, "<<suppressed<<" unavailable slots suppressed, "
             <<empty<<" empty batches acknowledged; stale/missing generation, replacement race, restart gates\n";
}
}
int main() {
    negotiation();failures();initial_tick_sentinels();permutations();
    lifecycle_failures();lifecycle_workloads();
    std::uint64_t ticks=0,decisions=0;unsigned sessions=0;
    for(unsigned count:{1u,2u,7u,32u,64u,128u}) for(unsigned budget:{1u,4u,16u,128u}) {
        if(budget>count)continue;
        Mock m;m.budget=budget;m.config.low_health_pct=static_cast<std::uint8_t>((count+budget)%101);
        MatchAdapter adapter;
        for(unsigned iteration=0;iteration<2;++iteration) {
            m.shuffle=iteration==1;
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
             <<"PASS: 120 exhaustive observation permutations, 360 additional commands; "
             <<"14 reordered sessions, receipt validation and no retry after uncertain acceptance\n"
             <<"adapter_bytes="<<sizeof(MatchAdapter)<<" (host or emulator ABI; not native console measurement)\n";
}
