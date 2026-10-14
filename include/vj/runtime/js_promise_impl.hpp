#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "vj/js_promise.hpp"
#include "vj/value.hpp"

struct VjVM;
struct VjFuture;

namespace vj::runtime {

using JsPromiseRootCallback = void(uint64_t bits, void* ctx);

struct JsPromiseDiagnosticSnapshot {
    size_t records = 0;
    size_t pending_records = 0;
    size_t fulfilled_records = 0;
    size_t rejected_records = 0;
    size_t total_refs = 0;
    size_t records_with_one_ref = 0;
    size_t records_with_two_refs = 0;
    size_t records_with_many_refs = 0;
    size_t ownerless_records = 0;
    size_t reaction_count = 0;
    size_t settle_subscriber_count = 0;
    size_t native_future_count = 0;
    size_t owned_result_count = 0;
    size_t pending_reaction_jobs = 0;
};

void js_promise_set_call_host_impl(VjJsPromiseCallFn fn, void* ctx);
VjJsPromiseHandle js_promise_create_impl(void);
VjJsPromiseObject* js_promise_wrap_handle_impl(int64_t handle);
uint64_t js_promise_box_handle_impl(VjJsPromiseHandle handle);
VjJsPromiseHandle js_promise_unbox_value_bits_impl(uint64_t value_bits);
bool js_promise_resolve_impl(VjJsPromiseHandle handle, uint64_t value_bits);
bool js_promise_reject_impl(VjJsPromiseHandle handle, uint64_t reason_bits);
VjJsPromiseHandle js_promise_then_impl(VjJsPromiseHandle parent, uint64_t on_fulfilled_bits,
                                       uint64_t on_rejected_bits);
VjJsPromiseHandle js_promise_finally_impl(VjJsPromiseHandle parent, uint64_t on_finally_bits);
VjJsPromiseState js_promise_state_impl(VjJsPromiseHandle handle);
uint64_t js_promise_result_bits_impl(VjJsPromiseHandle handle);
bool js_promise_is_handle_impl(VjJsPromiseHandle handle);
bool js_promise_subscribe_settle_impl(VjJsPromiseHandle handle, VjJsPromiseSettleFn fn,
                                      void* user_data);
void js_promise_mark_handled_impl(VjJsPromiseHandle handle);
void js_promise_set_unhandled_rejection_handler_impl(uint64_t callable_bits);
bool js_promise_flush_unhandled_rejections_impl(void);
void js_promise_retain_impl(VjJsPromiseHandle handle, const char* owner);
void js_promise_release_impl(VjJsPromiseHandle handle, const char* owner);
void js_promise_for_each_root_impl(JsPromiseRootCallback* fn, void* ctx);
void js_promise_for_each_root_for_vm_impl(VjVM* owner_vm,
                                          JsPromiseRootCallback* fn, void* ctx);
void js_promise_diagnostics_for_vm_impl(
    VjVM* owner_vm, JsPromiseDiagnosticSnapshot* out);
void js_promise_reset_for_tests_impl(void);

// Native async-function activations keep their resumable Future on the
// language Promise record itself. This is an internal owner association, not
// a public Promise property or a replacement for Promise reactions.
bool js_promise_bind_native_future_impl(VjJsPromiseHandle handle, VjFuture* future);
VjFuture* js_promise_lookup_native_future_impl(VjJsPromiseHandle handle);
void js_promise_unbind_native_future_impl(VjJsPromiseHandle handle);

}  // namespace vj::runtime
