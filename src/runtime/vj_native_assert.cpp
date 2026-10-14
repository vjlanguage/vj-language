/** @file vj_native_assert.cpp */
#include "vj/runtime/vj_native_assert_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"

#include <cstdio>
#include <cstdlib>

#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

void assert_impl(int64_t condition_bits, const VjNativeString* message) {
    if (native_value_truthy_impl(condition_bits)) {
        return;
    }
    if (message && message->length > 0) {
        fprintf(stderr, "Assertion failed: %.*s\n", static_cast<int>(message->length), message->chars);
    } else {
        fprintf(stderr, "Assertion failed\n");
    }
    std::_Exit(1);
}

}  // namespace vj::runtime
