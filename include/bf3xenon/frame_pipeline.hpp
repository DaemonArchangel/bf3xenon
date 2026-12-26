#pragma once
#include "bf3xenon/snapshot.hpp"
#include "bf3xenon/spsc_queue.hpp"

namespace xenon::portable {
// Independent in-process envelope around the canonical synthetic wire bytes.
// These fields are not a serialized game ABI. Bounds are uint16_t-safe.
struct ObservationFrame {
    std::uint16_t byte_count=0;
    std::uint16_t decision_budget=0;
    std::array<std::uint8_t,snapshot_max_bytes> bytes{};
};
static_assert(snapshot_max_bytes <= UINT16_MAX && bot::max_agents <= UINT16_MAX,
              "frame fields too narrow");
inline constexpr std::size_t pipeline_capacity=8;
enum class SubmitStatus { queued, full, invalid };
enum class ApplyStatus { empty, applied, malformed, wrong_count, wrong_tick, step_rejected };
struct ApplyResult {
    ApplyStatus status=ApplyStatus::empty;
    std::size_t decisions=0;
};

// Allocation-free, original SPSC pipeline. One producer submits; one consumer
// applies. Scheduler state is consumer-owned; inspect it only on that thread
// or after workers stop. Reset requires both sides stopped and discards frames.
class FramePipeline {
public:
    bool reset(std::size_t count, bot::Config config={},
               std::uint32_t initial_ticket=0) noexcept;
    SubmitStatus try_submit(std::uint64_t tick, const bot::Observation* observations,
                            std::size_t count, std::size_t budget) noexcept;
    // Accept bounded envelope; deeper validation occurs on the consumer.
    SubmitStatus try_submit_frame(const ObservationFrame& frame) noexcept;
    // Dequeue exactly one frame. Rejections do not advance the scheduler.
    // Expected wire tick is scheduler.tick() (starts at zero after reset).
    ApplyResult try_apply() noexcept;
    const bot::Scheduler& scheduler() const noexcept { return scheduler_; }
private:
    SpscQueue<ObservationFrame,pipeline_capacity> queue_{};
    bot::Scheduler scheduler_{};
};
}
