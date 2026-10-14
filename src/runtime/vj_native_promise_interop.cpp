/** @file vj_native_promise_interop.cpp */
#include "vj/runtime/vj_native_promise_impl.hpp"
#include "runtime/vj_native_runtime.hpp"

extern "C" {
void vj_native_host_finish_main_turn(void) {
    vj::runtime::native_host_finish_main_turn_impl();
}

bool vj_native_process_on_unhandled_rejection(int64_t handler_bits) {
    return vj::runtime::native_process_on_unhandled_rejection_impl(handler_bits);
}

int64_t vj_native_promise_new(void) {
    return vj::runtime::native_promise_new_impl();
}

bool vj_native_promise_resolve(int64_t handle, int64_t value_bits) {
    return vj::runtime::native_promise_resolve_impl(handle, value_bits);
}

bool vj_native_promise_reject(int64_t handle, int64_t reason_bits) {
    return vj::runtime::native_promise_reject_impl(handle, reason_bits);
}

int64_t vj_native_promise_then(int64_t handle, int64_t on_fulfilled_bits,
                               int64_t on_rejected_bits) {
    return vj::runtime::native_promise_then_impl(handle, on_fulfilled_bits, on_rejected_bits);
}

int64_t vj_native_promise_finally(int64_t handle, int64_t on_finally_bits) {
    return vj::runtime::native_promise_finally_impl(handle, on_finally_bits);
}

VjNativeString* vj_native_promise_state(int64_t handle) {
    return vj::runtime::native_promise_state_impl(handle);
}

int64_t vj_native_promise_result(int64_t handle) {
    return vj::runtime::native_promise_result_impl(handle);
}

bool vj_native_promise_is_promise(int64_t handle) {
    return vj::runtime::native_promise_is_promise_impl(handle);
}

int64_t vj_native_promise_wait_settled(int64_t handle) {
    return vj::runtime::native_promise_wait_settled_impl(handle);
}

int64_t vj_native_promise_from_async_body(void* callable) {
    return vj::runtime::native_promise_from_async_body_impl(
        vj::runtime::AsyncBodyCallable{callable});
}

int64_t vj_native_promise_from_async_tail_call(void* callable) {
    return vj::runtime::native_promise_from_async_tail_call_impl(
        vj::runtime::AsyncBodyCallable{callable});
}

int64_t vj_native_promise_await_call(void* callable) {
    return vj::runtime::native_promise_await_call_impl(
        vj::runtime::AsyncBodyCallable{callable});
}

int64_t vj_native_promise_await_value(int64_t value_bits) {
    return vj::runtime::native_promise_await_value_impl(value_bits);
}

int64_t vj_native_promise_stackless_await_value(int64_t value_bits) {
    return vj::runtime::native_promise_stackless_await_value_impl(value_bits);
}

int64_t vj_native_promise_stackless_resume_value(void) {
    return vj::runtime::native_promise_stackless_resume_value_impl();
}

int64_t vj_native_promise_stackless_await_call(int64_t callable_bits) {
    return vj::runtime::native_promise_stackless_await_call_impl(callable_bits);
}
}
