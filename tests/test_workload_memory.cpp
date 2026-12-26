#include <array>
#include <cassert>
#include <cstddef>
#include <iostream>

extern "C" void* bx_test_memcpy(void*,const void*,std::size_t) noexcept;
extern "C" void* bx_test_memset(void*,int,std::size_t) noexcept;

int main() {
    std::array<unsigned char,80> source{},target{};
    for(unsigned i=0;i<source.size();++i) source[i]=static_cast<unsigned char>(i*37+19);
    unsigned checks=0;
    for(unsigned size=0;size<=64;++size) for(unsigned off=1;off<=7;++off) {
        target.fill(0x61);
        assert(bx_test_memcpy(target.data()+off,source.data()+off,size)==target.data()+off);
        for(unsigned i=0;i<target.size();++i)
            assert(target[i]==(i>=off&&i<off+size?source[i]:0x61));
        ++checks;
        for(int n: {-257,-1,0,42,255,256,0x1234}) {
            target.fill(0x61);
            assert(bx_test_memset(target.data()+off,n,size)==target.data()+off);
            for(unsigned i=0;i<target.size();++i)
                assert(target[i]==(i>=off&&i<off+size?static_cast<unsigned char>(n):0x61));
            ++checks;
        }
    }
    std::cout<<"PASS: "<<checks<<" standalone byte primitive cases, bounds/canaries, unaligned spans and low-byte fill\n";
}
