#pragma once

#include <array>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>

namespace vj::engine::cpp {

inline std::optional<std::string> format_template_float(double value) {
    std::array<char, 64> buffer{};
    const auto converted = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    if (converted.ec != std::errc{}) return std::nullopt;
    std::string_view text(buffer.data(), static_cast<std::size_t>(converted.ptr - buffer.data()));
    if (text == "nan") return std::string("NaN");
    const auto marker = text.find_first_of("eE");
    if (marker == std::string_view::npos) return std::string(text);

    const bool negative = text.front() == '-';
    const auto mantissa = text.substr(negative ? 1 : 0, marker - (negative ? 1 : 0));
    const auto point = mantissa.find('.');
    const auto integer_digits = point == std::string_view::npos ? mantissa.size() : point;
    std::string digits;
    for (const char ch : mantissa) if (ch != '.') digits.push_back(ch);

    auto exponent = text.substr(marker + 1);
    const bool negative_exponent = !exponent.empty() && exponent.front() == '-';
    if (!exponent.empty() && (exponent.front() == '+' || exponent.front() == '-')) exponent.remove_prefix(1);
    int magnitude = 0;
    const auto parsed = std::from_chars(exponent.data(), exponent.data() + exponent.size(), magnitude);
    if (parsed.ec != std::errc{} || parsed.ptr != exponent.data() + exponent.size()) return std::nullopt;
    const int decimal = static_cast<int>(integer_digits) + (negative_exponent ? -magnitude : magnitude);

    std::string result = negative ? "-" : "";
    if (decimal <= 0) {
        result += "0.";
        result.append(static_cast<std::size_t>(-decimal), '0');
        result += digits;
    } else if (static_cast<std::size_t>(decimal) >= digits.size()) {
        result += digits;
        result.append(static_cast<std::size_t>(decimal) - digits.size(), '0');
    } else {
        result.append(digits, 0, static_cast<std::size_t>(decimal));
        result.push_back('.');
        result.append(digits, static_cast<std::size_t>(decimal));
    }
    return result;
}

} // namespace vj::engine::cpp
