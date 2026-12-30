#include "bf3xenon/goal_pool.hpp"

namespace xenon::nav {
bool GoalPool::configure(std::size_t nodes, const Point* points,
                         const Edge* edges, std::size_t count) noexcept {
    nodes_ = 0;
    cursor_ = 0;
    bool ok = true;
    // Even a failed reconfiguration must revoke EVERY slot. Do not
    // short-circuit this loop after a bad input or exhausted revision.
    for (auto& slot : slots_) {
        slot.goal = no_node;
        if (!slot.plan.configure(nodes, points, edges, count)) ok = false;
    }
    if (ok) nodes_ = nodes;
    return ok;
}

GoalRequest GoalPool::request(Node goal) noexcept {
    if (!nodes_) return {GoalRequestStatus::unavailable, {}};
    if (goal >= nodes_) return {GoalRequestStatus::invalid_goal, {}};
    for (std::size_t i = 0; i < slots_.size(); ++i)
        if (slots_[i].goal == goal)
            return {GoalRequestStatus::shared, {this, i, slots_[i].plan.revision()}};
    for (std::size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = slots_[i];
        if (slot.goal != no_node || !slot.plan.begin(goal)) continue;
        slot.goal = goal;
        return {GoalRequestStatus::started, {this, i, slot.plan.revision()}};
    }
    // Includes permanently exhausted slots: never recycle a revision.
    return {GoalRequestStatus::full, {}};
}

std::size_t GoalPool::find(GoalTicket ticket) const noexcept {
    if (nodes_ && ticket.owner == this && ticket.slot < slots_.size() && ticket.revision) {
        const auto& slot = slots_[ticket.slot];
        if (slot.goal != no_node && slot.plan.revision() == ticket.revision)
            return ticket.slot;
    }
    return slots_.size();
}

bool GoalPool::release(GoalTicket ticket) noexcept {
    const auto i = find(ticket);
    if (i == slots_.size()) return false;
    auto& slot = slots_[i];
    slot.goal = no_node;
    // begin(no_node) is the deliberate invalidation operation; cannot
    // become ready, even if revision exhaustion permanently disables slot.
    slot.plan.begin(no_node);
    return true;
}

GoalState GoalPool::state(GoalTicket ticket) const noexcept {
    const auto i = find(ticket);
    if (i == slots_.size()) return GoalState::stale;
    return slots_[i].plan.ready() ? GoalState::ready : GoalState::planning;
}

const WaypointPlan* GoalPool::ready_plan(GoalTicket ticket) const noexcept {
    const auto i = find(ticket);
    return i != slots_.size() && slots_[i].plan.ready() ? &slots_[i].plan : nullptr;
}

bool GoalPool::has_pending() const noexcept {
    for (const auto& slot : slots_)
        if (slot.goal != no_node && !slot.plan.ready()) return true;
    return false;
}

PoolStep GoalPool::step(std::size_t budget) noexcept {
    if (!budget || budget > max_nodes) return {PoolStepStatus::invalid_budget, 0, 0};
    if (!has_pending()) return {PoolStepStatus::idle, 0, 0};
    PoolStep result{PoolStepStatus::working, 0, 0};
    while (result.settled < budget) {
        // Advance cursor across idle and completed slots. Every unfinished
        // field receives one settlement before any unfinished field repeats.
        std::size_t scanned = 0;
        while (scanned < slots_.size() &&
               (slots_[cursor_].goal == no_node || slots_[cursor_].plan.ready())) {
            cursor_ = (cursor_ + 1) % slots_.size();
            ++scanned;
        }
        if (scanned == slots_.size()) break;
        auto& slot = slots_[cursor_];
        const auto r = slot.plan.step(1);
        cursor_ = (cursor_ + 1) % slots_.size();
        result.settled += r.settled;
        if (r.status == StepStatus::complete) ++result.completed;
        // A reserved unfinished plan is necessarily planning and settles
        // exactly one node. Defensive zero-progress break avoids spin.
        if (!r.settled) break;
    }
    if (!has_pending()) result.status = PoolStepStatus::complete;
    return result;
}
}
