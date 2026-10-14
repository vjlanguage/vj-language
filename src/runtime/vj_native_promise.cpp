/** @file vj_native_promise.cpp */
#include "vj/runtime/vj_native_promise_impl.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "vj/runtime/vj_native_promise_runtime_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/async.hpp"
#include "vj/js_promise.hpp"
#include "vj/process_args.hpp"
#include "vj/event_loop.hpp"
#include "vj/runtime/event_loop_impl.hpp"
#include "vj/runtime/vj_native_task_runtime_impl.hpp"
#include "vj/runtime/vj_native_task_impl.hpp"
#include "vj/runtime/vj_native_closure_runtime_impl.hpp"
#include "vj/runtime/js_promise_impl.hpp"
#include "vj/exceptions.hpp"
#include "stdlib/task_libuv.hpp"

#include <chrono>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <setjmp.h>
#include <thread>

extern "C" vj::runtime::VjHttpResponseSink* vj_net_http_current_response_sink(void);
extern "C" bool vj_net_http_response_task_acquire(
    vj::runtime::VjHttpResponseSink* sink);
extern "C" void vj_net_http_response_task_release(
    vj::runtime::VjHttpResponseSink* sink);

namespace vj::runtime {

thread_local bool g_native_tail_await_call = false;

static void native_async_promise_bind_future(VjJsPromiseHandle promise,
                                             VjFuture* future) {
    (void)js_promise_bind_native_future_impl(promise, future);
}

static void native_async_promise_unbind_future(VjJsPromiseHandle promise) {
    js_promise_unbind_native_future_impl(promise);
}

static VjFuture* native_async_promise_lookup_future(VjJsPromiseHandle promise) {
    return js_promise_lookup_native_future_impl(promise);
}

void native_host_finish_main_turn_impl(void) {
    native_promise_ensure_host_impl();
    if (vj_js_promise_flush_unhandled_rejections()) {
        vj_process_exit_current(1);
    }
}

bool native_process_on_unhandled_rejection_impl(int64_t handler_bits) {
    native_promise_ensure_host_impl();
    vj_js_promise_set_unhandled_rejection_handler(static_cast<uint64_t>(handler_bits));
    return true;
}

int64_t native_promise_new_impl(void) {
    native_promise_ensure_host_impl();
    return static_cast<int64_t>(vj_js_promise_box_handle(vj_js_promise_create()));
}

bool native_promise_resolve_impl(int64_t handle, int64_t value_bits) {
    native_promise_ensure_host_impl();
    return vj_js_promise_resolve(
        static_cast<VjJsPromiseHandle>(native_promise_handle_from_bits_impl(handle)),
        static_cast<uint64_t>(vj_box_any_value_bits(value_bits)));
}

bool native_promise_reject_impl(int64_t handle, int64_t reason_bits) {
    native_promise_ensure_host_impl();
    return vj_js_promise_reject(
        static_cast<VjJsPromiseHandle>(native_promise_handle_from_bits_impl(handle)),
        static_cast<uint64_t>(vj_box_any_value_bits(reason_bits)));
}

int64_t native_promise_then_impl(int64_t handle, int64_t on_fulfilled_bits,
                                 int64_t on_rejected_bits) {
    native_promise_ensure_host_impl();
    uint64_t const fulfilled = native_promise_callback_bits_impl(on_fulfilled_bits);
    uint64_t const rejected = native_promise_callback_bits_impl(on_rejected_bits);
    return static_cast<int64_t>(vj_js_promise_box_handle(vj_js_promise_then(
        static_cast<VjJsPromiseHandle>(native_promise_handle_from_bits_impl(handle)),
        fulfilled, rejected)));
}

int64_t native_promise_finally_impl(int64_t handle, int64_t on_finally_bits) {
    native_promise_ensure_host_impl();
    uint64_t const finally_bits = native_promise_callback_bits_impl(on_finally_bits);
    return static_cast<int64_t>(vj_js_promise_box_handle(vj_js_promise_finally(
        static_cast<VjJsPromiseHandle>(native_promise_handle_from_bits_impl(handle)),
        finally_bits)));
}

VjNativeString* native_promise_state_impl(int64_t handle) {
    const char* state = "invalid";
    VjJsPromiseHandle const promise = static_cast<VjJsPromiseHandle>(
        native_promise_handle_from_bits_impl(handle));
    if (vj_js_promise_is_handle(promise)) {
        if (vj_js_promise_state(promise) == VJ_JS_PROMISE_REJECTED) {
            vj_js_promise_mark_handled(promise);
        }
        switch (vj_js_promise_state(promise)) {
            case VJ_JS_PROMISE_FULFILLED: state = "fulfilled"; break;
            case VJ_JS_PROMISE_REJECTED: state = "rejected"; break;
            case VJ_JS_PROMISE_PENDING: default: state = "pending"; break;
        }
    }
    return native_make_string_cstr_impl(state);
}

int64_t native_promise_result_impl(int64_t handle) {
    VjJsPromiseHandle const promise = static_cast<VjJsPromiseHandle>(
        native_promise_handle_from_bits_impl(handle));
    if (!vj_js_promise_is_handle(promise)) return 0;
    if (vj_js_promise_state(promise) == VJ_JS_PROMISE_PENDING) return 0;
    if (vj_js_promise_state(promise) == VJ_JS_PROMISE_REJECTED) {
        vj_js_promise_mark_handled(promise);
    }
    return static_cast<int64_t>(vj_js_promise_result_bits(promise));
}

bool native_promise_is_promise_impl(int64_t handle) {
    return vj_js_promise_unbox_value_bits(static_cast<uint64_t>(handle)) > 0;
}

int64_t native_promise_wait_settled_impl(int64_t handle) {
    native_promise_ensure_host_impl();
    VjJsPromiseHandle const promise = static_cast<VjJsPromiseHandle>(
        native_promise_handle_from_bits_impl(handle));
    if (!vj_js_promise_is_handle(promise)) return 0;
    vj_js_promise_mark_handled(promise);

    while (vj_js_promise_state(promise) == VJ_JS_PROMISE_PENDING) {
        size_t const pumped = vj_native_task_pump(16);
        size_t drained = vj_event_loop_drain_once();
        if (vj_task_uv_available() && vj_task_uv_loop_alive()) {
            (void)vj_task_uv_run_once();
            drained += vj_event_loop_drain_once();
        } else if (vj_task_uv_available()) {
            (void)vj_task_uv_pump();
            drained += vj_event_loop_drain_once();
        }
        if (vj_js_promise_state(promise) != VJ_JS_PROMISE_PENDING) break;
        if (pumped == 0 && drained == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    if (vj_js_promise_state(promise) == VJ_JS_PROMISE_REJECTED) {
        int64_t const reason = static_cast<int64_t>(vj_js_promise_result_bits(promise));
        vj_native_throw(reason);
        return 0;
    }
    return static_cast<int64_t>(vj_js_promise_result_bits(promise));
}

namespace {

struct NativePromiseFromBodyState {
    VjJsPromiseHandle promise = 0;
    vj::runtime::NativeTaskHandle task_handle = 0;
    vj::runtime::VjHttpResponseSink* response_sink = nullptr;
    bool response_sink_acquired = false;

    void reset() noexcept {
        promise = 0;
        task_handle = 0;
        response_sink = nullptr;
        response_sink_acquired = false;
    }
};

// Async-function activation metadata is short-lived and always returns through
// the owner completion callback. Keep the allocation separate from the public
// Promise and task ownership, then recycle it on the owner thread. This is the
// same separation V8 uses between a resumable async activation and the
// user-visible Promise: reuse metadata without reusing semantic state.
class NativePromiseFromBodyStatePool {
public:
    static constexpr std::size_t kMaxEntries = 64;

    ~NativePromiseFromBodyStatePool() {
        for (std::size_t index = 0; index < count_; ++index) {
            delete entries_[index];
        }
    }

    NativePromiseFromBodyState* take() {
        if (count_ == 0) {
            return new (std::nothrow) NativePromiseFromBodyState{};
        }
        NativePromiseFromBodyState* const state = entries_[--count_];
        entries_[count_] = nullptr;
        state->reset();
        return state;
    }

    bool recycle(NativePromiseFromBodyState* state) noexcept {
        if (!state || count_ == kMaxEntries) return false;
        state->reset();
        entries_[count_++] = state;
        return true;
    }

private:
    std::array<NativePromiseFromBodyState*, kMaxEntries> entries_{};
    std::size_t count_ = 0;
};

thread_local NativePromiseFromBodyStatePool g_native_promise_body_state_pool;

struct NativePromiseTaskCleanup {
    vj::runtime::NativeTaskHandle task_handle = 0;
};

static bool native_async_trace_enabled() {
    return ::vj::runtime::runtime_diagnostic_config().native_async_trace_enabled;
}

static void native_close_async_body_task(void* user_data) {
    auto* const cleanup = static_cast<NativePromiseTaskCleanup*>(user_data);
    if (!cleanup) return;
    bool const closed = vj::runtime::native_task_close_impl(cleanup->task_handle);
    if (::vj::runtime::runtime_diagnostic_config().native_async_trace_set) {
        std::fprintf(stderr, "[VJ_NATIVE_ASYNC] task.cleanup handle=%llu closed=%d\n",
                     static_cast<unsigned long long>(cleanup->task_handle), closed ? 1 : 0);
    }
    delete cleanup;
}

static void native_discard_async_body_task_cleanup(void* user_data) {
    delete static_cast<NativePromiseTaskCleanup*>(user_data);
}

static void native_on_async_body_complete(void* result, void* error, void* user_data) {
    auto* state = static_cast<NativePromiseFromBodyState*>(user_data);
    if (!state) return;
    if (native_async_trace_enabled()) {
        std::fprintf(stderr, "[VJ_NATIVE_ASYNC] body.complete handle=%llu error=%d\n",
                     static_cast<unsigned long long>(state->task_handle), error ? 1 : 0);
    }

    if (error) {
        uint64_t reason_bits = 0;
        if (!native_promise_async_error_value_impl(error, &reason_bits) || reason_bits == 0) {
            reason_bits = static_cast<uint64_t>(vj_box_any_value_bits(0));
        } else {
            reason_bits = native_promise_reject_reason_bits_impl(reason_bits);
        }
        (void)vj_js_promise_reject(state->promise, reason_bits);
    } else if (result) {
        if (native_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] body.result handle=%llu bits=0x%016llx\n",
                         static_cast<unsigned long long>(state->task_handle),
                         static_cast<unsigned long long>(*static_cast<uint64_t*>(result)));
        }
        (void)vj_js_promise_resolve(state->promise, *static_cast<uint64_t*>(result));
    } else {
        (void)vj_js_promise_reject(state->promise, 0);
    }

    // The public Promise is now settled. Any later await must use the normal
    // Promise path; release the direct task-future alias after the owner has
    // published the same result through the Promise boundary.
    native_async_promise_unbind_future(state->promise);

    if (state->response_sink_acquired) {
        vj_net_http_response_task_release(state->response_sink);
    }

    // Stackless async-body tasks are closed by the owner immediately after
    // the settle routine returns. Fiber-backed or legacy tasks still defer
    // record destruction until the next owner checkpoint because their
    // completion callback may still be inside a fiber-owned activation.
    if (!native_task_close_after_settle_requested_impl(state->task_handle)) {
        auto* const cleanup = new (std::nothrow) NativePromiseTaskCleanup{
            state->task_handle};
        if (cleanup && !next_tick_enqueue_owned_impl(
                native_close_async_body_task, cleanup,
                native_discard_async_body_task_cleanup)) {
            delete cleanup;
        }
    }

    vj_js_promise_release(state->promise);
    if (!g_native_promise_body_state_pool.recycle(state)) {
        delete state;
    }
}

}  // namespace

int64_t native_promise_from_async_body_impl(AsyncBodyCallable callable) {
    native_promise_ensure_host_impl();
    if (!callable.valid()) return 0;
    int64_t const callable_bits = static_cast<int64_t>(reinterpret_cast<uintptr_t>(callable.get()));
    void* const target_callable = native_task_callable_bits_acceptable_impl(callable_bits)
        ? native_task_callable_bits_to_target_impl(callable_bits)
        : callable.get();
    if (!target_callable) return 0;
    callable = AsyncBodyCallable(target_callable);

    // A compiler-authenticated tail await can transfer the active stackless
    // continuation to the child body. The outer async wrapper has no work
    // after this await, so retaining another task and Promise would only
    // duplicate the resumable activation. Non-tail calls and non-stackless
    // bodies continue through the ordinary Promise/task boundary.
    if (g_native_tail_await_call && native_task_stackless_active_impl() &&
        native_task_stackless_tail_fusion_allowed_impl(callable.get())) {
        if (native_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] tail.fuse candidate active=1 stackless=1\n");
        }
        // The marker authenticates this one direct child activation only.
        // Ordinary awaits inside the child must retain their own Promise
        // reaction boundary and must not recursively tail-fuse.
        bool const previous_tail_await_call = g_native_tail_await_call;
        g_native_tail_await_call = false;
        int64_t const result = native_closure_call_values_runtime_impl(
            callable.get(), 0, nullptr, true);
        g_native_tail_await_call = previous_tail_await_call;
        // The generated stackless body returns its target ABI's null value
        // from the pending landing block. The continuation flag is the
        // authoritative out-of-band status, just as a resumable V8 frame
        // leaves execution through a suspension edge rather than returning a
        // language value.
        if ((result == VJ_NATIVE_STACKLESS_PENDING ||
             native_task_stackless_suspended_impl()) &&
            native_task_fuse_stackless_tail_impl(callable.get())) {
            if (native_async_trace_enabled()) {
                std::fprintf(stderr,
                             "[VJ_NATIVE_ASYNC] tail.fuse transferred=1 pending=1\n");
            }
            // The child owns the active continuation now. Do not turn the
            // ABI null from its pending landing block into a fulfilled value.
            return VJ_NATIVE_STACKLESS_PENDING;
        }
        if (native_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] tail.fuse transferred=0 pending=%d\n",
                         result == VJ_NATIVE_STACKLESS_PENDING ? 1 : 0);
        }
        // Tail fusion bypasses the ordinary task completion callback, so it
        // must publish the child's typed ABI result through the same boxed
        // Promise boundary as the non-fused path.
        return native_task_box_interface_dispatch_result_impl(callable.get(), result);
    }

    if (g_native_tail_await_call && native_promise_active_fiber_impl()) {
        VjJsPromiseHandle const promise = vj_js_promise_create();
        if (promise <= 0) return 0;
        jmp_buf jump_buffer;
        vj_native_try_push(&jump_buffer);
        int const resumed = setjmp(jump_buffer);
        if (resumed == 0) {
            int64_t const result = native_closure_call_values_runtime_impl(
                callable.get(), 0, nullptr, true);
            vj_native_try_pop();
            (void)vj_js_promise_resolve(
                promise, static_cast<uint64_t>(native_task_box_interface_dispatch_result_impl(
                    callable.get(), result)));
        } else {
            uint64_t const error_bits = static_cast<uint64_t>(vj_native_exception_value());
            vj_native_try_pop();
            // A direct tail-call executes the child body inside the owner
            // activation.  Its throw payload is still the native exception
            // array; Promise rejection must publish the original language
            // reason, just like the asynchronous task completion path.
            (void)vj_js_promise_reject(
                promise, native_promise_reject_reason_bits_impl(error_bits));
        }
        return static_cast<int64_t>(vj_js_promise_box_handle(promise));
    }

    VjNativeTaskHandle const task_handle = vj_native_task_spawn(callable.get());
    if (task_handle == VJ_NATIVE_TASK_HANDLE_INVALID) return 0;
    // The compiler-owned callable signature marks actual await boundaries.
    // Keep no-await async bodies on the owner stack; suspendable bodies retain
    // the conservative fiber path until stackless lowering is implemented.
    VjFuture* const future = native_task_last_spawned_future_impl(task_handle);
    if (!future) {
        (void)vj_native_task_close(task_handle);
        return 0;
    }

    VjJsPromiseHandle const promise = vj_js_promise_create();
    if (promise <= 0) {
        (void)vj_native_task_close(task_handle);
        return 0;
    }

    auto* state = g_native_promise_body_state_pool.take();
    if (!state) {
        vj_js_promise_release(promise);
        (void)vj_native_task_close(task_handle);
        return 0;
    }

    state->promise = promise;
    state->task_handle = task_handle;
    native_async_promise_bind_future(promise, future);
    state->response_sink = vj_net_http_current_response_sink();
    if (!state->response_sink) {
        state->response_sink = g_vj_http_response_sink;
    }
    if (state->response_sink) {
        state->response_sink_acquired = vj_net_http_response_task_acquire(
            state->response_sink);
        if (state->response_sink_acquired) {
            (void)vj::runtime::native_task_bind_response_sink_impl(
                task_handle, state->response_sink);
        } else {
            state->response_sink = nullptr;
        }
    }
    if (native_async_trace_enabled()) {
        std::fprintf(stderr, "[VJ_NATIVE_ASYNC] body.spawn handle=%llu\n",
                     static_cast<unsigned long long>(task_handle));
    }
    vj_js_promise_retain(promise);
    vj_future_on_complete(future, native_on_async_body_complete, state);
    (void)vj::runtime::native_task_request_close_after_settle_impl(task_handle);
    // Node: run until first await park (or completion) before returning Promise.
    // One pump unit only — do not drain microtasks here (await settled-value
    // hops must not run before the caller receives the Promise).
    if (!vj_future_is_complete(future)) {
        // Run the newly-created async activation directly on its owner. Only
        // its suspended continuation should re-enter the ready queue; this
        // removes the enqueue/dequeue/mutex round trip from every request.
        if (!vj::runtime::native_task_start_last_spawned_owner_impl(task_handle)) {
            (void)vj_native_task_pump(1);
        }
    }
    // Keep the task handle alive until the future settles.
    (void)task_handle;
    return static_cast<int64_t>(vj_js_promise_box_handle(promise));
}

