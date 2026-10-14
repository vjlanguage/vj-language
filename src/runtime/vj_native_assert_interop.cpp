/** @file vj_native_assert_interop.cpp */
#include "vj/runtime/vj_native_assert_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
void vj_assert(int64_t condition_bits, const VjNativeString* message) {
    vj::runtime::assert_impl(condition_bits, message);
}
}
