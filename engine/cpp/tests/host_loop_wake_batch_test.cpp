#include "vj/host_loop.hpp"
#include "Loop.h"
#include "support/isolated_module_runner.hpp"
#include "support/require.hpp"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

using namespace vj::engine::cpp;

namespace {
struct State {
    HostLoop* loop = nullptr;
    std::atomic<unsigned> completion_published{0};
    std::atomic<std::int64_t> completion_published_ns{0};
    unsigned int source_drain_count = 0;
    unsigned drained_generation = 0;
    long long first_iteration = 0;
    HostLoop::DrainOrigin last_drain_origin = HostLoop::DrainOrigin::NonWake;
    std::chrono::steady_clock::time_point last_handler_entered{};
    bool saw_wake_signal_timing = false;
    std::uint64_t drained_wake_generation = 0;
};

void publish_from_worker(State* state, unsigned generation) {
    std::thread producer([state, generation] {
        state->completion_published_ns.store(std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count(), std::memory_order_relaxed);
        state->completion_published.store(generation, std::memory_order_release);
        state->loop->wake();
    });
    producer.join();
}

void first_timer(us_timer_t* timer) {
    auto* state = *static_cast<State**>(us_timer_ext(timer));
    state->first_iteration = us_loop_iteration_number(us_timer_loop(timer));
    us_timer_close(timer);
    publish_from_worker(state, 1);
}

void second_timer(us_timer_t* timer) {
    auto* state = *static_cast<State**>(us_timer_ext(timer));
    auto* native_loop = us_timer_loop(timer);
    us_timer_close(timer);
    VJ_TEST_REQUIRE(us_loop_iteration_number(native_loop) == state->first_iteration);
    publish_from_worker(state, 2);
}

void third_timer(us_timer_t* timer) {
    auto* state = *static_cast<State**>(us_timer_ext(timer));
    auto* native_loop = us_timer_loop(timer);
    us_timer_close(timer);
    VJ_TEST_REQUIRE(us_loop_iteration_number(native_loop) == state->first_iteration);
    state->loop->release_work();
}

void coalesced_worker_wake_drains_latest_generation_before_loop_returns() {
    VJ_TEST_REQUIRE(::setenv("VJ_HTTP_PROFILE", "1", 1) == 0);
    HostLoop loop;
    State state{};
    state.loop = &loop;
    loop.watch_with_context(&state, [&state](const HostLoop::DrainContext& context) {
        state.last_drain_origin = context.origin;
        state.last_handler_entered = context.handler_entered;
        VJ_TEST_REQUIRE(context.handler_entered != std::chrono::steady_clock::time_point{});
        if (context.origin == HostLoop::DrainOrigin::WakeHandler &&
            context.native_wake_signal_started != std::chrono::steady_clock::time_point{}) {
            VJ_TEST_REQUIRE(context.native_wake_generation != 0);
            VJ_TEST_REQUIRE(context.native_wake_callback_entered != std::chrono::steady_clock::time_point{});
            VJ_TEST_REQUIRE(context.native_wake_signal_started <= context.native_wake_callback_entered);
            state.saw_wake_signal_timing = true;
            state.drained_wake_generation = context.native_wake_generation;
        }
        const auto published_ns = state.completion_published_ns.load(std::memory_order_relaxed);
        VJ_TEST_REQUIRE(published_ns > 0);
        const auto published_at = std::chrono::steady_clock::time_point(std::chrono::nanoseconds(published_ns));
        VJ_TEST_REQUIRE(published_at <= context.handler_entered);
        ++state.source_drain_count;
        const auto generation = state.completion_published.exchange(0, std::memory_order_acq_rel);
        if (generation) state.drained_generation = generation;
    });
    auto* native_loop = reinterpret_cast<us_loop_t*>(uWS::Loop::get());
    auto* first = us_create_timer(native_loop, 0, sizeof(State*));
    auto* second = us_create_timer(native_loop, 0, sizeof(State*));
    auto* third = us_create_timer(native_loop, 0, sizeof(State*));
    VJ_TEST_REQUIRE(first && second && third);
    *static_cast<State**>(us_timer_ext(first)) = &state;
    *static_cast<State**>(us_timer_ext(second)) = &state;
    *static_cast<State**>(us_timer_ext(third)) = &state;
    loop.retain_work();
    us_timer_set(first, first_timer, 2, 0);
    us_timer_set(second, second_timer, 8, 0);
    us_timer_set(third, third_timer, 14, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    loop.run();

    VJ_TEST_REQUIRE(state.source_drain_count >= 1 && state.drained_generation == 2);
    VJ_TEST_REQUIRE(state.last_drain_origin == HostLoop::DrainOrigin::WakeHandler ||
                    state.last_drain_origin == HostLoop::DrainOrigin::PostHandler);
    VJ_TEST_REQUIRE(state.saw_wake_signal_timing);
    VJ_TEST_REQUIRE(state.drained_wake_generation != 0);
    loop.unwatch(&state);
}

void wake_completion_deferral_replays_only_the_requesting_source() {
    HostLoop loop;
    std::vector<unsigned> order;
    int source_key = 0;
    int unrelated_key = 0;
    loop.watch_with_context(&source_key, [&](const HostLoop::DrainContext& context) {
        if (context.origin == HostLoop::DrainOrigin::WakeHandler) {
            order.push_back(1);
            VJ_TEST_REQUIRE(loop.has_deferred_callbacks_for_current_wake());
            loop.request_post_handler_drain(&source_key, true);
            return;
        }
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::PostHandler);
        VJ_TEST_REQUIRE(context.completion_scan_preceded);
        order.push_back(4);
        loop.release_work();
    });
    loop.watch_with_context(&unrelated_key, [&](const HostLoop::DrainContext& context) {
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::WakeHandler);
        order.push_back(2);
    });

