#pragma once
#include "bf3xenon/arch_probe.hpp"
#include "bf3xenon/workload_probe.hpp"
#include "bf3xenon/route_follow.hpp"
#include "bf3xenon/motion_probe.hpp"

namespace xenon::standalone {
// Original standalone probe, independent of any game or console loader.
// The caller owns and constructs this workspace; no heap allocation.
struct Workspace {
    alignas(portable::WorkloadWorkspace)
        std::array<std::uint8_t, sizeof(portable::WorkloadWorkspace) + 1> raw{};
    nav::WaypointPlan plan{};
    nav::RouteFollower follower{};
    motion_probe::Workspace motion{};
};
using WriteLine = bool (*)(void*, const char*, std::size_t) noexcept;
enum class Status : std::uint8_t {
    ok = 0, invalid_sink = 1, output_failed = 2,
    architecture_failed = 3, workload_failed = 4, navigation_failed = 5, motion_failed = 6
};
// BXH4: bounded ASCII records, newline terminated, one complete line per
// callback. A false sink result aborts with no retries. A successful report
// contains the raw BXA1/BXP1 bytes, compact BXN1, BXM1 and BXC2 counts/digests, and a terminal code.
// A sink receipt is not proof that text was physically displayed/captured.
Status run(Workspace& workspace, WriteLine sink, void* context) noexcept;
}
