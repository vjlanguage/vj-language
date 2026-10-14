/**
 * @file task_libuv.h
 * @brief Shared libuv timer, threadpool, and TCP/UDP loopback bridge for std.task.
 *
 * Source: third_party/vendor/libuv (git submodule). Never Homebrew/system uv.
 */

#ifndef VJ_TASK_LIBUV_H
#define VJ_TASK_LIBUV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct VjPromise;
struct VjFuture;
struct VjVM;
struct uv_loop_s;
struct uv_handle_s;
struct uv_req_s;

bool vj_task_uv_available(void);

/**
 * Submit blocking native work to libuv's worker pool.
 *
 * `work` runs without a VM on a libuv worker. `after` runs on the owner loop
 * after the worker has finished and may publish an owner-owned result through
 * `out_value_bits`. The bridge owns `user_data` after a successful submission
 * and calls `destroy` exactly once after owner publication or cancellation.
 */
using VjTaskUvWorkFn = void (*)(void* user_data);
using VjTaskUvWorkAfterFn = bool (*)(void* user_data, int status,
                                     uint64_t* out_value_bits);
using VjTaskUvWorkDestroyFn = void (*)(void* user_data);
bool vj_task_uv_start_work(VjPromise* promise, VjTaskUvWorkFn work,
                           VjTaskUvWorkAfterFn after,
                           VjTaskUvWorkDestroyFn destroy, void* user_data);
bool vj_task_uv_start_db_work(VjPromise* promise, VjTaskUvWorkFn work,
                              VjTaskUvWorkAfterFn after,
                              VjTaskUvWorkDestroyFn destroy, void* user_data);

/**
 * Submit native work with an owner-loop deadline in milliseconds.
 *
 * A positive deadline cancels the Future on the owner loop when the deadline
 * expires, even if the worker is still running. The worker itself must remain
 * cancellation-safe: libuv cannot forcibly stop arbitrary native code. The
 * bridge waits for the worker callback to return before releasing its bounded
 * admission slot, skips owner publication after cancellation, and calls
 * `destroy` exactly once. Zero disables the deadline; negative values reject
 * submission.
 */
bool vj_task_uv_start_work_with_deadline(
    VjPromise* promise, VjTaskUvWorkFn work, VjTaskUvWorkAfterFn after,
    VjTaskUvWorkDestroyFn destroy, void* user_data, int64_t timeout_ms);

/**
 * Hard process-wide admission limit for libuv worker-pool work.
 *
 * libuv owns one worker queue per process, so this limit is intentionally
 * process-wide rather than per VM realm. `VjTaskUvLedgerStats` exposes the
 * current pending count and saturation rejection counter.
 */
inline constexpr size_t VJ_TASK_UV_WORK_QUEUE_CAPACITY = 64;

bool vj_task_uv_start_timer(int64_t delay_ms, VjPromise* promise, uint64_t value_bits);
bool vj_task_uv_start_pool_result(VjPromise* promise, uint64_t value_bits);

/** Loopback TCP connect probe; resolves with `value_bits` on success. */
bool vj_task_uv_start_tcp_loopback(VjPromise* promise, uint64_t value_bits);

/** Loopback UDP send/recv probe; resolves with `value_bits` on success. */
bool vj_task_uv_start_udp_loopback(VjPromise* promise, uint64_t value_bits);

bool vj_task_uv_cancel_for_future(VjFuture* future);
void vj_task_uv_detach_future(VjFuture* future);
/** Stop admitting new work to one VM/host realm before teardown begins. */
bool vj_task_uv_begin_shutdown_vm(VjVM* vm);
/** Cancel and detach only libuv operations owned by one VM realm. */
void vj_task_uv_cleanup_vm(VjVM* vm);
void vj_task_uv_cleanup(void);
/** Non-blocking libuv turn (`UV_RUN_NOWAIT`). Always returns 0 (side effect). */
size_t vj_task_uv_pump(void);

/** True when the current VM or host libuv realm has active handles/requests. */
bool vj_task_uv_loop_alive(void);
bool vj_task_uv_has_pending_work(void);
bool vj_task_uv_has_pending_language_work(void);

/**
 * Schedule a host callback on the timers phase (Node setTimeout).
 * Invokes `fn(user_data)` from the libuv timer callback.
 */
using VjTaskUvCallbackFn = void (*)(void* user_data);
bool vj_task_uv_schedule_timeout(int64_t delay_ms, VjTaskUvCallbackFn fn, void* user_data);
using VjTaskUvTimeoutHandle = uint64_t;
inline constexpr VjTaskUvTimeoutHandle VJ_TASK_UV_TIMEOUT_INVALID = 0;
bool vj_task_uv_schedule_timeout_handle(
    int64_t delay_ms, VjTaskUvCallbackFn fn, void* user_data,
    VjTaskUvTimeoutHandle* output);
