/** @file vj_native_runtime_roots.cpp */
#include "vj/runtime/vj_native_runtime_roots_impl.hpp"
#include "vj/runtime/vj_native_runtime_roots_runtime_impl.hpp"

namespace vj::runtime {

void track_returned_value_impl(int64_t value_bits) {
    native_track_returned_value_impl(value_bits);
}

bool argument_scope_request_active_impl() {
    return native_argument_scope_request_active_impl();
}

void argument_scope_begin_impl(const int64_t* values, int64_t count) {
    native_argument_scope_begin_impl(values, count);
}

void argument_scope_end_impl(const int64_t* values, int64_t count) {
    native_argument_scope_end_impl(values, count);
}

void runtime_release_returned_value_impl(int64_t value_bits) {
    native_runtime_release_returned_value_impl(value_bits);
}

void interface_release_impl(void* interface_value) {
    native_interface_release_impl(interface_value);
}

}  // namespace vj::runtime
