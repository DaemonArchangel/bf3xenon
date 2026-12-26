// Minimal byte primitives for the original standalone test link only.
// Never link these into an existing application/runtime. The hosted tests
// rename the symbols to avoid overriding the host C library.
#include <cstddef>

#ifdef BX_MEMORY_TEST_NAMES
#define BX_COPY bx_test_memcpy
#define BX_SET bx_test_memset
#else
#define BX_COPY memcpy
#define BX_SET memset
#endif

extern "C" void* BX_COPY(void* destination,const void* source,std::size_t size) noexcept {
    // Non-overlapping valid spans as required by memcpy. Volatile byte access
    // prevents a compiler from replacing the loop with a call to itself.
    auto* d=static_cast<volatile unsigned char*>(destination);
    const auto* s=static_cast<const volatile unsigned char*>(source);
    for(std::size_t i=0;i<size;++i)d[i]=s[i];
    return destination;
}
extern "C" void* BX_SET(void* destination,int value,std::size_t size) noexcept {
    auto* d=static_cast<volatile unsigned char*>(destination);
    const auto b=static_cast<unsigned char>(value);
    for(std::size_t i=0;i<size;++i)d[i]=b;
    return destination;
}
