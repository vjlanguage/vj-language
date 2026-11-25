#ifndef VJ_CPP_HTTP_LISTEN_HOST_HPP
#define VJ_CPP_HTTP_LISTEN_HOST_HPP

#include <cstddef>
#include <string_view>

#include <uv.h>

namespace vj::engine::cpp {

inline bool is_http_listen_ip_literal(std::string_view host) noexcept {
    if (host.empty() || host.size() > 45 || host.find('\0') != std::string_view::npos) {
        return false;
    }

    char address[46]{};
    for (std::size_t index = 0; index < host.size(); ++index) {
        address[index] = host[index];
    }

    unsigned char storage[16]{};
    return uv_inet_pton(AF_INET, address, storage) == 0 ||
        uv_inet_pton(AF_INET6, address, storage) == 0;
}

} // namespace vj::engine::cpp

#endif
