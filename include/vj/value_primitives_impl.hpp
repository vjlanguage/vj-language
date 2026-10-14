#pragma once

#include "vj/value.hpp"

namespace vj::vm {

bool vj_value_equal_impl(VjValue a, VjValue b);
const char* vj_value_type_name_impl(VjValue v);
uint32_t vj_value_runtime_type_id_impl(VjValue v);
void vj_value_print_impl(VjValue v);
void vj_value_fprint_impl(FILE* file, VjValue v);
size_t vj_value_to_string_impl(VjValue v, char* buffer, size_t buffer_size);
uint32_t vj_string_hash_impl(const char* chars, size_t length);
VjString* vj_string_new_impl(const char* chars, size_t length);
VjString* vj_string_take_impl(char* chars, size_t length);
VjString* vj_string_concat_impl(VjString* a, VjString* b);
// Compiler-owned fragment accumulation: strict string input, one flat result.
VjString* vj_string_concat_parts_impl(const VjArray* parts);
VjArray* vj_array_new_impl(size_t initial_capacity);
bool vj_array_reserve_impl(VjArray* arr, size_t requested_capacity);
void vj_array_push_impl(VjArray* arr, VjValue value);
VjValue vj_array_pop_impl(VjArray* arr);
VjValue vj_array_get_impl(VjArray* arr, size_t index);
void vj_array_set_impl(VjArray* arr, size_t index, VjValue value);

} // namespace vj::vm
