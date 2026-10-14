/** @file vj_native_string_core_interop.cpp */
#include "vj/runtime/vj_native_string_core_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
VjNativeString* vj_string_from_bytes(const char* data, int64_t length) {
    return vj::runtime::string_from_bytes_impl(data, length);
}

const char* vj_native_string_data(const VjNativeString* string) {
    return vj::runtime::native_string_data_impl(string);
}

int64_t vj_native_string_length(const VjNativeString* string) {
    return vj::runtime::native_string_length_impl(string);
}

bool vj_string_equals(const VjNativeString* left, const VjNativeString* right) {
    return vj::runtime::string_equals_impl(left, right);
}
}
