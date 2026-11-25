#pragma once

#include "simdutf.h"

#include <string>
#include <string_view>
#include <vector>

namespace vj::engine::cpp {

enum class Utf8BomPolicy {
    Preserve,
    RemoveInitial,
};

inline std::string decode_latin1_text(std::string_view bytes) {
    std::string result;
    result.reserve(bytes.size());
    for (unsigned char byte : bytes) {
        if (byte < 0x80) {
            result.push_back(static_cast<char>(byte));
        } else {
            result.push_back(static_cast<char>(0xc0 | (byte >> 6)));
            result.push_back(static_cast<char>(0x80 | (byte & 0x3f)));
        }
    }
    return result;
}

// simdutf implements Unicode maximal-subpart replacement, matching the
// WHATWG UTF-8 decoder. Keep BOM handling at this boundary because body text
// and URL/form decoding have different caller contracts.
inline std::string decode_utf8_replacement(std::string_view bytes,
                                           Utf8BomPolicy bom_policy = Utf8BomPolicy::Preserve) {
    if (bom_policy == Utf8BomPolicy::RemoveInitial && bytes.starts_with("\xef\xbb\xbf")) {
        bytes.remove_prefix(3);
    }

    if (bytes.empty())
        return {};
    if (simdutf::validate_utf8(bytes.data(), bytes.size()))
        return std::string(bytes);

    const auto locations = simdutf::utf16_length_from_utf8_with_replacement(
        bytes.data(), bytes.size());
    std::vector<char16_t> utf16(locations.count);
    const auto utf16_length =
        simdutf::convert_utf8_to_utf16_with_replacement(
            bytes.data(), bytes.size(), utf16.data(), locations);
    utf16.resize(utf16_length);
    const auto utf8_length = simdutf::utf8_length_from_utf16(utf16.data(), utf16.size());
    std::string result(utf8_length, '\0');
    const auto written = simdutf::convert_utf16_to_utf8(utf16.data(), utf16.size(), result.data());
    result.resize(written);
    return result;
}

}  // namespace vj::engine::cpp
