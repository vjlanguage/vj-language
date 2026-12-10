#ifndef VJ_CPP_HTTP_KEEP_ALIVE_TIMEOUT_HPP
#define VJ_CPP_HTTP_KEEP_ALIVE_TIMEOUT_HPP

#include <cstdint>
#include <limits>

namespace vj::engine::cpp {

struct HttpKeepAliveTimeouts final {
    std::uint64_t timeout_ms = 5000;
    std::uint64_t buffer_ms = 1000;

    std::uint64_t deadline_ms() const noexcept {
        const auto timer_limit = static_cast<std::uint64_t>(
            std::numeric_limits<int>::max());
        if (timeout_ms >= timer_limit || buffer_ms >= timer_limit - timeout_ms)
            return timer_limit;
        return timeout_ms + buffer_ms;
    }

    bool operator==(const HttpKeepAliveTimeouts&) const = default;
};

inline bool valid_http_keep_alive_timeouts(std::int64_t timeout_ms,
                                           std::int64_t buffer_ms) noexcept {
    return timeout_ms >= 0 && buffer_ms >= 0;
}

} // namespace vj::engine::cpp

#endif
