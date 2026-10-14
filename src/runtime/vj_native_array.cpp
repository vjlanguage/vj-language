/** @file vj_native_array.cpp */
#include "vj/runtime/vj_native_array_impl.hpp"
#include "vj/runtime/vj_native_runtime_array_impl.hpp"

namespace vj::runtime {

int64_t array_new_impl(void) {
    return native_array_new_impl();
}

int64_t array_new_sized_impl(int64_t size) {
    return native_array_new_sized_impl(size);
}

int64_t array_new_with_capacity_impl(int64_t capacity) {
    return native_array_new_with_capacity_impl(capacity);
}

int64_t array_new_typed_db_rows_with_capacity_impl(int64_t capacity) {
    return native_array_new_typed_db_rows_with_capacity_impl(capacity);
}

int64_t array_reserve_impl(int64_t handle, int64_t capacity) {
    return native_array_reserve_impl(handle, capacity);
}

int64_t array_len_impl(int64_t handle) {
    return native_array_len_impl(handle);
}

bool array_is_handle_impl(int64_t handle) {
    return native_array_is_handle_impl(handle);
}

int64_t array_concat_impl(int64_t left_bits, int64_t right_bits) {
    return native_array_concat_impl(left_bits, right_bits);
}

int64_t array_push_impl(int64_t handle, int64_t value) {
    return native_array_push_impl(handle, value);
}

int64_t array_pop_impl(int64_t handle) {
    return native_array_pop_impl(handle);
}

int64_t array_get_at_impl(int64_t handle, int64_t index) {
    return native_array_get_at_impl(handle, index);
}

int64_t array_set_impl(int64_t handle, int64_t index, int64_t value) {
    return native_array_set_impl(handle, index, value);
}

int64_t array_slice_impl(int64_t handle, int64_t start, int64_t end) {
    return native_array_slice_impl(handle, start, end);
}

int64_t array_contains_impl(int64_t handle, int64_t value) {
    return native_array_contains_impl(handle, value);
}

int64_t array_sort_impl(int64_t handle) {
    return native_array_sort_impl(handle);
}

int64_t array_reverse_impl(int64_t handle) {
    return native_array_reverse_impl(handle);
}

}  // namespace vj::runtime
