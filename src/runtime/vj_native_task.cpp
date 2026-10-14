/** @file vj_native_task.cpp */
#include "../utils/vj_alloc.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/runtime/vj_native_closure_impl.hpp"
#include "vj/runtime/vj_native_closure_runtime_impl.hpp"
#include "vj/runtime/vj_native_task_impl.hpp"
#include "vj/runtime/vj_native_task_platform_impl.hpp"
#include "vj/runtime/vj_native_task_runtime_impl.hpp"
#include "vj/runtime/async_impl.hpp"
#include "vj/native_abi_signature.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"
#include "vj/concurrency.hpp"
#include "stdlib/task_libuv.hpp"
#include "vj/event_loop.hpp"
#include "vj/runtime/event_loop_impl.hpp"
#include "vj/runtime/vj_http_execution_frame.hpp"
#include "vj/exceptions.hpp"
#include "vj/vm.hpp"
#include "vm/vm_context_internal.hpp"
#include "runtime_callbacks.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

std::mutex g_native_task_lock;
std::unordered_map<uint64_t, VjNativeTaskRecord*> g_native_tasks;
std::unordered_map<VjVM*, std::unordered_map<uint64_t, VjNativeTaskRecord*>>
    g_native_task_vm_records;
std::deque<VjNativeTaskRecord*> g_native_task_queue;
std::unordered_map<VjVM*, std::deque<VjNativeTaskRecord*>> g_native_task_vm_queues;
uint64_t g_native_next_task_handle = 1;
bool g_native_task_owner_initialized = false;
std::thread::id g_native_task_owner_thread;
thread_local VjNativeTaskRecord* g_native_active_task = nullptr;
// A freshly spawned native async body is not externally observable until its
// Promise is returned. Keep that private creation window direct so the
// creator does not immediately round-trip through the global task registry.
thread_local VjNativeTaskRecord* g_native_last_spawned_task = nullptr;

// Stackless task records are short-lived activation metadata. Their Promise,
// Future, continuation, and callable remain separately owned, so a closed
// record can be reused without carrying semantic state into the next async
// activation. Keep the pool owner-local; non-owner task paths retain
// calloc/free and therefore do not cross an execution context boundary.
class NativeStacklessTaskRecordPool {
public:
    static constexpr std::size_t kMaxEntries = 64;

    ~NativeStacklessTaskRecordPool() {
        for (std::size_t index = 0; index < count_; ++index) {
            vj_heap_free(entries_[index]);
        }
    }

    VjNativeTaskRecord* take() {
        if (count_ == 0) {
            return static_cast<VjNativeTaskRecord*>(
                vj_heap_calloc(1, sizeof(VjNativeTaskRecord)));
        }
        VjNativeTaskRecord* const record = entries_[--count_];
        entries_[count_] = nullptr;
        *record = VjNativeTaskRecord{};
        return record;
    }

    bool recycle(VjNativeTaskRecord* record) noexcept {
        if (!record || count_ == kMaxEntries) return false;
        *record = VjNativeTaskRecord{};
        entries_[count_++] = record;
        return true;
    }

private:
    std::array<VjNativeTaskRecord*, kMaxEntries> entries_{};
    std::size_t count_ = 0;
};

thread_local NativeStacklessTaskRecordPool g_native_stackless_task_record_pool;

extern "C" void vj_net_http_task_response_scope_enter(vj::runtime::VjHttpResponseSink* sink);
extern "C" void vj_net_http_task_response_scope_leave(void);
std::unordered_map<uint64_t, VjNativeCancellationTokenRecord*>
    g_native_cancellation_tokens;
uint64_t g_native_next_cancellation_token_handle = 1;

namespace vj::runtime {

// Native async state is logically heap-owned; the fiber stack is only an
// execution cache while a body is running. Keep its default aligned with the
// scheduler's bounded task stack rather than reserving 256 KiB per pending
// Promise. Deep or native-heavy work must move its state across an explicit
// continuation boundary instead of relying on a large parked C stack.
static constexpr size_t VJ_NATIVE_FIBER_STACK_SIZE = VJ_TASK_STACK_SIZE_DEFAULT;
#define VJ_NATIVE_FIBER_GUARD_SIZE 4096

static bool native_async_trace_enabled(void) {
    return ::vj::runtime::runtime_diagnostic_config().native_async_trace_enabled;
}

template <typename T>
static T* task_pointer_from_bits(uintptr_t bits) {
    return reinterpret_cast<T*>(bits);
}

bool native_task_is_owner_thread_locked_impl(void) {
    VjVM* const owner_vm = vj_vm_current();
    if (owner_vm) {
        return vj::vm::vj_vm_native_is_owner_thread_impl(owner_vm);
    }
    return g_native_task_owner_initialized &&
           std::this_thread::get_id() == g_native_task_owner_thread;
}

static std::deque<VjNativeTaskRecord*>& native_task_queue_for_vm_locked(VjVM* owner_vm) {
    if (!owner_vm) return g_native_task_queue;
    return g_native_task_vm_queues[owner_vm];
}

static void native_task_enqueue_handle_locked(VjNativeTaskRecord* record) {
    if (!record) return;
    if (record->queued) return;
    auto& queue = native_task_queue_for_vm_locked(record->owner_vm);
    record->queued = true;
    queue.push_back(record);
}

static void native_task_remove_from_queues_locked(VjNativeTaskRecord* record) {
    if (!record) return;
    auto& queue = native_task_queue_for_vm_locked(record->owner_vm);
    queue.erase(std::remove(queue.begin(), queue.end(), record), queue.end());
    record->queued = false;
}

static void native_task_register_locked(VjNativeTaskRecord* record) {
    if (!record) return;
    g_native_tasks.emplace(record->handle, record);
    if (record->owner_vm) {
        g_native_task_vm_records[record->owner_vm].emplace(record->handle, record);
    }
}

static void native_task_unregister_locked(VjNativeTaskRecord const* record) {
    if (!record) return;
    g_native_tasks.erase(record->handle);
    if (record->owner_vm) {
        auto owner_it = g_native_task_vm_records.find(record->owner_vm);
        if (owner_it != g_native_task_vm_records.end()) {
            owner_it->second.erase(record->handle);
            if (owner_it->second.empty()) g_native_task_vm_records.erase(owner_it);
        }
    }
}

static VjNativeTaskRecord* native_task_find_locked(VjNativeTaskHandle handle,
                                                    VjVM* current_vm) {
    if (handle == VJ_NATIVE_TASK_HANDLE_INVALID) return nullptr;
    if (current_vm) {
        auto owner_it = g_native_task_vm_records.find(current_vm);
        if (owner_it == g_native_task_vm_records.end()) return nullptr;
        auto task_it = owner_it->second.find(handle);
        return task_it == owner_it->second.end() ? nullptr : task_it->second;
    }
    auto it = g_native_tasks.find(handle);
    return it == g_native_tasks.end() ? nullptr : it->second;
}

static bool native_task_is_live_locked(VjNativeTaskRecord const* record) {
    if (!record) return false;
    if (record->owner_vm) {
        auto owner_it = g_native_task_vm_records.find(record->owner_vm);
        if (owner_it == g_native_task_vm_records.end()) return false;
        auto task_it = owner_it->second.find(record->handle);
        return task_it != owner_it->second.end() && task_it->second == record;
    }
    auto it = g_native_tasks.find(record->handle);
    return it != g_native_tasks.end() && it->second == record;
}

void native_task_fiber_destroy_impl(VjNativeTaskFiber* fiber) {
    if (!fiber) return;
#ifndef _WIN32
    if (fiber->stack_base && fiber->stack_alloc) {
        vj::runtime::native_task_stack_deallocate_impl(fiber->stack_base, fiber->stack_alloc);
    }
#endif
    vj_heap_free(fiber);
}

static void native_task_continuation_destroy_impl(
    VjNativeContinuationFrame* continuation) {
    if (!continuation) return;
    VjNativeContinuationFrame* const tail_parent = continuation->tail_parent;
    continuation->tail_parent = nullptr;
    if (continuation->await_subscription && continuation->await_future) {
        (void)vj_future_unsubscribe(continuation->await_future,
                                    continuation->await_subscription);
        continuation->await_subscription = nullptr;
    }
    if (continuation->await_future) {
        vj_future_release(continuation->await_future);
        continuation->await_future = nullptr;
    }
    if (continuation->stackless_slots) {
        for (size_t index = 0; index < continuation->stackless_slot_count; ++index) {
            vj_heap_free(continuation->stackless_slots[index]);
        }
    }
    vj_heap_free(continuation->stackless_slots);
    vj_heap_free(continuation->stackless_slot_sizes);
    if (continuation->stackless_slot_root_values) {
        VjAsyncOwnership const ownership = vj_native_async_ownership();
        for (size_t index = 0; index < continuation->stackless_slot_count; ++index) {
            uint64_t const value_bits = continuation->stackless_slot_root_values[index];
            if (value_bits && ownership.release_value) {
                ownership.release_value(value_bits, nullptr);
            }
        }
    }
    vj_heap_free(continuation->stackless_slot_root_values);
    if (continuation->stackless_slot_field_root_values) {
        VjAsyncOwnership const ownership = vj_native_async_ownership();
        for (size_t index = 0; index < continuation->stackless_slot_count; ++index) {
            for (size_t root = 0; root < continuation->stackless_slot_field_root_counts[index]; ++root) {
                uint64_t const value_bits = continuation->stackless_slot_field_root_values[index][root];
                if (value_bits && ownership.release_value) ownership.release_value(value_bits, nullptr);
            }
            vj_heap_free(continuation->stackless_slot_field_root_values[index]);
        }
    }
    vj_heap_free(continuation->stackless_slot_field_root_values);
    vj_heap_free(continuation->stackless_slot_field_root_counts);
    vj_heap_free(continuation->stackless_slot_field_root_capacities);
    continuation->stackless_slots = nullptr;
    continuation->stackless_slot_root_values = nullptr;
    continuation->stackless_slot_count = 0;
    continuation->stackless_slot_capacity = 0;
    vj_heap_free(continuation);
    native_task_continuation_destroy_impl(tail_parent);
}

static void native_task_restore_closure_cells(VjNativeTaskRecord* record) {
    if (!record || !record->closure_cells) return;
    void* const previous = vj_closure_cell_scope_swap(record->closure_cells);
    vj_closure_cell_scope_restore(record->closure_cell_scope_mark);
    record->closure_cells = nullptr;
    (void)vj_closure_cell_scope_swap(previous);
}

static VjNativeTaskFiber* native_task_fiber_create(void) {
#ifndef _WIN32
    void* mem = nullptr;
    void* usable = nullptr;
    size_t allocation_size = 0;
    if (!vj::runtime::native_task_stack_allocate_impl(
            VJ_NATIVE_FIBER_GUARD_SIZE, VJ_NATIVE_FIBER_STACK_SIZE,
            &mem, &allocation_size, &usable)) return nullptr;
    VjNativeTaskFiber* fiber =
        static_cast<VjNativeTaskFiber*>(vj_heap_calloc(1, sizeof(VjNativeTaskFiber)));
    if (!fiber) {
        vj::runtime::native_task_stack_deallocate_impl(mem, allocation_size);
        return nullptr;
    }
    fiber->stack_base = mem;
    fiber->stack_alloc = allocation_size;
    fiber->stack_usable = usable;
    fiber->stack_size = VJ_NATIVE_FIBER_STACK_SIZE;
    return fiber;
#else
    return nullptr;
#endif
}

void native_task_await_resume_cb_impl(void* value, void* error, void* user_data) {
    (void)value;
    auto* record = static_cast<VjNativeTaskRecord*>(user_data);
    if (!record) return;
    VjVM* owner_vm = nullptr;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        if ((!record->fiber && !record->stackless) || !record->continuation ||
            !record->continuation->suspended) return;
        if (!native_task_is_live_locked(record)) {
            return;
        }
        if (record->cancelled) return;
        if (record->stackless) {
            record->continuation->stackless_resume_kind =
                error ? VJ_NATIVE_STACKLESS_RESUME_REJECTED
                      : VJ_NATIVE_STACKLESS_RESUME_FULFILLED;
            record->continuation->resume_ready = true;
        }
        if (native_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] await.resume handle=%llu stackless=%d queued_before=%d\n",
                         static_cast<unsigned long long>(record->handle),
                         record->stackless ? 1 : 0, record->queued ? 1 : 0);
        }
        native_task_enqueue_handle_locked(record);
        owner_vm = record->owner_vm;
    }
    // Completion can arrive while the integrated owner is blocked in the
    // transport poll. Wake that owner immediately; the queued task must not
    // depend on unrelated client traffic to resume.
    if (owner_vm) {
        (void)vj_task_uv_wakeup_for_vm(owner_vm);
    } else {
        (void)vj_task_uv_wakeup();
    }
}

