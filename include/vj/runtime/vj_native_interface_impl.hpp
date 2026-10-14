#pragma once

#include <stdint.h>

namespace vj::runtime {

int64_t native_interface_call_values_impl(void* interface_value, int64_t interface_id,
                                          int64_t method_index, int64_t arg_count,
                                          const int64_t* args);
int64_t native_interface_call_values_dynamic_impl(void* interface_value, int64_t interface_id,
                                                  int64_t method_index, int64_t arg_count,
                                                  const int64_t* args);
void* native_interface_wrap_impl(int64_t concrete, int64_t interface_id, int64_t method_count,
                                 void* const* methods);

}  // namespace vj::runtime
