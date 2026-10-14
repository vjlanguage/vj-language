#pragma once

#include <stdint.h>

namespace vj::runtime {

void native_introspection_frame_enter_impl(const char* function_name, int64_t capture_count,
                                           const int64_t* capture_values);
void native_introspection_frame_leave_impl(void);
void native_introspection_local_store_impl(const char* local_name, int64_t value_bits);

}  // namespace vj::runtime
