#pragma once

#include <stddef.h>
#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

size_t native_value_to_string_from_bits_impl(int64_t value_bits, char* buffer,
                                             size_t buffer_size);
bool native_value_equals_bits_impl(int64_t lhs_bits, int64_t rhs_bits);
VjNativeString* native_any_to_str_impl(int64_t value_bits);
VjNativeString* native_unbox_string_value_impl(int64_t value_bits);
int64_t native_unbox_int_value_impl(int64_t value_bits);
int64_t native_box_int_value_impl(int64_t value);
int64_t native_box_bool_value_impl(bool value);
int64_t native_box_float_value_impl(double value);
int64_t native_null_bits_impl(void);
int64_t native_box_object_bits_impl(int64_t object);
bool native_runtime_dynamic_object_shape_impl(int64_t value_bits,
                                               uint32_t* shape_id,
                                               uint32_t* type_id,
                                               uint32_t* field_count);
double native_unbox_float_value_impl(int64_t value_bits);
bool native_unbox_bool_value_impl(int64_t value_bits);
int64_t native_array_coerce_float_elements_impl(int64_t value_bits, int64_t array_depth);
bool native_value_truthy_impl(int64_t value_bits);
VjNativeString* native_string_callable_name_impl(int64_t value_bits);
VjNativeString* native_string_concat_parts_impl(int64_t array_bits);

}  // namespace vj::runtime
