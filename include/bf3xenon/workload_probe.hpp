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

// Link-only entry for callers with raw, separate storage. Use the size and
// alignment reported by this exact compiler; caller provides a valid ABI
// stack and writable spans. It never assumes a platform startup protocol.
extern "C" std::size_t bx_workload_workspace_size() noexcept;
extern "C" std::size_t bx_workload_workspace_alignment() noexcept;
extern "C" WorkloadStatus bx_workload_entry(void* storage,std::size_t storage_size,
                            std::uint8_t* output,std::size_t capacity) noexcept;
}
