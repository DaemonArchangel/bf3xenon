#include "bf3xenon/route_follow.hpp"

namespace xenon::nav {
namespace {
bool in_bounds(Point p) noexcept {
    return p.x >= -coordinate_limit && p.x <= coordinate_limit &&
           p.y >= -coordinate_limit && p.y <= coordinate_limit;
}
bool same(Point a, Point b) noexcept { return a.x == b.x && a.y == b.y; }
bool same_actor(ActorKey a, ActorKey b) noexcept {
    return a.slot == b.slot && a.generation == b.generation;
}
std::int32_t abs_component(std::int32_t n) noexcept { return n < 0 ? -n : n; }
std::uint32_t distance(Point a, Point b) noexcept {
    const auto x = abs_component(a.x - b.x), y = abs_component(a.y - b.y);
    return static_cast<std::uint32_t>(x > y ? x : y);
}
// Bounded deltas and products allow defined signed 32-bit integer math.
static_assert(2 * std::int64_t{coordinate_limit} * axis_full <= INT32_MAX);
}

bool WaypointPlan::revoke() noexcept {
    if (revision_ == UINT64_MAX) { valid_ = false; return false; }
    ++revision_;
    // Reserve the maximum value as permanent exhaustion, never a valid token.
    if (revision_ == UINT64_MAX) { valid_ = false; return false; }
    return true;
}

bool WaypointPlan::configure(std::size_t nodes, const Point* positions,
                             const Edge* edges, std::size_t count) noexcept {
    valid_ = false;
    nodes_ = 0;
    if (!revoke() || !positions || !nodes || nodes > max_nodes ||
        count > max_edges || (count && !edges)) return false;
    for (std::size_t i = 0; i < nodes; ++i) {
        const Point p = positions[i];
        if (!in_bounds(p)) return false;
        for (std::size_t j = 0; j < i; ++j)
            if (same(p, points_[j])) return false; // ambiguous planar waypoint
        points_[i] = p;
    }
    if (!field_.configure(nodes, edges, count)) return false;
    nodes_ = nodes;
    valid_ = true;
    return true;
}

bool WaypointPlan::begin(Node goal) noexcept {
    if (!revoke() || !valid_) return false;
    return field_.begin(goal);
}

StepResult WaypointPlan::step(std::size_t budget) noexcept {
    if (!budget || budget > max_nodes) return {StepStatus::invalid_budget, 0};
    if (!valid_) return {StepStatus::not_started, 0};
    return field_.step(budget);
}

Route WaypointPlan::query(Node node) const noexcept {
    if (!valid_) return {RouteStatus::invalid_start, no_node, no_distance};
    return field_.query(node);
}

bool WaypointPlan::position(Node node, Point& out) const noexcept {
    out = {};
    if (!ready() || node >= nodes_) return false;
    out = points_[node];
    return true;
}

bool RouteFollower::start(const WaypointPlan& plan, ActorKey actor,
                          std::uint64_t first_tick, const FollowConfig& config) noexcept {
    // Any start attempt revokes old movement state.
    stop(FollowStatus::idle);
    plan_ = nullptr;
    if (!plan.ready() || !actor.slot || !actor.generation ||
        actor.generation == UINT32_MAX || first_tick == UINT64_MAX ||
        config.arrival_radius > 2 * coordinate_limit ||
        !config.progress_delta || config.progress_delta > 2 * coordinate_limit ||
        !config.stall_ticks) return false;
    plan_ = &plan;
    revision_ = plan.revision();
    next_tick_ = first_tick;
    actor_ = actor;
    config_ = config;
    node_ = target_ = no_node;
    best_ = 0;
    stalled_ = 0;
    status_ = FollowStatus::awaiting_sample;
    return true;
}

MotionIntent RouteFollower::stop(FollowStatus reason) noexcept {
    status_ = reason;
    MotionIntent result{};
    result.status = reason;
    return result;
}

MotionIntent RouteFollower::advance(const WaypointPlan& plan,
                                     const MotionObservation& o) noexcept {
    if (!active()) return stop(status_);
    if (&plan != plan_ || !plan.ready() || revision_ != plan.revision() ||
        revision_ != o.revision)
        return stop(FollowStatus::stale_plan);
    if (next_tick_ == UINT64_MAX) return stop(FollowStatus::tick_exhausted);
    if (o.tick != next_tick_ || !same_actor(o.actor, actor_) || !in_bounds(o.position))
        return stop(FollowStatus::invalid_observation);

    Point current{};
    if (!plan.position(o.node, current)) return stop(FollowStatus::invalid_observation);
    // Localization is authoritative only under the caller's stated contract.
    // Do not accept unexpected skips, or arrival reports far from the waypoint.
    const bool changed = o.node != node_;
    if (node_ != no_node && changed &&
        (o.node != target_ || distance(o.position, current) > config_.arrival_radius))
        return stop(FollowStatus::invalid_observation);
    const Route route = plan.query(o.node);
    if (route.status == RouteStatus::unreachable) return stop(FollowStatus::unreachable);
    if (route.status != RouteStatus::move && route.status != RouteStatus::arrived)
        return stop(FollowStatus::invalid_observation);
    Node target = route.status == RouteStatus::arrived ? o.node : route.next;
    Point destination{};
    if (!plan.position(target, destination)) return stop(FollowStatus::invalid_observation);
    const std::uint32_t remaining = distance(o.position, destination);
    if (route.status == RouteStatus::arrived && remaining <= config_.arrival_radius)
        return stop(FollowStatus::arrived);
    if (changed || target != target_) {
        best_ = remaining;
        stalled_ = 0;
    } else if (remaining <= best_ && best_ - remaining >= config_.progress_delta) {
        best_ = remaining;
        stalled_ = 0;
    } else if (++stalled_ >= config_.stall_ticks) {
        return stop(FollowStatus::stalled);
    }

    node_ = o.node;
    target_ = target;
    ++next_tick_; // maximum is reserved; the next observation must stop
    MotionIntent result{};
    result.target = target;
    result.actor = actor_;
    result.revision = revision_;
    result.tick = o.tick;
    if (remaining <= config_.arrival_radius) {
        status_ = FollowStatus::awaiting_node; // no fabricated node transition
    } else {
        status_ = FollowStatus::moving;
        const auto denominator = static_cast<std::int32_t>(remaining);
        result.axis_x = static_cast<std::int16_t>((destination.x - o.position.x) * axis_full / denominator);
        result.axis_y = static_cast<std::int16_t>((destination.y - o.position.y) * axis_full / denominator);
    }
    result.status = status_;
    return result;
}
}
