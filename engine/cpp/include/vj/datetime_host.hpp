#ifndef VJ_CPP_DATETIME_HOST_HPP
#define VJ_CPP_DATETIME_HOST_HPP
#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"
#include <bit>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vj::engine::cpp {
[[nodiscard]] inline bool supported_utc_datetime_directive(char directive) noexcept {
    return std::string_view("aAbBcCdDeFgGhHIjklmMnprRsStTuUVwWxXyYZzP%s%").find(directive) !=
        std::string_view::npos;
}

[[nodiscard]] inline bool supported_utc_datetime_locale_directive(
    char modifier, char directive) noexcept {
    if (modifier == 'E') return std::string_view("cCxXyY").find(directive) != std::string_view::npos;
    if (modifier == 'O') return std::string_view("deHImMSuUVwWy").find(directive) != std::string_view::npos;
    return false;
}

[[nodiscard]] inline bool has_unsupported_utc_datetime_parse_directive(
    std::string_view format) noexcept {
    for (std::size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') continue;
        if (++i == format.size()) return true;
        if (format[i] == '%') continue;
        while (format[i] == ':' || format[i] == '#' || format[i] == '-' ||
            format[i] == '_' || format[i] == '^' || format[i] == '0' ||
            format[i] == '.' || (format[i] >= '0' && format[i] <= '9')) {
            if (++i == format.size()) return true;
        }
        if (std::string_view("zZjUWGgVsP").find(format[i]) != std::string_view::npos) return true;
    }
    return false;
}

[[nodiscard]] inline bool normalize_utc_datetime_locale_directives(
    std::string_view format, std::string& normalized, std::string& error) {
    normalized.clear();
    normalized.reserve(format.size());
    for (std::size_t i = 0; i < format.size();) {
        if (format[i] != '%' || i + 1 == format.size()) {
            normalized.push_back(format[i++]);
            continue;
        }
        if (format[i + 1] == 'E' || format[i + 1] == 'O') {
            if (i + 2 == format.size() ||
                !supported_utc_datetime_locale_directive(format[i + 1], format[i + 2])) {
                error = "UTC date-time format uses an unsupported directive";
                return false;
            }
            normalized.push_back('%');
            normalized.push_back(format[i + 2]);
            i += 3;
            continue;
        }
        normalized.append(format.substr(i, 2));
        i += 2;
    }
    return true;
}

