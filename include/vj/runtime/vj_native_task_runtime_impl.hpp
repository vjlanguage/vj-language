#pragma once

#include <deque>
#include <mutex>
#include <setjmp.h>
#include <thread>
#include <unordered_map>
#include <vector>

#include "vj/async.hpp"
#include "vj/runtime/vj_async_activation.hpp"

struct VjNativeJumpFrame;
struct VjVM;

// Heap-owned logical state for a suspended native activation. The machine
// stack below is an execution cache; it is not the authority for async state.
struct VjNativeContinuationFrame {
    VjVM* owner_vm;
    // A compiler-authenticated tail await replaces the active async frame
    // with a child frame, but the parent frame remains owned until the task
    // settles. This mirrors V8's separate JSAsyncFunctionObject/register
    // state instead of aliasing two resume programs to one frame.
    VjNativeContinuationFrame* tail_parent;
    bool suspended;
    VjFuture* await_future;
    VjFutureSubscription await_subscription;
    VjNativeJumpFrame* saved_jump_frame;
    int64_t result;
    uint64_t exception_bits;
    bool has_exception;
    bool resume_ready;
    // Compiler-owned resume program counter. Zero is the initial entry;
    // positive values identify the await continuation to enter.
    size_t stackless_resume_state;
    // Explicit Promise reaction mode. Zero means no completion mode has been
    // published yet; one is fulfilled and two is rejected.
    uint8_t stackless_resume_kind;
    // Each compiler alloca owns a typed byte region. The old i64 array made
    // an aggregate alloca alias one word and allowed IR_STORE to overwrite
    // the next continuation slot.
    void** stackless_slots;
    size_t* stackless_slot_sizes;
    uint64_t* stackless_slot_root_values;
    uint64_t** stackless_slot_field_root_values;
    size_t* stackless_slot_field_root_counts;
    size_t* stackless_slot_field_root_capacities;
    size_t stackless_slot_count;
    size_t stackless_slot_capacity;
};

inline constexpr int64_t VJ_NATIVE_STACKLESS_PENDING = INT64_MIN;
inline constexpr int64_t VJ_NATIVE_STACKLESS_RESUME_FULFILLED = 1;
inline constexpr int64_t VJ_NATIVE_STACKLESS_RESUME_REJECTED = 2;

struct VjNativeTaskFiber {
    void* stack_base;
    size_t stack_alloc;
    void* stack_usable;
    size_t stack_size;
    jmp_buf host;
    jmp_buf park;
    bool started;
};

struct VjVM;
namespace vj::runtime { class VjHttpResponseSink; }

struct VjNativeTaskRecord {
    uint64_t handle;
    // Task ownership follows the VM that admitted the task. The legacy owner
    // thread remains only as a compatibility fallback for host-only calls.
    VjVM* owner_vm;
    VjPromise* promise;
    VjAsyncActivation activation;
    VjFuture* future;
    void* callable;
    bool close_on_cancel;
    bool close_applied;
    // Cancelling the public future must also terminate the logical
    // activation, so a late await callback cannot re-enqueue it.
    bool cancelled;
    // Compiler-owned effect classification. A false value means this task
    // cannot park and may execute directly on the owner stack.
    bool may_suspend;
    // Compiler-owned capability: this callable has a native start/resume
    // state machine and must never allocate a guarded fiber.
    bool stackless;
    // Intrusive logical state for the owner ready queue. This keeps duplicate
    // suppression O(1); the queue itself stores handles so a linear scan would
    // turn completion storms into quadratic scheduler work.
    bool queued;
    // Async-body bridge tasks may be closed by the owner immediately after
    // the settle routine returns. Ordinary public tasks retain the deferred
    // cleanup boundary because their completion callback may still be inside
    // a fiber-owned activation.
    bool close_after_settle;
    std::vector<int64_t>* close_file_handles;
    // The task owns the logical continuation independently of its execution
    // cache. This allows the native stack mechanism to be replaced without
    // changing async state ownership.
    VjNativeContinuationFrame* continuation;
    VjNativeTaskFiber* fiber;
    // Native lexical cells belong to the logical activation, not to the
    // owner thread. Suspended fibers must restore their own cell chain before
    // resuming; otherwise interleaved tasks can release one another's cells.
    void* closure_cells;
    void* closure_cell_scope_mark;
    // The HTTP response owner is inherited by an async body task. It is
    // installed only while the owner drives this task and never makes the
    // task worker thread touch HTTP transport state.
    vj::runtime::VjHttpResponseSink* response_sink;
};

