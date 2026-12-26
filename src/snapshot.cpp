#include "bf3xenon/snapshot.hpp"

namespace xenon::portable {
namespace {
constexpr std::uint8_t magic[]={ 'B','X','O','1' };
constexpr std::uint8_t version=1;
}
std::size_t encode_snapshot(std::uint64_t tick,
                            const bot::Observation* observations,
                            std::size_t count, std::uint8_t* output,
                            std::size_t capacity) noexcept {
    if (count>bot::max_agents || (count && !observations) || !output) return 0;
    const auto size=snapshot_header_bytes+snapshot_record_bytes*count;
    if(capacity<size) return 0;
    for(std::size_t i=0;i<count;++i)
        if(observations[i].health_pct>100) return 0;
    for(std::size_t i=0;i<4;++i) output[i]=magic[i];
    output[4]=version;
    output[5]=0; // reserved flags
    output[6]=static_cast<std::uint8_t>(count>>8);
    output[7]=static_cast<std::uint8_t>(count);
    for(unsigned i=0;i<8;++i)
        output[8+i]=static_cast<std::uint8_t>(tick>>(56-8*i));
    for(std::size_t i=0;i<count;++i) {
        const auto& o=observations[i];
        auto* p=output+snapshot_header_bytes+i*snapshot_record_bytes;
        p[0]=o.health_pct;
        p[1]=static_cast<std::uint8_t>(
            (o.opponent_visible?1u:0u)|(o.cover_available?2u:0u)|
            (o.supply_available?4u:0u)|(o.objective_available?8u:0u));
        p[2]=static_cast<std::uint8_t>(o.ammo>>8);
        p[3]=static_cast<std::uint8_t>(o.ammo);
    }
    return size;
}

bool decode_snapshot(const std::uint8_t* input,std::size_t size,
                     Snapshot& destination) noexcept {
    if(!input || size<snapshot_header_bytes) return false;
    for(std::size_t i=0;i<4;++i) if(input[i]!=magic[i]) return false;
    if(input[4]!=version || input[5]!=0) return false;
    const auto count=(std::size_t(input[6])<<8)|input[7];
    if(count>bot::max_agents ||
       size!=snapshot_header_bytes+snapshot_record_bytes*count) return false;
    for(std::size_t i=0;i<count;++i) {
        const auto* p=input+snapshot_header_bytes+i*snapshot_record_bytes;
        if(p[0]>100 || (p[1]&0xf0u)) return false;
    }
    Snapshot candidate{};
    candidate.count=count;
    for(unsigned i=0;i<8;++i) candidate.tick=(candidate.tick<<8)|input[8+i];
    for(std::size_t i=0;i<count;++i) {
        const auto* p=input+snapshot_header_bytes+i*snapshot_record_bytes;
        auto& o=candidate.observations[i];
        o.health_pct=p[0]; o.ammo=static_cast<std::uint16_t>(
            (std::uint16_t(p[2])<<8)|p[3]);
        o.opponent_visible=bool(p[1]&1);
        o.cover_available=bool(p[1]&2);
        o.supply_available=bool(p[1]&4);
        o.objective_available=bool(p[1]&8);
    }
    destination=candidate;
    return true;
}
}