static void native_task_fiber_settle(VjNativeTaskRecord* record) {
    if (!record || !record->future) return;
    VjNativeTaskFiber* fiber = record->fiber;
    VjNativeContinuationFrame* const continuation = record->continuation;
    if (!continuation) return;
    if (continuation->has_exception) {
        // Retain into the async error before clearing the TLS exception slot.
        VjNativeAsyncError* error =
            vj_native_async_error_create(continuation->exception_bits);
        vj_native_clear_exception();
        if (error) {
            (void)future_reject_impl(record->future, error);
            vj_native_async_error_release(error);
        } else {
            (void)future_reject_impl(record->future, nullptr);
        }
    } else {
        if (native_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] settle handle=%llu result=0x%016llx\n",
                         static_cast<unsigned long long>(record->handle),
                         static_cast<unsigned long long>(continuation->result));
        }
        (void)future_resolve_impl(record->future, (uint64_t)continuation->result);
    }
        if (fiber) {
            native_task_fiber_destroy_impl(fiber);
            record->fiber = nullptr;
        }
        native_task_continuation_destroy_impl(record->continuation);
        record->continuation = nullptr;
}

static bool native_task_settle_and_close_if_requested(VjNativeTaskRecord* record) {
    if (!record) return false;
    VjNativeTaskHandle const handle = record->handle;
    bool const close_after_settle = record->close_after_settle;
    native_task_fiber_settle(record);
    if (!close_after_settle) return false;
    (void)native_task_close_impl(handle);
    return true;
}

static bool native_task_reject_and_close_if_requested(VjNativeTaskRecord* record) {
    if (!record || !record->future) return false;
    VjNativeTaskHandle const handle = record->handle;
    bool const close_after_settle = record->close_after_settle;
    (void)future_reject_impl(record->future, nullptr);
    if (!close_after_settle) return false;
    (void)native_task_close_impl(handle);
    return true;
}

static bool native_task_callable_may_suspend(void* callable) {
    if (!callable) return true;
    uint64_t signature = 0;
    if (!native_closure_env_signature_impl(callable, &signature)) {
        const char* symbol = native_closure_dispatch_callable_symbol_impl(callable);
        // Prefer the compiler-owned dispatch descriptor. Its suspend bit is
        // the only authoritative classification for a linked async body.
        int64_t param_count = 0;
        bool is_variadic = false;
        if (native_closure_lookup_dispatch_signature_impl(
                symbol, &param_count, &is_variadic, &signature)) {
            return (signature & vj::kNativeAbiMaySuspendBit) != 0;
        }
        // A compiler-owned async body without a dispatch descriptor is not
        // safe to direct-drive: its actual await map is unknown. Keep this
        // explicit conservative path for old/imported artifacts only.
        if (symbol && strstr(symbol, "$asyncBody") != nullptr) return true;
        // Unknown native entries retain the conservative suspendable path.
        return true;
    }
    return (signature & vj::kNativeAbiMaySuspendBit) != 0;
}

static bool native_task_callable_is_stackless(void* callable) {
    if (!callable) return false;
    uint64_t signature = 0;
    // A typed closure environment carries the exact signature selected at
    // its creation boundary, including compiler-owned effect bits.  That
    // metadata is more precise than the linked function's global dispatch
    // descriptor: an anonymous wrapper may share the same native entry ABI
    // while forwarding a stackless async body.  Read the environment first
    // so a less-specific bare-function descriptor cannot erase the bit.
    if (native_closure_env_signature_impl(callable, &signature)) {
        return (signature & vj::kNativeAbiStacklessAsyncBit) != 0;
    }
    auto lookup = [&](void* target) {
        const char* symbol = native_closure_dispatch_callable_symbol_impl(target);
        int64_t param_count = 0;
        bool is_variadic = false;
        return symbol && native_closure_lookup_dispatch_signature_impl(
                             symbol, &param_count, &is_variadic, &signature);
    };
    if (lookup(callable)) return (signature & vj::kNativeAbiStacklessAsyncBit) != 0;
    if (native_closure_env_is_impl(callable)) {
        void* const function = native_closure_env_function_impl(callable);
        if (lookup(function)) return (signature & vj::kNativeAbiStacklessAsyncBit) != 0;
    }
    return false;
}

bool native_task_callable_is_stackless_impl(void* callable) {
    return native_task_callable_is_stackless(callable);
}

static bool native_task_continuation_ensure(VjNativeTaskRecord* record) {
    if (!record) return false;
    if (record->continuation) return true;
    record->continuation = static_cast<VjNativeContinuationFrame*>(
        vj_heap_calloc(1, sizeof(VjNativeContinuationFrame)));
    if (!record->continuation) return false;
    record->continuation->owner_vm = record->owner_vm;
    return true;
}

static void native_task_direct_drive(VjNativeTaskRecord* record) {
    if (!record || !record->continuation) return;
    VjNativeTaskRecord* previous = g_native_active_task;
    g_native_active_task = record;
    void* const previous_cells = vj_closure_cell_scope_swap(record->closure_cells);
    if (!record->closure_cell_scope_mark) {
        record->closure_cell_scope_mark = previous_cells;
    }
    jmp_buf jump_buffer;
    vj_native_try_push(&jump_buffer);
    // NOLINTNEXTLINE(cert-err52-cpp)
    int const resumed = setjmp(jump_buffer);
    if (resumed == 0) {
        int64_t result = vj_closure_call_values(record->callable, 0, nullptr);
        record->continuation->result =
            native_task_box_interface_dispatch_result_impl(record->callable, result);
        record->continuation->has_exception = false;
    } else {
        record->continuation->exception_bits = (uint64_t)vj_native_exception_value();
        record->continuation->has_exception = true;
    }
    vj_native_try_pop();
    void* const current_cells = vj_closure_cell_scope_swap(previous_cells);
    record->closure_cells = record->continuation->suspended ? current_cells : nullptr;
    g_native_active_task = previous;
}

bool native_task_bind_response_sink_impl(uint64_t handle,
                                         VjHttpResponseSink* sink) {
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    VjNativeTaskRecord* const record = native_task_find_locked(handle, vj_vm_current());
    if (!record || !record->future) return false;
    record->response_sink = sink;
    return true;
}

bool native_task_request_close_after_settle_impl(uint64_t handle) {
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    VjNativeTaskRecord* record = native_task_find_locked(handle, vj_vm_current());
    // The completion callback may run through a host checkpoint without a
    // current VM even though the task is still owned by one. Handles are
    // process-unique, so the global table is the safe internal fallback.
    if (!record) record = native_task_find_locked(handle, nullptr);
    if (!record || !record->callable) return false;
    record->close_after_settle = true;
    return true;
}

bool native_task_close_after_settle_requested_impl(uint64_t handle) {
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    VjNativeTaskRecord* record = native_task_find_locked(handle, vj_vm_current());
    if (!record) record = native_task_find_locked(handle, nullptr);
    return record != nullptr && record->close_after_settle;
}

static void native_task_fiber_trampoline(VjNativeTaskRecord* record) {
    VjNativeTaskFiber* fiber = record->fiber;
    jmp_buf jump_buffer;
    vj_native_try_push(&jump_buffer);
    // The fiber trampoline must capture the C ABI landing-pad state.
    // NOLINTNEXTLINE(cert-err52-cpp)
    int const resumed = setjmp(jump_buffer);
    if (resumed == 0) {
        int64_t result = vj_closure_call_values(record->callable, 0, nullptr);
        vj_native_try_pop();
        result = native_task_box_interface_dispatch_result_impl(record->callable, result);
        record->continuation->result = result;
        record->continuation->has_exception = false;
    } else {
        // Stay on the fiber stack: capture bits only. Clearing the exception
        // (and any runtime cleanup) must happen on the host after longjmp.
        record->continuation->exception_bits = (uint64_t)vj_native_exception_value();
        record->continuation->has_exception = true;
        vj_native_try_pop();
    }
    record->continuation->suspended = false;
    // Return from the fiber to the owner stack through the C ABI context.
    // NOLINTNEXTLINE(cert-err52-cpp)
    longjmp(fiber->host, 1);
}

