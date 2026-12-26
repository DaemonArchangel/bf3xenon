#pragma once
#include "bf3xenon/bot_scheduler.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace xenon::portable {
// Independently defined wire format for synthetic observations. Not a game ABI.
inline constexpr std::size_t snapshot_header_bytes=16;
inline constexpr std::size_t snapshot_record_bytes=4;
inline constexpr std::size_t snapshot_max_bytes=
    snapshot_header_bytes+snapshot_record_bytes*bot::max_agents;

struct Snapshot {
    std::uint64_t tick=0;
    std::size_t count=0;
    std::array<bot::Observation,bot::max_agents> observations{};
};

// Return encoded byte count, or zero on invalid input; no output mutation on
// validation failure. Buffers must not overlap the source observation array.
std::size_t encode_snapshot(std::uint64_t tick,
                            const bot::Observation* observations,
                            std::size_t count, std::uint8_t* output,
                            std::size_t capacity) noexcept;
// Exact record length is required. Leave destination untouched on failure.
bool decode_snapshot(const std::uint8_t* input, std::size_t size,
                     Snapshot& destination) noexcept;
}
