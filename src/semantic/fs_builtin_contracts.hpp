#ifndef VJ_FS_BUILTIN_CONTRACTS_H
#define VJ_FS_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

#include <string_view>

// Filesystem existence checks synchronously consult the host filesystem. The
// remaining filesystem rows stay conservatively unknown until their ownership
// and blocking boundaries are audited independently.
inline constexpr VJFunctionEffectMask vj_fs_builtin_function_effect(
    std::string_view name) noexcept {
    if (name == "_fs_exists" || name == "_fs_exists_checked" || name == "_fs_read_file" ||
        name == "_fs_read_checked" || name == "_fs_read_chunk" ||
        name == "_fs_read_chunk_checked" ||
        name == "_fs_read_dir_next" || name == "_fs_read_dir" ||
        name == "_fs_list_dir_checked") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_read_async" || name == "_fs_write_async" ||
        name == "_fs_list_dir_async") {
        return VJ_FUNCTION_EFFECT_ASYNC | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_write_file" || name == "_fs_write_checked" ||
        name == "_fs_append_file" || name == "_fs_write_chunk" ||
        name == "_fs_write_chunk_checked" || name == "_fs_flush_handle" ||
        name == "_fs_flush_handle_checked" || name == "_fs_seek" ||
        name == "_fs_seek_checked" || name == "_fs_append_file_checked" ||
        name == "_fs_remove" || name == "_fs_delete_checked" || name == "_fs_mkdir" ||
        name == "_fs_mkdir_all" || name == "_fs_mkdir_all_checked") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_open" || name == "_fs_open_checked") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    if (name == "_fs_open_dir" || name == "_fs_open_dir_checked") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE |
               VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    if (name == "_fs_tell" || name == "_fs_tell_checked") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_eof" || name == "_fs_eof_checked") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_is_open" || name == "_fs_is_open_checked") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_is_file_handle" || name == "_fs_is_file_handle_checked") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_is_dir_handle" || name == "_fs_is_dir_handle_checked") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_permissions" || name == "_fs_permissions_checked") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_set_permissions" || name == "_fs_set_permissions_checked") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_temp_file" || name == "_fs_temp_file_checked") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    if (name == "_fs_temp_dir" || name == "_fs_temp_dir_checked") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    if (name == "_fs_temp_path") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (name == "_fs_close_handle" || name == "_fs_close_handle_checked") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#define VJ_FS_BUILTIN_CONTRACTS(X)                                                                           \
    X("_fs_open", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,                  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_open_checked", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_open_dir", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_open_dir_checked", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_close_handle", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_close_handle_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_read_chunk", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_read_chunk_checked", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_write_chunk", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_write_chunk_checked", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_flush_handle", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_flush_handle_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_seek", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                      \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_seek_checked", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_tell", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_tell_checked", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_eof", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_eof_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_open_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_open", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,                   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_file_handle_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_file_handle", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_dir_handle_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_dir_handle", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_read_dir_next", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_read_file", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_read_async", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_write_async", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_list_dir_async", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_read_dir", VJ_BUILTIN_RET_STRING_ARRAY, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_write_file", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_append_file", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_append_file_checked", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_exists", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_exists_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_mkdir", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_remove", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_file", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_dir", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_file_size", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_file_size_checked", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_last_modified", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_last_modified_checked", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_file_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_is_dir_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_copy_file_checked", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_copy_file", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_rename_checked", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_rename", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_absolute_path", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_script_dir", VJ_BUILTIN_RET_STRING, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_script_file", VJ_BUILTIN_RET_STRING, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_cwd", VJ_BUILTIN_RET_STRING, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_fs_chdir", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                  \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_mkdir_all", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_permissions", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_set_permissions", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_temp_file", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_temp_dir", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_temp_path", VJ_BUILTIN_RET_STRING, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_read_checked", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_write_checked", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_list_dir_checked", VJ_BUILTIN_RET_STRING_ARRAY, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_mkdir_all_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_delete_checked", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_permissions_checked", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_set_permissions_checked", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_temp_file_checked", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_fs_temp_dir_checked", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)

#define VJ_FS_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5) \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 }, \
      VJBuiltinContractEffect::Unknown, vj_fs_builtin_function_effect(name) },

static const VJBuiltinContractSpec vj_fs_builtin_contracts[] = {
    VJ_FS_BUILTIN_CONTRACTS(VJ_FS_BUILTIN_SPEC_ENTRY)
};

#undef VJ_FS_BUILTIN_SPEC_ENTRY

static const size_t vj_fs_builtin_contract_count =
    sizeof(vj_fs_builtin_contracts) / sizeof(vj_fs_builtin_contracts[0]);

#endif
