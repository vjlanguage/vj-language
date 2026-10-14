/**
 * @file event_loop.cpp
 * @brief nextTick + microtask + libuv macrotask drain (Node.js-aligned).
 */

#include "vj/runtime/event_loop_impl.hpp"

namespace vj::runtime {
thread_local VjHttpResponseSink* g_vj_http_response_sink = nullptr;
}
#include "stdlib/task_libuv.hpp"
#include "runtime_callbacks.hpp"
#include "vj/vm.hpp"

#include <cstddef>
#include <algorithm>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace vj::runtime {
namespace {

struct CallbackJob {
    VjVM* owner_vm;
    UserDataCallback fn;
    void* user_data;
    VjEventLoopDiscardFn discard_fn;
};

struct EventLoopState {
    std::deque<CallbackJob> next_ticks;
    std::deque<CallbackJob> microtasks;
    std::mutex queue_lock;
    bool draining_next_ticks = false;
    bool draining_microtasks = false;
    VjEventLoopHostPumpFn* host_pump = nullptr;
};

struct OwnerEventLoopState {
    std::deque<CallbackJob> next_ticks;
    std::deque<CallbackJob> microtasks;
    bool draining_next_ticks = false;
    bool draining_microtasks = false;
};

static EventLoopState& native_event_loop_state() {
    // Native executables have no VjVM owner key. Async completions may be
    // published by worker threads while the main thread owns checkpoints.
    static EventLoopState state;
    return state;
}

static std::mutex& native_owner_loops_lock() {
    static std::mutex lock;
    return lock;
}

static std::unordered_map<VjVM*, OwnerEventLoopState>& native_owner_loops() {
    static std::unordered_map<VjVM*, OwnerEventLoopState> loops;
    return loops;
}

static std::unordered_set<VjVM*>& native_live_owner_loops() {
    static std::unordered_set<VjVM*> loops;
    return loops;
}

size_t drain_next_ticks_host(void) {
    size_t ran = 0;
    EventLoopState& state = native_event_loop_state();
    if (state.draining_next_ticks) return 0;
    state.draining_next_ticks = true;
    for (;;) {
        CallbackJob job{};
        {
            std::lock_guard<std::mutex> const guard(state.queue_lock);
            if (state.next_ticks.empty()) break;
            job = state.next_ticks.front();
            state.next_ticks.pop_front();
        }
        if (job.fn) {
            job.fn(job.user_data);
            ++ran;
        }
    }
    state.draining_next_ticks = false;
    return ran;
}

size_t drain_microtasks_host(void) {
    size_t ran = 0;
    EventLoopState& state = native_event_loop_state();
    if (state.draining_microtasks) return 0;
    state.draining_microtasks = true;
    for (;;) {
        CallbackJob job{};
        {
            std::lock_guard<std::mutex> const guard(state.queue_lock);
            if (state.microtasks.empty()) break;
            job = state.microtasks.front();
            state.microtasks.pop_front();
        }
        if (job.fn) {
            job.fn(job.user_data);
            ++ran;
        }
    }
    state.draining_microtasks = false;
    return ran;
}

size_t drain_next_ticks_owner(VjVM* owner_vm) {
    size_t ran = 0;
    {
        std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
        auto it = native_owner_loops().find(owner_vm);
        if (it == native_owner_loops().end() || it->second.draining_next_ticks) return 0;
        it->second.draining_next_ticks = true;
    }
    for (;;) {
        CallbackJob job{};
        {
            std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
            auto it = native_owner_loops().find(owner_vm);
            if (it == native_owner_loops().end() || it->second.next_ticks.empty()) break;
            job = it->second.next_ticks.front();
            it->second.next_ticks.pop_front();
        }
        if (job.fn) {
            job.fn(job.user_data);
            ++ran;
        }
    }
    std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
    auto it = native_owner_loops().find(owner_vm);
    if (it != native_owner_loops().end()) it->second.draining_next_ticks = false;
    return ran;
}

size_t drain_microtasks_owner(VjVM* owner_vm) {
    size_t ran = 0;
    {
        std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
        auto it = native_owner_loops().find(owner_vm);
        if (it == native_owner_loops().end() || it->second.draining_microtasks) return 0;
        it->second.draining_microtasks = true;
    }
    for (;;) {
        CallbackJob job{};
        {
            std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
            auto it = native_owner_loops().find(owner_vm);
            if (it == native_owner_loops().end() || it->second.microtasks.empty()) break;
            job = it->second.microtasks.front();
            it->second.microtasks.pop_front();
        }
        if (job.fn) {
            job.fn(job.user_data);
            ++ran;
        }
    }
    std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
    auto it = native_owner_loops().find(owner_vm);
    if (it != native_owner_loops().end()) it->second.draining_microtasks = false;
    return ran;
}

size_t drain_next_ticks_inner(void) {
    VjVM* const owner_vm = vj_vm_current();
    return owner_vm ? drain_next_ticks_owner(owner_vm) : drain_next_ticks_host();
}

size_t drain_microtasks_inner(void) {
    VjVM* const owner_vm = vj_vm_current();
    return owner_vm ? drain_microtasks_owner(owner_vm) : drain_microtasks_host();
}

bool event_loop_queues_have_pending_work(void) {
    VjVM* const owner_vm = vj_vm_current();
    if (owner_vm == nullptr) {
        EventLoopState& state = native_event_loop_state();
        std::lock_guard<std::mutex> const guard(state.queue_lock);
        return !state.next_ticks.empty() || !state.microtasks.empty();
    }
    std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
    auto const it = native_owner_loops().find(owner_vm);
    return it != native_owner_loops().end() &&
        (!it->second.next_ticks.empty() || !it->second.microtasks.empty());
}

size_t drain_queue_checkpoints(void) {
    size_t ran = 0;
    for (;;) {
        size_t const n = drain_next_ticks_inner();
        size_t const m = drain_microtasks_inner();
        ran += n + m;
        if (n == 0 && m == 0) break;
    }
    return ran;
}

size_t host_pump_once(void) {
    if (!native_event_loop_state().host_pump) return 0;
    return native_event_loop_state().host_pump(16);
}

void discard_jobs(std::deque<CallbackJob>& jobs) {
    while (!jobs.empty()) {
        CallbackJob const job = jobs.front();
        jobs.pop_front();
        if (job.discard_fn) job.discard_fn(job.user_data);
    }
}

}  // namespace

