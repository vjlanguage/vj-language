#pragma once

#include <stdarg.h>
#include <stdint.h>

#include "vj/runtime/vj_http_execution_frame.hpp"

struct VjNativeString;

// Optional VM-side owner for managed function values crossing from the
// native transport runtime. Native-only executables do not provide this
// symbol; the native runtime supplies a weak default implementation.
extern "C" int vj_vm_try_native_dispatch_function_value_impl(
    int64_t callable_bits, int64_t first_bits, int64_t second_bits);

// Native-code entry points for the request-selected handler feedback scope.
// These symbols are emitted for LLVM-compiled VJ code and must update the
// current VM just like the interpreter native builtins do.
extern "C" bool vj_request_handler_scope_begin(void);
extern "C" bool vj_request_handler_scope_end(void);
extern "C" void vj_vm_record_request_dispatch_value_impl(int64_t callable_bits);

// Versioned contract for the first native HTTP handler fast path. The
// generated function uses the platform C calling convention, while this
// descriptor makes the assumptions at that boundary explicit: two aggregate
// words in, no return value, and no variadic tail.
#define VJ_NATIVE_HANDLER_ABI_V1 1u
#define VJ_NATIVE_HANDLER_ABI_V1_ARGUMENT_COUNT 2u
#define VJ_NATIVE_HANDLER_ABI_V1_AGGREGATE_CATEGORY 4u
#define VJ_NATIVE_HANDLER_ABI_V1_VOID_CATEGORY 5u

namespace vj::runtime {

bool native_call_handler_impl(const VjNativeString* handler_name, int64_t arg_count,
                              va_list args_list);
bool native_call_fn_impl(int64_t callable_bits, int64_t arg_count, va_list args_list);
bool native_call_fn2_impl(int64_t callable_bits, int64_t first_bits, int64_t second_bits);
bool native_call_fn2_direct_impl(int64_t callable_bits, int64_t first_bits, int64_t second_bits);
// Invoke a native two-aggregate callable and preserve its returned VJ value.
// This is required for async wrappers: the wrapper result is the Promise that
// owns the later settlement continuation, not an ignorable side effect.
bool native_call_fn2_value_impl(int64_t callable_bits, int64_t first_bits,
                                int64_t second_bits, int64_t* out_result_bits);
// Validate an ordinary two-aggregate HTTP handler while the immutable native
// route plan is built.  The returned target is safe to invoke with the v1 ABI
// until the generated native module is unloaded.
void* native_http_handler_abi_v1_target_impl(int64_t callable_bits);
// Compare a current first-class function value with an ordinary target that
// was already authenticated by a compiler-owned native sidecar registration.
// This identity check intentionally does not rediscover a symbol signature;
// AOT-local functions may have no dynamic symbol name.
bool native_http_handler_abi_v1_target_identity_matches_impl(
    int64_t callable_bits, void* expected_target);
bool native_call_fn2_direct_target_impl(void* target, int64_t first_bits, int64_t second_bits);
// Invoke only a compiler-emitted HTTP frame handler.  The callable must have
// the exact ABI: (VjHttpRequestFrame*, VjHttpResponseSink*) -> void.
bool native_call_http_frame_handler_impl(
    int64_t callable_bits, vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response);
// Fast entry for a callable whose exact v2 frame/sink signature was validated
// while compiling the immutable native route plan.
bool native_call_http_frame_handler_fast_impl(
    int64_t callable_bits, vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response);
bool native_http_frame_handler_abi_v2_is_eligible(int64_t callable_bits);
// Validate and invoke a compiler-authenticated closure whose visible
// parameters are the HTTP Request/Response pair. The closure environment is
// retained by the route owner; this entry restores its captures and passes
// direct frame capabilities to the generated closure body.
bool native_http_frame_closure_abi_v2_is_eligible(int64_t callable_bits);
bool native_call_http_frame_closure_impl(
    int64_t callable_bits, vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response);
bool native_call_fn3_impl(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                          int64_t third_bits);
bool native_call_fn3_direct_impl(int64_t callable_bits, int64_t first_bits,
                                 int64_t second_bits, int64_t third_bits);
// Validate and invoke the stable three-aggregate middleware ABI. The target
// is resolved once while the immutable native route plan is built.
void* native_http_middleware_abi_v1_target_impl(int64_t callable_bits);
bool native_call_fn3_direct_target_impl(void* target, int64_t first_bits,
                                        int64_t second_bits, int64_t third_bits);
// Invoke a compiler-emitted frame middleware target with its decision return
// value protected by the native VJ exception boundary.
bool native_call_http_frame_middleware_direct_target_impl(
    void* target, vj::runtime::VjHttpRequestFrame* request,
    vj::runtime::VjHttpResponseSink* response, uint64_t* decision);
bool native_call_fn4_impl(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                          int64_t third_bits, int64_t fourth_bits);
int64_t native_call_value_impl(int64_t callable_bits, int64_t arg_count, va_list args_list);
bool native_handler_exists_impl(const VjNativeString* handler_name);
bool native_dispatch_error_has_impl(void);
VjNativeString* native_dispatch_error_kind_impl(void);
int64_t native_dispatch_error_code_impl(void);
VjNativeString* native_dispatch_error_code_name_impl(void);
VjNativeString* native_dispatch_error_message_impl(void);
VjNativeString* native_dispatch_error_file_impl(void);
int64_t native_dispatch_error_line_impl(void);
bool native_dispatch_error_clear_impl(void);
bool native_request_scope_begin_impl(void);
bool native_request_scope_end_impl(void);
bool native_middleware_continuation_begin_impl(void);
bool native_middleware_next_impl(void);
bool native_middleware_continuation_was_called_impl(void);
bool native_middleware_continuation_end_impl(void);
bool native_middleware_error_continuation_begin_impl(int64_t server_id, int64_t conn_id);
int64_t native_middleware_error_continuation_server_id_impl(void);
int64_t native_middleware_error_continuation_conn_id_impl(void);
bool native_middleware_error_continuation_end_impl(void);
int64_t native_native_callable_new_impl(void* function);

}  // namespace vj::runtime
