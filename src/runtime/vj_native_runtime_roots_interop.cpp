/** @file vj_native_runtime_roots_interop.cpp */
#include "vj/runtime/vj_native_runtime_roots_impl.hpp"

extern "C" {
void vj_native_track_returned_value(int64_t value_bits) {
    vj::runtime::track_returned_value_impl(value_bits);
}

bool vj_native_argument_scope_request_active(void) {
    return vj::runtime::argument_scope_request_active_impl();
}

void vj_native_argument_scope_begin(const int64_t* values, int64_t count) {
    vj::runtime::argument_scope_begin_impl(values, count);
}

void vj_native_argument_scope_end(const int64_t* values, int64_t count) {
    vj::runtime::argument_scope_end_impl(values, count);
}

void vj_native_runtime_release_returned_value(int64_t value_bits) {
    vj::runtime::runtime_release_returned_value_impl(value_bits);
}

void vj_native_interface_release(void* interface_value) {
    vj::runtime::interface_release_impl(interface_value);
}
}
