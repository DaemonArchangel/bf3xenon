#include "bf3xenon/bot_policy.hpp"

namespace xenon::bot {
Intent decide(const Observation& o, Config config) noexcept {
    if (o.health_pct == 0) return Intent::hold;
    // Resolve survival and resource constraints before optional action.
    if (o.health_pct <= config.low_health_pct) {
        if (o.cover_available) return Intent::move_to_cover;
        if (o.opponent_visible) return Intent::disengage;
    }
    if (o.ammo == 0) {
        if (o.supply_available) return Intent::resupply;
        return o.opponent_visible ? Intent::disengage : Intent::hold;
    }
    if (o.opponent_visible) return Intent::engage;
    if (o.objective_available) return Intent::advance_objective;
    return Intent::hold;
}
}
