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

void engagement_projection() {
    Fixture f; f.ready(); f.cmd(0,bot::Intent::engage);
    const auto record=f.step().records[0];
    assert(record.gate==MotionGate::non_navigation && record.intent==bot::Intent::engage);
    ViewSample view{}; view.session=record.session; view.epoch=record.epoch;
    view.tick=record.tick; view.actor=record.actor;
    view.engagement={{999,7},true,true,true,true,0,0};
    constexpr std::int32_t errors[]={-32767,-8193,-8192,-8191,-257,-256,-255,
        0,255,256,257,8191,8192,8193,32767};
    unsigned projections=0;
    LocalControl c{};
    const auto correction=[](std::int32_t e) {
        return magnitude(e)<=256?0:std::max(-8192,std::min(8192,e));
    };
    for (auto yaw:errors) for (auto pitch:errors) for (bool ready:{false,true}) {
        auto v=view; v.engagement.yaw_error=yaw; v.engagement.pitch_error=pitch;
        v.engagement.action_ready=ready;
        assert(f.bridge.project_control(f.pool,record,v,c));
        const auto y=correction(yaw), p=correction(pitch);
        assert(c.forward==0 && c.lateral==0 && c.look_yaw==y && c.look_pitch==p);
        assert(c.target.slot==999 && c.target.generation==7);
        assert(c.activate==(!y && !p && ready));
        assert(c.gate==(y || p?ControlGate::aiming:ready?ControlGate::action_ready:ControlGate::action_waiting));
        ++projections;
    }
    assert(projections==450);

    // Fresh aligned activation, followed by changes before actual claim.
    assert(f.bridge.project_control(f.pool,record,view,c) && c.activate);
    for (unsigned k=0;k<10;++k) {
        auto changed=view;
        switch(k) {
            case 0: changed.engagement.target.slot=998; break;
            case 1: ++changed.engagement.target.generation; break;
            case 2: changed.engagement.visible=false; break;
            case 3: changed.engagement.eligible=false; break;
            case 4: changed.engagement.aim_known=false; break;
            case 5: changed.engagement.action_ready=false; break;
            case 6: changed.engagement.target={}; break;
            case 7: changed.engagement.pitch_error=257; break;
            case 8: ++changed.tick; break;
            case 9: ++changed.epoch; break;
        }
        assert(!f.bridge.claim_control(f.pool,record,changed,c));
        LocalControl fresh{};
        if (k<8) {
            assert(f.bridge.project_control(f.pool,record,changed,fresh));
            if (k>=2) assert(!fresh.activate);
            assert(!fresh.forward && !fresh.lateral);
        } else assert(!f.bridge.project_control(f.pool,record,changed,fresh));
    }
    for (unsigned k=0;k<7;++k) {
        auto altered=c;
        switch(k) {
            case 0: ++altered.target.slot; break;
            case 1: ++altered.target.generation; break;
            case 2: altered.look_yaw=1; break;
            case 3: altered.look_pitch=-1; break;
            case 4: altered.activate=false; break;
            case 5: altered.forward=1; break;
            case 6: altered.gate=ControlGate::aiming; break;
        }
        assert(!f.bridge.claim_control(f.pool,record,view,altered));
    }
    for (unsigned k=0;k<10;++k) {
        auto malformed=view;
        switch(k) {
            case 0: malformed.engagement.target={999,0}; break;
            case 1: malformed.engagement.target={0,1}; break;
            case 2: malformed.engagement.target.generation=UINT32_MAX; break;
            case 3: malformed.engagement.target=record.actor; break;
            case 4: malformed.engagement.target={record.actor.slot,2}; break;
            case 5: malformed.engagement.yaw_error=32768; break;
            case 6: malformed.engagement.pitch_error=-32768; break;
            case 7: malformed.engagement.yaw_error=INT32_MIN; break;
            case 8: malformed.engagement.pitch_error=INT32_MAX; break;
            case 9: ++malformed.actor.generation; break;
        }
        auto invalid=c;
        assert(!f.bridge.project_control(f.pool,record,malformed,invalid));
        assert(invalid.gate==ControlGate::invalid && !invalid.forward && !invalid.lateral &&
               !invalid.look_yaw && !invalid.look_pitch && !invalid.activate &&
               !invalid.target.slot && !invalid.target.generation);
        assert(!f.bridge.claim_control(f.pool,record,malformed,c));
    }

    // A controlled target's generation must match this tick's full roster.
    auto known=view; known.engagement.target={3,1};
    assert(f.bridge.project_control(f.pool,record,known,c) && c.activate);
    known.engagement.target.generation=2;
    assert(f.bridge.project_control(f.pool,record,known,c) && c.gate==ControlGate::target_blocked && !c.activate);
    known.engagement.target.generation=1;
    assert(f.bridge.project_control(f.pool,record,known,c));
    assert(f.bridge.claim_control(f.pool,record,known,c));
    assert(!f.bridge.claim_control(f.pool,record,known,c));
    // Cannot claim a different target or a release after any successful claim.
    assert(f.bridge.project_control(f.pool,record,view,c));
    assert(!f.bridge.claim_control(f.pool,record,view,c));

    f.frame.samples[1].generation=0;
    const auto gone=f.step().records[0]; known.tick=gone.tick;
    assert(f.bridge.project_control(f.pool,gone,known,c) && c.gate==ControlGate::target_blocked && !c.activate);
    assert(f.bridge.claim_control(f.pool,gone,known,c));
    f.frame.samples[1].generation=2;
    const auto replaced=f.step().records[0]; known.tick=replaced.tick;
    assert(f.bridge.project_control(f.pool,replaced,known,c) && c.gate==ControlGate::target_blocked);
    known.engagement.target.generation=2;
    assert(f.bridge.project_control(f.pool,replaced,known,c) && c.activate);
    assert(f.bridge.claim_control(f.pool,replaced,known,c));
    // Policy expires despite continued visible, aligned, ready target.
    const auto expired=f.step().records[0]; known.tick=expired.tick;
    assert(expired.gate==MotionGate::expired);
    assert(f.bridge.project_control(f.pool,expired,known,c) && c.gate==ControlGate::neutral && !c.activate);
    assert(f.bridge.claim_control(f.pool,expired,known,c));
    f.cmd(0,bot::Intent::hold);
    const auto hold=f.step().records[0]; known.tick=hold.tick;
    assert(f.bridge.project_control(f.pool,hold,known,c) && c.gate==ControlGate::neutral && !c.activate);
    f.cmd(0,bot::Intent::advance_objective);
    const auto move=f.step().records[0]; known.tick=move.tick;
    known.heading_known=true; known.forward={1,0}; known.goal=f.objective;
    assert(f.bridge.project_control(f.pool,move,known,c) && c.gate==ControlGate::moving &&
           !c.target.slot && !c.look_yaw && !c.look_pitch && !c.activate);
    claim_once(f,move);
    assert(!f.bridge.claim_control(f.pool,move,known,c));

    // Config limits, copy semantics, and one-shot neutral after loss of aim.
    f.bridge.stop();
    Roster r=f.roster;
    EngagementConfig config{32767,8192};
    assert(f.bridge.start(r,3,{},config)==BridgeStatus::bad_request);
    config={0,0}; assert(f.bridge.start(r,3,{},config)==BridgeStatus::bad_request);
    config={0,32768}; assert(f.bridge.start(r,3,{},config)==BridgeStatus::bad_request);
    config={0,1}; assert(f.bridge.start(r,3,{},config)==BridgeStatus::ok);
    config={256,8192};
    f.frame.tick=f.batch.tick=0; f.frame.samples[0].generation=1;
    f.cmd(0,bot::Intent::engage);
    const auto custom=f.step().records[0];
    view.session=custom.session; view.epoch=custom.epoch; view.tick=custom.tick; view.actor=custom.actor;
    view.engagement.yaw_error=2;
    assert(f.bridge.project_control(f.pool,custom,view,c) && c.gate==ControlGate::aiming &&
           c.look_yaw==1 && !c.activate);
    auto lost=view; lost.engagement.aim_known=false;
    lost.engagement.yaw_error=INT32_MIN; // ignored when aim is explicitly absent
    assert(!f.bridge.claim_control(f.pool,custom,lost,c));
    assert(f.bridge.project_control(f.pool,custom,lost,c) &&
           c.gate==ControlGate::aim_missing && !c.activate && !c.look_yaw && !c.look_pitch);
    assert(f.bridge.claim_control(f.pool,custom,lost,c));
    assert(f.bridge.project_control(f.pool,custom,view,c));
    assert(!f.bridge.claim_control(f.pool,custom,view,c));
    f.frame.samples[0].generation=0;
    const auto unavailable=f.step().records[0]; view.tick=unavailable.tick; view.actor.generation=0;
    assert(!f.bridge.project_control(f.pool,unavailable,view,c));
    assert(!f.bridge.claim_control(f.pool,unavailable,view,c));
    f.frame.samples[0].generation=2;
    const auto new_actor=f.step().records[0]; view.tick=new_actor.tick; view.actor.generation=2;
    assert(f.bridge.project_control(f.pool,new_actor,view,c) && c.gate==ControlGate::neutral && !c.activate);
    f.bridge.stop();
    assert(!f.bridge.claim_control(f.pool,new_actor,view,c));
    std::cout<<"PASS: "<<projections<<" exact look/activation projections, target and readiness refresh, expiry, claim and lifecycle gates\n";
}

