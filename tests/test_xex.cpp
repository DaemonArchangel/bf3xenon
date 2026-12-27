#include "bf3xenon/xex.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <unistd.h>
#include <iostream>
#include <stdexcept>
using namespace xenon;
namespace {
void put(Bytes& b, std::size_t o, std::uint32_t n) {
    for (unsigned i=0;i<4;++i) b.at(o+i)=(n >> (24-i*8)) & 255;
}
Bytes sample() {
    // Invented metadata and payload. Not an executable or extracted title data.
    Bytes b(260);
    put(b,0,0x58455832); put(b,4,1); put(b,8,256); put(b,16,80);
    put(b,20,5);
    put(b,24,0x10100); put(b,28,0x80000010);
    put(b,32,0x10201); put(b,36,0x80000000);
    put(b,40,0x3ff); put(b,44,100);
    put(b,48,0x40006); put(b,52,112);
    put(b,56,0x183ff); put(b,60,140);
    put(b,80,8); put(b,84,4096);
    put(b,100,8); put(b,104,0x00010002);
    put(b,112,123); put(b,124,0x12345678); put(b,128,0x00000102);
    put(b,140,12); b[144]='a'; b[145]='.'; b[146]='e'; b[147]='x'; b[148]='e';
    put(b,256,7);
    return b;
}
Bytes sample_exports() {
    // Synthetic full-length security descriptor and optional export header.
    // The nonzero locations are invented placeholders, never dereferenced.
    Bytes b(516);
    put(b,0,0x58455832);put(b,4,2);put(b,8,512);put(b,16,80);put(b,20,1);
    put(b,24,0x00e10402);put(b,28,448);
    put(b,80,0x164);put(b,84,4096);put(b,80+0x160,42);
    put(b,448,99);put(b,452,20);put(b,512,1);
    return b;
}
void rejected(Bytes b) {
    bool thrown = false;
    try { (void)inspect(b); } catch(const std::runtime_error&) { thrown=true; }
    assert(thrown);
}
}
int main() {
    const auto a = sample();
    const auto m = inspect(a);
    assert(m.flags==1 && m.image_size==4096 && m.payload_offset==256);
    assert(m.entry_point==0x80000010 && m.image_base==0x80000000);
    assert(m.encryption==1 && m.compression==2 && m.pe_name=="a.exe");
    assert(!m.exports.title_export_flag && !m.exports.security_table_declared &&
           m.exports.named_directory==NamedExportDirectory::absent);
    assert(m.execution && m.execution->title_id==0x12345678 && m.execution->disc_number==1);
    auto b = a; put(b,112,456);
    assert(same_payload(a,m,b,inspect(b)));
    b[259] ^= 1; assert(!same_payload(a,m,b,inspect(b)));
    b=a; b.push_back(0); assert(!same_payload(a,m,b,inspect(b)));
    b=a; b.resize(10); rejected(b);
    b=a; put(b,0,0); rejected(b);
    b=a; put(b,8,261); rejected(b);
    b=a; put(b,20,0xffffffff); rejected(b);
    b=a; put(b,16,24); rejected(b);
    b=a; put(b,80,1000); rejected(b);
    b=a; put(b,44,259); rejected(b);
    b=a; put(b,100,4); rejected(b);
    b=a; put(b,32,0x10100); rejected(b);
    b=a; put(b,140,3); rejected(b);
    b=a; put(b,48,0x103ff); put(b,52,156); put(b,156,16);
    put(b,160,8); rejected(b);
    b=a; put(b,48,0x103ff); put(b,52,156); put(b,156,16);
    put(b,160,4); b[168]='a'; b[169]='b'; b[170]='c'; b[171]='d'; rejected(b);
    b[171]=0; assert(inspect(b).imports==std::vector<std::string>{"abc"});
    b=a; put(b,48,0x200ff); put(b,52,156); put(b,156,5); rejected(b);
    const auto ex=sample_exports();
    auto e=inspect(ex).exports;
    assert(e.title_export_flag && e.security_table_declared==true &&
           e.named_directory==NamedExportDirectory::declared);
    b=ex;put(b,80+0x160,0);assert(inspect(b).exports.security_table_declared==false);
    b=ex;put(b,80,0x163);assert(!inspect(b).exports.security_table_declared);
    b=ex;put(b,448,0);assert(inspect(b).exports.named_directory==NamedExportDirectory::incomplete);
    b=ex;put(b,452,0);assert(inspect(b).exports.named_directory==NamedExportDirectory::incomplete);
    put(b,448,0);assert(inspect(b).exports.named_directory==NamedExportDirectory::empty);
    b=ex;put(b,20,0);assert(inspect(b).exports.named_directory==NamedExportDirectory::absent);
    b=ex;put(b,28,508);rejected(b);
    b=ex;put(b,28,80);rejected(b);
    b=ex;put(b,28,432);rejected(b); // partial security overlap
    b=ex;put(b,80,0xffffffff);rejected(b);
    // Exercise the exact file comparator directly, including mismatch after
    // two full chunks and mismatched header offsets. Don't rely on the hash.
    char temp[]="build/payload-test-XXXXXX";
    const int fd=mkstemp(temp);
    assert(fd>=0);
    assert(close(fd)==0);
    auto write=[&](const Bytes& data) {
        std::ofstream f(temp,std::ios::binary|std::ios::trunc);
        assert(f.write(reinterpret_cast<const char*>(data.data()),data.size()));
        f.close(); assert(f);
    };
    Bytes current(256+131333,0x5a), reference(17+131333,0x5a);
    Metadata mc; mc.payload_offset=256;
    Metadata mr; mr.payload_offset=17;
    assert(payload_fingerprint(current,mc)==payload_fingerprint(reference,mr));
    write(reference);
    assert(same_payload_file(current,mc,temp,reference.size(),17));
    reference.back()^=1;
    assert(payload_fingerprint(current,mc)!=payload_fingerprint(reference,mr));
    write(reference);
    assert(!same_payload_file(current,mc,temp,reference.size(),17));
    reference.pop_back(); write(reference);
    bool size_rejected=false;
    try { (void)same_payload_file(current,mc,temp,reference.size()+1,17); }
    catch(const std::runtime_error&) { size_rejected=true; }
    assert(size_rejected);
    assert(std::remove(temp)==0);
    std::size_t mutated=0;
    for(std::size_t i=0;i<a.size();++i) for(unsigned bit=0;bit<8;++bit) {
        b=a; b[i]^=std::uint8_t(1u<<bit);
        try { (void)inspect(b); } catch(const std::runtime_error&) {}
        ++mutated;
    }
    for(std::size_t len=0;len<a.size();++len) {
        b=Bytes(a.begin(),a.begin()+len);
        try { (void)inspect(b); } catch(const std::runtime_error&) {}
        ++mutated;
    }
    assert(mutated==2340);
    std::size_t export_mutated=0;
    for(std::size_t len=0;len<ex.size();++len) {
        b=Bytes(ex.begin(),ex.begin()+len);
        try {(void)inspect(b);}catch(const std::runtime_error&) {}
        ++export_mutated;
    }
    for(std::size_t i=0;i<ex.size();++i)for(unsigned bit=0;bit<8;++bit) {
        b=ex;b[i]^=std::uint8_t(1u<<bit);
        try {(void)inspect(b);}catch(const std::runtime_error&) {}
        ++export_mutated;
    }
    assert(export_mutated==4644);
    std::cout<<"PASS: 4,644 synthetic export-header mutations and declaration/overlap checks\n";
    std::cout << "PASS: 2,340 synthetic single-bit and truncation mutations\n";
    std::cout << "PASS: synthetic metadata, payload grouping and malformed input tests\n";
}
