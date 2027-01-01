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

// An independent rational-interval oracle checks exact truncation without
// reusing the projection's integer division or helper.
std::uint64_t magnitude(std::int64_t n) { return static_cast<std::uint64_t>(n<0?-n:n); }
void check_quotient(std::int16_t value,std::int64_t numerator,std::uint64_t denominator) {
    assert(denominator && (!value || (value<0)==(numerator<0)));
    const auto lower=magnitude(value)*denominator;
    assert(lower<=magnitude(numerator) && magnitude(numerator)-lower<denominator);
}

void view_projection() {
    constexpr std::int32_t components[]={-32767,-103,-1,0,1,103,32767};
    constexpr Edge link[]={{0,1,1}};
    unsigned projections=0;
    for (auto x:components) for (auto y:components) {
        if (!x && !y) continue;
        const Point geometry[]={{0,0},{x,y}};
        GoalPool pool;
        assert(pool.configure(2,geometry,link,1));
        const auto goal=pool.request(1).ticket;
        assert(pool.step(2).status==PoolStepStatus::complete);
        MotionBridge bridge;
        Roster roster{}; roster.session=71; roster.count=1; roster.ids[0]=42;
        assert(bridge.start(roster,1,{0,1,3})==BridgeStatus::ok);
        NavigationFrame frame{}; frame.session=71; frame.tick=0; frame.count=1;
        frame.samples[0]={42,1,true,0,geometry[0],{},{},goal};
        CommandBatch commands{}; commands.session=71; commands.count=1;
        commands.commands[0]={42,1,bot::Intent::advance_objective};
        assert(bridge.advance(pool,commands,frame)==BridgeStatus::ok);
        const auto record=bridge.latest()->records[0];
        assert(record.gate==MotionGate::follow && record.movement.status==FollowStatus::moving);
        const auto wx=record.movement.axis_x, wy=record.movement.axis_y;
        assert(std::max(magnitude(wx),magnitude(wy))==axis_full);
        for (auto fx:components) for (auto fy:components) {
            if (!fx && !fy) continue;
            const ViewSample view{71,record.epoch,0,{42,1},true,{fx,fy},goal};
            LocalControl c{};
            assert(bridge.project_control(pool,record,view,c));
            assert(c.gate==ControlGate::moving && c.session==71 && c.epoch==record.epoch &&
                   c.tick==0 && c.actor.slot==42 && c.actor.generation==1);
            const std::int64_t dot=std::int64_t(wx)*fx+std::int64_t(wy)*fy;
            const std::int64_t cross=std::int64_t(wy)*fx-std::int64_t(wx)*fy;
            const auto denom=std::max(magnitude(dot),magnitude(cross));
            check_quotient(c.forward,dot*axis_full,denom);
            check_quotient(c.lateral,cross*axis_full,denom);
            assert(std::max(magnitude(c.forward),magnitude(c.lateral))==axis_full);
            ++projections;
        }
    }
    assert(projections==2304);
    Fixture f; f.ready(); f.cmd(0,bot::Intent::advance_objective);
    const auto moving_record=f.step().records[0];
    ViewSample view{moving_record.session,moving_record.epoch,moving_record.tick,moving_record.actor,true,{1,2},f.objective};
    LocalControl c{}, scaled{}, invalid{};
    assert(f.bridge.project_control(f.pool,moving_record,view,c));
    auto v=view; v.forward={16383,32766};
    assert(f.bridge.project_control(f.pool,moving_record,v,scaled));
    assert(c.forward==scaled.forward && c.lateral==scaled.lateral);
    // Current assignment and orientation, not the earlier projection, decide.
    v=view; v.forward={0,1}; assert(!f.bridge.claim_control(f.pool,moving_record,v,c));
    v=view; v.goal=f.cover; assert(!f.bridge.claim_control(f.pool,moving_record,v,c));
    assert(f.bridge.project_control(f.pool,moving_record,v,scaled));
    assert(scaled.gate==ControlGate::changed_goal && !scaled.forward && !scaled.lateral);
    v=view; v.heading_known=false; assert(!f.bridge.claim_control(f.pool,moving_record,v,c));
    assert(f.bridge.project_control(f.pool,moving_record,v,scaled));
    assert(scaled.gate==ControlGate::missing_heading && !scaled.forward && !scaled.lateral);
    // Identity, malformed view, unknown generation, out-of-range and zero
    // claimed heading: reject, clear out, leave legitimate claim available.
    for (unsigned k=0;k<10;++k) {
        v=view;
        switch(k) {
            case 0: ++v.session; break;
            case 1: ++v.tick; break;
            case 2: ++v.actor.slot; break;
            case 3: ++v.actor.generation; break;
            case 4: v.actor.generation=0; break;
            case 5: v.actor.generation=UINT32_MAX; break;
            case 6: v.forward={0,0}; break;
            case 7: v.forward={INT32_MAX,0}; break;
            case 8: v.forward={0,INT32_MIN}; break;
            case 9: ++v.epoch; break;
        }
        invalid=c;
        assert(!f.bridge.project_control(f.pool,moving_record,v,invalid));
        assert(invalid.gate==ControlGate::invalid && !invalid.forward && !invalid.lateral);
        assert(!f.bridge.claim_control(f.pool,moving_record,v,c));
    }
    for (unsigned k=0;k<8;++k) {
        auto changed=c;
        switch(k) {
            case 0: ++changed.epoch; break;
            case 1: ++changed.session; break;
            case 2: ++changed.tick; break;
            case 3: ++changed.actor.slot; break;
            case 4: ++changed.actor.generation; break;
            case 5: changed.gate=ControlGate::neutral; break;
            case 6: changed.forward=0; break;
            case 7: changed.lateral=0; break;
        }
        assert(!f.bridge.claim_control(f.pool,moving_record,view,changed));
    }
    auto forged=moving_record; forged.movement.axis_x=1;
    assert(!f.bridge.project_control(f.pool,forged,view,invalid));
    assert(!f.bridge.claim_control(f.pool,forged,view,c));

    assert(f.bridge.claim_control(f.pool,moving_record,view,c));
    assert(!f.bridge.claim_control(f.pool,moving_record,view,c));
    assert(!f.bridge.claim(f.pool,moving_record,c.session,c.tick,c.actor,f.objective));
    // The old claim API and the projected API share a ledger in both directions.
    const auto next=f.step().records[0];
    view.tick=next.tick;
    assert(f.bridge.project_control(f.pool,next,view,c));
    claim_once(f,next); assert(!f.bridge.claim_control(f.pool,next,view,c));
    assert(!f.bridge.project_control(f.pool,moving_record,view,invalid));
    // Goal is retired after projection; movement is rejected, an explicit
    // zero can be recomputed and claimed exactly once.
    const auto retired=f.step().records[0]; view.tick=retired.tick;
    assert(f.bridge.project_control(f.pool,retired,view,c) && c.gate==ControlGate::moving);
    assert(f.pool.release(f.objective));
    assert(!f.bridge.claim_control(f.pool,retired,view,c));
    assert(f.bridge.project_control(f.pool,retired,view,c));
    assert(c.gate==ControlGate::stale_goal && !c.forward && !c.lateral);
    assert(f.bridge.claim_control(f.pool,retired,view,c));
    assert(!f.bridge.claim_control(f.pool,retired,view,c));

    // Hold/expired/undecided yield fresh zero; an unavailable slot is not
    // an actor and must never be addressed, even with zero axes.
    f.cmd(0,bot::Intent::hold);
    const auto hold=f.step().records[0]; view.tick=hold.tick;
    assert(f.bridge.project_control(f.pool,hold,view,c) && c.gate==ControlGate::neutral);
    assert(f.bridge.claim_control(f.pool,hold,view,c));
    f.frame.samples[0].generation=0;
    const auto absent=f.step().records[0]; view.tick=absent.tick; view.actor.generation=0;
    assert(!f.bridge.project_control(f.pool,absent,view,c));
    assert(!f.bridge.claim_control(f.pool,absent,view,c));

    f.frame.samples[0].generation=2;
    const auto replacement=f.step().records[0]; view.tick=replacement.tick;
    view.actor.generation=1;
    assert(!f.bridge.project_control(f.pool,replacement,view,c));
    view.actor.generation=2;
    assert(f.bridge.project_control(f.pool,replacement,view,c) && c.gate==ControlGate::neutral);
    f.bridge.stop();
    assert(!f.bridge.claim_control(f.pool,replacement,view,c));
    assert(!f.bridge.project_control(f.pool,replacement,view,c));
    // A restart can reuse numeric session/tick/actor but not epoch.
    assert(f.bridge.start(f.roster,3)==BridgeStatus::ok);
    f.frame.tick=f.batch.tick=0; f.frame.samples[0].generation=1;
    f.cmd(0,bot::Intent::move_to_cover);
    const auto fresh=f.step().records[0]; view={fresh.session,fresh.epoch,fresh.tick,fresh.actor,true,{1,0},f.cover};
    assert(f.bridge.project_control(f.pool,fresh,view,c));
    f.bridge.stop(); assert(f.bridge.start(f.roster,3)==BridgeStatus::ok);
    f.frame.tick=f.batch.tick=0;
    f.cmd(0,bot::Intent::move_to_cover);
    const auto restarted=f.step().records[0];
    assert(!f.bridge.claim_control(f.pool,fresh,view,c));
    assert(!f.bridge.claim_control(f.pool,restarted,view,c));
    assert(!f.bridge.project_control(f.pool,restarted,view,c)); // old epoch, even with current record
    view.epoch=restarted.epoch;
    assert(f.bridge.project_control(f.pool,restarted,view,c));
    assert(f.bridge.claim_control(f.pool,restarted,view,c));
    Fixture missing; missing.ready(); missing.cmd(0,bot::Intent::advance_objective);
    const auto no_view=missing.step().records[0];
    view={no_view.session,no_view.epoch,no_view.tick,no_view.actor,false,{INT32_MAX,INT32_MIN},missing.objective};
    assert(missing.bridge.project_control(missing.pool,no_view,view,c) &&
           c.gate==ControlGate::missing_heading && !c.forward && !c.lateral);
    assert(missing.bridge.claim_control(missing.pool,no_view,view,c));
    view.heading_known=true; view.forward={1,0};
    assert(missing.bridge.project_control(missing.pool,no_view,view,c) && c.gate==ControlGate::moving);
    assert(!missing.bridge.claim_control(missing.pool,no_view,view,c));
    const auto wrong_assignment=missing.step().records[0];
    view.tick=wrong_assignment.tick; view.goal=missing.cover;
    assert(missing.bridge.project_control(missing.pool,wrong_assignment,view,c) &&
           c.gate==ControlGate::changed_goal && !c.forward && !c.lateral);
    assert(missing.bridge.claim_control(missing.pool,wrong_assignment,view,c));
    std::cout<<"PASS: "<<projections<<" exact view projections, heading/assignment refresh, neutral, identity and cross-claim gates\n";
}

}
int main() {
    focused();
    view_projection();
    motion_probe::Workspace workspace{};
    assert(motion_probe::run(workspace));
    const auto& c=workspace.counts;
    std::cout<<"PASS: "<<c.frames<<" integrated ticks, "<<c.commands<<" policy decisions, "
             <<c.moves<<" claimed motions ("<<c.sparse_moves<<" without new decision), "
             <<c.claims_rejected<<" duplicate claims rejected, "<<c.arrivals<<" arrival holds, "
             <<c.unavailable<<" unavailable slots, "<<c.terminal<<" stall holds, "<<c.neutral_controls<<" neutral control claims; digest="
             <<std::hex<<c.digest<<std::dec<<"\nmotion_bridge_bytes="<<sizeof(MotionBridge)
             <<" (host or emulator ABI)\n";
}
