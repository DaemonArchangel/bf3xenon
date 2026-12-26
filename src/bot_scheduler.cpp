#include "bf3xenon/bot_scheduler.hpp"
#include <limits>

namespace xenon::bot {
bool Scheduler::reset(std::size_t count, Config config) noexcept {
    if (count > max_agents || config.low_health_pct > 100) return false;
    count_ = count;
    cursor_ = 0;
    tick_ = 0;
    config_ = config;
    states_.fill(AgentState{});
    return true;
}

StepResult Scheduler::step(const Observation* observations, std::size_t count,
                           std::size_t max_decisions) noexcept {
    if (count != count_ || (count && !observations) ||
        tick_ == std::numeric_limits<std::uint64_t>::max()) return {};
    const auto work = max_decisions < count ? max_decisions : count;
    // Validate the scheduled subset before mutating any state.
    auto index = cursor_;
    for (std::size_t i = 0; i < work; ++i) {
        if (observations[index].health_pct > 100) return {};
        if (++index == count_) index = 0;
    }
    ++tick_;
    for (std::size_t i = 0; i < work; ++i) {
        auto& state = states_[cursor_];
        state.intent = decide(observations[cursor_], config_);
        state.has_decision = true;
        ++state.decision_count; // bounded by tick_
        state.last_tick = tick_;
        if (++cursor_ == count_) cursor_ = 0;
    }
    return {true,work};
}

std::uint64_t Scheduler::fingerprint() const noexcept {
    std::uint64_t h = UINT64_C(14695981039346656037);
    auto add = [&h](std::uint64_t value) {
        for (unsigned j=0; j<8; ++j) {
            h ^= value & 255;
            h *= UINT64_C(1099511628211);
            value >>= 8;
        }
    };
    add(count_); add(cursor_); add(tick_); add(config_.low_health_pct);
    for (std::size_t i=0; i<count_; ++i) {
        const auto& s = states_[i];
        add(static_cast<std::uint8_t>(s.intent)); add(s.has_decision);
        add(s.decision_count); add(s.last_tick);
    }
    return h;
}
}
