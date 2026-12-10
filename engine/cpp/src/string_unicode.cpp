#include "vj/string_unicode.hpp"
#define UTF8PROC_STATIC
#include "../../../src/vendor/utf8proc/utf8proc.h"
#include <stdexcept>
#include <cstdint>
#include <limits>
#include <cstdlib>
namespace vj::engine::cpp {
namespace {
bool space(std::int32_t value) {
    return (value >= 9 && value <= 13) || value == 0x20 || value == 0x85 ||
        value == 0xa0 || value == 0x1680 || (value >= 0x2000 && value <= 0x200a) ||
        value == 0x2028 || value == 0x2029 || value == 0x202f || value == 0x205f || value == 0x3000;
}
std::size_t next(std::string_view text, std::size_t index, std::int32_t& scalar) {
    if (text.size() - index >= 3 &&
        static_cast<unsigned char>(text[index]) == 0xed &&
        static_cast<unsigned char>(text[index + 1]) >= 0xa0 &&
        static_cast<unsigned char>(text[index + 1]) <= 0xbf &&
        (static_cast<unsigned char>(text[index + 2]) & 0xc0) == 0x80) {
        const auto first = static_cast<unsigned char>(text[index]);
        const auto second = static_cast<unsigned char>(text[index + 1]);
        const auto third = static_cast<unsigned char>(text[index + 2]);
        scalar = static_cast<std::int32_t>(
            ((first & 0x0f) << 12) | ((second & 0x3f) << 6) | (third & 0x3f));
        return index + 3;
    }
    const auto remaining = text.size() - index;
    const auto length = utf8proc_iterate(reinterpret_cast<const utf8proc_uint8_t*>(text.data() + index),
        static_cast<utf8proc_ssize_t>(remaining > 4 ? 4 : remaining), &scalar);
    if (length <= 0) throw std::invalid_argument("C++ Unicode operation requires valid UTF-8");
    return index + static_cast<std::size_t>(length);
}
}
std::string unicode_simple_case(std::string_view text, bool upper) {
    std::string result;
    result.reserve(text.size());
    for (std::size_t index = 0; index < text.size();) {
        const auto begin = index;
        std::int32_t scalar = 0;
        index = next(text, index, scalar);
        if (scalar >= 0xd800 && scalar <= 0xdfff) {
            result.append(text.data() + begin, index - begin);
            continue;
        }
        utf8proc_uint8_t encoded[4]{};
        const auto length = utf8proc_encode_char(upper ? utf8proc_toupper(scalar) : utf8proc_tolower(scalar), encoded);
        if (length <= 0) throw std::invalid_argument("C++ Unicode case mapping produced an invalid scalar");
        result.append(reinterpret_cast<const char*>(encoded), static_cast<std::size_t>(length));
    }
    return result;
}
std::string unicode_normalize(std::string_view text, std::string_view form) {
    auto options = static_cast<utf8proc_option_t>(UTF8PROC_STABLE | UTF8PROC_COMPOSE);
    if (form == "NFD") options = static_cast<utf8proc_option_t>(UTF8PROC_STABLE | UTF8PROC_DECOMPOSE);
    else if (form == "NFKC") options = static_cast<utf8proc_option_t>(UTF8PROC_STABLE | UTF8PROC_COMPOSE | UTF8PROC_COMPAT);
    else if (form == "NFKD") options = static_cast<utf8proc_option_t>(UTF8PROC_STABLE | UTF8PROC_DECOMPOSE | UTF8PROC_COMPAT);
    std::string result;
    const auto normalize_segment = [&](std::string_view segment) {
        if (segment.empty()) return;
        utf8proc_uint8_t* mapped = nullptr;
        const auto length = utf8proc_map(
            reinterpret_cast<const utf8proc_uint8_t*>(segment.data()),
            static_cast<utf8proc_ssize_t>(segment.size()), &mapped, options);
        if (length < 0 || !mapped) {
            std::free(mapped);
            throw std::invalid_argument("C++ Unicode normalization requires valid UTF-8");
        }
        result.append(reinterpret_cast<const char*>(mapped), static_cast<std::size_t>(length));
        std::free(mapped);
    };
    std::size_t segment_begin = 0;
    for (std::size_t index = 0; index < text.size();) {
        const auto begin = index;
        std::int32_t scalar = 0;
        index = next(text, index, scalar);
        if (scalar >= 0xd800 && scalar <= 0xdfff) {
            normalize_segment(text.substr(segment_begin, begin - segment_begin));
            result.append(text.data() + begin, index - begin);
            segment_begin = index;
        }
    }
    normalize_segment(text.substr(segment_begin));
    return result;
}
std::string_view unicode_trim_space(std::string_view text) {
    bool ascii = true;
    for (const unsigned char byte : text) {
        if (byte >= 0x80) { ascii = false; break; }
    }
    if (ascii) {
        std::size_t start = 0, end = text.size();
        while (start < end && space(static_cast<std::int32_t>(static_cast<unsigned char>(text[start])))) ++start;
        while (end > start && space(static_cast<std::int32_t>(static_cast<unsigned char>(text[end - 1])))) --end;
        return text.substr(start, end - start);
    }
    std::size_t start = text.size(), end = text.size();
    for (std::size_t index = 0; index < text.size();) {
        const auto before = index;
        std::int32_t scalar = 0;
        index = next(text, index, scalar);
        if (!space(scalar)) {
            if (start == text.size()) start = before;
            end = index;
        }
    }
    return text.substr(start, end - start);
}
const char* string_unicode_version() noexcept { return utf8proc_unicode_version(); }
}
