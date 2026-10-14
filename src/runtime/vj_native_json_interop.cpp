/** @file vj_native_json_interop.cpp */
#include "vj/runtime/vj_native_json_impl.hpp"

extern "C" {
VjNativeString* vj_builtin_json_parse(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_parse_impl(json);
}
VjNativeString* vj_builtin_json_stringify(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_stringify_impl(json);
}
VjNativeString* vj_builtin_json_pretty(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_pretty_impl(json);
}
bool vj_builtin_json_is_valid(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_is_valid_impl(json);
}
VjNativeString* vj_builtin_json_get(const VjNativeString* json, const VjNativeString* path) {
    return vj::runtime::native_builtin_json_get_impl(json, path);
}
int64_t vj_builtin_json_get_int(const VjNativeString* json, const VjNativeString* path) {
    return vj::runtime::native_builtin_json_get_int_impl(json, path);
}
VjNativeString* vj_builtin_json_set(const VjNativeString* json, const VjNativeString* key,
                                    const VjNativeString* value) {
    return vj::runtime::native_builtin_json_set_impl(json, key, value);
}
bool vj_builtin_json_has(const VjNativeString* json, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_has_impl(json, key);
}
VjNativeString* vj_builtin_json_keys(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_keys_impl(json);
}
VjNativeString* vj_builtin_json_values(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_values_impl(json);
}
VjNativeString* vj_builtin_json_remove(const VjNativeString* json, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_remove_impl(json, key);
}
int64_t vj_builtin_json_length(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_length_impl(json);
}
VjNativeString* vj_builtin_json_type(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_type_impl(json);
}
VjNativeString* vj_builtin_json_merge(const VjNativeString* a, const VjNativeString* b) {
    return vj::runtime::native_builtin_json_merge_impl(a, b);
}
VjNativeString* vj_builtin_json_array_get(const VjNativeString* arr, int64_t index) {
    return vj::runtime::native_builtin_json_array_get_impl(arr, index);
}
VjNativeString* vj_builtin_json_array_push(const VjNativeString* arr,
                                           const VjNativeString* value) {
    return vj::runtime::native_builtin_json_array_push_impl(arr, value);
}
VjNativeString* vj_builtin_json_array_set(const VjNativeString* arr, int64_t index,
                                          const VjNativeString* value) {
    return vj::runtime::native_builtin_json_array_set_impl(arr, index, value);
}
int64_t vj_builtin_json_parse_value(const VjNativeString* json) {
    return vj::runtime::native_builtin_json_parse_value_impl(json);
}
int64_t vj_builtin_json_clone_value(int64_t value_bits) {
    return vj::runtime::native_builtin_json_clone_value_impl(value_bits);
}
int64_t vj_builtin_json_merge_value(int64_t base_bits, int64_t override_bits) {
    return vj::runtime::native_builtin_json_merge_value_impl(base_bits, override_bits);
}
VjNativeString* vj_builtin_json_stringify_value(int64_t value_bits) {
    return vj::runtime::native_builtin_json_stringify_value_impl(value_bits);
}
int64_t vj_builtin_json_object_new_value(void) {
    return vj::runtime::native_builtin_json_object_new_value_impl();
}
int64_t vj_builtin_json_static_object_new(void) {
    return vj::runtime::native_builtin_json_static_object_new_impl();
}
int64_t vj_builtin_json_as_object(int64_t value_bits) {
    return vj::runtime::native_builtin_json_as_object_impl(value_bits);
}
int64_t vj_builtin_json_array_new_value(void) {
    return vj::runtime::native_builtin_json_array_new_value_impl();
}
VjNativeString* vj_builtin_json_value_type(int64_t value_bits) {
    return vj::runtime::native_builtin_json_value_type_impl(value_bits);
}
VjNativeString* vj_builtin_json_node_type(int64_t value_bits) {
    return vj::runtime::native_builtin_json_node_type_impl(value_bits);
}
VjNativeString* vj_builtin_json_text_value(int64_t value_bits) {
    return vj::runtime::native_builtin_json_text_value_impl(value_bits);
}
bool vj_builtin_json_object_set_value(int64_t obj_bits, const VjNativeString* key,
                                      int64_t value_bits) {
    return vj::runtime::native_builtin_json_object_set_value_impl(obj_bits, key, value_bits);
}
bool vj_builtin_json_static_object_set(int64_t obj_bits, const VjNativeString* key,
                                       int64_t value_bits) {
    return vj::runtime::native_builtin_json_static_object_set_impl(obj_bits, key, value_bits);
}
bool vj_builtin_json_static_object_set_string(int64_t obj_bits, const VjNativeString* key,
                                              const VjNativeString* value) {
    return vj::runtime::native_builtin_json_static_object_set_string_impl(obj_bits, key, value);
}
bool vj_builtin_json_static_object_set_int_string(int64_t obj_bits,
                                                  const VjNativeString* key, int64_t value) {
    return vj::runtime::native_builtin_json_static_object_set_int_string_impl(
        obj_bits, key, value);
}
bool vj_builtin_json_static_object_set_array(int64_t obj_bits, const VjNativeString* key,
                                             int64_t array_bits) {
    return vj::runtime::native_builtin_json_static_object_set_array_impl(obj_bits, key,
                                                                          array_bits);
}
int64_t vj_builtin_json_object_get_value(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_get_value_impl(obj_bits, key);
}
int64_t vj_builtin_json_object_get_int_pair_default(
    int64_t obj_bits, const VjNativeString* first, const VjNativeString* second,
    int64_t default_value) {
    return vj::runtime::native_builtin_json_object_get_int_pair_default_impl(
        obj_bits, first, second, default_value);
}
VjNativeString* vj_builtin_json_object_get_string(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_get_string_impl(obj_bits, key);
}
VjNativeString* vj_builtin_json_object_get_text(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_get_text_impl(obj_bits, key);
}
VjNativeString* vj_builtin_json_object_get_text_insensitive(
    int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_get_text_insensitive_impl(obj_bits, key);
}
VjNativeString* vj_builtin_json_object_get_string_default(
    int64_t obj_bits, const VjNativeString* key, const VjNativeString* fallback) {
    return vj::runtime::native_builtin_json_object_get_string_default_impl(
        obj_bits, key, fallback);
}
int64_t vj_builtin_json_object_get_int(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_get_int_impl(obj_bits, key);
}
bool vj_builtin_json_object_get_bool(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_get_bool_impl(obj_bits, key);
}
int64_t vj_builtin_json_object_get_object(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_get_object_impl(obj_bits, key);
}
int64_t vj_builtin_json_object_get_array(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_get_array_impl(obj_bits, key);
}
int64_t vj_builtin_json_object_keys_value(int64_t obj_bits) {
    return vj::runtime::native_builtin_json_object_keys_value_impl(obj_bits);
}
int64_t vj_builtin_json_object_key_count(int64_t obj_bits) {
    return vj::runtime::native_builtin_json_object_key_count_impl(obj_bits);
}
bool vj_builtin_json_object_has_value(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_has_value_impl(obj_bits, key);
}
bool vj_builtin_json_object_remove_value(int64_t obj_bits, const VjNativeString* key) {
    return vj::runtime::native_builtin_json_object_remove_value_impl(obj_bits, key);
}
bool vj_builtin_json_array_push_value(int64_t arr_bits, int64_t value_bits) {
    return vj::runtime::native_builtin_json_array_push_value_impl(arr_bits, value_bits);
}
int64_t vj_builtin_json_array_get_value(int64_t arr_bits, int64_t index) {
    return vj::runtime::native_builtin_json_array_get_value_impl(arr_bits, index);
}
VjNativeString* vj_builtin_json_array_get_string(int64_t arr_bits, int64_t index) {
    return vj::runtime::native_builtin_json_array_get_string_impl(arr_bits, index);
}
int64_t vj_builtin_json_array_get_int(int64_t arr_bits, int64_t index) {
    return vj::runtime::native_builtin_json_array_get_int_impl(arr_bits, index);
}
bool vj_builtin_json_array_get_bool(int64_t arr_bits, int64_t index) {
    return vj::runtime::native_builtin_json_array_get_bool_impl(arr_bits, index);
}
int64_t vj_builtin_json_array_get_object(int64_t arr_bits, int64_t index) {
    return vj::runtime::native_builtin_json_array_get_object_impl(arr_bits, index);
}
int64_t vj_builtin_json_array_get_array(int64_t arr_bits, int64_t index) {
    return vj::runtime::native_builtin_json_array_get_array_impl(arr_bits, index);
}
bool vj_builtin_json_array_set_value(int64_t arr_bits, int64_t index, int64_t value_bits) {
    return vj::runtime::native_builtin_json_array_set_value_impl(arr_bits, index, value_bits);
}
int64_t vj_builtin_json_array_length_value(int64_t arr_bits) {
    return vj::runtime::native_builtin_json_array_length_value_impl(arr_bits);
}
int64_t vj_builtin_json_array_slice_value(int64_t arr_bits, int64_t start, int64_t end) {
    return vj::runtime::native_builtin_json_array_slice_value_impl(arr_bits, start, end);
}
int64_t vj_builtin_json_get_value_path(int64_t root_bits, const VjNativeString* path) {
    return vj::runtime::native_builtin_json_get_value_path_impl(root_bits, path);
}
VjNativeString* vj_builtin_json_get_string_path(int64_t root_bits, const VjNativeString* path) {
    return vj::runtime::native_builtin_json_get_string_path_impl(root_bits, path);
}
int64_t vj_builtin_json_get_int_path(int64_t root_bits, const VjNativeString* path) {
    return vj::runtime::native_builtin_json_get_int_path_impl(root_bits, path);
}
bool vj_builtin_json_get_bool_path(int64_t root_bits, const VjNativeString* path) {
    return vj::runtime::native_builtin_json_get_bool_path_impl(root_bits, path);
}
int64_t vj_builtin_json_get_object_path(int64_t root_bits, const VjNativeString* path) {
    return vj::runtime::native_builtin_json_get_object_path_impl(root_bits, path);
}
int64_t vj_builtin_json_get_array_path(int64_t root_bits, const VjNativeString* path) {
    return vj::runtime::native_builtin_json_get_array_path_impl(root_bits, path);
}
}
