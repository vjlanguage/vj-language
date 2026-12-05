#ifndef VJ_CPP_HTTP_RESPONSE_BODY_HPP
#define VJ_CPP_HTTP_RESPONSE_BODY_HPP

#include <cstddef>
#include <cstdint>
#include <optional>

namespace vj::engine::cpp {

inline bool validHttpFinalStatus(std::int64_t status) noexcept {
    return status >= 200 && status <= 999;
}

struct HttpResponseBodyPolicy {
    bool suppress_body = false;
    std::optional<std::size_t> content_length;
    bool operator==(const HttpResponseBodyPolicy&) const = default;
};

inline HttpResponseBodyPolicy http_response_body_policy(
    unsigned status, bool head_request, std::size_t representation_length) noexcept {
    if (status == 204 || status == 304) return {true, std::nullopt};
    if (status == 205) return {true, 0};
    if (head_request) return {true, representation_length};
    return {};
}

} // namespace vj::engine::cpp

#endif
