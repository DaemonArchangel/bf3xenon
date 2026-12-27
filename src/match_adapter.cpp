#include "bf3xenon/match_adapter.hpp"

namespace xenon::portable {
namespace {
using RosterOrder=std::array<std::uint8_t,bot::max_agents>;
// Sort only once at begin, leaving the original scheduler/command order intact.
bool index_roster(const Roster& roster,std::size_t expected,RosterOrder& order) noexcept {
    if(!roster.session || roster.count!=expected || expected>bot::max_agents) return false;
    for(std::size_t i=0;i<expected;++i) {
        if(!roster.ids[i]) return false;
        std::size_t at=i;
        while(at && roster.ids[order[at-1]]>roster.ids[i]) {
            order[at]=order[at-1];--at;
        }
        if(at && roster.ids[order[at-1]]==roster.ids[i]) return false;
        order[at]=static_cast<std::uint8_t>(i);
    }
    return true;
}
std::size_t find_slot(const Roster& roster,const RosterOrder& order,AgentId id) noexcept {
    std::size_t lo=0,hi=roster.count;
    while(lo<hi) {
        const auto mid=lo+(hi-lo)/2;
        if(roster.ids[order[mid]]<id)lo=mid+1;
        else hi=mid;
    }
    if(lo==roster.count || roster.ids[order[lo]]!=id)return roster.count;
    return order[lo];
}
// Validate all identities and values before rearranging or advancing the
// scheduler. In-place permutation moves each item at most once into its slot.
bool normalize(ObservationBatch& batch,const Roster& roster,const RosterOrder& order) noexcept {
    RosterOrder slots{};
    std::array<bool,bot::max_agents> seen{};
    for(std::size_t i=0;i<roster.count;++i) {
        const auto slot=find_slot(roster,order,batch.ids[i]);
        const auto generation=batch.generations[i];
        if(slot==roster.count || seen[slot] || generation==actor_generation_missing ||
           (generation!=actor_unavailable && batch.values[i].health_pct>100))return false;
        seen[slot]=true;slots[i]=static_cast<std::uint8_t>(slot);
    }
    for(std::size_t i=0;i<roster.count;++i) while(slots[i]!=i) {
        const auto j=slots[i];
        const auto id=batch.ids[i];const auto value=batch.values[i];
        const auto generation=batch.generations[i];
        batch.ids[i]=batch.ids[j];batch.values[i]=batch.values[j];
        batch.generations[i]=batch.generations[j];
        batch.ids[j]=id;batch.values[j]=value;batch.generations[j]=generation;
        slots[i]=slots[j];slots[j]=j;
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
    if(!index_roster(roster_,request.agents,roster_order_)) return fault(MatchStatus::bad_roster);
    if(!pipeline_.reset(request.agents,request.config)) return fault(MatchStatus::pipeline_failed);
    last_generation_.fill(actor_unavailable);
    was_available_.fill(false);
    state_=MatchState::active;
    return MatchStatus::ok;
}
MatchStatus MatchAdapter::advance() noexcept {
    if(state_!=MatchState::active) return MatchStatus::not_active;
    const auto tick=pipeline_.scheduler().tick();
    const auto first=pipeline_.scheduler().cursor();
    if(tick!=delivered_ticks_ || tick==UINT64_MAX) return fault(MatchStatus::pipeline_failed);
    // Reset every field, including tick zero, without a large stack temporary.
    observations_.session=0;observations_.tick=UINT64_MAX;observations_.count=0;
    for(std::size_t i=0;i<bot::max_agents;++i) {
        observations_.ids[i]=0;observations_.values[i]=bot::Observation{};
        observations_.values[i].health_pct=255;
        observations_.generations[i]=actor_generation_missing;
    }
    if(!provider_.observe(provider_.context,tick,observations_))
        return fault(MatchStatus::observation_failed);
    if(observations_.session!=roster_.session || observations_.tick!=tick ||
       observations_.count!=roster_.count) return fault(MatchStatus::bad_observation);
    if(!normalize(observations_,roster_,roster_order_))
        return fault(MatchStatus::bad_observation);
    // Validate the entire lifecycle transition before mutating scheduler or
    // committed generation history. An unavailable slot remains a scheduler
    // slot, consuming its ordinary turn and contributing a canonical hold.
    for(std::size_t i=0;i<roster_.count;++i) {
        const auto generation=observations_.generations[i];
        if(generation==actor_unavailable) {
            observations_.values[i]=bot::Observation{};
            observations_.values[i].health_pct=0;
        } else if(generation<last_generation_[i] ||
                  (!was_available_[i] && generation==last_generation_[i])) {
            return fault(MatchStatus::bad_lifecycle);
        }
    }
    if(pipeline_.try_submit(tick,observations_.values.data(),roster_.count,budget_)!=SubmitStatus::queued)
        return fault(MatchStatus::pipeline_failed);
    const auto applied=pipeline_.try_apply();
    if(applied.status!=ApplyStatus::applied || applied.decisions!=budget_)
        return fault(MatchStatus::pipeline_failed);
    commands_.session=roster_.session;commands_.tick=tick;commands_.count=0;
    for(auto& command:commands_.commands)command=Command{};
    // Emit only available agents scheduled on this tick, in scheduler order.
    // The scheduler budget counts slot decisions, not external commands.
    auto index=first;
    for(std::size_t i=0;i<applied.decisions;++i) {
        const auto* agent=pipeline_.scheduler().state(index);
        if(!agent || !agent->has_decision || agent->last_tick!=tick+1)
            return fault(MatchStatus::pipeline_failed);
        const auto generation=observations_.generations[index];
        if(generation!=actor_unavailable)
            commands_.commands[commands_.count++]={roster_.ids[index],generation,agent->intent};
        if(++index==roster_.count) index=0;
    }
    DeliveryReceipt receipt{};
    if(!provider_.deliver(provider_.context,commands_,receipt))return fault(MatchStatus::delivery_failed);
    if(receipt.session!=commands_.session || receipt.tick!=tick || receipt.accepted!=commands_.count)
        return fault(MatchStatus::bad_receipt);
    // Commit lifecycle history only for acknowledged ticks.
    for(std::size_t i=0;i<roster_.count;++i) {
        const auto generation=observations_.generations[i];
        was_available_[i]=generation!=actor_unavailable;
        if(was_available_[i])last_generation_[i]=generation;
    }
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
