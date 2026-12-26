#include "bf3xenon/frame_pipeline.hpp"

namespace xenon::portable {
bool FramePipeline::reset(std::size_t count,bot::Config config,
                          std::uint32_t initial_ticket) noexcept {
    if (!scheduler_.reset(count,config)) return false;
    queue_.reset_empty(initial_ticket);
    return true;
}
SubmitStatus FramePipeline::try_submit(std::uint64_t tick,const bot::Observation* observations,
                                      std::size_t count,std::size_t budget) noexcept {
    if(budget>bot::max_agents) return SubmitStatus::invalid;
    ObservationFrame frame{};
    const auto count_bytes=encode_snapshot(tick,observations,count,frame.bytes.data(),frame.bytes.size());
    if(!count_bytes) return SubmitStatus::invalid;
    frame.byte_count=static_cast<std::uint16_t>(count_bytes);
    frame.decision_budget=static_cast<std::uint16_t>(budget);
    return try_submit_frame(frame);
}
SubmitStatus FramePipeline::try_submit_frame(const ObservationFrame& frame) noexcept {
    if(frame.byte_count<snapshot_header_bytes || frame.byte_count>snapshot_max_bytes ||
       frame.decision_budget>bot::max_agents) return SubmitStatus::invalid;
    return queue_.try_push(frame)?SubmitStatus::queued:SubmitStatus::full;
}
ApplyResult FramePipeline::try_apply() noexcept {
    ObservationFrame frame{};
    if(!queue_.try_pop(frame)) return {ApplyStatus::empty,0};
    Snapshot snapshot{};
    // Bounds are checked at ingress; repeat on the consumer for defensive clarity.
    if(frame.byte_count<snapshot_header_bytes || frame.byte_count>frame.bytes.size() ||
       frame.decision_budget>bot::max_agents ||
       !decode_snapshot(frame.bytes.data(),frame.byte_count,snapshot))
        return {ApplyStatus::malformed,0};
    if(snapshot.count!=scheduler_.size()) return {ApplyStatus::wrong_count,0};
    if(snapshot.tick!=scheduler_.tick()) return {ApplyStatus::wrong_tick,0};
    const auto step=scheduler_.step(snapshot.observations.data(),snapshot.count,frame.decision_budget);
    if(!step.ok) return {ApplyStatus::step_rejected,0};
    return {ApplyStatus::applied,step.decisions};
}
}