    auto* native_loop = uWS::Loop::get();
    loop.retain_work();
    native_loop->defer([&] { order.push_back(3); });
    loop.wake();
    loop.run();

    VJ_TEST_REQUIRE(order == std::vector<unsigned>({1, 2, 3, 4}));
    loop.unwatch(&source_key);
    loop.unwatch(&unrelated_key);
}

void wake_completion_acceptance_defers_product_drain_until_after_callbacks() {
    HostLoop loop;
    std::vector<unsigned> order;
    int source_key = 0;
    bool completion_accepted = false;
    bool deferred_callback_completed = false;
    loop.watch_with_context(&source_key, [&](const HostLoop::DrainContext& context) {
        if (context.origin == HostLoop::DrainOrigin::WakeHandler) {
            VJ_TEST_REQUIRE(completion_accepted);
            VJ_TEST_REQUIRE(loop.has_deferred_callbacks_for_current_wake());
            loop.request_post_handler_drain(&source_key, true);
            order.push_back(2);
            return;
        }
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::PostHandler);
        VJ_TEST_REQUIRE(context.completion_scan_preceded);
        VJ_TEST_REQUIRE(completion_accepted && deferred_callback_completed);
        order.push_back(4);
        loop.release_work();
    });

    loop.retain_work();
    loop.post([&] {
        completion_accepted = true;
        order.push_back(1);
    });
    uWS::Loop::get()->defer([&] {
        VJ_TEST_REQUIRE(completion_accepted);
        deferred_callback_completed = true;
        order.push_back(3);
    });
    loop.run();

    VJ_TEST_REQUIRE(order == std::vector<unsigned>({1, 2, 3, 4}));
    loop.unwatch(&source_key);
}

void wake_completion_defers_product_drain_when_callback_is_pending() {
    HostLoop loop;
    std::vector<unsigned> order;
    int source_key = 0;
    loop.watch_with_context(&source_key, [&](const HostLoop::DrainContext& context) {
        if (context.origin == HostLoop::DrainOrigin::WakeHandler) {
            VJ_TEST_REQUIRE(loop.has_deferred_callbacks_for_current_wake());
            order.push_back(1);
            loop.request_post_handler_drain(&source_key, true);
            return;
        }
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::PostHandler);
        VJ_TEST_REQUIRE(context.completion_scan_preceded);
        order.push_back(3);
        loop.release_work();
    });

    loop.retain_work();
    uWS::Loop::get()->defer([&] { order.push_back(2); });
    loop.wake();
    loop.run();

    VJ_TEST_REQUIRE(order == std::vector<unsigned>({1, 2, 3}));
    loop.unwatch(&source_key);
}

void wake_completion_snapshot_excludes_callbacks_posted_by_wake_handler() {
    HostLoop loop;
    std::vector<unsigned> order;
    int source_key = 0;
    auto* native_loop = uWS::Loop::get();
    loop.watch_with_context(&source_key, [&](const HostLoop::DrainContext& context) {
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::WakeHandler);
        order.push_back(1);
        native_loop->defer([&] {
            order.push_back(3);
            loop.release_work();
        });
        VJ_TEST_REQUIRE(!loop.has_deferred_callbacks_for_current_wake());
        order.push_back(2);
        loop.release_work();
    });

    loop.retain_work();
    loop.retain_work();
    loop.wake();
    loop.run();

    VJ_TEST_REQUIRE(order == std::vector<unsigned>({1, 2, 3}));
    loop.unwatch(&source_key);
}

