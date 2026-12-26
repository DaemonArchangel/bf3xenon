#include "bf3xenon/arch_probe.hpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstddef>
#include <iostream>
#include <limits>
#include <string_view>

using namespace xenon::arch;
namespace {
using Input=std::array<u8,input_bytes>;
using Report=std::array<u8,report_bytes>;
struct LayoutReference {
    std::uint8_t tag;std::uint32_t value;std::uint64_t wide;void* pointer;
};
void put(Input& in,u32 a,u64 b) {
    for(unsigned i=0;i<4;++i) in[i]=static_cast<u8>(a>>(24-8*i));
    for(unsigned i=0;i<8;++i) in[i+4]=static_cast<u8>(b>>(56-8*i));
}
u64 read(const Report& r,unsigned start,unsigned n) {
    u64 val=0;
    for(unsigned i=0;i<n;++i) val=(val*256)+r[start+i];
    return val;
}
void check(const Report& r,u32 a,u64 b) {
    const std::uint32_t word=0x01020304u;
    const u8 first=*reinterpret_cast<const u8*>(&word);
    assert(r[0]=='B' && r[1]=='X' && r[2]=='A' && r[3]=='1' && r[4]==1);
    assert(r[5]==(first==1?1:2) && r[6]==sizeof(void*) && r[7]==sizeof(long));
    assert(r[8]==alignof(std::uint32_t) && r[9]==alignof(std::uint64_t) &&
           r[10]==alignof(void*) && r[11]==alignof(LayoutReference));
    assert(r[12]==sizeof(LayoutReference) && r[13]==offsetof(LayoutReference,value) &&
           r[14]==offsetof(LayoutReference,wide) && r[15]==offsetof(LayoutReference,pointer));
    const u64 rotate=(b<<17)|(b>>47);
    assert(read(r,16,4)==a && read(r,20,4)==(a^0xa5a5a5a5u));
    assert(read(r,24,8)==rotate && read(r,32,8)==rotate+a+0x9e3779b97f4a7c15ULL);
    assert(read(r,40,4)==a && read(r,44,4)==1u);
}
}
int main(int argc,char** argv) {
    Input in{};
    Report r{};
    unsigned tested=0;
    // High-bit, carry, all-zero/all-one and rotating-pattern cases.
    constexpr std::array<u32,5> words{{0,1,0x7fffffffu,0x80000000u,0xffffffffu}};
    constexpr std::array<u64,6> wide{{0,1,0x0123456789abcdefULL,0x7fffffffffffffffULL,
                                    0x8000000000000000ULL,0xffffffffffffffffULL}};
    for(auto a:words) for(auto b:wide) {
        put(in,a,b);
        assert(bx_arch_probe(in.data(),in.size(),r.data(),r.size())==Status::ok);
        check(r,a,b);++tested;
    }
    // Deterministic generated inputs exercise the operators with nonconstants.
    u32 state=0x12345678u;
    auto next=[&](){state^=state<<13;state^=state>>17;state^=state<<5;return state;};
    for(unsigned i=0;i<4096;++i) {
        const auto a=next(),hi=next(),lo=next();
        const u64 b=(static_cast<u64>(hi)<<32)|lo;
        put(in,a,b);
        assert(bx_arch_probe(in.data(),in.size(),r.data(),r.size())==Status::ok);
        check(r,a,b);++tested;
    }
    // Known byte vector independently calculated for nontrivial input.
    put(in,0x12345678u,0x0123456789abcdefULL);
    assert(bx_arch_probe(in.data(),input_bytes,r.data(),report_bytes)==Status::ok);
    constexpr std::array<u8,32> golden{{
        0x12,0x34,0x56,0x78,0xb7,0x91,0xf3,0xdd,
        0x8a,0xcf,0x13,0x57,0x9b,0xde,0x02,0x46,
        0x29,0x06,0x8d,0x11,0x2d,0x5c,0xd4,0xd3,
        0x12,0x34,0x56,0x78,0x00,0x00,0x00,0x01
    }};
    for(unsigned i=0;i<golden.size();++i) assert(r[i+16]==golden[i]);
    const auto baseline=r;
    Report entry{};
    assert(bx_probe_entry(entry.data(),entry.size())==Status::ok);
    assert(entry==baseline);
    for(unsigned n=0;n<report_bytes;++n) {
        assert(bx_probe_entry(entry.data(),n)==Status::invalid);
        assert(entry==baseline);
    }
    assert(bx_probe_entry(nullptr,report_bytes)==Status::invalid);
    unsigned rejects=0;
    for(unsigned size=0;size<input_bytes;++size) {
        assert(bx_arch_probe(in.data(),size,r.data(),report_bytes)==Status::invalid);
        assert(r==baseline);++rejects;
    }
    for(unsigned size=0;size<report_bytes;++size) {
        assert(bx_arch_probe(in.data(),input_bytes,r.data(),size)==Status::invalid);
        assert(r==baseline);++rejects;
    }
    assert(bx_arch_probe(nullptr,input_bytes,r.data(),report_bytes)==Status::invalid);
    assert(bx_arch_probe(in.data(),input_bytes+1,r.data(),report_bytes)==Status::invalid);
    assert(bx_arch_probe(in.data(),input_bytes,nullptr,report_bytes)==Status::invalid);
    assert(r==baseline);rejects+=3;

    // Both deliberately unaligned and overlapping byte spans.
    std::array<u8,report_bytes+2> storage{};
    storage.fill(0xcd);
    for(unsigned i=0;i<input_bytes;++i) storage[i+1]=in[i];
    assert(bx_arch_probe(storage.data()+1,input_bytes,storage.data()+1,report_bytes)==Status::ok);
    for(unsigned i=0;i<report_bytes;++i) assert(storage[i+1]==baseline[i]);
    assert(storage.front()==0xcd && storage.back()==0xcd);
    if(argc==3) {
        assert(std::string_view(argv[1])==(r[5]==1?"big":"little"));
        assert((std::string_view(argv[2])=="4" && r[6]==4) ||
               (std::string_view(argv[2])=="8" && r[6]==8));
    } else assert(argc==1);
    std::cout << "PASS: " << tested << " arithmetic/atomic primitive vectors, "
              << rejects << " rejected bounds, canonical vector, 49 rejected entry bounds, unaligned/overlapping buffers\n"
              << "probe_endian=" << (r[5]==1?"big":"little")
              << " pointer_bytes=" << unsigned(r[6]) << " long_bytes=" << unsigned(r[7])
              << " align_u32=" << unsigned(r[8]) << " align_u64=" << unsigned(r[9])
              << " align_pointer=" << unsigned(r[10]) << " align_layout=" << unsigned(r[11])
              << " layout_bytes=" << unsigned(r[12]) << " offsets="
              << unsigned(r[13]) << ',' << unsigned(r[14]) << ',' << unsigned(r[15])
              << " report_bytes=" << report_bytes << "\n";
}
