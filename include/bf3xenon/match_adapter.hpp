#pragma once
#include "bf3xenon/frame_pipeline.hpp"

namespace xenon::portable {
// Original provider contract, NOT Frostbite/Xbox ABI or network protocol.
// A provider must implement these capabilities in a permission-compatible,
// genuinely offline local environment. Merely declaring bits is not proof.
inline constexpr std::uint32_t adapter_version=1;
enum Capability : std::uint32_t {
    local_authority=1u<<0, match_lifecycle=1u<<1, agent_lifecycle=1u<<2,
    observations=1u<<3, command_delivery=1u<<4
};
inline constexpr std::uint32_t required_capabilities=
    local_authority|match_lifecycle|agent_lifecycle|observations|command_delivery;

using AgentId=std::uint32_t;
struct Roster {
    std::uint64_t session=0;
    std::size_t count=0;
    std::array<AgentId,bot::max_agents> ids{};
};
struct ObservationBatch {
    std::uint64_t session=0,tick=0;
    std::size_t count=0;
    std::array<AgentId,bot::max_agents> ids{};
    std::array<bot::Observation,bot::max_agents> values{};
};
struct Command {
    AgentId id=0;
    bot::Intent intent=bot::Intent::hold;
};
struct CommandBatch {
    std::uint64_t session=0,tick=0;
    std::size_t count=0;
    std::array<Command,bot::max_agents> commands{};
};

// One context per session; all calls synchronous; no reentry or retained
// references. Context outlives adapter session. begin(false) acquires nothing;
// begin(true) requires end even if roster invalid. deliver(false) means the
// result is uncertain: adapter faults and never retries automatically.
// end(false) leaves cleanup pending; a later stop may retry cleanup.
struct MatchProvider {
    std::uint32_t version=0,capabilities=0;
    void* context=nullptr;
    bool (*begin)(void*,std::size_t,Roster&) noexcept=nullptr;
    bool (*observe)(void*,std::uint64_t,ObservationBatch&) noexcept=nullptr;
    bool (*deliver)(void*,const CommandBatch&) noexcept=nullptr;
    bool (*end)(void*) noexcept=nullptr;
};
struct MatchRequest {
    std::size_t agents=0,budget=0;
    bot::Config config{};
};
enum class MatchState { idle, active, faulted };
enum class MatchStatus {
    ok, bad_request, unsupported, already_started, not_active,
    begin_failed, bad_roster, observation_failed, bad_observation,
    pipeline_failed, delivery_failed, cleanup_failed
};

// Single owner, stopped-world start/stop. Ticks are never silently skipped:
// any observation, pipeline or delivery fault requires explicit cleanup.
// No game API, game memory, loading, network or server implementation.
class MatchAdapter {
public:
    MatchStatus start(const MatchProvider& provider,MatchRequest request) noexcept;
    MatchStatus advance() noexcept;
    MatchStatus stop() noexcept;
    MatchState state() const noexcept { return state_; }
    std::uint64_t delivered_ticks() const noexcept { return delivered_ticks_; }
    const bot::Scheduler& scheduler() const noexcept { return pipeline_.scheduler(); }
private:
    MatchStatus fault(MatchStatus why) noexcept {
        state_=MatchState::faulted;return why;
    }
    MatchProvider provider_{};
    Roster roster_{};
    ObservationBatch observations_{};
    CommandBatch commands_{};
    FramePipeline pipeline_{};
    MatchState state_=MatchState::idle;
    std::size_t budget_=0;
    std::uint64_t delivered_ticks_=0;
};
}
