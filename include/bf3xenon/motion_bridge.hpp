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
// Original game-independent engagement observation. The provider determines
// identity, visibility, opponent eligibility and actor readiness.
// Relative view error is supplied in normalized abstract units, not a game
// angle, geometry or input ABI. No target search/tracking state is retained.
// An empty key means no target; partial/missing-generation or self keys are
// invalid. Error fields are meaningful only with a visible eligible target
// and aim_known. Never reuse a previous sample on a missing observation.
struct EngagementSample {
    ActorKey target{};
    bool visible = false, eligible = false, aim_known = false, action_ready = false;
    std::int32_t yaw_error = 0, pitch_error = 0;
};
// Borrowed, complete list of candidate observations for one current actor.
// Externally supplied rank cost: smaller is preferred, in abstract units.
// Keys must be nonempty, unique by slot and not self. No memory access beyond
// count; caller owns the array and keeps it alive and unchanged for the
// synchronous call. Output must not alias the candidate array.
// A provider must report a bounded reconciled list rather than silently
// truncating it; an empty list explicitly means no candidates.
inline constexpr std::size_t max_targets = 128;
struct TargetCandidate {
    EngagementSample observation{};
    std::uint16_t range_cost = 0;
};
struct PerceptionFrame {
    std::uint64_t session = 0, epoch = 0, tick = UINT64_MAX;
    ActorKey actor{};
    std::size_t count = 0;
    const TargetCandidate* candidates = nullptr;
};
// Synthetic defaults, not calibrated game controller values. The controller
// emits no look correction inside the inclusive deadband; beyond it the
// signed correction is clamped to max_look_axis. A game provider must
// establish its own normalized units and actual application semantics.
struct EngagementConfig {
    std::uint16_t deadband = 256;
    std::uint16_t max_look_axis = 8192;
};
// A fresh externally observed planar forward vector. Components are in
// [-coordinate_limit, coordinate_limit]; scale is irrelevant, (0,0) is
// invalid when heading_known is true. A missing view is explicit, not a
// cached heading. The provider owns the view/world convention.
struct ViewSample {
    // Bind the observation to the current bridge epoch when acquired. Do
    // not restamp an old view after a restart, even if session/tick match.
    std::uint64_t session = 0, epoch = 0, tick = UINT64_MAX;
    ActorKey actor{};
    bool heading_known = false;
    Point forward{};
    // Independently refreshed live assignment of the current navigation
    // intent (empty if none), not a copy of the requested motion ticket.
    GoalTicket goal{};
    EngagementSample engagement{};
};
enum class ControlGate : std::uint8_t {
    invalid, neutral, missing_heading, changed_goal, stale_goal, moving,
    target_missing, target_blocked, aim_missing, aiming, action_waiting, action_ready
};
struct LocalControl {
    std::uint64_t session = 0, epoch = 0, tick = UINT64_MAX;
    ActorKey actor{};
    ControlGate gate = ControlGate::invalid;
    // Positive forward follows ViewSample::forward; positive lateral follows
    // its +90 degree perpendicular. These are abstract normalized axes,
    // NOT game-specific controller values.
    std::int16_t forward = 0, lateral = 0;
    // Exclusive with movement: original normalized view corrections or a
    // one-tick abstract engagement activation. Explicit zero/false on other
    // gates; target is carried only when visible and eligible. An activation
    // is not proof of firing, input delivery or any effect in an actual game.
    ActorKey target{};
    std::int16_t look_yaw = 0, look_pitch = 0;
    bool activate = false;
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
                       const FollowConfig& config = {},
                       const EngagementConfig& engagement = {}) noexcept;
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
    // Latest-record-only projection, preserving max-axis magnitude under
    // the abstract planar basis. A valid live actor receives either fresh
    // movement or an explicit zero-axis request, including on loss of view,
    // changed/retired goal, hold or expired policy. Invalid/retired actor identity
    // returns false and clears out. A current authorized engage policy can
    // request look/activation only with fresh eligible target and aim data.
    // This cannot deliver/release controls or establish game input semantics.
    bool project_control(const GoalPool& pool, const RoutedMotion& record,
                         const ViewSample& view, LocalControl& out) const noexcept;
    // Recompute with independently refreshed live view/assignment at application time.
    // The entire projected request must agree. Shares the exact same
    // one-shot claim ledger as claim(), including for zero-axis requests.
    // No retry after a successful claim; provider owns delivery/readback and
    // cleanup/release for retired actors (never command generation zero).
    bool claim_control(const GoalPool& pool, const RoutedMotion& record,
                       const ViewSample& live_view, const LocalControl& control) noexcept;
    // Deterministic, stateless selection from the current bounded list.
    // Validate all keys/duplicates and relevant errors before returning
    // anything. Ignore hidden/ineligible/stale controlled roster actors.
    // Prefer known aim, smaller range cost, smaller max absolute aim error,
    // then lower slot ID. Readiness does not affect selection. A non-engage
    // policy or no eligible candidate yields an empty sample. Invalid
    // frame clears out and returns false; no cached target is reused.
    bool select_target(const RoutedMotion& record, const PerceptionFrame& perception,
                       EngagementSample& out) const noexcept;
    // Use the selected observation instead of view.engagement. Both the ego
    // view and candidate frame must match the current record. Recompute the
    // selection using an independent live list at claim time; all claim
    // entry points share the same one-shot ledger. No physical effect proof.
    bool project_perception(const GoalPool& pool, const RoutedMotion& record,
                            const ViewSample& view, const PerceptionFrame& perception,
                            LocalControl& out) const noexcept;
    bool claim_perception(const GoalPool& pool, const RoutedMotion& record,
                          const ViewSample& live_view, const PerceptionFrame& live_perception,
                          const LocalControl& control) noexcept;
private:
    std::size_t current_slot(const RoutedMotion& record) const noexcept;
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
    EngagementConfig engagement_{};
    std::size_t valid_ticks_ = 0;
    std::uint64_t epoch_ = 0, tick_ = 0;
    bool started_ = false, faulted_ = false, published_ = false;
};
}
