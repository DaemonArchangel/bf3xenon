#include "bf3xenon/motion_bridge.hpp"
#include <cassert>
#include <iostream>
#include <algorithm>
#include <limits>
using namespace xenon;
using namespace xenon::nav;
using namespace xenon::portable;

namespace {
const Point points[] = {{0,0},{10,0},{20,0},{30,0},{40,0}};
const Edge edges[] = {{0,1,1},{1,2,1},{2,3,1},{3,0,1},{1,0,1},{2,1,1},{3,2,1}};
std::uint64_t frames=0, commands=0, moves=0, sparse_moves=0, claims_rejected=0,
              arrivals=0, unavailable=0, terminal=0;
std::uint64_t digest=UINT64_C(14695981039346656037);
void mix(std::uint64_t v) {
    for (unsigned b=0;b<8;++b) {
        digest ^= (v>>(b*8))&255u;
        digest *= UINT64_C(1099511628211);
    }
}
struct Fixture {
    GoalPool pool;
    MotionBridge bridge;
    Roster roster{};
    NavigationFrame frame{};
    CommandBatch batch{};
    GoalTicket cover{}, supply{}, objective{};
    Fixture() {
        roster.session=11; roster.count=2; roster.ids[0]=17; roster.ids[1]=3;
        assert(pool.configure(5,points,edges,7));
        cover=pool.request(1).ticket; supply=pool.request(2).ticket;
        objective=pool.request(3).ticket;
        frame.session=batch.session=roster.session;
        frame.count=2; frame.tick=batch.tick=0;
        for (std::size_t i=0;i<2;++i)
            frame.samples[i]={roster.ids[i],1,true,0,points[0],cover,supply,objective};
        assert(bridge.start(roster,3,{0,1,3})==BridgeStatus::ok);
    }
    void ready() { assert(pool.step(max_nodes).status==PoolStepStatus::complete); }
    void cmd(std::size_t i,bot::Intent intent) {
        batch.commands[batch.count++]={frame.samples[i].id,frame.samples[i].generation,intent};
    }
    const MotionBatch& step() {
        assert(bridge.advance(pool,batch,frame)==BridgeStatus::ok);
        ++frame.tick; ++batch.tick; batch.count=0;
        assert(bridge.latest() && bridge.latest()->count==2);
        return *bridge.latest();
    }
};
void zero(const RoutedMotion& r, MotionGate gate) {
    assert(r.gate==gate && !r.movement.axis_x && !r.movement.axis_y);
}
void moving(const RoutedMotion& r, GoalTicket ticket, Node target) {
    assert(r.gate==MotionGate::follow && r.movement.status==FollowStatus::moving &&
           r.movement.target==target && same_ticket(r.ticket,ticket));
    assert(r.movement.axis_x || r.movement.axis_y);
}
void claim_once(Fixture& f,const RoutedMotion& r) {
    assert(f.bridge.claim(f.pool,r,r.session,r.tick,r.actor,r.ticket));
    assert(!f.bridge.claim(f.pool,r,r.session,r.tick,r.actor,r.ticket));
}
void focused() {
    Fixture f;
    f.cmd(0,bot::Intent::advance_objective);
    const auto& waiting=f.step();
    zero(waiting.records[0],MotionGate::waiting_plan);
    zero(waiting.records[1],MotionGate::undecided);
    f.ready();
    const auto first=f.step().records[0]; // no new policy: fresh motion
    moving(first,f.objective,1);
    auto bad=first; ++bad.movement.axis_y;
    assert(!f.bridge.claim(f.pool,bad,bad.session,bad.tick,bad.actor,bad.ticket));
    bad=first; bad.ticket=f.cover; // same numeric revision, different goal
    assert(bad.ticket.revision==first.ticket.revision);
    assert(!f.bridge.claim(f.pool,bad,bad.session,bad.tick,bad.actor,bad.ticket));
    assert(!f.bridge.claim(f.pool,first,first.session+1,first.tick,first.actor,first.ticket));
    assert(!f.bridge.claim(f.pool,first,first.session,first.tick+1,first.actor,first.ticket));
    assert(!f.bridge.claim(f.pool,first,first.session,first.tick,{17,2},first.ticket));
    assert(!f.bridge.claim(f.pool,first,first.session,first.tick,first.actor,f.cover));
    claim_once(f,first);
    f.frame.samples[0].position={5,0};
    const auto next=f.step().records[0];
    moving(next,f.objective,1);
    assert(!f.bridge.claim(f.pool,first,first.session,first.tick,first.actor,first.ticket));
    zero(f.step().records[0],MotionGate::expired);
    // A fresh decision after an authorization gap starts from a fresh sample.
    f.cmd(0,bot::Intent::advance_objective);
    moving(f.step().records[0],f.objective,1);
    f.frame.samples[0].objective=f.supply;
    zero(f.step().records[0],MotionGate::goal_changed);
    zero(f.step().records[0],MotionGate::goal_changed);
    f.cmd(0,bot::Intent::advance_objective);
    const auto changed=f.step().records[0];
    moving(changed,f.supply,1);
    assert(f.pool.release(f.supply)); // invalidate before actual application
    assert(!f.bridge.claim(f.pool,changed,changed.session,changed.tick,changed.actor,changed.ticket));
    zero(f.step().records[0],MotionGate::stale_goal);
    f.frame.samples[0].objective=f.objective;
    f.cmd(0,bot::Intent::advance_objective);
    moving(f.step().records[0],f.objective,1);
    f.frame.samples[0].localized=false;
    zero(f.step().records[0],MotionGate::missing_localization);
    f.frame.samples[0].localized=true;
    zero(f.step().records[0],MotionGate::missing_localization);
    f.cmd(0,bot::Intent::move_to_cover);
    moving(f.step().records[0],f.cover,1);
    f.frame.samples[0].node=1; f.frame.samples[0].position=points[1];
    const auto arrived=f.step().records[0];
    zero(arrived,MotionGate::follow); assert(arrived.movement.status==FollowStatus::arrived);
    f.frame.samples[0].node=0; f.frame.samples[0].position=points[0];
    f.cmd(0,bot::Intent::move_to_cover);
    const auto latched=f.step().records[0]; // same assignment cannot restart
    zero(latched,MotionGate::follow); assert(latched.movement.status==FollowStatus::arrived);
    f.cmd(0,bot::Intent::engage);
    zero(f.step().records[0],MotionGate::non_navigation);
    f.cmd(0,bot::Intent::disengage);
    zero(f.step().records[0],MotionGate::non_navigation);
    f.frame.samples[0].objective={};
    f.cmd(0,bot::Intent::advance_objective);
    zero(f.step().records[0],MotionGate::no_goal);
    f.frame.samples[0].objective=f.objective;
    f.cmd(0,bot::Intent::advance_objective);
    moving(f.step().records[0],f.objective,1);
    f.frame.samples[0].generation=0;
    zero(f.step().records[0],MotionGate::unavailable);
    f.frame.samples[0].generation=2;
    zero(f.step().records[0],MotionGate::undecided);
    f.cmd(0,bot::Intent::advance_objective);
    moving(f.step().records[0],f.objective,1);
    f.cmd(0,bot::Intent::hold);
    zero(f.step().records[0],MotionGate::non_navigation);

    // Reused numeric session/tick and actor IDs do not revive a record.
    f.bridge.stop();
    assert(!f.bridge.latest());
    assert(f.bridge.start(f.roster,3)==BridgeStatus::ok);
    f.frame.tick=f.batch.tick=0; f.frame.samples[0].generation=1;
    f.cmd(0,bot::Intent::advance_objective);
    const auto old=f.step().records[0];
    f.bridge.stop(); assert(f.bridge.start(f.roster,3)==BridgeStatus::ok);
    f.frame.tick=f.batch.tick=0;
    f.cmd(0,bot::Intent::advance_objective);
    const auto current=f.step().records[0];
    assert(old.epoch!=current.epoch);
    assert(!f.bridge.claim(f.pool,old,old.session,old.tick,old.actor,old.ticket));
    claim_once(f,current);

    // A stalled follower is latched even when policy is refreshed every tick.
    Fixture stalled; stalled.ready();
    for (unsigned t=0;t<8;++t) {
        stalled.cmd(0,bot::Intent::advance_objective);
        const auto r=stalled.step().records[0];
        if(t<3) moving(r,stalled.objective,1);
        else { zero(r,MotionGate::follow); assert(r.movement.status==FollowStatus::stalled); }
    }
    stalled.cmd(0,bot::Intent::move_to_cover);
    moving(stalled.step().records[0],stalled.cover,1);

    // Roster / generation / command validation before any output is available.
    for (unsigned fault=0;fault<16;++fault) {
        Fixture g; g.ready();
        g.cmd(0,bot::Intent::advance_objective); const auto previous=g.step().records[0];
        BridgeStatus expected=BridgeStatus::bad_frame;
        switch(fault) {
            case 0: ++g.frame.tick; break;
            case 1: ++g.batch.tick; break;
            case 2: ++g.frame.session; break;
            case 3: ++g.batch.session; break;
            case 4: g.frame.count=1; break;
            case 5: g.batch.count=3; break;
            case 6: g.frame.samples[1].id=17; break;
            case 7: g.frame.samples[0].generation=UINT32_MAX; break;
            case 8: g.frame.samples[0].position.x=INT32_MAX; break;
            case 9: g.frame.samples[0].node=no_node; break;
            case 10: g.cmd(0,bot::Intent::hold); g.cmd(0,bot::Intent::hold); expected=BridgeStatus::bad_command; break;
            case 11: g.cmd(0,bot::Intent::hold); g.batch.commands[0].id=999; expected=BridgeStatus::bad_command; break;
            case 12: g.cmd(0,bot::Intent::hold); g.batch.commands[0].generation=2; expected=BridgeStatus::bad_command; break;
            case 13: g.cmd(0,static_cast<bot::Intent>(255)); expected=BridgeStatus::bad_command; break;
            case 14: g.frame.samples[0].generation=0; g.cmd(0,bot::Intent::hold); expected=BridgeStatus::bad_command; break;
            case 15: g.frame.samples[0].generation=0; g.step(); g.frame.samples[0].generation=1; expected=BridgeStatus::bad_lifecycle; break;
        }
        assert(g.bridge.advance(g.pool,g.batch,g.frame)==expected);
        assert(!g.bridge.latest() && !g.bridge.claim(g.pool,previous,previous.session,previous.tick,previous.actor,previous.ticket));
        assert(g.bridge.advance(g.pool,g.batch,g.frame)==BridgeStatus::not_active);
    }
    MotionBridge bad_roster;
    Roster r{}; r.count=2; r.session=9; r.ids[0]=r.ids[1]=8;
    assert(bad_roster.start(r,1)==BridgeStatus::bad_request);
    r.ids[1]=7;
    assert(bad_roster.start(r,0)==BridgeStatus::bad_request);
    assert(bad_roster.start(r,bot::max_agents+1)==BridgeStatus::bad_request);
    assert(bad_roster.start(r,1,{0,0,1})==BridgeStatus::bad_request);
    assert(bad_roster.start(r,1)==BridgeStatus::ok);
    assert(bad_roster.start(r,1)==BridgeStatus::already_started);
    bad_roster.stop();
    const FollowConfig maximum{65534,65534,65535};
    assert(bad_roster.start(r,2,maximum)==BridgeStatus::ok);
    bad_roster.stop();
    FollowConfig mutable_config{0,2,3};
    assert(bad_roster.start(r,2,mutable_config)==BridgeStatus::ok);
    bad_roster.stop();
}

// Original point-plant fixture driving the actual MatchAdapter callbacks.
// No game code: instant planar moves to next waypoint, independent readback
// on the following tick. Changes in intent/actor identity are deterministic.
struct World {
    Roster roster{};
    NavigationFrame frame{};
    GoalPool pool{};
    MotionBridge bridge{};
    GoalTicket cover{}, supply{}, objective{};
    std::array<Node,bot::max_agents> positions{};
    std::array<ActorGeneration,bot::max_agents> generations{};
    std::array<std::uint64_t,bot::max_agents> last_decision{};
    std::array<bot::Intent,bot::max_agents> intents{};
    std::array<bool,bot::max_agents> has{};
    std::array<bool,bot::max_agents> recently_commanded{};
    std::size_t budget=0;
    unsigned scenario=0;
    bool live=false;
    static bool begin(void* p,std::size_t count,Roster& out) noexcept {
        auto& w=*static_cast<World*>(p);
        assert(!w.live);
        w.roster.session=100+w.scenario; w.roster.count=count;
        for (std::size_t i=0;i<count;++i) {
            w.roster.ids[i]=static_cast<AgentId>(4000-3*i);
            w.positions[i]=static_cast<Node>(i%4);
            w.generations[i]=1;
        }
        assert(w.pool.configure(5,points,edges,7));
        w.cover=w.pool.request(1).ticket; w.supply=w.pool.request(2).ticket;
        w.objective=w.pool.request(3).ticket;
        const auto validity=(count+w.budget-1)/w.budget;
        assert(w.bridge.start(w.roster,validity,{0,1,12})==BridgeStatus::ok);
        out=w.roster; w.live=true; return true;
    }
    static bool observe(void* p,std::uint64_t tick,ObservationBatch& out) noexcept {
        auto& w=*static_cast<World*>(p);
        assert(w.live); out.session=w.frame.session=w.roster.session;
        out.tick=w.frame.tick=tick; out.count=w.frame.count=w.roster.count;
        for (std::size_t i=0;i<w.roster.count;++i) {
            const bool absent=(tick+i*3)%47==13;
            if (absent) { w.has[i]=false; }
            if (tick && (tick+i*3)%47==14) {
                ++w.generations[i]; w.positions[i]=static_cast<Node>((i+tick)%4);
            }
            const auto generation=absent?0:w.generations[i];
            const auto j=w.roster.count-1-i; // provider order differs from roster
            out.ids[j]=w.roster.ids[i]; out.generations[j]=generation;
            bot::Observation obs{};
            obs.health_pct=100; obs.ammo=10;
            const auto phase=(tick/23+i)%5;
            if (phase==0) { obs.health_pct=10; obs.cover_available=true; }
            else if (phase==1) { obs.ammo=0; obs.supply_available=true; }
            else if (phase==2) obs.objective_available=true;
            else if (phase==3) obs.opponent_visible=true;
            out.values[j]=obs;
            w.frame.samples[i]={w.roster.ids[i],generation,true,w.positions[i],
                points[w.positions[i]],w.cover,w.supply,w.objective};
        }
        return true;
    }
    static bool deliver(void* p,const CommandBatch& in,DeliveryReceipt& receipt) noexcept {
        auto& w=*static_cast<World*>(p);
        const auto planning=w.pool.step(2);
        assert(planning.settled<=2);
        w.recently_commanded.fill(false);
        for (std::size_t j=0;j<in.count;++j) {
            const auto& c=in.commands[j];
            const auto i=(4000-c.id)/3;
            assert(i<w.roster.count && !w.recently_commanded[i]);
            w.recently_commanded[i]=true; w.has[i]=true;
            w.last_decision[i]=in.tick; w.intents[i]=c.intent;
            ++commands;
        }
        assert(w.bridge.advance(w.pool,in,w.frame)==BridgeStatus::ok);
        const auto* batch=w.bridge.latest();
        assert(batch && batch->count==w.roster.count);
        for (std::size_t i=0;i<batch->count;++i) {
            const auto& rec=batch->records[i];
            const auto& sample=w.frame.samples[i];
            assert(rec.session==in.session && rec.tick==in.tick &&
                   rec.actor.slot==sample.id && rec.actor.generation==sample.generation);
            mix(w.scenario); mix(i); mix(in.tick); mix(static_cast<unsigned>(rec.gate));
            mix(static_cast<unsigned>(rec.movement.status)); mix(rec.actor.generation);
            mix(static_cast<unsigned>(rec.intent)); mix(rec.movement.target);
            mix(static_cast<std::uint16_t>(rec.movement.axis_x));
            mix(static_cast<std::uint16_t>(rec.movement.axis_y));
            if (!sample.generation) {
                zero(rec,MotionGate::unavailable); ++unavailable; continue;
            }
            if (!w.has[i]) { zero(rec,MotionGate::undecided); continue; }
            assert(rec.intent==w.intents[i]);
            if (rec.gate!=MotionGate::follow || rec.movement.status!=FollowStatus::moving) {
                assert(!rec.movement.axis_x && !rec.movement.axis_y);
                if (rec.movement.status==FollowStatus::arrived) ++arrivals;
                if (rec.movement.status==FollowStatus::stalled) ++terminal;
                continue;
            }
            assert(in.tick-w.last_decision[i]<(w.roster.count+w.budget-1)/w.budget);
            const auto expected=w.intents[i]==bot::Intent::move_to_cover?w.cover:
                w.intents[i]==bot::Intent::resupply?w.supply:
                w.intents[i]==bot::Intent::advance_objective?w.objective:GoalTicket{};
            assert(expected.owner && same_ticket(expected,rec.ticket));
            const auto target=rec.movement.target;
            assert(target<4 && target!=sample.node);
            bool connected=false;
            for (auto edge:edges) connected|=edge.from==sample.node && edge.to==target;
            assert(connected);
            assert(rec.movement.axis_x==(points[target].x>sample.position.x?axis_full:-axis_full));
            assert(!rec.movement.axis_y);
            assert(w.bridge.claim(w.pool,rec,in.session,in.tick,{sample.id,sample.generation},expected));
            assert(!w.bridge.claim(w.pool,rec,in.session,in.tick,{sample.id,sample.generation},expected));
            ++claims_rejected; ++moves;
            if (!w.recently_commanded[i]) ++sparse_moves;
            // A separate synthetic point plant updates only after a claim.
            // Delayed localization is supplied by the next observe() call.
            w.positions[i]=target;
        }
        ++frames;
        receipt={in.session,in.tick,in.count};
        return true;
    }
    static bool end(void* p) noexcept {
        auto& w=*static_cast<World*>(p);
        assert(w.live); w.live=false; w.bridge.stop(); assert(!w.bridge.latest());
        return true;
    }
};
void exercise(std::size_t count,std::size_t budget,unsigned scenario) {
    World world; world.budget=budget; world.scenario=scenario;
    MatchAdapter adapter;
    MatchProvider provider{adapter_version,required_capabilities,&world,
                           World::begin,World::observe,World::deliver,World::end};
    assert(adapter.start(provider,{count,budget,{}})==MatchStatus::ok);
    for (unsigned tick=0;tick<256;++tick) assert(adapter.advance()==MatchStatus::ok);
    assert(adapter.delivered_ticks()==256 && adapter.stop()==MatchStatus::ok);
}
}
int main() {
    focused();
    unsigned scenario=0;
    for (std::size_t n:{1u,8u,32u,64u,128u})
        for (std::size_t b:{std::size_t{1},std::max(std::size_t{1},n/4),n})
            exercise(n,b,++scenario);
    assert(frames==3840 && commands==74403 && moves==5450 && sparse_moves==698 &&
           claims_rejected==5450 && arrivals==73324 && unavailable==3822 &&
           terminal==0 && digest==UINT64_C(0x36e2a94ef6a407e2));
    std::cout<<"PASS: "<<frames<<" integrated ticks, "<<commands<<" policy decisions, "
             <<moves<<" claimed motions ("<<sparse_moves<<" without new decision), "
             <<claims_rejected<<" duplicate claims rejected, "<<arrivals<<" arrival holds, "
             <<unavailable<<" unavailable slots, "<<terminal<<" stall holds; digest="
             <<std::hex<<digest<<std::dec<<"\nmotion_bridge_bytes="<<sizeof(MotionBridge)
             <<" (host or emulator ABI)\n";
}