void wake_completion_runs_product_drain_when_no_deferred_callbacks_are_queued() {
    HostLoop loop;
    int source_key = 0;
    bool drained_in_wake_handler = false;
    loop.watch_with_context(&source_key, [&](const HostLoop::DrainContext& context) {
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::WakeHandler);
        VJ_TEST_REQUIRE(!loop.has_deferred_callbacks_for_current_wake());
        drained_in_wake_handler = true;
        loop.release_work();
    });

    loop.retain_work();
    loop.wake();
    loop.run();

    VJ_TEST_REQUIRE(drained_in_wake_handler);
    loop.unwatch(&source_key);
}

void wake_completion_reentrant_post_handler_request_survives_drain() {
    HostLoop loop;
    std::vector<unsigned> order;
    int source_key = 0;
    unsigned post_handler_drains = 0;
    auto* native_loop = uWS::Loop::get();
    auto* tick = us_create_timer(reinterpret_cast<us_loop_t*>(native_loop), 0, 0);
    auto* watchdog = us_create_timer(reinterpret_cast<us_loop_t*>(native_loop), 0, sizeof(HostLoop*));
    VJ_TEST_REQUIRE(tick && watchdog);
    *static_cast<HostLoop**>(us_timer_ext(watchdog)) = &loop;
    loop.watch_with_context(&source_key, [&](const HostLoop::DrainContext& context) {
        if (context.origin == HostLoop::DrainOrigin::WakeHandler) {
            order.push_back(1);
            loop.request_post_handler_drain(&source_key, true);
            return;
        }
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::PostHandler);
        ++post_handler_drains;
        order.push_back(post_handler_drains == 1 ? 3 : 4);
        if (post_handler_drains == 1) {
            // Re-request after this source was cleared for the current drain.
            loop.request_post_handler_drain(&source_key, true);
            us_timer_set(tick, [](us_timer_t* timer) { us_timer_close(timer); }, 1, 0);
        } else {
            us_timer_close(watchdog);
            loop.release_work();
        }
    });

    loop.retain_work();
    us_timer_set(watchdog, [](us_timer_t* timer) {
        auto* owner = *static_cast<HostLoop**>(us_timer_ext(timer));
        us_timer_close(timer);
        owner->release_work();
    }, 1000, 0);
    native_loop->defer([&] { order.push_back(2); });
    loop.wake();
    loop.run();

    VJ_TEST_REQUIRE(post_handler_drains == 2);
    VJ_TEST_REQUIRE(order == std::vector<unsigned>({1, 2, 3, 4}));
    loop.unwatch(&source_key);
}

struct ActivePollWakeState {
    HostLoop* loop = nullptr;
    us_timer_t* watchdog = nullptr;
    std::atomic<bool> published{false};
    std::atomic<bool> callback_finished{false};
    std::atomic<std::int64_t> published_ns{0};
    std::chrono::steady_clock::time_point callback_finished_at{};
    std::chrono::steady_clock::time_point wake_callback_entered{};
};

void completion_published_during_native_callback_waits_for_callback_return() {
    VJ_TEST_REQUIRE(::setenv("VJ_HTTP_PROFILE", "1", 1) == 0);
    HostLoop loop;
    ActivePollWakeState state{};
    state.loop = &loop;
    loop.watch_with_context(&state, [&state](const HostLoop::DrainContext& context) {
        state.wake_callback_entered = context.native_wake_callback_entered;
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::WakeHandler);
        VJ_TEST_REQUIRE(context.native_wake_blocker_type == 3);
        VJ_TEST_REQUIRE(state.published.load(std::memory_order_acquire));
        VJ_TEST_REQUIRE(state.callback_finished.load(std::memory_order_acquire));
        const auto published_ns = state.published_ns.load(std::memory_order_relaxed);
        VJ_TEST_REQUIRE(published_ns > 0);
        const auto published_at = std::chrono::steady_clock::time_point(
            std::chrono::nanoseconds(published_ns));
        VJ_TEST_REQUIRE(state.callback_finished_at >= published_at);
        VJ_TEST_REQUIRE(context.native_wake_callback_entered >= state.callback_finished_at);
        if (state.watchdog) {
            us_timer_close(state.watchdog);
            state.watchdog = nullptr;
        }
        state.loop->release_work();
    });

    auto* native_loop = reinterpret_cast<us_loop_t*>(uWS::Loop::get());
    auto* timer = us_create_timer(native_loop, 0, sizeof(ActivePollWakeState*));
    state.watchdog = us_create_timer(native_loop, 0, sizeof(ActivePollWakeState*));
    VJ_TEST_REQUIRE(timer && state.watchdog);
    *static_cast<ActivePollWakeState**>(us_timer_ext(timer)) = &state;
    *static_cast<ActivePollWakeState**>(us_timer_ext(state.watchdog)) = &state;
    loop.retain_work();
    us_timer_set(state.watchdog, [](us_timer_t* fired) {
        auto* state = *static_cast<ActivePollWakeState**>(us_timer_ext(fired));
        state->watchdog = nullptr;
        us_timer_close(fired);
        state->loop->release_work();
    }, 250, 0);
    us_timer_set(timer, [](us_timer_t* fired) {
        auto* state = *static_cast<ActivePollWakeState**>(us_timer_ext(fired));
        us_timer_close(fired);
        std::thread worker([state] {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            state->published_ns.store(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count(), std::memory_order_relaxed);
            state->published.store(true, std::memory_order_release);
            state->loop->wake();
        });
        while (!state->published.load(std::memory_order_acquire)) std::this_thread::yield();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        state->callback_finished_at = std::chrono::steady_clock::now();
        state->callback_finished.store(true, std::memory_order_release);
        worker.join();
    }, 1, 0);
    loop.run();
    VJ_TEST_REQUIRE(state.wake_callback_entered != std::chrono::steady_clock::time_point{});
    loop.unwatch(&state);
}

