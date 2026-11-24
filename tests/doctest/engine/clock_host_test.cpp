#include "vj/clock_host.hpp"
#include "doctest/doctest.h"

using namespace vj::engine::cpp;
TEST_CASE("clock host synchronous read validation") {
    using I = VJCompilerHostIdentity;
    const auto integer = static_cast<std::uint32_t>(VJCompilerHostType::Int);
    VjValue value{}; std::string error;
    const auto read = [&](I identity) {
        REQUIRE(call_clock_host(identity, integer, {}, value, error) == VJ_STATUS_OK);
        REQUIRE((value.tag == VJ_VALUE_INT && value.auxiliary == 0 && error.empty()));
        return std::bit_cast<std::int64_t>(value.payload);
    };
    // Wall-clock reads have no ordering contract across separate calls.
    (void)read(I::ClockUnixSeconds);
    (void)read(I::ClockUnixMilliseconds);
    const auto first = read(I::ClockMonotonicMilliseconds);
    REQUIRE(read(I::ClockMonotonicMilliseconds) >= first);
    const VjValue sentinel{VJ_VALUE_INT, 0, 42}; value = sentinel;
    REQUIRE(call_clock_host(I::ClockSleep, integer, {}, value, error) == VJ_STATUS_FAILED);
    REQUIRE(value.payload == sentinel.payload);
    REQUIRE(call_clock_host(I::ClockUnixSeconds, 0, {}, value, error) == VJ_STATUS_FAILED);
    REQUIRE(call_clock_host(I::DbOpen, integer, {}, value, error) == VJ_STATUS_FAILED);
    REQUIRE(call_clock_host(I::ClockUnixSeconds, integer, {&sentinel, 1}, value, error) == VJ_STATUS_FAILED);
}
