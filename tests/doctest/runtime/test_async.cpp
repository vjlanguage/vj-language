/**
 * @file test_async.cpp
 * @brief Tests for async/await runtime support
 */

// This standalone async test runner uses process-exit assertions and exercises
// opaque native handles as part of its ABI contract.
// NOLINTBEGIN(concurrency-mt-unsafe)
// NOLINTBEGIN(readability-function-size)
// NOLINTBEGIN(performance-no-int-to-ptr)
// NOLINTBEGIN(bugprone-casting-through-void)

#include "doctest/doctest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <atomic>
#include <chrono>
#include <thread>
#include "vj/async.hpp"
#include "vj/async_view.hpp"

#include "vj/value.hpp"



static VjFuture* double_mapper(uint64_t value, void* user_data);
static VjFuture* recover_async_error(void* error, void* user_data);
static VjFuture* cancelled_mapper(uint64_t value, void* user_data);
static VjFuture* cancelled_recovery(void* error, void* user_data);

// ============================================================================
// Future Tests
// ============================================================================

TEST_CASE("future_create") {
    VjFuture* future = vj_future_create();
    REQUIRE(future);
    REQUIRE((VJ_FUTURE_PENDING) == (vj_future_state(future)));
    REQUIRE(!vj_future_is_complete(future));
    vj_future_release(future);
}

TEST_CASE("future_resolved") {
    VjFuture* future = vj_future_resolved(42);
    REQUIRE(future);
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(future)));
    REQUIRE(vj_future_is_complete(future));
    
    uint64_t value;
    void* error;
    REQUIRE(vj_future_get(future, &value, &error));
    REQUIRE((42) == (value));
    REQUIRE((error) == nullptr);
    
    vj_future_release(future);
}

TEST_CASE("future_guard_typed_result") {
    vj::FutureGuard future(vj_future_resolved(42));
    REQUIRE(future);

    const vj::FutureResultView result = future.get_result();
    REQUIRE(result.resolved);
    REQUIRE((42) == (result.value));
    REQUIRE((result.error) == nullptr);
}

TEST_CASE("future_guard_typed_wait") {
    vj::FutureGuard future(vj_future_create());
    REQUIRE(future);

    const vj::FutureWaitView pending = future.wait_for(0);
    REQUIRE((vj::FutureWaitResult::TimedOut) == (pending.status));
    REQUIRE(!pending.completed());

    REQUIRE(vj_future_cancel(future.raw()));
    const vj::FutureWaitView cancelled = future.wait_for(0);
    REQUIRE((vj::FutureWaitResult::Cancelled) == (cancelled.status));
    REQUIRE(cancelled.completed());
}

TEST_CASE("async_move_only_guards") {
    vj::PromiseGuard promise(vj_promise_create());
    REQUIRE(promise);
    REQUIRE(promise.future());
    vj::PromiseGuard moved_promise(std::move(promise));
    REQUIRE(static_cast<bool>(!promise && moved_promise));

    VjExecutorConfig const config = vj_executor_default_config();
    vj::ExecutorGuard executor(vj_executor_create(config));
    REQUIRE(executor);
    vj::ExecutorGuard moved_executor(std::move(executor));
    REQUIRE(static_cast<bool>(!executor && moved_executor));
}

TEST_CASE("future_rejected") {
    int error_val = 123;
    VjFuture* future = vj_future_rejected(&error_val);
    REQUIRE(future);
    REQUIRE((VJ_FUTURE_REJECTED) == (vj_future_state(future)));
    REQUIRE(vj_future_is_complete(future));
    
    uint64_t value;
    void* error;
    REQUIRE(!vj_future_get(future, &value, &error));
    REQUIRE((&error_val) == (error));
    
    vj_future_release(future);
}

TEST_CASE("future_cancel") {
    VjFuture* future = vj_future_create();
    REQUIRE(future);
    REQUIRE((VJ_FUTURE_PENDING) == (vj_future_state(future)));
    
    REQUIRE(vj_future_cancel(future));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(future)));
    REQUIRE(vj_future_is_complete(future));
    
    // Can't cancel twice
    REQUIRE(!vj_future_cancel(future));
    
    vj_future_release(future);
}

