#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

#if defined(__APPLE__) || defined(__linux__)
#include <pthread.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#endif

namespace vj::engine::cpp {

// An unknown or switched stack is never treated as having unlimited room.
inline std::size_t current_thread_stack_remaining() noexcept {
    struct Bounds { std::uintptr_t low = 0, high = 0; };
    static thread_local const Bounds bounds = []() noexcept {
        Bounds result;
#if defined(__APPLE__)
        const auto thread = pthread_self();
        result.high = reinterpret_cast<std::uintptr_t>(pthread_get_stackaddr_np(thread));
        const auto size = pthread_get_stacksize_np(thread);
        if (size <= result.high) result.low = result.high - size;
#elif defined(__linux__)
        pthread_attr_t attributes;
        if (pthread_getattr_np(pthread_self(), &attributes) != 0) return result;
        void* base = nullptr;
        std::size_t size = 0, guard = 0;
        const auto stack_status = pthread_attr_getstack(&attributes, &base, &size);
        const auto guard_status = pthread_attr_getguardsize(&attributes, &guard);
        pthread_attr_destroy(&attributes);
        const auto low = reinterpret_cast<std::uintptr_t>(base);
        if (stack_status == 0 && guard_status == 0 && guard < size &&
            size <= std::numeric_limits<std::uintptr_t>::max() - low) {
            result.low = low + guard;
            result.high = low + size;
        }
#elif defined(_WIN32) && defined(_WIN32_WINNT) && _WIN32_WINNT >= 0x0602
        ULONG_PTR low = 0, high = 0;
        GetCurrentThreadStackLimits(&low, &high);
        result.low = low;
        result.high = high;
#endif
        return result;
    }();
#if defined(__GNUC__) || defined(__clang__)
    // A local variable may reside on ASan's fake stack; use the physical frame.
    const auto position = reinterpret_cast<std::uintptr_t>(__builtin_frame_address(0));
#elif defined(_MSC_VER)
    const auto position = reinterpret_cast<std::uintptr_t>(_AddressOfReturnAddress());
#else
    const std::uintptr_t position = 0;
#endif
    if (bounds.low == 0 || bounds.low >= bounds.high ||
        position <= bounds.low || position >= bounds.high) return 0;
    return static_cast<std::size_t>(position - bounds.low);
}

} // namespace vj::engine::cpp
