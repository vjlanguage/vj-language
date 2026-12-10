#ifndef VJ_CPP_HTTP_RESPONSE_HEADERS_HPP
#define VJ_CPP_HTTP_RESPONSE_HEADERS_HPP

#include "utf8proc.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace vj::engine::cpp {

inline bool http_response_header_name_is(std::string_view name,
                                         std::string_view lower_name) noexcept {
    if (name.size() != lower_name.size())
        return false;
    for (std::size_t index = 0; index < name.size(); ++index) {
        auto byte = static_cast<unsigned char>(name[index]);
        if (byte >= 'A' && byte <= 'Z')
            byte += 'a' - 'A';
        if (byte != static_cast<unsigned char>(lower_name[index]))
            return false;
    }
    return true;
}

inline bool valid_http_response_header_value(std::string_view value) noexcept {
    bool has_non_ascii = false;
    for (const unsigned char byte : value) {
        if (byte == 127 || (byte < 32 && byte != '\t'))
            return false;
        has_non_ascii = has_non_ascii || byte >= 127;
    }
    if (!has_non_ascii)
        return true;

    for (std::size_t index = 0; index < value.size();) {
        std::int32_t scalar = 0;
        const auto remaining = std::min<std::size_t>(value.size() - index, 4);
        const auto decoded =
            utf8proc_iterate(reinterpret_cast<const utf8proc_uint8_t*>(value.data() + index),
                             static_cast<utf8proc_ssize_t>(remaining), &scalar);
        if (decoded <= 0)
            return false;
        index += static_cast<std::size_t>(decoded);
    }
    return true;
}

inline bool valid_http_response_header_name(std::string_view name) noexcept {
    if (name.empty())
        return false;
    for (const unsigned char byte : name) {
        const bool alpha = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
        const bool digit = byte >= '0' && byte <= '9';
        const bool punctuation =
            std::string_view("!#$%&'*+-.^_`|~").find(byte) != std::string_view::npos;
        if (!alpha && !digit && !punctuation)
            return false;
    }
    return true;
}

inline bool valid_http_response_information_header(std::string_view name,
                                                   std::string_view value) noexcept {
    return valid_http_response_header_name(name) && valid_http_response_header_value(value);
}

inline bool valid_http_response_header(std::string_view name, std::string_view value,
                                       bool live = false,
                                       bool allow_content_length = false) noexcept {
    if ((!allow_content_length && http_response_header_name_is(name, "content-length")) ||
        (!live && (http_response_header_name_is(name, "transfer-encoding") ||
                   http_response_header_name_is(name, "date"))) ||
        !valid_http_response_header_name(name)) {
        return false;
    }
    return valid_http_response_header_value(value);
}

struct HttpResponseHeaderValidation {
    bool valid = false;
    std::size_t invalid_header_index = 0;
};

template <class Headers>
HttpResponseHeaderValidation validate_http_response_headers(const Headers& headers,
                                                            bool live = false,
                                                            bool allow_content_length = false) {
    HttpResponseHeaderValidation result;
    result.invalid_header_index = headers.size();
    bool content_type_seen = false;
    for (std::size_t index = 0; index < headers.size(); ++index) {
        const auto& [name, value] = headers[index];
        if (!valid_http_response_header(name, value, live, allow_content_length) ||
            (http_response_header_name_is(name, "content-type") && content_type_seen)) {
            result.invalid_header_index = index;
            return result;
        }
        content_type_seen = content_type_seen || http_response_header_name_is(name, "content-type");
    }
    result.valid = true;
    return result;
}

}  // namespace vj::engine::cpp

#endif
