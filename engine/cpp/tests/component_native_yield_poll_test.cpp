#ifdef NDEBUG
#undef NDEBUG
#endif
#include "vj/component_native_invocation.hpp"
#include "support/isolated_module_runner.hpp"

#include <atomic>
#include <cassert>
#include <cstdint>
#include <iostream>

using namespace vj::engine::cpp;

static void pending_signal_is_observed_at_the_64th_backedge() {
    ComponentNativeControl control{};
    std::atomic<bool> yield{true};
    control.yield_requested = &yield;

    for (std::uint32_t edge = 1; edge < 64; ++edge)
        assert(!control.should_yield_on_backedge());
    assert(control.native_yield_poll_count == 63);
    assert(control.should_yield_on_backedge());
    assert(control.native_yield_poll_count == 64);
}

static void quiet_poll_interval_does_not_yield_and_keeps_its_cadence() {
    ComponentNativeControl control{};
    std::atomic<bool> yield{false};
    control.yield_requested = &yield;
    for (std::uint32_t edge = 0; edge < 64; ++edge)
        assert(!control.should_yield_on_backedge());
    assert(control.native_yield_poll_count == 64);

    yield.store(true, std::memory_order_release);
    for (std::uint32_t edge = 0; edge < 63; ++edge)
        assert(!control.should_yield_on_backedge());
    assert(control.native_yield_poll_count == 127);
    assert(control.should_yield_on_backedge());
    assert(control.native_yield_poll_count == 128);
}

int main(int argc, char** argv) {
    vj::test::IsolatedModuleRunner modules;
    const int configured = modules.configure(argc, argv, "native yield poll");
    if (configured != 0) return configured;
    modules.run("native_yield_poll_pending_signal_boundary", [] {
        pending_signal_is_observed_at_the_64th_backedge();
    });
    modules.run("native_yield_poll_quiet_cadence", [] {
        quiet_poll_interval_does_not_yield_and_keeps_its_cadence();
    });
    return modules.finish();
}