int64_t native_promise_await_call_impl(AsyncBodyCallable callable) {
    native_promise_ensure_host_impl();
    if (!callable.valid()) return 0;
    bool const previous = g_native_tail_await_call;
    g_native_tail_await_call = true;
    int64_t const promise_bits = native_closure_call_values_runtime_impl(
        callable.get(), 0, nullptr, true);
    g_native_tail_await_call = previous;
    return native_promise_await_value_impl(promise_bits);
}

int64_t native_promise_from_async_tail_call_impl(AsyncBodyCallable callable) {
    native_promise_ensure_host_impl();
    if (!callable.valid()) return 0;

    VjJsPromiseHandle const promise = vj_js_promise_create();
    if (promise <= 0) return 0;
    jmp_buf jump_buffer;
    vj_native_try_push(&jump_buffer);
    int const resumed = setjmp(jump_buffer);
    if (resumed == 0) {
        int64_t const result = native_closure_call_values_runtime_impl(
            callable.get(), 0, nullptr, true);
        vj_native_try_pop();
        (void)vj_js_promise_resolve(promise, static_cast<uint64_t>(result));
    } else {
        uint64_t const error_bits = static_cast<uint64_t>(vj_native_exception_value());
        vj_native_try_pop();
        (void)vj_js_promise_reject(
            promise, native_promise_reject_reason_bits_impl(error_bits));
    }
    return static_cast<int64_t>(vj_js_promise_box_handle(promise));
}