struct VjNativeCancellationTokenRecord {
    uint64_t handle;
    VjVM* owner_vm;
    VjFuture* future;
    VjCancellationTokenTimerContext* timer_context;
};

extern std::mutex g_native_task_lock;
extern std::unordered_map<uint64_t, VjNativeTaskRecord*> g_native_tasks;
extern std::deque<VjNativeTaskRecord*> g_native_task_queue;
extern uint64_t g_native_next_task_handle;
extern bool g_native_task_owner_initialized;
extern std::thread::id g_native_task_owner_thread;
extern std::unordered_map<uint64_t, VjNativeCancellationTokenRecord*>
    g_native_cancellation_tokens;
extern uint64_t g_native_next_cancellation_token_handle;
extern thread_local VjNativeTaskRecord* g_native_active_task;
extern thread_local VjNativeJumpFrame* g_native_jump_frame;

namespace vj::runtime {

void native_task_runtime_cleanup_impl(void);
size_t native_task_pump_ready_impl(size_t max_tasks);
bool native_task_start_owner_impl(uint64_t handle);
// The native async-body creator owns a just-spawned task before its Promise
// becomes observable. Use its direct activation record during that window;
// public handle APIs continue to use the locked registry path.
VjFuture* native_task_last_spawned_future_impl(uint64_t handle);
bool native_task_start_last_spawned_owner_impl(uint64_t handle);
bool native_task_request_close_after_settle_impl(uint64_t handle);
bool native_task_close_after_settle_requested_impl(uint64_t handle);
VjFuture* native_task_future_impl(uint64_t handle);
bool native_task_active_fiber_started_impl(void);
bool native_task_callable_is_stackless_impl(void* callable);
bool native_task_stackless_active_impl(void);
bool native_task_stackless_suspended_impl(void);
bool native_task_stackless_tail_fusion_allowed_impl(void* callable);
bool native_task_fuse_stackless_tail_impl(void* callable);
bool native_task_is_owner_thread_locked_impl(void);
size_t native_task_live_handles_impl(void);
int64_t native_task_await_future_value_impl(VjFuture* future);
int64_t native_task_stackless_mode_impl(void);
void native_task_stackless_set_state_impl(size_t state);
int64_t native_task_stackless_resume_state_impl(void);
int64_t native_task_stackless_resume_kind_impl(void);
void* native_task_stackless_slot_impl(size_t index);
void* native_task_stackless_slot_sized_impl(size_t index, size_t size_bytes);
void native_task_stackless_store_impl(size_t index, uint64_t value_bits);
void native_task_stackless_refresh_aggregate_roots_impl(size_t index);
int64_t native_task_stackless_await_value_impl(VjFuture* future);
int64_t native_task_stackless_resume_value_impl(void);
int64_t native_task_stackless_resume_error_impl(void);
void native_task_fiber_destroy_impl(VjNativeTaskFiber* fiber);
void native_task_await_resume_cb_impl(void* value, void* error, void* user_data);
bool native_task_callable_bits_acceptable_impl(int64_t bits);
void* native_task_callable_bits_to_target_impl(int64_t bits);
bool native_task_bind_response_sink_impl(uint64_t handle, VjHttpResponseSink* sink);
int64_t native_task_box_int_impl(int64_t value);
int64_t native_task_box_interface_dispatch_result_impl(void* callable, int64_t result);
bool native_task_async_error_value_impl(void* error, uint64_t* out_value_bits);
uint64_t native_task_create_cancellation_token_impl(void);
uint64_t native_task_create_cancellation_token_after_impl(int64_t delay_ms);
bool native_task_is_cancellation_token_impl(uint64_t handle);
bool native_task_cancel_cancellation_token_impl(uint64_t handle);
bool native_task_is_cancellation_token_cancelled_impl(uint64_t handle);
bool native_task_close_cancellation_token_impl(uint64_t handle);
VjFuture* native_task_cancellation_token_future_impl(uint64_t handle);

}  // namespace vj::runtime
