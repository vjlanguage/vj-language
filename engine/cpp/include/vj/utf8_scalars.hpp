#ifndef VJ_CPP_UTF8_SCALARS_HPP
#define VJ_CPP_UTF8_SCALARS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace vj::engine::cpp {
// Validate UTF-8 and count Unicode scalar values, not grapheme clusters.
// Reject overlong encodings, surrogates, truncation and values above U+10FFFF.
inline std::optional<std::size_t> utf8_count(std::string_view text, bool allow_surrogates) {
    std::size_t index = 0;
    std::size_t count = 0;
    while (index < text.size()) {
        ++count;
        const auto first = static_cast<unsigned char>(text[index++]);
        if (first < 0x80) continue;
        unsigned remaining = 0;
        std::uint32_t codepoint = 0;
        std::uint32_t minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) {
            remaining = 1; codepoint = first & 0x1f; minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            remaining = 2; codepoint = first & 0x0f; minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            remaining = 3; codepoint = first & 0x07; minimum = 0x10000;
        } else return std::nullopt;
        if (remaining > text.size() - index) return std::nullopt;
        while (remaining-- != 0) {
            const auto next = static_cast<unsigned char>(text[index++]);
            if ((next & 0xc0) != 0x80) return std::nullopt;
            codepoint = (codepoint << 6) | (next & 0x3f);
        }
        if (codepoint < minimum || codepoint > 0x10ffff ||
            (!allow_surrogates && codepoint >= 0xd800 && codepoint <= 0xdfff)) return std::nullopt;
    }
    return count;
}

inline std::optional<std::size_t> utf8_scalar_count(std::string_view text) {
    return utf8_count(text, false);
}

inline std::optional<std::size_t> utf8_wtf8_count(std::string_view text) {
    return utf8_count(text, true);
}

inline bool valid_utf8(std::string_view text) {
    return utf8_scalar_count(text).has_value();
}

inline bool valid_wtf8(std::string_view text) {
    return utf8_wtf8_count(text).has_value();
}

// Return the byte offset of a scalar boundary. Validate the entire input even
// when the requested position is zero; malformed suffixes cannot escape checking.
inline std::optional<std::size_t> utf8_scalar_offset(std::string_view text,
                                                       std::size_t position) {
    const auto count = utf8_scalar_count(text);
    if (!count || position > *count) return std::nullopt;
    std::size_t offset = 0;
    for (std::size_t scalar = 0; scalar < position; ++scalar) {
        const auto first = static_cast<unsigned char>(text[offset]);
        offset += first < 0x80 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    }
    return offset;
}

inline std::optional<std::size_t> utf8_wtf8_offset(std::string_view text,
                                                     std::size_t position) {
    const auto count = utf8_wtf8_count(text);
    if (!count || position > *count) return std::nullopt;
    std::size_t offset = 0;
    for (std::size_t unit = 0; unit < position; ++unit) {
        const auto first = static_cast<unsigned char>(text[offset]);
        offset += first < 0x80 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    }
    return offset;
}

} // namespace vj::engine::cpp
#endif
