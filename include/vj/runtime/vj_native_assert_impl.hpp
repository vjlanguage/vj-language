#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

void assert_impl(int64_t condition_bits, const VjNativeString* message);

}  // namespace vj::runtime
