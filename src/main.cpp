#include "bf3xenon/xex.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
std::string hex(std::uint32_t n) {
    std::ostringstream s;
    s << "0x" << std::hex << n;
    return s.str();
}
template<class T> std::string opt(std::optional<T> n) {
    return n ? hex(*n) : "-";
}
std::string join(const std::vector<std::string>& names) {
    std::string out;
    for (const auto& s : names) { if (!out.empty()) out += ','; out += s; }
    return out.empty() ? "-" : out;
}
struct Group { xenon::Bytes bytes; xenon::Metadata meta; };
}
int main(int argc, char** argv) {
    if (argc < 2 || std::string(argv[1]) == "--help") {
        std::cout << "Usage: xex-inspect FILE.xex [FILE.xex ...]\n";
        return argc < 2 ? 2 : 0;
    }
    std::vector<Group> groups;
    bool failed = false;
    for (int i = 1; i < argc; ++i) {
        try {
            auto b = xenon::read_file(argv[i]);
            auto m = xenon::inspect(b);
            std::size_t g = 0;
            for (; g < groups.size(); ++g)
                if (xenon::same_payload(b,m,groups[g].bytes,groups[g].meta)) break;
            std::cout << argv[i] << "\n"
                      << "  bytes=" << b.size() << " payload_offset=" << hex(m.payload_offset)
                      << " stored_payload_bytes=" << b.size()-m.payload_offset
                      << " payload_group=" << g+1 << "\n"
                      << "  flags=" << hex(m.flags) << " optional_headers=" << m.optional_count
                      << " image_size=" << m.image_size << " image_base=" << opt(m.image_base)
                      << " entry=" << opt(m.entry_point) << "\n"
                      << "  encryption=" << opt(m.encryption) << " compression=" << opt(m.compression)
                      << " timestamp=" << opt(m.timestamp) << " pe_name=" << m.pe_name << "\n";
            if (m.execution) {
                const auto& e = *m.execution;
                std::cout << "  title=" << hex(e.title_id) << " media=" << hex(e.media_id)
                          << " version=" << hex(e.version) << " base_version=" << hex(e.base_version)
                          << " disc=" << unsigned(e.disc_number) << "/" << unsigned(e.disc_count) << "\n";
            }
            std::cout << "  import_names=" << join(m.imports) << "\n"
                      << "  static_libraries=" << join(m.static_libraries) << "\n";
            if (g == groups.size()) groups.push_back({std::move(b),std::move(m)});
        } catch (const std::exception& error) {
            std::cerr << argv[i] << ": " << error.what() << "\n";
            failed = true;
        }
    }
    std::cout << "Unique stored payload groups: " << groups.size() << "\n";
    return failed ? 1 : 0;
}
