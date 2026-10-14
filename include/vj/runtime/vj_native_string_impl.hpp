#pragma once

#include <stddef.h>

struct VjNativeString;

namespace vj::runtime {

VjNativeString* native_make_string_impl(const char* data, size_t length);
VjNativeString* native_make_string_cstr_impl(const char* cstr);
VjNativeString* native_clone_string_impl(const VjNativeString* string);

}  // namespace vj::runtime
