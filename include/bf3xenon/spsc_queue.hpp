#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace xenon::portable {
// Fixed-capacity single-producer / single-consumer queue for original workloads.
// Exactly one producer calls try_push and one consumer calls try_pop at a time.
// No concurrent reset; no allocation; backpressure rather than overwrite.
// Lock-freedom depends on the platform's uint32_t atomics.
template<class T,std::size_t Capacity>
class SpscQueue {
    static_assert(Capacity>0 && (Capacity&(Capacity-1))==0 &&
                  Capacity<=(UINT32_C(1)<<30), "power of two capacity required");
    static_assert(std::is_trivially_copyable<T>::value &&
                  std::is_nothrow_default_constructible<T>::value &&
                  std::is_nothrow_copy_assignable<T>::value,
                  "queue records must be trivially copyable and nothrow");
public:
    // Call only before use or when both workers have stopped and discard is intended.
    void reset_empty(std::uint32_t ticket=0) noexcept {
        read_.store(ticket,std::memory_order_relaxed);
        write_.store(ticket,std::memory_order_relaxed);
    }
    bool try_push(const T& value) noexcept {
        const auto w=write_.load(std::memory_order_relaxed);
        const auto r=read_.load(std::memory_order_acquire);
        if(std::uint32_t(w-r)>=Capacity) return false;
        slots_[w&(Capacity-1)]=value;
        write_.store(w+1,std::memory_order_release);
        return true;
    }
    bool try_pop(T& value) noexcept {
        const auto r=read_.load(std::memory_order_relaxed);
        const auto w=write_.load(std::memory_order_acquire);
        if(r==w) return false;
        value=slots_[r&(Capacity-1)];
        read_.store(r+1,std::memory_order_release);
        return true;
    }
    bool indices_lock_free() const noexcept {
        return read_.is_lock_free() && write_.is_lock_free();
    }
private:
    std::array<T,Capacity> slots_{};
    std::atomic<std::uint32_t> read_{0},write_{0};
};
}
