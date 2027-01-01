#include "bf3xenon/motion_bridge.hpp"

namespace xenon::nav {
namespace {
bool actor_equal(ActorKey a, ActorKey b) noexcept {
    return a.slot == b.slot && a.generation == b.generation;
}
bool valid_config(const FollowConfig& config) noexcept {
    return config.arrival_radius <= 2 * coordinate_limit &&
           config.progress_delta && config.progress_delta <= 2 * coordinate_limit &&
           config.stall_ticks;
}
bool valid_engagement_config(const EngagementConfig& config) noexcept {
    return config.deadband < axis_full && config.max_look_axis && config.max_look_axis <= axis_full;
}
std::int16_t look_axis(std::int32_t error,const EngagementConfig& config) noexcept {
    // Caller validated error bounds; avoid narrowing before saturation.
    if (error >= -std::int32_t(config.deadband) && error <= config.deadband) return 0;
    if (error > config.max_look_axis) return static_cast<std::int16_t>(config.max_look_axis);
    if (error < -std::int32_t(config.max_look_axis)) return -static_cast<std::int16_t>(config.max_look_axis);
    return static_cast<std::int16_t>(error);
}
bool navigates(bot::Intent intent) noexcept {
    return intent == bot::Intent::move_to_cover || intent == bot::Intent::resupply ||
           intent == bot::Intent::advance_objective;
}
GoalTicket destination(bot::Intent intent, const NavigationSample& s) noexcept {
    switch (intent) {
        case bot::Intent::move_to_cover: return s.cover;
        case bot::Intent::resupply: return s.supply;
        case bot::Intent::advance_objective: return s.objective;
        default: return {};
    }
}
// Max two bounded axis products, then one further bounded magnitude.
static_assert(2 * std::int64_t{coordinate_limit} * axis_full * axis_full <= INT64_MAX);
std::int64_t abs64(std::int64_t n) noexcept { return n < 0 ? -n : n; }
std::int64_t max_abs(std::int64_t x, std::int64_t y) noexcept {
    const auto a=abs64(x), b=abs64(y);
    return a>b?a:b;
}
bool control_equal(const LocalControl& a,const LocalControl& b) noexcept {
    return a.session==b.session && a.epoch==b.epoch && a.tick==b.tick &&
           actor_equal(a.actor,b.actor) && a.gate==b.gate &&
           a.forward==b.forward && a.lateral==b.lateral &&
           actor_equal(a.target,b.target) && a.look_yaw==b.look_yaw &&
           a.look_pitch==b.look_pitch && a.activate==b.activate;
}
bool valid_target_key(ActorKey target,ActorKey actor) noexcept {
    return target.slot && target.generation &&
           target.generation!=portable::actor_generation_missing && target.slot!=actor.slot;
}
bool valid_aim(const EngagementSample& target) noexcept {
    return target.yaw_error >= -axis_full && target.yaw_error <= axis_full &&
           target.pitch_error >= -axis_full && target.pitch_error <= axis_full;
}
bool preferred(const TargetCandidate& a,const TargetCandidate& b) noexcept {
    const auto& x=a.observation; const auto& y=b.observation;
    if (x.aim_known!=y.aim_known) return x.aim_known;
    if (a.range_cost!=b.range_cost) return a.range_cost<b.range_cost;
    if (x.aim_known) {
        const auto ax=max_abs(x.yaw_error,x.pitch_error), ay=max_abs(y.yaw_error,y.pitch_error);
        if (ax!=ay) return ax<ay;
    }
    return x.target.slot<y.target.slot;
}
bool movement_equal(const MotionIntent& a, const MotionIntent& b) noexcept {
    return a.status == b.status && a.target == b.target &&
           a.axis_x == b.axis_x && a.axis_y == b.axis_y &&
           actor_equal(a.actor,b.actor) && a.revision == b.revision && a.tick == b.tick;
}
}

void MotionBridge::revoke(Agent& a, MotionGate reason) noexcept {
    a.authorized = false;
    a.bound = false;
    a.denied = reason;
}
void MotionBridge::reset_agent(Agent& a) noexcept {
    revoke(a, MotionGate::undecided);
    a.assigned = false;
    a.terminal = false;
    a.terminal_status = FollowStatus::idle;
    a.ticket = {};
    a.intent = bot::Intent::hold;
    a.decision_tick = 0;
}
BridgeStatus MotionBridge::start(const portable::Roster& roster, std::size_t valid_ticks,
                                 const FollowConfig& config,
                                 const EngagementConfig& engagement) noexcept {
    if (started_) return BridgeStatus::already_started;
    if (!roster.session || !roster.count || roster.count > bot::max_agents ||
        !valid_ticks || valid_ticks > bot::max_agents || !valid_config(config) ||
        !valid_engagement_config(engagement) ||
        epoch_ >= UINT64_MAX-1) return BridgeStatus::bad_request;
    static_assert(bot::max_agents <= UINT8_MAX);
    for (std::size_t i = 0; i < roster.count; ++i) {
        if (!roster.ids[i]) return BridgeStatus::bad_request;
        std::size_t j = i;
        while (j && roster.ids[order_[j-1]] > roster.ids[i]) {
            order_[j] = order_[j-1];
            --j;
        }
        if (j && roster.ids[order_[j-1]] == roster.ids[i]) return BridgeStatus::bad_request;
        order_[j] = static_cast<std::uint8_t>(i);
    }
    roster_ = roster;
    config_ = config;
    engagement_ = engagement;
    valid_ticks_ = valid_ticks;
    for (auto& a : agents_) {
        reset_agent(a);
        a.last_generation = 0;
        a.available = false;
    }
    ++epoch_;
    tick_ = 0;
    published_ = faulted_ = false;
    started_ = true;
    return BridgeStatus::ok;
}
std::size_t MotionBridge::find(portable::AgentId id) const noexcept {
    std::size_t lo = 0, hi = roster_.count;
    while (lo < hi) {
        const auto mid = lo+(hi-lo)/2;
        if (roster_.ids[order_[mid]] < id) lo = mid+1;
        else hi = mid;
    }
    if (lo == roster_.count || roster_.ids[order_[lo]] != id) return roster_.count;
    return order_[lo];
}
BridgeStatus MotionBridge::fault(BridgeStatus why) noexcept {
    published_ = false;
    faulted_ = true;
    return why;
}
void MotionBridge::stop() noexcept {
    started_ = faulted_ = published_ = false;
}

BridgeStatus MotionBridge::advance(const GoalPool& pool, const portable::CommandBatch& commands,
                                   const NavigationFrame& frame) noexcept {
    published_ = false;
    if (!started_ || faulted_) return BridgeStatus::not_active;
    if (tick_ == UINT64_MAX || frame.session != roster_.session || frame.tick != tick_ ||
        frame.count != roster_.count || commands.session != frame.session ||
        commands.tick != frame.tick || commands.count > roster_.count)
        return fault(BridgeStatus::bad_frame);
    // Full validation before any agent/follower state changes. A full frame
    // cannot smuggle a command addressed to an unavailable or recycled slot.
    for (std::size_t i = 0; i < frame.count; ++i) {
        const auto& s = frame.samples[i];
        const auto& a = agents_[i];
        if (s.id != roster_.ids[i] || s.generation == portable::actor_generation_missing ||
            (s.generation && s.localized &&
             (s.node >= max_nodes || s.position.x < -coordinate_limit ||
              s.position.x > coordinate_limit || s.position.y < -coordinate_limit ||
              s.position.y > coordinate_limit))) return fault(BridgeStatus::bad_frame);
        if (s.generation && (s.generation < a.last_generation ||
            (!a.available && s.generation == a.last_generation)))
            return fault(BridgeStatus::bad_lifecycle);
    }
    // An index per slot is sufficient, including explicit no-decision slots.
    std::array<std::uint8_t, bot::max_agents> indices{};
    constexpr std::uint8_t absent = UINT8_MAX;
    indices.fill(absent);
    for (std::size_t i = 0; i < commands.count; ++i) {
        const auto& c = commands.commands[i];
        const auto j = find(c.id);
        if (j == roster_.count || indices[j] != absent || !c.generation ||
            c.generation != frame.samples[j].generation ||
            static_cast<unsigned>(c.intent) > static_cast<unsigned>(bot::Intent::disengage))
            return fault(BridgeStatus::bad_command);
        indices[j] = static_cast<std::uint8_t>(i);
    }
    output_.count = roster_.count;
    claimed_.fill(false);
    for (std::size_t i = 0; i < roster_.count; ++i)
        update_agent(pool, i, indices[i] == absent ? nullptr : &commands.commands[indices[i]],
                     frame.samples[i]);
    ++tick_;
    published_ = true;
    return BridgeStatus::ok;
}

void MotionBridge::update_agent(const GoalPool& pool, std::size_t index,
                                const portable::Command* command,
                                const NavigationSample& s) noexcept {
    auto& a = agents_[index];
    auto& out = output_.records[index];
    out = {};
    out.session = roster_.session;
    out.epoch = epoch_;
    out.tick = tick_;
    out.actor = {s.id, s.generation};
    if (!s.generation) {
        reset_agent(a);
        a.available = false;
        out.gate = MotionGate::unavailable;
        return;
    }
    if (!a.available || s.generation != a.last_generation) reset_agent(a);
    a.available = true;
    a.last_generation = s.generation;
    if (command) {
        const auto dest = destination(command->intent,s);
        if (!a.assigned || a.intent != command->intent || !same_ticket(a.ticket,dest)) {
            reset_agent(a);
            a.assigned = true;
            a.intent = command->intent;
            a.ticket = dest;
        }
        a.authorized = true;
        a.decision_tick = tick_;
    }
    out.intent = a.intent;
    out.ticket = a.ticket;
    if (!a.authorized) { out.gate = a.denied; return; }
    if (tick_ - a.decision_tick >= valid_ticks_) {
        revoke(a, MotionGate::expired);
        out.gate = a.denied;
        return;
    }
    if (!navigates(a.intent)) { out.gate = MotionGate::non_navigation; return; }
    if (!same_ticket(a.ticket,destination(a.intent,s))) {
        revoke(a, MotionGate::goal_changed);
        out.gate = a.denied;
        return;
    }
    if (!a.ticket.owner) { out.gate = MotionGate::no_goal; return; }
    const auto state = pool.state(a.ticket);
    if (state == GoalState::stale) {
        revoke(a, MotionGate::stale_goal);
        out.gate = a.denied;
        return;
    }
    if (!s.localized) {
        revoke(a, MotionGate::missing_localization);
        out.gate = a.denied;
        return;
    }
    if (state == GoalState::planning) { out.gate = MotionGate::waiting_plan; return; }
    const auto* plan = pool.ready_plan(a.ticket); // same owner, no concurrent mutation
    out.gate = MotionGate::follow;
    if (a.terminal) {
        out.movement.status = a.terminal_status;
        return;
    }
    if (!a.bound) {
        a.bound = plan && a.follower.start(*plan,out.actor,tick_,config_);
        if (!a.bound) {
            a.terminal = true;
            a.terminal_status = FollowStatus::invalid_observation;
            out.movement.status = a.terminal_status;
            return;
        }
    }
    out.movement = a.follower.advance(*plan,{out.actor,a.ticket.revision,tick_,s.node,s.position});
    if (out.movement.status != FollowStatus::moving &&
        out.movement.status != FollowStatus::awaiting_node) {
        a.bound = false;
        a.terminal = true;
        a.terminal_status = out.movement.status;
    }
}

std::size_t MotionBridge::current_slot(const RoutedMotion& record) const noexcept {
    if (!published_ || record.session != roster_.session || record.epoch != epoch_)
        return roster_.count;
    const auto i = find(record.actor.slot);
    if (i == roster_.count) return i;
    const auto& current = output_.records[i];
    if (current.session != record.session || current.epoch != record.epoch ||
        current.tick != record.tick || !actor_equal(current.actor,record.actor) ||
        current.gate != record.gate || current.intent != record.intent ||
        !same_ticket(current.ticket,record.ticket) ||
        !movement_equal(current.movement,record.movement)) return roster_.count;
    return i;
}

bool MotionBridge::claim(const GoalPool& pool, const RoutedMotion& record,
                         std::uint64_t live_session, std::uint64_t live_tick,
                         ActorKey live_actor, GoalTicket live_goal) noexcept {
    if (live_session != record.session || live_tick != record.tick ||
        !actor_equal(live_actor,record.actor) || !same_ticket(live_goal,record.ticket) ||
        record.gate != MotionGate::follow ||
        record.movement.status != FollowStatus::moving) return false;
    const auto i = current_slot(record);
    if (i == roster_.count || claimed_[i] || !pool.ready_plan(record.ticket)) return false;
    claimed_[i] = true;
    return true;
}

bool MotionBridge::project_control(const GoalPool& pool, const RoutedMotion& record,
                                   const ViewSample& view, LocalControl& out) const noexcept {
    out = LocalControl{};
    const auto i = current_slot(record);
    if (i == roster_.count || !record.actor.generation ||
        view.session != record.session || view.epoch != record.epoch || view.tick != record.tick ||
        !actor_equal(view.actor,record.actor)) return false;
    if (view.heading_known &&
        (view.forward.x < -coordinate_limit || view.forward.x > coordinate_limit ||
         view.forward.y < -coordinate_limit || view.forward.y > coordinate_limit ||
         (!view.forward.x && !view.forward.y))) return false;

    LocalControl result{};
    result.session=record.session; result.epoch=record.epoch; result.tick=record.tick;
    result.actor=record.actor; result.gate=ControlGate::neutral;
    if (record.gate == MotionGate::follow && record.movement.status == FollowStatus::moving) {
        if (!same_ticket(view.goal,record.ticket)) result.gate=ControlGate::changed_goal;
        else if (!pool.ready_plan(record.ticket)) result.gate=ControlGate::stale_goal;
        else if (!view.heading_known) result.gate=ControlGate::missing_heading;
        else {
            // Exact integer dot and perpendicular dot. L-infinity scaling
            // retains the requested max-axis magnitude, independently of
            // heading-vector scale. Bounded products fit in signed int64;
            // division truncates toward zero on every supported ABI.
            const std::int64_t x=record.movement.axis_x, y=record.movement.axis_y;
            const std::int64_t fx=view.forward.x, fy=view.forward.y;
            const auto f=x*fx+y*fy, l=y*fx-x*fy;
            const auto magnitude=max_abs(x,y), denominator=max_abs(f,l);
            if (!magnitude || magnitude>axis_full || !denominator) return false;
            result.forward=static_cast<std::int16_t>(f*magnitude/denominator);
            result.lateral=static_cast<std::int16_t>(l*magnitude/denominator);
            result.gate=ControlGate::moving;
        }
    } else if (record.gate == MotionGate::non_navigation && record.intent == bot::Intent::engage) {
        const auto& target=view.engagement;
        if (!target.target.slot && !target.target.generation) {
            result.gate=ControlGate::target_missing;
        } else {
            if (!valid_target_key(target.target,record.actor)) return false;
            // Controlled roster targets must agree with this tick's full actor
            // frame. External targets rely on independent provider observation.
            const auto j=find(target.target.slot);
            if (!target.visible || !target.eligible ||
                (j!=roster_.count && !actor_equal(output_.records[j].actor,target.target))) {
                result.gate=ControlGate::target_blocked;
            } else {
                result.target=target.target;
                if (!target.aim_known) {
                    result.gate=ControlGate::aim_missing;
                } else {
                    if (!valid_aim(target)) return false;
                    result.look_yaw=look_axis(target.yaw_error,engagement_);
                    result.look_pitch=look_axis(target.pitch_error,engagement_);
                    if (result.look_yaw || result.look_pitch) result.gate=ControlGate::aiming;
                    else if (!target.action_ready) result.gate=ControlGate::action_waiting;
                    else {
                        result.gate=ControlGate::action_ready;
                        result.activate=true;
                    }
                }
            }
        }
    }
    out=result;
    return true;
}

bool MotionBridge::claim_control(const GoalPool& pool, const RoutedMotion& record,
                                 const ViewSample& live_view, const LocalControl& control) noexcept {
    const auto i=current_slot(record);
    if (i==roster_.count || claimed_[i]) return false;
    LocalControl current{};
    if (!project_control(pool,record,live_view,current) || !control_equal(control,current)) return false;
    claimed_[i]=true;
    return true;
}
bool MotionBridge::select_target(const RoutedMotion& record, const PerceptionFrame& perception,
                                 EngagementSample& out) const noexcept {
    out=EngagementSample{};
    const auto slot=current_slot(record);
    if (slot==roster_.count || !record.actor.generation ||
        perception.session!=record.session || perception.epoch!=record.epoch ||
        perception.tick!=record.tick || !actor_equal(perception.actor,record.actor) ||
        perception.count>max_targets || (perception.count && !perception.candidates)) return false;
    // A sorted byte-index scratch list detects duplicate slots even among
    // hidden/stale candidates. Binary insertion bounds comparisons, and
    // shifts only bytes; no heap or mutation of caller-owned observations.
    static_assert(max_targets <= UINT8_MAX);
    std::array<std::uint8_t,max_targets> order{};
    const TargetCandidate* best=nullptr;
    const bool authorized=record.gate==MotionGate::non_navigation && record.intent==bot::Intent::engage;
    for (std::size_t i=0;i<perception.count;++i) {
        const auto& c=perception.candidates[i];
        const auto& o=c.observation;
        if (!valid_target_key(o.target,record.actor)) return false;
        std::size_t lo=0,hi=i;
        while (lo<hi) {
            const auto mid=lo+(hi-lo)/2;
            if (perception.candidates[order[mid]].observation.target.slot<o.target.slot) lo=mid+1;
            else hi=mid;
        }
        if (lo<i && perception.candidates[order[lo]].observation.target.slot==o.target.slot) return false;
        for (std::size_t j=i;j>lo;--j) order[j]=order[j-1];
        order[lo]=static_cast<std::uint8_t>(i);

        if (!o.visible || !o.eligible) continue;
        if (o.aim_known && !valid_aim(o)) return false;
        const auto target_slot=find(o.target.slot);
        if (target_slot!=roster_.count && !actor_equal(output_.records[target_slot].actor,o.target)) continue;
        if (authorized && (!best || preferred(c,*best))) best=&c;
    }
    if (best) out=best->observation;
    return true;
}

bool MotionBridge::project_perception(const GoalPool& pool, const RoutedMotion& record,
                                       const ViewSample& view, const PerceptionFrame& perception,
                                       LocalControl& out) const noexcept {
    out=LocalControl{};
    ViewSample selected=view;
    if (!select_target(record,perception,selected.engagement)) return false;
    return project_control(pool,record,selected,out);
}

bool MotionBridge::claim_perception(const GoalPool& pool, const RoutedMotion& record,
                                     const ViewSample& live_view, const PerceptionFrame& live_perception,
                                     const LocalControl& control) noexcept {
    const auto i=current_slot(record);
    if (i==roster_.count || claimed_[i]) return false;
    ViewSample selected=live_view;
    if (!select_target(record,live_perception,selected.engagement)) return false;
    return claim_control(pool,record,selected,control);
}

}
