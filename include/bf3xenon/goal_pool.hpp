#pragma once
#include "bf3xenon/route_follow.hpp"

namespace xenon::nav {
// Independent four-destination planning capacity, not a title limit. A
// destination is retained explicitly; duplicate requests share the same plan.
// No implicit eviction, per-agent graph search, allocation or thread handoff.
inline constexpr std::size_t max_goals = 4;

class GoalPool;
// Local identity: pool + slot + revision. Never serialize this object.
// Keep it with any queued MotionIntent; revision alone is NOT unique between
// destinations. The pool must outlive all tickets and follower bindings.
struct GoalTicket {
    const GoalPool* owner = nullptr;
    std::size_t slot = max_goals;
    std::uint64_t revision = 0;
};
inline bool same_ticket(GoalTicket a, GoalTicket b) noexcept {
    return a.owner == b.owner && a.slot == b.slot && a.revision == b.revision;
}
enum class GoalRequestStatus : std::uint8_t {
    unavailable, invalid_goal, full, started, shared
};
struct GoalRequest {
    GoalRequestStatus status;
    GoalTicket ticket{};
};
enum class GoalState : std::uint8_t { stale, planning, ready };
enum class PoolStepStatus : std::uint8_t { invalid_budget, idle, working, complete };
struct PoolStep {
    PoolStepStatus status;
    std::uint16_t settled; // TOTAL across all destinations
    std::uint8_t completed; // fields newly completed by this call
};

// Single owner, fixed capacity. All slots copy the same graph at configure;
// configure/release revoke outstanding tickets, including in-flight followers.
// A release is a global destination retirement, not a per-agent reference
// count: the owner should stop assigning that destination before releasing.
// step is a persistent round-robin across unfinished fields and spends at most
// the caller's total settlement budget (1..max_nodes); no work on ready fields.
// All mutation and intent application must be serialized by the owner.
class GoalPool {
public:
    GoalPool() = default;
    GoalPool(const GoalPool&) = delete;
    GoalPool& operator=(const GoalPool&) = delete;
    bool configure(std::size_t nodes, const Point* points,
                   const Edge* edges, std::size_t count) noexcept;
    GoalRequest request(Node goal) noexcept;
    bool release(GoalTicket ticket) noexcept;
    PoolStep step(std::size_t budget) noexcept;
    GoalState state(GoalTicket ticket) const noexcept;
    // Only a fully computed, currently reserved plan is exposed.
    const WaypointPlan* ready_plan(GoalTicket ticket) const noexcept;
private:
    std::size_t find(GoalTicket ticket) const noexcept;
    bool has_pending() const noexcept;
    struct Slot {
        WaypointPlan plan{};
        Node goal = no_node;
    };
    std::array<Slot, max_goals> slots_{};
    std::size_t cursor_ = 0, nodes_ = 0;
};
}