[[noreturn]] static void native_task_fiber_boot(VjNativeTaskRecord* record) {
    VjNativeTaskFiber const* fiber = record->fiber;
    void* stack_top = static_cast<char*>(fiber->stack_usable) + fiber->stack_size;
    stack_top = task_pointer_from_bits<void>(
        reinterpret_cast<uintptr_t>(stack_top) & ~static_cast<uintptr_t>(15));
#ifdef __x86_64__
    __asm__ __volatile__(
        "movq %[stack], %%rsp\n\t"
        "movq %[rec], %%rdi\n\t"
        "xorq %%rbp, %%rbp\n\t"
        "call *%[fn]\n\t"
        "ud2\n\t"
        :
        : [stack] "r"(static_cast<char*>(stack_top) - 8),
          [rec] "r"(record),
          [fn] "r"(reinterpret_cast<void*>(&native_task_fiber_trampoline))
        : "memory");
#elif defined(__aarch64__)
    __asm__ __volatile__(
        "mov sp, %[stack]\n\t"
        "mov x0, %[rec]\n\t"
        "mov x29, xzr\n\t"
        "mov x30, xzr\n\t"
        "blr %[fn]\n\t"
        "brk #1\n\t"
        :
        : [stack] "r"(stack_top),
          [rec] "r"(record),
          [fn] "r"(reinterpret_cast<void*>(&native_task_fiber_trampoline))
        : "memory");
#else
    (void)stack_top;
    (void)record;
    std::abort();
#endif
    __builtin_unreachable();
}

static bool native_task_fiber_ensure(VjNativeTaskRecord* record) {
    if (!record) return false;
    if (record->fiber) return true;
    if (!record->continuation) {
        record->continuation = static_cast<VjNativeContinuationFrame*>(
            vj_heap_calloc(1, sizeof(VjNativeContinuationFrame)));
        if (!record->continuation) return false;
        record->continuation->owner_vm = record->owner_vm;
    }
    record->fiber = native_task_fiber_create();
    if (!record->fiber) {
        native_task_continuation_destroy_impl(record->continuation);
        record->continuation = nullptr;
    }
    return record->fiber != nullptr;
}

static void native_task_fiber_drive(VjNativeTaskRecord* record) {
    VjNativeTaskFiber* fiber = record->fiber;
    VjNativeTaskRecord* previous = g_native_active_task;
    g_native_active_task = record;
    void* const previous_cells = vj_closure_cell_scope_swap(record->closure_cells);
    if (!record->closure_cell_scope_mark) {
        record->closure_cell_scope_mark = previous_cells;
    }
    // The fiber scheduler switches stacks through C ABI jump contexts.
    // NOLINTNEXTLINE(cert-err52-cpp)
    if (setjmp(fiber->host) == 0) {
        if (!fiber->started) {
            fiber->started = true;
            native_task_fiber_boot(record);
        } else {
            // Resume the parked fiber through its C ABI jump context.
            // NOLINTNEXTLINE(cert-err52-cpp)
            longjmp(fiber->park, 1);
        }
    }
    void* const current_cells = vj_closure_cell_scope_swap(previous_cells);
    record->closure_cells = record->continuation->suspended ? current_cells : nullptr;
    g_native_active_task = previous;
}

// Drive exactly one owner task. New async bodies use this for their initial
// activation; resumptions still arrive through the ready queue. This mirrors
// the V8 boundary where an async function runs synchronously until its first
// suspension and only the continuation becomes a scheduled job.
static bool native_task_drive_record(VjNativeTaskRecord* record) {
    if (!record || !record->future) return false;
    bool cancelled = false;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        cancelled = record->cancelled;
    }
    if (cancelled) {
        // A stale queue entry may race with cancellation, but it must not
        // drive user code after the task became terminal.
        return true;
    }
    if (!record->callable) {
        // Timer/pool tasks complete via the libuv bridge, not the callable pump.
        return true;
    }

    // Resume a parked fiber without re-claiming the future. Install the
    // owner-local HTTP capability only for this owner turn; completion
    // callbacks and worker threads never inherit it.
    vj_net_http_task_response_scope_enter(record->response_sink);
    if (record->stackless && record->continuation &&
        record->continuation->suspended) {
        if (native_async_trace_enabled()) {
            std::fprintf(stderr,
                         "[VJ_NATIVE_ASYNC] task.resume handle=%llu ready=%d queued=%d\n",
                         static_cast<unsigned long long>(record->handle),
                         record->continuation->resume_ready ? 1 : 0,
                         record->queued ? 1 : 0);
        }
        if (!record->continuation->resume_ready) {
            vj_net_http_task_response_scope_leave();
            return true;
        }
        native_task_direct_drive(record);
        if (record->continuation->suspended) {
            vj_net_http_task_response_scope_leave();
            return true;
        }
        if (native_task_settle_and_close_if_requested(record)) {
            vj_net_http_task_response_scope_leave();
            return true;
        }
        vj_net_http_task_response_scope_leave();
        return true;
    }
    if (record->fiber && record->continuation &&
        record->continuation->suspended) {
        native_task_fiber_drive(record);
        if (record->fiber && record->continuation &&
            record->continuation->suspended) {
            vj_net_http_task_response_scope_leave();
            return true;
        }
        if (native_task_settle_and_close_if_requested(record)) {
            vj_net_http_task_response_scope_leave();
            return true;
        }
        vj_net_http_task_response_scope_leave();
        return true;
    }

    if (!vj_future_try_start(record->future)) {
        vj_net_http_task_response_scope_leave();
        return true;
    }
    if (!record->may_suspend || record->stackless) {
        if (native_async_trace_enabled()) {
            std::fprintf(stderr, "[VJ_NATIVE_ASYNC] task.drive handle=%llu mode=%s\n",
                         static_cast<unsigned long long>(record->handle),
                         record->stackless ? "stackless" : "direct");
        }
        if (!native_task_continuation_ensure(record)) {
            bool const closed = native_task_reject_and_close_if_requested(record);
            vj_net_http_task_response_scope_leave();
            if (closed) return true;
            return true;
        }
        native_task_direct_drive(record);
        if (record->continuation->suspended) {
            vj_net_http_task_response_scope_leave();
            return true;
        }
        if (native_task_settle_and_close_if_requested(record)) {
            vj_net_http_task_response_scope_leave();
            return true;
        }
        vj_net_http_task_response_scope_leave();
        return true;
    }
    if (native_async_trace_enabled()) {
        std::fprintf(stderr, "[VJ_NATIVE_ASYNC] task.drive handle=%llu mode=fiber\n",
                     static_cast<unsigned long long>(record->handle));
    }
    if (!native_task_fiber_ensure(record)) {
        bool const closed = native_task_reject_and_close_if_requested(record);
        vj_net_http_task_response_scope_leave();
        if (closed) return true;
        return true;
    }
    native_task_fiber_drive(record);
    if (record->fiber && record->continuation &&
        record->continuation->suspended) {
        vj_net_http_task_response_scope_leave();
        return true;
    }
    if (native_task_settle_and_close_if_requested(record)) {
        vj_net_http_task_response_scope_leave();
        return true;
    }
    vj_net_http_task_response_scope_leave();
    return true;
}

static void native_task_initialize_owner_locked(void) {
    if (!g_native_task_owner_initialized) {
        g_native_task_owner_thread = std::this_thread::get_id();
        g_native_task_owner_initialized = true;
    }
}

static void native_task_initialize_host_owner_locked(void) {
    // A VM owns its task runtime when it is created. Do not let its first
    // native-task call establish the process-wide fallback owner, because that
    // would make a second VM's owner thread appear non-owning.
    if (!vj_vm_current()) native_task_initialize_owner_locked();
}

VjNativeTaskHandle native_task_wrap_future_impl(VjFuture* future) {
    if (!future) return VJ_NATIVE_TASK_HANDLE_INVALID;
    auto* const record = static_cast<VjNativeTaskRecord*>(
        vj_heap_calloc(1, sizeof(VjNativeTaskRecord)));
    if (!record) return VJ_NATIVE_TASK_HANDLE_INVALID;

    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    native_task_initialize_host_owner_locked();
    VjNativeTaskHandle handle = g_native_next_task_handle++;
    while (handle == VJ_NATIVE_TASK_HANDLE_INVALID || g_native_tasks.contains(handle)) {
        handle = g_native_next_task_handle++;
    }
    record->handle = handle;
    record->owner_vm = vj_vm_current();
    record->promise = nullptr;  // The libuv work record owns the promise.
    record->future = future;
    record->callable = nullptr;
    native_task_register_locked(record);
    return handle;
}

VjNativeTaskHandle native_task_spawn_impl(void* callable) {
    g_native_last_spawned_task = nullptr;
    if (!callable) return VJ_NATIVE_TASK_HANDLE_INVALID;
    // LLVM native lowering passes std.task callables through the `any` ABI.
    // That boundary carries a tagged callable value, not necessarily the
    // callable's executable address. Resolve it before storing the task
    // record; otherwise the owner pump would jump to the NaN-box payload.
    const int64_t callable_bits = (int64_t)(uintptr_t)callable;
    if (!native_task_callable_bits_acceptable_impl(callable_bits)) {
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }
    void* target_callable = native_task_callable_bits_to_target_impl(callable_bits);
    if (!target_callable) return VJ_NATIVE_TASK_HANDLE_INVALID;
    native_register_runtime_cleanup_impl();
    // Native task futures must capture the native aggregate ownership hooks
    // before creation; otherwise an array/object result would outlive the
    // task only by accident and be released through the empty default hooks.
    vj_async_set_ownership(vj_native_async_ownership());
    VjFuture* future = vj_future_create();
    if (!future) {
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }
    bool const stackless = native_task_callable_is_stackless(target_callable);
    VjNativeTaskRecord* record = stackless
        ? g_native_stackless_task_record_pool.take()
        : static_cast<VjNativeTaskRecord*>(
              vj_heap_calloc(1, sizeof(VjNativeTaskRecord)));
    if (!record) {
        vj_future_release(future);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }

    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    native_task_initialize_host_owner_locked();
    VjNativeTaskHandle handle = g_native_next_task_handle++;
    while (handle == VJ_NATIVE_TASK_HANDLE_INVALID || g_native_tasks.contains(handle)) {
        handle = g_native_next_task_handle++;
    }
    record->handle = handle;
    record->owner_vm = vj_vm_current();
    // Callable tasks publish only the Future. Libuv-backed timer/probe tasks
    // retain their separate Promise bridge because the backend owns its
    // completion callback.
    record->promise = nullptr;
    record->future = future;
    record->callable = target_callable;
    record->activation.key.backend = VjAsyncActivationBackend::Native;
    record->activation.key.owner = target_callable;
    record->close_on_cancel = false;
    record->close_applied = false;
    record->cancelled = false;
    record->may_suspend = native_task_callable_may_suspend(target_callable);
    record->stackless = stackless;
    record->close_file_handles = nullptr;
    record->fiber = nullptr;
    vj_closure_retain(target_callable);
    native_task_register_locked(record);
    // A stackless async body is run synchronously by its creator until the
    // first await, matching the V8 async activation boundary. When creation
    // already occurs on the owning thread, enqueueing and immediately
    // removing this initial activation only adds a mutex and deque round trip.
    // Non-owner creation still enters the queue so the owner remains the only
    // thread allowed to execute the activation.
    if (!(record->stackless && native_task_is_owner_thread_locked_impl())) {
        native_task_enqueue_handle_locked(record);
    }
    g_native_last_spawned_task = record;
    if (native_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] task.spawn handle=%llu may_suspend=%d stackless=%d\n",
                     static_cast<unsigned long long>(handle), record->may_suspend ? 1 : 0,
                     record->stackless ? 1 : 0);
    }
    return handle;
}

