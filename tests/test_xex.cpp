#include "bf3xenon/xex.hpp"
#include <cassert>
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
    std::cout << "PASS: synthetic metadata, payload grouping and malformed input tests\n";
}
