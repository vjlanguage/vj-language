/**
 * @file async.cpp
 * @brief Implementation of async/await runtime support
 */

#include "../utils/vj_alloc.hpp"
#include "vj/runtime/async_impl.hpp"

#include "vj/async.hpp"
#include "vj/atomics.hpp"
#include "vj/lockfree.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <bit>
#include <chrono>
#include <cstring>
#include <thread>
#include <vector>

#include "../stdlib/task_libuv.hpp"
#include "runtime_callbacks.hpp"
#include "vj/runtime/destruction_order.hpp"
#include <type_traits>

static_assert(std::is_same_v<VjAsyncCallback, vj::runtime::AsyncCallback>);
static_assert(std::is_same_v<VjAsyncTaskFn, vj::runtime::AsyncTaskFn>);
static_assert(std::is_same_v<VjPollFn, vj::runtime::PollFn>);
static_assert(vj::runtime::destruction::AsyncExecutorTeardown::shutdown ==
              vj::runtime::destruction::AsyncExecutorPhase::ShutdownRequested);

// Future references and callback state are transferred through custom atomic
// ownership APIs. clang-analyzer cannot model those retain/release contracts,
// so its malloc lifetime traces are suppressed only for this implementation
// unit; concrete allocation failures still have explicit cleanup paths.
// NOLINTBEGIN(clang-analyzer-unix.Malloc)

namespace vj::runtime {

// Ownership configuration is snapshotted into each future. This allows a
// caller to replace its runtime context without racing with an existing
// future's release path.
namespace {

VjAsyncOwnership g_async_ownership = {};
VjSpinlock g_async_ownership_lock = {};

} // namespace

void async_set_ownership_impl(VjAsyncOwnership ownership) {
    vj_spinlock_lock(&g_async_ownership_lock);
    g_async_ownership = ownership;
    vj_spinlock_unlock(&g_async_ownership_lock);
}

void async_clear_ownership_impl(void) {
    VjAsyncOwnership const empty = {};
    async_set_ownership_impl(empty);
}

namespace {

VjAsyncOwnership async_ownership_snapshot(void) {
    vj_spinlock_lock(&g_async_ownership_lock);
    VjAsyncOwnership ownership = g_async_ownership;
    vj_spinlock_unlock(&g_async_ownership_lock);
    return ownership;
}

void notify_waiters(VjFuture* future);

} // namespace

VjAsyncOwnership async_ownership_snapshot_impl(void) {
    return async_ownership_snapshot();
}


// ============================================================================
// Future Implementation
// ============================================================================

VjFuture* future_create_impl(void) {
    VjFuture* future = static_cast<VjFuture*>(vj_heap_alloc(sizeof(VjFuture)));
    if (!future) return nullptr;

    vj_atomic_int32_init(&future->state, VJ_FUTURE_PENDING);
    vj_atomic_int32_init(&future->ref_count, 1);
    future->result.value = 0;
    future->result.error = nullptr;
    vj_spinlock_init(&future->lock);
    future->waiters = nullptr;
    future->promise = nullptr;
    future->ownership = async_ownership_snapshot();
    future->owns_value = false;
    future->owns_error = false;
    future->retain_value_payload = nullptr;
    future->destroy_value = nullptr;
    future->destroy_value_user_data = nullptr;
    future->release_owner = nullptr;
    future->owner_user_data = nullptr;

    return future;
}

void future_retain_impl(VjFuture* future) {
    if (future) {
        vj_atomic_int32_fetch_add(&future->ref_count, 1, VJ_MO_RELAXED);
    }
}

void future_release_impl(VjFuture* future) {
    if (future) {
        if (vj_atomic_int32_fetch_sub(&future->ref_count, 1, VJ_MO_ACQ_REL) == 1) {
            VjFutureState const state = future_state_impl(future);
            if (state == VJ_FUTURE_RESOLVED) {
                if (future->destroy_value) {
                    future->destroy_value(future->result.value,
                                          future->destroy_value_user_data);
                } else if (future->owns_value && future->ownership.release_value) {
                    future->ownership.release_value(future->result.value,
                                                    future->ownership.user_data);
                }
            } else if (state == VJ_FUTURE_REJECTED &&
                       future->owns_error && future->ownership.release_error) {
                future->ownership.release_error(future->result.error,
                                                future->ownership.user_data);
            }
            // Free waiters
            VjFutureWaiter* waiter = future->waiters;
            while (waiter) {
                VjFutureWaiter* next = waiter->next;
                vj_heap_free(waiter);
                waiter = next;
            }
            if (future->release_owner) {
                future->release_owner(future->owner_user_data);
            }
            vj_heap_free(future);
        }
    }
}

VjFutureState future_state_impl(const VjFuture* future) {
    return (VjFutureState)vj_atomic_int32_load(&future->state, VJ_MO_ACQUIRE);
}

bool future_is_complete_impl(const VjFuture* future) {
    if (!future) return false;
    VjFutureState const state = future_state_impl(future);
    return state == VJ_FUTURE_RESOLVED ||
           state == VJ_FUTURE_REJECTED ||
           state == VJ_FUTURE_CANCELLED;
}

namespace {

VjFutureWaitResult future_read_terminal(VjFuture* future,
                                                uint64_t* out_value,
                                                void** out_error) {
    if (!future) {
        if (out_value) *out_value = 0;
        if (out_error) *out_error = nullptr;
        return VJ_FUTURE_WAIT_INVALID;
    }

    VjFutureState const state = future_state_impl(future);
    if (state == VJ_FUTURE_RESOLVED) {
        if (out_value) *out_value = future->result.value;
        if (out_error) *out_error = nullptr;
        return VJ_FUTURE_WAIT_RESOLVED;
    }
    if (state == VJ_FUTURE_REJECTED) {
        if (out_value) *out_value = 0;
        if (out_error) *out_error = future->result.error;
        return VJ_FUTURE_WAIT_REJECTED;
    }
    if (state == VJ_FUTURE_CANCELLED) {
        if (out_value) *out_value = 0;
        if (out_error) *out_error = nullptr;
        return VJ_FUTURE_WAIT_CANCELLED;
    }
    if (out_value) *out_value = 0;
    if (out_error) *out_error = nullptr;
    return VJ_FUTURE_WAIT_INVALID;
}

} // namespace

bool future_get_impl(VjFuture* future, uint64_t* out_value, void** out_error) {
    if (!future) return false;

    // Preserve the unbounded wait API for callers that explicitly chose it.
    while (!future_is_complete_impl(future)) {
        std::this_thread::yield();
    }
    return future_read_terminal(future, out_value, out_error) == VJ_FUTURE_WAIT_RESOLVED;
}

VjFutureWaitResult future_wait_for_impl(VjFuture* future, uint64_t timeout_ms,
                                      uint64_t* out_value, void** out_error) {
    if (!future) return VJ_FUTURE_WAIT_INVALID;
    if (future_is_complete_impl(future)) {
        return future_read_terminal(future, out_value, out_error);
    }
    if (timeout_ms == 0) return VJ_FUTURE_WAIT_TIMED_OUT;

    const auto started = std::chrono::steady_clock::now();
    while (!future_is_complete_impl(future)) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        if (elapsed >= 0 && static_cast<uint64_t>(elapsed) >= timeout_ms) {
            return VJ_FUTURE_WAIT_TIMED_OUT;
        }
        std::this_thread::yield();
    }
    return future_read_terminal(future, out_value, out_error);
}

