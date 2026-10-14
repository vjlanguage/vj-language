#include "vj/datetime_host.hpp"
#include <cassert>
#include <limits>
using namespace vj::engine::cpp;
int main() {
    ValueStore values; std::string error; VjValue result{};
    using I = VJCompilerHostIdentity;
    const auto text = [&](std::string_view value) { auto v = values.make_string(value, error); assert(v); return *v; };
    const auto parse = [&](std::string_view input, std::string_view format) {
        const VjValue args[]{text(input), text(format)};
        assert(call_datetime_host(values, I::DatetimeParseUtc,
            static_cast<std::uint32_t>(VJCompilerHostType::NullableInt), args, result, error) == VJ_STATUS_OK);
        return values.optional_scalar_value(ValueKind::Int, result, error);
    };
    const auto exact = [&](std::string_view input, std::string_view format, std::int64_t expected) {
        const auto v = parse(input, format); assert(v && v->tag == VJ_VALUE_INT);
        assert(std::bit_cast<std::int64_t>(v->payload) == expected);
    };
    exact("1970-01-01 00:00:00", "%Y-%m-%d %H:%M:%S", 0);
    exact("1969-12-31 23:59:59", "%Y-%m-%d %H:%M:%S", -1);
    exact("2000-02-29", "%Y-%m-%d", 951782400);
    exact("2024-02-29", "%Y-%m-%d", 1709164800);
    exact("1971", "%Y", 31536000);
    for (auto input : {"2023-02-29", "1900-02-29", "2024-02-30", "2024-13-01", "2024-01-00", "2024-01-01x", ""}) {
        auto v = parse(input, "%Y-%m-%d"); assert(v && v->tag == VJ_VALUE_NULL);
    }
    for (auto input : {"2024-01-01 24:00:00", "2024-01-01 12:60:00", "2024-01-01 12:00:60"}) {
        auto v = parse(input, "%Y-%m-%d %H:%M:%S"); assert(v && v->tag == VJ_VALUE_NULL);
    }
    assert(parse(std::string_view("1970-01-01\0tail", 15), "%Y-%m-%d")->tag == VJ_VALUE_NULL);
    assert(parse("1970-01-01", "")->tag == VJ_VALUE_NULL);
    assert(parse("+0000", "%z")->tag == VJ_VALUE_NULL);
    assert(parse("2024-060", "%Y-%j")->tag == VJ_VALUE_NULL);
    assert(parse("2024-09", "%Y-%U")->tag == VJ_VALUE_NULL);
    assert(parse("2024-09", "%Y-%W")->tag == VJ_VALUE_NULL);
    assert(parse("2024-09-4", "%G-%V-%u")->tag == VJ_VALUE_NULL);
    const auto format = [&](std::int64_t timestamp, std::string_view pattern) {
        const VjValue args[]{{VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(timestamp)}, text(pattern)};
        assert(call_datetime_host(values, I::DatetimeFormatUtc,
            static_cast<std::uint32_t>(VJCompilerHostType::String), args, result, error) == VJ_STATUS_OK);
        const auto output = values.string_view(result, error); assert(output); return std::string(*output);
    };
    assert(format(0, "%Y-%m-%d %H:%M:%S") == "1970-01-01 00:00:00");
    assert(format(-1, "%Y-%m-%d %H:%M:%S") == "1969-12-31 23:59:59");
    assert(format(951782400, "%Y-%m-%d") == "2000-02-29");
    assert(format(0, "").empty());
    const VjValue bad[]{text("not an integer"), text("%Y")};
    result = {VJ_VALUE_INT, 0, 42};
    assert(call_datetime_host(values, I::DatetimeFormatUtc,
        static_cast<std::uint32_t>(VJCompilerHostType::String), bad, result, error) == VJ_STATUS_FAILED);
    assert(result.tag == VJ_VALUE_INT && result.payload == 42);
    const VjValue overflow[]{{VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())}, text("%Y")};
    assert(call_datetime_host(values, I::DatetimeFormatUtc,
        static_cast<std::uint32_t>(VJCompilerHostType::String), overflow, result, error) == VJ_STATUS_FAILED);
    assert(call_datetime_host(values, I::DatetimeParseUtc, 0, bad, result, error) == VJ_STATUS_FAILED);
}
