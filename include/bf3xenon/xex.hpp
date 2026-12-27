#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace xenon {
using Bytes = std::vector<std::uint8_t>;

struct ExecutionInfo {
    std::uint32_t media_id, version, base_version, title_id;
    std::uint8_t platform, executable_type, disc_number, disc_count;
    std::uint32_t savegame_id;
};

// Container declarations only: not a decoded symbol table or callable API.
enum class NamedExportDirectory { absent, empty, declared, incomplete };
struct ExportMetadata {
    bool title_export_flag=false;
    std::optional<bool> security_table_declared; // unknown if descriptor too short
    NamedExportDirectory named_directory=NamedExportDirectory::absent;
};

struct Metadata {
    std::uint32_t flags = 0, payload_offset = 0, security_offset = 0;
    std::uint32_t optional_count = 0, image_size = 0;
    std::optional<std::uint32_t> image_base, entry_point, timestamp;
    std::optional<std::uint16_t> encryption, compression;
    std::optional<ExecutionInfo> execution;
    ExportMetadata exports;
    std::string pe_name;
    std::vector<std::string> imports, static_libraries;
};

// Read-only inspection of the outer container; no unpacking or signature verification.
Metadata inspect(const Bytes& bytes);
Bytes read_file(const std::string& path);
bool same_payload(const Bytes& a, const Metadata& ma,
                  const Bytes& b, const Metadata& mb);
// A non-cryptographic shortlist key; never use alone as an equality proof.
std::uint64_t payload_fingerprint(const Bytes& bytes, const Metadata& metadata);
// Exact comparison against an unchanged local reference file, in 64 KiB chunks.
// An unavailable reference, incorrect size, or short read throws.
bool same_payload_file(const Bytes& bytes, const Metadata& metadata,
                       const std::string& path, std::size_t file_size,
                       std::size_t payload_offset);
}