void event_loop_set_host_pump_impl(VjEventLoopHostPumpFn* fn) {
    native_event_loop_state().host_pump = fn;
}

bool next_tick_enqueue_impl(VjNextTickFn* fn, void* user_data) {
    return next_tick_enqueue_owned_impl(fn, user_data, nullptr);
}

bool next_tick_enqueue_owned_impl(VjNextTickFn* fn, void* user_data,
                                  VjEventLoopDiscardFn discard_fn) {
    if (!fn) return false;
    VjVM* const owner_vm = vj_vm_current();
    if (owner_vm == nullptr) {
        EventLoopState& state = native_event_loop_state();
        {
            std::lock_guard<std::mutex> const guard(state.queue_lock);
            state.next_ticks.push_back(CallbackJob{owner_vm, fn, user_data, discard_fn});
        }
        // The producer may be a worker thread with no active thread-local
        // libuv realm. Resolve the native host realm by its null owner key.
        (void)vj_task_uv_wakeup_for_vm(nullptr);
    } else {
        std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
        if (!native_live_owner_loops().contains(owner_vm)) return false;
        native_owner_loops()[owner_vm].next_ticks.push_back(
            CallbackJob{owner_vm, fn, user_data, discard_fn});
        (void)vj_task_uv_wakeup_for_vm(owner_vm);
    }
    return true;
}

bool microtask_enqueue_impl(VjMicrotaskFn* fn, void* user_data) {
    return microtask_enqueue_for_vm_owned_impl(vj_vm_current(), fn, user_data, nullptr);
}

bool microtask_enqueue_for_vm_impl(VjVM* owner_vm, VjMicrotaskFn* fn, void* user_data) {
    return microtask_enqueue_for_vm_owned_impl(owner_vm, fn, user_data, nullptr);
}

static bool microtask_enqueue_for_vm_owned_impl_with_wakeup(
    VjVM* owner_vm, VjMicrotaskFn* fn, void* user_data,
    VjEventLoopDiscardFn discard_fn, bool wakeup) {
    if (!fn) return false;
    if (owner_vm == nullptr) {
        EventLoopState& state = native_event_loop_state();
        {
            std::lock_guard<std::mutex> const guard(state.queue_lock);
            state.microtasks.push_back(CallbackJob{owner_vm, fn, user_data, discard_fn});
        }
        // A native worker has no active thread-local realm; wake the shared
        // host realm by its null owner key so the owner observes this queue.
        if (wakeup) (void)vj_task_uv_wakeup_for_vm(nullptr);
    } else {
        std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
        if (!native_live_owner_loops().contains(owner_vm)) return false;
        native_owner_loops()[owner_vm].microtasks.push_back(
            CallbackJob{owner_vm, fn, user_data, discard_fn});
        // The callback may be published by a worker thread with no current
        // VM/realm. Wake the realm that owns this queue, not the caller's
        // thread-local realm; otherwise an owner-scoped Promise continuation
        // can remain queued while its HTTP listener sleeps in another poll.
        if (wakeup) (void)vj_task_uv_wakeup_for_vm(owner_vm);
    }
    return true;
}

bool microtask_enqueue_for_vm_owned_impl(VjVM* owner_vm, VjMicrotaskFn* fn,
                                         void* user_data,
                                         VjEventLoopDiscardFn discard_fn) {
    return microtask_enqueue_for_vm_owned_impl_with_wakeup(
        owner_vm, fn, user_data, discard_fn, true);
}

