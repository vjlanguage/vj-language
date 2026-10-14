/** @file vj_native_array_interop.cpp */
#include "vj/runtime/vj_native_array_impl.hpp"
#include "vj/runtime/vj_native_runtime_object_impl.hpp"

extern "C" {
int64_t vj_array_new(void) {
    return vj::runtime::array_new_impl();
}

int64_t vj_array_new_sized(int64_t size) {
    return vj::runtime::array_new_sized_impl(size);
}

int64_t vj_array_new_with_capacity(int64_t capacity) {
    return vj::runtime::array_new_with_capacity_impl(capacity);
}

int64_t vj_array_new_typed_db_rows_with_capacity(int64_t capacity) {
    return vj::runtime::array_new_typed_db_rows_with_capacity_impl(capacity);
}

int64_t vj_array_reserve(int64_t handle, int64_t capacity) {
    return vj::runtime::array_reserve_impl(handle, capacity);
}

int64_t vj_array_len(int64_t handle) {
    return vj::runtime::array_len_impl(handle);
}

bool vj_array_is_handle(int64_t handle) {
    return vj::runtime::array_is_handle_impl(handle);
}

int64_t vj_native_array_concat(int64_t left_bits, int64_t right_bits) {
    return vj::runtime::array_concat_impl(left_bits, right_bits);
}

int64_t vj_array_push(int64_t handle, int64_t value) {
    return vj::runtime::array_push_impl(handle, value);
}

int64_t vj_array_push_typed_fields(int64_t handle, int64_t field_count, int64_t type_id,
                                   const int64_t* values) {
    return vj::runtime::native_array_push_typed_fields_impl(handle, field_count, type_id, values);
}

int64_t vj_array_push_typed_fields_raw(int64_t handle, int64_t field_count, int64_t type_id,
                                       const int64_t* values,
                                       VjNativeString* const* raw_strings) {
    return vj::runtime::native_array_push_typed_fields_raw_impl(
        handle, field_count, type_id, values, raw_strings);
}

int64_t vj_array_push_typed_db_row(int64_t handle, int64_t result_id, int64_t field_count,
                                   int64_t type_id, const int64_t* field_specs) {
    return vj::runtime::native_array_push_typed_db_row_impl(
        handle, result_id, field_count, type_id, field_specs);
}

int64_t vj_array_push_typed_db_row_direct(int64_t handle, int64_t result_id,
                                          int64_t field_count, int64_t type_id,
                                          const int64_t* field_specs) {
    return vj::runtime::native_array_push_typed_db_row_direct_impl(
        handle, result_id, field_count, type_id, field_specs);
}

int64_t vj_array_enable_typed_db_row_stream(int64_t handle, int64_t field_count,
                                            int64_t type_id, const int64_t* field_specs) {
    return vj::runtime::native_array_enable_typed_db_row_stream_impl(
        handle, field_count, type_id, field_specs);
}

int64_t vj_array_pop(int64_t handle) {
    return vj::runtime::array_pop_impl(handle);
}

int64_t vj_array_get_at(int64_t handle, int64_t index) {
    return vj::runtime::array_get_at_impl(handle, index);
}

int64_t vj_array_set(int64_t handle, int64_t index, int64_t value) {
    return vj::runtime::array_set_impl(handle, index, value);
}

int64_t vj_array_slice(int64_t handle, int64_t start, int64_t end) {
    return vj::runtime::array_slice_impl(handle, start, end);
}

int64_t vj_array_contains(int64_t handle, int64_t value) {
    return vj::runtime::array_contains_impl(handle, value);
}

int64_t vj_array_sort(int64_t handle) {
    return vj::runtime::array_sort_impl(handle);
}

int64_t vj_array_reverse(int64_t handle) {
    return vj::runtime::array_reverse_impl(handle);
}
}
