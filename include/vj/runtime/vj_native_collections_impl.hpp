#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

int64_t native_typed_map_new_impl(void);
int64_t native_typed_map_set_impl(int64_t id, int64_t key_bits, int64_t value_bits);
int64_t native_typed_map_get_impl(int64_t id, int64_t key_bits);
int64_t native_typed_map_has_impl(int64_t id, int64_t key_bits);
int64_t native_typed_map_remove_impl(int64_t id, int64_t key_bits);
int64_t native_typed_map_size_impl(int64_t id);
int64_t native_typed_map_keys_impl(int64_t id);
int64_t native_typed_map_values_impl(int64_t id);
int64_t native_typed_map_entries_impl(int64_t id);
int64_t native_typed_map_clear_impl(int64_t id);
int64_t native_typed_map_free_impl(int64_t id);
int64_t native_typed_map_equal_impl(int64_t left_id, int64_t right_id);
int64_t native_typed_set_new_impl(void);
int64_t native_typed_set_add_impl(int64_t id, int64_t value_bits);
int64_t native_typed_set_has_impl(int64_t id, int64_t value_bits);
int64_t native_typed_set_remove_impl(int64_t id, int64_t value_bits);
int64_t native_typed_set_size_impl(int64_t id);
int64_t native_typed_set_values_impl(int64_t id);
int64_t native_typed_set_clear_impl(int64_t id);
int64_t native_typed_set_free_impl(int64_t id);
int64_t native_typed_set_equal_impl(int64_t left_id, int64_t right_id);
int64_t native_map_new_impl(void);
int64_t native_map_set_impl(int64_t id, const VjNativeString* key, const VjNativeString* value);
VjNativeString* native_map_get_impl(int64_t id, const VjNativeString* key);
int64_t native_map_has_impl(int64_t id, const VjNativeString* key);
int64_t native_map_remove_impl(int64_t id, const VjNativeString* key);
int64_t native_map_size_impl(int64_t id);
VjNativeString* native_map_keys_impl(int64_t id);
VjNativeString* native_map_values_impl(int64_t id);
int64_t native_map_clear_impl(int64_t id);
int64_t native_map_free_impl(int64_t id);
int64_t native_set_new_impl(void);
int64_t native_set_add_impl(int64_t id, const VjNativeString* value);
int64_t native_set_has_impl(int64_t id, const VjNativeString* value);
int64_t native_set_remove_impl(int64_t id, const VjNativeString* value);
int64_t native_set_size_impl(int64_t id);
VjNativeString* native_set_values_impl(int64_t id);
int64_t native_set_clear_impl(int64_t id);
int64_t native_set_free_impl(int64_t id);
int64_t native_vec_new_impl(void);
int64_t native_vec_push_impl(int64_t id, const VjNativeString* value);
VjNativeString* native_vec_pop_impl(int64_t id);
VjNativeString* native_vec_get_impl(int64_t id, int64_t index);
int64_t native_vec_set_impl(int64_t id, int64_t index, const VjNativeString* value);
int64_t native_vec_size_impl(int64_t id);
int64_t native_vec_remove_impl(int64_t id, int64_t index);
int64_t native_vec_clear_impl(int64_t id);
int64_t native_vec_contains_impl(int64_t id, const VjNativeString* value);
int64_t native_vec_capacity_impl(int64_t id);
int64_t native_vec_free_impl(int64_t id);

}  // namespace vj::runtime
