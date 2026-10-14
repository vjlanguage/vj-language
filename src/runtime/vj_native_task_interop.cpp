/** @file vj_native_task_interop.cpp */
#include "vj/runtime/vj_native_task_impl.hpp"
#include "vj/runtime/vj_native_task_runtime_impl.hpp"

extern "C" {
int64_t vj_native_task_stackless_mode(void) {
    return vj::runtime::native_task_stackless_mode_impl();
}

void* vj_native_task_stackless_slot(int64_t index) {
    if (index < 0) return nullptr;
    return vj::runtime::native_task_stackless_slot_impl(static_cast<size_t>(index));
}

void* vj_native_task_stackless_slot_sized(int64_t index, int64_t size_bytes) {
    if (index < 0 || size_bytes <= 0) return nullptr;
    return vj::runtime::native_task_stackless_slot_sized_impl(
        static_cast<size_t>(index), static_cast<size_t>(size_bytes));
}

void vj_native_task_stackless_set_state(int64_t state) {
    if (state < 0) return;
    vj::runtime::native_task_stackless_set_state_impl(static_cast<size_t>(state));
}

int64_t vj_native_task_stackless_resume_state(void) {
    return vj::runtime::native_task_stackless_resume_state_impl();
}

int64_t vj_native_task_stackless_resume_kind(void) {
    return vj::runtime::native_task_stackless_resume_kind_impl();
}

void vj_native_task_stackless_store(int64_t index, int64_t value_bits) {
    if (index < 0) return;
    vj::runtime::native_task_stackless_store_impl(static_cast<size_t>(index),
                                                   static_cast<uint64_t>(value_bits));
}

void vj_native_task_stackless_refresh_aggregate_roots(int64_t index) {
    if (index < 0) return;
    vj::runtime::native_task_stackless_refresh_aggregate_roots_impl(
        static_cast<size_t>(index));
}

int64_t vj_native_task_stackless_await(void* future) {
    return vj::runtime::native_task_stackless_await_value_impl(
        static_cast<VjFuture*>(future));
}

int64_t vj_native_task_stackless_resume_value(void) {
    return vj::runtime::native_task_stackless_resume_value_impl();
}

int64_t vj_native_task_stackless_resume_error(void) {
    return vj::runtime::native_task_stackless_resume_error_impl();
}

vj::runtime::NativeTaskHandle vj_native_task_spawn(void* callable) {
    return vj::runtime::native_task_spawn_impl(callable);
}
vj::runtime::NativeTaskHandle vj_native_task_spawn_opts(void* callable, int64_t close_on_cancel,
                                                        int64_t close_files_array) {
    return vj::runtime::native_task_spawn_opts_impl(callable, close_on_cancel, close_files_array);
}
vj::runtime::NativeTaskHandle vj_native_task_timer(int64_t delay_ms) {
    return vj::runtime::native_task_timer_impl(delay_ms);
}
vj::runtime::NativeTaskHandle vj_native_task_pool_result(int64_t result) {
    return vj::runtime::native_task_pool_result_impl(result);
}
vj::runtime::NativeTaskHandle vj_native_task_tcp_loopback(void) {
    return vj::runtime::native_task_tcp_loopback_impl();
}
vj::runtime::NativeTaskHandle vj_native_task_udp_loopback(void) {
    return vj::runtime::native_task_udp_loopback_impl();
}
size_t vj_native_task_pump(size_t max_tasks) {
    return vj::runtime::native_task_pump_impl(max_tasks);
}
bool vj_native_task_is_owner_thread(void) {
    return vj::runtime::native_task_is_owner_thread_impl();
}
bool vj_native_task_is_task(vj::runtime::NativeTaskHandle handle) {
    return vj::runtime::native_task_is_task_impl(handle);
}
bool vj_native_task_close(vj::runtime::NativeTaskHandle handle) {
    return vj::runtime::native_task_close_impl(handle);
}
int64_t vj_native_task_state(vj::runtime::NativeTaskHandle handle) {
    return vj::runtime::native_task_state_impl(handle);
}
bool vj_native_task_is_ready(vj::runtime::NativeTaskHandle handle) {
    return vj::runtime::native_task_is_ready_impl(handle);
}
int64_t vj_native_task_wait_for(vj::runtime::NativeTaskHandle handle, int64_t timeout_ms) {
    return vj::runtime::native_task_wait_for_impl(handle, timeout_ms);
}
bool vj_native_task_cancel(vj::runtime::NativeTaskHandle handle) {
    return vj::runtime::native_task_cancel_impl(handle);
}
bool vj_native_task_is_cancelled(vj::runtime::NativeTaskHandle handle) {
    return vj::runtime::native_task_is_cancelled_impl(handle);
}
uint64_t vj_native_task_create_cancellation_token(void) {
    return vj::runtime::native_task_create_cancellation_token_impl();
}
uint64_t vj_native_task_create_cancellation_token_after(int64_t delay_ms) {
    return vj::runtime::native_task_create_cancellation_token_after_impl(delay_ms);
}
bool vj_native_task_is_cancellation_token(uint64_t handle) {
    return vj::runtime::native_task_is_cancellation_token_impl(handle);
}
bool vj_native_task_cancel_token(uint64_t handle) {
    return vj::runtime::native_task_cancel_cancellation_token_impl(handle);
}
bool vj_native_task_is_token_cancelled(uint64_t handle) {
    return vj::runtime::native_task_is_cancellation_token_cancelled_impl(handle);
}
bool vj_native_task_close_cancellation_token(uint64_t handle) {
    return vj::runtime::native_task_close_cancellation_token_impl(handle);
}
bool vj_native_next_tick(void* callable) {
    return vj::runtime::native_next_tick_impl(callable);
}
bool vj_native_queue_microtask(void* callable) {
    return vj::runtime::native_queue_microtask_impl(callable);
}
bool vj_native_set_timeout(void* callable, int64_t delay_ms) {
    return vj::runtime::native_set_timeout_impl(callable, delay_ms);
}
bool vj_native_set_immediate(void* callable) {
    return vj::runtime::native_set_immediate_impl(callable);
}
int64_t vj_native_event_loop_drain_once(void) {
    return vj::runtime::native_event_loop_drain_once_impl();
}
int64_t vj_native_event_loop_drain_until_idle(void) {
    return vj::runtime::native_event_loop_drain_until_idle_impl();
}
int64_t vj_native_event_loop_next_tick_pending(void) {
    return vj::runtime::native_event_loop_next_tick_pending_impl();
}
int64_t vj_native_event_loop_microtask_pending(void) {
    return vj::runtime::native_event_loop_microtask_pending_impl();
}
}
