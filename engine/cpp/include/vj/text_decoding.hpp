#pragma once

#include "simdutf.h"

#include <array>
#include <cstdint>
#include <cerrno>
#if !defined(_WIN32)
#include <iconv.h>
#endif
#include <optional>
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

#if !defined(_WIN32)
inline std::optional<std::string> decode_iconv_text(std::string_view bytes,
                                                    std::string_view charset) {
    std::string source(charset);
    iconv_t converter = iconv_open("UTF-8", source.c_str());
    if (converter == reinterpret_cast<iconv_t>(-1)) return std::nullopt;
    struct Close {
        iconv_t converter;
        ~Close() { iconv_close(converter); }
    } close{converter};

    std::string result;
    std::array<char, 4096> chunk{};
    auto* input = const_cast<char*>(bytes.data());
    auto input_left = bytes.size();
    while (input_left != 0) {
        auto* output = chunk.data();
        auto output_left = chunk.size();
        const auto status = iconv(converter, &input, &input_left, &output, &output_left);
        result.append(chunk.data(), chunk.size() - output_left);
        if (status != static_cast<std::size_t>(-1)) continue;
        if (errno == E2BIG) continue;
        if (errno == EILSEQ) {
            result.append("\xef\xbf\xbd");
            ++input;
            --input_left;
            iconv(converter, nullptr, nullptr, nullptr, nullptr);
            continue;
        }
        if (errno == EINVAL) {
            result.append("\xef\xbf\xbd");
            break;
        }
        return std::nullopt;
    }
    for (;;) {
        auto* output = chunk.data();
        auto output_left = chunk.size();
        const auto status = iconv(converter, nullptr, nullptr, &output, &output_left);
        result.append(chunk.data(), chunk.size() - output_left);
        if (status != static_cast<std::size_t>(-1)) break;
        if (errno != E2BIG) return std::nullopt;
    }
    if (result.starts_with("\xef\xbb\xbf")) result.erase(0, 3);
    return result;
}
#endif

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

inline std::optional<std::string> decodeEntityText(std::string_view bytes, std::string_view charset) {
    std::string normalized;
    for (const unsigned char byte : charset) {
        if (byte >= 'A' && byte <= 'Z') normalized.push_back(static_cast<char>(byte + 'a' - 'A'));
        else if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9'))
            normalized.push_back(static_cast<char>(byte));
    }
    if (normalized == "utf8" || normalized == "unicode11utf8")
        return decode_utf8_replacement(bytes, Utf8BomPolicy::RemoveInitial);
    const bool utf16 = normalized == "utf16" || normalized == "utf16le" ||
        normalized == "utf16be" || normalized == "ucs2" || normalized == "ucs2le";
    const bool latin1 = normalized == "latin1" || normalized == "iso88591" || normalized == "binary";
    const bool windows1252 = normalized == "windows1252" || normalized == "win1252" || normalized == "cp1252";
    if (!utf16 && !latin1 && !windows1252) {
#if !defined(_WIN32)
        return decode_iconv_text(bytes, charset);
#else
        return std::nullopt;
#endif
    }
    if (latin1) return decode_latin1_text(bytes);

    std::vector<char16_t> units;
    if (utf16) {
        bool bigEndian = normalized == "utf16be";
        if (normalized == "utf16") {
            if (bytes.starts_with("\xfe\xff")) bigEndian = true;
            else if (!bytes.starts_with("\xff\xfe")) {
                // Without a BOM, use the byte order indicated by ASCII-range
                // code units, with little-endian as the default on a tie.
                int asciiOrder = 0;
                for (std::size_t i = 0; i + 1 < bytes.size() && i < 128; i += 2) {
                    if (bytes[i] == 0 && static_cast<unsigned char>(bytes[i + 1]) < 0x80 && bytes[i + 1] != 0)
                        ++asciiOrder;
                    if (bytes[i + 1] == 0 && static_cast<unsigned char>(bytes[i]) < 0x80 && bytes[i] != 0)
                        --asciiOrder;
                }
                bigEndian = asciiOrder > 0;
            }
        }
        if (bytes.starts_with(bigEndian ? "\xfe\xff" : "\xff\xfe")) bytes.remove_prefix(2);
        units.reserve((bytes.size() + 1) / 2);
        for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
            const auto low = static_cast<unsigned char>(bytes[i + (bigEndian ? 1 : 0)]);
            const auto high = static_cast<unsigned char>(bytes[i + (bigEndian ? 0 : 1)]);
            units.push_back(static_cast<char16_t>(low | (high << 8)));
        }
        if (bytes.size() % 2 != 0) units.push_back(u'\ufffd');
    } else {
        constexpr std::array<char16_t, 32> windowsC1{
            0x20ac, 0xfffd, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021,
            0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0xfffd, 0x017d, 0xfffd,
            0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
            0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0xfffd, 0x017e, 0x0178,
        };
        units.reserve(bytes.size());
        for (const unsigned char byte : bytes)
            units.push_back(byte >= 0x80 && byte < 0xa0 ? windowsC1[byte - 0x80] : byte);
    }
    if (units.empty()) return std::string{};
    std::string result(units.size() * 3, '\0');
    result.resize(simdutf::convert_utf16_to_utf8_with_replacement(
        units.data(), units.size(), result.data()));
    return result;
}

}  // namespace vj::engine::cpp