bool native_task_mark_may_suspend_impl(VjNativeTaskHandle handle) {
    if (handle == VJ_NATIVE_TASK_HANDLE_INVALID) return false;
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    VjNativeTaskRecord* const record = native_task_find_locked(handle, vj_vm_current());
    if (!record || record->fiber || record->continuation) return false;
    record->may_suspend = true;
    return true;
}

static void native_task_apply_close_on_cancel_locked(VjNativeTaskRecord* record) {
    if (!record || !record->close_on_cancel || record->close_applied) return;
    record->close_applied = true;
    if (!record->close_file_handles) return;
    for (int64_t const file_handle : *record->close_file_handles) {
        (void)vj_fs_close_handle(file_handle);
    }
}

VjNativeTaskHandle native_task_spawn_opts_impl(void* callable, int64_t close_on_cancel,
                                               int64_t close_files_array) {
    VjNativeTaskHandle const handle = native_task_spawn_impl(callable);
    if (handle == VJ_NATIVE_TASK_HANDLE_INVALID) return handle;

    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    auto it = g_native_tasks.find(handle);
    if (it == g_native_tasks.end() || (it->second == nullptr)) {
        return handle;
    }
    VjNativeTaskRecord* record = it->second;
    record->close_on_cancel = close_on_cancel != 0;
    if (!record->close_on_cancel) return handle;

    auto* files = new (std::nothrow) std::vector<int64_t>();
    if (!files) return handle;
    const int64_t count = vj_array_len(close_files_array);
    for (int64_t i = 0; i < count; ++i) {
        int64_t const item = vj_array_get_at(close_files_array, i);
        if (vj_fs_is_file_handle(item)) {
            files->push_back(item);
        }
    }
    record->close_file_handles = files;
    return handle;
}

VjNativeTaskHandle native_task_timer_impl(int64_t delay_ms) {
    if (delay_ms < 0 || !vj_task_uv_available()) return VJ_NATIVE_TASK_HANDLE_INVALID;
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* promise = vj_promise_create();
    if (!promise) return VJ_NATIVE_TASK_HANDLE_INVALID;
    VjFuture* future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }
    // Bridge owns the promise after a successful arm. Resolve with a NaN-boxed
    // int so native `any` equality matches VM `std.task.timer` results.
    uint64_t const timer_value_bits = (uint64_t)native_task_box_int_impl(1);
    if (!vj_task_uv_start_timer(delay_ms, promise, timer_value_bits)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }

    VjNativeTaskRecord* record =
        static_cast<VjNativeTaskRecord*>(vj_heap_calloc(1, sizeof(VjNativeTaskRecord)));
    if (!record) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }

    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    native_task_initialize_host_owner_locked();
    VjNativeTaskHandle handle = g_native_next_task_handle++;
    while (handle == VJ_NATIVE_TASK_HANDLE_INVALID || g_native_tasks.contains(handle)) {
        handle = g_native_next_task_handle++;
    }
    record->handle = handle;
    record->owner_vm = vj_vm_current();
    record->promise = nullptr;  // owned by libuv bridge
    record->future = future;
    record->callable = nullptr;
    native_task_register_locked(record);
    return handle;
}

VjNativeTaskHandle native_task_pool_result_impl(int64_t result) {
    if (!vj_task_uv_available()) return VJ_NATIVE_TASK_HANDLE_INVALID;
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* promise = vj_promise_create();
    if (!promise) return VJ_NATIVE_TASK_HANDLE_INVALID;
    VjFuture* future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }
    if (!vj_task_uv_start_pool_result(promise, (uint64_t)native_task_box_int_impl(result))) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }

    VjNativeTaskRecord* record =
        static_cast<VjNativeTaskRecord*>(vj_heap_calloc(1, sizeof(VjNativeTaskRecord)));
    if (!record) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }

    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    native_task_initialize_host_owner_locked();
    VjNativeTaskHandle handle = g_native_next_task_handle++;
    while (handle == VJ_NATIVE_TASK_HANDLE_INVALID || g_native_tasks.contains(handle)) {
        handle = g_native_next_task_handle++;
    }
    record->handle = handle;
    record->owner_vm = vj_vm_current();
    record->promise = nullptr;  // owned by libuv bridge
    record->future = future;
    record->callable = nullptr;
    native_task_register_locked(record);
    return handle;
}

static VjNativeTaskHandle native_task_uv_probe_handle(
    bool (*start_fn)(VjPromise*, uint64_t)) {
    if (!vj_task_uv_available()) return VJ_NATIVE_TASK_HANDLE_INVALID;
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* promise = vj_promise_create();
    if (!promise) return VJ_NATIVE_TASK_HANDLE_INVALID;
    VjFuture* future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }
    if (!start_fn(promise, (uint64_t)native_task_box_int_impl(1))) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }

    VjNativeTaskRecord* record =
        static_cast<VjNativeTaskRecord*>(vj_heap_calloc(1, sizeof(VjNativeTaskRecord)));
    if (!record) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return VJ_NATIVE_TASK_HANDLE_INVALID;
    }

    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    native_task_initialize_host_owner_locked();
    VjNativeTaskHandle handle = g_native_next_task_handle++;
    while (handle == VJ_NATIVE_TASK_HANDLE_INVALID || g_native_tasks.contains(handle)) {
        handle = g_native_next_task_handle++;
    }
    record->handle = handle;
    record->owner_vm = vj_vm_current();
    record->promise = nullptr;
    record->future = future;
    record->callable = nullptr;
    native_task_register_locked(record);
    return handle;
}

VjNativeTaskHandle native_task_tcp_loopback_impl(void) {
    return native_task_uv_probe_handle(vj_task_uv_start_tcp_loopback);
}

VjNativeTaskHandle native_task_udp_loopback_impl(void) {
    return native_task_uv_probe_handle(vj_task_uv_start_udp_loopback);
}

size_t native_task_pump_ready_impl(size_t max_tasks) {
    std::vector<VjNativeTaskRecord*> work;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        VjVM* const current_vm = vj_vm_current();
        if (!current_vm && !native_task_is_owner_thread_locked_impl()) return 0;
        auto& queue = native_task_queue_for_vm_locked(current_vm);
        if (native_async_trace_enabled() && !queue.empty()) {
            std::fprintf(stderr, "[VJ_NATIVE_ASYNC] task.pump queue=%zu current_vm=%p\n",
                         queue.size(), static_cast<void*>(current_vm));
        }
        size_t const limit = max_tasks == 0 ? queue.size() : max_tasks;
        while (!queue.empty() && work.size() < limit) {
            VjNativeTaskRecord* const record = queue.front();
            queue.pop_front();
            if (!record || !native_task_is_live_locked(record)) continue;
            record->queued = false;
            if (record->owner_vm == current_vm) {
                work.push_back(record);
            } else if (native_async_trace_enabled()) {
                std::fprintf(stderr,
                             "[VJ_NATIVE_ASYNC] task.pump owner_mismatch handle=%llu owner_vm=%p current_vm=%p\n",
                             static_cast<unsigned long long>(record->handle),
                             static_cast<void*>(record->owner_vm),
                             static_cast<void*>(current_vm));
            }
        }
    }
    size_t processed = 0;
    for (VjNativeTaskRecord* record : work) {
        if (native_task_drive_record(record)) ++processed;
    }
    return processed;
}

bool native_task_start_owner_impl(uint64_t handle) {
    VjNativeTaskRecord* record = nullptr;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        if (!native_task_is_owner_thread_locked_impl()) return false;
        record = native_task_find_locked(handle, vj_vm_current());
        if (!record || !record->callable) return false;
        if (record->queued) native_task_remove_from_queues_locked(record);
    }
    return native_task_drive_record(record);
}

VjFuture* native_task_last_spawned_future_impl(uint64_t handle) {
    VjNativeTaskRecord* const record = g_native_last_spawned_task;
    if (!record || record->handle != handle) return nullptr;
    return record->future;
}

bool native_task_start_last_spawned_owner_impl(uint64_t handle) {
    VjNativeTaskRecord* const record = g_native_last_spawned_task;
    if (!record || record->handle != handle) return false;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        if (!native_task_is_owner_thread_locked_impl()) return false;
        if (record->queued) native_task_remove_from_queues_locked(record);
    }
    g_native_last_spawned_task = nullptr;
    return native_task_drive_record(record);
}

size_t native_task_pump_impl(size_t max_tasks) {
    // Fiber/task ready queue only. Do not run libuv here: UV_NOWAIT during
    // fromAsyncBody sync-start would fire timer(0) before the Promise returns
    // to the caller (Node: macrotasks wait until after microtask/await hops).
    // Owner drains and waitFor/waitSettled drive UV explicitly.
    return native_task_pump_ready_impl(max_tasks);
}

bool native_task_is_owner_thread_impl(void) {
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    native_task_initialize_host_owner_locked();
    return native_task_is_owner_thread_locked_impl();
}

