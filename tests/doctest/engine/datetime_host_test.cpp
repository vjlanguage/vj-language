#include "doctest/doctest.h"

#include "vj/datetime_host.hpp"

#include <limits>

using namespace vj::engine::cpp;

TEST_CASE("UTC date-time parser preflight rejects unsupported fields after modifiers") {
    CHECK(has_unsupported_utc_datetime_parse_directive("%z"));
    CHECK(has_unsupported_utc_datetime_parse_directive("%:z"));
    CHECK(has_unsupported_utc_datetime_parse_directive("%::z"));
    CHECK(has_unsupported_utc_datetime_parse_directive("%:::z"));
    CHECK(has_unsupported_utc_datetime_parse_directive("%::Z"));
    CHECK_FALSE(has_unsupported_utc_datetime_parse_directive("%%z"));
    CHECK_FALSE(has_unsupported_utc_datetime_parse_directive("%Y-%m-%d %H:%M:%S"));
}

TEST_CASE("UTC date-time hosts parse format and reject invalid inputs") {
    ValueStore values;
    std::string error;
    VjValue result{};
    using I = VJCompilerHostIdentity;
    const auto text = [&](std::string_view value) {
        auto created = values.make_string(value, error);
        REQUIRE(created.has_value());
        return *created;
    };
    const auto parse = [&](std::string_view input, std::string_view format) {
        const VjValue args[]{text(input), text(format)};
        REQUIRE(call_datetime_host(values, I::DatetimeParseUtc,
            static_cast<std::uint32_t>(VJCompilerHostType::NullableInt), args, result, error) == VJ_STATUS_OK);
        return values.optional_scalar_value(ValueKind::Int, result, error);
    };
    const auto exact = [&](std::string_view input, std::string_view format, std::int64_t expected) {
        const auto value = parse(input, format);
        REQUIRE(value.has_value());
        CHECK(value->tag == VJ_VALUE_INT);
        CHECK(std::bit_cast<std::int64_t>(value->payload) == expected);
    };
    const auto expect_null = [&](std::string_view input, std::string_view format) {
        const auto value = parse(input, format);
        REQUIRE(value.has_value());
        CHECK(value->tag == VJ_VALUE_NULL);
    };
    exact("1970-01-01 00:00:00", "%Y-%m-%d %H:%M:%S", 0);
    exact("1969-12-31 23:59:59", "%Y-%m-%d %H:%M:%S", -1);
    exact("2000-02-29", "%Y-%m-%d", 951782400);
    exact("2024-02-29", "%Y-%m-%d", 1709164800);
    exact("1971", "%Y", 31536000);
    exact("+32767-01-01", "%Y-%m-%d", 971859427200);
    exact("-32767-01-01", "%Y-%m-%d", -1096193779200);
    for (const auto input : {"+32768-01-01", "-32768-01-01"})
        expect_null(input, "%Y-%m-%d");
    exact("2025-06-15", "%EY-%Om-%Od", 1749945600);
    expect_null("2025", "%Eq");
    expect_null("2025", "%Q");
    for (const auto input : {"2023-02-29", "1900-02-29", "2024-02-30", "2024-13-01", "2024-01-00", "2024-01-01x", ""}) {
        const auto value = parse(input, "%Y-%m-%d");
        REQUIRE(value.has_value());
        CHECK(value->tag == VJ_VALUE_NULL);
    }
    for (const auto input : {"2024-01-01 24:00:00", "2024-01-01 12:60:00", "2024-01-01 12:00:60"}) {
        const auto value = parse(input, "%Y-%m-%d %H:%M:%S");
        REQUIRE(value.has_value());
        CHECK(value->tag == VJ_VALUE_NULL);
    }
    expect_null(std::string_view("1970-01-01\0tail", 15), "%Y-%m-%d");
    expect_null("1970-01-01", "");
    expect_null("+0000", "%z");
    expect_null("2024-060", "%Y-%j");
    expect_null("2024-09", "%Y-%U");
    expect_null("2024-09", "%Y-%W");
    expect_null("2024-09-4", "%G-%V-%u");
    expect_null("1970-01-01 00:00:00.5", "%Y-%m-%d %H:%M:%S.%f");
    expect_null("1970-01-01 00:00:00.500", "%Y-%m-%d %H:%M:%S%.3f");
    expect_null("1970-01-01 00:00:00+09:00", "%Y-%m-%d %H:%M:%S%:z");
    expect_null("1970-01-01 00:00:00+09", "%Y-%m-%d %H:%M:%S%:::z");
    expect_null("1970-01-01T09:00:00+09:00", "%+");

    const auto format = [&](std::int64_t timestamp, std::string_view pattern) {
        const VjValue args[]{{VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(timestamp)}, text(pattern)};
        REQUIRE(call_datetime_host(values, I::DatetimeFormatUtc,
            static_cast<std::uint32_t>(VJCompilerHostType::String), args, result, error) == VJ_STATUS_OK);
        const auto output = values.string_view(result, error);
        REQUIRE(output.has_value());
        return std::string(*output);
    };
    CHECK(format(0, "%Y-%m-%d %H:%M:%S") == "1970-01-01 00:00:00");
    CHECK(format(-1, "%Y-%m-%d %H:%M:%S") == "1969-12-31 23:59:59");
    CHECK(format(951782400, "%Y-%m-%d") == "2000-02-29");
    CHECK(format(1750000000, "%Ec") == "Sun Jun 15 15:06:40 2025");
    CHECK(format(1750000000, "%EY-%Om-%Od") == "2025-06-15");
    CHECK(format(0, "%-d") == "1");
    CHECK(format(0, "%_d") == " 1");
    CHECK(format(0, "%0d") == "01");
    CHECK(format(0, "%z") == "+0000");
    CHECK(format(0, "%s") == "0");
    CHECK(format(-1, "%s") == "-1");
    CHECK(format(0, "%P") == "am");
    CHECK(format(-1, "%P") == "pm");
    CHECK(format(43200, "%P") == "pm");
    CHECK(format(971859427200, "%Y-%m-%d") == "+32767-01-01");
    CHECK(format(-1096193779200, "%Y-%m-%d") == "-32767-01-01");
    const VjValue calendar_year_outside_range[]{
        {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(std::int64_t{971890963200})}, text("%Y")};
    CHECK(call_datetime_host(values, I::DatetimeFormatUtc,
        static_cast<std::uint32_t>(VJCompilerHostType::String), calendar_year_outside_range,
        result, error) == VJ_STATUS_FAILED);
    CHECK(error == "UTC timestamp is outside the supported calendar range");
    for (const auto timestamp : {std::numeric_limits<std::int64_t>::min(),
            std::numeric_limits<std::int64_t>::max()}) {
        const VjValue out_of_calendar_range[]{
            {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(timestamp)}, text("%Y")};
        CHECK(call_datetime_host(values, I::DatetimeFormatUtc,
            static_cast<std::uint32_t>(VJCompilerHostType::String), out_of_calendar_range,
            result, error) == VJ_STATUS_FAILED);
        CHECK(error == "UTC timestamp is outside the supported calendar range");
    }
    const VjValue invalid_format_and_timestamp[]{
        {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())}, text("%Q")};
    CHECK(call_datetime_host(values, I::DatetimeFormatUtc,
        static_cast<std::uint32_t>(VJCompilerHostType::String), invalid_format_and_timestamp,
        result, error) == VJ_STATUS_FAILED);
    CHECK(error == "UTC date-time format uses an unsupported directive");
    CHECK(format(0, "%:z") == "+00:00");
    CHECK(format(0, "%::z") == "+00:00:00");
    CHECK(format(0, "%:::z") == "+00");
    CHECK(format(0, "%Z") == "UTC");
    CHECK(format(0, "").empty());
    for (const auto pattern : {"%f", "%.f", "%.3f", "%+", "%", "%E", "%O", "%Eq", "%Q", "%^B", "%5Y", "%#d", "%5z", "%Ez", "%0s", "%^P"}) {
        const VjValue unsupported[]{{VJ_VALUE_INT, 0, 0}, text(pattern)};
        CHECK(call_datetime_host(values, I::DatetimeFormatUtc,
            static_cast<std::uint32_t>(VJCompilerHostType::String), unsupported, result, error) == VJ_STATUS_FAILED);
        CHECK(error == "UTC date-time format uses an unsupported directive");
    }
    const VjValue bad[]{text("not an integer"), text("%Y")};
    result = {VJ_VALUE_INT, 0, 42};
    CHECK(call_datetime_host(values, I::DatetimeFormatUtc,
        static_cast<std::uint32_t>(VJCompilerHostType::String), bad, result, error) == VJ_STATUS_FAILED);
    CHECK(result.tag == VJ_VALUE_INT);
    CHECK(result.payload == 42);
    const VjValue overflow[]{{VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())}, text("%Y")};
    CHECK(call_datetime_host(values, I::DatetimeFormatUtc,
        static_cast<std::uint32_t>(VJCompilerHostType::String), overflow, result, error) == VJ_STATUS_FAILED);
    const VjValue embedded_nul_format[]{
        {VJ_VALUE_INT, 0, 0}, text(std::string_view("%Y\0-%m", 6))};
    CHECK(call_datetime_host(values, I::DatetimeFormatUtc,
        static_cast<std::uint32_t>(VJCompilerHostType::String), embedded_nul_format, result, error) == VJ_STATUS_FAILED);
    CHECK(error == "UTC date-time format contains NUL");
    CHECK(call_datetime_host(values, I::DatetimeParseUtc, 0, bad, result, error) == VJ_STATUS_FAILED);
}
