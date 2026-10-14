#pragma once

#include "vj/json.hpp"

namespace vj::stdlib {

#define VJ_JSON_STDLIB_IMPL(name) \
    name##_impl

VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_null)(void);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_bool)(bool value);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_number)(double value);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_integer)(int64_t value);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_string)(const char* value);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_string_n)(const char* value, size_t len);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_array)(void);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_object)(void);
void VJ_JSON_STDLIB_IMPL(vj_json_free)(VjJsonValue* value);
void VJ_JSON_STDLIB_IMPL(vj_json_result_free)(VjJsonResult* result);
VjJsonResult VJ_JSON_STDLIB_IMPL(vj_json_parse)(const char* json);
VjJsonResult VJ_JSON_STDLIB_IMPL(vj_json_parse_n)(const char* json, size_t len);
bool VJ_JSON_STDLIB_IMPL(vj_json_array_push)(VjJsonValue* array, VjJsonValue* value);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_array_add_object)(VjJsonValue* array);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_array_get)(const VjJsonValue* array, size_t index);
size_t VJ_JSON_STDLIB_IMPL(vj_json_array_length)(const VjJsonValue* array);
bool VJ_JSON_STDLIB_IMPL(vj_json_array_set)(VjJsonValue* array, size_t index, VjJsonValue* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_set)(VjJsonValue* object, const char* key, VjJsonValue* value);
// Matches object_set ownership: after input validation, consumes value even
// if copying or insertion fails. The key bytes are copied, never retained.
bool vj_json_object_set_key_n_impl(VjJsonValue* object, const char* key, size_t key_length,
                                  VjJsonValue* value);
// Key and child are borrowed only for the callback. The callback must not
// mutate the source object or free the borrowed child wrapper.
using VjJsonEntryCallback = bool (*)(void* context, const char* key, size_t key_length,
                                    const VjJsonValue* child);
bool vj_json_object_visit_impl(const VjJsonValue* object, void* context,
                               VjJsonEntryCallback callback);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_add_string)(VjJsonValue* object, const char* key, const char* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_add_string_n)(VjJsonValue* object, const char* key,
                                                      const char* value, size_t length);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_add_integer)(VjJsonValue* object, const char* key, int64_t value);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_add_number)(VjJsonValue* object, const char* key, double value);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_add_null)(VjJsonValue* object, const char* key);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_add_bool)(VjJsonValue* object, const char* key, bool value);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_object_add_object)(VjJsonValue* object, const char* key);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_object_add_array)(VjJsonValue* object, const char* key);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_object_get)(const VjJsonValue* object, const char* key);
const char* VJ_JSON_STDLIB_IMPL(vj_json_object_get_string)(const VjJsonValue* object, const char* key);
size_t VJ_JSON_STDLIB_IMPL(vj_json_object_get_string_length)(const VjJsonValue* object, const char* key);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_has)(const VjJsonValue* object, const char* key);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_remove)(VjJsonValue* object, const char* key);
size_t VJ_JSON_STDLIB_IMPL(vj_json_object_size)(const VjJsonValue* object);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_object_key_at)(const VjJsonValue* object, size_t index);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_key_view)(const VjJsonValue* object, size_t index,
                                                  const char** key, size_t* key_length);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_copy_scalar_entry)(VjJsonValue* target,
                                                           const VjJsonValue* source,
                                                           size_t index);
using VjJsonWriteCallback = bool (*)(void* context, const char* data, size_t length);
bool VJ_JSON_STDLIB_IMPL(vj_json_object_write_entry)(const VjJsonValue* source,
                                                     size_t index, void* context,
                                                     VjJsonWriteCallback callback);
bool VJ_JSON_STDLIB_IMPL(vj_json_write_value)(const VjJsonValue* value,
                                              void* context,
                                              VjJsonWriteCallback callback);
bool VJ_JSON_STDLIB_IMPL(vj_json_write_string)(const char* value, size_t length,
                                               void* context,
                                               VjJsonWriteCallback callback);
VjJsonType VJ_JSON_STDLIB_IMPL(vj_json_type)(const VjJsonValue* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_is_null)(const VjJsonValue* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_is_bool)(const VjJsonValue* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_is_number)(const VjJsonValue* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_is_string)(const VjJsonValue* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_is_array)(const VjJsonValue* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_is_object)(const VjJsonValue* value);
bool VJ_JSON_STDLIB_IMPL(vj_json_get_bool)(const VjJsonValue* value);
double VJ_JSON_STDLIB_IMPL(vj_json_get_number)(const VjJsonValue* value);
const char* VJ_JSON_STDLIB_IMPL(vj_json_get_string)(const VjJsonValue* value);
size_t VJ_JSON_STDLIB_IMPL(vj_json_get_string_length)(const VjJsonValue* value);
char* VJ_JSON_STDLIB_IMPL(vj_json_stringify)(const VjJsonValue* value);
char* VJ_JSON_STDLIB_IMPL(vj_json_stringify_n)(const VjJsonValue* value, size_t* length);
char* VJ_JSON_STDLIB_IMPL(vj_json_stringify_pretty)(const VjJsonValue* value, int indent);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_get_path)(const VjJsonValue* root, const char* path);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_clone)(const VjJsonValue* value);
VjJsonValue* VJ_JSON_STDLIB_IMPL(vj_json_merge_values)(const VjJsonValue* base, const VjJsonValue* override_value);
bool VJ_JSON_STDLIB_IMPL(vj_json_equals)(const VjJsonValue* a, const VjJsonValue* b);

#undef VJ_JSON_STDLIB_IMPL

} // namespace vj::stdlib