static VjNativeTaskRecord* native_task_record(VjNativeTaskHandle handle) {
    if (handle == VJ_NATIVE_TASK_HANDLE_INVALID) return nullptr;
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    return native_task_find_locked(handle, vj_vm_current());
}

VjFuture* native_task_future_impl(uint64_t handle) {
    VjNativeTaskRecord const* record = native_task_record(handle);
    return record ? record->future : nullptr;
}

bool native_task_active_fiber_started_impl(void) {
    return g_native_active_task && g_native_active_task->fiber &&
           g_native_active_task->fiber->started;
}

bool native_task_stackless_active_impl(void) {
    return g_native_active_task && g_native_active_task->stackless &&
           g_native_active_task->continuation != nullptr;
}

bool native_task_stackless_suspended_impl(void) {
    VjNativeTaskRecord* const active = g_native_active_task;
    return active && active->stackless && active->continuation &&
           active->continuation->suspended;
}

bool native_task_fuse_stackless_tail_impl(void* callable) {
    VjNativeTaskRecord* const active = g_native_active_task;
    return callable && active && active->stackless && active->continuation &&
           active->callable == callable && active->continuation->tail_parent != nullptr;
}

bool native_task_stackless_tail_fusion_allowed_impl(void* callable) {
    VjNativeTaskRecord* const active = g_native_active_task;
    if (!callable || !active || !active->stackless || active->fiber ||
        !active->continuation || active->continuation->suspended ||
        !native_task_callable_is_stackless(callable)) {
        return false;
    }

    // Admission happens before child execution. Keep the parent frame alive
    // for its active machine invocation, while the child receives an empty,
    // independent resume state for both fulfilled and rejected continuations.
    VjNativeContinuationFrame* const child = static_cast<VjNativeContinuationFrame*>(
        vj_heap_calloc(1, sizeof(VjNativeContinuationFrame)));
    if (!child) return false;
    child->owner_vm = active->continuation->owner_vm;
    child->tail_parent = active->continuation;
    active->continuation = child;

    vj_closure_retain(callable);
    void* const previous = active->callable;
    active->callable = callable;
    if (previous) vj_closure_release(previous);
    active->may_suspend = true;
    active->stackless = true;
    return true;
}

size_t native_task_live_handles_impl(void) {
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    return g_native_tasks.size();
}

bool native_task_is_task_impl(VjNativeTaskHandle handle) {
    return native_task_record(handle) != nullptr;
}

bool native_task_close_impl(VjNativeTaskHandle handle) {
    if (handle == VJ_NATIVE_TASK_HANDLE_INVALID) return false;
    VjNativeTaskRecord* record = nullptr;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        record = native_task_find_locked(handle, vj_vm_current());
        if (!record) {
            return false;
        }
        native_task_unregister_locked(record);
        if (record->queued) native_task_remove_from_queues_locked(record);
    }
    if (record->future) {
        vj_task_uv_detach_future(record->future);
    }
    native_task_restore_closure_cells(record);
    native_task_fiber_destroy_impl(record->fiber);
    record->fiber = nullptr;
    native_task_continuation_destroy_impl(record->continuation);
    record->continuation = nullptr;
    vj_closure_release(record->callable);
    vj_future_release(record->future);
    if (record->promise) {
        vj_promise_destroy(record->promise);
    }
    delete record->close_file_handles;
    record->close_file_handles = nullptr;
    bool const recycle_stackless = record->stackless &&
        native_task_is_owner_thread_locked_impl();
    if (!recycle_stackless || !g_native_stackless_task_record_pool.recycle(record)) {
        vj_heap_free(record);
    }
    return true;
}

int64_t native_task_state_impl(VjNativeTaskHandle handle) {
    VjNativeTaskRecord const* record = native_task_record(handle);
    int64_t state = VJ_NATIVE_TASK_TIMEOUT;
    if (record && record->future) {
        switch (vj_future_state(record->future)) {
            case VJ_FUTURE_PENDING: state = VJ_NATIVE_TASK_PENDING; break;
            case VJ_FUTURE_RUNNING: state = VJ_NATIVE_TASK_RUNNING; break;
            case VJ_FUTURE_RESOLVED: state = VJ_NATIVE_TASK_READY; break;
            case VJ_FUTURE_REJECTED: state = VJ_NATIVE_TASK_REJECTED; break;
            case VJ_FUTURE_CANCELLED: state = VJ_NATIVE_TASK_CANCELLED; break;
        }
    }
    return state;
}

bool native_task_is_ready_impl(VjNativeTaskHandle handle) {
    VjNativeTaskRecord const* record = native_task_record(handle);
    return (record != nullptr) && (record->future != nullptr) &&
           vj_future_is_complete(record->future);
}

int64_t native_task_wait_for_impl(VjNativeTaskHandle handle, int64_t timeout_ms) {
    VjNativeTaskRecord const* record = native_task_record(handle);
    // timeout_ms < 0 means unbounded owner wait (language `await`).
    if (!record || !record->future || timeout_ms < -1) return 0;

    const bool unbounded = timeout_ms < 0;

    // Language `await` inside a running native task fiber: park the fiber and
    // return to the owner pump / libuv loop instead of nested cooperative wait.
    if (unbounded && g_native_active_task && g_native_active_task->fiber &&
        g_native_active_task->fiber->started &&
        !vj_future_is_complete(record->future)) {
        VjNativeTaskRecord* active = g_native_active_task;
        VjNativeTaskFiber* fiber = active->fiber;
        VjNativeContinuationFrame* const continuation = active->continuation;
        if (!continuation) return 0;
        // The fiber scheduler parks through a C ABI jump context.
        // NOLINTNEXTLINE(cert-err52-cpp)
        if (setjmp(fiber->park) == 0) {
            continuation->await_future = record->future;
            vj_future_retain(record->future);
            continuation->suspended = true;
            continuation->saved_jump_frame = g_native_jump_frame;
            g_native_jump_frame = nullptr;
            continuation->await_subscription = vj_future_subscribe(
                record->future, native_task_await_resume_cb_impl, active);
            if (vj_future_is_complete(record->future)) {
                // Completed during subscribe; stay on the fiber and take the value.
                if (continuation->await_subscription) {
                    (void)vj_future_unsubscribe(record->future,
                                                continuation->await_subscription);
                    continuation->await_subscription = nullptr;
                }
                continuation->suspended = false;
                g_native_jump_frame = continuation->saved_jump_frame;
                continuation->saved_jump_frame = nullptr;
                {
                    std::lock_guard<std::mutex> const guard(g_native_task_lock);
                    if (active->queued) native_task_remove_from_queues_locked(active);
                }
            } else {
                // Return to the owner pump through the fiber's C ABI context.
                // NOLINTNEXTLINE(cert-err52-cpp)
                longjmp(fiber->host, 1);
            }
        } else {
            g_native_jump_frame = continuation->saved_jump_frame;
            continuation->saved_jump_frame = nullptr;
        }

        if (continuation->await_subscription) {
            (void)vj_future_unsubscribe(continuation->await_future,
                                        continuation->await_subscription);
            continuation->await_subscription = nullptr;
        }
        continuation->suspended = false;
        VjFuture* awaited = continuation->await_future;
        continuation->await_future = nullptr;
        uint64_t value = 0;
        void* error = nullptr;
        VjFutureWaitResult const wait_result = vj_future_wait_for(awaited, 0, &value, &error);
    vj_future_release(awaited);
        if (wait_result == VJ_FUTURE_WAIT_RESOLVED) return (int64_t)value;
        if (wait_result == VJ_FUTURE_WAIT_REJECTED) {
            uint64_t exception_bits = 0;
            if (native_task_async_error_value_impl(error, &exception_bits) && exception_bits) {
                vj_native_throw_typed((int64_t)exception_bits,
                                      VJ_NATIVE_THROW_HINT_EXCEPTION_ARRAY);
            }
            return 0;
        }
        return 0;
    }

    const auto start = std::chrono::steady_clock::now();
    for (;;) {
        bool owner = false;
        {
            std::lock_guard<std::mutex> const guard(g_native_task_lock);
            owner = native_task_is_owner_thread_locked_impl();
        }
        if (owner && (timeout_ms > 0 || unbounded)) {
            native_task_pump_impl(1);
            (void)vj_task_uv_pump();
        }
        uint64_t value = 0;
        void* error = nullptr;
        VjFutureWaitResult const result = vj_future_wait_for(record->future, 0, &value, &error);
        if (result == VJ_FUTURE_WAIT_RESOLVED) return (int64_t)value;
        if (result == VJ_FUTURE_WAIT_REJECTED) {
            uint64_t exception_bits = 0;
            if (native_task_async_error_value_impl(error, &exception_bits) && exception_bits) {
                vj_native_throw_typed((int64_t)exception_bits,
                                      VJ_NATIVE_THROW_HINT_EXCEPTION_ARRAY);
            }
            return 0;
        }
        if (result == VJ_FUTURE_WAIT_CANCELLED) return 0;
        if (timeout_ms == 0) return 0;
        if (!unbounded) {
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start).count();
            if (elapsed >= timeout_ms) return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

bool native_task_cancel_impl(VjNativeTaskHandle handle) {
    VjFuture* future = nullptr;
    VjFuture* awaited = nullptr;
    VjFutureSubscription subscription = nullptr;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        VjNativeTaskRecord* const record = native_task_find_locked(handle, vj_vm_current());
        if (!record || !record->future) return false;
        // The task future becomes RUNNING before the owner starts the
        // callable. Cancellation is only a pre-start transition; do not mark
        // a running continuation cancelled when the public future rejects the
        // transition.
        if (vj_future_state(record->future) != VJ_FUTURE_PENDING) return false;
        native_task_apply_close_on_cancel_locked(record);
        record->cancelled = true;
        if (record->continuation && record->stackless) {
            awaited = record->continuation->await_future;
            subscription = record->continuation->await_subscription;
            record->continuation->await_future = nullptr;
            record->continuation->await_subscription = nullptr;
            record->continuation->resume_ready = false;
            record->continuation->suspended = false;
        }
        future = record->future;
        vj_future_retain(future);
    }
    if (awaited && subscription) {
        (void)vj_future_unsubscribe(awaited, subscription);
    }
    if (awaited) vj_future_release(awaited);
    (void)vj_task_uv_cancel_for_future(future);
    bool const cancelled = vj_future_cancel(future);
    vj_future_release(future);
    return cancelled;
}

bool native_task_is_cancelled_impl(VjNativeTaskHandle handle) {
    VjNativeTaskRecord const* record = native_task_record(handle);
    return (record != nullptr) && (record->future != nullptr) &&
           vj_future_state(record->future) == VJ_FUTURE_CANCELLED;
}

static VjNativeCancellationTokenRecord* native_cancellation_token_find_locked(
    uint64_t handle, VjVM* owner_vm);

uint64_t native_task_create_cancellation_token_impl(void) {
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjFuture* const future = vj_future_create();
    if (!future) return 0;
    auto* const record = static_cast<VjNativeCancellationTokenRecord*>(
        vj_heap_calloc(1, sizeof(VjNativeCancellationTokenRecord)));
    if (!record) {
        vj_future_release(future);
        return 0;
    }
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    native_task_initialize_host_owner_locked();
    uint64_t handle = g_native_next_cancellation_token_handle++;
    while (handle == 0 || g_native_cancellation_tokens.contains(handle)) {
        handle = g_native_next_cancellation_token_handle++;
    }
    record->handle = handle;
    record->owner_vm = vj_vm_current();
    record->future = future;
    record->timer_context = nullptr;
    g_native_cancellation_tokens.emplace(handle, record);
    return handle;
}

static void native_cancellation_token_timer_callback(void* user_data) {
    auto* const context =
        static_cast<VjCancellationTokenTimerContext*>(user_data);
    if (!context) return;
    context->timeout_handle = VJ_TASK_UV_TIMEOUT_INVALID;
    context->fired = true;
    VjFuture* const future = context->future;
    context->future = nullptr;
    if (!future) return;
    (void)vj_future_cancel(future);
    vj_future_release(future);
}

static void native_cancellation_token_dispose_timer(
    VjNativeCancellationTokenRecord* record) {
    if (!record || !record->timer_context) return;
    auto* const context = record->timer_context;
    record->timer_context = nullptr;
    if (context->timeout_handle != VJ_TASK_UV_TIMEOUT_INVALID) {
        (void)vj_task_uv_cancel_timeout_handle(context->timeout_handle);
        context->timeout_handle = VJ_TASK_UV_TIMEOUT_INVALID;
    }
    if (context->future) {
        vj_future_release(context->future);
        context->future = nullptr;
    }
    delete context;
}

uint64_t native_task_create_cancellation_token_after_impl(int64_t delay_ms) {
    if (delay_ms < 0) return 0;
    uint64_t const handle = native_task_create_cancellation_token_impl();
    if (!handle) return 0;

    VjNativeCancellationTokenRecord* record = nullptr;
    VjCancellationTokenTimerContext* context = nullptr;
    bool setup_failed = false;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        record = native_cancellation_token_find_locked(handle, vj_vm_current());
        if (!record || !record->future) {
            setup_failed = true;
        } else {
            context = new (std::nothrow) VjCancellationTokenTimerContext{
                record->future, VJ_TASK_UV_TIMEOUT_INVALID, false};
            if (!context) {
                setup_failed = true;
            } else {
                vj_future_retain(context->future);
                record->timer_context = context;
            }
        }
    }

    if (setup_failed) {
        (void)native_task_close_cancellation_token_impl(handle);
        return 0;
    }

    if (vj_task_uv_schedule_timeout_handle(
            delay_ms, native_cancellation_token_timer_callback,
            context, &context->timeout_handle)) {
        return handle;
    }

    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        auto const it = g_native_cancellation_tokens.find(handle);
        if (it != g_native_cancellation_tokens.end() && it->second == record) {
            g_native_cancellation_tokens.erase(it);
        }
    }
    native_cancellation_token_dispose_timer(record);
    vj_future_release(record->future);
    vj_heap_free(record);
    return 0;
}

