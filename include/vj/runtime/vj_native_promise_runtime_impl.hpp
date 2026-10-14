#pragma once

#include <stdint.h>

struct VjFuture;

namespace vj::runtime {

void native_promise_ensure_host_impl(void);
int64_t native_promise_handle_from_bits_impl(int64_t bits);
uint64_t native_promise_callback_bits_impl(int64_t callable_bits);
VjFuture* native_promise_task_future_impl(uint64_t handle);
bool native_promise_active_fiber_impl(void);
bool native_task_callable_is_stackless_impl(void* callable);
bool native_task_stackless_active_impl(void);
bool native_task_stackless_suspended_impl(void);
bool native_task_stackless_tail_fusion_allowed_impl(void* callable);
bool native_task_fuse_stackless_tail_impl(void* callable);
int64_t native_promise_await_future_impl(VjFuture* future);
int64_t native_promise_from_task_handle_impl(uint64_t handle);
bool native_promise_request_await_microtask_hop_impl(bool fulfilled, uint64_t bits,
                                                     VjFuture** out_future);
bool native_promise_async_error_value_impl(void* error, uint64_t* out_value_bits);
uint64_t native_promise_reject_reason_bits_impl(uint64_t error_bits);

}  // namespace vj::runtime
