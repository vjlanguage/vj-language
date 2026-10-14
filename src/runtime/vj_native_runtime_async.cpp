/** @file vj_native_runtime_async.cpp */
#include "vj/runtime/vj_native_runtime_async_impl.hpp"
#include "vj/runtime/vj_native_runtime_async_runtime_impl.hpp"

namespace vj::runtime {

VjAsyncOwnership async_ownership_impl(void) {
    return native_async_ownership_impl();
}

VjNativeAsyncError* async_error_create_impl(uint64_t value_bits) {
    return native_async_error_create_impl(value_bits);
}

void async_error_release_impl(VjNativeAsyncError* error) {
    native_async_error_release_impl(error);
}

VjAsyncTaskArgOwnership async_task_arg_ownership_impl(void) {
    return native_async_task_arg_ownership_impl();
}

}  // namespace vj::runtime
