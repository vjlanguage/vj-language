#ifndef VJ_CPP_HTTP_LISTEN_HOST_HPP
#define VJ_CPP_HTTP_LISTEN_HOST_HPP

#include <string_view>

namespace vj::engine::cpp {

inline bool is_valid_http_listen_host(std::string_view host) noexcept {
    return !host.empty() && host.find('\0') == std::string_view::npos;
}

} // namespace vj::engine::cpp

#endif
