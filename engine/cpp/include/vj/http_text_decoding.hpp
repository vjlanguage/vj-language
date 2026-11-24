#ifndef VJ_CPP_HTTP_TEXT_DECODING_HPP
#define VJ_CPP_HTTP_TEXT_DECODING_HPP
#include <unicode/utf8.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

#if U_ICU_VERSION_MAJOR_NUM < 60
#error "HTTP UTF-8 replacement decoding requires ICU 60 or newer"
#endif

namespace vj::engine::cpp {
// HTTP metadata octets map to U+0000..U+00FF. This preserves byte identity in
// Unicode Strings without changing the separate wire Bytes representation.
inline std::string http_latin1_text(std::string_view bytes) {
    std::string result;
    result.reserve(bytes.size());
    for (unsigned char byte : bytes) {
        if (byte < 128) result.push_back(static_cast<char>(byte));
        else {
            result.push_back(static_cast<char>(0xc0 | (byte >> 6)));
            result.push_back(static_cast<char>(0x80 | (byte & 0x3f)));
        }
    }
    return result;
}
// ICU's safe replacement macro uses the Unicode maximal-subpart behavior
// aligned with the W3C Encoding Standard since ICU 60. Preserve valid source
// bytes and replace only invalid subsequences. Match TextDecoder's default BOM
// handling by consuming a BOM only at the start of the complete text field.
inline std::string http_utf8_replacement(std::string_view bytes, bool strip_bom) {
    if (strip_bom && bytes.starts_with("\xef\xbb\xbf")) bytes.remove_prefix(3);
    std::string result;
    result.reserve(bytes.size());
    std::size_t index = 0;
    while (index < bytes.size()) {
        const auto* ascii_begin = bytes.data() + index;
        const auto* ascii_end = std::find_if(
            ascii_begin, bytes.data() + bytes.size(), [](char byte) {
                return static_cast<unsigned char>(byte) >= 0x80;
            });
        const auto ascii_size = static_cast<std::size_t>(ascii_end - ascii_begin);
        result.append(ascii_begin, ascii_size);
        index += ascii_size;
        if (index == bytes.size()) break;

        const auto window = static_cast<int32_t>(std::min<std::size_t>(
            U8_MAX_LENGTH, bytes.size() - index));
        const auto* input = reinterpret_cast<const std::uint8_t*>(bytes.data() + index);
        int32_t consumed = 0;
        UChar32 code_point = U_SENTINEL;
        U8_NEXT_OR_FFFD(input, consumed, window, code_point);
        if (code_point == 0xfffd) {
            result.append("\xef\xbf\xbd", 3);
        } else {
            result.append(bytes.substr(index, static_cast<std::size_t>(consumed)));
        }
        index += static_cast<std::size_t>(consumed);
    }
    return result;
}
inline std::string http_utf8_text(std::string_view bytes) {
    return http_utf8_replacement(bytes, true);
}
inline std::string http_utf8_metadata(std::string_view bytes) {
    return http_utf8_replacement(bytes, false);
}
}
#endif
