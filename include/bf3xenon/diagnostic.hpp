#pragma once

#include "bf3xenon/frame_pipeline.hpp"

namespace xenon::portable {
// BXD1: original consumer-side diagnostic record. Not a game ABI, timestamp,
// console log format or cryptographic integrity mechanism.
inline constexpr std::size_t diagnostic_bytes=32;
struct Diagnostic {
    ApplyStatus status=ApplyStatus::empty;
    std::size_t decisions=0;
    std::uint64_t before=0,after=0,fingerprint=0;
};

// No output/destination mutation on failure. Exact decode size.
bool encode_diagnostic(const Diagnostic& record,std::uint8_t* output,
                       std::size_t capacity) noexcept;
bool decode_diagnostic(const std::uint8_t* input,std::size_t size,
                       Diagnostic& record) noexcept;

// Consumer-owned streaming digest. Each record must continue the last tick;
// rejections must preserve the preceding fingerprint. No dynamic allocation.
// Reset by replacing the object at a stopped-world boundary.
class DiagnosticTrace {
public:
    bool append(const std::uint8_t* input,std::size_t size) noexcept;
    std::uint64_t count() const noexcept { return count_; }
    std::uint64_t fingerprint() const noexcept { return hash_; }
private:
    std::uint64_t count_=0,hash_=UINT64_C(14695981039346656037);
    std::uint64_t tick_=0,state_=0;
};
}
