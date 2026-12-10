#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace vj::engine::cpp {

inline bool valid_json_wtf8(std::string_view text) noexcept {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
    std::size_t index = 0;
    while (index < text.size()) {
        const unsigned char lead = bytes[index++];
        if (lead <= 0x7f) continue;

        unsigned continuation_count = 0;
        std::uint32_t code_point = 0;
        if (lead >= 0xc2 && lead <= 0xdf) {
            continuation_count = 1;
            code_point = lead & 0x1f;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            continuation_count = 2;
            code_point = lead & 0x0f;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            continuation_count = 3;
            code_point = lead & 0x07;
        } else {
            return false;
        }

        if (continuation_count > text.size() - index) return false;
        for (unsigned count = 0; count < continuation_count; ++count) {
            const unsigned char next = bytes[index++];
            if ((next & 0xc0) != 0x80) return false;
            code_point = (code_point << 6) | (next & 0x3f);
        }
        if ((continuation_count == 2 && code_point < 0x800) ||
            (continuation_count == 3 && code_point < 0x10000) ||
            code_point > 0x10ffff) {
            return false;
        }
    }
    return true;
}

inline bool append_json_string(std::string_view value, std::string& output) {
    if (!valid_json_wtf8(value)) return false;

    constexpr char hex[] = "0123456789abcdef";
    output.push_back('"');
    std::size_t span_begin = 0;
    for (std::size_t index = 0; index < value.size(); ++index) {
        const auto byte = static_cast<unsigned char>(value[index]);
        if (byte == 0xed && index + 2 < value.size()) {
            const auto second = static_cast<unsigned char>(value[index + 1]);
            const auto third = static_cast<unsigned char>(value[index + 2]);
            if (second >= 0xa0 && second <= 0xbf && (third & 0xc0) == 0x80) {
                if (span_begin < index)
                    output.append(value.data() + span_begin, index - span_begin);
                const auto surrogate = static_cast<unsigned>(
                    ((byte & 0x0f) << 12) | ((second & 0x3f) << 6) | (third & 0x3f));
                output.append("\\u");
                output.push_back(hex[(surrogate >> 12) & 0x0f]);
                output.push_back(hex[(surrogate >> 8) & 0x0f]);
                output.push_back(hex[(surrogate >> 4) & 0x0f]);
                output.push_back(hex[surrogate & 0x0f]);
                index += 2;
                span_begin = index + 1;
                continue;
            }
        }
        std::string_view escape;
        switch (byte) {
        case '"': escape = "\\\""; break;
        case '\\': escape = "\\\\"; break;
        case '\b': escape = "\\b"; break;
        case '\f': escape = "\\f"; break;
        case '\n': escape = "\\n"; break;
        case '\r': escape = "\\r"; break;
        case '\t': escape = "\\t"; break;
        default: break;
        }

        if (!escape.empty()) {
            if (span_begin < index) output.append(value.data() + span_begin, index - span_begin);
            output.append(escape);
            span_begin = index + 1;
        } else if (byte < 0x20) {
            if (span_begin < index) output.append(value.data() + span_begin, index - span_begin);
            output.append("\\u00");
            output.push_back(hex[byte >> 4]);
            output.push_back(hex[byte & 0x0f]);
            span_begin = index + 1;
        }
    }
    if (span_begin < value.size()) output.append(value.data() + span_begin, value.size() - span_begin);
    output.push_back('"');
    return true;
}

} // namespace vj::engine::cpp
