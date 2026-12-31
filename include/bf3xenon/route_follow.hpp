#pragma once
#include "bf3xenon/route_field.hpp"

namespace xenon::nav {
// Original planar fixed-point prototype. Units and world axes are abstract;
// an external provider must supply valid localization and traversability.
inline constexpr std::int32_t coordinate_limit = 32767;
inline constexpr std::int32_t axis_full = 32767;
struct Point {
    std::int32_t x = 0, y = 0;
};

// Owns a copied, coherent graph + position snapshot. Any configure/begin
// attempt revokes old revisions (including rejected attempts). Version 0
// is never usable; on exhaustion this object remains permanently invalid.
// One owner; no concurrent mutation; noncopyable so identity stays stable.
class WaypointPlan {
public:
    WaypointPlan() = default;
    WaypointPlan(const WaypointPlan&) = delete;
    WaypointPlan& operator=(const WaypointPlan&) = delete;
    bool configure(std::size_t nodes, const Point* positions,
                   const Edge* edges, std::size_t count) noexcept;
    bool begin(Node goal) noexcept;
    StepResult step(std::size_t budget) noexcept;
    Route query(Node node) const noexcept;
    bool position(Node node, Point& out) const noexcept;
    bool ready() const noexcept { return valid_ && field_.state() == FieldState::ready; }
    std::uint64_t revision() const noexcept { return revision_; }
private:
    bool revoke() noexcept;
    RouteField field_{};
    std::array<Point, max_nodes> points_{};
    std::uint64_t revision_ = 0;
    std::size_t nodes_ = 0;
    bool valid_ = false;
};

struct ActorKey {
    std::uint32_t slot = 0, generation = 0;
};
// Read by const reference at the call boundary; consumers copy the values.
// Avoid six-byte aggregate-by-value transport at an ABI call boundary.
struct FollowConfig {
    std::uint16_t arrival_radius = 2; // inclusive L-infinity distance
    std::uint16_t progress_delta = 1; // cumulative improvement threshold
    std::uint16_t stall_ticks = 12;   // consecutive samples without improvement
};
struct MotionObservation {
    ActorKey actor{};
    std::uint64_t revision = 0, tick = 0;
    Node node = no_node; // last reached localized node, not merely nearest node
    Point position{};
};
enum class FollowStatus : std::uint8_t {
    idle, moving, awaiting_node, arrived, unreachable, stalled,
    stale_plan, invalid_observation, tick_exhausted, awaiting_sample
};
struct MotionIntent {
    FollowStatus status = FollowStatus::idle;
    Node target = no_node;
    std::int16_t axis_x = 0, axis_y = 0; // signed world-space direction; not controller input
    ActorKey actor{};
    std::uint64_t revision = 0, tick = 0;
};

// Per-actor, single-owner state. Plan must outlive this binding. Each sample
// must match actor, revision and expected tick. A change of localized node
// must be the previous target and be within the configured arrival radius.
// Non-moving outputs always have zero axes. Terminal states require explicit
// start; no automatic retry or reuse of a previous intent. Downstream must
// revalidate the intent's actor/revision/tick at actual application time.
class RouteFollower {
public:
    RouteFollower() = default;
    RouteFollower(const RouteFollower&) = delete;
    RouteFollower& operator=(const RouteFollower&) = delete;
    bool start(const WaypointPlan& plan, ActorKey actor,
               std::uint64_t first_tick, const FollowConfig& config = {}) noexcept;
    MotionIntent advance(const WaypointPlan& plan, const MotionObservation& observation) noexcept;
    FollowStatus status() const noexcept { return status_; }
private:
    MotionIntent stop(FollowStatus reason) noexcept;
    bool active() const noexcept {
        return status_ == FollowStatus::awaiting_sample || status_ == FollowStatus::moving ||
               status_ == FollowStatus::awaiting_node;
    }
    const WaypointPlan* plan_ = nullptr;
    std::uint64_t revision_ = 0, next_tick_ = 0;
    ActorKey actor_{};
    FollowConfig config_{};
    Node node_ = no_node, target_ = no_node;
    std::uint32_t best_ = 0;
    std::uint16_t stalled_ = 0;
    FollowStatus status_ = FollowStatus::idle;
};
}
