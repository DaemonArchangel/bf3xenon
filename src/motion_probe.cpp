#include "bf3xenon/motion_probe.hpp"

namespace xenon::motion_probe {
using namespace nav;
using namespace portable;
namespace {
constexpr Point points[] = {{0,0},{10,0},{20,0},{30,0},{40,0}};
constexpr Edge edges[] = {{0,1,1},{1,2,1},{2,3,1},{3,0,1},{1,0,1},{2,1,1},{3,2,1}};
void mix_value(std::uint64_t& digest,std::uint64_t v) noexcept {
    for (unsigned b=0;b<8;++b) {
        digest ^= (v>>(b*8))&255u;
        digest *= UINT64_C(1099511628211);
    }
}
void mix(Counts& c,std::uint64_t v) noexcept { mix_value(c.digest,v); }
bool empty_engagement(const LocalControl& c) noexcept {
    return !c.target.slot && !c.target.generation && !c.look_yaw && !c.look_pitch && !c.activate;
}

}
bool Workspace::begin(void* p,std::size_t count,Roster& out) noexcept {
    auto& w=*static_cast<Workspace*>(p);
    if (w.live || !count || count>bot::max_agents || !w.budget || w.budget>count) return false;
    w.has.fill(false); w.recently_commanded.fill(false);
    w.roster.session=100+w.scenario; w.roster.count=count;
    for (std::size_t i=0;i<count;++i) {
        w.roster.ids[i]=static_cast<AgentId>(4000-3*i);
        w.positions[i]=static_cast<Node>(i%4);
        w.generations[i]=1;
    }
    if (!(w.pool.configure(5,points,edges,7))) return false;
    w.cover=w.pool.request(1).ticket; w.supply=w.pool.request(2).ticket;
    w.objective=w.pool.request(3).ticket;
    if (!w.cover.owner || !w.supply.owner || !w.objective.owner) return false;
    const auto validity=(count+w.budget-1)/w.budget;
    if (!(w.bridge.start(w.roster,validity,{0,1,12})==BridgeStatus::ok)) return false;
    out=w.roster; w.live=true; return true;
}
bool Workspace::observe(void* p,std::uint64_t tick,ObservationBatch& out) noexcept {
    auto& w=*static_cast<Workspace*>(p);
    if (!w.live) return false;
    out.session=w.frame.session=w.roster.session;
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
bool Workspace::deliver(void* p,const CommandBatch& in,DeliveryReceipt& receipt) noexcept {
    auto& w=*static_cast<Workspace*>(p);
    if (!w.live || in.count>w.roster.count) return false;
    const auto planning=w.pool.step(2);
    if (!(planning.settled<=2)) return false;
    w.recently_commanded.fill(false);
    for (std::size_t j=0;j<in.count;++j) {
        const auto& c=in.commands[j];
        if (c.id>4000 || (4000-c.id)%3) return false;
        const auto i=(4000-c.id)/3;
        if (!(i<w.roster.count && !w.recently_commanded[i])) return false;
        w.recently_commanded[i]=true; w.has[i]=true;
        w.last_decision[i]=in.tick; w.intents[i]=c.intent;
        ++w.counts.commands;
    }
    if (!(w.bridge.advance(w.pool,in,w.frame)==BridgeStatus::ok)) return false;
    const auto* batch=w.bridge.latest();
    if (!(batch && batch->count==w.roster.count)) return false;
    for (std::size_t i=0;i<batch->count;++i) {
        const auto& rec=batch->records[i];
        const auto& sample=w.frame.samples[i];
        if (!(rec.session==in.session && rec.tick==in.tick &&
               rec.actor.slot==sample.id && rec.actor.generation==sample.generation)) return false;
        mix(w.counts,w.scenario); mix(w.counts,i); mix(w.counts,in.tick); mix(w.counts,static_cast<unsigned>(rec.gate));
        mix(w.counts,static_cast<unsigned>(rec.movement.status)); mix(w.counts,rec.actor.generation);
        mix(w.counts,static_cast<unsigned>(rec.intent)); mix(w.counts,rec.movement.target);
        mix(w.counts,static_cast<std::uint16_t>(rec.movement.axis_x));
        mix(w.counts,static_cast<std::uint16_t>(rec.movement.axis_y));
        // Generate a fresh abstract facing vector independently of routing.
        // Cardinal headings permit a direct sign/permutation oracle.
        constexpr Point headings[]={{1,0},{0,1},{-1,0},{0,-1}};
        const unsigned heading=(in.tick+i)%4;
        const auto assignment=w.has[i] && w.intents[i]==bot::Intent::move_to_cover?sample.cover:
            w.has[i] && w.intents[i]==bot::Intent::resupply?sample.supply:
            w.has[i] && w.intents[i]==bot::Intent::advance_objective?sample.objective:GoalTicket{};
        ViewSample view{in.session,rec.epoch,in.tick,{sample.id,sample.generation},true,headings[heading],assignment};
        // Independent synthetic perception: visibility depends on the actual
        // current tick, not on a potentially retained engage policy.
        const bool fresh_visible=(in.tick/23+i)%5==3;
        const unsigned mode=(in.tick+i*3)%8;
        if (fresh_visible && mode) {
            auto& target=view.engagement;
            target.target={static_cast<AgentId>(5000+i),static_cast<ActorGeneration>(1+in.tick/23)};
            target.visible=mode!=1; target.eligible=mode!=2; target.aim_known=mode>=4;
            target.action_ready=mode!=6;
            if (mode==4) { target.yaw_error=32767; target.pitch_error=-257; }
            else if (mode==5) { target.yaw_error=-256; target.pitch_error=-32767; }
            else { target.yaw_error=256; target.pitch_error=-256; }
        }
        LocalControl control{};
        if (!sample.generation) {
            if (w.bridge.project_control(w.pool,rec,view,control) ||
                w.bridge.claim_control(w.pool,rec,view,control) ||
                control.gate!=ControlGate::invalid || control.forward || control.lateral || !empty_engagement(control) ||
                !(rec.gate==MotionGate::unavailable && !rec.movement.axis_x && !rec.movement.axis_y)) return false;
            ++w.counts.unavailable;
            continue;
        }
        if (!w.bridge.project_control(w.pool,rec,view,control) ||
            control.session!=in.session || control.epoch!=rec.epoch || control.tick!=in.tick ||
            control.actor.slot!=sample.id || control.actor.generation!=sample.generation) return false;
        const bool moving_now=rec.gate==MotionGate::follow && rec.movement.status==FollowStatus::moving;
        const bool engage_now=w.has[i] && w.intents[i]==bot::Intent::engage &&
            in.tick-w.last_decision[i]<(w.roster.count+w.budget-1)/w.budget;
        if (engage_now!=(rec.gate==MotionGate::non_navigation && rec.intent==bot::Intent::engage)) return false;
        if (!moving_now) {
            if (control.forward || control.lateral) return false;
            if (engage_now) {
                // Independent direct mode oracle (no projection helper).
                ControlGate expected=ControlGate::target_missing;
                ActorKey target{};
                std::int16_t yaw=0,pitch=0;
                bool activate=false;
                if (fresh_visible && mode) {
                    if (mode<=2) expected=ControlGate::target_blocked;
                    else {
                        target={static_cast<AgentId>(5000+i),static_cast<ActorGeneration>(1+in.tick/23)};
                        if (mode==3) expected=ControlGate::aim_missing;
                        else if (mode==4) { expected=ControlGate::aiming; yaw=8192; pitch=-257; }
                        else if (mode==5) { expected=ControlGate::aiming; pitch=-8192; }
                        else if (mode==6) expected=ControlGate::action_waiting;
                        else { expected=ControlGate::action_ready; activate=true; }
                    }
                }
                if (control.gate!=expected || control.target.slot!=target.slot ||
                    control.target.generation!=target.generation || control.look_yaw!=yaw ||
                    control.look_pitch!=pitch || control.activate!=activate) return false;
                ++w.counts.engagement_ticks;
                if (yaw || pitch) ++w.counts.aim_controls;
                else if (activate) ++w.counts.action_controls;
                else { ++w.counts.engagement_holds; ++w.counts.neutral_controls; }
                auto& d=w.counts.engagement_digest;
                mix_value(d,w.scenario); mix_value(d,i); mix_value(d,in.tick);
                mix_value(d,static_cast<unsigned>(control.gate));
                mix_value(d,control.target.slot); mix_value(d,control.target.generation);
                mix_value(d,static_cast<std::uint16_t>(control.look_yaw));
                mix_value(d,static_cast<std::uint16_t>(control.look_pitch));
                mix_value(d,control.activate);

                // Retain direct projection as an independent baseline, but
                // actually claim through a fresh multi-candidate selector.
                // Alternate equal-aim target wins only at strictly better
                // cost; on ties the lower key must win despite later order.
                TargetCandidate candidates[4]{};
                auto alternate=view.engagement;
                alternate.target={static_cast<AgentId>(6000+i),static_cast<ActorGeneration>(1+in.tick/23)};
                alternate.visible=alternate.eligible=fresh_visible && mode>=3;
                const auto rank=(in.tick+i)%3;
                candidates[0]={alternate,static_cast<std::uint16_t>(39+rank)};
                // Decoys have better cost but may never be selected.
                candidates[1]={{{static_cast<AgentId>(7000+i),1},false,true,true,true,0,0},0};
                candidates[2]={{{static_cast<AgentId>(8000+i),1},true,false,true,true,0,0},0};
                std::size_t count=3;
                if (view.engagement.target.slot) candidates[count++]={view.engagement,40};
                const PerceptionFrame perception{in.session,rec.epoch,in.tick,rec.actor,count,candidates};
                LocalControl selected{};
                if (!w.bridge.project_perception(w.pool,rec,view,perception,selected)) return false;
                const auto selected_gate=expected==ControlGate::target_blocked?ControlGate::target_missing:expected;
                const bool chose_alternate=target.slot && rank==0;
                const auto selected_slot=chose_alternate?alternate.target.slot:target.slot;
                if (selected.session!=in.session || selected.epoch!=rec.epoch || selected.tick!=in.tick ||
                    selected.actor.slot!=sample.id || selected.actor.generation!=sample.generation ||
                    selected.gate!=selected_gate || selected.target.slot!=selected_slot ||
                    selected.target.generation!=target.generation || selected.forward || selected.lateral ||
                    selected.look_yaw!=yaw || selected.look_pitch!=pitch || selected.activate!=activate) return false;
                if (selected_slot) ++w.counts.selected_targets;
                if (chose_alternate) ++w.counts.alternate_targets;
                auto& sd=w.counts.selection_digest;
                mix_value(sd,w.scenario); mix_value(sd,i); mix_value(sd,in.tick);
                mix_value(sd,static_cast<unsigned>(selected.gate));
                mix_value(sd,selected.target.slot); mix_value(sd,selected.target.generation);
                mix_value(sd,static_cast<std::uint16_t>(selected.look_yaw));
                mix_value(sd,static_cast<std::uint16_t>(selected.look_pitch));
                mix_value(sd,selected.activate);
                if (!w.bridge.claim_perception(w.pool,rec,view,perception,selected) ||
                    w.bridge.claim_perception(w.pool,rec,view,perception,selected) ||
                    w.bridge.claim_control(w.pool,rec,view,control)) return false;
            } else {
                if (control.gate!=ControlGate::neutral || !empty_engagement(control) ||
                    !w.bridge.claim_control(w.pool,rec,view,control) ||
                    w.bridge.claim_control(w.pool,rec,view,control)) return false;
                ++w.counts.neutral_controls;
            }
        }
        if (!w.has[i]) {
            if (!(rec.gate==MotionGate::undecided && !rec.movement.axis_x && !rec.movement.axis_y)) return false;
            continue;
        }
        if (!(rec.intent==w.intents[i])) return false;
        if (rec.gate!=MotionGate::follow || rec.movement.status!=FollowStatus::moving) {
            if (rec.movement.axis_x || rec.movement.axis_y) return false;
            if (rec.movement.status==FollowStatus::arrived) ++w.counts.arrivals;
            if (rec.movement.status==FollowStatus::stalled) ++w.counts.terminal;
            continue;
        }
        if (!(in.tick-w.last_decision[i]<(w.roster.count+w.budget-1)/w.budget)) return false;
        const auto expected=w.intents[i]==bot::Intent::move_to_cover?w.cover:
            w.intents[i]==bot::Intent::resupply?w.supply:
            w.intents[i]==bot::Intent::advance_objective?w.objective:GoalTicket{};
        if (!(expected.owner && same_ticket(expected,rec.ticket))) return false;
        const auto target=rec.movement.target;
        if (!(target<4 && target!=sample.node)) return false;
        bool connected=false;
        for (auto edge:edges) connected|=edge.from==sample.node && edge.to==target;
        if (!(connected)) return false;
        if (!(rec.movement.axis_x==(points[target].x>sample.position.x?axis_full:-axis_full))) return false;
        if (rec.movement.axis_y) return false;
        const auto x=rec.movement.axis_x;
        const std::int16_t expected_forward=heading==0?x:heading==2?-x:0;
        const std::int16_t expected_lateral=heading==1?-x:heading==3?x:0;
        if (control.gate!=ControlGate::moving || control.forward!=expected_forward ||
            control.lateral!=expected_lateral || !empty_engagement(control) || !w.bridge.claim_control(w.pool,rec,view,control) ||
            w.bridge.claim_control(w.pool,rec,view,control) ||
            w.bridge.claim(w.pool,rec,in.session,in.tick,{sample.id,sample.generation},expected)) return false;
        ++w.counts.claims_rejected; ++w.counts.moves;
        if (!w.recently_commanded[i]) ++w.counts.sparse_moves;
        // A separate synthetic point plant updates only after a claim.
        // Delayed localization is supplied by the next observe() call.
        w.positions[i]=target;
    }
    ++w.counts.frames;
    receipt={in.session,in.tick,in.count};
    return true;
}
bool Workspace::end(void* p) noexcept {
    auto& w=*static_cast<Workspace*>(p);
    if (!w.live) return false;
    w.live=false;
    w.bridge.stop();
    if (w.bridge.latest()) return false;
    return true;
}

bool run(Workspace& w) noexcept {
    if (w.live || w.adapter.state()!=MatchState::idle) return false;
    w.counts=Counts{};
    constexpr std::size_t counts[]={1,8,32,64,128};
    for (auto n:counts) {
        const std::size_t budgets[]={1,n<4?1:n/4,n};
        for (auto b:budgets) {
            w.budget=b; w.scenario=w.counts.sessions+1;
            const MatchProvider provider{adapter_version,required_capabilities,&w,
                Workspace::begin,Workspace::observe,Workspace::deliver,Workspace::end};
            if (w.adapter.start(provider,{n,b,{}})!=MatchStatus::ok) {
                if (w.adapter.state()!=MatchState::idle) w.adapter.stop();
                return false;
            }
            for (unsigned tick=0;tick<256;++tick) {
                if (w.adapter.advance()!=MatchStatus::ok) {
                    w.adapter.stop(); // never retry uncertain delivery
                    return false;
                }
            }
            const bool complete=w.adapter.delivered_ticks()==256;
            if (w.adapter.stop()!=MatchStatus::ok || !complete) return false;
            ++w.counts.sessions;
        }
    }
    const auto& c=w.counts;
    return c.sessions==15 && c.frames==3840 && c.commands==74403 && c.moves==5450 &&
           c.sparse_moves==698 && c.claims_rejected==5450 && c.arrivals==73324 &&
           c.unavailable==3822 && c.terminal==0 && c.neutral_controls==160690 &&
           c.aim_controls==6031 && c.action_controls==2951 && c.engagement_holds==17329 &&
           c.engagement_ticks==26311 && c.engagement_digest==UINT64_C(0xded951903295beed) &&
           c.selected_targets==14935 && c.alternate_targets==4964 &&
           c.selection_digest==UINT64_C(0x3b7a26495476eafc) &&
           c.digest==UINT64_C(0x36e2a94ef6a407e2);
}
void encode(const Counts& c,std::uint8_t (&out)[report_bytes]) noexcept {
    out[0]='B'; out[1]='X'; out[2]='M'; out[3]='1';
    const std::uint32_t values[]={c.sessions,c.frames,c.commands,c.moves,c.sparse_moves,
        c.claims_rejected,c.arrivals,c.unavailable,c.terminal};
    for (unsigned i=0;i<9;++i)
        for (unsigned b=0;b<4;++b)
            out[4+i*4+b]=static_cast<std::uint8_t>(values[i]>>(24-b*8));
    for (unsigned b=0;b<8;++b)
        out[40+b]=static_cast<std::uint8_t>(c.digest>>(56-b*8));
}
void encode_controls(const Counts& c,std::uint8_t (&out)[control_report_bytes]) noexcept {
    out[0]='B'; out[1]='X'; out[2]='C'; out[3]='2';
    const std::uint32_t values[]={c.neutral_controls,c.aim_controls,c.action_controls,
        c.engagement_holds,c.engagement_ticks};
    for (unsigned i=0;i<5;++i)
        for (unsigned b=0;b<4;++b)
            out[4+i*4+b]=static_cast<std::uint8_t>(values[i]>>(24-b*8));
    for (unsigned b=0;b<8;++b)
        out[24+b]=static_cast<std::uint8_t>(c.selection_digest>>(56-b*8));
}
}
