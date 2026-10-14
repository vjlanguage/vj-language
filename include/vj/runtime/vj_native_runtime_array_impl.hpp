#pragma once

#include <stdint.h>

namespace vj::runtime {

int64_t native_array_new_impl(void);
int64_t native_array_new_sized_impl(int64_t size);
int64_t native_array_new_with_capacity_impl(int64_t capacity);
int64_t native_array_new_typed_db_rows_with_capacity_impl(int64_t capacity);
int64_t native_array_push_typed_db_row_direct_impl(int64_t handle, int64_t result_id,
                                                   int64_t field_count, int64_t type_id,
                                                   const int64_t* field_specs);
int64_t native_array_enable_typed_db_row_stream_impl(int64_t handle, int64_t field_count,
                                                     int64_t type_id,
                                                     const int64_t* field_specs);
int64_t native_array_reserve_impl(int64_t handle, int64_t capacity);
int64_t native_array_len_impl(int64_t handle);
bool native_array_is_handle_impl(int64_t handle);
int64_t native_array_concat_impl(int64_t left_bits, int64_t right_bits);
int64_t native_array_push_impl(int64_t handle, int64_t value);
int64_t native_array_pop_impl(int64_t handle);
int64_t native_array_get_at_impl(int64_t handle, int64_t index);
int64_t native_array_get_value_impl(int64_t handle, int64_t index);
int64_t native_array_set_impl(int64_t handle, int64_t index, int64_t value);
bool native_array_set_value_impl(int64_t handle, int64_t index, int64_t value);
int64_t native_array_slice_impl(int64_t handle, int64_t start, int64_t end,
                              bool returned_owner = false);
int64_t native_array_contains_impl(int64_t handle, int64_t value);
int64_t native_array_sort_impl(int64_t handle);
int64_t native_array_reverse_impl(int64_t handle);

}  // namespace vj::runtime