TEST_CASE("future_cancel_resolve_race_has_one_terminal_winner") {
    for (int i = 0; i < 100; ++i) {
        VjPromise* promise = vj_promise_create();
        VjFuture* future = vj_promise_get_future(promise);
        std::atomic<bool> start{false};

        std::thread canceller([&]() {
            while (!start.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            (void)vj_future_cancel(future);
        });
        std::thread resolver([&]() {
            while (!start.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            (void)vj_promise_resolve(promise, 7);
        });

        start.store(true, std::memory_order_release);
        canceller.join();
        resolver.join();

        VjFutureState const state = vj_future_state(future);
        REQUIRE(static_cast<bool>(state == VJ_FUTURE_RESOLVED || state == VJ_FUTURE_CANCELLED)); // NOLINT(readability-simplify-boolean-expr): either terminal future state is valid for this race test.
        if (state == VJ_FUTURE_RESOLVED) {
            uint64_t value = 0;
            const bool got_value = vj_future_get(future, &value, nullptr);
            REQUIRE(got_value);
            REQUIRE((7) == (value));
        } else {
            uint64_t value = 0;
            void* error = reinterpret_cast<void*>(1);
            REQUIRE(!vj_future_get(future, &value, &error));
            REQUIRE((nullptr) == (error));
        }

        vj_future_release(future);
        vj_promise_destroy(promise);
    }
}

TEST_CASE("future_wait_for_timeout_is_nonterminal") {
    VjFuture* future = vj_future_create();
    REQUIRE(future);

    uint64_t value = 0;
    void* error = nullptr;
    REQUIRE((VJ_FUTURE_WAIT_TIMED_OUT) == (vj_future_wait_for(future, 2, &value, &error)));
    REQUIRE((VJ_FUTURE_PENDING) == (vj_future_state(future)));
    REQUIRE((nullptr) == (error));

    vj_future_release(future);
}

TEST_CASE("future_wait_for_rejects_invalid_handle") {
    uint64_t value = 0;
    void* error = nullptr;
    REQUIRE((VJ_FUTURE_WAIT_INVALID) == (vj_future_wait_for(nullptr, 1, &value, &error)));
    REQUIRE(!vj_future_get(nullptr, &value, &error));
    REQUIRE(!vj_future_is_complete(nullptr));
}

TEST_CASE("future_wait_for_completion_wins_before_deadline") {
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    std::atomic<bool> resolved{false};
    std::thread resolver([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        resolved.store(vj_promise_resolve(promise, 17), std::memory_order_release);
    });

    uint64_t value = 0;
    REQUIRE((VJ_FUTURE_WAIT_RESOLVED) == (vj_future_wait_for(future, 200, &value, nullptr)));
    resolver.join();
    REQUIRE(resolved.load(std::memory_order_acquire));
    REQUIRE((17) == (value));

    vj_future_release(future);
    vj_promise_destroy(promise);
}

TEST_CASE("future_wait_for_cancellation_wins_before_deadline") {
    VjFuture* future = vj_future_create();
    std::thread canceller([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        REQUIRE(vj_future_cancel(future));
    });

    REQUIRE((VJ_FUTURE_WAIT_CANCELLED) == (vj_future_wait_for(future, 200, nullptr, nullptr)));
    canceller.join();

    vj_future_release(future);
}

TEST_CASE("future_preserves_vj_value_bit_patterns") {
    VjValue integer;
    integer.bits = QNAN | ((uint64_t)VJ_TAG_INT << TAG_SHIFT) |
                   ((uint64_t)(-12345) & PAYLOAD_MASK);
    const VjValue values[] = {
        vj_value_null(),
        vj_value_bool(true),
        integer,
        vj_value_double(3.25),
    };

    for (const VjValue input : values) {
        VjFuture* future = vj_future_resolved(input.bits);
        REQUIRE(future);
        uint64_t output_bits = 0;
        REQUIRE(vj_future_get(future, &output_bits, nullptr));
        REQUIRE((input.bits) == (output_bits));
        vj_future_release(future);
    }
}

TEST_CASE("future_poll") {
    VjFuture* future = vj_future_create();
    REQUIRE(!vj_future_poll(future));
    
    vj_future_cancel(future);
    REQUIRE(vj_future_poll(future));
    
    vj_future_release(future);
}

TEST_CASE("future_retain_release") {
    VjFuture* future = vj_future_create();
    REQUIRE(future);
    
    vj_future_retain(future);
    vj_future_retain(future);
    
    // Should not crash
    vj_future_release(future);
    vj_future_release(future);
    vj_future_release(future);  // Final release
}

// ============================================================================
// Promise Tests
// ============================================================================

TEST_CASE("promise_create") {
    VjPromise* promise = vj_promise_create();
    REQUIRE(promise);
    
    VjFuture* future = vj_promise_get_future(promise);
    REQUIRE(future);
    REQUIRE((VJ_FUTURE_PENDING) == (vj_future_state(future)));
    
    vj_future_release(future);
    vj_promise_destroy(promise);
}

TEST_CASE("promise_resolve") {
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    
    REQUIRE(vj_promise_resolve(promise, 99));
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(future)));
    
    uint64_t value;
    REQUIRE(vj_future_get(future, &value, nullptr));
    REQUIRE((99) == (value));
    
    // Can't resolve twice
    REQUIRE(!vj_promise_resolve(promise, 100));
    
    vj_future_release(future);
    vj_promise_destroy(promise);
}

TEST_CASE("promise_reject") {
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    
    int error = 500;
    REQUIRE(vj_promise_reject(promise, &error));
    REQUIRE((VJ_FUTURE_REJECTED) == (vj_future_state(future)));
    
    void* got_error;
    REQUIRE(!vj_future_get(future, nullptr, &got_error));
    REQUIRE((&error) == (got_error));
    
    // Can't reject twice
    REQUIRE(!vj_promise_reject(promise, &error));
    
    vj_future_release(future);
    vj_promise_destroy(promise);
}

static std::atomic<int> async_value_retains{0};
static std::atomic<int> async_value_releases{0};
static std::atomic<int> async_error_retains{0};
static std::atomic<int> async_error_releases{0};

static void retain_async_value(uint64_t value_bits, void* user_data) {
    REQUIRE(value_bits != 0);
    REQUIRE(user_data == &async_value_retains);
    async_value_retains.fetch_add(1);
}

static void release_async_value(uint64_t value_bits, void* user_data) {
    REQUIRE(value_bits != 0);
    REQUIRE(user_data == &async_value_retains);
    async_value_releases.fetch_add(1);
}

