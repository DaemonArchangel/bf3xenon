#pragma once
#include <cstdint>

namespace xenon::bot {
// Original, game-independent observations. Values are supplied by a test harness,
// not read from retail title memory. No coordinates or title ABI assumptions.
struct Observation {
    std::uint8_t health_pct = 100;
    std::uint16_t ammo = 0;
    bool opponent_visible = false;
    bool cover_available = false;
    bool supply_available = false;
    bool objective_available = false;
};
enum class Intent : std::uint8_t {
    hold, move_to_cover, resupply, engage, advance_objective, disengage
};
struct Config {
    std::uint8_t low_health_pct = 30;
};
// Deterministic, allocation-free reference policy; no title-specific integration.
Intent decide(const Observation& o, Config config = {}) noexcept;
}