[[nodiscard]] inline bool expand_utc_datetime_format(std::int64_t seconds,
    std::string_view format, std::string& expanded, std::string& error,
    std::optional<std::int64_t> calendar_year = std::nullopt) {
    std::string normalized_format;
    if (!normalize_utc_datetime_locale_directives(format, normalized_format, error)) return false;
    format = normalized_format;
    expanded.clear();
    expanded.reserve(format.size());
    auto utc_seconds_of_day = seconds % 86400;
    if (utc_seconds_of_day < 0) utc_seconds_of_day += 86400;
    const auto utc_hour = utc_seconds_of_day / 3600;
    for (std::size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') {
            expanded.push_back(format[i]);
            continue;
        }
        const auto directive_start = i++;
        if (i == format.size()) {
            error = "UTC date-time format uses an unsupported directive";
            return false;
        }
        if (format[i] == '%') {
            expanded.append("%%");
            continue;
        }
        bool has_modifier = false;
        std::size_t colon_count = 0;
        while (format[i] == ':' || format[i] == '#' || format[i] == '-' ||
            format[i] == '_' || format[i] == '^' || format[i] == '0' ||
            format[i] == '.' || (format[i] >= '0' && format[i] <= '9')) {
            has_modifier = true;
            colon_count += format[i] == ':';
            if (++i == format.size()) {
                error = "UTC date-time format uses an unsupported directive";
                return false;
            }
        }
        if (format[i] == 'f' || format[i] == '+') {
            error = "UTC date-time format uses an unsupported directive";
            return false;
        }
        if (format[i] == 'P' || format[i] == 's') {
            if (has_modifier) {
                error = "UTC date-time format uses an unsupported directive";
                return false;
            }
            if (format[i] == 'P') expanded.append(utc_hour < 12 ? "am" : "pm");
            else expanded.append(std::to_string(seconds));
            continue;
        }
        if (format[i] == 'Z') {
            if (has_modifier) {
                error = "UTC date-time format uses an unsupported directive";
                return false;
            }
            expanded.append("UTC");
            continue;
        }
        if (format[i] == 'z') {
            if (!has_modifier) expanded.append("+0000");
            else if (colon_count == 1 && colon_count == i - directive_start - 1)
                expanded.append("+00:00");
            else if (colon_count == 2 && colon_count == i - directive_start - 1)
                expanded.append("+00:00:00");
            else if (colon_count == 3 && colon_count == i - directive_start - 1)
                expanded.append("+00");
            else {
                error = "UTC date-time format uses an unsupported directive";
                return false;
            }
            continue;
        }
        if (format[i] == 'Y' && !has_modifier && calendar_year &&
            (*calendar_year < 0 || *calendar_year > 9999)) {
            const auto magnitude = *calendar_year < 0 ? -*calendar_year : *calendar_year;
            if (*calendar_year < 0) expanded.push_back('-');
            else expanded.push_back('+');
            const auto digits = std::to_string(magnitude);
            if (digits.size() < 4) expanded.append(4 - digits.size(), '0');
            expanded.append(digits);
            continue;
        }
        if (!supported_utc_datetime_directive(format[i])) {
            error = "UTC date-time format uses an unsupported directive";
            return false;
        }
        if (has_modifier) {
            const auto modifiers = format.substr(directive_start + 1, i - directive_start - 1);
            if (modifiers != "-" && modifiers != "_" && modifiers != "0") {
                error = "UTC date-time format uses an unsupported directive";
                return false;
            }
        }
        expanded.append(format.substr(directive_start, i - directive_start + 1));
    }
    return true;
}

enum class UtcYearParseResult { NotApplicable, Invalid, Parsed };

[[nodiscard]] inline UtcYearParseResult parse_utc_year_field(
    std::string_view text, std::string_view format, std::tm& calendar) {
    std::size_t year_start = std::string_view::npos;
    std::size_t year_end = std::string_view::npos;
    std::size_t year_fields = 0;
    for (std::size_t i = 0; i < format.size();) {
        if (format[i] != '%') { ++i; continue; }
        const auto directive_start = i++;
        if (i == format.size()) return UtcYearParseResult::NotApplicable;
        if (format[i] == '%') { ++i; continue; }
        while (format[i] == ':' || format[i] == '#' || format[i] == '-' ||
            format[i] == '_' || format[i] == '^' || format[i] == '0' ||
            format[i] == '.' || (format[i] >= '0' && format[i] <= '9')) {
            if (++i == format.size()) return UtcYearParseResult::NotApplicable;
        }
        if (format[i] == 'E' || format[i] == 'O') {
            if (++i == format.size()) return UtcYearParseResult::NotApplicable;
        }
        if (format[i] == 'Y') {
            ++year_fields;
            year_start = directive_start;
            year_end = i + 1;
        }
        ++i;
    }
    if (year_fields != 1 || year_start == std::string_view::npos)
        return UtcYearParseResult::NotApplicable;

    const auto prefix_format = format.substr(0, year_start);
    const auto suffix_format = format.substr(year_end);
    std::size_t input_position = 0;
    if (!prefix_format.empty()) {
        std::istringstream prefix{std::string(text)};
        prefix.imbue(std::locale::classic());
        const std::string prefix_owned(prefix_format);
        prefix >> std::noskipws >> std::get_time(&calendar, prefix_owned.c_str());
        if (prefix.fail()) return UtcYearParseResult::Invalid;
        const auto position = prefix.tellg();
        if (position < 0) return UtcYearParseResult::Invalid;
        input_position = static_cast<std::size_t>(position);
    }

    if (input_position >= text.size()) return UtcYearParseResult::Invalid;
    bool negative = false;
    bool signed_year = false;
    if (text[input_position] == '+' || text[input_position] == '-') {
        signed_year = true;
        negative = text[input_position] == '-';
        ++input_position;
    }
    std::int64_t year = 0;
    std::size_t digits = 0;
    while (input_position < text.size() && text[input_position] >= '0' &&
        text[input_position] <= '9' && digits < 5) {
        year = year * 10 + (text[input_position] - '0');
        ++input_position;
        ++digits;
    }
    if (digits == 0 || (!signed_year && digits > 4) ||
        (input_position < text.size() && text[input_position] >= '0' && text[input_position] <= '9'))
        return UtcYearParseResult::Invalid;
    if (negative) year = -year;
    if (year < -32767 || year > 32767) return UtcYearParseResult::Invalid;

    if (suffix_format.empty()) {
        if (input_position != text.size()) return UtcYearParseResult::Invalid;
    } else {
        std::istringstream suffix{std::string(text.substr(input_position))};
        suffix.imbue(std::locale::classic());
        const std::string suffix_owned(suffix_format);
        suffix >> std::noskipws >> std::get_time(&calendar, suffix_owned.c_str());
        if (suffix.fail() || suffix.peek() != std::char_traits<char>::eof())
            return UtcYearParseResult::Invalid;
    }
    calendar.tm_year = static_cast<int>(year - 1900);
    return UtcYearParseResult::Parsed;
}

