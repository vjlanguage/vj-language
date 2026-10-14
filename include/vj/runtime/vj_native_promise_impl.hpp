#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

class AsyncBodyCallable final {
public:
    explicit constexpr AsyncBodyCallable(void* pointer) noexcept : pointer_(pointer) {}

    [[nodiscard]] constexpr void* get() const noexcept { return pointer_; }
    [[nodiscard]] constexpr bool valid() const noexcept { return pointer_ != nullptr; }

private:
    void* pointer_ = nullptr;
};

void native_host_finish_main_turn_impl(void);
bool native_process_on_unhandled_rejection_impl(int64_t handler_bits);
int64_t native_promise_new_impl(void);
bool native_promise_resolve_impl(int64_t handle, int64_t value_bits);
bool native_promise_reject_impl(int64_t handle, int64_t reason_bits);
int64_t native_promise_then_impl(int64_t handle, int64_t on_fulfilled_bits,
                                 int64_t on_rejected_bits);
int64_t native_promise_finally_impl(int64_t handle, int64_t on_finally_bits);
VjNativeString* native_promise_state_impl(int64_t handle);
int64_t native_promise_result_impl(int64_t handle);
bool native_promise_is_promise_impl(int64_t handle);
int64_t native_promise_wait_settled_impl(int64_t handle);
int64_t native_promise_from_async_body_impl(AsyncBodyCallable callable);
int64_t native_promise_from_async_tail_call_impl(AsyncBodyCallable callable);
int64_t native_promise_await_call_impl(AsyncBodyCallable callable);
int64_t native_promise_await_value_impl(int64_t value_bits);
int64_t native_promise_stackless_await_value_impl(int64_t value_bits);
int64_t native_promise_stackless_await_call_impl(int64_t callable_bits);
int64_t native_promise_stackless_resume_value_impl(void);

}  // namespace vj::runtime
