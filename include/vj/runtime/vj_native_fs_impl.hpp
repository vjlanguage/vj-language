#pragma once

#include <stdbool.h>
#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

int64_t fs_open_impl(const VjNativeString* path, const VjNativeString* mode);
int64_t fs_open_checked_impl(const VjNativeString* path, const VjNativeString* mode);
int64_t fs_open_dir_impl(const VjNativeString* path);
int64_t fs_open_dir_checked_impl(const VjNativeString* path);
bool fs_close_handle_impl(int64_t handle);
int64_t fs_close_handle_checked_impl(int64_t handle);
VjNativeString* fs_read_chunk_impl(int64_t handle, int64_t max_bytes);
VjNativeString* fs_read_chunk_checked_impl(int64_t handle, int64_t max_bytes);
int64_t fs_write_chunk_impl(int64_t handle, const VjNativeString* content);
int64_t fs_write_chunk_checked_impl(int64_t handle, const VjNativeString* content);
bool fs_flush_handle_impl(int64_t handle);
bool fs_flush_handle_checked_impl(int64_t handle);
bool fs_seek_impl(int64_t handle, int64_t offset, const VjNativeString* origin);
bool fs_seek_checked_impl(int64_t handle, int64_t offset, const VjNativeString* origin);
int64_t fs_tell_impl(int64_t handle);
int64_t fs_tell_checked_impl(int64_t handle);
bool fs_eof_impl(int64_t handle);
bool fs_eof_checked_impl(int64_t handle);
bool fs_is_open_checked_impl(int64_t handle);
bool fs_is_open_impl(int64_t handle);
bool fs_is_file_handle_checked_impl(int64_t handle);
bool fs_is_file_handle_impl(int64_t handle);
bool fs_is_dir_handle_checked_impl(int64_t handle);
bool fs_is_dir_handle_impl(int64_t handle);
VjNativeString* fs_read_dir_next_impl(int64_t handle);
VjNativeString* fs_read_file_impl(const VjNativeString* path);
int64_t fs_read_async_impl(const VjNativeString* path);
int64_t fs_write_async_impl(const VjNativeString* path, const VjNativeString* content);
int64_t fs_list_dir_async_impl(const VjNativeString* path);
int64_t fs_read_dir_impl(const VjNativeString* path);
int64_t fs_write_file_impl(const VjNativeString* path, const VjNativeString* content);
int64_t fs_append_file_impl(const VjNativeString* path, const VjNativeString* content);
int64_t fs_append_file_checked_impl(const VjNativeString* path, const VjNativeString* content);
int64_t fs_exists_impl(const VjNativeString* path);
int64_t fs_exists_checked_impl(const VjNativeString* path);
int64_t fs_mkdir_impl(const VjNativeString* path);
int64_t fs_mkdir_all_impl(const VjNativeString* path);
int64_t fs_permissions_impl(const VjNativeString* path);
int64_t fs_set_permissions_impl(const VjNativeString* path, int64_t mode);
VjNativeString* fs_temp_path_impl(void);
VjNativeString* fs_temp_file_impl(const VjNativeString* prefix, const VjNativeString* suffix);
VjNativeString* fs_temp_dir_impl(const VjNativeString* prefix);
VjNativeString* fs_read_checked_impl(const VjNativeString* path);
int64_t fs_write_checked_impl(const VjNativeString* path, const VjNativeString* content);
int64_t fs_list_dir_checked_impl(const VjNativeString* path);
int64_t fs_mkdir_all_checked_impl(const VjNativeString* path);
int64_t fs_delete_checked_impl(const VjNativeString* path);
int64_t fs_permissions_checked_impl(const VjNativeString* path);
int64_t fs_set_permissions_checked_impl(const VjNativeString* path, int64_t mode);
VjNativeString* fs_temp_file_checked_impl(const VjNativeString* prefix, const VjNativeString* suffix);
VjNativeString* fs_temp_dir_checked_impl(const VjNativeString* prefix);
int64_t fs_remove_impl(const VjNativeString* path);
int64_t fs_is_file_impl(const VjNativeString* path);
int64_t fs_is_dir_impl(const VjNativeString* path);
int64_t fs_file_size_impl(const VjNativeString* path);
int64_t fs_file_size_checked_impl(const VjNativeString* path);
int64_t fs_last_modified_impl(const VjNativeString* path);
int64_t fs_last_modified_checked_impl(const VjNativeString* path);
int64_t fs_is_file_checked_impl(const VjNativeString* path);
int64_t fs_is_dir_checked_impl(const VjNativeString* path);
int64_t fs_copy_file_impl(const VjNativeString* src, const VjNativeString* dst);
int64_t fs_copy_file_checked_impl(const VjNativeString* src, const VjNativeString* dst);
int64_t fs_rename_impl(const VjNativeString* old_path, const VjNativeString* new_path);
int64_t fs_rename_checked_impl(const VjNativeString* old_path, const VjNativeString* new_path);
VjNativeString* fs_absolute_path_impl(const VjNativeString* path);
void fs_set_script_path_impl(const char* path);
VjNativeString* fs_script_file_impl(void);
VjNativeString* fs_script_dir_impl(void);

}  // namespace vj::runtime
