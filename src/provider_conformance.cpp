#include "bf3xenon/provider_conformance.hpp"

namespace xenon::portable {
namespace {
bool same_roster(const Roster& expected,const Roster& actual) noexcept {
    if(expected.session!=actual.session || expected.count!=actual.count ||
       expected.count>bot::max_agents)return false;
    // The adapter has already checked uniqueness of the expected roster.
    for(std::size_t i=0;i<expected.count;++i) {
        std::size_t matches=0;
        for(std::size_t j=0;j<actual.count;++j)if(expected.ids[i]==actual.ids[j])++matches;
        if(matches!=1)return false;
    }
    return true;
}
bool same_events(const CommandBatch& expected,const CommandBatch& actual) noexcept {
    if(expected.session!=actual.session || expected.tick!=actual.tick ||
       expected.count!=actual.count || expected.count>bot::max_agents)return false;
    // Expected IDs are unique. Equal counts plus one exact match for every
    // expected command exclude omissions, duplicate and extra events.
    for(std::size_t i=0;i<expected.count;++i) {
        const auto& e=expected.commands[i];
        std::size_t matches=0;
        for(std::size_t j=0;j<actual.count;++j) {
            const auto& a=actual.commands[j];
            if(e.id==a.id && e.generation==a.generation && e.intent==a.intent)++matches;
        }
        if(matches!=1)return false;
    }
    return true;
}
}
bool ProviderConformance::begin(void* context,std::size_t n,Roster& roster) noexcept {
    auto& self=*static_cast<ProviderConformance*>(context);
    self.begin_attempted_=true;
    const bool acquired=self.provider_.begin(self.provider_.context,n,roster);
    if(acquired)self.roster_=roster;
    return acquired;
}
bool ProviderConformance::observe(void* context,std::uint64_t tick,ObservationBatch& batch) noexcept {
    auto& self=*static_cast<ProviderConformance*>(context);
    return self.provider_.observe(self.provider_.context,tick,batch);
}
bool ProviderConformance::deliver(void* context,const CommandBatch& commands,DeliveryReceipt& receipt) noexcept {
    auto& self=*static_cast<ProviderConformance*>(context);
    if(!self.provider_.deliver(self.provider_.context,commands,receipt))return false;
    // The adapter itself handles malformed receipts. Do not solicit a
    // witness as a substitute for confirmed receipt identity/completeness.
    if(receipt.session!=commands.session || receipt.tick!=commands.tick ||
       receipt.accepted!=commands.count)return true;
    auto& actual=self.events_;
    actual.session=0;actual.tick=UINT64_MAX;actual.count=bot::max_agents+1;
    for(auto& command:actual.commands)command=Command{};
    if(!self.witness_.events(self.witness_.context,commands.session,commands.tick,actual)) {
        self.report_.status=ConformanceStatus::events_unavailable;return false;
    }
    if(!same_events(commands,actual)) {
        self.report_.status=ConformanceStatus::events_mismatch;return false;
    }
    self.report_.verified_commands+=commands.count;
    return true;
}
bool ProviderConformance::end(void* context) noexcept {
    auto& self=*static_cast<ProviderConformance*>(context);
    return self.provider_.end(self.provider_.context);
}
bool ProviderConformance::read_session() noexcept {
    session_.state=WitnessState::unspecified;
    session_.roster.session=0;session_.roster.count=bot::max_agents+1;
    session_.roster.ids.fill(0);
    return witness_.session(witness_.context,session_);
}
bool ProviderConformance::idle_evidence() const noexcept {
    return session_.state==WitnessState::idle && session_.roster.session==0 && session_.roster.count==0;
}
void ProviderConformance::cleanup() noexcept {
    if(adapter_.state()!=MatchState::idle && adapter_.stop()!=MatchStatus::ok) {
        report_.cleanup=CleanupStatus::provider_failed;return;
    }
    if(!read_session())report_.cleanup=CleanupStatus::witness_unavailable;
    else if(!idle_evidence())report_.cleanup=CleanupStatus::witness_mismatch;
    else report_.cleanup=CleanupStatus::verified;
}
bool ProviderConformance::retry_cleanup() noexcept {
    if(report_.cleanup!=CleanupStatus::provider_failed &&
       report_.cleanup!=CleanupStatus::witness_unavailable &&
       report_.cleanup!=CleanupStatus::witness_mismatch)return false;
    // If the adapter has already released ownership, only retry readback.
    // A provider's successful end must not be called a second time.
    cleanup();
    return report_.cleanup==CleanupStatus::verified;
}
bool ProviderConformance::run(const MatchProvider& provider,const ProviderWitness& witness,
                              MatchRequest request,std::size_t ticks) noexcept {
    if(adapter_.state()!=MatchState::idle ||
       (report_.cleanup!=CleanupStatus::not_required && report_.cleanup!=CleanupStatus::verified))
        return false; // preserve the original failure and unresolved ownership
    report_=ConformanceReport{};
    report_.requested_ticks=ticks;
    if(!ticks || ticks>max_conformance_ticks || !request.agents || request.agents>bot::max_agents ||
       !request.budget || request.budget>request.agents || request.config.low_health_pct>100 ||
       !witness.session || !witness.events || !provider.begin || !provider.observe ||
       !provider.deliver || !provider.end) {
        report_.status=ConformanceStatus::bad_request;return false;
    }
    provider_=provider;witness_=witness;begin_attempted_=false;
    if(!read_session()) {
        report_.status=ConformanceStatus::preflight_unavailable;return false;
    }
    if(!idle_evidence()) {
        report_.status=ConformanceStatus::preflight_busy;return false;
    }
    const MatchProvider wrapped{provider.version,provider.capabilities,this,begin,observe,deliver,end};
    report_.adapter_status=adapter_.start(wrapped,request);
    if(report_.adapter_status!=MatchStatus::ok)report_.status=ConformanceStatus::adapter_failed;
    else if(!read_session())report_.status=ConformanceStatus::session_unavailable;
    else if(session_.state!=WitnessState::active || !same_roster(roster_,session_.roster))
        report_.status=ConformanceStatus::session_mismatch;
    else {
        for(std::size_t i=0;i<ticks;++i) {
            report_.adapter_status=adapter_.advance();
            if(report_.adapter_status!=MatchStatus::ok) {
                if(report_.status==ConformanceStatus::not_run)report_.status=ConformanceStatus::adapter_failed;
                break;
            }
            ++report_.verified_ticks;
        }
        if(report_.verified_ticks==ticks)report_.status=ConformanceStatus::passed;
    }
    // A false begin claims that nothing was acquired; verify this too,
    // without invoking end on a session the adapter never owned.
    if(begin_attempted_)cleanup();
    return report_.passed();
}
}