bool future_poll_impl(VjFuture* future) {
    return future_is_complete_impl(future);
}

VjFutureSubscription future_subscribe_impl(VjFuture* future, VjAsyncCallback* callback,
                                         void* user_data) {
    if (!future || !callback) return nullptr;
    VjFutureWaiter* waiter = static_cast<VjFutureWaiter*>(vj_heap_alloc(sizeof(VjFutureWaiter)));
    if (!waiter) return nullptr;
    
    waiter->callback = callback;
    waiter->user_data = user_data;
    waiter->task = nullptr;
    waiter->holds_future = false;
    
    vj_spinlock_lock(&future->lock);
    
    // Check if already complete
    if (future_is_complete_impl(future)) {
        vj_spinlock_unlock(&future->lock);

        
        // Call immediately
        VjFutureState const state = future_state_impl(future);
        if (state == VJ_FUTURE_RESOLVED) {
            callback(&future->result.value, nullptr, user_data);
        } else {
            callback(nullptr, future->result.error, user_data);
        }
        vj_heap_free(waiter);
        return nullptr;
    }
    
    // Add to waiter list
    future_retain_impl(future);
    waiter->holds_future = true;
    waiter->next = future->waiters;
    future->waiters = waiter;
    
    vj_spinlock_unlock(&future->lock);
    return waiter;
}

void future_on_complete_impl(VjFuture* future, VjAsyncCallback* callback, void* user_data) {
    (void)future_subscribe_impl(future, callback, user_data);
}

bool future_unsubscribe_impl(VjFuture* future, VjFutureSubscription subscription) {
    if (!future || !subscription) return false;

    bool found = false;
    vj_spinlock_lock(&future->lock);
    VjFutureWaiter** link = &future->waiters;
    while (*link) {
        if (*link == subscription) {
            *link = subscription->next;
            found = true;
            break;
        }
        link = &(*link)->next;
    }
    vj_spinlock_unlock(&future->lock);

    if (!found) return false;
    bool const holds_future = subscription->holds_future;
    vj_heap_free(subscription);
    if (holds_future) future_release_impl(future);
    return true;
}

bool future_cancel_impl(VjFuture* future) {
    int32_t expected = VJ_FUTURE_PENDING;
    bool const cancelled = vj_atomic_int32_compare_exchange_strong(
        &future->state, &expected, VJ_FUTURE_CANCELLED, VJ_MO_ACQ_REL, VJ_MO_RELAXED);
    if (cancelled) notify_waiters(future);
    return cancelled;
}

bool future_try_start_impl(VjFuture* future) {
    if (!future) return false;
    int32_t expected = VJ_FUTURE_PENDING;
    return vj_atomic_int32_compare_exchange_strong(&future->state, &expected,
                                                     VJ_FUTURE_RUNNING,
                                                     VJ_MO_ACQ_REL, VJ_MO_RELAXED);
}

// Helper to notify waiters
namespace {

void notify_waiters(VjFuture* future) {
    // Keep the future alive while callbacks and per-waiter ownership releases
    // run. A callback may release the caller's last external reference.
    future_retain_impl(future);
    vj_spinlock_lock(&future->lock);
    VjFutureWaiter* waiter = future->waiters;
    future->waiters = nullptr;
    vj_spinlock_unlock(&future->lock);

    VjFutureState const state = future_state_impl(future);
    size_t held_future_refs = 0;

    while (waiter) {
        VjFutureWaiter* next = waiter->next;
        
        if (waiter->callback) {
            if (state == VJ_FUTURE_RESOLVED) {
                waiter->callback(&future->result.value, nullptr, waiter->user_data);
            } else {
                waiter->callback(nullptr, future->result.error, waiter->user_data);
            }
        }
        
        // Resume suspended task if any
        if (waiter->task && waiter->task->executor) {
            // Re-queue the task
            waiter->task->state = VJ_ASYNC_TASK_QUEUED;
            vj_mpmc_queue_enqueue(&waiter->task->executor->task_queue,
                                  (uint64_t)(uintptr_t)waiter->task);
        }

        bool const holds_future = waiter->holds_future;
        vj_heap_free(waiter);
        if (holds_future) {
            ++held_future_refs;
        }
        waiter = next;
    }
    while (held_future_refs > 0) {
        future_release_impl(future);
        --held_future_refs;
    }
    future_release_impl(future);
}

} // namespace

// ============================================================================
// Promise Implementation
// ============================================================================

VjPromise* promise_create_impl(void) {
    VjPromise* promise = static_cast<VjPromise*>(vj_heap_alloc(sizeof(VjPromise)));
    if (!promise) return nullptr;
    
    promise->future = future_create_impl();
    if (!promise->future) {
        vj_heap_free(promise);
        return nullptr;
    }
    
    promise->future->promise = promise;
    vj_atomic_bool_init(&promise->completed, false);
    
    return promise;
}

VjFuture* promise_get_future_impl(VjPromise* promise) {
    if (promise) {
        future_retain_impl(promise->future);
        return promise->future;
    }
    return nullptr;
}

