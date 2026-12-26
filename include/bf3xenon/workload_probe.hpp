#pragma once
#include "bf3xenon/diagnostic.hpp"
#include "bf3xenon/synthetic_workload.hpp"

namespace xenon::portable {
// Original independent test workspace. Construct with the compiler's own
// C++ ABI before calling; this is not a game interface or a persistent layout.
struct WorkloadWorkspace {
    FramePipeline pipeline{};
    std::array<bot::Observation,bot::max_agents> observations{};
};
inline constexpr std::size_t workload_report_bytes=64;
enum class WorkloadStatus : unsigned { ok=0, invalid=1, failed=2 };

// Workspace must be constructed and exclusively owned for this call.
// Output must be a separate writable buffer; on failure it remains unchanged.
// BXP1 reports canonical counts/hashes plus compiler-specific object sizes.
// No OS services, wall clock, retail memory or platform startup assumptions.
extern "C" WorkloadStatus bx_workload_probe(WorkloadWorkspace* workspace,
                             std::uint8_t* output,std::size_t capacity) noexcept;
}