static void retain_async_error(void* error, void* user_data) {
    REQUIRE(error != nullptr);
    REQUIRE(user_data == &async_value_retains);
    async_error_retains.fetch_add(1);
}

static void release_async_error(void* error, void* user_data) {
    REQUIRE(error != nullptr);
    REQUIRE(user_data == &async_value_retains);
    async_error_releases.fetch_add(1);
}

TEST_CASE("async_cross_thread_payload_ownership") {
    async_value_retains = 0;
    async_value_releases = 0;
    async_error_retains = 0;
    async_error_releases = 0;

    VjAsyncOwnership const ownership = {
        retain_async_value,  release_async_value,  retain_async_error,
        release_async_error, &async_value_retains,
    };
    vj_async_set_ownership(ownership);

    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    const uint64_t aggregate_bits = 0x0000123456789ABCULL;
    std::thread resolver([&]() {
        REQUIRE(vj_promise_resolve(promise, aggregate_bits));
    });
    resolver.join();

    uint64_t value = 0;
    REQUIRE(vj_future_get(future, &value, nullptr));
    REQUIRE((aggregate_bits) == (value));
    REQUIRE((1) == (async_value_retains.load()));

    vj_future_release(future);
    vj_promise_destroy(promise);
    REQUIRE((1) == (async_value_releases.load()));
    REQUIRE((0) == (async_error_retains.load()));
    REQUIRE((0) == (async_error_releases.load()));
    vj_async_clear_ownership();
}

TEST_CASE("async_cross_thread_error_ownership") {
    async_error_retains = 0;
    async_error_releases = 0;
    VjAsyncOwnership const ownership = {
        nullptr, nullptr, retain_async_error, release_async_error, &async_value_retains,
    };
    vj_async_set_ownership(ownership);

    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    int error_value = 503;
    std::thread rejecter([&]() {
        REQUIRE(vj_promise_reject(promise, &error_value));
    });
    rejecter.join();

    void* error = nullptr;
    REQUIRE(!vj_future_get(future, nullptr, &error));
    REQUIRE((&error_value) == (error));
    REQUIRE((1) == (async_error_retains.load()));
    vj_future_release(future);
    vj_promise_destroy(promise);
    REQUIRE((1) == (async_error_releases.load()));
    vj_async_clear_ownership();
}

// ============================================================================
// Callback Tests
// ============================================================================

static bool callback_called = false;
static uint64_t callback_value = 0;
static void* callback_error = nullptr;

static void test_callback(void* result, void* error, void* user_data) {
    callback_called = true;
    if (result) {
        callback_value = *(uint64_t*)result;
    }
    callback_error = error;
    (void)user_data;
}

TEST_CASE("future_on_complete_immediate") {
    callback_called = false;
    callback_value = 0;
    
    VjFuture* future = vj_future_resolved(42);
    vj_future_on_complete(future, test_callback, nullptr);
    
    REQUIRE(callback_called);
    REQUIRE((42) == (callback_value));
    
    vj_future_release(future);
}

TEST_CASE("future_on_complete_deferred") {
    callback_called = false;
    callback_value = 0;
    
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    
    vj_future_on_complete(future, test_callback, nullptr);
    REQUIRE(!callback_called);  // Not yet
    
    vj_promise_resolve(promise, 123);
    REQUIRE(callback_called);
    REQUIRE((123) == (callback_value));
    
    vj_future_release(future);
    vj_promise_destroy(promise);
}

TEST_CASE("future_callback_survives_owner_release") {
    callback_called = false;
    VjPromise* promise = vj_promise_create();
    VjFuture* future = vj_promise_get_future(promise);
    vj_future_on_complete(future, test_callback, nullptr);
    vj_future_release(future);
    REQUIRE(!callback_called);
    REQUIRE(vj_promise_resolve(promise, 321));
    REQUIRE(callback_called);
    vj_promise_destroy(promise);
}

TEST_CASE("future_unsubscribe_pending_callback") {
    callback_called = false;
    VjFuture* future = vj_future_create();
    VjFutureSubscription subscription =
        vj_future_subscribe(future, test_callback, nullptr);
    REQUIRE(subscription);
    REQUIRE(vj_future_unsubscribe(future, subscription));
    REQUIRE(!callback_called);
    REQUIRE(!vj_future_unsubscribe(future, subscription));
    vj_future_cancel(future);
    vj_future_release(future);
}

TEST_CASE("future_cancel_notifies_waiter") {
    callback_called = false;
    callback_error = nullptr;
    VjFuture* future = vj_future_create();
    vj_future_on_complete(future, test_callback, nullptr);
    REQUIRE(!callback_called);
    REQUIRE(vj_future_cancel(future));
    REQUIRE(callback_called);
    REQUIRE((callback_error) == nullptr);
    vj_future_release(future);
}

// ============================================================================
// Async Task Tests
// ============================================================================

static void simple_task(VjAsyncContext* ctx, void* arg) {
    uint64_t const* value = static_cast<uint64_t*>(arg);
    vj_async_return(ctx, *value);
}

TEST_CASE("async_task_create") {
    uint64_t value = 42;
    VjAsyncTask* task = vj_async_task_create(simple_task, &value);
    REQUIRE(task);
    REQUIRE((VJ_ASYNC_TASK_CREATED) == (vj_async_task_state(task)));
    
    VjFuture* future = vj_async_task_future(task);
    REQUIRE(future);
    REQUIRE((VJ_FUTURE_PENDING) == (vj_future_state(future)));
    
    vj_future_release(future);
    vj_async_task_destroy(task);
}

