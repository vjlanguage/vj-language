/** @file vj_native_introspection_frame_interop.cpp */
#include "vj/runtime/vj_native_introspection_frame_impl.hpp"


extern "C" {
void vj_native_introspection_frame_enter(const char* function_name, int64_t capture_count,
                                         const int64_t* capture_values) {
    vj::runtime::introspection_frame_enter_impl(function_name, capture_count, capture_values);
}

void vj_native_introspection_frame_leave(void) {
    vj::runtime::introspection_frame_leave_impl();
}

void vj_native_introspection_local_store(const char* local_name, int64_t value_bits) {
    vj::runtime::introspection_local_store_impl(local_name, value_bits);
}

}
