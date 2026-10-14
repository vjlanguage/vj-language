/** @file vj_native_introspection_frame.cpp */
#include "vj/runtime/vj_native_introspection_frame_impl.hpp"
#include "vj/runtime/vj_native_introspection_frame_runtime_impl.hpp"

namespace vj::runtime {

void introspection_frame_enter_impl(const char* function_name, int64_t capture_count,
                                    const int64_t* capture_values) {
    native_introspection_frame_enter_impl(function_name, capture_count, capture_values);
}

void introspection_frame_leave_impl(void) {
    native_introspection_frame_leave_impl();
}

void introspection_local_store_impl(const char* local_name, int64_t value_bits) {
    native_introspection_local_store_impl(local_name, value_bits);
}

}  // namespace vj::runtime
