#ifndef VJ_CPP_HTTP_RESPONSE_HEADERS_HPP
#define VJ_CPP_HTTP_RESPONSE_HEADERS_HPP

#include <cstddef>
#include <string_view>

namespace vj::engine::cpp {

inline bool http_response_header_name_is(std::string_view name,
    std::string_view lower_name) noexcept {
    if (name.size() != lower_name.size()) return false;
    for (std::size_t index = 0; index < name.size(); ++index) {
        auto byte = static_cast<unsigned char>(name[index]);
        if (byte >= 'A' && byte <= 'Z') byte += 'a' - 'A';
        if (byte != static_cast<unsigned char>(lower_name[index])) return false;
    }
    return true;
}

inline bool valid_http_response_header(std::string_view name,
    std::string_view value) noexcept {
    if (name.empty() || http_response_header_name_is(name, "content-length") ||
        http_response_header_name_is(name, "transfer-encoding")) {
        return false;
    }
    for (const unsigned char byte : name) {
        const bool alpha = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
        const bool digit = byte >= '0' && byte <= '9';
        const bool punctuation = std::string_view("!#$%&'*+-.^_`|~").find(byte) !=
            std::string_view::npos;
        if (!alpha && !digit && !punctuation) return false;
    }
    for (const unsigned char byte : value) {
        if (byte == 127 || (byte < 32 && byte != '\t')) return false;
    }
    return true;
}

struct HttpResponseHeaderValidation {
    bool valid = false;
    std::size_t invalid_header_index = 0;
};

template<class Headers>
HttpResponseHeaderValidation validate_http_response_headers(const Headers& headers) noexcept {
    HttpResponseHeaderValidation result;
    for (std::size_t index = 0; index < headers.size(); ++index) {
        const auto& [name, value] = headers[index];
        if (!valid_http_response_header(name, value)) {
            result.invalid_header_index = index;
            return result;
        }
    }
    result.valid = true;
    result.invalid_header_index = headers.size();
    return result;
}

} // namespace vj::engine::cpp

#endif
