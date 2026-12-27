#include "bf3xenon/xex.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <map>
#include <stdexcept>

namespace xenon {
namespace {
void require(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
}
class Reader {
    const Bytes& bytes_;
    std::size_t limit_;
public:
    Reader(const Bytes& bytes, std::size_t limit) : bytes_(bytes), limit_(limit) {
        require(limit <= bytes.size(), "invalid read limit");
    }
    void range(std::size_t off, std::size_t n) const {
        require(off <= limit_ && n <= limit_ - off, "truncated or out-of-bounds header");
    }
    std::uint8_t u8(std::size_t off) const {
        range(off, 1); return bytes_[off];
    }
    std::uint16_t u16(std::size_t off) const {
        range(off, 2);
        return (std::uint16_t(bytes_[off]) << 8) | bytes_[off+1];
    }
    std::uint32_t u32(std::size_t off) const {
        range(off, 4);
        return (std::uint32_t(bytes_[off]) << 24) |
               (std::uint32_t(bytes_[off+1]) << 16) |
               (std::uint32_t(bytes_[off+2]) << 8) | bytes_[off+3];
    }
    std::string name(std::size_t off, std::size_t n) const {
        range(off, n);
        std::string s;
        for (std::size_t i = 0; i < n && bytes_[off+i]; ++i) {
            const auto c = bytes_[off+i];
            // Avoid control characters in command-line reports.
            require(c >= 32 && c <= 126, "non-printable name in metadata");
            s += char(c);
        }
        return s;
    }
};
}

Bytes read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) throw std::runtime_error("cannot open file");
    const auto size = in.tellg();
    constexpr std::streamoff max_size = 128 * 1024 * 1024;
    require(size >= 0 && size <= max_size, "file exceeds 128 MiB inspection limit");
    Bytes bytes(static_cast<std::size_t>(size));
    in.seekg(0);
    if (!bytes.empty() && !in.read(reinterpret_cast<char*>(bytes.data()), size))
        throw std::runtime_error("cannot read file");
    return bytes;
}

Metadata inspect(const Bytes& bytes) {
    const Reader f(bytes, bytes.size());
    f.range(0, 24);
    require(f.u32(0) == 0x58455832, "not an XEX2 file");
    Metadata m;
    m.flags = f.u32(4);
    m.payload_offset = f.u32(8);
    m.security_offset = f.u32(16);
    m.optional_count = f.u32(20);
    require(m.payload_offset >= 24 && m.payload_offset < bytes.size(), "invalid payload offset");
    const Reader r(bytes, m.payload_offset);
    require(m.optional_count <= (m.payload_offset-24)/8, "invalid optional header count");
    require(m.optional_count <= 4096, "optional header count exceeds inspection limit");
    const std::size_t directory_end = 24 + std::size_t(m.optional_count)*8;
    require(m.security_offset >= directory_end, "security header overlaps directory");
    r.range(m.security_offset, 8);
    const auto sec_size = r.u32(m.security_offset);
    require(sec_size >= 8, "invalid security header size");
    r.range(m.security_offset, sec_size);
    m.image_size = r.u32(std::size_t(m.security_offset)+4);
    // Public XEX2 container description: export-table declaration in security
    // info, and module flag bit 1. Report presence only, never its address.
    constexpr std::size_t table_field=0x160;
    m.exports.title_export_flag=(m.flags&2u)!=0;
    if(sec_size>=table_field+4)
        m.exports.security_table_declared=r.u32(std::size_t(m.security_offset)+table_field)!=0;

    std::map<std::uint32_t, std::uint32_t> fields;
    for (std::size_t i = 0; i < m.optional_count; ++i) {
        const std::size_t at = 24+i*8;
        const auto key = r.u32(at), val = r.u32(at+4);
        require(fields.emplace(key,val).second, "duplicate optional header");
        const auto type = key & 0xff;
        if (type >= 2) {
            require(val >= directory_end, "optional header overlaps directory");
            const std::size_t size = type == 255 ? r.u32(val) : type*4;
            require(size >= 4, "invalid optional header size");
            r.range(val,size);
        }
    }
    auto has = [&](std::uint32_t key) { return fields.count(key) != 0; };
    auto val = [&](std::uint32_t key) -> std::size_t { return fields.at(key); };
    // Optional PE named-export directory contains a location/size pair.
    // No lookup of the image, symbols, or associated table contents.
    if(has(0x00e10402)) {
        const auto p=val(0x00e10402);
        const auto security_end=std::size_t(m.security_offset)+sec_size;
        require(p+8<=m.security_offset || p>=security_end,
                "named export header overlaps security descriptor");
        const bool location=r.u32(p)!=0, length=r.u32(p+4)!=0;
        m.exports.named_directory=location && length ? NamedExportDirectory::declared :
            location || length ? NamedExportDirectory::incomplete : NamedExportDirectory::empty;
    }
    if (has(0x10100)) m.entry_point = fields.at(0x10100);
    if (has(0x10201)) m.image_base = fields.at(0x10201);
    if (has(0x18002)) m.timestamp = r.u32(val(0x18002)+4);
    if (has(0x3ff)) {
        const auto p = val(0x3ff);
        require(r.u32(p) >= 8, "short file-format header");
        m.encryption = r.u16(p+4); m.compression = r.u16(p+6);
    }
    if (has(0x40006)) {
        const auto p = val(0x40006);
        m.execution = ExecutionInfo{r.u32(p),r.u32(p+4),r.u32(p+8),r.u32(p+12),
            r.u8(p+16),r.u8(p+17),r.u8(p+18),r.u8(p+19),r.u32(p+20)};
    }
    if (has(0x183ff)) {
        const auto p = val(0x183ff);
        require(r.u32(p)-4 <= 1024, "PE name exceeds inspection limit");
        m.pe_name = r.name(p+4, r.u32(p)-4);
    }
    if (has(0x103ff)) {
        const auto p = val(0x103ff);
        const auto n = r.u32(p);
        require(n >= 12, "short import header");
        const auto names_size = r.u32(p+4);
        require(names_size <= n-12, "invalid import names size");
        require(names_size <= 65536, "import names exceed inspection limit");
        const auto end = p+12+names_size;
        for (auto pos = p+12; pos < end;) {
            if (!r.u8(pos)) { ++pos; continue; }
            auto term = pos;
            while (term < end && r.u8(term)) ++term;
            require(term < end, "unterminated import name");
            m.imports.push_back(r.name(pos,term-pos));
            pos = term+1;
        }
    }
    if (has(0x200ff)) {
        const auto p = val(0x200ff);
        const auto n = r.u32(p);
        require((n-4)%16 == 0, "invalid static library descriptor size");
        require((n-4)/16 <= 4096, "static library count exceeds inspection limit");
        for (auto pos = p+4; pos < p+n; pos += 16)
            m.static_libraries.push_back(r.name(pos,8));
    }
    return m;
}

