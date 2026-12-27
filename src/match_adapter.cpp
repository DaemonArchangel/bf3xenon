#include "bf3xenon/match_adapter.hpp"

namespace xenon::portable {
namespace {
bool valid_roster(const Roster& roster,std::size_t expected) noexcept {
    if(!roster.session || roster.count!=expected || expected>bot::max_agents) return false;
    for(std::size_t i=0;i<expected;++i) {
        if(!roster.ids[i]) return false;
        for(std::size_t j=0;j<i;++j) if(roster.ids[i]==roster.ids[j]) return false;
    }
    return true;
}
}
MatchStatus MatchAdapter::start(const MatchProvider& provider,MatchRequest request) noexcept {
    if(state_!=MatchState::idle) return MatchStatus::already_started;
    if(!request.agents || request.agents>bot::max_agents || !request.budget ||
       request.budget>request.agents || request.config.low_health_pct>100)
        return MatchStatus::bad_request;
    if(provider.version!=adapter_version ||
       (provider.capabilities&required_capabilities)!=required_capabilities ||
       !provider.begin || !provider.observe || !provider.deliver || !provider.end)
        return MatchStatus::unsupported;
    roster_=Roster{};
    if(!provider.begin(provider.context,request.agents,roster_)) return MatchStatus::begin_failed;
    // Successful begin acquires cleanup responsibility before validating the
    // response. Never call observe/deliver after a malformed roster.
    provider_=provider;delivered_ticks_=0;budget_=request.budget;
    if(!valid_roster(roster_,request.agents)) return fault(MatchStatus::bad_roster);
    if(!pipeline_.reset(request.agents,request.config)) return fault(MatchStatus::pipeline_failed);
    state_=MatchState::active;
    return MatchStatus::ok;
}
MatchStatus MatchAdapter::advance() noexcept {
    if(state_!=MatchState::active) return MatchStatus::not_active;
    const auto tick=pipeline_.scheduler().tick();
    const auto first=pipeline_.scheduler().cursor();
    if(tick!=delivered_ticks_ || tick==UINT64_MAX) return fault(MatchStatus::pipeline_failed);
    observations_=ObservationBatch{};
    // Fail closed if the provider fails to supply valid health observations.
    for(auto& o:observations_.values)o.health_pct=255;
    if(!provider_.observe(provider_.context,tick,observations_))
        return fault(MatchStatus::observation_failed);
    if(observations_.session!=roster_.session || observations_.tick!=tick ||
       observations_.count!=roster_.count) return fault(MatchStatus::bad_observation);
    for(std::size_t i=0;i<roster_.count;++i)
        if(observations_.ids[i]!=roster_.ids[i] || observations_.values[i].health_pct>100)
            return fault(MatchStatus::bad_observation);
    if(pipeline_.try_submit(tick,observations_.values.data(),roster_.count,budget_)!=SubmitStatus::queued)
        return fault(MatchStatus::pipeline_failed);
    const auto applied=pipeline_.try_apply();
    if(applied.status!=ApplyStatus::applied || applied.decisions!=budget_)
        return fault(MatchStatus::pipeline_failed);
    commands_=CommandBatch{};
    commands_.session=roster_.session;commands_.tick=tick;commands_.count=applied.decisions;
    // Emit precisely the agents scheduled on this tick, in scheduler order.
    auto index=first;
    for(std::size_t i=0;i<applied.decisions;++i) {
        const auto* agent=pipeline_.scheduler().state(index);
        if(!agent || !agent->has_decision || agent->last_tick!=tick+1)
            return fault(MatchStatus::pipeline_failed);
        commands_.commands[i]={roster_.ids[index],agent->intent};
        if(++index==roster_.count) index=0;
    }
    if(!provider_.deliver(provider_.context,commands_)) return fault(MatchStatus::delivery_failed);
    ++delivered_ticks_;
    return MatchStatus::ok;
}
MatchStatus MatchAdapter::stop() noexcept {
    if(state_==MatchState::idle) return MatchStatus::ok;
    if(!provider_.end(provider_.context)) return fault(MatchStatus::cleanup_failed);
    provider_=MatchProvider{};
    roster_=Roster{};
    state_=MatchState::idle;
    return MatchStatus::ok;
}
}