namespace {

struct NativeAwaitParkBridge {
    VjPromise* bridge = nullptr;
};

static void native_on_promise_settle_for_await_park(void* user_data, bool fulfilled,
                                                    uint64_t bits) {
    auto* state = static_cast<NativeAwaitParkBridge*>(user_data);
    if (!state || !state->bridge) return;
    if (native_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] promise.await_bridge_settle fulfilled=%d bridge=%p\n",
                     fulfilled ? 1 : 0, static_cast<void*>(state->bridge));
    }
    if (fulfilled) {
        (void)vj_promise_resolve(state->bridge, bits);
    } else {
        VjNativeAsyncError* error = vj_native_async_error_create(bits);
        (void)vj_promise_reject(state->bridge, error);
        vj_native_async_error_release(error);
    }
    vj_promise_destroy(state->bridge);
    state->bridge = nullptr;
    delete state;
}

}  // namespace

int64_t native_promise_await_value_impl(int64_t value_bits) {
    native_promise_ensure_host_impl();

    VjJsPromiseHandle handle = static_cast<VjJsPromiseHandle>(
        native_promise_handle_from_bits_impl(value_bits));
    if (!vj_js_promise_is_handle(handle)) {
        VjNativeTaskHandle const task_handle = static_cast<VjNativeTaskHandle>(value_bits);
        if (vj_native_task_is_task(task_handle)) {
            // The public bridge returns a boxed Promise value. Await's local
            // state machine operates on the raw registry handle, so unwrap
            // exactly once at this ABI boundary.
            int64_t const promise_bits = native_promise_from_task_handle_impl(task_handle);
            handle = static_cast<VjJsPromiseHandle>(
                native_promise_handle_from_bits_impl(promise_bits));
        }
    }
    if (!vj_js_promise_is_handle(handle)) {
        // A2: plain value → Promise.resolve.
        handle = vj_js_promise_create();
        if (handle <= 0) return 0;
        (void)vj_js_promise_resolve(handle, static_cast<uint64_t>(value_bits));
    }

    // Language await observes the Promise (suppresses unhandledRejection).
    vj_js_promise_mark_handled(handle);

    VjJsPromiseState const state = vj_js_promise_state(handle);
    if (state != VJ_JS_PROMISE_PENDING) {
        bool const fulfilled = state == VJ_JS_PROMISE_FULFILLED;
        uint64_t const bits = vj_js_promise_result_bits(handle);
        VjFuture* hop_future = nullptr;
        if (native_promise_request_await_microtask_hop_impl(fulfilled, bits, &hop_future) &&
            hop_future) {
            int64_t const result = native_promise_await_future_impl(hop_future);
            vj_future_release(hop_future);
            return result;
        }
        if (!fulfilled) {
            vj_native_throw(static_cast<int64_t>(bits));
            return 0;
        }
        return static_cast<int64_t>(bits);
    }

    // Inside an async fiber: park on a bridge future settled by the Promise.
    if (native_promise_active_fiber_impl()) {
        VjPromise* bridge = vj_promise_create();
        if (!bridge || !bridge->future) {
            if (bridge) vj_promise_destroy(bridge);
            return native_promise_wait_settled_impl(
                static_cast<int64_t>(vj_js_promise_box_handle(handle)));
        }
        auto* state = new (std::nothrow) NativeAwaitParkBridge{};
        if (!state) {
            vj_promise_destroy(bridge);
            return native_promise_wait_settled_impl(
                static_cast<int64_t>(vj_js_promise_box_handle(handle)));
        }
        state->bridge = bridge;
        VjFuture* park_future = bridge->future;
        vj_future_retain(park_future);
        if (!vj_js_promise_subscribe_settle(handle, native_on_promise_settle_for_await_park,
                                            state)) {
            vj_future_release(park_future);
            delete state;
            vj_promise_destroy(bridge);
            return native_promise_wait_settled_impl(
                static_cast<int64_t>(vj_js_promise_box_handle(handle)));
        }
        if (vj_js_promise_state(handle) != VJ_JS_PROMISE_PENDING) {
            vj_future_release(park_future);
            return native_promise_wait_settled_impl(
                static_cast<int64_t>(vj_js_promise_box_handle(handle)));
        }
        int64_t const result = native_promise_await_future_impl(park_future);
        vj_future_release(park_future);
        return result;
    }

    return native_promise_wait_settled_impl(
        static_cast<int64_t>(vj_js_promise_box_handle(handle)));
}