void deadline_scan_remains_a_post_handler_drain() {
    VJ_TEST_REQUIRE(::setenv("VJ_HTTP_PROFILE", "1", 1) == 0);
    HostLoop loop;
    State state{};
    state.loop = &loop;
    loop.watch_with_context(&state, [&state](const HostLoop::DrainContext& context) {
        state.last_drain_origin = context.origin;
        state.last_handler_entered = context.handler_entered;
        VJ_TEST_REQUIRE(context.handler_entered != std::chrono::steady_clock::time_point{});
    });
    auto* native_loop = reinterpret_cast<us_loop_t*>(uWS::Loop::get());
    loop.retain_work();
    loop.arm_wakeup(&state, std::chrono::milliseconds(2));
    auto* final_timer = us_create_timer(native_loop, 0, sizeof(State*));
    VJ_TEST_REQUIRE(final_timer);
    *static_cast<State**>(us_timer_ext(final_timer)) = &state;
    us_timer_set(final_timer, [](us_timer_t* timer) {
        auto* state = *static_cast<State**>(us_timer_ext(timer));
        us_timer_close(timer);
        VJ_TEST_REQUIRE(state->last_drain_origin == HostLoop::DrainOrigin::PostHandler);
        state->loop->release_work();
    }, 10, 0);
    loop.run();
    loop.cancel_wakeup(&state);
    loop.unwatch(&state);
}

void wake_completion_can_cancel_a_timer_already_ready_in_the_poll_batch() {
    HostLoop loop;
    int source_key = 0;
    unsigned drains = 0;
    loop.watch_with_context(&source_key, [&](const HostLoop::DrainContext& context) {
        VJ_TEST_REQUIRE(context.origin == HostLoop::DrainOrigin::WakeHandler);
        ++drains;
        loop.cancel_wakeup(&source_key);
        loop.release_work();
    });

    loop.retain_work();
    loop.arm_wakeup(&source_key, std::chrono::milliseconds(1));
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    loop.wake();
    loop.run();

    VJ_TEST_REQUIRE(drains == 1);
    VJ_TEST_REQUIRE(!loop.wakeup_armed(&source_key));
    loop.unwatch(&source_key);
}

}

int main(int argc, char** argv) {
    vj::test::IsolatedModuleRunner modules;
    const int configured = modules.configure(argc, argv, "host-loop wake batch");
    if (configured != 0) return configured;
    modules.run("coalesced_worker_wake_drains_latest_generation_before_loop_returns",
                coalesced_worker_wake_drains_latest_generation_before_loop_returns);
    modules.run("wake_completion_deferral_replays_only_the_requesting_source",
                wake_completion_deferral_replays_only_the_requesting_source);
    modules.run("wake_completion_acceptance_defers_product_drain_until_after_callbacks",
                wake_completion_acceptance_defers_product_drain_until_after_callbacks);
    modules.run("wake_completion_defers_product_drain_when_callback_is_pending",
                wake_completion_defers_product_drain_when_callback_is_pending);
    modules.run("wake_completion_snapshot_excludes_callbacks_posted_by_wake_handler",
                wake_completion_snapshot_excludes_callbacks_posted_by_wake_handler);
    modules.run("wake_completion_runs_product_drain_when_no_deferred_callbacks_are_queued",
                wake_completion_runs_product_drain_when_no_deferred_callbacks_are_queued);
    modules.run("wake_completion_reentrant_post_handler_request_survives_drain",
                wake_completion_reentrant_post_handler_request_survives_drain);
    modules.run("completion_published_during_native_callback_waits_for_callback_return",
                completion_published_during_native_callback_waits_for_callback_return);
    modules.run("deadline_scan_remains_a_post_handler_drain", deadline_scan_remains_a_post_handler_drain);
    modules.run("wake_completion_can_cancel_a_timer_already_ready_in_the_poll_batch",
                wake_completion_can_cancel_a_timer_already_ready_in_the_poll_batch);
    return modules.finish();
}
