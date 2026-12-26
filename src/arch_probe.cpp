#include "bf3xenon/arch_probe.hpp"

namespace xenon::arch {
namespace {
struct Layout {
    u8 tag;
    u32 value;
    u64 wide;
    void* pointer;
};
static_assert(sizeof(void*)==4 || sizeof(void*)==8,"unexpected pointer width");
static_assert(__atomic_always_lock_free(sizeof(u32),nullptr),"32-bit atomics required");
u32 get32(const u8* p) noexcept {
    u32 x=0;
    for(unsigned i=0;i<4;++i) x=(x<<8)|p[i];
    return x;
}
u64 get64(const u8* p) noexcept {
    u64 x=0;
    for(unsigned i=0;i<8;++i) x=(x<<8)|p[i];
    return x;
}
void put32(u8* p,u32 x) noexcept {
    for(unsigned i=0;i<4;++i) p[i]=static_cast<u8>(x>>(24-8*i));
}
void put64(u8* p,u64 x) noexcept {
    for(unsigned i=0;i<8;++i) p[i]=static_cast<u8>(x>>(56-8*i));
}
}
// A separate, non-inlined C-linkage primitive allows the emitted atomic
// instructions to be audited even if a compiler simplifies local atomics.
// The caller supplies naturally aligned storage; this is not a public OS API.
extern "C" __attribute__((noinline)) bool bx_arch_atomic_roundtrip(
    u32* word,u32 a,u32* observed,u32* final,u32* expected) noexcept {
    __atomic_store_n(word,a,__ATOMIC_RELEASE);
    *observed=__atomic_load_n(word,__ATOMIC_ACQUIRE);
    *expected=a;
    const bool changed=__atomic_compare_exchange_n(
        word,expected,a^0xa5a5a5a5u,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    *final=__atomic_load_n(word,__ATOMIC_ACQUIRE);
    return changed;
}
extern "C" Status bx_arch_probe(const u8* input,unsigned size,
                                u8* output,unsigned capacity) noexcept {
    if(!input || size!=input_bytes || !output || capacity<report_bytes)
        return Status::invalid;
    // Consume all inputs before writing output, so even overlapping buffers
    // are well defined. These are precisely unsigned operations.
    const u32 a=get32(input);
    const u64 b=get64(input+4);
    const u64 rotated=(b<<17)|(b>>47);
    const u64 sum=rotated+static_cast<u64>(a)+0x9e3779b97f4a7c15ULL;
    const u32 native=0x01020304u;
    const auto first=*reinterpret_cast<const u8*>(&native);

    // Single-threaded primitive smoke tests, not an SMP proof. Keep the data
    // local, naturally aligned, and use compiler atomics (no runtime API).
    alignas(4) u32 word=0;
    u32 observed=0,final=0,expected=0;
    const bool changed=bx_arch_atomic_roundtrip(&word,a,&observed,&final,&expected);

    // BXA1 is an original byte protocol, never an on-console struct ABI.
    output[0]='B';output[1]='X';output[2]='A';output[3]='1';
    output[4]=1;output[5]=(first==1?1:first==4?2:0);
    output[6]=sizeof(void*);output[7]=sizeof(long);
    output[8]=alignof(u32);output[9]=alignof(u64);
    output[10]=alignof(void*);output[11]=alignof(Layout);
    output[12]=sizeof(Layout);output[13]=__builtin_offsetof(Layout,value);
    output[14]=__builtin_offsetof(Layout,wide);output[15]=__builtin_offsetof(Layout,pointer);
    put32(output+16,observed);put32(output+20,final);
    put64(output+24,rotated);put64(output+32,sum);
    put32(output+40,expected);put32(output+44,changed?1u:0u);
    return Status::ok;
}
}
