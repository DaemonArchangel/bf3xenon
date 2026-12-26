#pragma once
#include "bf3xenon/bot_policy.hpp"

namespace xenon::bot {
// Stateless original fixtures; independent of games, maps and platform APIs.
Observation synthetic_observation(std::uint32_t seed, std::uint32_t tick,
                                  std::uint32_t agent) noexcept;
}