namespace {

bool future_complete_state(VjFuture* future, VjFutureState terminal_state,
                           uint64_t value, void* error, bool retain_payload) {
    if (!future) return false;
    if (terminal_state == VJ_FUTURE_RESOLVED) {
        if (retain_payload && future->ownership.retain_value) {
            future->ownership.retain_value(value, future->ownership.user_data);
            future->owns_value = true;
        }
        future->result.value = value;
        future->result.error = nullptr;
    } else {
        if (retain_payload && future->ownership.retain_error) {
            future->ownership.retain_error(error, future->ownership.user_data);
            future->owns_error = true;
        }
        future->result.value = 0;
        future->result.error = error;
    }
    int32_t expected_state = VJ_FUTURE_PENDING;
    bool completed = vj_atomic_int32_compare_exchange_strong(
        &future->state, &expected_state, terminal_state,
        VJ_MO_RELEASE, VJ_MO_RELAXED);
    if (!completed && expected_state == VJ_FUTURE_RUNNING) {
        expected_state = VJ_FUTURE_RUNNING;
        completed = vj_atomic_int32_compare_exchange_strong(
            &future->state, &expected_state, terminal_state,
            VJ_MO_RELEASE, VJ_MO_RELAXED);
    }
    if (!completed) {
        if (terminal_state == VJ_FUTURE_RESOLVED) {
            if (future->owns_value && future->ownership.release_value) {
                future->ownership.release_value(value, future->ownership.user_data);
                future->owns_value = false;
            }
        } else if (future->owns_error && future->ownership.release_error) {
            future->ownership.release_error(error, future->ownership.user_data);
            future->owns_error = false;
        }
        return false;
    }
    notify_waiters(future);
    return true;
}

bool promise_resolve_state(VjPromise* promise, uint64_t value,
                                 bool retain_value) {
    bool expected = false;
    if (!vj_atomic_bool_compare_exchange_strong(&promise->completed, &expected, true,
                                                 VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
        return false;  // Already completed
    }
    return future_complete_state(promise->future, VJ_FUTURE_RESOLVED, value, nullptr,
                                 retain_value);
}

} // namespace

bool future_resolve_impl(VjFuture* future, uint64_t value) {
    return future_complete_state(future, VJ_FUTURE_RESOLVED, value, nullptr, true);
}

bool future_reject_impl(VjFuture* future, void* error) {
    return future_complete_state(future, VJ_FUTURE_REJECTED, 0, error, true);
}

bool promise_resolve_impl(VjPromise* promise, uint64_t value) {
    return promise_resolve_state(promise, value, true);
}

bool promise_reject_impl(VjPromise* promise, void* error) {
    bool expected = false;
    if (!vj_atomic_bool_compare_exchange_strong(&promise->completed, &expected, true,
                                                 VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
        return false;  // Already completed
    }

    return future_reject_impl(promise->future, error);
}

void promise_destroy_impl(VjPromise* promise) {
    if (promise) {
        if (promise->future) {
            promise->future->promise = nullptr;
            future_release_impl(promise->future);
        }
        vj_heap_free(promise);
    }
}

// ============================================================================
// Async Task Implementation
// ============================================================================

namespace {

VjAtomicUint64 g_next_task_id = {};

} // namespace

VjAsyncTask* async_task_create_owned_impl(VjAsyncTaskFn* func, void* arg,
                                        VjAsyncTaskArgOwnership ownership) {
    VjAsyncTask* task = static_cast<VjAsyncTask*>(vj_heap_alloc(sizeof(VjAsyncTask)));
    if (!task) return nullptr;
    
    task->state = VJ_ASYNC_TASK_CREATED;
    task->func = func;
    task->arg = arg;
    task->result_future = future_create_impl();
    task->awaiting = nullptr;
    memset(&task->frame, 0, sizeof(task->frame));
    task->executor = nullptr;
    task->user_data = nullptr;
    task->arg_ownership = ownership;
    task->id = vj_atomic_uint64_fetch_add(&g_next_task_id, 1, VJ_MO_RELAXED);
    task->next = nullptr;
    
    if (!task->result_future) {
        vj_heap_free(task);
        return nullptr;
    }

    if (task->arg_ownership.retain) {
        task->arg_ownership.retain(task->arg, task->arg_ownership.user_data);
    }
    
    return task;
}

VjAsyncTask* async_task_create_impl(VjAsyncTaskFn* func, void* arg) {
    VjAsyncTaskArgOwnership const ownership = {};
    return async_task_create_owned_impl(func, arg, ownership);
}

VjAsyncTaskState async_task_state_impl(const VjAsyncTask* task) {
    return task->state;
}

VjFuture* async_task_future_impl(VjAsyncTask* task) {
    if (task) {
        future_retain_impl(task->result_future);
        return task->result_future;
    }
    return nullptr;
}

void async_task_destroy_impl(VjAsyncTask* task) {
    if (task) {
        if (task->result_future) {
            future_release_impl(task->result_future);
        }
        if (task->awaiting) {
            future_release_impl(task->awaiting);
        }
        if (task->arg_ownership.release) {
            task->arg_ownership.release(task->arg, task->arg_ownership.user_data);
        }
        vj_heap_free(task);
    }
}

// ============================================================================
// Async Context Implementation
// ============================================================================

bool async_await_impl(VjAsyncContext* ctx, VjFuture* future, uint64_t* out_value) {
    if (!ctx || !future || !ctx->task) return false;

    // Resume path: task was re-queued after suspension on this future.
    if (ctx->task->awaiting == future && future_is_complete_impl(future)) {
        ctx->task->state = VJ_ASYNC_TASK_RUNNING;
        future_release_impl(ctx->task->awaiting);
        ctx->task->awaiting = nullptr;
        void* error = nullptr;
        return future_get_impl(future, out_value, &error);
    }

    // Fast path: already complete
    if (future_is_complete_impl(future)) {
        void* error = nullptr;
        return future_get_impl(future, out_value, &error);
    }

    // True return-to-executor suspension: do not cooperatively wait on this
    // activation. The task function must return after false; the executor
    // re-invokes it when `future` completes (stackless resume). Language
    // `await` parks VM frames instead via vj_vm_request_await_suspend.
    ctx->task->state = VJ_ASYNC_TASK_SUSPENDED;
    ctx->task->awaiting = future;
    future_retain_impl(future);

    VjFutureWaiter* waiter = static_cast<VjFutureWaiter*>(vj_heap_alloc(sizeof(VjFutureWaiter)));
    if (!waiter) {
        ctx->task->state = VJ_ASYNC_TASK_RUNNING;
        future_release_impl(ctx->task->awaiting);
        ctx->task->awaiting = nullptr;
        return false;
    }
    waiter->callback = nullptr;
    waiter->user_data = nullptr;
    waiter->task = ctx->task;
    waiter->holds_future = false;
    waiter->next = nullptr;

    vj_spinlock_lock(&future->lock);
    if (future_is_complete_impl(future)) {
        vj_spinlock_unlock(&future->lock);
        vj_heap_free(waiter);
        ctx->task->state = VJ_ASYNC_TASK_RUNNING;
        future_release_impl(ctx->task->awaiting);
        ctx->task->awaiting = nullptr;
        void* error = nullptr;
        return future_get_impl(future, out_value, &error);
    }
    waiter->next = future->waiters;
    future->waiters = waiter;
    vj_spinlock_unlock(&future->lock);

    if (out_value) *out_value = 0;
    return false;
}

void async_yield_impl(VjAsyncContext* ctx) {
    if (ctx && ctx->task) {
        // In real impl, would save state and return to executor
        // Just a no-op in this simplified version
    }
}

void async_return_impl(VjAsyncContext* ctx, uint64_t value) {
    if (ctx && ctx->task && ctx->task->result_future) {
        VjFuture* future = ctx->task->result_future;
        bool retained = false;
        if (future->ownership.retain_value) {
            future->ownership.retain_value(value, future->ownership.user_data);
            future->owns_value = true;
            retained = true;
        }
        future->result.value = value;
        future->result.error = nullptr;

        int32_t expected = VJ_FUTURE_PENDING;
        if (vj_atomic_int32_compare_exchange_strong(&future->state, &expected,
                                                    VJ_FUTURE_RESOLVED,
                                                    VJ_MO_RELEASE, VJ_MO_RELAXED)) {
            notify_waiters(future);
        } else if (retained && future->ownership.release_value) {
            future->ownership.release_value(value, future->ownership.user_data);
            future->owns_value = false;
        }
        ctx->task->state = VJ_ASYNC_TASK_COMPLETED;
    }
}

void async_throw_impl(VjAsyncContext* ctx, void* error) {
    if (ctx && ctx->task && ctx->task->result_future) {
        VjFuture* future = ctx->task->result_future;
        bool retained = false;
        if (future->ownership.retain_error) {
            future->ownership.retain_error(error, future->ownership.user_data);
            future->owns_error = true;
            retained = true;
        }
        future->result.value = 0;
        future->result.error = error;

        int32_t expected = VJ_FUTURE_PENDING;
        if (vj_atomic_int32_compare_exchange_strong(&future->state, &expected,
                                                    VJ_FUTURE_REJECTED,
                                                    VJ_MO_RELEASE, VJ_MO_RELAXED)) {
            notify_waiters(future);
        } else if (retained && future->ownership.release_error) {
            future->ownership.release_error(error, future->ownership.user_data);
            future->owns_error = false;
        }
        ctx->task->state = VJ_ASYNC_TASK_FAILED;
    }
}

// ============================================================================
// Executor Implementation
// ============================================================================

VjExecutorConfig executor_default_config_impl(void) {
    VjExecutorConfig config{};
    config.type = VJ_EXECUTOR_SINGLE_THREADED;
    config.num_threads = 1;
    config.task_queue_size = 1024;
    config.enable_steal = false;
    return config;
}

VjAsyncExecutor* executor_create_impl(VjExecutorConfig config) {
    VjAsyncExecutor* executor = static_cast<VjAsyncExecutor*>(vj_heap_alloc(sizeof(VjAsyncExecutor)));
    if (!executor) return nullptr;

    // Normalize zero values at the owning boundary. A zero worker count is
    // one worker, and a zero queue capacity is the smallest valid bounded
    // queue. Single-threaded mode always has exactly one worker.
    if (config.num_threads == 0 || config.type == VJ_EXECUTOR_SINGLE_THREADED) {
        config.num_threads = 1;
    }
    if (config.task_queue_size == 0) {
        config.task_queue_size = 1;
    }
    
    executor->config = config;
    vj_atomic_bool_init(&executor->running, false);
    vj_atomic_bool_init(&executor->shutdown, false);
    vj_spinlock_init(&executor->lifecycle_lock);

    size_t const queue_size = vj_next_power_of_2(config.task_queue_size);
    if (!vj_mpmc_queue_init(&executor->task_queue, queue_size)) {
        vj_heap_free(executor);
        return nullptr;
    }
    
    vj_atomic_size_init(&executor->task_count, 0);
    vj_atomic_uint64_init(&executor->next_task_id, 0);
    executor->threads = nullptr;
    executor->num_threads = config.num_threads;
    executor->work_queues = nullptr;
    vj_atomic_uint64_init(&executor->tasks_completed, 0);
    vj_atomic_uint64_init(&executor->tasks_failed, 0);
    
    // Work-stealing deques (if enabled)
    if (config.type == VJ_EXECUTOR_WORK_STEALING && config.num_threads > 1) {
        executor->work_queues = static_cast<decltype(executor->work_queues)>(vj_heap_alloc(config.num_threads * sizeof(VjWorkStealingDeque)));
        if (executor->work_queues) {
            for (size_t i = 0; i < config.num_threads; i++) {
                vj_ws_deque_init(&executor->work_queues[i], 256);
            }
        }
    }
    
    return executor;
}

void executor_destroy_impl(VjAsyncExecutor* executor) {
    if (!executor) return;
    
    executor_shutdown_impl(executor);

    // executor_run_impl owns its local worker vector, so the executor storage
    // cannot be released until that call has left the worker loop. This also
    // makes destruction from an external owner deterministic.
    while (vj_atomic_bool_load(&executor->running, VJ_MO_ACQUIRE)) {
        std::this_thread::yield();
    }
    
    vj_mpmc_queue_destroy(&executor->task_queue);
    
    if (executor->work_queues) {
        for (size_t i = 0; i < executor->num_threads; i++) {
            vj_ws_deque_destroy(&executor->work_queues[i]);
        }
        vj_heap_free(executor->work_queues);
    }
    
    vj_heap_free(executor);
}

VjFuture* executor_spawn_owned_impl(VjAsyncExecutor* executor, VjAsyncTaskFn* func, void* arg,
                                  VjAsyncTaskArgOwnership ownership) {
    if (!executor || !func) return nullptr;

    // Admission and shutdown must share one lifecycle boundary. A pre-check
    // alone would still allow a concurrent shutdown to race an enqueue and
    // leave a newly accepted task behind a closed executor.
    vj_spinlock_lock(&executor->lifecycle_lock);
    if (vj_atomic_bool_load(&executor->shutdown, VJ_MO_ACQUIRE)) {
        vj_spinlock_unlock(&executor->lifecycle_lock);
        return nullptr;
    }
    
    VjAsyncTask* task = async_task_create_owned_impl(func, arg, ownership);
    if (!task) {
        vj_spinlock_unlock(&executor->lifecycle_lock);
        return nullptr;
    }
    
    task->executor = executor;
    task->state = VJ_ASYNC_TASK_QUEUED;

    VjFuture* future = async_task_future_impl(task);
    vj_atomic_size_fetch_add(&executor->task_count, 1, VJ_MO_RELAXED);
    
    if (!vj_mpmc_queue_enqueue(&executor->task_queue, (uint64_t)(uintptr_t)task)) {
        vj_atomic_size_fetch_sub(&executor->task_count, 1, VJ_MO_RELAXED);
        async_task_destroy_impl(task);
        vj_spinlock_unlock(&executor->lifecycle_lock);
        return nullptr;
    }
    vj_spinlock_unlock(&executor->lifecycle_lock);
    
    return future;
}

VjFuture* executor_spawn_impl(VjAsyncExecutor* executor, VjAsyncTaskFn* func, void* arg) {
    VjAsyncTaskArgOwnership const ownership = {};
    return executor_spawn_owned_impl(executor, func, arg, ownership);
}

// Simple callback wrapper task
struct SimpleTask {
    vj::runtime::VoidCallback func;
    void* arg;
};

namespace {

void simple_task_wrapper(VjAsyncContext* ctx, void* arg) {
    SimpleTask* st = static_cast<SimpleTask*>(arg);
    if (st && st->func) {
        st->func(st->arg);
    }
    vj_heap_free(st);
    async_return_impl(ctx, 0);
}

} // namespace

bool executor_submit_impl(VjAsyncExecutor* executor, void (*func)(void*), void* arg) {
    SimpleTask* st = static_cast<SimpleTask*>(vj_heap_alloc(sizeof(SimpleTask)));
    if (!st) return false;
    
    st->func = func;
    st->arg = arg;
    
    VjFuture* future = executor_spawn_impl(executor, simple_task_wrapper, st);
    if (!future) {
        vj_heap_free(st);
        return false;
    }
    
    future_release_impl(future);
    return true;
}

namespace {

bool execute_one_task(VjAsyncExecutor* executor) {
    if (!executor) return false;
    
    uint64_t task_ptr;
    if (!vj_mpmc_queue_dequeue(&executor->task_queue, &task_ptr)) {
        return false;  // No work
    }
    
    VjAsyncTask* task = std::bit_cast<VjAsyncTask*>(task_ptr);
    if (!task) return false;
    
    task->state = VJ_ASYNC_TASK_RUNNING;
    
    VjAsyncContext ctx = {
        .task = task,
        .executor = executor
    };
    
    // Run the task
    task->func(&ctx, task->arg);
    
    // Handle completion
    if (task->state == VJ_ASYNC_TASK_COMPLETED) {
        vj_atomic_uint64_fetch_add(&executor->tasks_completed, 1, VJ_MO_RELAXED);
        vj_atomic_size_fetch_sub(&executor->task_count, 1, VJ_MO_RELAXED);
        async_task_destroy_impl(task);
    } else if (task->state == VJ_ASYNC_TASK_FAILED) {
        vj_atomic_uint64_fetch_add(&executor->tasks_failed, 1, VJ_MO_RELAXED);
        vj_atomic_size_fetch_sub(&executor->task_count, 1, VJ_MO_RELAXED);
        async_task_destroy_impl(task);
    } else if (task->state == VJ_ASYNC_TASK_SUSPENDED) {
        // Task is waiting, will be re-queued when awaited future completes
    }
    
    return true;
}

} // namespace

bool executor_tick_impl(VjAsyncExecutor* executor) {
    return execute_one_task(executor);
}

void executor_run_impl(VjAsyncExecutor* executor) {
    if (!executor) return;

    bool expected_running = false;
    if (!vj_atomic_bool_compare_exchange_strong(&executor->running,
                                                 &expected_running,
                                                 true,
                                                 VJ_MO_ACQ_REL,
                                                 VJ_MO_ACQUIRE)) {
        return;
    }
    
    if (executor->config.type == VJ_EXECUTOR_SINGLE_THREADED ||
        executor->num_threads <= 1) {
        while (!vj_atomic_bool_load(&executor->shutdown, VJ_MO_ACQUIRE)) {
            if (!execute_one_task(executor)) {
                if (vj_atomic_size_load(&executor->task_count, VJ_MO_ACQUIRE) == 0) {
                    break;
                }
                std::this_thread::yield();
            }
        }
    } else {
        const size_t worker_count = executor->num_threads;
        std::vector<std::thread> workers;
        workers.reserve(worker_count);
        for (size_t i = 0; i < worker_count; ++i) {
            workers.emplace_back([executor]() {
                while (!vj_atomic_bool_load(&executor->shutdown, VJ_MO_ACQUIRE)) {
                    if (!execute_one_task(executor)) {
                        if (vj_atomic_size_load(&executor->task_count, VJ_MO_ACQUIRE) == 0) {
                            break;
                        }
                        std::this_thread::yield();
                    }
                }
            });
        }
        for (std::thread& worker : workers) {
            worker.join();
        }
    }
    
    vj_atomic_bool_store(&executor->running, false, VJ_MO_RELEASE);
}

void executor_shutdown_impl(VjAsyncExecutor* executor) {
    if (executor) {
        std::vector<VjAsyncTask*> queued_tasks;
        vj_spinlock_lock(&executor->lifecycle_lock);
        vj_atomic_bool_store(&executor->shutdown, true, VJ_MO_RELEASE);

        uint64_t task_ptr;
        while (vj_mpmc_queue_dequeue(&executor->task_queue, &task_ptr)) {
            // NOLINTNEXTLINE(misc-const-correctness): queued mutable tasks are handed to cancellation.
            VjAsyncTask* task = std::bit_cast<VjAsyncTask*>(task_ptr);
            if (!task) continue;
            queued_tasks.push_back(task);
            vj_atomic_size_fetch_sub(&executor->task_count, 1, VJ_MO_RELAXED);
        }
        vj_spinlock_unlock(&executor->lifecycle_lock);

        // Complete queued tasks as cancelled outside the lifecycle lock so
        // user subscriptions cannot deadlock shutdown by submitting work.
        for (VjAsyncTask* task : queued_tasks) {
            future_cancel_impl(task->result_future);
            async_task_destroy_impl(task);
        }
    }
}

bool executor_is_running_impl(const VjAsyncExecutor* executor) {
    return (executor != nullptr) && vj_atomic_bool_load(&executor->running, VJ_MO_ACQUIRE);
}

size_t executor_pending_count_impl(const VjAsyncExecutor* executor) {
    if (!executor) return 0;
    return vj_atomic_size_load(&executor->task_count, VJ_MO_RELAXED);
}

// ============================================================================
// Global Executor
// ============================================================================

namespace {

VjAsyncExecutor* g_global_executor = nullptr;
VjSpinlock g_global_executor_lock = {};

} // namespace

VjAsyncExecutor* executor_global_impl(void) {
    if (!g_global_executor) {
        vj_spinlock_lock(&g_global_executor_lock);
        if (!g_global_executor) {
            g_global_executor = executor_create_impl(executor_default_config_impl());
        }
        vj_spinlock_unlock(&g_global_executor_lock);
    }
    return g_global_executor;
}

void executor_global_init_impl(VjExecutorConfig config) {
    vj_spinlock_lock(&g_global_executor_lock);
    if (g_global_executor) {
        executor_destroy_impl(g_global_executor);
    }
    g_global_executor = executor_create_impl(config);
    vj_spinlock_unlock(&g_global_executor_lock);
}

void executor_global_shutdown_impl(void) {
    vj_spinlock_lock(&g_global_executor_lock);
    if (g_global_executor) {
        executor_destroy_impl(g_global_executor);
        g_global_executor = nullptr;
    }
    vj_spinlock_unlock(&g_global_executor_lock);
}

// ============================================================================
// Utility Functions
// ============================================================================

VjFuture* future_resolved_impl(uint64_t value) {
    VjPromise* promise = promise_create_impl();
    if (!promise) return nullptr;
    
    promise_resolve_impl(promise, value);
    VjFuture* future = promise_get_future_impl(promise);
    promise_destroy_impl(promise);
    
    return future;
}

VjFuture* future_rejected_impl(void* error) {
    VjPromise* promise = promise_create_impl();
    if (!promise) return nullptr;
    
    promise_reject_impl(promise, error);
    VjFuture* future = promise_get_future_impl(promise);
    promise_destroy_impl(promise);
    
    return future;
}

// All futures combinator state
struct AllPackedResults {
    VjAtomicSize refs;
    size_t count;
    uint64_t values[1];
};

struct AllState {
    VjPromise* result_promise;
    VjAtomicSize remaining;
    AllPackedResults* results;
    size_t count;
    VjAtomicBool failed;
};

struct AllCallbackState {
    AllState* state;
    size_t index;
    VjFuture* source_future;
    VjAsyncOwnership ownership;
};

struct AllElementOwnership {
    VjAsyncOwnership ownership;
    VjAsyncPayloadRetainFn* retain_payload;
    VjAsyncPayloadDestroyFn* destroy_payload;
    void* payload_user_data;
};

namespace {

AllElementOwnership* all_packed_ownerships(AllPackedResults* results) {
    return reinterpret_cast<AllElementOwnership*>(results->values + results->count);
}

AllPackedResults* all_packed_header(uint64_t values_bits) {
    if (!values_bits) return nullptr;
    return reinterpret_cast<AllPackedResults*>(
        std::bit_cast<uint8_t*>(values_bits) - offsetof(AllPackedResults, values));
}

void release_all_results(AllPackedResults* results) {
    if (!results) return;
    if (vj_atomic_size_fetch_sub(&results->refs, 1, VJ_MO_ACQ_REL) != 1) return;
    AllElementOwnership const* ownerships = all_packed_ownerships(results);
    for (size_t i = 0; i < results->count; ++i) {
        if (ownerships[i].destroy_payload) {
            ownerships[i].destroy_payload(results->values[i], ownerships[i].payload_user_data);
        } else if (ownerships[i].ownership.release_value) {
            ownerships[i].ownership.release_value(results->values[i],
                                                  ownerships[i].ownership.user_data);
        }
    }
    vj_heap_free(results);
}

void retain_all_results(uint64_t value_bits, void* /*unused*/) {
    AllPackedResults* results = all_packed_header(value_bits);
    if (results) vj_atomic_size_fetch_add(&results->refs, 1, VJ_MO_RELAXED);
}

void destroy_all_results(uint64_t value_bits, void* /*unused*/) {
    release_all_results(all_packed_header(value_bits));
}

void all_callback(void* result, void* error, void* user_data) {
    AllCallbackState* callback_state = static_cast<AllCallbackState*>(user_data);
    AllState* state = callback_state->state;
    bool const cancelled = future_state_impl(callback_state->source_future) == VJ_FUTURE_CANCELLED;

    if (cancelled) {
        bool expected = false;
        if (vj_atomic_bool_compare_exchange_strong(&state->failed, &expected, true,
                                                    VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
            future_cancel_impl(state->result_promise->future);
        }
    }

    if (result && !cancelled) {
        state->results->values[callback_state->index] = *(uint64_t*)result;
        AllElementOwnership* element = &all_packed_ownerships(state->results)[callback_state->index];
        element->ownership = callback_state->ownership;
        element->retain_payload = callback_state->source_future->retain_value_payload;
        element->destroy_payload = callback_state->source_future->destroy_value;
        element->payload_user_data = callback_state->source_future->destroy_value_user_data;
        if (element->retain_payload) {
            element->retain_payload(state->results->values[callback_state->index],
                                    element->payload_user_data);
        } else if (callback_state->ownership.retain_value) {
            callback_state->ownership.retain_value(
                state->results->values[callback_state->index],
                callback_state->ownership.user_data);
        }
    }
    
    if (error) {
        bool expected = false;
        if (vj_atomic_bool_compare_exchange_strong(&state->failed, &expected, true,
                                                    VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
            state->result_promise->future->ownership = callback_state->ownership;
            promise_reject_impl(state->result_promise, error);
        }
    }
    
    if (vj_atomic_size_fetch_sub(&state->remaining, 1, VJ_MO_ACQ_REL) == 1) {
        // Last one, resolve
        if (!vj_atomic_bool_load(&state->failed, VJ_MO_ACQUIRE)) {
            // Pack results as array pointer
            if (!promise_resolve_state(state->result_promise,
                                      (uint64_t)(uintptr_t)state->results->values, false)) {
                release_all_results(state->results);
                state->results = nullptr;
            }
        } else {
            release_all_results(state->results);
            state->results = nullptr;
        }
        promise_destroy_impl(state->result_promise);
        vj_heap_free(state);
    }

    vj_heap_free(callback_state);
}

} // namespace

VjFuture* future_all_impl(VjFuture** futures, size_t count) {
    if (!futures || count == 0) {
        return future_resolved_impl(0);
    }
    
    AllState* state = static_cast<AllState*>(vj_heap_alloc(sizeof(AllState)));
    if (!state) return nullptr;
    
    state->result_promise = promise_create_impl();
    if (!state->result_promise) {
        vj_heap_free(state);
        return nullptr;
    }

    size_t const results_size = sizeof(AllPackedResults) - sizeof(uint64_t) +
                                (count * sizeof(uint64_t)) + (count * sizeof(AllElementOwnership));
    state->results = static_cast<AllPackedResults*>(vj_heap_calloc(1, results_size));
    if (!state->results) {
        promise_destroy_impl(state->result_promise);
        vj_heap_free(state);
        return nullptr;
    }
    
    vj_atomic_size_init(&state->remaining, count);
    state->count = count;
    state->results->count = count;
    vj_atomic_size_init(&state->results->refs, 1);
    vj_atomic_bool_init(&state->failed, false);
    
    VjFuture* result = promise_get_future_impl(state->result_promise);
    result->retain_value_payload = retain_all_results;
    result->destroy_value = destroy_all_results;

    for (size_t i = 0; i < count; i++) {
        AllCallbackState* callback_state =
            static_cast<AllCallbackState*>(vj_heap_alloc(sizeof(AllCallbackState)));
        if (!callback_state) {
            promise_destroy_impl(state->result_promise);
            release_all_results(state->results);
            vj_heap_free(state);
            future_release_impl(result);
            return nullptr;
        }
        callback_state->state = state;
        callback_state->index = i;
        callback_state->source_future = futures[i];
        callback_state->ownership = futures[i] ? futures[i]->ownership : VjAsyncOwnership{};
        future_on_complete_impl(futures[i], all_callback, callback_state);
    }
    
    return result;
}

// Race combinator state
struct RaceState;

struct RaceCallbackState {
    RaceState* state;
    VjFuture* source_future;
    VjAsyncOwnership ownership;
};

struct RaceState {
    VjPromise* result_promise;
    VjAtomicBool completed;
    VjAtomicSize callback_refs;
    RaceCallbackState* callbacks;
};

namespace {

void race_state_release(RaceState* state) {
    if (vj_atomic_size_fetch_sub(&state->callback_refs, 1, VJ_MO_ACQ_REL) == 1) {
        vj_heap_free(state->callbacks);
        vj_heap_free(state);
    }
}

void race_callback(void* result, void* error, void* user_data) {
    RaceCallbackState const* callback_state = static_cast<RaceCallbackState*>(user_data);
    RaceState* state = callback_state->state;
    bool const cancelled = future_state_impl(callback_state->source_future) == VJ_FUTURE_CANCELLED;

    bool expected = false;
    if (vj_atomic_bool_compare_exchange_strong(&state->completed, &expected, true,
                                                VJ_MO_ACQ_REL, VJ_MO_RELAXED)) {
        state->result_promise->future->ownership = callback_state->ownership;
        if (cancelled) {
            future_cancel_impl(state->result_promise->future);
        } else if (error) {
            promise_reject_impl(state->result_promise, error);
        } else if (result) {
            uint64_t const value = *(uint64_t*)result;
            VjFuture* derived = state->result_promise->future;
            if (callback_state->source_future->retain_value_payload) {
                derived->retain_value_payload = callback_state->source_future->retain_value_payload;
                derived->destroy_value = callback_state->source_future->destroy_value;
                derived->destroy_value_user_data =
                    callback_state->source_future->destroy_value_user_data;
                derived->retain_value_payload(value, derived->destroy_value_user_data);
                if (!promise_resolve_state(state->result_promise, value, false)) {
                    derived->destroy_value(value, derived->destroy_value_user_data);
                    derived->retain_value_payload = nullptr;
                    derived->destroy_value = nullptr;
                    derived->destroy_value_user_data = nullptr;
                }
            } else {
                promise_resolve_impl(state->result_promise, value);
            }
        } else {
            promise_resolve_impl(state->result_promise, 0);
        }
        promise_destroy_impl(state->result_promise);
        state->result_promise = nullptr;
    }
    race_state_release(state);
}

} // namespace

VjFuture* future_race_impl(VjFuture** futures, size_t count) {
    if (!futures || count == 0) {
        return future_resolved_impl(0);
    }
    
    RaceState* state = static_cast<RaceState*>(vj_heap_alloc(sizeof(RaceState)));
    if (!state) return nullptr;
    
    state->result_promise = promise_create_impl();
    if (!state->result_promise) {
        vj_heap_free(state);
        return nullptr;
    }
    
    vj_atomic_bool_init(&state->completed, false);
    vj_atomic_size_init(&state->callback_refs, 1);
    state->callbacks = static_cast<RaceCallbackState*>(
        vj_heap_calloc(count, sizeof(RaceCallbackState)));
    if (!state->callbacks) {
        promise_destroy_impl(state->result_promise);
        vj_heap_free(state);
        return nullptr;
    }
    
    VjFuture* result = promise_get_future_impl(state->result_promise);
    
    for (size_t i = 0; i < count; i++) {
        state->callbacks[i].state = state;
        state->callbacks[i].source_future = futures[i];
        state->callbacks[i].ownership = futures[i] ? futures[i]->ownership
                                                   : VjAsyncOwnership{};
        vj_atomic_size_fetch_add(&state->callback_refs, 1, VJ_MO_RELAXED);
        future_on_complete_impl(futures[i], race_callback, &state->callbacks[i]);
    }

    // Release the registration sentinel. Each callback owns one remaining ref.
    race_state_release(state);
    
    return result;
}

// Delay future (simplified - doesn't actually use timer)
VjFuture* future_delay_impl(uint64_t milliseconds, VjAsyncExecutor* executor) {
    (void)executor;
    (void)milliseconds;
    // In a real implementation, would schedule timer
    // For now, just return resolved immediately
    return future_resolved_impl(0);
}

// Then combinator
struct ThenState {
    VjFutureMapper* mapper;
    void* user_data;
    VjPromise* result_promise;
    VjFuture* source_future;
};

namespace {

void then_callback(void* result, void* error, void* user_data) {
    ThenState* state = static_cast<ThenState*>(user_data);

    if (future_state_impl(state->source_future) == VJ_FUTURE_CANCELLED) {
        future_cancel_impl(state->result_promise->future);
    } else if (error) {
        promise_reject_impl(state->result_promise, error);
    } else if (result) {
        VjFuture* mapped = state->mapper(*(uint64_t*)result, state->user_data);
        if (mapped) {
            // Chain the futures
            state->result_promise->future->ownership = mapped->ownership;
            uint64_t value;
            void* err = nullptr;
            if (future_get_impl(mapped, &value, &err)) {
                VjFuture* derived = state->result_promise->future;
                if (mapped->retain_value_payload) {
                    derived->retain_value_payload = mapped->retain_value_payload;
                    derived->destroy_value = mapped->destroy_value;
                    derived->destroy_value_user_data = mapped->destroy_value_user_data;
                    derived->retain_value_payload(value, derived->destroy_value_user_data);
                    if (!promise_resolve_state(state->result_promise, value, false)) {
                        derived->destroy_value(value, derived->destroy_value_user_data);
                        derived->retain_value_payload = nullptr;
                        derived->destroy_value = nullptr;
                        derived->destroy_value_user_data = nullptr;
                    }
                } else {
                    promise_resolve_impl(state->result_promise, value);
                }
            } else if (future_state_impl(mapped) == VJ_FUTURE_CANCELLED) {
                future_cancel_impl(state->result_promise->future);
            } else {
                promise_reject_impl(state->result_promise, err);
            }
            future_release_impl(mapped);
        } else {
            promise_resolve_impl(state->result_promise, 0);
        }
    }
    
    promise_destroy_impl(state->result_promise);
    vj_heap_free(state);
}

} // namespace

VjFuture* future_then_impl(VjFuture* future, VjFutureMapper* mapper, void* user_data) {
    if (!future || !mapper) return nullptr;
    
    ThenState* state = static_cast<ThenState*>(vj_heap_alloc(sizeof(ThenState)));
    if (!state) return nullptr;
    
    state->mapper = mapper;
    state->user_data = user_data;
    state->result_promise = promise_create_impl();
    state->source_future = future;
    
    if (!state->result_promise) {
        vj_heap_free(state);
        return nullptr;
    }
    
    state->result_promise->future->ownership = future->ownership;
    VjFuture* result = promise_get_future_impl(state->result_promise);
    future_on_complete_impl(future, then_callback, state);
    
    return result;
}

// Catch combinator
struct CatchState {
    VjFutureErrorHandler* handler;
    void* user_data;
    VjPromise* result_promise;
    VjFuture* source_future;
};

namespace {

void catch_callback(void* result, void* error, void* user_data) {
    CatchState* state = static_cast<CatchState*>(user_data);

    if (future_state_impl(state->source_future) == VJ_FUTURE_CANCELLED) {
        future_cancel_impl(state->result_promise->future);
    } else if (error) {
        VjFuture* handled = state->handler(error, state->user_data);
        if (handled) {
            state->result_promise->future->ownership = handled->ownership;
            uint64_t value;
            void* err;
            if (future_get_impl(handled, &value, &err)) {
                VjFuture* derived = state->result_promise->future;
                if (handled->retain_value_payload) {
                    derived->retain_value_payload = handled->retain_value_payload;
                    derived->destroy_value = handled->destroy_value;
                    derived->destroy_value_user_data = handled->destroy_value_user_data;
                    derived->retain_value_payload(value, derived->destroy_value_user_data);
                    if (!promise_resolve_state(state->result_promise, value, false)) {
                        derived->destroy_value(value, derived->destroy_value_user_data);
                        derived->retain_value_payload = nullptr;
                        derived->destroy_value = nullptr;
                        derived->destroy_value_user_data = nullptr;
                    }
                } else {
                    promise_resolve_impl(state->result_promise, value);
                }
            } else if (future_state_impl(handled) == VJ_FUTURE_CANCELLED) {
                future_cancel_impl(state->result_promise->future);
            } else {
                promise_reject_impl(state->result_promise, err);
            }
            future_release_impl(handled);
        } else {
            promise_resolve_impl(state->result_promise, 0);
        }
    } else if (result) {
        uint64_t const value = *(uint64_t*)result;
        VjFuture* derived = state->result_promise->future;
        if (state->source_future->retain_value_payload) {
            derived->retain_value_payload = state->source_future->retain_value_payload;
            derived->destroy_value = state->source_future->destroy_value;
            derived->destroy_value_user_data = state->source_future->destroy_value_user_data;
            derived->retain_value_payload(value, derived->destroy_value_user_data);
            if (!promise_resolve_state(state->result_promise, value, false)) {
                derived->destroy_value(value, derived->destroy_value_user_data);
                derived->retain_value_payload = nullptr;
                derived->destroy_value = nullptr;
                derived->destroy_value_user_data = nullptr;
            }
        } else {
            promise_resolve_impl(state->result_promise, value);
        }
    }
    
    promise_destroy_impl(state->result_promise);
    vj_heap_free(state);
}

} // namespace

VjFuture* future_catch_impl(VjFuture* future, VjFutureErrorHandler* handler, void* user_data) {
    if (!future || !handler) return nullptr;
    
    CatchState* state = static_cast<CatchState*>(vj_heap_alloc(sizeof(CatchState)));
    if (!state) return nullptr;
    
    state->handler = handler;
    state->user_data = user_data;
    state->result_promise = promise_create_impl();
    state->source_future = future;
    
    if (!state->result_promise) {
        vj_heap_free(state);
        return nullptr;
    }
    
    state->result_promise->future->ownership = future->ownership;
    VjFuture* result = promise_get_future_impl(state->result_promise);
    future_on_complete_impl(future, catch_callback, state);
    
    return result;
}

// Async I/O stubs
VjFuture* async_read_ready_impl(VjAsyncExecutor* executor, int fd) {
    (void)executor;
    (void)fd;
    // Would integrate with epoll/kqueue/IOCP in real implementation
    return future_resolved_impl(1);
}

VjFuture* async_write_ready_impl(VjAsyncExecutor* executor, int fd) {
    (void)executor;
    (void)fd;
    return future_resolved_impl(1);
}

// NOLINTEND(clang-analyzer-unix.Malloc)
}  // namespace vj::runtime
