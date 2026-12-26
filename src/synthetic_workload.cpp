#include "bf3xenon/synthetic_workload.hpp"

namespace xenon::bot {
Observation synthetic_observation(std::uint32_t seed, std::uint32_t tick,
                                  std::uint32_t agent) noexcept {
    // Deliberately use defined unsigned wraparound, without a library RNG.
    auto x = seed ^ (tick * UINT32_C(0x9e3779b9)) ^ (agent * UINT32_C(0x85ebca6b));
    x ^= x >> 16; x *= UINT32_C(0x7feb352d);
    x ^= x >> 15; x *= UINT32_C(0x846ca68b); x ^= x >> 16;
    return {static_cast<std::uint8_t>(x % 101),
            static_cast<std::uint16_t>((x >> 8) % 12),
            bool(x & (1u<<20)), bool(x & (1u<<21)),
            bool(x & (1u<<22)), bool(x & (1u<<23))};
}
}
