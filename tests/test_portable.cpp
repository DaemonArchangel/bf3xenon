#include "bf3xenon/snapshot.hpp"
#include "bf3xenon/spsc_queue.hpp"
#include "bf3xenon/synthetic_workload.hpp"
#include <array>
#include <cassert>
#include <climits>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>
#include <thread>

using namespace xenon;
using namespace xenon::portable;
namespace {
bool equal_observation(const bot::Observation& a,const bot::Observation& b) {
    return a.health_pct==b.health_pct && a.ammo==b.ammo &&
           a.opponent_visible==b.opponent_visible && a.cover_available==b.cover_available &&
           a.supply_available==b.supply_available && a.objective_available==b.objective_available;
}
struct Record { std::uint32_t seq=0,check=0; };

void test_wire() {
    std::array<bot::Observation,bot::max_agents> o{};
    // Offset by one to ensure no alignment-dependent accesses.
    std::array<std::uint8_t,snapshot_max_bytes+2> buf{};
    auto* bytes=buf.data()+1;
    Snapshot decoded{};
    o[0]={99,0x1234,true,false,true,false};
    const std::array<std::uint8_t,20> expected={
        'B','X','O','1',1,0,0,1,1,2,3,4,5,6,7,8,99,5,0x12,0x34};
    auto len=encode_snapshot(UINT64_C(0x0102030405060708),o.data(),1,bytes,snapshot_max_bytes);
    assert(len==expected.size());
    for(std::size_t i=0;i<len;++i) assert(bytes[i]==expected[i]);
    assert(decode_snapshot(bytes,len,decoded));
    assert(decoded.tick==UINT64_C(0x0102030405060708) && decoded.count==1);
    assert(equal_observation(o[0],decoded.observations[0]));
    const auto previous=buf;
    assert(!encode_snapshot(0,o.data(),1,bytes,len-1) && buf==previous);
    assert(!encode_snapshot(0,nullptr,1,bytes,len) && buf==previous);
    assert(!encode_snapshot(0,o.data(),bot::max_agents+1,bytes,snapshot_max_bytes) && buf==previous);
    o[0].health_pct=101;
    assert(!encode_snapshot(0,o.data(),1,bytes,len) && buf==previous);
    // Reject every truncation, a trailing byte, invalid version/flags/count/record.
    for(std::size_t i=0;i<len;++i) {
        assert(!decode_snapshot(bytes,i,decoded));
        assert(decoded.tick==UINT64_C(0x0102030405060708) && decoded.count==1 &&
               decoded.observations[0].health_pct==99);
    }
    assert(!decode_snapshot(bytes,len+1,decoded));
    for(auto index : {0u,4u,5u,6u,16u,17u}) {
        const auto save=bytes[index];
        bytes[index]=255;
        assert(!decode_snapshot(bytes,len,decoded));
        assert(decoded.tick==UINT64_C(0x0102030405060708) && decoded.count==1);
        bytes[index]=save;
    }
    for(std::size_t count=0;count<=bot::max_agents;++count) {
        for(std::size_t j=0;j<count;++j)
            o[j]=bot::synthetic_observation(19,static_cast<std::uint32_t>(count),
                                            static_cast<std::uint32_t>(j));
        const auto tick=std::numeric_limits<std::uint64_t>::max()-count;
        len=encode_snapshot(tick,count?o.data():nullptr,count,bytes,snapshot_max_bytes);
        assert(len==snapshot_header_bytes+count*snapshot_record_bytes);
        assert(decode_snapshot(bytes,len,decoded) && decoded.count==count && decoded.tick==tick);
        for(std::size_t j=0;j<count;++j) assert(equal_observation(o[j],decoded.observations[j]));
    }
}

std::uint64_t test_replay() {
    bot::Scheduler s;
    assert(s.reset(32));
    std::array<bot::Observation,bot::max_agents> o{};
    std::array<std::uint8_t,snapshot_max_bytes> bytes{};
    Snapshot d{};
    for(std::uint32_t t=0;t<512;++t) {
        for(std::size_t j=0;j<s.size();++j)
            o[j]=bot::synthetic_observation(42,t,static_cast<std::uint32_t>(j));
        const auto n=encode_snapshot(t,o.data(),s.size(),bytes.data(),bytes.size());
        assert(n && decode_snapshot(bytes.data(),n,d) && d.tick==t);
        const auto result=s.step(d.observations.data(),d.count,7);
        assert(result.ok && result.decisions==7);
    }
    assert(s.fingerprint()==UINT64_C(0xce6a390fd9c7d8af));
    return s.fingerprint();
}

bool test_queue() {
    SpscQueue<Record,64> q;
    q.reset_empty(std::numeric_limits<std::uint32_t>::max()-31);
    Record r{};
    assert(!q.try_pop(r));
    for(std::uint32_t i=0;i<64;++i) assert(q.try_push({i,i^UINT32_C(0xa59c3821)}));
    assert(!q.try_push({64,0}));
    for(std::uint32_t i=0;i<64;++i)
        assert(q.try_pop(r) && r.seq==i && r.check==(i^UINT32_C(0xa59c3821)));
    assert(!q.try_pop(r));
    // Start near wrap again. Verify release/acquire publication across threads.
    q.reset_empty(std::numeric_limits<std::uint32_t>::max()-100);
    constexpr std::uint32_t total=100000;
    std::thread producer([&] {
        for(std::uint32_t i=0;i<total;++i)
            while(!q.try_push({i,i^UINT32_C(0xa59c3821)})) std::this_thread::yield();
    });
    bool valid=true;
    for(std::uint32_t i=0;i<total;++i) {
        while(!q.try_pop(r)) std::this_thread::yield();
        if(r.seq!=i || r.check!=(i^UINT32_C(0xa59c3821))) valid=false;
    }
    producer.join();
    assert(valid && !q.try_pop(r));
    return q.indices_lock_free();
}
}

int main(int argc,char** argv) {
    static_assert(CHAR_BIT==8 && sizeof(std::uint32_t)==4 &&
                  sizeof(std::uint64_t)==8,"unsupported integer widths");
    const std::uint32_t native=UINT32_C(0x01020304);
    unsigned char repr[4]{};
    std::memcpy(repr,&native,sizeof native);
    const bool big=repr[0]==1 && repr[1]==2 && repr[2]==3 && repr[3]==4;
    const bool little=repr[0]==4 && repr[1]==3 && repr[2]==2 && repr[3]==1;
    assert(big || little);
    const std::string endian=big?"big":"little";
    if(argc!=1 && argc!=3) return 2;
    if(argc==3 && (endian!=argv[1] || std::to_string(sizeof(void*))!=argv[2])) {
        std::cerr << "Unexpected native endian or pointer size\n"; return 1;
    }
    test_wire();
    const auto digest=test_replay();
    const auto lockfree=test_queue();
    std::cout << "PASS: 129 observation batch sizes, canonical byte vector, rejection and unaligned access\n"
              << "PASS: 100000 threaded SPSC records, exact FIFO, full/empty, uint32 wrap\n"
              << "endian=" << endian << " pointer_bytes=" << sizeof(void*)
              << " agent_state_bytes=" << sizeof(bot::AgentState)
              << " scheduler_bytes=" << sizeof(bot::Scheduler)
              << " snapshot_bytes=" << sizeof(Snapshot)
              << " atomic32_lock_free=" << lockfree
              << " replay=" << std::hex << digest << "\n";
}
