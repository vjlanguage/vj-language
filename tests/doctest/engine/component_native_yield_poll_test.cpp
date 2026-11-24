#include "vj/component_native_invocation.hpp"
#include "isolated_doctest.hpp"

#include <atomic>
#include "doctest/doctest.h"
#include <cstdint>
#include <iostream>

using namespace vj::engine::cpp;

static void pending_signal_is_observed_at_the_64th_backedge() {
    ComponentNativeControl control{};
    std::atomic<bool> yield{true};
    control.yield_requested = &yield;

    for (std::uint32_t edge = 1; edge < 64; ++edge)
        REQUIRE_UNARY(!control.should_yield_on_backedge());
    REQUIRE_UNARY(control.native_yield_poll_count == 63);
    REQUIRE_UNARY(control.should_yield_on_backedge());
    REQUIRE_UNARY(control.native_yield_poll_count == 64);
}

static void quiet_poll_interval_does_not_yield_and_keeps_its_cadence() {
    ComponentNativeControl control{};
    std::atomic<bool> yield{false};
    control.yield_requested = &yield;
    for (std::uint32_t edge = 0; edge < 64; ++edge)
        REQUIRE_UNARY(!control.should_yield_on_backedge());
    REQUIRE_UNARY(control.native_yield_poll_count == 64);

    yield.store(true, std::memory_order_release);
    for (std::uint32_t edge = 0; edge < 63; ++edge)
        REQUIRE_UNARY(!control.should_yield_on_backedge());
    REQUIRE_UNARY(control.native_yield_poll_count == 127);
    REQUIRE_UNARY(control.should_yield_on_backedge());
    REQUIRE_UNARY(control.native_yield_poll_count == 128);
}

TEST_CASE("native_yield_poll_pending_signal_boundary") {
    pending_signal_is_observed_at_the_64th_backedge();
}

TEST_CASE("native_yield_poll_quiet_cadence") {
    quiet_poll_interval_does_not_yield_and_keeps_its_cadence();
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "native yield poll");
}
