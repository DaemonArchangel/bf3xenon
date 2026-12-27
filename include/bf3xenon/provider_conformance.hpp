#pragma once
#include "bf3xenon/match_adapter.hpp"

namespace xenon::portable {
// Original diagnostic interface. The caller must supply a readback source
// independent of the provider's receipt (not an echo of requested commands).
// Neither this interface nor a passing report proves native title authority.
enum class WitnessState { unspecified, idle, active };
struct SessionEvidence {
    WitnessState state=WitnessState::unspecified;
    Roster roster{};
};
struct ProviderWitness {
    void* context=nullptr;
    bool (*session)(void*,SessionEvidence&) noexcept=nullptr;
    bool (*events)(void*,std::uint64_t,std::uint64_t,CommandBatch&) noexcept=nullptr;
};

inline constexpr std::size_t max_conformance_ticks=4096;
enum class ConformanceStatus {
    not_run, bad_request, preflight_unavailable, preflight_busy,
    adapter_failed, session_unavailable, session_mismatch,
    events_unavailable, events_mismatch, passed
};
enum class CleanupStatus {
    not_required, verified, provider_failed, witness_unavailable, witness_mismatch
};
struct ConformanceReport {
    ConformanceStatus status=ConformanceStatus::not_run;
    MatchStatus adapter_status=MatchStatus::ok;
    CleanupStatus cleanup=CleanupStatus::not_required;
    std::uint64_t requested_ticks=0,verified_ticks=0,verified_commands=0;
    bool passed() const noexcept {
        return status==ConformanceStatus::passed && cleanup==CleanupStatus::verified;
    }
};

// Bounded, single-owner test harness. It starts a dedicated local session,
// runs the real adapter, checks session and event readback and ends it.
// No auto-retry after uncertain delivery or cleanup. If cleanup is unresolved,
// run() refuses a second session until explicit retry_cleanup() succeeds.
// Callbacks must complete synchronously and context lifetimes must extend
// through cleanup. This does not launch a game, load a plugin or use a network.
class ProviderConformance {
public:
    bool run(const MatchProvider&,const ProviderWitness&,MatchRequest,std::size_t ticks) noexcept;
    bool retry_cleanup() noexcept;
    const ConformanceReport& report() const noexcept {return report_;}
private:
    static bool begin(void*,std::size_t,Roster&) noexcept;
    static bool observe(void*,std::uint64_t,ObservationBatch&) noexcept;
    static bool deliver(void*,const CommandBatch&,DeliveryReceipt&) noexcept;
    static bool end(void*) noexcept;
    bool read_session() noexcept;
    bool idle_evidence() const noexcept;
    void cleanup() noexcept;
    MatchAdapter adapter_{};
    MatchProvider provider_{};
    ProviderWitness witness_{};
    Roster roster_{};
    SessionEvidence session_{};
    CommandBatch events_{};
    ConformanceReport report_{};
    bool begin_attempted_=false;
};
}
