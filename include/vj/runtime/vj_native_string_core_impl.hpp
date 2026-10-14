#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

VjNativeString* string_from_bytes_impl(const char* data, int64_t length);
const char* native_string_data_impl(const VjNativeString* string);
int64_t native_string_length_impl(const VjNativeString* string);
bool string_equals_impl(const VjNativeString* left, const VjNativeString* right);

}  // namespace vj::runtime
