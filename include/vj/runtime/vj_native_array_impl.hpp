#pragma once

#include <stdint.h>

namespace vj::runtime {

int64_t array_new_impl(void);
int64_t array_new_sized_impl(int64_t size);
int64_t array_new_with_capacity_impl(int64_t capacity);
int64_t array_new_typed_db_rows_with_capacity_impl(int64_t capacity);
int64_t array_reserve_impl(int64_t handle, int64_t capacity);
int64_t array_len_impl(int64_t handle);
bool array_is_handle_impl(int64_t handle);
int64_t array_concat_impl(int64_t left_bits, int64_t right_bits);
int64_t array_push_impl(int64_t handle, int64_t value);
int64_t array_pop_impl(int64_t handle);
int64_t array_get_at_impl(int64_t handle, int64_t index);
int64_t array_set_impl(int64_t handle, int64_t index, int64_t value);
int64_t array_slice_impl(int64_t handle, int64_t start, int64_t end);
int64_t array_contains_impl(int64_t handle, int64_t value);
int64_t array_sort_impl(int64_t handle);
int64_t array_reverse_impl(int64_t handle);

}  // namespace vj::runtime
