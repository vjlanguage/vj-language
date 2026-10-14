/** @file vj_native_box_interop.cpp */
#include "vj/runtime/vj_native_box_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"

extern "C" {
int64_t vj_box_int_value(int64_t value) {
    return vj::runtime::native_box_int_value_impl(value);
}
int64_t vj_box_string_value(const VjNativeString* value) {
    return vj::runtime::native_box_string_value_impl(value);
}
}
