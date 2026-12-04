#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

inline std::optional<std::string> vj_decode_template_text(std::string_view raw, bool is_template = true,
                                                           std::size_t* error_offset = nullptr) {
    std::string decoded;
    decoded.reserve(raw.size());
    if (!is_template) {
        for (std::size_t i = 0; i < raw.size(); ++i) {
            char ch = raw[i];
            if (ch != '\\' || i + 1 == raw.size()) { decoded.push_back(ch); continue; }
            ch = raw[++i];
            if (ch == 'u' && i + 4 < raw.size()) {
                std::uint32_t codepoint = 0;
                bool valid = true;
                for (std::size_t j = i + 1; j <= i + 4; ++j) {
                    const char digit = raw[j];
                    const int value = digit >= '0' && digit <= '9' ? digit - '0' :
                        digit >= 'a' && digit <= 'f' ? digit - 'a' + 10 :
                        digit >= 'A' && digit <= 'F' ? digit - 'A' + 10 : -1;
                    if (value < 0) { valid = false; break; }
                    codepoint = codepoint * 16U + static_cast<std::uint32_t>(value);
                }
                if (valid) {
                    if (codepoint <= 0x7fU) decoded.push_back(static_cast<char>(codepoint));
                    else if (codepoint <= 0x7ffU) {
                        decoded.push_back(static_cast<char>(0xc0U | (codepoint >> 6)));
                        decoded.push_back(static_cast<char>(0x80U | (codepoint & 0x3fU)));
                    } else {
                        decoded.push_back(static_cast<char>(0xe0U | (codepoint >> 12)));
                        decoded.push_back(static_cast<char>(0x80U | ((codepoint >> 6) & 0x3fU)));
                        decoded.push_back(static_cast<char>(0x80U | (codepoint & 0x3fU)));
                    }
                    i += 4;
                    continue;
                }
            }
            switch (ch) {
                case 'n': ch = '\n'; break;
                case 'r': ch = '\r'; break;
                case 't': ch = '\t'; break;
                case '0': ch = '\0'; break;
                default: break;
            }
            decoded.push_back(ch);
        }
        return decoded;
    }
    for (std::size_t i = 0; i < raw.size(); ++i) {
        char ch = raw[i];
        if (ch != '\\') { decoded.push_back(ch); continue; }
        const std::size_t escape_start = i;
        const auto fail = [&]() -> std::optional<std::string> {
            if (error_offset) *error_offset = escape_start;
            return std::nullopt;
        };
        if (++i >= raw.size()) return fail();
        ch = raw[i];
        if (is_template && ((ch >= '1' && ch <= '9') ||
            (ch == '0' && i + 1 < raw.size() && raw[i + 1] >= '0' && raw[i + 1] <= '9')))
            return fail();
        if (ch == '\n') continue;
        if (ch == '\r') {
            if (i + 1 < raw.size() && raw[i + 1] == '\n') ++i;
            continue;
        }
        if ((is_template && ch == 'x') || ch == 'u') {
            const bool braced = is_template && ch == 'u' && i + 1 < raw.size() && raw[i + 1] == '{';
            if (braced) ++i;
            const std::size_t required = ch == 'x' ? 2 : 4;
            std::uint32_t codepoint = 0;
            std::size_t digits = 0;
            while (i + 1 < raw.size()) {
                const char next = raw[i + 1];
                if (braced && next == '}') break;
                if (!braced && digits == required) break;
                const int digit = next >= '0' && next <= '9' ? next - '0' :
                    next >= 'a' && next <= 'f' ? next - 'a' + 10 :
                    next >= 'A' && next <= 'F' ? next - 'A' + 10 : -1;
                if (digit < 0 || codepoint > 0x10ffffU / 16U) break;
                codepoint = codepoint * 16U + static_cast<std::uint32_t>(digit);
                ++i;
                ++digits;
            }
            if ((braced && (digits == 0 || i + 1 >= raw.size() || raw[i + 1] != '}')) ||
                (!braced && digits != required) || codepoint > 0x10ffffU) return fail();
            if (braced) ++i;
            if (ch == 'u' && codepoint >= 0xd800U && codepoint <= 0xdbffU &&
                i + 2 < raw.size() && raw[i + 1] == '\\' && raw[i + 2] == 'u') {
                std::uint32_t low = 0;
                std::size_t j = i + 3;
                const bool low_braced = j < raw.size() && raw[j] == '{';
                if (low_braced) ++j;
                std::size_t low_digits = 0;
                while (j < raw.size() && !(low_braced && raw[j] == '}') &&
                       (low_braced || low_digits < 4)) {
                    const char next = raw[j];
                    const int digit = next >= '0' && next <= '9' ? next - '0' :
                        next >= 'a' && next <= 'f' ? next - 'a' + 10 :
                        next >= 'A' && next <= 'F' ? next - 'A' + 10 : -1;
                    if (digit < 0 || low > 0x10ffffU / 16U) return fail();
                    low = low * 16U + static_cast<std::uint32_t>(digit);
                    ++j;
                    ++low_digits;
                }
                if ((low_braced && (!low_digits || j >= raw.size() || raw[j] != '}')) ||
                    (!low_braced && low_digits != 4)) return fail();
                if (low < 0xdc00U || low > 0xdfffU) return fail();
                codepoint = 0x10000U + ((codepoint - 0xd800U) << 10) + (low - 0xdc00U);
                i = low_braced ? j : j - 1;
            }
            if (codepoint >= 0xd800U && codepoint <= 0xdfffU) return fail();
            if (codepoint <= 0x7fU) decoded.push_back(static_cast<char>(codepoint));
            else if (codepoint <= 0x7ffU) {
                decoded.push_back(static_cast<char>(0xc0U | (codepoint >> 6)));
                decoded.push_back(static_cast<char>(0x80U | (codepoint & 0x3fU)));
            } else if (codepoint <= 0xffffU) {
                decoded.push_back(static_cast<char>(0xe0U | (codepoint >> 12)));
                decoded.push_back(static_cast<char>(0x80U | ((codepoint >> 6) & 0x3fU)));
                decoded.push_back(static_cast<char>(0x80U | (codepoint & 0x3fU)));
            } else {
                decoded.push_back(static_cast<char>(0xf0U | (codepoint >> 18)));
                decoded.push_back(static_cast<char>(0x80U | ((codepoint >> 12) & 0x3fU)));
                decoded.push_back(static_cast<char>(0x80U | ((codepoint >> 6) & 0x3fU)));
                decoded.push_back(static_cast<char>(0x80U | (codepoint & 0x3fU)));
            }
            continue;
        }
        switch (ch) {
            case 'n': ch = '\n'; break;
            case 'r': ch = '\r'; break;
            case 't': ch = '\t'; break;
            case 'b': ch = '\b'; break;
            case 'f': ch = '\f'; break;
            case 'v': ch = '\v'; break;
            case '0': ch = '\0'; break;
            default: break;
        }
        decoded.push_back(ch);
    }
    return decoded;
}
