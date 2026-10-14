/** @file vj_native_exception_interop.cpp */
#include "vj/runtime/vj_native_exception_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
void vj_native_try_push(void* jump_buffer) {
    vj::runtime::try_push_impl(jump_buffer);
}

void vj_native_try_pop(void) {
    vj::runtime::try_pop_impl();
}

int64_t vj_native_exception_value(void) {
    return vj::runtime::exception_value_impl();
}

void vj_native_clear_exception(void) {
    vj::runtime::clear_exception_impl();
}

void vj_native_mark_exception(void) {
    vj::runtime::mark_exception_impl();
}

void vj_native_mark_rethrow_after_pop(void) {
    vj::runtime::mark_rethrow_after_pop_impl();
}

void vj_native_rethrow_pending(void) {
    vj::runtime::rethrow_pending_impl();
}

void vj_native_throw(int64_t value_bits) {
    vj::runtime::throw_impl(value_bits);
}

void vj_native_throw_typed(int64_t value_bits, int64_t type_hint) {
    vj::runtime::throw_typed_impl(value_bits, type_hint);
}

void vj_native_throw_fs_error(int64_t error_object_handle, const VjNativeString* message) {
    vj::runtime::throw_fs_error_impl(error_object_handle, message);
}

void vj_native_throw_db_error(int64_t error_object_handle, const VjNativeString* message) {
    vj::runtime::throw_db_error_impl(error_object_handle, message);
}

void vj_native_throw_net_error(int64_t error_object_handle, const VjNativeString* message) {
    vj::runtime::throw_net_error_impl(error_object_handle, message);
}
}
