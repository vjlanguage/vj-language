#pragma once

#include <stdint.h>

namespace vj::runtime {

void native_track_returned_value_impl(int64_t value_bits);
int64_t native_track_returned_aggregate_impl(int64_t value_bits);
bool native_argument_scope_request_active_impl();
void native_argument_scope_begin_impl(const int64_t* values, int64_t count);
void native_argument_scope_end_impl(const int64_t* values, int64_t count);
void native_runtime_release_returned_value_impl(int64_t value_bits);
void native_interface_release_impl(void* interface_value);

}  // namespace vj::runtime