static std::atomic<int> task_arg_retains{0};
static std::atomic<int> task_arg_releases{0};

static void retain_task_arg(void* arg, void* user_data) {
    REQUIRE(arg != nullptr);
    REQUIRE(user_data == &task_arg_retains);
    task_arg_retains.fetch_add(1);
}

static void release_task_arg(void* arg, void* user_data) {
    REQUIRE(arg != nullptr);
    REQUIRE(user_data == &task_arg_retains);
    task_arg_releases.fetch_add(1);
}

static void owned_arg_task(VjAsyncContext* ctx, void* arg) {
    vj_async_return(ctx, *(uint64_t*)arg);
}

TEST_CASE("async_task_argument_ownership") {
    task_arg_retains = 0;
    task_arg_releases = 0;
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    uint64_t payload = 77;
    VjAsyncTaskArgOwnership const ownership = {
        retain_task_arg,
        release_task_arg,
        &task_arg_retains,
    };
    VjFuture* future = vj_executor_spawn_owned(executor, owned_arg_task, &payload, ownership);
    REQUIRE(future);
    REQUIRE((1) == (task_arg_retains.load()));

    std::thread worker([&]() { REQUIRE(vj_executor_tick(executor)); });
    worker.join();
    uint64_t result = 0;
    REQUIRE(vj_future_get(future, &result, nullptr));
    REQUIRE((77) == (result));
    REQUIRE((1) == (task_arg_releases.load()));
    vj_future_release(future);
    vj_executor_destroy(executor);
}

// ============================================================================
// Executor Tests
// ============================================================================

TEST_CASE("executor_default_config") {
    VjExecutorConfig const config = vj_executor_default_config();
    REQUIRE((VJ_EXECUTOR_SINGLE_THREADED) == (config.type));
    REQUIRE((1) == (config.num_threads));
    REQUIRE(config.task_queue_size > 0);
}

TEST_CASE("executor_normalizes_zero_capacity_and_workers") {
    VjExecutorConfig const config = {
        .type = VJ_EXECUTOR_THREAD_POOL,
        .num_threads = 0,
        .task_queue_size = 0,
        .enable_steal = false,
    };
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);
    REQUIRE((1) == (executor->config.num_threads));
    REQUIRE((1) == (executor->config.task_queue_size));
    vj_executor_destroy(executor);
}

TEST_CASE("executor_create_destroy") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);
    REQUIRE(!vj_executor_is_running(executor));
    REQUIRE((0) == (vj_executor_pending_count(executor)));
    vj_executor_destroy(executor);
}

static void add_task(VjAsyncContext* ctx, void* arg) {
    int const* values = static_cast<int*>(arg);
    vj_async_return(ctx, values[0] + values[1]);
}

TEST_CASE("executor_spawn_and_tick") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    
    int values[] = {10, 20};
    VjFuture* future = vj_executor_spawn(executor, add_task, values);
    REQUIRE(future);
    REQUIRE((1) == (vj_executor_pending_count(executor)));
    
    // Tick to run task
    REQUIRE(vj_executor_tick(executor));
    REQUIRE((0) == (vj_executor_pending_count(executor)));
    
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(future)));
    
    uint64_t result;
    REQUIRE(vj_future_get(future, &result, nullptr));
    REQUIRE((30) == (result));
    
    vj_future_release(future);
    vj_executor_destroy(executor);
}

static int submit_counter = 0;

static void increment_task(void* arg) {
    int* counter = static_cast<int*>(arg);
    (*counter)++;
}

TEST_CASE("executor_submit") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    
    submit_counter = 0;
    REQUIRE(vj_executor_submit(executor, increment_task, &submit_counter));
    REQUIRE((1) == (vj_executor_pending_count(executor)));
    
    vj_executor_tick(executor);
    REQUIRE((1) == (submit_counter));
    
    vj_executor_destroy(executor);
}

static void multi_task(VjAsyncContext* ctx, void* arg) {
    int const* id = static_cast<int*>(arg);
    vj_async_return(ctx, *id);
}

TEST_CASE("executor_multiple_tasks") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    
    int ids[] = {1, 2, 3, 4, 5};
    VjFuture* futures[5];
    
    for (int i = 0; i < 5; i++) {
        futures[i] = vj_executor_spawn(executor, multi_task, &ids[i]);
        REQUIRE(futures[i]);
    }
    
    REQUIRE((5) == (vj_executor_pending_count(executor)));
    
    // Run all tasks
    for (int i = 0; i < 5; i++) {
        REQUIRE(vj_executor_tick(executor));
    }
    
    REQUIRE((0) == (vj_executor_pending_count(executor)));
    
    for (int i = 0; i < 5; i++) {
        REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(futures[i])));
        uint64_t result;
        vj_future_get(futures[i], &result, nullptr);
        REQUIRE(((uint64_t)ids[i]) == (result));
        vj_future_release(futures[i]);
    }
    
    vj_executor_destroy(executor);
}

TEST_CASE("executor_run") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    
    int values[] = {1, 2, 3};
    VjFuture* future1 = vj_executor_spawn(executor, add_task, values);
    VjFuture* future2 = vj_executor_spawn(executor, multi_task, &values[2]);
    
    // Run until empty
    vj_executor_run(executor);
    
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(future1)));
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(future2)));
    
    vj_future_release(future1);
    vj_future_release(future2);
    vj_executor_destroy(executor);
}

