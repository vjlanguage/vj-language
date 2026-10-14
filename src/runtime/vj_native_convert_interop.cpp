/** @file vj_native_convert_interop.cpp */
#include "vj/runtime/vj_native_convert_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
double vj_clock(void) {
    return vj::runtime::clock_impl();
}

int64_t vj_float_to_int(double value) {
    return vj::runtime::float_to_int_impl(value);
}

double vj_int_to_float(int64_t value) {
    return vj::runtime::int_to_float_impl(value);
}

int64_t vj_str_len(const VjNativeString* string) {
    return vj::runtime::str_len_impl(string);
}

VjNativeString* vj_int_to_str(int64_t value) {
    return vj::runtime::int_to_str_impl(value);
}

VjNativeString* vj_float_to_str(double value) {
    return vj::runtime::float_to_str_impl(value);
}

VjNativeString* vj_bool_to_str(int64_t value) {
    return vj::runtime::bool_to_str_impl(value);
}

VjNativeString* vj_any_to_str(int64_t value_bits) {
    return vj::runtime::any_to_str_impl(value_bits);
}

VjNativeString* vj_unbox_string_value(int64_t value_bits) {
    return vj::runtime::unbox_string_value_impl(value_bits);
}

int64_t vj_unbox_int_value(int64_t value_bits) {
    return vj::runtime::unbox_int_value_impl(value_bits);
}

double vj_unbox_float_value(int64_t value_bits) {
    return vj::runtime::unbox_float_value_impl(value_bits);
}

bool vj_unbox_bool_value(int64_t value_bits) {
    return vj::runtime::unbox_bool_value_impl(value_bits);
}

bool vj_any_equals(int64_t lhs_bits, int64_t rhs_bits) {
    return vj::runtime::any_equals_impl(lhs_bits, rhs_bits);
}

int64_t vj_array_coerce_float_elements(int64_t value_bits, int64_t array_depth) {
    return vj::runtime::array_coerce_float_elements_impl(value_bits, array_depth);
}

bool vj_value_truthy_native(int64_t value_bits) {
    return vj::runtime::value_truthy_impl(value_bits);
}

VjNativeString* vj_string_callable_name(int64_t value_bits) {
    return vj::runtime::string_callable_name_impl(value_bits);
}
}
