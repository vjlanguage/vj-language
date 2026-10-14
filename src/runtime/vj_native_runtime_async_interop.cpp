/** @file vj_native_runtime_async_interop.cpp */
#include "vj/runtime/vj_native_runtime_async_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
VjAsyncOwnership vj_native_async_ownership(void) {
    return vj::runtime::async_ownership_impl();
}

VjNativeAsyncError* vj_native_async_error_create(uint64_t value_bits) {
    return vj::runtime::async_error_create_impl(value_bits);
}

void vj_native_async_error_release(VjNativeAsyncError* error) {
    vj::runtime::async_error_release_impl(error);
}

VjAsyncTaskArgOwnership vj_native_async_task_arg_ownership(void) {
    return vj::runtime::async_task_arg_ownership_impl();
}
}