TEST_CASE("executor_shutdown") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    
    int val = 10;
    vj_executor_spawn(executor, multi_task, &val);
    vj_executor_spawn(executor, multi_task, &val);
    
    vj_executor_shutdown(executor);
    vj_executor_destroy(executor);
}

TEST_CASE("executor_rejects_spawn_after_shutdown") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);

    vj_executor_shutdown(executor);
    VjFuture const* future = vj_executor_spawn(executor, simple_task, nullptr);
    REQUIRE((future) == nullptr);
    REQUIRE((0) == (vj_executor_pending_count(executor)));

    vj_executor_destroy(executor);
}

TEST_CASE("executor_shutdown_cancels_queued_tasks") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);

    VjFuture* future = vj_executor_spawn(executor, simple_task, nullptr);
    REQUIRE(future);
    REQUIRE((1) == (vj_executor_pending_count(executor)));

    vj_executor_shutdown(executor);
    REQUIRE((0) == (vj_executor_pending_count(executor)));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(future)));

    vj_future_release(future);
    vj_executor_destroy(executor);
}

static std::atomic<bool> graceful_task_started{false};

static void graceful_shutdown_task(VjAsyncContext* ctx, void* user_data) {
    (void)user_data;
    graceful_task_started.store(true);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    vj_async_return(ctx, 7);
}

TEST_CASE("executor_shutdown_allows_running_task_to_finish") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);
    graceful_task_started = false;
    VjFuture* future = vj_executor_spawn(executor, graceful_shutdown_task, nullptr);
    REQUIRE(future);

    std::thread runner([&]() { vj_executor_run(executor); });
    for (int i = 0; i < 100 && !graceful_task_started.load(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(graceful_task_started.load());

    vj_executor_shutdown(executor);
    // destroy waits for the externally running executor before releasing it.
    vj_executor_destroy(executor);
    runner.join();

    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(future)));
    uint64_t result = 0;
    REQUIRE(vj_future_get(future, &result, nullptr));
    REQUIRE((7) == (result));
    vj_future_release(future);
}

static std::atomic<bool> nested_child_ran{false};

static void nested_child_task(VjAsyncContext* ctx, void* user_data) {
    (void)user_data;
    nested_child_ran.store(true);
    vj_async_return(ctx, 2);
}

static void nested_parent_task(VjAsyncContext* ctx, void* user_data) {
    (void)user_data;
    // Nested work is explicit and non-blocking. A single worker must not
    // synchronously wait for its own child because that would deadlock.
    VjFuture* child = vj_executor_spawn(ctx->executor, nested_child_task, nullptr);
    if (!child) {
        vj_async_throw(ctx, nullptr);
        return;
    }
    vj_future_release(child);
    vj_async_return(ctx, 1);
}

TEST_CASE("executor_single_worker_nested_spawn_is_nonblocking") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);
    nested_child_ran = false;
    VjFuture* parent = vj_executor_spawn(executor, nested_parent_task, nullptr);
    REQUIRE(parent);

    vj_executor_run(executor);

    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(parent)));
    REQUIRE(nested_child_ran.load());
    vj_future_release(parent);
    vj_executor_shutdown(executor);
    vj_executor_shutdown(executor);
    vj_executor_destroy(executor);
}

TEST_CASE("executor_shutdown_releases_queued_task_arguments") {
    task_arg_retains = 0;
    task_arg_releases = 0;
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);
    uint64_t payload = 88;
    VjAsyncTaskArgOwnership const ownership = {
        retain_task_arg,
        release_task_arg,
        &task_arg_retains,
    };
    VjFuture* future = vj_executor_spawn_owned(executor, owned_arg_task, &payload, ownership);
    REQUIRE(future);
    vj_executor_shutdown(executor);
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(future)));
    REQUIRE((1) == (task_arg_releases.load()));
    vj_future_release(future);
    vj_executor_destroy(executor);
}

// ============================================================================
// Global Executor Tests
// ============================================================================

TEST_CASE("global_executor") {
    vj_executor_global_init(vj_executor_default_config());

    VjAsyncExecutor const* executor = vj_executor_global();
    REQUIRE(executor);
    
    // Same executor returned
    REQUIRE((executor) == (vj_executor_global()));
    
    vj_executor_global_shutdown();
}

// ============================================================================
// Combinator Tests
// ============================================================================

TEST_CASE("future_all_empty") {
    VjFuture* result = vj_future_all(nullptr, 0);
    REQUIRE(result);
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(result)));
    vj_future_release(result);
}

TEST_CASE("future_all_resolved") {
    VjFuture* f1 = vj_future_resolved(1);
    VjFuture* f2 = vj_future_resolved(2);
    VjFuture* f3 = vj_future_resolved(3);
    
    VjFuture* futures[] = {f1, f2, f3};
    VjFuture* result = vj_future_all(futures, 3);
    REQUIRE(result);
    
    // Wait for completion
    while (!vj_future_is_complete(result)) {}
    
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(result)));
    
    vj_future_release(f1);
    vj_future_release(f2);
    vj_future_release(f3);
    vj_future_release(result);
}