bool same_payload(const Bytes& a, const Metadata& ma, const Bytes& b, const Metadata& mb) {
    require(ma.payload_offset < a.size() && mb.payload_offset < b.size(), "invalid payload comparison offsets");
    return std::equal(a.begin()+ma.payload_offset, a.end(),
                      b.begin()+mb.payload_offset, b.end());
}

std::uint64_t payload_fingerprint(const Bytes& bytes, const Metadata& metadata) {
    require(metadata.payload_offset < bytes.size(), "invalid payload fingerprint offset");
    std::uint64_t h=UINT64_C(14695981039346656037);
    for (std::size_t i=metadata.payload_offset; i<bytes.size(); ++i) {
        h ^= bytes[i];
        h *= UINT64_C(1099511628211);
    }
    return h;
}

bool same_payload_file(const Bytes& bytes, const Metadata& metadata,
                       const std::string& path, std::size_t file_size,
                       std::size_t payload_offset) {
    require(metadata.payload_offset < bytes.size() && payload_offset < file_size,
            "invalid payload comparison offsets");
    if (bytes.size()-metadata.payload_offset != file_size-payload_offset)
        return false;
    std::ifstream in(path,std::ios::binary | std::ios::ate);
    require(bool(in), "cannot reopen payload reference");
    const auto size=in.tellg();
    require(size>=0 && static_cast<std::uintmax_t>(size)==file_size,
            "payload reference file size changed");
    in.seekg(static_cast<std::streamoff>(payload_offset));
    require(bool(in),"cannot seek payload reference");
    std::array<std::uint8_t,65536> chunk;
    for (std::size_t p=metadata.payload_offset; p<bytes.size();) {
        const auto n=std::min(chunk.size(),bytes.size()-p);
        require(bool(in.read(reinterpret_cast<char*>(chunk.data()),
                             static_cast<std::streamsize>(n))),
                "short payload reference read");
        if (!std::equal(chunk.begin(),chunk.begin()+n,bytes.begin()+p)) return false;
        p+=n;
    }
    return true;
}
}
