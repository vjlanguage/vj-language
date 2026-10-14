/** @file vj_native_dispatch_interop.cpp */
#include "vj/runtime/vj_native_dispatch_impl.hpp"
#include "vj/vm.hpp"

// Native-only artifacts do not link the VM implementation. Provide a weak
// default at the archive boundary so Mach-O linkers can resolve the symbol;
// VM-linked artifacts override it with the strong request-scope transition.
extern "C" __attribute__((weak)) void vj_vm_begin_request_handler_scope(VjVM*) {}
extern "C" __attribute__((weak)) void vj_vm_end_request_handler_scope(VjVM*) {}

extern "C" {
bool vj_call_handler(const VjNativeString* handler_name, int64_t arg_count, ...) {
    va_list args;
    va_start(args, arg_count);
    bool const result = vj::runtime::native_call_handler_impl(handler_name, arg_count, args);
    va_end(args);
    return result;
}
bool vj_call_fn(int64_t callable_bits, int64_t arg_count, ...) {
    va_list args;
    va_start(args, arg_count);
    bool const result = vj::runtime::native_call_fn_impl(callable_bits, arg_count, args);
    va_end(args);
    return result;
}
bool vj_call_fn2(int64_t callable_bits, int64_t first_bits, int64_t second_bits) {
    return vj::runtime::native_call_fn2_impl(callable_bits, first_bits, second_bits);
}
bool vj_call_fn2_direct(int64_t callable_bits, int64_t first_bits, int64_t second_bits) {
    return vj::runtime::native_call_fn2_direct_impl(callable_bits, first_bits, second_bits);
}

bool vj_call_fn3(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                 int64_t third_bits) {
    return vj::runtime::native_call_fn3_impl(callable_bits, first_bits, second_bits, third_bits);
}
bool vj_call_fn3_direct(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                        int64_t third_bits) {
    return vj::runtime::native_call_fn3_direct_impl(
        callable_bits, first_bits, second_bits, third_bits);
}
bool vj_call_fn4(int64_t callable_bits, int64_t first_bits, int64_t second_bits,
                 int64_t third_bits, int64_t fourth_bits) {
    return vj::runtime::native_call_fn4_impl(callable_bits, first_bits, second_bits, third_bits,
                                             fourth_bits);
}
int64_t vj_call_value(int64_t callable_bits, int64_t arg_count, ...) {
    va_list args;
    va_start(args, arg_count);
    int64_t const result = vj::runtime::native_call_value_impl(callable_bits, arg_count, args);
    va_end(args);
    return result;
}
bool vj_handler_exists(const VjNativeString* handler_name) {
    return vj::runtime::native_handler_exists_impl(handler_name);
}
bool vj_dispatch_error_has(void) {
    return vj::runtime::native_dispatch_error_has_impl();
}
VjNativeString* vj_dispatch_error_kind(void) {
    return vj::runtime::native_dispatch_error_kind_impl();
}
int64_t vj_dispatch_error_code(void) {
    return vj::runtime::native_dispatch_error_code_impl();
}
VjNativeString* vj_dispatch_error_code_name(void) {
    return vj::runtime::native_dispatch_error_code_name_impl();
}
VjNativeString* vj_dispatch_error_message(void) {
    return vj::runtime::native_dispatch_error_message_impl();
}
VjNativeString* vj_dispatch_error_file(void) {
    return vj::runtime::native_dispatch_error_file_impl();
}
int64_t vj_dispatch_error_line(void) {
    return vj::runtime::native_dispatch_error_line_impl();
}
bool vj_dispatch_error_clear(void) {
    return vj::runtime::native_dispatch_error_clear_impl();
}
bool vj_request_scope_begin(void) {
    return vj::runtime::native_request_scope_begin_impl();
}
bool vj_request_scope_end(void) {
    return vj::runtime::native_request_scope_end_impl();
}
bool vj_request_handler_scope_begin(void) {
    VjVM* const vm = vj_vm_current();
    if (vm && vj_vm_begin_request_handler_scope) {
        vj_vm_begin_request_handler_scope(vm);
    }
    return true;
}
bool vj_request_handler_scope_end(void) {
    VjVM* const vm = vj_vm_current();
    if (vm && vj_vm_end_request_handler_scope) {
        vj_vm_end_request_handler_scope(vm);
    }
    return true;
}
bool vj_middleware_continuation_begin(void) {
    return vj::runtime::native_middleware_continuation_begin_impl();
}
bool vj_middleware_next(void) {
    return vj::runtime::native_middleware_next_impl();
}
bool vj_middleware_continuation_was_called(void) {
    return vj::runtime::native_middleware_continuation_was_called_impl();
}
bool vj_middleware_continuation_end(void) {
    return vj::runtime::native_middleware_continuation_end_impl();
}
bool vj_middleware_error_continuation_begin(int64_t server_id, int64_t conn_id) {
    return vj::runtime::native_middleware_error_continuation_begin_impl(server_id, conn_id);
}
int64_t vj_middleware_error_continuation_server_id(void) {
    return vj::runtime::native_middleware_error_continuation_server_id_impl();
}
int64_t vj_middleware_error_continuation_conn_id(void) {
    return vj::runtime::native_middleware_error_continuation_conn_id_impl();
}
bool vj_middleware_error_continuation_end(void) {
    return vj::runtime::native_middleware_error_continuation_end_impl();
}
}