TEST_CASE("future_all_cancelled_input") {
    VjFuture* resolved = vj_future_resolved(1);
    VjFuture* pending = vj_future_create();
    VjFuture* futures[] = {resolved, pending};
    VjFuture* result = vj_future_all(futures, 2);
    REQUIRE(result);
    REQUIRE((VJ_FUTURE_PENDING) == (vj_future_state(result)));

    REQUIRE(vj_future_cancel(pending));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(result)));

    uint64_t value = 99;
    void* error = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    REQUIRE(!vj_future_get(result, &value, &error));
    REQUIRE((0) == (value));
    REQUIRE((error) == nullptr);

    vj_future_release(resolved);
    vj_future_release(pending);
    vj_future_release(result);
}

TEST_CASE("future_all_external_cancel_cannot_be_overwritten") {
    VjPromise* promise1 = vj_promise_create();
    VjPromise* promise2 = vj_promise_create();
    VjFuture* future1 = vj_promise_get_future(promise1);
    VjFuture* future2 = vj_promise_get_future(promise2);
    VjFuture* futures[] = {future1, future2};
    VjFuture* result = vj_future_all(futures, 2);
    REQUIRE(result);

    REQUIRE(vj_future_cancel(result));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(result)));
    REQUIRE(vj_promise_resolve(promise1, 10));
    REQUIRE(vj_promise_resolve(promise2, 20));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(result)));

    vj_future_release(future1);
    vj_future_release(future2);
    vj_future_release(result);
    vj_promise_destroy(promise1);
    vj_promise_destroy(promise2);
}

TEST_CASE("future_all_packed_result_ownership") {
    VjFuture* f1 = vj_future_resolved(11);
    VjFuture* f2 = vj_future_resolved(22);
    VjFuture* futures[] = {f1, f2};
    VjFuture* result = vj_future_all(futures, 2);
    REQUIRE(result);
    REQUIRE(result->destroy_value);

    uint64_t packed_bits = 0;
    REQUIRE(vj_future_get(result, &packed_bits, nullptr));
    uint64_t const* packed = static_cast<uint64_t*>((void*)(uintptr_t)packed_bits);
    REQUIRE(packed);
    REQUIRE((11) == (packed[0]));
    REQUIRE((22) == (packed[1]));

    vj_future_release(f1);
    vj_future_release(f2);
    vj_future_release(result);
}

TEST_CASE("future_race_resolved") {
    VjFuture* f1 = vj_future_resolved(1);
    VjFuture* f2 = vj_future_create();  // Pending
    
    VjFuture* futures[] = {f1, f2};
    VjFuture* result = vj_future_race(futures, 2);
    REQUIRE(result);
    
    // f1 is already resolved, so race should complete
    while (!vj_future_is_complete(result)) {}
    
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(result)));
    
    uint64_t value;
    vj_future_get(result, &value, nullptr);
    REQUIRE((1) == (value));
    
    vj_future_release(f1);
    vj_future_release(f2);
    vj_future_release(result);
}

TEST_CASE("future_race_cancelled_input") {
    VjFuture* cancelled = vj_future_create();
    VjFuture* pending = vj_future_create();
    REQUIRE(vj_future_cancel(cancelled));
    VjFuture* futures[] = {cancelled, pending};
    VjFuture* result = vj_future_race(futures, 2);
    REQUIRE(result);
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(result)));

    uint64_t value = 99;
    void* error = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    REQUIRE(!vj_future_get(result, &value, &error));
    REQUIRE((0) == (value));
    REQUIRE((error) == nullptr);

    vj_future_release(cancelled);
    vj_future_release(pending);
    vj_future_release(result);
}

TEST_CASE("future_race_external_cancel_cannot_be_overwritten") {
    VjPromise* promise1 = vj_promise_create();
    VjPromise* promise2 = vj_promise_create();
    VjFuture* future1 = vj_promise_get_future(promise1);
    VjFuture* future2 = vj_promise_get_future(promise2);
    VjFuture* futures[] = {future1, future2};
    VjFuture* result = vj_future_race(futures, 2);
    REQUIRE(result);

    REQUIRE(vj_future_cancel(result));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(result)));
    REQUIRE(vj_promise_resolve(promise1, 10));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(result)));
    REQUIRE(vj_promise_resolve(promise2, 20));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(result)));

    vj_future_release(future1);
    vj_future_release(future2);
    vj_future_release(result);
    vj_promise_destroy(promise1);
    vj_promise_destroy(promise2);
}

TEST_CASE("future_then_cancelled_source") {
    VjFuture* source = vj_future_create();
    REQUIRE(vj_future_cancel(source));
    VjFuture* mapped = vj_future_then(source, double_mapper, nullptr);
    REQUIRE(mapped);
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(mapped)));

    vj_future_release(source);
    vj_future_release(mapped);
}

TEST_CASE("future_then_external_cancel_cannot_be_overwritten") {
    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = vj_promise_get_future(source_promise);
    VjFuture* mapped = vj_future_then(source, double_mapper, nullptr);
    REQUIRE(mapped);
    REQUIRE(vj_future_cancel(mapped));
    REQUIRE(vj_promise_resolve(source_promise, 5));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(mapped)));

    vj_future_release(source);
    vj_future_release(mapped);
    vj_promise_destroy(source_promise);
}

TEST_CASE("future_catch_cancelled_source") {
    VjFuture* source = vj_future_create();
    REQUIRE(vj_future_cancel(source));
    VjFuture* caught = vj_future_catch(source, recover_async_error, nullptr);
    REQUIRE(caught);
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(caught)));

    vj_future_release(source);
    vj_future_release(caught);
}

