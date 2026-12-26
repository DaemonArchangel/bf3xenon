#include "bf3xenon/diagnostic.hpp"

namespace xenon::portable {
namespace {
constexpr std::uint8_t magic[]={'B','X','D','1'};
constexpr std::uint8_t version=1;
unsigned code(ApplyStatus status) noexcept {
    switch(status) {
    case ApplyStatus::empty:return 0;
    case ApplyStatus::applied:return 1;
    case ApplyStatus::malformed:return 2;
    case ApplyStatus::wrong_count:return 3;
    case ApplyStatus::wrong_tick:return 4;
    case ApplyStatus::step_rejected:return 5;
    }
    return 255;
}
bool valid(const Diagnostic& r) noexcept {
    if(code(r.status)>5 || r.decisions>bot::max_agents) return false;
    if(r.status==ApplyStatus::applied)
        return r.before!=UINT64_MAX && r.after==r.before+1;
    return r.decisions==0 && r.before==r.after;
}
void put64(std::uint8_t* p,std::uint64_t n) noexcept {
    for(unsigned i=0;i<8;++i) p[i]=static_cast<std::uint8_t>(n>>(56-8*i));
}
std::uint64_t get64(const std::uint8_t* p) noexcept {
    std::uint64_t n=0;
    for(unsigned i=0;i<8;++i) n=(n<<8)|p[i];
    return n;
}
}
bool encode_diagnostic(const Diagnostic& r,std::uint8_t* output,
                       std::size_t capacity) noexcept {
    if(!output || capacity<diagnostic_bytes || !valid(r)) return false;
    std::array<std::uint8_t,diagnostic_bytes> bytes{};
    for(unsigned i=0;i<4;++i) bytes[i]=magic[i];
    bytes[4]=version;bytes[5]=static_cast<std::uint8_t>(code(r.status));
    bytes[6]=static_cast<std::uint8_t>(r.decisions>>8);
    bytes[7]=static_cast<std::uint8_t>(r.decisions);
    put64(bytes.data()+8,r.before);put64(bytes.data()+16,r.after);
    put64(bytes.data()+24,r.fingerprint);
    for(unsigned i=0;i<bytes.size();++i) output[i]=bytes[i];
    return true;
}
bool decode_diagnostic(const std::uint8_t* input,std::size_t size,
                       Diagnostic& record) noexcept {
    if(!input || size!=diagnostic_bytes) return false;
    for(unsigned i=0;i<4;++i) if(input[i]!=magic[i]) return false;
    if(input[4]!=version || input[5]>5) return false;
    constexpr ApplyStatus statuses[]={ApplyStatus::empty,ApplyStatus::applied,
        ApplyStatus::malformed,ApplyStatus::wrong_count,ApplyStatus::wrong_tick,
        ApplyStatus::step_rejected};
    const Diagnostic candidate{statuses[input[5]],
        (std::size_t(input[6])<<8)|input[7],get64(input+8),get64(input+16),get64(input+24)};
    if(!valid(candidate)) return false;
    record=candidate;
    return true;
}
bool DiagnosticTrace::append(const std::uint8_t* input,std::size_t size) noexcept {
    Diagnostic r{};
    if(count_==UINT64_MAX || !decode_diagnostic(input,size,r)) return false;
    if(count_ && (r.before!=tick_ || (r.status!=ApplyStatus::applied && r.fingerprint!=state_)))
        return false;
    auto next=hash_;
    for(unsigned i=0;i<diagnostic_bytes;++i)
        next=(next^input[i])*UINT64_C(1099511628211);
    hash_=next;tick_=r.after;state_=r.fingerprint;++count_;
    return true;
}
}