bool vj_task_uv_cancel_timeout_handle(VjTaskUvTimeoutHandle handle);

/**
 * Schedule a host callback on the check phase (Node setImmediate).
 * Invokes `fn(user_data)` from the libuv check callback (once).
 */
bool vj_task_uv_schedule_immediate(VjTaskUvCallbackFn fn, void* user_data);

/**
 * Run one libuv iteration that may block until the next event
 * (`UV_RUN_ONCE`). Returns true if the loop still has active work.
 */
bool vj_task_uv_run_once(void);

/**
 * Run one owner-loop iteration, bounded by `timeout_ms` even when no I/O is
 * ready. Returns false for invalid input, a missing/closing realm, or
 * non-owner access.
 */
bool vj_task_uv_run_once_for(int64_t timeout_ms);

/** Wake a blocked owner loop after cross-thread work is queued. */
bool vj_task_uv_wakeup(void);
/** Wake the owner loop belonging to a VM from a foreign completion thread. */
bool vj_task_uv_wakeup_for_vm(VjVM* vm);

/**
 * Internal realm-extension ownership seam for libuv-backed subsystems.
 * Resources are unique per realm and receive one owner-thread shutdown call.
 */
using VjTaskUvRealmResourceShutdownFn = void (*)(void* resource);
bool vj_task_uv_register_realm_resource(
    void* resource, VjTaskUvRealmResourceShutdownFn shutdown_fn);
bool vj_task_uv_unregister_realm_resource(void* resource);
bool vj_task_uv_has_open_owner_realm(void);

using VjTaskUvRealmHandleCloseFn = void (*)(uv_handle_s* handle);
struct VjTaskUvRealmAccess {
    uv_loop_s* loop;
    void* token;
    bool (*register_handle)(void* token, uv_handle_s* handle);
    bool (*close_handle)(void* token, uv_handle_s* handle,
                         VjTaskUvRealmHandleCloseFn close_fn);
    bool (*register_request)(void* token, uv_req_s* request);
};
using VjTaskUvRealmVisitFn = bool (*)(const VjTaskUvRealmAccess* access,
                                      void* user_data);
/** Visit the shared loop under its owner lock; Open visits initialize it. */
bool vj_task_uv_with_open_owner_realm(VjTaskUvRealmVisitFn visit, void* user_data);
/** Closing-only visit used by registered resource shutdown callbacks. */
bool vj_task_uv_with_closing_owner_realm(VjTaskUvRealmVisitFn visit, void* user_data);
/** Owner callback visit valid while the existing loop is Open or Closing. */
bool vj_task_uv_with_owner_callback_realm(VjTaskUvRealmVisitFn visit, void* user_data);
/** Retire one close callback from the shared realm handle ledger. */
bool vj_task_uv_complete_realm_handle_close(uv_handle_s* handle);
/** Retire one asynchronous transport callback from the shared request ledger. */
bool vj_task_uv_complete_realm_request(uv_req_s* request);

/** Internal deterministic lifecycle probe; invoked while wakeup owns a realm lease. */
using VjTaskUvWakeupLeaseHook = void (*)(void* user_data);
void vj_task_uv_set_wakeup_lease_hook(VjTaskUvWakeupLeaseHook hook, void* user_data);

/** Number of live VM/host libuv realms; intended for lifecycle diagnostics. */
size_t vj_task_uv_realm_count(void);

struct VjTaskUvLedgerStats {
    size_t handles_registered;
    size_t handles_closed;
    size_t requests_registered;
    size_t requests_completed;
    size_t duplicate_close_requests;
    size_t work_pending;
    size_t work_capacity;
    size_t work_submitted;
    size_t work_completed;
    size_t work_rejected_saturated;
    size_t work_deadline_expired;
};

enum VjTaskUvFailurePoint {
    VJ_TASK_UV_FAILURE_NONE = 0,
    VJ_TASK_UV_FAILURE_TCP_CLIENT_INIT,
    VJ_TASK_UV_FAILURE_UDP_CLIENT_INIT,
    VJ_TASK_UV_FAILURE_IMMEDIATE_IDLE_INIT,
};

/** Process-lifetime lifecycle totals; no vendor handle escapes this diagnostic. */
bool vj_task_uv_ledger_stats(VjTaskUvLedgerStats* out_stats);
/** Inject one internal lifecycle failure into the next matching operation. */
void vj_task_uv_fail_next(VjTaskUvFailurePoint point);

#endif /* VJ_TASK_LIBUV_H */