int64_t native_promise_stackless_await_value_impl(int64_t value_bits) {
    native_promise_ensure_host_impl();
    VjNativeTaskHandle const task_handle = static_cast<VjNativeTaskHandle>(value_bits);
    if (vj_native_task_is_task(task_handle)) {
        VjFuture* const future = native_promise_task_future_impl(task_handle);
        return future ? native_task_stackless_await_value_impl(future) : 0;
    }

    VjJsPromiseHandle const handle = static_cast<VjJsPromiseHandle>(
        native_promise_handle_from_bits_impl(value_bits));
    if (!vj_js_promise_is_handle(handle)) {
        VjFuture* hop_future = nullptr;
        if (native_promise_request_await_microtask_hop_impl(
                true, static_cast<uint64_t>(value_bits), &hop_future) && hop_future) {
            int64_t const result = native_task_stackless_await_value_impl(hop_future);
            vj_future_release(hop_future);
            return result;
        }
        return value_bits;
    }
    vj_js_promise_mark_handled(handle);
    VjJsPromiseState const promise_state = vj_js_promise_state(handle);
    if (promise_state != VJ_JS_PROMISE_PENDING) {
        bool const fulfilled = promise_state == VJ_JS_PROMISE_FULFILLED;
        uint64_t const bits = vj_js_promise_result_bits(handle);
        VjFuture* hop_future = nullptr;
        if (native_promise_request_await_microtask_hop_impl(fulfilled, bits, &hop_future) &&
            hop_future) {
            int64_t const result = native_task_stackless_await_value_impl(hop_future);
            vj_future_release(hop_future);
            return result;
        }
        if (!fulfilled) {
            vj_native_throw(static_cast<int64_t>(bits));
            return 0;
        }
        return static_cast<int64_t>(bits);
    }

    // Native async-body Promises already have an owner task future. Subscribe
    // the current stackless continuation to that future instead of allocating
    // a second VjPromise bridge and forwarding the same settlement through it.
    // The alias is only exposed while the body is pending, so ordinary user
    // Promises retain the full Promise-reaction path below.
    if (VjFuture* const task_future = native_async_promise_lookup_future(handle)) {
        int64_t const result = native_task_stackless_await_value_impl(task_future);
        vj_future_release(task_future);
        return result;
    }

    VjPromise* bridge = vj_promise_create();
    if (!bridge || !bridge->future) {
        if (bridge) vj_promise_destroy(bridge);
        return 0;
    }
    auto* state = new (std::nothrow) NativeAwaitParkBridge{};
    if (!state) {
        vj_promise_destroy(bridge);
        return 0;
    }
    state->bridge = bridge;
    VjFuture* const future = bridge->future;
    vj_future_retain(future);
    if (!vj_js_promise_subscribe_settle(handle, native_on_promise_settle_for_await_park,
                                        state)) {
        vj_future_release(future);
        delete state;
        vj_promise_destroy(bridge);
        return 0;
    }
    int64_t const result = native_task_stackless_await_value_impl(future);
    vj_future_release(future);
    return result;
}

int64_t native_promise_stackless_resume_value_impl(void) {
    return native_task_stackless_resume_value_impl();
}

int64_t native_promise_stackless_await_call_impl(int64_t callable_bits) {
    native_promise_ensure_host_impl();
    void* const callable = reinterpret_cast<void*>(static_cast<uintptr_t>(callable_bits));
    if (!callable) return 0;
    bool const previous = g_native_tail_await_call;
    g_native_tail_await_call = true;
    int64_t const promise_bits = native_closure_call_values_runtime_impl(
        callable, 0, nullptr, true);
    g_native_tail_await_call = previous;
    if (promise_bits == VJ_NATIVE_STACKLESS_PENDING) {
        return promise_bits;
    }
    return native_promise_stackless_await_value_impl(promise_bits);
}

}  // namespace vj::runtime
