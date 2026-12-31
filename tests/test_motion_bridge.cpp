#include "bf3xenon/motion_bridge.hpp"
#include "bf3xenon/motion_probe.hpp"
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

}
int main() {
    focused();
    motion_probe::Workspace workspace{};
    assert(motion_probe::run(workspace));
    const auto& c=workspace.counts;
    std::cout<<"PASS: "<<c.frames<<" integrated ticks, "<<c.commands<<" policy decisions, "
             <<c.moves<<" claimed motions ("<<c.sparse_moves<<" without new decision), "
             <<c.claims_rejected<<" duplicate claims rejected, "<<c.arrivals<<" arrival holds, "
             <<c.unavailable<<" unavailable slots, "<<c.terminal<<" stall holds; digest="
             <<std::hex<<c.digest<<std::dec<<"\nmotion_bridge_bytes="<<sizeof(MotionBridge)
             <<" (host or emulator ABI)\n";
}
