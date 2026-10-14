/** @file vj_native_convert.cpp */
#include "vj/runtime/vj_native_convert_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include <cstdio>
#include <ctime>

#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

double clock_impl(void) {
    return static_cast<double>(clock()) / CLOCKS_PER_SEC;
}

int64_t float_to_int_impl(double value) {
    return static_cast<int64_t>(value);
}

double int_to_float_impl(int64_t value) {
    return static_cast<double>(value);
}

int64_t str_len_impl(const VjNativeString* string) {
    return vj_native_string_length(string);
}

VjNativeString* int_to_str_impl(int64_t value) {
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%lld", static_cast<long long>(value));
    return native_make_string_cstr_impl(buffer);
}

VjNativeString* float_to_str_impl(double value) {
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "%g", value);
    return native_make_string_cstr_impl(buffer);
}

VjNativeString* bool_to_str_impl(int64_t value) {
    return native_make_string_cstr_impl(value ? "true" : "false");
}

VjNativeString* any_to_str_impl(int64_t value_bits) {
    return native_any_to_str_impl(value_bits);
}

VjNativeString* unbox_string_value_impl(int64_t value_bits) {
    return native_unbox_string_value_impl(value_bits);
}

int64_t unbox_int_value_impl(int64_t value_bits) {
    return native_unbox_int_value_impl(value_bits);
}

double unbox_float_value_impl(int64_t value_bits) {
    return native_unbox_float_value_impl(value_bits);
}

bool unbox_bool_value_impl(int64_t value_bits) {
    return native_unbox_bool_value_impl(value_bits);
}

bool any_equals_impl(int64_t lhs_bits, int64_t rhs_bits) {
    return native_value_equals_bits_impl(lhs_bits, rhs_bits);
}

int64_t array_coerce_float_elements_impl(int64_t value_bits, int64_t array_depth) {
    return native_array_coerce_float_elements_impl(value_bits, array_depth);
}

bool value_truthy_impl(int64_t value_bits) {
    return native_value_truthy_impl(value_bits);
}

VjNativeString* string_callable_name_impl(int64_t value_bits) {
    return native_string_callable_name_impl(value_bits);
}

}  // namespace vj::runtime