bool microtask_enqueue_for_vm_owned_no_wakeup_impl(
    VjVM* owner_vm, VjMicrotaskFn* fn, void* user_data) {
    return microtask_enqueue_for_vm_owned_impl_with_wakeup(
        owner_vm, fn, user_data, nullptr, false);
}

size_t event_loop_drain_next_ticks_impl(void) {
    return drain_next_ticks_inner();
}

size_t event_loop_drain_microtasks_impl(void) {
    return drain_microtasks_inner();
}

size_t event_loop_drain_once_impl(void) {
    // V8's PerformCheckpoint is entered only when the isolate has queued
    // microtasks. Preserve the same admission boundary here: ordinary HTTP
    // requests usually have no owner queue work, so avoid taking the owner
    // queue locks and repeating empty nextTick/microtask probes. A concurrent
    // enqueue remains safe because the enqueue path wakes the owner loop and
    // the next checkpoint observes it.
    if (!event_loop_queues_have_pending_work()) return 0;
    return drain_queue_checkpoints();
}

size_t event_loop_pump_owner_once_impl(void) {
    size_t ran = drain_queue_checkpoints();
    if (native_event_loop_state().host_pump) {
        ran += native_event_loop_state().host_pump(1);
    }
    ran += drain_queue_checkpoints();
    return ran;
}

size_t event_loop_drain_until_idle_impl(void) {
    size_t ran = 0;
    for (;;) {
        const size_t host = host_pump_once();
        ran += host;
        const size_t queues = drain_queue_checkpoints();
        ran += queues;
        if (host > 0 || queues > 0) {
            continue;
        }
        const bool alive = vj_task_uv_available() && vj_task_uv_loop_alive();
        if (alive) {
            // A long-lived wakeup/listener handle keeps libuv alive even when
            // this owner has no task work. Do not enter blocking UV_RUN_ONCE
            // in that state: server request completion would wait forever on
            // the next unrelated event. Block only when this owner has an
            // actual timer, request, worker, or callback pending.
            if (!vj_task_uv_has_pending_work()) {
                break;
            }
            (void)vj_task_uv_run_once();
            continue;
        }
        if (vj_task_uv_available()) {
            (void)vj_task_uv_pump();
            ran += drain_queue_checkpoints();
        }
        if (!vj_task_uv_loop_alive() && !event_loop_queues_have_pending_work()) {
            break;
        }
        break;
    }
    return ran;
}

size_t event_loop_next_tick_pending_impl(void) {
    VjVM* const owner_vm = vj_vm_current();
    if (owner_vm == nullptr) {
        EventLoopState& state = native_event_loop_state();
        std::lock_guard<std::mutex> const guard(state.queue_lock);
        return state.next_ticks.size();
    }
    std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
    auto it = native_owner_loops().find(owner_vm);
    return it == native_owner_loops().end() ? 0 : it->second.next_ticks.size();
}

size_t event_loop_microtask_pending_impl(void) {
    VjVM* const owner_vm = vj_vm_current();
    if (owner_vm == nullptr) {
        EventLoopState& state = native_event_loop_state();
        std::lock_guard<std::mutex> const guard(state.queue_lock);
        return state.microtasks.size();
    }
    std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
    auto it = native_owner_loops().find(owner_vm);
    return it == native_owner_loops().end() ? 0 : it->second.microtasks.size();
}

void event_loop_reset_for_tests_impl(void) {
    EventLoopState& state = native_event_loop_state();
    std::deque<CallbackJob> next_ticks;
    std::deque<CallbackJob> microtasks;
    {
        std::lock_guard<std::mutex> const guard(state.queue_lock);
        next_ticks.swap(state.next_ticks);
        microtasks.swap(state.microtasks);
    }
    discard_jobs(next_ticks);
    discard_jobs(microtasks);
    state.draining_next_ticks = false;
    state.draining_microtasks = false;
    std::unordered_map<VjVM*, OwnerEventLoopState> owner_loops;
    {
        std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
        owner_loops.swap(native_owner_loops());
        native_live_owner_loops().clear();
    }
    for (auto& entry : owner_loops) {
        discard_jobs(entry.second.next_ticks);
        discard_jobs(entry.second.microtasks);
    }
}

void event_loop_release_vm_impl(VjVM* owner_vm) {
    if (!owner_vm) return;
    OwnerEventLoopState owner_loop;
    bool found = false;
    {
        std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
        native_live_owner_loops().erase(owner_vm);
        auto it = native_owner_loops().find(owner_vm);
        if (it != native_owner_loops().end()) {
            owner_loop.next_ticks.swap(it->second.next_ticks);
            owner_loop.microtasks.swap(it->second.microtasks);
            native_owner_loops().erase(it);
            found = true;
        }
    }
    if (found) {
        discard_jobs(owner_loop.next_ticks);
        discard_jobs(owner_loop.microtasks);
    }
}

void event_loop_register_vm_impl(VjVM* owner_vm) {
    if (!owner_vm) return;
    std::lock_guard<std::mutex> const guard(native_owner_loops_lock());
    native_live_owner_loops().insert(owner_vm);
}

}  // namespace vj::runtime
