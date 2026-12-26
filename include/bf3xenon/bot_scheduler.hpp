#pragma once
#include "bf3xenon/bot_policy.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace xenon::bot {
// Fixed-capacity independent workload. This is NOT a retail player limit.
inline constexpr std::size_t max_agents = 128;

struct AgentState {
    Intent intent = Intent::hold;
    bool has_decision = false;
    std::uint64_t decision_count = 0;
    std::uint64_t last_tick = 0;
};

struct StepResult {
    bool ok = false;
    std::size_t decisions = 0;
};

// Allocation-free, deterministic round-robin scheduler with a hard work-count
// budget. Input is a caller-owned observation snapshot, never title memory.
class Scheduler {
public:
    bool reset(std::size_t count, Config config = {}) noexcept;
    StepResult step(const Observation* observations, std::size_t count,
                    std::size_t max_decisions) noexcept;
    std::size_t size() const noexcept { return count_; }
    std::size_t cursor() const noexcept { return cursor_; }
    std::uint64_t tick() const noexcept { return tick_; }
    const AgentState* state(std::size_t index) const noexcept {
        return index < count_ ? &states_[index] : nullptr;
    }
    // Stable digest of logical fields only; no struct padding, endian, or clock.
    std::uint64_t fingerprint() const noexcept;
private:
    std::array<AgentState, max_agents> states_{};
    std::size_t count_ = 0, cursor_ = 0;
    std::uint64_t tick_ = 0;
    Config config_{};
};
}
