#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace xenon::nav {
// Independent directed graph of abstract traversable nodes. No title data,
// coordinate system, engine ABI or assumptions about playable map geometry.
using Node = std::uint16_t;
inline constexpr std::size_t max_nodes = 128;
inline constexpr std::size_t max_edges = 512;
inline constexpr Node no_node = UINT16_MAX;
inline constexpr std::uint32_t no_distance = UINT32_MAX;
struct Edge {
    Node from;
    Node to;
    std::uint16_t cost; // strictly positive; caller chooses abstract units
};

enum class FieldState { unconfigured, idle, planning, ready };
enum class StepStatus { invalid_budget, not_started, working, complete };
struct StepResult {
    StepStatus status;
    std::uint16_t settled; // actual nodes finalized by this step
};
enum class RouteStatus { not_ready, invalid_start, unreachable, arrived, move };
struct Route {
    RouteStatus status;
    Node next;
    std::uint32_t distance;
};

// One immutable graph snapshot and one goal at a time. Single-owner use.
// A reverse distance field serves every starting node without per-agent search.
// configure copies edges, invalidates the old result even on failure, rejects
// duplicate/self edges and accepts an empty edge list. O(E^2) setup worst case.
// begin invalidates old results (even on bad goal), without modifying graph.
// step settles <= budget nodes; each settlement scans <= N nodes and visits
// only the selected node's incoming edges. Query is O(1), ready fields only.
// No allocation, recursion, external callbacks, floating point or static state.
class RouteField {
public:
    bool configure(std::size_t nodes, const Edge* edges, std::size_t count) noexcept;
    bool begin(Node goal) noexcept;
    StepResult step(std::size_t budget) noexcept;
    Route query(Node start) const noexcept;
    FieldState state() const noexcept { return state_; }
private:
    static constexpr std::uint16_t no_edge = UINT16_MAX;
    static_assert(max_edges < no_edge && max_nodes < no_node);
    static_assert(max_nodes * std::uint32_t{UINT16_MAX} < no_distance);
    struct Incoming { Node from; std::uint16_t cost, next; };
    std::array<Incoming, max_edges> incoming_{};
    std::array<std::uint16_t, max_nodes> head_{};
    std::array<std::uint32_t, max_nodes> distance_{};
    std::array<Node, max_nodes> next_{};
    std::array<bool, max_nodes> settled_{};
    Node nodes_ = 0, goal_ = no_node;
    std::uint16_t pending_ = 0;
    FieldState state_ = FieldState::unconfigured;
};
}
