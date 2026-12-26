#include "bf3xenon/arch_probe.hpp"

namespace xenon::arch {
extern "C" Status bx_probe_entry(u8* output,unsigned capacity) noexcept {
    // Original test vector; this callable entry requires a caller-provided
    // valid ABI stack and writable output span. It is not an OS entrypoint.
    constexpr u8 input[input_bytes]={0x12,0x34,0x56,0x78,0x01,0x23,
                                    0x45,0x67,0x89,0xab,0xcd,0xef};
    return bx_arch_probe(input,input_bytes,output,capacity);
}
}
