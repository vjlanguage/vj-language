#ifndef VJ_CPP_HTTP_REQUEST_FRAMING_HPP
#define VJ_CPP_HTTP_REQUEST_FRAMING_HPP

#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>

#include "vj/http_host_authority.hpp"

namespace vj::engine::cpp {

enum class HttpRequestFramingError {
    none,
    missing_or_duplicate_host,
    invalid_host,
    invalid_content_length,
    unsupported_transfer_encoding,
    conflicting_framing,
};

namespace detail {

inline bool http_ascii_equal_ignore_case(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size()) return false;
    for (std::size_t i = 0; i < left.size(); ++i) {
        auto a = static_cast<unsigned char>(left[i]);
        auto b = static_cast<unsigned char>(right[i]);
        if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
        if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
        if (a != b) return false;
    }
    return true;
}

inline std::string_view http_trim_ows(std::string_view value) noexcept {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.remove_prefix(1);
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.remove_suffix(1);
    return value;
}

inline bool parse_content_length(std::string_view value, std::uint64_t& parsed) noexcept {
    value = http_trim_ows(value);
    if (value.empty()) return false;
    parsed = 0;
    for (const unsigned char byte : value) {
        if (byte < '0' || byte > '9') return false;
        const auto digit = static_cast<std::uint64_t>(byte - '0');
        if (parsed > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) return false;
        parsed = parsed * 10 + digit;
    }
    return true;
}

} // namespace detail

// The transport only implements the HTTP/1.1 framing subset it can decode:
// one Host, at most one decimal Content-Length, or one chunked transfer
// coding, never both. Reject parser-dependent framing before any route callback.
template<class Headers>
HttpRequestFramingError validate_http_request_framing(Headers&& headers,
                                                       bool require_host = true) noexcept {
    std::size_t host_count = 0;
    std::size_t content_length_count = 0;
    std::size_t transfer_encoding_count = 0;
    bool host_empty = false;
    bool host_invalid = false;
    bool transfer_encoding_supported = true;
    bool content_length_valid = true;

    for (const auto& header : headers) {
        const std::string_view name(header.first);
        const std::string_view value(header.second);
        if (detail::http_ascii_equal_ignore_case(name, "host")) {
            ++host_count;
            const auto authority = detail::http_trim_ows(value);
            host_empty = host_empty || authority.empty();
            host_invalid = host_invalid || (!authority.empty() && !is_valid_http_host_authority(authority));
        } else if (detail::http_ascii_equal_ignore_case(name, "content-length")) {
            ++content_length_count;
            std::uint64_t parsed = 0;
            if (content_length_count > 1 || !detail::parse_content_length(value, parsed)) {
                content_length_valid = false;
            }
        } else if (detail::http_ascii_equal_ignore_case(name, "transfer-encoding")) {
            ++transfer_encoding_count;
            if (transfer_encoding_count != 1 ||
                !detail::http_ascii_equal_ignore_case(detail::http_trim_ows(value), "chunked")) {
                transfer_encoding_supported = false;
            }
        }
    }

    if ((require_host && host_count != 1) || (!require_host && host_count > 1) || host_empty)
        return HttpRequestFramingError::missing_or_duplicate_host;
    if (host_invalid) return HttpRequestFramingError::invalid_host;
    if (!content_length_valid) return HttpRequestFramingError::invalid_content_length;
    if (content_length_count != 0 && transfer_encoding_count != 0) {
        return HttpRequestFramingError::conflicting_framing;
    }
    if (!transfer_encoding_supported) return HttpRequestFramingError::unsupported_transfer_encoding;
    return HttpRequestFramingError::none;
}

} // namespace vj::engine::cpp

#endif
