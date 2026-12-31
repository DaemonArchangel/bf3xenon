#pragma once
#include "bf3xenon/goal_pool.hpp"
#include "bf3xenon/match_adapter.hpp"

namespace xenon::nav {
// Independent companion to the original provider contract. The source of
// localization and destination assignments is EXTERNAL; no title ABI, map,
// actor manipulation, view transform or game input is implemented here.
struct NavigationSample {
    portable::AgentId id = 0;
    portable::ActorGeneration generation = portable::actor_generation_missing;
    bool localized = false;
    Node node = no_node;
    Point position{};
    GoalTicket cover{}, supply{}, objective{};
};
struct NavigationFrame {
    std::uint64_t session = 0, tick = UINT64_MAX;
    std::size_t count = 0;
    // Complete roster in original begin() order, including unavailable slots.
    std::array<NavigationSample, bot::max_agents> samples{};
};

enum class MotionGate : std::uint8_t {
    unavailable, undecided, expired, non_navigation, no_goal, goal_changed,
    stale_goal, waiting_plan, missing_localization, follow
};
struct RoutedMotion {
    std::uint64_t session = 0, epoch = 0, tick = UINT64_MAX;
    ActorKey actor{};
    bot::Intent intent = bot::Intent::hold;
    GoalTicket ticket{};
    MotionGate gate = MotionGate::undecided;
    MotionIntent movement{};
};
struct MotionBatch {
    std::size_t count = 0;
    std::array<RoutedMotion, bot::max_agents> records{};
};
enum class BridgeStatus : std::uint8_t {
    ok, already_started, bad_request, not_active, bad_frame,
    bad_lifecycle, bad_command
};

// Single-owner companion for slow policy updates and fresh per-tick motion.
// A scheduled policy may be retained for at most valid_ticks (including its
// command tick); never retain direction axes. Require fresh localization,
// live generation and a matching goal ticket on EVERY tick. Only explicit
// cover/supply/objective destinations yield movement. No implicit retry of a
// terminal follower under the same intent/ticket, even on new policy updates.
// Failed validation revokes the entire unpublished/published batch and faults
// the bridge until stop/start. Session epoch prevents reuse across starts.
class MotionBridge {
public:
    MotionBridge() = default;
    MotionBridge(const MotionBridge&) = delete;
    MotionBridge& operator=(const MotionBridge&) = delete;
    BridgeStatus start(const portable::Roster& roster, std::size_t valid_ticks,
                       const FollowConfig& config = {}) noexcept;
    BridgeStatus advance(const GoalPool& pool, const portable::CommandBatch& commands,
                         const NavigationFrame& frame) noexcept;
    void stop() noexcept;
    const MotionBatch* latest() const noexcept { return published_ ? &output_ : nullptr; }
    // One-time local claim, not a delivery receipt. Must be called with an
    // independent current identity/tick/assignment check immediately before application.
    // A stale/altered/duplicate record cannot be claimed; a retired goal is
    // rejected even after advance. No automatic retry after a successful claim.
    bool claim(const GoalPool& pool, const RoutedMotion& record,
               std::uint64_t live_session, std::uint64_t live_tick,
               ActorKey live_actor, GoalTicket live_goal) noexcept;
private:
    struct Agent {
        RouteFollower follower{};
        portable::ActorGeneration last_generation = 0;
        bool available = false, assigned = false, authorized = false;
        bool bound = false, terminal = false;
        bot::Intent intent = bot::Intent::hold;
        GoalTicket ticket{};
        std::uint64_t decision_tick = 0;
        MotionGate denied = MotionGate::undecided;
        FollowStatus terminal_status = FollowStatus::idle;
    };
    std::size_t find(portable::AgentId id) const noexcept;
    BridgeStatus fault(BridgeStatus why) noexcept;
    static void revoke(Agent& a, MotionGate reason) noexcept;
    static void reset_agent(Agent& a) noexcept;
    void update_agent(const GoalPool& pool, std::size_t index,
                      const portable::Command* command,
                      const NavigationSample& sample) noexcept;
    portable::Roster roster_{};
    std::array<std::uint8_t, bot::max_agents> order_{};
    std::array<Agent, bot::max_agents> agents_{};
    std::array<bool, bot::max_agents> claimed_{};
    MotionBatch output_{};
    FollowConfig config_{};
    std::size_t valid_ticks_ = 0;
    std::uint64_t epoch_ = 0, tick_ = 0;
    bool started_ = false, faulted_ = false, published_ = false;
};
}
