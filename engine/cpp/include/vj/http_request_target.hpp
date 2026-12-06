#ifndef VJ_CPP_HTTP_REQUEST_TARGET_HPP
#define VJ_CPP_HTTP_REQUEST_TARGET_HPP

#include "vj/http_host_authority.hpp"

#include <optional>
#include <string_view>

namespace vj::engine::cpp {

enum class HttpRequestTargetMode { strict, nodeOriginForm };

struct HttpRequestTargetView {
    std::string_view path;
    std::string_view query;
    std::string_view authority;
    bool absolute_form = false;
};

namespace http_request_target_detail {

inline bool ascii_equal_ignore_case(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size()) return false;
    for (std::size_t i = 0; i < left.size(); ++i) {
        auto byte = static_cast<unsigned char>(left[i]);
        if (byte >= 'A' && byte <= 'Z') byte += 'a' - 'A';
        if (byte != static_cast<unsigned char>(right[i])) return false;
    }
    return true;
}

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

inline bool valid_uri_component(std::string_view value, bool query) noexcept {
    for (std::size_t i = 0; i < value.size(); ++i) {
        const auto byte = static_cast<unsigned char>(value[i]);
        if (unreserved(byte) || sub_delim(byte) || byte == ':' || byte == '@' || byte == '/')
            continue;
        if (query && byte == '?') continue;
        if (byte == '%' && i + 2 < value.size() && hex(value[i + 1]) && hex(value[i + 2])) {
            i += 2;
            continue;
        }
        return false;
    }
    return true;
}

} // namespace http_request_target_detail

// Normalize the HTTP request-target forms consumed by this origin server.
// Absolute-form authority is returned separately so the transport can replace
// the received Host value, as required for origin servers by RFC 9112 §3.2.2.
inline std::optional<HttpRequestTargetView> parse_http_request_target(
    std::string_view target, HttpRequestTargetMode mode = HttpRequestTargetMode::strict,
    std::string_view method = {}) noexcept {
    using namespace http_request_target_detail;
    if (target.empty()) return std::nullopt;
    if (target == "*") {
        if (mode != HttpRequestTargetMode::nodeOriginForm || method != "OPTIONS")
            return std::nullopt;
        return HttpRequestTargetView{"*", {}, {}, false};
    }
    const auto fragment = target.find('#');

    if (target.front() == '/') {
        if (mode == HttpRequestTargetMode::nodeOriginForm) {
            for (const unsigned char byte : target)
                if (byte < 0x21 || byte > 0x7e) return std::nullopt;
            target = target.substr(0, fragment);
        } else if (fragment != std::string_view::npos) {
            return std::nullopt;
        }
        const auto query_mark = target.find('?');
        const auto path = target.substr(0, query_mark);
        const auto query = query_mark == std::string_view::npos
            ? std::string_view{} : target.substr(query_mark + 1);
        if (mode == HttpRequestTargetMode::strict &&
            (!valid_uri_component(path, false) || !valid_uri_component(query, true)))
            return std::nullopt;
        return HttpRequestTargetView{path, query, {}, false};
    }

    if (fragment != std::string_view::npos) return std::nullopt;
    std::size_t authority_start = 0;
    if (target.size() >= 7 && ascii_equal_ignore_case(target.substr(0, 7), "http://")) {
        authority_start = 7;
    } else if (target.size() >= 8 && ascii_equal_ignore_case(target.substr(0, 8), "https://")) {
        authority_start = 8;
    } else {
        return std::nullopt;
    }

    const auto authority_end = target.find_first_of("/?", authority_start);
    const auto authority = target.substr(
        authority_start,
        authority_end == std::string_view::npos ? target.size() - authority_start
                                                : authority_end - authority_start);
    if (!is_valid_http_host_authority(authority)) return std::nullopt;

    const auto suffix = authority_end == std::string_view::npos
        ? std::string_view{} : target.substr(authority_end);
    const auto query_mark = suffix.find('?');
    const auto raw_path = suffix.substr(0, query_mark);
    const auto path = raw_path.empty() ? std::string_view{"/"} : raw_path;
    const auto query = query_mark == std::string_view::npos
        ? std::string_view{} : suffix.substr(query_mark + 1);
    if ((!raw_path.empty() && raw_path.front() != '/') ||
        !valid_uri_component(path, false) || !valid_uri_component(query, true))
        return std::nullopt;
    return HttpRequestTargetView{path, query, authority, true};
}

} // namespace vj::engine::cpp

#endif