static VjNativeCancellationTokenRecord* native_cancellation_token_find_locked(
    uint64_t handle, VjVM* owner_vm) {
    auto const it = g_native_cancellation_tokens.find(handle);
    if (it == g_native_cancellation_tokens.end() || !it->second) return nullptr;
    if (it->second->owner_vm != owner_vm) return nullptr;
    return it->second;
}

bool native_task_is_cancellation_token_impl(uint64_t handle) {
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    return native_cancellation_token_find_locked(handle, vj_vm_current()) != nullptr;
}

bool native_task_cancel_cancellation_token_impl(uint64_t handle) {
    VjFuture* future = nullptr;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        VjNativeCancellationTokenRecord* const record =
            native_cancellation_token_find_locked(handle, vj_vm_current());
        if (!record || !record->future) return false;
        native_cancellation_token_dispose_timer(record);
        future = record->future;
        vj_future_retain(future);
    }
    bool const cancelled = vj_future_cancel(future);
    vj_future_release(future);
    return cancelled;
}

bool native_task_is_cancellation_token_cancelled_impl(uint64_t handle) {
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    VjNativeCancellationTokenRecord* const record =
        native_cancellation_token_find_locked(handle, vj_vm_current());
    return record && record->future &&
           vj_future_state(record->future) == VJ_FUTURE_CANCELLED;
}

bool native_task_close_cancellation_token_impl(uint64_t handle) {
    VjNativeCancellationTokenRecord* record = nullptr;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        auto const it = g_native_cancellation_tokens.find(handle);
        if (it == g_native_cancellation_tokens.end() || !it->second ||
            it->second->owner_vm != vj_vm_current()) return false;
        record = it->second;
        g_native_cancellation_tokens.erase(it);
    }
    native_cancellation_token_dispose_timer(record);
    vj_future_release(record->future);
    vj_heap_free(record);
    return true;
}

VjFuture* native_task_cancellation_token_future_impl(uint64_t handle) {
    std::lock_guard<std::mutex> const guard(g_native_task_lock);
    VjNativeCancellationTokenRecord* const record =
        native_cancellation_token_find_locked(handle, vj_vm_current());
    if (!record || !record->future) return nullptr;
    vj_future_retain(record->future);
    return record->future;
}

namespace {

struct NativeCallbackJob {
    void* callable;
};

static void native_callback_trampoline(void* user_data) {
    auto* job = static_cast<NativeCallbackJob*>(user_data);
    if (!job) return;
    if (job->callable) {
        (void)vj_closure_call_values(job->callable, 0, nullptr);
        vj_closure_release(job->callable);
    }
    vj_heap_free(job);
}

static void native_callback_discard(void* user_data) {
    auto* job = static_cast<NativeCallbackJob*>(user_data);
    if (!job) return;
    if (job->callable) vj_closure_release(job->callable);
    vj_heap_free(job);
}

using OwnedVoidJobEnqueueFn = bool (*)(VoidCallback, void*, VjEventLoopDiscardFn);

static bool native_next_tick_enqueue_owned(VoidCallback callback, void* user_data,
                                           VjEventLoopDiscardFn discard_fn) {
    return next_tick_enqueue_owned_impl(callback, user_data, discard_fn);
}

static bool native_microtask_enqueue_owned(VoidCallback callback, void* user_data,
                                           VjEventLoopDiscardFn discard_fn) {
    return microtask_enqueue_for_vm_owned_impl(
        vj_vm_current(), callback, user_data, discard_fn);
}

static bool native_enqueue_callback(void* callable,
                                    OwnedVoidJobEnqueueFn enqueue) {
    if (!callable || !enqueue) return false;
    const int64_t callable_bits = (int64_t)(uintptr_t)callable;
    if (!native_task_callable_bits_acceptable_impl(callable_bits)) return false;
    void* target = native_task_callable_bits_to_target_impl(callable_bits);
    if (!target) return false;

    // Drain is invoked from generated main return (llvm_emit_main_turn_drain),
    // not atexit — runtime cleanup atexit handlers can destroy closures first.
    auto* job = static_cast<NativeCallbackJob*>(vj_heap_alloc(sizeof(NativeCallbackJob)));
    if (!job) return false;
    job->callable = target;
    vj_closure_retain(target);
    if (!enqueue(native_callback_trampoline, job, native_callback_discard)) {
        vj_closure_release(target);
        vj_heap_free(job);
        return false;
    }
    return true;
}

static bool native_schedule_timeout(void* callable, int64_t delay_ms) {
    if (!callable || delay_ms < 0 || !vj_task_uv_available()) return false;
    const int64_t callable_bits = (int64_t)(uintptr_t)callable;
    if (!native_task_callable_bits_acceptable_impl(callable_bits)) return false;
    void* target = native_task_callable_bits_to_target_impl(callable_bits);
    if (!target) return false;

    auto* job = static_cast<NativeCallbackJob*>(vj_heap_alloc(sizeof(NativeCallbackJob)));
    if (!job) return false;
    job->callable = target;
    vj_closure_retain(target);
    if (!vj_task_uv_schedule_timeout(delay_ms, native_callback_trampoline, job)) {
        vj_closure_release(target);
        vj_heap_free(job);
        return false;
    }
    return true;
}

static bool native_schedule_immediate(void* callable) {
    if (!callable || !vj_task_uv_available()) return false;
    const int64_t callable_bits = (int64_t)(uintptr_t)callable;
    if (!native_task_callable_bits_acceptable_impl(callable_bits)) return false;
    void* target = native_task_callable_bits_to_target_impl(callable_bits);
    if (!target) return false;

    auto* job = static_cast<NativeCallbackJob*>(vj_heap_alloc(sizeof(NativeCallbackJob)));
    if (!job) return false;
    job->callable = target;
    vj_closure_retain(target);
    if (!vj_task_uv_schedule_immediate(native_callback_trampoline, job)) {
        vj_closure_release(target);
        vj_heap_free(job);
        return false;
    }
    return true;
}

}  // namespace

bool native_next_tick_impl(void* callable) {
    return native_enqueue_callback(callable, native_next_tick_enqueue_owned);
}

bool native_queue_microtask_impl(void* callable) {
    return native_enqueue_callback(callable, native_microtask_enqueue_owned);
}

bool native_set_timeout_impl(void* callable, int64_t delay_ms) {
    return native_schedule_timeout(callable, delay_ms);
}

bool native_set_immediate_impl(void* callable) {
    return native_schedule_immediate(callable);
}