[[nodiscard]] inline bool format_datetime_utc(std::int64_t seconds,
    std::string_view format, std::string& output, std::string& error) {
    error.clear();
    if (format.find('\0') != std::string_view::npos) {
        error = "UTC date-time format contains NUL";
        return false;
    }
    std::string expanded_format;
    if (!expand_utc_datetime_format(seconds, format, expanded_format, error)) return false;
    if (!std::in_range<std::time_t>(seconds)) {
        error = "UTC timestamp is outside the supported calendar range";
        return false;
    }
    using namespace std::chrono;
    const auto first_supported_day = sys_days{year{-32767}/January/1};
    const auto last_supported_day = sys_days{year{32767}/December/31};
    const auto first_supported_second = duration_cast<std::chrono::seconds>(
        first_supported_day.time_since_epoch()).count();
    const auto last_supported_second = duration_cast<std::chrono::seconds>(
        last_supported_day.time_since_epoch()).count() + 86399;
    if (seconds < first_supported_second || seconds > last_supported_second) {
        error = "UTC timestamp is outside the supported calendar range";
        return false;
    }
    const auto timestamp = static_cast<std::time_t>(seconds);
    std::tm calendar{};
#if defined(_WIN32)
    if (gmtime_s(&calendar, &timestamp) != 0) {
#else
    if (!gmtime_r(&timestamp, &calendar)) {
#endif
        error = "UTC timestamp conversion failed";
        return false;
    }
    const auto calendar_year = static_cast<std::int64_t>(calendar.tm_year) + 1900;
    if (calendar_year < -32767 || calendar_year > 32767) {
        error = "UTC timestamp is outside the supported calendar range";
        return false;
    }
    if ((calendar_year < 0 || calendar_year > 9999) &&
        !expand_utc_datetime_format(seconds, format, expanded_format, error, calendar_year)) return false;
    if (format.empty()) {
        output.clear();
        return true;
    }
    std::vector<char> buffer(128);
    for (;;) {
        const auto length = std::strftime(buffer.data(), buffer.size(), expanded_format.c_str(), &calendar);
        if (length) {
            output.assign(buffer.data(), length);
            return true;
        }
        if (buffer.size() == 65536) {
            error = "UTC format is invalid or exceeds the output limit";
            return false;
        }
        buffer.resize(buffer.size() * 2);
    }
}

[[nodiscard]] inline std::optional<std::int64_t> parse_datetime_utc(
    std::string_view text, std::string_view format) {
    if (text.empty() || format.empty() || text.find('\0') != std::string_view::npos ||
        format.find('\0') != std::string_view::npos) return std::nullopt;
    std::string normalized_format;
    std::string error;
    if (!normalize_utc_datetime_locale_directives(format, normalized_format, error)) return std::nullopt;
    format = normalized_format;
    std::string validation_output;
    if (!expand_utc_datetime_format(0, format, validation_output, error)) return std::nullopt;
    // Reject directives whose parsed fields are not represented by this API.
    // Scan through modifiers so timezone forms such as %:z cannot fall
    // through to implementation-specific std::get_time behavior.
    if (has_unsupported_utc_datetime_parse_directive(format)) return std::nullopt;
    std::tm calendar{}; calendar.tm_year = 70; calendar.tm_mday = 1;
    const auto parsed_year = parse_utc_year_field(text, format, calendar);
    if (parsed_year == UtcYearParseResult::Invalid) return std::nullopt;
    if (parsed_year == UtcYearParseResult::NotApplicable) {
        std::istringstream input{std::string(text)}; input.imbue(std::locale::classic());
        const std::string owned_format(format);
        input >> std::noskipws >> std::get_time(&calendar, owned_format.c_str());
        if (input.fail() || input.peek() != std::char_traits<char>::eof()) return std::nullopt;
    }
    const auto year_number = static_cast<std::int64_t>(calendar.tm_year) + 1900;
    if (year_number < -32767 || year_number > 32767 || calendar.tm_mon < 0 || calendar.tm_mon > 11 ||
        calendar.tm_mday < 1 || calendar.tm_mday > 31 || calendar.tm_hour < 0 || calendar.tm_hour > 23 ||
        calendar.tm_min < 0 || calendar.tm_min > 59 || calendar.tm_sec < 0 || calendar.tm_sec > 59) return std::nullopt;
    using namespace std::chrono;
    const year_month_day date{year{static_cast<int>(year_number)},
        month{static_cast<unsigned>(calendar.tm_mon + 1)}, day{static_cast<unsigned>(calendar.tm_mday)}};
    if (!date.ok()) return std::nullopt;
    const std::int64_t seconds = static_cast<std::int64_t>(sys_days{date}.time_since_epoch().count()) * 86400 +
        calendar.tm_hour * 3600 + calendar.tm_min * 60 + calendar.tm_sec;
    return seconds;
}

[[nodiscard]] inline VjStatus call_datetime_host(ValueStore& values,
    VJCompilerHostIdentity identity, std::uint32_t result_type,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    error.clear();
    const auto fail = [&](const char* message) { error = message; return VJ_STATUS_FAILED; };
    const auto* contract = vj_compiler_host_contract(identity);
    if (!contract || contract->module != vj_datetime_host_module || arguments.size() != 2 ||
        result_type != static_cast<std::uint32_t>(contract->result))
        return fail("C++ date-time host identity, result, or argument mismatch");
    const auto format = values.string_view(arguments[1], error);
    if (!format) return VJ_STATUS_FAILED;
    if (identity == VJCompilerHostIdentity::DatetimeFormatUtc) {
        if (arguments[0].tag != VJ_VALUE_INT || arguments[0].auxiliary != 0)
            return fail("C++ UTC formatting requires an integer timestamp");
        const auto seconds = std::bit_cast<std::int64_t>(arguments[0].payload);
        std::string output;
        if (!format_datetime_utc(seconds, *format, output, error)) return VJ_STATUS_FAILED;
        const auto value = values.make_string(output, error);
        if (!value) return VJ_STATUS_FAILED;
        result = *value; return VJ_STATUS_OK;
    }
    const auto text = values.string_view(arguments[0], error);
    if (!text) return VJ_STATUS_FAILED;
    const auto seconds = parse_datetime_utc(*text, *format);
    if (!seconds) {
        result = {VJ_VALUE_NULL, 0, 0};
        return VJ_STATUS_OK;
    }
    const auto value = values.make_optional_scalar(ValueKind::Int,
        {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(*seconds)}, error);
    if (!value) return VJ_STATUS_FAILED;
    result = *value; return VJ_STATUS_OK;
}
} // namespace vj::engine::cpp
#endif
