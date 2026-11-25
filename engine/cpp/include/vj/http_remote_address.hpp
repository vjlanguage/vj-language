#ifndef VJ_CPP_HTTP_REMOTE_ADDRESS_HPP
#define VJ_CPP_HTTP_REMOTE_ADDRESS_HPP

#include <array>
#include <string>
#include <string_view>

#include <uv.h>

namespace vj::engine::cpp {

// Use libuv's RFC 5952 IPv6 formatting so the HTTP request value matches
// Rust's std::net address display instead of uWebSockets' expanded form.
inline std::string http_remote_address_text(std::string_view binary_address) {
    int family = 0;
    if (binary_address.size() == 4) {
        family = AF_INET;
    } else if (binary_address.size() == 16) {
        family = AF_INET6;
    } else {
        return {};
    }

    std::array<char, 46> text{};
    if (uv_inet_ntop(family, binary_address.data(), text.data(), text.size()) != 0)
        return {};
    return text.data();
}

}  // namespace vj::engine::cpp

#endif
