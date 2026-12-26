#pragma once

// Compiler fundamental types only. No hosted headers or library dependencies.
namespace xenon::arch {
using u8=unsigned char;
using u32=unsigned int;
using u64=unsigned long long;
static_assert(__CHAR_BIT__==8 && sizeof(u32)==4 && sizeof(u64)==8,
              "probe requires 8-bit bytes and 32/64-bit unsigned integers");

inline constexpr unsigned input_bytes=12;
inline constexpr unsigned report_bytes=48;

// Fixed, canonical big-endian report of independently authored arithmetic,
// object layout and atomic primitive checks. Caller supplies exact lengths.
// No console API, retail process, hardware address or title ABI assumptions.
enum class Status : unsigned { ok=0, invalid=1 };
extern "C" Status bx_arch_probe(const u8* input,unsigned size,
                                u8* output,unsigned capacity) noexcept;
// Callable fixed-vector test entry, not a self-starting executable.
extern "C" Status bx_probe_entry(u8* output,unsigned capacity) noexcept;
}
