#include "bf3xenon/workload_probe.hpp"
#include <array>
#include <cassert>
#include <iostream>

using namespace xenon;
using namespace xenon::portable;
using Report=std::array<std::uint8_t,workload_report_bytes>;
static std::uint64_t read(const Report& report,unsigned offset,unsigned n) {
    std::uint64_t value=0;
    for(unsigned i=0;i<n;++i)value=(value<<8)|report[offset+i];
    return value;
}
int main() {
    WorkloadWorkspace workspace{};
    Report report{};report.fill(0xcd);
    const auto untouched=report;
    for(unsigned n=0;n<report.size();++n) {
        assert(bx_workload_probe(&workspace,report.data(),n)==WorkloadStatus::invalid);
        assert(report==untouched && workspace.pipeline.scheduler().tick()==0);
    }
    assert(bx_workload_probe(nullptr,report.data(),report.size())==WorkloadStatus::invalid);
    assert(bx_workload_probe(&workspace,nullptr,report.size())==WorkloadStatus::invalid);
    assert(report==untouched);
    assert(bx_workload_probe(&workspace,report.data(),report.size())==WorkloadStatus::ok);
    assert(read(report,0,8)==UINT64_C(0x4258503101000000));
    assert(read(report,8,4)==sizeof(FramePipeline));
    assert(read(report,12,4)==sizeof(bot::Scheduler));
    assert(read(report,16,4)==sizeof(WorkloadWorkspace));
    assert(read(report,20,4)==sizeof(ObservationFrame));
    assert(read(report,24,4)==256 && read(report,28,4)==1792);
    assert(read(report,32,4)==208 && read(report,36,4)==464);
    assert(read(report,40,8)==UINT64_C(0xcb5dc91ef6d21bfc));
    assert(read(report,48,8)==UINT64_C(0xccaf2c08936e3a18));
    assert(read(report,56,8)==UINT64_C(0xd1cc8d49015d008a));
    const auto expected=report;
    // Repeated use and byte-unaligned output with canaries.
    std::array<std::uint8_t,workload_report_bytes+2> storage{};storage.fill(0x55);
    assert(bx_workload_probe(&workspace,storage.data()+1,report.size())==WorkloadStatus::ok);
    for(unsigned i=0;i<report.size();++i) assert(storage[i+1]==expected[i]);
    assert(storage.front()==0x55 && storage.back()==0x55);
    // Link-only raw-storage callable contract, not an OS entry point.
    assert(bx_workload_workspace_size()==sizeof(WorkloadWorkspace));
    assert(bx_workload_workspace_alignment()==alignof(WorkloadWorkspace));
    alignas(WorkloadWorkspace) std::array<std::uint8_t,sizeof(WorkloadWorkspace)+1> raw{};
    raw.fill(0xcd);
    const auto raw_before=raw;
    report=untouched;
    assert(bx_workload_entry(raw.data(),sizeof(WorkloadWorkspace)-1,report.data(),report.size())==WorkloadStatus::invalid);
    assert(bx_workload_entry(raw.data()+1,sizeof(WorkloadWorkspace),report.data(),report.size())==WorkloadStatus::invalid);
    assert(bx_workload_entry(nullptr,raw.size(),report.data(),report.size())==WorkloadStatus::invalid);
    assert(bx_workload_entry(raw.data(),raw.size(),nullptr,report.size())==WorkloadStatus::invalid);
    assert(bx_workload_entry(raw.data(),raw.size(),report.data(),report.size()-1)==WorkloadStatus::invalid);
    assert(bx_workload_entry(raw.data(),raw.size(),raw.data()+1,report.size())==WorkloadStatus::invalid);
    assert(raw==raw_before && report==untouched);
    assert(bx_workload_entry(raw.data(),raw.size(),report.data(),report.size())==WorkloadStatus::ok);
    assert(report==expected && raw.back()==0xcd);
    std::cout<<"PASS: raw-storage callable entry, size/alignment, six rejected cases, identical report\n";
    std::cout<<"PASS: BXP1 integrated workload (2x clean/fault), 66 rejected arguments, "
             <<"exact traces, ticket rollover, reusable workspace, guard bytes\n";
    std::cout<<"pipeline_bytes="<<read(report,8,4)<<" scheduler_bytes="<<read(report,12,4)
             <<" workspace_bytes="<<read(report,16,4)<<" frame_bytes="<<read(report,20,4)
             <<" applied="<<read(report,24,4)<<" decisions="<<read(report,28,4)
             <<" injected="<<read(report,32,4)<<" fault_records="<<read(report,36,4)<<'\n';
}