TEST_CASE("future_catch_external_cancel_cannot_be_overwritten") {
    VjPromise* source_promise = vj_promise_create();
    VjFuture* source = vj_promise_get_future(source_promise);
    VjFuture* caught = vj_future_catch(source, recover_async_error, nullptr);
    REQUIRE(caught);
    REQUIRE(vj_future_cancel(caught));
    int error_value = 41;
    REQUIRE(vj_promise_reject(source_promise, &error_value));
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(caught)));

    vj_future_release(source);
    vj_future_release(caught);
    vj_promise_destroy(source_promise);
}

TEST_CASE("future_then_cancelled_mapped_future") {
    VjFuture* source = vj_future_resolved(5);
    VjFuture* mapped = vj_future_then(source, cancelled_mapper, nullptr);
    REQUIRE(mapped);
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(mapped)));

    vj_future_release(source);
    vj_future_release(mapped);
}

TEST_CASE("future_catch_cancelled_handled_future") {
    int error_value = 42;
    VjFuture* source = vj_future_rejected(&error_value);
    VjFuture* caught = vj_future_catch(source, cancelled_recovery, nullptr);
    REQUIRE(caught);
    REQUIRE((VJ_FUTURE_CANCELLED) == (vj_future_state(caught)));

    vj_future_release(source);
    vj_future_release(caught);
}

static VjFuture* double_mapper(uint64_t value, void* user_data) {
    (void)user_data;
    return vj_future_resolved(value * 2);
}

static VjFuture* cancelled_mapper(uint64_t value, void* user_data) {
    (void)value;
    (void)user_data;
    VjFuture* future = vj_future_create();
    if (future) vj_future_cancel(future);
    return future;
}

static VjFuture* recover_async_error(void* error, void* user_data) {
    REQUIRE(error != nullptr);
    (void)user_data;
    return vj_future_resolved(12);
}

static VjFuture* cancelled_recovery(void* error, void* user_data) {
    (void)error;
    (void)user_data;
    VjFuture* future = vj_future_create();
    if (future) vj_future_cancel(future);
    return future;
}

TEST_CASE("future_then") {
    VjFuture* original = vj_future_resolved(5);
    
    // Double the value
    VjFuture* mapped = vj_future_then(original, double_mapper, nullptr);
    REQUIRE(mapped);
    
    // Wait for completion
    while (!vj_future_is_complete(mapped)) {}
    
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(mapped)));
    
    uint64_t result;
    vj_future_get(mapped, &result, nullptr);
    REQUIRE((10) == (result));
    
    vj_future_release(original);
    vj_future_release(mapped);
}

TEST_CASE("async_combinator_ownership_balance") {
    async_value_retains = 0;
    async_value_releases = 0;
    async_error_retains = 0;
    async_error_releases = 0;
    VjAsyncOwnership const ownership = {
        retain_async_value,  release_async_value,  retain_async_error,
        release_async_error, &async_value_retains,
    };
    vj_async_set_ownership(ownership);

    VjFuture* source = vj_future_resolved(5);
    VjFuture* mapped = vj_future_then(source, double_mapper, nullptr);
    VjFuture* race_left = vj_future_resolved(1);
    VjFuture* race_right = vj_future_resolved(2);
    VjFuture* race_inputs[] = {race_left, race_right};
    VjFuture* raced = vj_future_race(race_inputs, 2);
    int error_value = 400;
    VjFuture* rejected = vj_future_rejected(&error_value);
    VjFuture* caught = vj_future_catch(rejected, recover_async_error, nullptr);

    uint64_t value = 0;
    REQUIRE(vj_future_get(mapped, &value, nullptr));
    REQUIRE((10) == (value));
    REQUIRE(vj_future_get(raced, &value, nullptr));
    REQUIRE(vj_future_get(caught, &value, nullptr));
    REQUIRE((12) == (value));

    vj_future_release(source);
    vj_future_release(mapped);
    REQUIRE((4) == (async_value_releases.load()));
    vj_future_release(race_left);
    vj_future_release(race_right);
    vj_future_release(raced);
    REQUIRE((7) == (async_value_releases.load()));
    vj_future_release(rejected);
    vj_future_release(caught);
    REQUIRE((async_value_retains.load()) == (async_value_releases.load()));
    REQUIRE((async_error_retains.load()) == (async_error_releases.load()));
    vj_async_clear_ownership();
}

TEST_CASE("future_delay") {
    VjFuture* delayed = vj_future_delay(0, nullptr);
    REQUIRE(delayed);
    // Stub returns resolved immediately
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(delayed)));
    vj_future_release(delayed);
}

// ============================================================================
// Async I/O Stub Tests
// ============================================================================

TEST_CASE("async_io_stubs") {
    VjFuture* read_future = vj_async_read_ready(nullptr, 0);
    REQUIRE(read_future);
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(read_future)));
    vj_future_release(read_future);
    
    VjFuture* write_future = vj_async_write_ready(nullptr, 0);
    REQUIRE(write_future);
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(write_future)));
    vj_future_release(write_future);
}

// ============================================================================
// Context Tests
// ============================================================================

static void yielding_task(VjAsyncContext* ctx, void* arg) {
    (void)arg;
    vj_async_yield(ctx);  // Should not crash
    vj_async_return(ctx, 100);
}

TEST_CASE("async_yield") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    
    VjFuture* future = vj_executor_spawn(executor, yielding_task, nullptr);
    vj_executor_tick(executor);
    
    uint64_t result;
    vj_future_get(future, &result, nullptr);
    REQUIRE((100) == (result));
    
    vj_future_release(future);
    vj_executor_destroy(executor);
}

