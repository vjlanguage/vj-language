#pragma once

#include <stddef.h>
#include <stdint.h>

struct VjFuture;

namespace vj::runtime {

using NativeTaskHandle = uint64_t;

NativeTaskHandle native_task_spawn_impl(void* callable);
bool native_task_mark_may_suspend_impl(NativeTaskHandle handle);
NativeTaskHandle native_task_spawn_opts_impl(void* callable, int64_t close_on_cancel,
                                             int64_t close_files_array);
NativeTaskHandle native_task_timer_impl(int64_t delay_ms);
NativeTaskHandle native_task_pool_result_impl(int64_t result);
/** Wrap a future whose completion is already owned by the libuv bridge. */
NativeTaskHandle native_task_wrap_future_impl(VjFuture* future);
NativeTaskHandle native_task_tcp_loopback_impl(void);
NativeTaskHandle native_task_udp_loopback_impl(void);
size_t native_task_pump_impl(size_t max_tasks);
bool native_task_is_owner_thread_impl(void);
bool native_task_is_task_impl(NativeTaskHandle handle);
bool native_task_close_impl(NativeTaskHandle handle);
int64_t native_task_state_impl(NativeTaskHandle handle);
bool native_task_is_ready_impl(NativeTaskHandle handle);
int64_t native_task_wait_for_impl(NativeTaskHandle handle, int64_t timeout_ms);
bool native_task_cancel_impl(NativeTaskHandle handle);
bool native_task_is_cancelled_impl(NativeTaskHandle handle);
bool native_next_tick_impl(void* callable);
bool native_queue_microtask_impl(void* callable);
bool native_set_timeout_impl(void* callable, int64_t delay_ms);
bool native_set_immediate_impl(void* callable);
int64_t native_event_loop_drain_once_impl(void);
int64_t native_event_loop_drain_until_idle_impl(void);
int64_t native_event_loop_next_tick_pending_impl(void);
int64_t native_event_loop_microtask_pending_impl(void);

}  // namespace vj::runtime
