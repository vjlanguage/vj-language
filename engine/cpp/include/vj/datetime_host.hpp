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
[[nodiscard]] inline bool format_datetime_utc(std::int64_t seconds,
    std::string_view format, std::string& output, std::string& error) {
    error.clear();
    if (format.find('\0') != std::string_view::npos) {
        error = "UTC date-time format contains NUL";
        return false;
    }
    if (!std::in_range<std::time_t>(seconds)) {
        error = "UTC timestamp is outside the platform range";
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
    if (format.empty()) {
        output.clear();
        return true;
    }
    const std::string owned_format(format);
    std::vector<char> buffer(128);
    for (;;) {
        const auto length = std::strftime(buffer.data(), buffer.size(), owned_format.c_str(), &calendar);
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
    // UTC parsing never silently discards an explicit timezone directive.
    for (std::size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') continue;
        if (++i == format.size()) return std::nullopt;
        if (format[i] == 'E' || format[i] == 'O') {
            if (++i == format.size()) return std::nullopt;
        }
        // get_time can populate ordinal/week fields without resolving a
        // complete month/day. Never silently ignore those representations.
        if (std::string_view("zZjUWGgVs").find(format[i]) != std::string_view::npos) return std::nullopt;
    }
    std::tm calendar{}; calendar.tm_year = 70; calendar.tm_mday = 1;
    std::istringstream input{std::string(text)}; input.imbue(std::locale::classic());
    const std::string owned_format(format);
    input >> std::noskipws >> std::get_time(&calendar, owned_format.c_str());
    if (input.fail() || input.peek() != std::char_traits<char>::eof()) return std::nullopt;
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
