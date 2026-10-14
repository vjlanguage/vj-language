#pragma once

#include <stddef.h>
#include <stdint.h>

namespace vj::runtime {

size_t native_runtime_live_async_roots_impl(void);
size_t native_runtime_live_returned_roots_impl(void);
size_t native_runtime_live_async_errors_impl(void);
size_t native_runtime_live_interfaces_impl(void);
size_t native_runtime_live_dynamic_arrays_impl(void);
size_t native_runtime_live_dynamic_objects_impl(void);
size_t native_runtime_live_boxed_objects_impl(void);
size_t native_runtime_live_iterators_impl(void);
size_t native_runtime_live_task_handles_impl(void);
int64_t native_box_any_value_bits_impl(int64_t bits);

}  // namespace vj::runtime