void native_task_runtime_cleanup_impl(void) {
    std::unordered_map<VjNativeTaskHandle, VjNativeTaskRecord*> tasks;
    std::unordered_map<uint64_t, VjNativeCancellationTokenRecord*> tokens;
    {
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        tasks.swap(g_native_tasks);
        tokens.swap(g_native_cancellation_tokens);
        g_native_task_vm_records.clear();
        g_native_task_queue.clear();
        g_native_task_vm_queues.clear();
        g_native_task_owner_initialized = false;
        g_native_next_task_handle = 1;
        g_native_next_cancellation_token_handle = 1;
    }
    for (const auto& entry : tasks) {
        VjNativeTaskRecord* record = entry.second;
        if (!record) continue;
        native_task_fiber_destroy_impl(record->fiber);
        record->fiber = nullptr;
        native_task_continuation_destroy_impl(record->continuation);
        record->continuation = nullptr;
        vj_closure_release(record->callable);
        vj_future_release(record->future);
        vj_promise_destroy(record->promise);
        delete record->close_file_handles;
        record->close_file_handles = nullptr;
        vj_heap_free(record);
    }
    for (const auto& entry : tokens) {
        VjNativeCancellationTokenRecord* record = entry.second;
        if (!record) continue;
        native_cancellation_token_dispose_timer(record);
        vj_future_release(record->future);
        vj_heap_free(record);
    }
}

int64_t native_event_loop_drain_once_impl(void) {
    return (int64_t)vj_event_loop_drain_once();
}

int64_t native_event_loop_drain_until_idle_impl(void) {
    return (int64_t)vj_event_loop_drain_until_idle();
}

int64_t native_event_loop_next_tick_pending_impl(void) {
    return (int64_t)vj_event_loop_next_tick_pending();
}

int64_t native_event_loop_microtask_pending_impl(void) {
    return (int64_t)vj_event_loop_microtask_pending();
}


struct NativeAwaitParkBridge {
    VjPromise* bridge = nullptr;
};

static void native_on_promise_settle_for_await_park(void* user_data, bool fulfilled,
                                                    uint64_t bits) {
    auto* state = static_cast<NativeAwaitParkBridge*>(user_data);
    if (!state || !state->bridge) return;
    if (fulfilled) {
        (void)vj_promise_resolve(state->bridge, bits);
    } else {
        VjNativeAsyncError* error = vj_native_async_error_create(bits);
        (void)vj_promise_reject(state->bridge, error);
        vj_native_async_error_release(error);
    }
    vj_promise_destroy(state->bridge);
    state->bridge = nullptr;
    vj_heap_free(state);
}

struct NativeAwaitMicroHopState {
    VjPromise* bridge = nullptr;
    bool fulfilled = false;
    uint64_t bits = 0;
};

static void native_await_micro_hop_trampoline(void* user_data) {
    auto* state = static_cast<NativeAwaitMicroHopState*>(user_data);
    if (!state || !state->bridge) return;
    if (state->fulfilled) {
        (void)vj_promise_resolve(state->bridge, state->bits);
    } else {
        VjNativeAsyncError* error = vj_native_async_error_create(state->bits);
        (void)vj_promise_reject(state->bridge, error);
        vj_native_async_error_release(error);
    }
    vj_promise_destroy(state->bridge);
    state->bridge = nullptr;
    vj_heap_free(state);
}

/** Node: await of settled Promise resumes on a microtask inside a fiber. */
static bool native_request_await_microtask_hop(bool fulfilled, uint64_t bits,
                                               VjFuture** out_future) {
    if (!out_future) return false;
    *out_future = nullptr;
    if (!g_native_active_task ||
        (!g_native_active_task->stackless &&
         (!g_native_active_task->fiber || !g_native_active_task->fiber->started))) {
        return false;
    }

    VjPromise* bridge = vj_promise_create();
    if (!bridge || !bridge->future) {
        if (bridge) vj_promise_destroy(bridge);
        return false;
    }
    auto* state = static_cast<NativeAwaitMicroHopState*>(
        vj_heap_calloc(1, sizeof(NativeAwaitMicroHopState)));
    if (!state) {
        vj_promise_destroy(bridge);
        return false;
    }
    state->bridge = bridge;
    state->fulfilled = fulfilled;
    state->bits = bits;
    VjFuture* park_future = bridge->future;
    vj_future_retain(park_future);
    if (!vj_microtask_enqueue(native_await_micro_hop_trampoline, state)) {
        vj_future_release(park_future);
        vj_heap_free(state);
        vj_promise_destroy(bridge);
        return false;
    }
    *out_future = park_future;
    return true;
}

/** Park active fiber on `future`; on resume return value or throw reject reason. */
static int64_t native_fiber_await_future_value(VjFuture* future) {
    if (!future || !g_native_active_task || !g_native_active_task->fiber ||
        !g_native_active_task->fiber->started) {
        return 0;
    }
    if (vj_future_is_complete(future)) {
        uint64_t value = 0;
        void* error = nullptr;
        VjFutureWaitResult const wait_result = vj_future_wait_for(future, 0, &value, &error);
        if (wait_result == VJ_FUTURE_WAIT_RESOLVED) return (int64_t)value;
        uint64_t reason = 0;
        if (native_task_async_error_value_impl(error, &reason) && reason) {
            vj_native_throw((int64_t)reason);
        }
        return 0;
    }

    VjNativeTaskRecord* active = g_native_active_task;
    VjNativeTaskFiber* fiber = active->fiber;
    VjNativeContinuationFrame* const continuation = active->continuation;
    if (!continuation) return 0;
    // The fiber scheduler parks through a C ABI jump context.
    // NOLINTNEXTLINE(cert-err52-cpp)
    if (setjmp(fiber->park) == 0) {
        vj_native_feedback_boundary("asyncSuspend");
        continuation->await_future = future;
        vj_future_retain(future);
        continuation->suspended = true;
        continuation->saved_jump_frame = g_native_jump_frame;
        g_native_jump_frame = nullptr;
        continuation->await_subscription =
            vj_future_subscribe(future, vj::runtime::native_task_await_resume_cb_impl, active);
        if (vj_future_is_complete(future)) {
            if (continuation->await_subscription) {
                (void)vj_future_unsubscribe(future, continuation->await_subscription);
                continuation->await_subscription = nullptr;
            }
            continuation->suspended = false;
            g_native_jump_frame = continuation->saved_jump_frame;
            continuation->saved_jump_frame = nullptr;
            {
                std::lock_guard<std::mutex> const guard(g_native_task_lock);
                if (active->queued) native_task_remove_from_queues_locked(active);
            }
        } else {
            // Return to the owner pump through the fiber's C ABI context.
            // NOLINTNEXTLINE(cert-err52-cpp)
            longjmp(fiber->host, 1);
        }
    } else {
        g_native_jump_frame = continuation->saved_jump_frame;
        continuation->saved_jump_frame = nullptr;
    }

    if (continuation->await_subscription) {
        (void)vj_future_unsubscribe(continuation->await_future,
                                    continuation->await_subscription);
        continuation->await_subscription = nullptr;
    }
    continuation->suspended = false;
    VjFuture* awaited = continuation->await_future;
    continuation->await_future = nullptr;
    uint64_t value = 0;
    void* error = nullptr;
    VjFutureWaitResult const wait_result = vj_future_wait_for(awaited, 0, &value, &error);
    vj_future_release(awaited);
    if (wait_result == VJ_FUTURE_WAIT_RESOLVED) return (int64_t)value;
    uint64_t reason = 0;
    if (native_task_async_error_value_impl(error, &reason) && reason) {
        vj_native_throw((int64_t)reason);
    }
    return 0;
}

int64_t native_task_stackless_mode_impl(void) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    return active && active->stackless && continuation && continuation->suspended &&
                   continuation->resume_ready
               ? 1
               : 0;
}

void native_task_stackless_set_state_impl(size_t state) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!active || !continuation || !active->stackless) return;
    continuation->stackless_resume_state = state;
}

int64_t native_task_stackless_resume_state_impl(void) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!active || !continuation || !active->stackless) return 0;
    return static_cast<int64_t>(continuation->stackless_resume_state);
}

int64_t native_task_stackless_resume_kind_impl(void) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!active || !continuation || !active->stackless) return 0;
    return static_cast<int64_t>(continuation->stackless_resume_kind);
}

void* native_task_stackless_slot_impl(size_t index) {
    return native_task_stackless_slot_sized_impl(index, sizeof(int64_t));
}

void* native_task_stackless_slot_sized_impl(size_t index, size_t size_bytes) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!active || !continuation || !active->stackless) return nullptr;
    if (size_bytes == 0) return nullptr;
    if (index >= continuation->stackless_slot_count) {
        size_t const old_count = continuation->stackless_slot_count;
        size_t const new_count = index + 1;
        size_t new_capacity = continuation->stackless_slot_capacity;
        if (new_capacity == 0) new_capacity = 4;
        while (new_capacity < new_count) new_capacity *= 2;
        void** const slots = static_cast<void**>(
            vj_heap_calloc(new_capacity, sizeof(void*)));
        size_t* const sizes = static_cast<size_t*>(
            vj_heap_calloc(new_capacity, sizeof(size_t)));
        uint64_t* const roots = static_cast<uint64_t*>(
            vj_heap_calloc(new_capacity, sizeof(uint64_t)));
        uint64_t** const field_roots = static_cast<uint64_t**>(
            vj_heap_calloc(new_capacity, sizeof(uint64_t*)));
        size_t* const field_counts = static_cast<size_t*>(
            vj_heap_calloc(new_capacity, sizeof(size_t)));
        size_t* const field_capacities = static_cast<size_t*>(
            vj_heap_calloc(new_capacity, sizeof(size_t)));
        if (!slots || !sizes || !roots || !field_roots || !field_counts || !field_capacities) {
            vj_heap_free(slots);
            vj_heap_free(sizes);
            vj_heap_free(roots);
            vj_heap_free(field_roots);
            vj_heap_free(field_counts);
            vj_heap_free(field_capacities);
            return nullptr;
        }
        if (continuation->stackless_slots && old_count != 0) {
            memcpy(slots, continuation->stackless_slots, old_count * sizeof(void*));
            memcpy(sizes, continuation->stackless_slot_sizes, old_count * sizeof(size_t));
        }
        if (continuation->stackless_slot_root_values && old_count != 0) {
            memcpy(roots, continuation->stackless_slot_root_values,
                   old_count * sizeof(uint64_t));
        }
        if (continuation->stackless_slot_field_root_values && old_count != 0) {
            memcpy(field_roots, continuation->stackless_slot_field_root_values,
                   old_count * sizeof(uint64_t*));
            memcpy(field_counts, continuation->stackless_slot_field_root_counts,
                   old_count * sizeof(size_t));
            memcpy(field_capacities, continuation->stackless_slot_field_root_capacities,
                   old_count * sizeof(size_t));
        }
        vj_heap_free(continuation->stackless_slots);
        vj_heap_free(continuation->stackless_slot_sizes);
        vj_heap_free(continuation->stackless_slot_root_values);
        vj_heap_free(continuation->stackless_slot_field_root_values);
        vj_heap_free(continuation->stackless_slot_field_root_counts);
        vj_heap_free(continuation->stackless_slot_field_root_capacities);
        continuation->stackless_slots = slots;
        continuation->stackless_slot_sizes = sizes;
        continuation->stackless_slot_root_values = roots;
        continuation->stackless_slot_field_root_values = field_roots;
        continuation->stackless_slot_field_root_counts = field_counts;
        continuation->stackless_slot_field_root_capacities = field_capacities;
        continuation->stackless_slot_count = new_count;
        continuation->stackless_slot_capacity = new_capacity;
    }
    if (!continuation->stackless_slots[index] ||
        continuation->stackless_slot_sizes[index] < size_bytes) {
        void* const replacement = vj_heap_calloc(1, size_bytes);
        if (!replacement) return nullptr;
        if (continuation->stackless_slots[index]) {
            memcpy(replacement, continuation->stackless_slots[index],
                   continuation->stackless_slot_sizes[index]);
            vj_heap_free(continuation->stackless_slots[index]);
        }
        continuation->stackless_slots[index] = replacement;
        continuation->stackless_slot_sizes[index] = size_bytes;
    }
    return continuation->stackless_slots[index];
}

