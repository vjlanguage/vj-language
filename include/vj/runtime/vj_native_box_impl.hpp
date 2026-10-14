#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

int64_t native_box_string_value_impl(const VjNativeString* value);
int64_t native_box_wide_int_value_impl(int64_t value);

}  // namespace vj::runtime
