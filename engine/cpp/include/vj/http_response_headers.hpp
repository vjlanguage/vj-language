#ifndef VJ_CPP_HTTP_RESPONSE_HEADERS_HPP
#define VJ_CPP_HTTP_RESPONSE_HEADERS_HPP

#include "utf8proc.h"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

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

inline unsigned char http_response_header_ascii_lower(unsigned char byte) noexcept {
    if (byte >= 'A' && byte <= 'Z')
        byte += 'a' - 'A';
    return byte;
}

inline bool http_response_header_names_less(std::string_view left,
                                            std::string_view right) noexcept {
    const auto common_length = std::min(left.size(), right.size());
    for (std::size_t index = 0; index < common_length; ++index) {
        const auto left_byte =
            http_response_header_ascii_lower(static_cast<unsigned char>(left[index]));
        const auto right_byte =
            http_response_header_ascii_lower(static_cast<unsigned char>(right[index]));
        if (left_byte != right_byte)
            return left_byte < right_byte;
    }
    return left.size() < right.size();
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

inline bool valid_http_response_header(std::string_view name, std::string_view value) noexcept {
    if (name.empty() || http_response_header_name_is(name, "content-length") ||
        http_response_header_name_is(name, "transfer-encoding") ||
        http_response_header_name_is(name, "date")) {
        return false;
    }
    for (const unsigned char byte : name) {
        const bool alpha = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
        const bool digit = byte >= '0' && byte <= '9';
        const bool punctuation =
            std::string_view("!#$%&'*+-.^_`|~").find(byte) != std::string_view::npos;
        if (!alpha && !digit && !punctuation)
            return false;
    }
    return valid_http_response_header_value(value);
}

struct HttpResponseHeaderValidation {
    bool valid = false;
    std::size_t invalid_header_index = 0;
};

template <class Headers>
HttpResponseHeaderValidation validate_http_response_headers(const Headers& headers) {
    HttpResponseHeaderValidation result;
    std::vector<std::pair<std::string_view, std::size_t>> names;
    names.reserve(headers.size());
    for (std::size_t index = 0; index < headers.size(); ++index) {
        const auto& [name, value] = headers[index];
        if (!valid_http_response_header(name, value)) {
            result.invalid_header_index = index;
            return result;
        }
        if (!http_response_header_name_is(name, "set-cookie"))
            names.emplace_back(name, index);
    }

    result.invalid_header_index = headers.size();
    std::sort(names.begin(), names.end(), [](const auto& left, const auto& right) {
        if (http_response_header_names_less(left.first, right.first))
            return true;
        if (http_response_header_names_less(right.first, left.first))
            return false;
        return left.second < right.second;
    });
    for (std::size_t index = 1; index < names.size(); ++index) {
        if (!http_response_header_names_less(names[index - 1].first, names[index].first) &&
            !http_response_header_names_less(names[index].first, names[index - 1].first)) {
            result.invalid_header_index = std::min(result.invalid_header_index, names[index].second);
        }
    }
    if (result.invalid_header_index < headers.size())
        return result;
    result.valid = true;
    result.invalid_header_index = headers.size();
    return result;
}

}  // namespace vj::engine::cpp

#endif
