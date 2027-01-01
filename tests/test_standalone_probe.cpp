#include "bf3xenon/standalone_probe.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace xenon::standalone;
namespace {
struct Buffer {
    std::array<char,576> storage{};
    std::size_t used=0, lines=0, fail_line=SIZE_MAX;
};
bool collect(void* ptr, const char* data, std::size_t len) noexcept {
    auto& b=*static_cast<Buffer*>(ptr);
    if (b.lines==b.fail_line) return false;
    assert(len>0 && len<=41 && data[len-1]=='\n' && b.used+len<=b.storage.size());
    std::memcpy(b.storage.data()+b.used,data,len);
    b.used+=len; ++b.lines;
    return true;
}
bool equal(const Buffer& a,const Buffer& b) {
    return a.used==b.used && a.lines==b.lines &&
           std::memcmp(a.storage.data(),b.storage.data(),a.used)==0;
}
}
int main(int argc,char** argv) {
    Workspace workspace{};
    Buffer report{}, again{};
    assert(run(workspace,nullptr,nullptr)==Status::invalid_sink);
    assert(run(workspace,collect,&report)==Status::ok);
    assert(report.lines==15 && report.used==556 && report.used<report.storage.size());
    assert(std::memcmp(report.storage.data(),"BXH3 BEGIN\n",11)==0);
    assert(std::memcmp(report.storage.data()+report.used-12,"BXH3 END 00\n",12)==0);
    assert(run(workspace,collect,&again)==Status::ok && equal(report,again));
    // Abort on every possible line failure, including terminal receipt.
    for (std::size_t i=0;i<report.lines;++i) {
        Buffer fail{};fail.fail_line=i;
        assert(run(workspace,collect,&fail)==Status::output_failed);
        assert(fail.lines==i && !std::memcmp(fail.storage.data(),report.storage.data(),fail.used));
    }
    // Report rejection of an already-live motion workspace; emit no M/C record.
    workspace.motion.live=true;
    Buffer fault{};
    assert(run(workspace,collect,&fault)==Status::motion_failed);
    assert(fault.lines==10 && fault.used==351);
    assert(!std::memcmp(fault.storage.data(),report.storage.data(),fault.used-12));
    assert(!std::memcmp(fault.storage.data()+fault.used-12,"BXH3 END 06\n",12));
    workspace.motion.live=false;
    Buffer recovered{};
    assert(run(workspace,collect,&recovered)==Status::ok && equal(report,recovered));
    if (argc==2 && std::strcmp(argv[1],"--report")==0) {
        assert(std::fwrite(report.storage.data(),1,report.used,stdout)==report.used);
        return 0;
    }
    assert(argc==1);
    std::printf("PASS: standalone BXH3, %zu lines, %zu bytes; repeatable report, %zu sink failures, guarded architecture and integrated workload, navigation, integrated motion and engagement\n",
                report.lines,report.used,report.lines);
    std::printf("standalone_workspace_bytes=%zu (host or Linux PowerPC ABI; not native console measurement)\n",sizeof(Workspace));
}
