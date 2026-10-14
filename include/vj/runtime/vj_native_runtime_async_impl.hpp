#pragma once

#include <stddef.h>
#include <stdint.h>

struct VjNativeAsyncError;

#include "vj/async.hpp"

namespace vj::runtime {

VjAsyncOwnership async_ownership_impl(void);
VjNativeAsyncError* async_error_create_impl(uint64_t value_bits);
void async_error_release_impl(VjNativeAsyncError* error);
VjAsyncTaskArgOwnership async_task_arg_ownership_impl(void);

}  // namespace vj::runtime
