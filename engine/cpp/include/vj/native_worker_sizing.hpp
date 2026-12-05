#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <thread>

#if defined(__linux__)
#include <sched.h>
#endif

namespace vj::engine::cpp {

// Match background pools to CPUs this process can schedule on, including
// affinity inherited from a container or taskset pin.
inline std::size_t available_native_cpu_count() noexcept {
#if defined(__linux__)
    cpu_set_t available{};
    if (::sched_getaffinity(0, sizeof(available), &available) == 0) {
        const int count = CPU_COUNT(&available);
        if (count > 0) return static_cast<std::size_t>(count);
    }
#endif
    const auto hardware = std::thread::hardware_concurrency();
    return hardware ? static_cast<std::size_t>(hardware) : 1;
}

inline std::size_t bounded_native_worker_count(std::size_t maximum) noexcept {
    return std::clamp<std::size_t>(available_native_cpu_count(), 1, maximum);
}

inline std::size_t configured_http_execution_worker_count() noexcept {
    const auto* configured = std::getenv("VJ_HTTP_EXECUTION_WORKERS");
    if (!configured || configured[0] < '1' || configured[0] > '4' || configured[1] != '\0')
        return 0;
    return static_cast<std::size_t>(configured[0] - '0');
}

inline std::size_t bounded_http_worker_count(std::size_t maximum) noexcept {
    const auto available = bounded_native_worker_count(maximum);
    const auto configured = configured_http_execution_worker_count();
    // A replica inherits the container's full CPU mask; bound its background
    // pool by its own HTTP worker allocation instead of multiplying that mask.
    return configured ? std::min(available, configured) : available;
}

inline std::size_t bounded_native_worker_count(std::size_t maximum,
    std::size_t requested) noexcept {
    return std::min(bounded_native_worker_count(maximum), requested);
}

} // namespace vj::engine::cpp