void native_task_stackless_store_impl(size_t index, uint64_t value_bits) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!active || !continuation || !active->stackless) return;
    if (!native_task_stackless_slot_impl(index)) return;
    if (native_async_trace_enabled()) {
        std::fprintf(stderr,
                     "[VJ_NATIVE_ASYNC] stackless.store handle=%llu index=%zu bits=0x%016llx\n",
                     static_cast<unsigned long long>(active->handle), index,
                     static_cast<unsigned long long>(value_bits));
    }
    uint64_t const old_bits = continuation->stackless_slot_root_values[index];
    if (old_bits == value_bits) {
        *static_cast<uint64_t*>(continuation->stackless_slots[index]) = value_bits;
        return;
    }
    VjAsyncOwnership const ownership = vj_native_async_ownership();
    if (value_bits && ownership.retain_value) ownership.retain_value(value_bits, nullptr);
    *static_cast<uint64_t*>(continuation->stackless_slots[index]) = value_bits;
    continuation->stackless_slot_root_values[index] = value_bits;
    if (old_bits && ownership.release_value) ownership.release_value(old_bits, nullptr);
}

void native_task_stackless_refresh_aggregate_roots_impl(size_t index) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!active || !continuation || !active->stackless ||
        index >= continuation->stackless_slot_count || !continuation->stackless_slots[index]) {
        return;
    }
    VjAsyncOwnership const ownership = vj_native_async_ownership();
    for (size_t root = 0; root < continuation->stackless_slot_field_root_counts[index]; ++root) {
        uint64_t const value_bits = continuation->stackless_slot_field_root_values[index][root];
        if (value_bits && ownership.release_value) ownership.release_value(value_bits, nullptr);
    }
    continuation->stackless_slot_field_root_counts[index] = 0;
    const size_t word_count = continuation->stackless_slot_sizes[index] / sizeof(uint64_t);
    if (word_count == 0) return;
    if (continuation->stackless_slot_field_root_capacities[index] < word_count) {
        uint64_t* const roots = static_cast<uint64_t*>(
            vj_heap_realloc(continuation->stackless_slot_field_root_values[index],
                            word_count * sizeof(uint64_t)));
        if (!roots) return;
        continuation->stackless_slot_field_root_values[index] = roots;
        continuation->stackless_slot_field_root_capacities[index] = word_count;
    }
    const uint8_t* bytes = static_cast<const uint8_t*>(continuation->stackless_slots[index]);
    for (size_t word = 0; word < word_count; ++word) {
        uint64_t value_bits = 0;
        memcpy(&value_bits, bytes + word * sizeof(uint64_t), sizeof(value_bits));
        if (!value_bits || !ownership.retain_value) continue;
        ownership.retain_value(value_bits, nullptr);
        if (continuation->stackless_slot_field_root_counts[index] <
            continuation->stackless_slot_field_root_capacities[index]) {
            continuation->stackless_slot_field_root_values[index][
                continuation->stackless_slot_field_root_counts[index]++] = value_bits;
        }
    }
}

int64_t native_task_stackless_await_value_impl(VjFuture* future) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!future || !active || !continuation || !active->stackless) return 0;

    // A resume consumes the future retained at the original suspend point.
    if (continuation->resume_ready && continuation->await_future == future) {
        if (continuation->await_subscription) {
            (void)vj_future_unsubscribe(future, continuation->await_subscription);
            continuation->await_subscription = nullptr;
        }
        continuation->resume_ready = false;
        continuation->await_future = nullptr;
        uint64_t value = 0;
        void* error = nullptr;
        VjFutureWaitResult const result = vj_future_wait_for(future, 0, &value, &error);
        vj_future_release(future);
        if (result == VJ_FUTURE_WAIT_RESOLVED) return static_cast<int64_t>(value);
        uint64_t reason = 0;
        if (native_task_async_error_value_impl(error, &reason) && reason) {
            vj_native_throw(static_cast<int64_t>(reason));
        }
        return 0;
    }

    if (vj_future_is_complete(future)) {
        uint64_t value = 0;
        void* error = nullptr;
        VjFutureWaitResult const result = vj_future_wait_for(future, 0, &value, &error);
        bool const fulfilled = result == VJ_FUTURE_WAIT_RESOLVED;
        uint64_t reason = 0;
        if (!fulfilled && !native_task_async_error_value_impl(error, &reason)) return 0;

        // A settled await still resumes through a microtask. This is required
        // for both Promise semantics and the stackless continuation contract;
        // returning the value inline would reorder code after await ahead of
        // already queued timers and promise reactions.
        VjFuture* hop_future = nullptr;
        if (!native_request_await_microtask_hop(
                fulfilled, fulfilled ? value : reason, &hop_future) && !hop_future) {
            if (!fulfilled && reason) vj_native_throw(static_cast<int64_t>(reason));
            return fulfilled ? static_cast<int64_t>(value) : 0;
        }
        int64_t const pending = native_task_stackless_await_value_impl(hop_future);
        vj_future_release(hop_future);
        return pending;
    }

    continuation->await_future = future;
    if (!active->activation.key.owner) {
        active->activation.key.backend = VjAsyncActivationBackend::Native;
        active->activation.key.owner = active->callable;
    }
    ++active->activation.suspend_count;
    active->activation.suspended = true;
    vj_future_retain(future);
    continuation->resume_ready = false;
    continuation->stackless_resume_kind = 0;
    continuation->suspended = true;
    continuation->await_subscription =
        vj_future_subscribe(future, vj::runtime::native_task_await_resume_cb_impl, active);
    if (vj_future_is_complete(future)) {
        continuation->resume_ready = true;
        std::lock_guard<std::mutex> const guard(g_native_task_lock);
        native_task_enqueue_handle_locked(active);
    }
    return VJ_NATIVE_STACKLESS_PENDING;
}

int64_t native_task_stackless_resume_value_impl(void) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!active || !continuation || !active->stackless || !continuation->await_future ||
        !continuation->resume_ready) {
        return 0;
    }
    VjFuture* const future = continuation->await_future;
    if (continuation->await_subscription) {
        (void)vj_future_unsubscribe(future, continuation->await_subscription);
        continuation->await_subscription = nullptr;
    }
    continuation->resume_ready = false;
    continuation->stackless_resume_kind = 0;
    continuation->await_future = nullptr;
    continuation->suspended = false;
    ++active->activation.resume_count;
    active->activation.suspended = false;
    uint64_t value = 0;
    void* error = nullptr;
    VjFutureWaitResult const result = vj_future_wait_for(future, 0, &value, &error);
    if (result == VJ_FUTURE_WAIT_RESOLVED) {
        vj_future_release(future);
        return static_cast<int64_t>(value);
    }
    uint64_t reason = 0;
    bool const has_reason = native_task_async_error_value_impl(error, &reason);
    vj_future_release(future);
    if (has_reason && reason) {
        vj_native_throw(static_cast<int64_t>(reason));
    }
    return 0;
}

int64_t native_task_stackless_resume_error_impl(void) {
    VjNativeTaskRecord* const active = g_native_active_task;
    VjNativeContinuationFrame* const continuation = active ? active->continuation : nullptr;
    if (!active || !continuation || !active->stackless || !continuation->await_future ||
        !continuation->resume_ready) {
        return 0;
    }
    VjFuture* const future = continuation->await_future;
    if (continuation->await_subscription) {
        (void)vj_future_unsubscribe(future, continuation->await_subscription);
        continuation->await_subscription = nullptr;
    }
    continuation->resume_ready = false;
    continuation->stackless_resume_kind = 0;
    continuation->await_future = nullptr;
    continuation->suspended = false;
    ++active->activation.resume_count;
    ++active->activation.failed_resume_count;
    active->activation.suspended = false;
    uint64_t value = 0;
    void* error = nullptr;
    VjFutureWaitResult const result = vj_future_wait_for(future, 0, &value, &error);
    if (result == VJ_FUTURE_WAIT_REJECTED) {
        uint64_t reason = 0;
        bool const has_reason = native_task_async_error_value_impl(error, &reason);
        vj_future_release(future);
        if (has_reason && reason) {
            vj_native_throw(static_cast<int64_t>(reason));
        }
        return 0;
    }
    vj_future_release(future);
    return 0;
}

bool native_promise_active_fiber_impl(void) {
    return native_task_active_fiber_started_impl();
}

int64_t native_promise_await_future_impl(VjFuture* future) {
    return native_fiber_await_future_value(future);
}

bool native_promise_request_await_microtask_hop_impl(bool fulfilled, uint64_t bits,
                                                     VjFuture** out_future) {
    return native_request_await_microtask_hop(fulfilled, bits, out_future);
}

bool native_promise_async_error_value_impl(void* error, uint64_t* out_value_bits) {
    return native_task_async_error_value_impl(error, out_value_bits);
}

}  // namespace vj::runtime
