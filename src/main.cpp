#include "bf3xenon/xex.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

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
// Byte-preserving JSON escape: non-ASCII path bytes become U+00xx escapes.
std::string json_string(const std::string& s) {
    constexpr char digits[]="0123456789abcdef";
    std::string out="\"";
    for (unsigned char c : s) {
        if (c=='"' || c=='\\') { out+='\\'; out+=char(c); }
        else if(c<32 || c>=127) {
            out+="\\u00"; out+=digits[c>>4]; out+=digits[c&15];
        } else out+=char(c);
    }
    return out+'"';
}
std::string json_names(const std::vector<std::string>& names) {
    std::string out="[";
    for (const auto& s:names) {
        if(out.size()>1) out+=',';
        out+=json_string(s);
    }
    return out+']';
}
template<class T> std::string json_opt(std::optional<T> n) {
    return n ? std::to_string(*n) : "null";
}
const char* named_export_directory(xenon::NamedExportDirectory v) {
    switch(v) {
    case xenon::NamedExportDirectory::absent:return "absent";
    case xenon::NamedExportDirectory::empty:return "empty";
    case xenon::NamedExportDirectory::declared:return "declared";
    case xenon::NamedExportDirectory::incomplete:return "incomplete";
    }
    return "unknown";
}
const char* bool_text(bool v) {return v?"true":"false";}
const char* optional_bool(std::optional<bool> v) {return v?bool_text(*v):"null";}
struct Group {
    std::string path;
    std::size_t file_size, offset;
    std::uint64_t fingerprint;
};
void json_record(const std::string& path, const xenon::Bytes& b,
                 const xenon::Metadata& m, std::size_t group) {
    std::cout << "{\"type\":\"file\",\"path\":" << json_string(path)
              << ",\"file_bytes\":" << b.size()
              << ",\"payload_offset\":" << m.payload_offset
              << ",\"payload_bytes\":" << b.size()-m.payload_offset
              << ",\"payload_group\":" << group
              << ",\"flags\":" << m.flags
              << ",\"security_offset\":" << m.security_offset
              << ",\"optional_count\":" << m.optional_count
              << ",\"image_size\":" << m.image_size
              << ",\"image_base\":" << json_opt(m.image_base)
              << ",\"entry_point\":" << json_opt(m.entry_point)
              << ",\"encryption\":" << json_opt(m.encryption)
              << ",\"compression\":" << json_opt(m.compression)
              << ",\"timestamp\":" << json_opt(m.timestamp)
              << ",\"pe_name\":" << json_string(m.pe_name)
              << ",\"imports\":" << json_names(m.imports)
              << ",\"static_libraries\":" << json_names(m.static_libraries)
              << ",\"exports\":{\"title_flag\":" << bool_text(m.exports.title_export_flag)
              << ",\"security_table_declared\":" << optional_bool(m.exports.security_table_declared)
              << ",\"named_directory\":" << json_string(named_export_directory(m.exports.named_directory)) << '}'
              << ",\"execution\":";
    if(m.execution) {
        const auto& e=*m.execution;
        std::cout << "{\"title_id\":" << e.title_id << ",\"media_id\":" << e.media_id
                  << ",\"version\":" << e.version << ",\"base_version\":" << e.base_version
                  << ",\"platform\":" << unsigned(e.platform)
                  << ",\"executable_type\":" << unsigned(e.executable_type)
                  << ",\"disc_number\":" << unsigned(e.disc_number)
                  << ",\"disc_count\":" << unsigned(e.disc_count)
                  << ",\"savegame_id\":" << e.savegame_id << '}';
    } else std::cout << "null";
    std::cout << "}\n";
}
void human_record(const std::string& path,const xenon::Bytes& b,
                  const xenon::Metadata& m,std::size_t group) {
    std::cout << path << "\n"
              << "  bytes=" << b.size() << " payload_offset=" << hex(m.payload_offset)
              << " stored_payload_bytes=" << b.size()-m.payload_offset
              << " payload_group=" << group << "\n"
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
              << "  static_libraries=" << join(m.static_libraries) << "\n"
              << "  export_title_flag=" << bool_text(m.exports.title_export_flag)
              << " export_security_table_declared=" << optional_bool(m.exports.security_table_declared)
              << " named_export_directory=" << named_export_directory(m.exports.named_directory) << "\n";
}
}
int main(int argc, char** argv) {
    const bool json=argc>1 && std::string(argv[1])=="--jsonl";
    const int first=json?2:1;
    if(argc<=first || std::string(argv[first])=="--help") {
        std::cout << "Usage: xex-inspect [--jsonl] FILE.xex [FILE.xex ...]\n";
        return argc<=first ? 2 : 0;
    }
    std::vector<Group> groups;
    std::size_t succeeded=0,failed=0;
    for (int i=first; i<argc; ++i) {
        try {
            auto b=xenon::read_file(argv[i]);
            auto m=xenon::inspect(b);
            const auto hash=xenon::payload_fingerprint(b,m);
            std::size_t g=0;
            for (;g<groups.size();++g) {
                const auto& ref=groups[g];
                if (ref.fingerprint==hash &&
                    xenon::same_payload_file(b,m,ref.path,ref.file_size,ref.offset)) break;
            }
            if (g==groups.size()) groups.push_back({argv[i],b.size(),m.payload_offset,hash});
            if(json) json_record(argv[i],b,m,g+1);
            else human_record(argv[i],b,m,g+1);
            ++succeeded;
        } catch (const std::exception& error) {
            if(json) std::cout << "{\"type\":\"error\",\"path\":" << json_string(argv[i])
                               << ",\"message\":" << json_string(error.what()) << "}\n";
            else std::cerr << argv[i] << ": " << error.what() << "\n";
            ++failed;
        }
    }
    if(json) std::cout << "{\"type\":\"summary\",\"succeeded\":" << succeeded
                      << ",\"failed\":" << failed << ",\"unique_payload_groups\":"
                      << groups.size() << "}\n";
    else std::cout << "Unique stored payload groups: " << groups.size() << "\n";
    return failed ? 1 : 0;
}
