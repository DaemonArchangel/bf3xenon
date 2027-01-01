#pragma once
#include "bf3xenon/motion_bridge.hpp"

namespace xenon::motion_probe {
struct Counts {
    std::uint32_t sessions=0, frames=0, commands=0, moves=0, sparse_moves=0,
                  claims_rejected=0, arrivals=0, unavailable=0, terminal=0;
    // Separate BXC2 report; legacy BXM1 wire layout unchanged.
    std::uint32_t neutral_controls=0, aim_controls=0, action_controls=0,
                  engagement_holds=0, engagement_ticks=0, selected_targets=0, alternate_targets=0;
    std::uint64_t digest=UINT64_C(14695981039346656037);
    std::uint64_t engagement_digest=UINT64_C(14695981039346656037);
    std::uint64_t selection_digest=UINT64_C(14695981039346656037);
};
// Original synthetic point plant only. Static/caller-owned storage; no heap.
// No retail title interface or evidence of physical motion.
struct Workspace {
    using Roster=portable::Roster;
    using NavigationFrame=nav::NavigationFrame;
    using GoalPool=nav::GoalPool;
    using MotionBridge=nav::MotionBridge;
    using GoalTicket=nav::GoalTicket;
    using Node=nav::Node;
    using ActorGeneration=portable::ActorGeneration;
    Roster roster{};
    NavigationFrame frame{};
    GoalPool pool{};
    MotionBridge bridge{};
    GoalTicket cover{}, supply{}, objective{};
    std::array<Node,bot::max_agents> positions{};
    std::array<ActorGeneration,bot::max_agents> generations{};
    std::array<std::uint64_t,bot::max_agents> last_decision{};
    std::array<bot::Intent,bot::max_agents> intents{};
    std::array<bool,bot::max_agents> has{};
    std::array<bool,bot::max_agents> recently_commanded{};
    std::size_t budget=0;
    unsigned scenario=0;
    bool live=false;
    portable::MatchAdapter adapter{};
    Counts counts{};
    static bool begin(void*,std::size_t,portable::Roster&) noexcept;
    static bool observe(void*,std::uint64_t,portable::ObservationBatch&) noexcept;
    static bool deliver(void*,const portable::CommandBatch&,portable::DeliveryReceipt&) noexcept;
    static bool end(void*) noexcept;
};
inline constexpr std::size_t report_bytes=48, control_report_bytes=32;
// Explicit checks also run with NDEBUG. A failed run emits no golden report.
bool run(Workspace&) noexcept;
void encode(const Counts&,std::uint8_t (&out)[report_bytes]) noexcept;
void encode_controls(const Counts&,std::uint8_t (&out)[control_report_bytes]) noexcept;
}
