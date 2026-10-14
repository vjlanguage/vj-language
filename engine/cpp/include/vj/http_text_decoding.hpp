#ifndef VJ_CPP_HTTP_TEXT_DECODING_HPP
#define VJ_CPP_HTTP_TEXT_DECODING_HPP
#include <algorithm>
#include <string>
#include <string_view>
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
// UTF-8 replacement decoding follows the Encoding Standard byte-state rules.
// Invalid prefixes emit U+FFFD; the offending byte is processed again. A
// truncated valid prefix emits one replacement. Preserve an initial BOM.
inline std::string http_utf8_text(std::string_view bytes) {
    // JSON and ordinary HTTP text in the product path is overwhelmingly
    // already valid UTF-8.  Preserve that representation with one bulk copy;
    // the slow state machine below is reserved for malformed input that needs
    // Encoding Standard replacement semantics.
    const auto first_non_ascii = std::find_if(bytes.begin(), bytes.end(), [](char byte) {
        return static_cast<unsigned char>(byte) >= 128;
    });
    if (first_non_ascii == bytes.end()) return std::string(bytes);
    bool valid = true;
    std::size_t valid_index = 0;
    while (valid_index < bytes.size()) {
        const auto first = static_cast<unsigned char>(bytes[valid_index++]);
        if (first < 128) continue;
        unsigned needed = 0;
        unsigned lower = 0x80, upper = 0xbf;
        if (first >= 0xc2 && first <= 0xdf) needed = 1;
        else if (first >= 0xe0 && first <= 0xef) {
            needed = 2;
            if (first == 0xe0) lower = 0xa0;
            if (first == 0xed) upper = 0x9f;
        } else if (first >= 0xf0 && first <= 0xf4) {
            needed = 3;
            if (first == 0xf0) lower = 0x90;
            if (first == 0xf4) upper = 0x8f;
        } else { valid = false; break; }
        for (unsigned continuation = 0; continuation < needed; ++continuation) {
            if (valid_index == bytes.size()) { valid = false; break; }
            const auto byte = static_cast<unsigned char>(bytes[valid_index++]);
            if (byte < lower || byte > upper) { valid = false; break; }
            lower = 0x80; upper = 0xbf;
        }
        if (!valid) break;
    }
    if (valid) return std::string(bytes);

    std::string result;
    result.reserve(bytes.size());
    std::size_t index = 0;
    const auto replacement = [&] { result.append("\xef\xbf\xbd", 3); };
    while (index < bytes.size()) {
        const auto first = static_cast<unsigned char>(bytes[index]);
        if (first < 128) { result.push_back(bytes[index++]); continue; }
        unsigned needed = 0;
        unsigned lower = 0x80, upper = 0xbf;
        if (first >= 0xc2 && first <= 0xdf) needed = 1;
        else if (first >= 0xe0 && first <= 0xef) {
            needed = 2;
            if (first == 0xe0) lower = 0xa0;
            if (first == 0xed) upper = 0x9f;
        } else if (first >= 0xf0 && first <= 0xf4) {
            needed = 3;
            if (first == 0xf0) lower = 0x90;
            if (first == 0xf4) upper = 0x8f;
        } else { replacement(); ++index; continue; }
        std::size_t next = index + 1;
        bool complete = true;
        for (unsigned continuation = 0; continuation < needed; ++continuation) {
            if (next == bytes.size()) { complete = false; break; }
            const auto byte = static_cast<unsigned char>(bytes[next]);
            if (byte < lower || byte > upper) { complete = false; break; }
            ++next;
            lower = 0x80; upper = 0xbf;
        }
        if (complete) result.append(bytes.substr(index, next - index));
        else replacement();
        index = next;
    }
    return result;
}
}
#endif
