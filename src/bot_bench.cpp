#include "bf3xenon/bot_scheduler.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <vector>

using namespace xenon::bot;
namespace {
bool trial(std::size_t n, std::size_t budget) {
    constexpr unsigned warmup=500, trials=10000;
    Scheduler s;
    if (!s.reset(n)) return false;
    std::array<Observation,max_agents> o{};
    std::vector<std::uint64_t> ns;
    ns.reserve(trials);
    std::uint64_t updates=0;
    for (unsigned t=0;t<warmup+trials;++t) {
        for (std::size_t i=0;i<n;++i)
            o[i]=synthetic_observation(42,t,static_cast<std::uint32_t>(i));
        const auto start=std::chrono::steady_clock::now();
        const auto r=s.step(o.data(),n,budget);
        const auto end=std::chrono::steady_clock::now();
        if (!r.ok || r.decisions!=budget) return false;
        if(t>=warmup) {
            updates+=r.decisions;
            ns.push_back(static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count()));
        }
    }
    std::sort(ns.begin(),ns.end());
    auto quantile=[&](std::size_t p){return ns[(p*ns.size()+99)/100-1];};
    const auto worst_gap=(n+budget-1)/budget;
    std::cout << n << ',' << budget << ',' << trials << ',' << updates << ','
              << worst_gap << ',' << quantile(50) << ',' << quantile(95) << ','
              << quantile(99) << ',' << ns.back() << ',' << std::hex
              << s.fingerprint() << std::dec << "\n";
    return true;
}
}
int main() {
    std::cerr << "Synthetic scheduler only; host timing, not console measurements.\n"
              << "scheduler_bytes=" << sizeof(Scheduler)
              << " agent_state_bytes=" << sizeof(AgentState)
              << " observation_bytes=" << sizeof(Observation) << "\n";
    std::cout << "agents,decisions_per_tick,timed_ticks,total_decisions,max_refresh_ticks,"
              << "p50_ns,p95_ns,p99_ns,max_ns,final_fingerprint\n";
    for (const std::size_t n : {16u,32u,64u,128u}) {
        for (const std::size_t b : {4u,8u,16u})
            if(!trial(n,b)) return 1;
        if(n>16 && !trial(n,n)) return 1;
    }
}
