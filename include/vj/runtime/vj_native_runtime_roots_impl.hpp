#pragma once

#include <stdint.h>

namespace vj::runtime {

void track_returned_value_impl(int64_t value_bits);
bool argument_scope_request_active_impl();
void argument_scope_begin_impl(const int64_t* values, int64_t count);
void argument_scope_end_impl(const int64_t* values, int64_t count);
void runtime_release_returned_value_impl(int64_t value_bits);
void interface_release_impl(void* interface_value);

}  // namespace vj::runtime
