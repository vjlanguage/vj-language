#pragma once

#include <stddef.h>
#include <stdint.h>

struct VjNativeAsyncError;

#include "vj/async.hpp"

namespace vj::runtime {

VjAsyncOwnership native_async_ownership_impl(void);
VjNativeAsyncError* native_async_error_create_impl(uint64_t value_bits);
void native_async_error_release_impl(VjNativeAsyncError* error);
VjAsyncTaskArgOwnership native_async_task_arg_ownership_impl(void);
size_t native_runtime_live_task_handles_impl(void);

}  // namespace vj::runtime
