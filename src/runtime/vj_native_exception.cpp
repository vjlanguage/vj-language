/** @file vj_native_exception.cpp */
#include "vj/runtime/vj_native_exception_impl.hpp"
#include "vj/runtime/vj_native_exception_runtime_impl.hpp"

namespace vj::runtime {

void try_push_impl(void* jump_buffer) {
    native_try_push_impl(jump_buffer);
}

void try_pop_impl(void) {
    native_try_pop_impl();
}

int64_t exception_value_impl(void) {
    return native_exception_value_impl();
}

void clear_exception_impl(void) {
    native_clear_exception_impl();
}

void mark_exception_impl(void) {
    native_mark_exception_impl();
}

void mark_rethrow_after_pop_impl(void) {
    native_mark_rethrow_after_pop_impl();
}

void rethrow_pending_impl(void) {
    native_rethrow_pending_impl();
}

void throw_impl(int64_t value_bits) {
    native_throw_impl(value_bits);
}

void throw_typed_impl(int64_t value_bits, int64_t type_hint) {
    native_throw_typed_impl(value_bits, type_hint);
}

void throw_fs_error_impl(int64_t error_object_handle, const VjNativeString* message) {
    native_throw_fs_error_impl(error_object_handle, message);
}

void throw_db_error_impl(int64_t error_object_handle, const VjNativeString* message) {
    native_throw_db_error_impl(error_object_handle, message);
}

void throw_net_error_impl(int64_t error_object_handle, const VjNativeString* message) {
    native_throw_net_error_impl(error_object_handle, message);
}

}  // namespace vj::runtime
