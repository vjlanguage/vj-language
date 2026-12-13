#ifndef VJ_CPP_HTTP_REQUEST_BODY_LIMIT_HPP
#define VJ_CPP_HTTP_REQUEST_BODY_LIMIT_HPP

#include <cstddef>

namespace vj::engine::cpp {

inline constexpr std::size_t http_max_request_body_bytes = 4097ULL * 1024 * 1024;

constexpr bool valid_http_request_body_limit(std::size_t value) noexcept {
    return value > 0 && value <= http_max_request_body_bytes;
}

} // namespace vj::engine::cpp

#endif
