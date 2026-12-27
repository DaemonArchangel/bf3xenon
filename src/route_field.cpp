#include "bf3xenon/route_field.hpp"

namespace xenon::nav {
bool RouteField::configure(std::size_t nodes, const Edge* edges, std::size_t count) noexcept {
    // Fail closed before touching caller-supplied data; no stale route survives.
    state_ = FieldState::unconfigured;
    nodes_ = 0;
    goal_ = no_node;
    pending_ = 0;
    if (!nodes || nodes > max_nodes || count > max_edges || (count && !edges))
        return false;
    head_.fill(no_edge);
    for (std::size_t i = 0; i < count; ++i) {
        const Edge e = edges[i];
        if (e.from >= nodes || e.to >= nodes || e.from == e.to || !e.cost)
            return false;
        for (auto j = head_[e.to]; j != no_edge; j = incoming_[j].next)
            if (incoming_[j].from == e.from) return false;
        incoming_[i] = {e.from, e.cost, head_[e.to]};
        head_[e.to] = static_cast<std::uint16_t>(i);
    }
    nodes_ = static_cast<Node>(nodes);
    state_ = FieldState::idle;
    return true;
}

bool RouteField::begin(Node goal) noexcept {
    if (state_ == FieldState::unconfigured) return false;
    state_ = FieldState::idle;
    goal_ = no_node;
    pending_ = 0;
    if (goal >= nodes_) return false;
    distance_.fill(no_distance);
    next_.fill(no_node);
    settled_.fill(false);
    goal_ = goal;
    distance_[goal] = 0;
    pending_ = 1;
    state_ = FieldState::planning;
    return true;
}

StepResult RouteField::step(std::size_t budget) noexcept {
    if (!budget || budget > max_nodes) return {StepStatus::invalid_budget, 0};
    if (state_ == FieldState::ready) return {StepStatus::complete, 0};
    if (state_ != FieldState::planning) return {StepStatus::not_started, 0};
    std::uint16_t done = 0;
    while (done < budget && pending_) {
        Node u = no_node;
        std::uint32_t cost = no_distance;
        // Strict comparison; ascending node order breaks equal-distance ties.
        for (Node n = 0; n < nodes_; ++n) {
            if (!settled_[n] && distance_[n] < cost) {
                u = n;
                cost = distance_[n];
            }
        }
        // Invariant: pending_ counts finite, unsettled nodes. No sentinel
        // can be selected here. Positive costs bound finite simple routes.
        settled_[u] = true;
        --pending_;
        ++done;
        for (auto i = head_[u]; i != no_edge; i = incoming_[i].next) {
            const Incoming e = incoming_[i];
            if (settled_[e.from]) continue;
            const std::uint32_t candidate = cost + e.cost;
            if (candidate < distance_[e.from]) {
                if (distance_[e.from] == no_distance) ++pending_;
                distance_[e.from] = candidate;
                next_[e.from] = u;
            } else if (candidate == distance_[e.from] && u < next_[e.from]) {
                // Canonical successor independent of edge enumeration order.
                next_[e.from] = u;
            }
        }
    }
    if (!pending_) {
        state_ = FieldState::ready;
        return {StepStatus::complete, done};
    }
    return {StepStatus::working, done};
}

Route RouteField::query(Node start) const noexcept {
    if (state_ == FieldState::unconfigured || start >= nodes_)
        return {RouteStatus::invalid_start, no_node, no_distance};
    if (state_ != FieldState::ready)
        return {RouteStatus::not_ready, no_node, no_distance};
    if (start == goal_) return {RouteStatus::arrived, no_node, 0};
    if (distance_[start] == no_distance)
        return {RouteStatus::unreachable, no_node, no_distance};
    return {RouteStatus::move, next_[start], distance_[start]};
}
}
