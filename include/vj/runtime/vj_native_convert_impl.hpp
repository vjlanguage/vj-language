#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

double clock_impl(void);
int64_t float_to_int_impl(double value);
double int_to_float_impl(int64_t value);
int64_t str_len_impl(const VjNativeString* string);
VjNativeString* int_to_str_impl(int64_t value);
VjNativeString* float_to_str_impl(double value);
VjNativeString* bool_to_str_impl(int64_t value);
VjNativeString* any_to_str_impl(int64_t value_bits);
VjNativeString* unbox_string_value_impl(int64_t value_bits);
int64_t unbox_int_value_impl(int64_t value_bits);
double unbox_float_value_impl(int64_t value_bits);
bool unbox_bool_value_impl(int64_t value_bits);
bool any_equals_impl(int64_t lhs_bits, int64_t rhs_bits);
int64_t array_coerce_float_elements_impl(int64_t value_bits, int64_t array_depth);
bool value_truthy_impl(int64_t value_bits);
VjNativeString* string_callable_name_impl(int64_t value_bits);

}  // namespace vj::runtime
