#ifndef VJ_JSON_BUILTIN_CONTRACTS_H
#define VJ_JSON_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

#define VJ_JSON_BUILTIN_CONTRACTS(X)                                                                         \
    X("_json_parse", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_stringify", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_pretty", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_is_valid", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_get", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_get_int", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_set", VJ_BUILTIN_RET_STRING, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,             \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_has", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_keys", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_values", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_remove", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_length", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_type", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_merge", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_get", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_push", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_set", VJ_BUILTIN_RET_STRING, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_parse_value", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_clone_value", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_merge_value", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_stringify_value", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_new_value", VJ_BUILTIN_RET_OBJECT, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_static_object_new", VJ_BUILTIN_RET_OBJECT, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_json_as_object", VJ_BUILTIN_RET_OBJECT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_new_value", VJ_BUILTIN_RET_OBJECT, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_value_type", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_node_type", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_text_value", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_set_value", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,     \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_static_object_set", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,  \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_json_static_object_set_string", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY,                    \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                    \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                            \
    X("_json_static_object_set_array", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY,                    \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_NATIVE_HANDLE,          \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                            \
    X("_json_object_get_value", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_get_string", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_get_text", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_get_text_insensitive", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY,                \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                    \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                            \
    X("_json_object_get_string_default", VJ_BUILTIN_RET_STRING, 3, VJ_BUILTIN_PARAM_ANY,                  \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                           \
    X("_json_object_get_int", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_get_int_pair_default", VJ_BUILTIN_RET_INT, 4, VJ_BUILTIN_PARAM_ANY,                  \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                   \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                          \
    X("_json_object_get_bool", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_get_object", VJ_BUILTIN_RET_OBJECT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_get_array", VJ_BUILTIN_RET_ANY_ARRAY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_keys_value", VJ_BUILTIN_RET_STRING_ARRAY, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_key_count", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_has_value", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_object_remove_value", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_push_value", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_get_value", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_get_string", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_get_int", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_get_bool", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_get_object", VJ_BUILTIN_RET_OBJECT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_get_array", VJ_BUILTIN_RET_ANY_ARRAY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_set_value", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_length_value", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_array_slice_value", VJ_BUILTIN_RET_ANY, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_get_value_path", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_get_string_path", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_get_int_path", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_get_bool_path", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_get_object_path", VJ_BUILTIN_RET_OBJECT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_json_get_array_path", VJ_BUILTIN_RET_ANY_ARRAY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

#define VJ_JSON_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5) \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 } },

static const VJBuiltinContractSpec vj_json_builtin_contracts[] = {
    VJ_JSON_BUILTIN_CONTRACTS(VJ_JSON_BUILTIN_SPEC_ENTRY)
};

#undef VJ_JSON_BUILTIN_SPEC_ENTRY

static const size_t vj_json_builtin_contract_count =
    sizeof(vj_json_builtin_contracts) / sizeof(vj_json_builtin_contracts[0]);

#endif
