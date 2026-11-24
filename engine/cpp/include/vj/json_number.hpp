#pragma once

#include <charconv>
#include <cstddef>

namespace vj::engine::cpp {

inline std::to_chars_result format_json_float(double value, char* first, char* last) noexcept {
    auto result = std::to_chars(first, last, value, std::chars_format::general);
    if (result.ec != std::errc{}) return result;

    char* exponent = first;
    bool has_float_marker = false;
    for (; exponent != result.ptr; ++exponent) {
        if (*exponent == 'e' || *exponent == 'E') {
            const bool negative_exponent = exponent + 1 != result.ptr && exponent[1] == '-';
            char* exponent_digits = exponent + 1;
            if (exponent_digits != result.ptr && (*exponent_digits == '+' || *exponent_digits == '-'))
                ++exponent_digits;
            int exponent_value = 0;
            for (auto* digit = exponent_digits; digit != result.ptr; ++digit)
                exponent_value = exponent_value * 10 + (*digit - '0');
            if (negative_exponent) exponent_value = -exponent_value;

            if (exponent_value >= -5 && exponent_value <= 15) {
                char significant[32];
                std::size_t significant_count = 0;
                std::size_t integer_digits = 0;
                bool after_decimal = false;
                const bool negative_value = *first == '-';
                for (auto* current = first + (negative_value ? 1 : 0); current != exponent; ++current) {
                    if (*current == '.') {
                        after_decimal = true;
                        continue;
                    }
                    significant[significant_count++] = *current;
                    if (!after_decimal) ++integer_digits;
                }
                const auto decimal_position = static_cast<int>(integer_digits) + exponent_value;
                const auto sign_length = negative_value ? std::size_t{1} : std::size_t{0};
                const auto needed = sign_length + (decimal_position <= 0
                    ? std::size_t{2} + static_cast<std::size_t>(-decimal_position) + significant_count
                    : decimal_position >= static_cast<int>(significant_count)
                        ? static_cast<std::size_t>(decimal_position) + 2
                        : significant_count + 1);
                if (static_cast<std::size_t>(last - first) < needed)
                    return {last, std::errc::value_too_large};

                char* output = first;
                if (negative_value) *output++ = '-';
                if (decimal_position <= 0) {
                    *output++ = '0';
                    *output++ = '.';
                    for (int zero = 0; zero < -decimal_position; ++zero) *output++ = '0';
                    for (std::size_t index = 0; index < significant_count; ++index)
                        *output++ = significant[index];
                } else if (decimal_position >= static_cast<int>(significant_count)) {
                    for (std::size_t index = 0; index < significant_count; ++index)
                        *output++ = significant[index];
                    for (int zero = static_cast<int>(significant_count); zero < decimal_position; ++zero)
                        *output++ = '0';
                    *output++ = '.';
                    *output++ = '0';
                } else {
                    for (int index = 0; index < decimal_position; ++index)
                        *output++ = significant[static_cast<std::size_t>(index)];
                    *output++ = '.';
                    for (std::size_t index = static_cast<std::size_t>(decimal_position);
                         index < significant_count; ++index)
                        *output++ = significant[index];
                }
                return {output, {}};
            }

            char* digits = exponent + 1;
            if (digits != result.ptr && (*digits == '+' || *digits == '-')) ++digits;
            char* first_digit = digits;
            while (first_digit < result.ptr && result.ptr - first_digit > 1 && *first_digit == '0')
                ++first_digit;
            if (digits != first_digit) {
                char* destination = digits;
                for (auto* source = first_digit; source != result.ptr; ++source, ++destination)
                    *destination = *source;
                result.ptr = destination;
            }
            has_float_marker = true;
            break;
        }
        if (*exponent == '.') has_float_marker = true;
    }
    if (has_float_marker) return result;
    if (last - result.ptr < 2) return {last, std::errc::value_too_large};
    *result.ptr++ = '.';
    *result.ptr++ = '0';
    return result;
}

} // namespace vj::engine::cpp
