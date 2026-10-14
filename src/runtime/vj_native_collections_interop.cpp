/** @file vj_native_collections_interop.cpp */
#include "vj/runtime/vj_native_collections_impl.hpp"

extern "C" {
int64_t vj_typed_map_new(void) { return vj::runtime::native_typed_map_new_impl(); }
int64_t vj_typed_map_set(int64_t id, int64_t key_bits, int64_t value_bits) {
    return vj::runtime::native_typed_map_set_impl(id, key_bits, value_bits);
}
int64_t vj_typed_map_get(int64_t id, int64_t key_bits) {
    return vj::runtime::native_typed_map_get_impl(id, key_bits);
}
int64_t vj_typed_map_has(int64_t id, int64_t key_bits) {
    return vj::runtime::native_typed_map_has_impl(id, key_bits);
}
int64_t vj_typed_map_remove(int64_t id, int64_t key_bits) {
    return vj::runtime::native_typed_map_remove_impl(id, key_bits);
}
int64_t vj_typed_map_size(int64_t id) { return vj::runtime::native_typed_map_size_impl(id); }
int64_t vj_typed_map_keys(int64_t id) { return vj::runtime::native_typed_map_keys_impl(id); }
int64_t vj_typed_map_values(int64_t id) { return vj::runtime::native_typed_map_values_impl(id); }
int64_t vj_typed_map_entries(int64_t id) { return vj::runtime::native_typed_map_entries_impl(id); }
int64_t vj_typed_map_clear(int64_t id) { return vj::runtime::native_typed_map_clear_impl(id); }
int64_t vj_typed_map_free(int64_t id) { return vj::runtime::native_typed_map_free_impl(id); }
int64_t vj_typed_map_equal(int64_t left_id, int64_t right_id) {
    return vj::runtime::native_typed_map_equal_impl(left_id, right_id);
}
int64_t vj_typed_set_new(void) { return vj::runtime::native_typed_set_new_impl(); }
int64_t vj_typed_set_add(int64_t id, int64_t value_bits) {
    return vj::runtime::native_typed_set_add_impl(id, value_bits);
}
int64_t vj_typed_set_has(int64_t id, int64_t value_bits) {
    return vj::runtime::native_typed_set_has_impl(id, value_bits);
}
int64_t vj_typed_set_remove(int64_t id, int64_t value_bits) {
    return vj::runtime::native_typed_set_remove_impl(id, value_bits);
}
int64_t vj_typed_set_size(int64_t id) { return vj::runtime::native_typed_set_size_impl(id); }
int64_t vj_typed_set_values(int64_t id) { return vj::runtime::native_typed_set_values_impl(id); }
int64_t vj_typed_set_clear(int64_t id) { return vj::runtime::native_typed_set_clear_impl(id); }
int64_t vj_typed_set_free(int64_t id) { return vj::runtime::native_typed_set_free_impl(id); }
int64_t vj_typed_set_equal(int64_t left_id, int64_t right_id) {
    return vj::runtime::native_typed_set_equal_impl(left_id, right_id);
}
int64_t vj_map_new(void) { return vj::runtime::native_map_new_impl(); }
int64_t vj_map_set(int64_t id, const VjNativeString* key, const VjNativeString* value) {
    return vj::runtime::native_map_set_impl(id, key, value);
}
VjNativeString* vj_map_get(int64_t id, const VjNativeString* key) {
    return vj::runtime::native_map_get_impl(id, key);
}
int64_t vj_map_has(int64_t id, const VjNativeString* key) {
    return vj::runtime::native_map_has_impl(id, key);
}
int64_t vj_map_remove(int64_t id, const VjNativeString* key) {
    return vj::runtime::native_map_remove_impl(id, key);
}
int64_t vj_map_size(int64_t id) { return vj::runtime::native_map_size_impl(id); }
VjNativeString* vj_map_keys(int64_t id) { return vj::runtime::native_map_keys_impl(id); }
VjNativeString* vj_map_values(int64_t id) { return vj::runtime::native_map_values_impl(id); }
int64_t vj_map_clear(int64_t id) { return vj::runtime::native_map_clear_impl(id); }
int64_t vj_map_free(int64_t id) { return vj::runtime::native_map_free_impl(id); }
int64_t vj_set_new(void) { return vj::runtime::native_set_new_impl(); }
int64_t vj_set_add(int64_t id, const VjNativeString* value) {
    return vj::runtime::native_set_add_impl(id, value);
}
int64_t vj_set_has(int64_t id, const VjNativeString* value) {
    return vj::runtime::native_set_has_impl(id, value);
}
int64_t vj_set_remove(int64_t id, const VjNativeString* value) {
    return vj::runtime::native_set_remove_impl(id, value);
}
int64_t vj_set_size(int64_t id) { return vj::runtime::native_set_size_impl(id); }
VjNativeString* vj_set_values(int64_t id) { return vj::runtime::native_set_values_impl(id); }
int64_t vj_set_clear(int64_t id) { return vj::runtime::native_set_clear_impl(id); }
int64_t vj_set_free(int64_t id) { return vj::runtime::native_set_free_impl(id); }
int64_t vj_vec_new(void) { return vj::runtime::native_vec_new_impl(); }
int64_t vj_vec_push(int64_t id, const VjNativeString* value) {
    return vj::runtime::native_vec_push_impl(id, value);
}
VjNativeString* vj_vec_pop(int64_t id) { return vj::runtime::native_vec_pop_impl(id); }
VjNativeString* vj_vec_get(int64_t id, int64_t index) {
    return vj::runtime::native_vec_get_impl(id, index);
}
int64_t vj_vec_set(int64_t id, int64_t index, const VjNativeString* value) {
    return vj::runtime::native_vec_set_impl(id, index, value);
}
int64_t vj_vec_size(int64_t id) { return vj::runtime::native_vec_size_impl(id); }
int64_t vj_vec_remove(int64_t id, int64_t index) {
    return vj::runtime::native_vec_remove_impl(id, index);
}
int64_t vj_vec_clear(int64_t id) { return vj::runtime::native_vec_clear_impl(id); }
int64_t vj_vec_contains(int64_t id, const VjNativeString* value) {
    return vj::runtime::native_vec_contains_impl(id, value);
}
int64_t vj_vec_capacity(int64_t id) { return vj::runtime::native_vec_capacity_impl(id); }
int64_t vj_vec_free(int64_t id) { return vj::runtime::native_vec_free_impl(id); }
}