static void throwing_task(VjAsyncContext* ctx, void* arg) {
    vj_async_throw(ctx, arg);
}

TEST_CASE("async_throw") {
    VjExecutorConfig const config = vj_executor_default_config();
    VjAsyncExecutor* executor = vj_executor_create(config);
    
    int error_code = 404;
    VjFuture* future = vj_executor_spawn(executor, throwing_task, &error_code);
    vj_executor_tick(executor);
    
    REQUIRE((VJ_FUTURE_REJECTED) == (vj_future_state(future)));
    
    void* error;
    vj_future_get(future, nullptr, &error);
    REQUIRE((&error_code) == (error));
    
    vj_future_release(future);
    vj_executor_destroy(executor);
}

// ============================================================================
// Work-Stealing Executor Tests
// ============================================================================

TEST_CASE("work_stealing_executor") {
    VjExecutorConfig const config = {.type = VJ_EXECUTOR_WORK_STEALING,
                                     .num_threads = 4,
                                     .task_queue_size = 256,
                                     .enable_steal = true};

    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);
    
    int values[] = {1, 2, 3, 4};
    VjFuture* futures[4];
    
    for (int i = 0; i < 4; i++) {
        futures[i] = vj_executor_spawn(executor, multi_task, &values[i]);
    }
    
    vj_executor_run(executor);
    
    for (int i = 0; i < 4; i++) {
        REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(futures[i])));
        vj_future_release(futures[i]);
    }
    
    vj_executor_destroy(executor);
}

static std::atomic<int> parallel_active{0};
static std::atomic<int> parallel_max_active{0};

static void parallel_task(VjAsyncContext* ctx, void* user_data) {
    (void)user_data;
    const int active = parallel_active.fetch_add(1) + 1;
    int observed = parallel_max_active.load();
    while (active > observed &&
           !parallel_max_active.compare_exchange_weak(observed, active)) {
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    parallel_active.fetch_sub(1);
    vj_async_return(ctx, 1);
}

TEST_CASE("thread_pool_run_executes_tasks_concurrently") {
    VjExecutorConfig const config = {
        .type = VJ_EXECUTOR_THREAD_POOL,
        .num_threads = 4,
        .task_queue_size = 64,
        .enable_steal = false,
    };
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);
    parallel_active = 0;
    parallel_max_active = 0;

    VjFuture* futures[4];
    for (int i = 0; i < 4; ++i) {
        futures[i] = vj_executor_spawn(executor, parallel_task, nullptr);
        REQUIRE(futures[i]);
    }
    vj_executor_run(executor);

    REQUIRE(parallel_max_active.load() >= 2);
    for (VjFuture* future : futures) {
        REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(future)));
        vj_future_release(future);
    }
    vj_executor_destroy(executor);
}

static std::atomic<int> server_requests_handled{0};
static std::atomic<int> game_frames_updated{0};
static std::atomic<int> tool_jobs_completed{0};

static void server_workload_task(VjAsyncContext* ctx, void* arg) {
    server_requests_handled.fetch_add(*static_cast<int*>(arg));
    vj_async_return(ctx, 200);
}

static void game_workload_task(VjAsyncContext* ctx, void* arg) {
    game_frames_updated.fetch_add(*static_cast<int*>(arg));
    vj_async_return(ctx, 16);
}

static void tool_workload_task(VjAsyncContext* ctx, void* arg) {
    tool_jobs_completed.fetch_add(1);
    vj_async_throw(ctx, arg);
}

TEST_CASE("executor_product_workloads_have_deterministic_shutdown") {
    VjExecutorConfig const config = {
        .type = VJ_EXECUTOR_THREAD_POOL,
        .num_threads = 2,
        .task_queue_size = 16,
        .enable_steal = false,
    };
    VjAsyncExecutor* executor = vj_executor_create(config);
    REQUIRE(executor);
    server_requests_handled = 0;
    game_frames_updated = 0;
    tool_jobs_completed = 0;

    int requests = 3;
    int frames = 1;
    int tool_error = 73;
    VjFuture* server = vj_executor_spawn(executor, server_workload_task, &requests);
    VjFuture* game = vj_executor_spawn(executor, game_workload_task, &frames);
    VjFuture* tool = vj_executor_spawn(executor, tool_workload_task, &tool_error);
    REQUIRE(server);
    REQUIRE(game);
    REQUIRE(tool);

    vj_executor_run(executor);

    REQUIRE((3) == (server_requests_handled.load()));
    REQUIRE((1) == (game_frames_updated.load()));
    REQUIRE((1) == (tool_jobs_completed.load()));
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(server)));
    REQUIRE((VJ_FUTURE_RESOLVED) == (vj_future_state(game)));
    REQUIRE((VJ_FUTURE_REJECTED) == (vj_future_state(tool)));
    void* error = nullptr;
    REQUIRE(!vj_future_get(tool, nullptr, &error));
    REQUIRE((&tool_error) == (error));

    vj_future_release(server);
    vj_future_release(game);
    vj_future_release(tool);
    vj_executor_shutdown(executor);
    vj_executor_destroy(executor);
}

// NOLINTEND(bugprone-casting-through-void)
// NOLINTEND(performance-no-int-to-ptr)
// NOLINTEND(readability-function-size)
// NOLINTEND(concurrency-mt-unsafe)
