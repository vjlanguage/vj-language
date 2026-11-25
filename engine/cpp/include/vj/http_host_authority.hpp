#ifndef VJ_CPP_HTTP_HOST_AUTHORITY_HPP
#define VJ_CPP_HTTP_HOST_AUTHORITY_HPP

#include <algorithm>
#include <array>
#include <string_view>

#include <uv.h>

namespace vj::engine::cpp {
namespace http_host_detail {

inline bool unreserved(unsigned char byte) noexcept {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
        (byte >= '0' && byte <= '9') || byte == '-' || byte == '.' || byte == '_' || byte == '~';
}

inline bool sub_delim(unsigned char byte) noexcept {
    switch (byte) {
        case '!': case '$': case '&': case '\'': case '(': case ')': case '*':
        case '+': case ',': case ';': case '=': return true;
        default: return false;
    }
}

inline bool hex(unsigned char byte) noexcept {
    return (byte >= '0' && byte <= '9') || (byte >= 'A' && byte <= 'F') ||
        (byte >= 'a' && byte <= 'f');
}

inline bool valid_reg_name(std::string_view name) noexcept {
    if (name.empty()) return false;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const auto byte = static_cast<unsigned char>(name[i]);
        if (unreserved(byte) || sub_delim(byte)) continue;
        if (byte == '%' && i + 2 < name.size() && hex(name[i + 1]) && hex(name[i + 2])) {
            i += 2;
            continue;
        }
        return false;
    }
    return true;
}

inline bool valid_ipv_future(std::string_view literal) noexcept {
    if (literal.size() < 4 || (literal[0] != 'v' && literal[0] != 'V')) return false;
    const auto dot = literal.find('.');
    if (dot == std::string_view::npos || dot == 1 || dot + 1 == literal.size()) return false;
    for (std::size_t i = 1; i < dot; ++i) {
        if (!hex(static_cast<unsigned char>(literal[i]))) return false;
    }
    for (std::size_t i = dot + 1; i < literal.size(); ++i) {
        const auto byte = static_cast<unsigned char>(literal[i]);
        if (!unreserved(byte) && !sub_delim(byte) && byte != ':') return false;
    }
    return true;
}

inline bool valid_port(std::string_view port) noexcept {
    for (const unsigned char byte : port) {
        if (byte < '0' || byte > '9') return false;
    }
    return true;
}

} // namespace http_host_detail

// Implements RFC 3986 host[:port] syntax for the HTTP Host field.
inline bool is_valid_http_host_authority(std::string_view value) noexcept {
    using namespace http_host_detail;
    if (value.empty()) return false;
    std::string_view host;
    std::string_view port;
    if (value.front() == '[') {
        const auto close = value.find(']');
        if (close == std::string_view::npos || close == 1) return false;
        const auto literal = value.substr(1, close - 1);
        if (literal.find('%') != std::string_view::npos) return false;
        if (!valid_ipv_future(literal)) {
            if (literal.size() > 45) return false;
            std::array<char, 46> address{};
            std::array<unsigned char, 16> parsed{};
            std::copy(literal.begin(), literal.end(), address.begin());
            if (uv_inet_pton(AF_INET6, address.data(), parsed.data()) != 0) return false;
        }
        const auto suffix = value.substr(close + 1);
        if (!suffix.empty()) {
            if (suffix.front() != ':') return false;
            port = suffix.substr(1);
        }
    } else {
        const auto colon = value.find(':');
        host = colon == std::string_view::npos ? value : value.substr(0, colon);
        if (colon != std::string_view::npos) {
            if (value.find(':', colon + 1) != std::string_view::npos) return false;
            port = value.substr(colon + 1);
        }
        if (!valid_reg_name(host)) return false;
    }
    return valid_port(port);
}

} // namespace vj::engine::cpp

#endif