void target_selection() {
    Fixture f; f.ready(); f.cmd(0,bot::Intent::engage);
    const auto record=f.step().records[0];
    ViewSample view{}; view.session=record.session; view.epoch=record.epoch;
    view.tick=record.tick; view.actor=record.actor;
    view.engagement={{555,1},true,true,true,true,0,0}; // must be ignored by perceived path
    const std::array<TargetCandidate,7> candidates{{
        {{{899,6},true,true,true,false,300,-100},10},
        {{{900,5},true,true,true,true,300,-100},10},
        {{{901,3},true,true,true,true,0,0},11},
        {{{902,1},true,true,false,true,INT32_MIN,INT32_MAX},0},
        {{{903,1},false,true,true,true,INT32_MIN,INT32_MAX},0},
        {{{904,1},true,false,true,true,INT32_MIN,INT32_MAX},0},
        {{{3,2},true,true,true,true,0,0},0}
    }};
    std::array<unsigned,7> permutation{{0,1,2,3,4,5,6}};
    std::array<TargetCandidate,7> reordered{};
    PerceptionFrame frame{record.session,record.epoch,record.tick,record.actor,
                          reordered.size(),reordered.data()};
    EngagementSample selected{};
    LocalControl c{};
    unsigned checked=0;
    do {
        for (std::size_t i=0;i<permutation.size();++i) reordered[i]=candidates[permutation[i]];
        assert(f.bridge.select_target(record,frame,selected));
        assert(selected.target.slot==899 && selected.target.generation==6 &&
               !selected.action_ready && selected.yaw_error==300 && selected.pitch_error==-100);
        assert(f.bridge.project_perception(f.pool,record,view,frame,c));
        assert(c.gate==ControlGate::aiming && c.target.slot==899 && c.target.generation==6 &&
               c.look_yaw==300 && !c.look_pitch && !c.activate && !c.forward && !c.lateral);
        ++checked;
    } while (std::next_permutation(permutation.begin(),permutation.end()));
    assert(checked==5040);
    reordered=candidates;
    assert(f.bridge.project_perception(f.pool,record,view,frame,c));
    const auto original=c;
    // Same cost: angular error outranks slot ID. Lower ID only breaks an
    // exact rank tie; readiness is irrelevant to selection.
    reordered[1].observation.target.slot=898;
    reordered[1].observation.yaw_error=301;
    assert(f.bridge.select_target(record,frame,selected) && selected.target.slot==899);
    reordered[1].observation.yaw_error=299;
    assert(f.bridge.select_target(record,frame,selected) && selected.target.slot==898);
    assert(!f.bridge.claim_perception(f.pool,record,view,frame,original));
    reordered=candidates;
    reordered[0].observation.visible=false;
    assert(f.bridge.select_target(record,frame,selected) && selected.target.slot==900);
    assert(!f.bridge.claim_perception(f.pool,record,view,frame,original));
    reordered=candidates;
    reordered[0].observation.target.generation=7;
    assert(!f.bridge.claim_perception(f.pool,record,view,frame,original));
    reordered=candidates;
    // Malformed late input invalidates the entire list, not a prefix winner.
    for (unsigned k=0;k<15;++k) {
        reordered=candidates;
        auto bad=frame;
        auto& last=reordered.back().observation;
        switch(k) {
            case 0: ++bad.session; break;
            case 1: ++bad.epoch; break;
            case 2: ++bad.tick; break;
            case 3: ++bad.actor.generation; break;
            case 4: ++bad.actor.slot; break;
            case 5: bad.count=max_targets+1; break;
            case 6: bad.candidates=nullptr; break;
            case 7: last.target={0,2}; break;
            case 8: last.target={3,0}; break;
            case 9: last.target={3,UINT32_MAX}; break;
            case 10: last.target=record.actor; break;
            case 11: last.target={899,7}; last.visible=false; break;
            case 12: last.yaw_error=INT32_MAX; break;
            case 13: last.pitch_error=-32768; break;
            case 14: last.target={}; break;
        }
        selected=candidates[0].observation; c=original;
        assert(!f.bridge.select_target(record,bad,selected) && !selected.target.slot && !selected.target.generation);
        assert(!f.bridge.project_perception(f.pool,record,view,bad,c) &&
               c.gate==ControlGate::invalid && !c.target.slot && !c.look_yaw && !c.activate);
        assert(!f.bridge.claim_perception(f.pool,record,view,bad,original));
    }
    reordered=candidates;
    // Maximum-size reverse order, and duplicate in final entry.
    std::array<TargetCandidate,max_targets> full{};
    for (std::size_t i=0;i<full.size();++i)
        full[i]={{{static_cast<std::uint32_t>(10000+full.size()-1-i),1},true,true,true,true,0,0},1};
    auto many=frame; many.count=full.size(); many.candidates=full.data();
    assert(f.bridge.select_target(record,many,selected) && selected.target.slot==10000);
    full.back().observation.target.slot=full.front().observation.target.slot;
    assert(!f.bridge.select_target(record,many,selected));
    // An empty frame overrides even a ready preselected view; valid unknown
    // aim remains a target but must not activate.
    auto empty=frame; empty.count=0; empty.candidates=nullptr;
    assert(f.bridge.project_perception(f.pool,record,view,empty,c) &&
           c.gate==ControlGate::target_missing && !c.activate);
    auto unknown=frame; unknown.count=1; unknown.candidates=&candidates[3];
    assert(f.bridge.project_perception(f.pool,record,view,unknown,c) &&
           c.gate==ControlGate::aim_missing && c.target.slot==902 && !c.activate);
    // Reordered identical observations remain valid when freshly acquired.
    std::reverse(reordered.begin(),reordered.end());
    assert(f.bridge.claim_perception(f.pool,record,view,frame,original));
    assert(!f.bridge.claim_perception(f.pool,record,view,frame,original));
    ViewSample direct=view; direct.engagement=candidates[0].observation;
    assert(!f.bridge.claim_control(f.pool,record,direct,original));

    // The known roster generation is preferred only while actually live.
    reordered=candidates; reordered.back().observation.target.generation=1;
    f.cmd(0,bot::Intent::engage);
    const auto live=f.step().records[0]; frame.tick=view.tick=live.tick;
    assert(f.bridge.project_perception(f.pool,live,view,frame,c) && c.target.slot==3 && c.activate);
    const auto old=c;
    f.frame.samples[1].generation=0;
    const auto absent=f.step().records[0]; frame.tick=view.tick=absent.tick;
    assert(!f.bridge.claim_perception(f.pool,live,view,frame,old));
    assert(f.bridge.project_perception(f.pool,absent,view,frame,c) && c.target.slot==899);
    f.frame.samples[1].generation=2;
    const auto replacement=f.step().records[0]; frame.tick=view.tick=replacement.tick;
    assert(f.bridge.project_perception(f.pool,replacement,view,frame,c) && c.target.slot==899);
    reordered.back().observation.target.generation=2;
    assert(!f.bridge.claim_perception(f.pool,replacement,view,frame,c));
    assert(f.bridge.project_perception(f.pool,replacement,view,frame,c) && c.target.slot==3 &&
           c.target.generation==2 && c.activate);
    reordered.back().observation.action_ready=false;
    assert(!f.bridge.claim_perception(f.pool,replacement,view,frame,c));
    assert(f.bridge.project_perception(f.pool,replacement,view,frame,c) &&
           c.gate==ControlGate::action_waiting && !c.activate);
    assert(f.bridge.claim_perception(f.pool,replacement,view,frame,c));
    const auto expired=f.step().records[0]; frame.tick=view.tick=expired.tick;
    assert(expired.gate==MotionGate::expired);
    assert(f.bridge.select_target(expired,frame,selected) && !selected.target.slot);
    assert(f.bridge.project_perception(f.pool,expired,view,frame,c) &&
           c.gate==ControlGate::neutral && !c.look_yaw && !c.activate);
    f.bridge.stop();
    assert(!f.bridge.claim_perception(f.pool,expired,view,frame,c));
    std::cout<<"PASS: "<<checked<<" list permutations, bounded full roster, ranking, malformed list and live reselect claims\n";
}

}
int main() {
    focused();
    view_projection();
    engagement_projection();
    target_selection();
    motion_probe::Workspace workspace{};
    assert(motion_probe::run(workspace));
    const auto& c=workspace.counts;
    std::cout<<"PASS: "<<c.frames<<" integrated ticks, "<<c.commands<<" policy decisions, "
             <<c.moves<<" claimed motions ("<<c.sparse_moves<<" without new decision), "
             <<c.claims_rejected<<" duplicate claims rejected, "<<c.arrivals<<" arrival holds, "
             <<c.unavailable<<" unavailable slots, "<<c.terminal<<" stall holds, "<<c.neutral_controls<<" neutral control claims; digest="
             <<std::hex<<c.digest<<std::dec<<"\nmotion_bridge_bytes="<<sizeof(MotionBridge)
             <<" (host or emulator ABI)\n"
             <<"PASS: "<<c.engagement_ticks<<" engagement ticks, "<<c.aim_controls<<" look corrections, "
             <<c.action_controls<<" activation claims, "<<c.engagement_holds<<" engagement holds; digest="
             <<std::hex<<c.engagement_digest<<std::dec<<"\n"
             <<"PASS: "<<c.selected_targets<<" selected targets ("<<c.alternate_targets
             <<" better-cost alternatives), "<<c.engagement_ticks<<" perceived engagement claims; digest="
             <<std::hex<<c.selection_digest<<std::dec<<"\n";
}
