/** @file vj_native_fs_interop.cpp */
#include "vj/runtime/vj_native_fs_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
int64_t vj_fs_open(const VjNativeString* path, const VjNativeString* mode) {
    return vj::runtime::fs_open_impl(path, mode);
}

int64_t vj_fs_open_checked(const VjNativeString* path, const VjNativeString* mode) {
    return vj::runtime::fs_open_checked_impl(path, mode);
}

int64_t vj_fs_open_dir(const VjNativeString* path) {
    return vj::runtime::fs_open_dir_impl(path);
}

int64_t vj_fs_open_dir_checked(const VjNativeString* path) {
    return vj::runtime::fs_open_dir_checked_impl(path);
}

bool vj_fs_close_handle(int64_t handle) {
    return vj::runtime::fs_close_handle_impl(handle);
}

int64_t vj_fs_close_handle_checked(int64_t handle) {
    return vj::runtime::fs_close_handle_checked_impl(handle);
}

VjNativeString* vj_fs_read_chunk(int64_t handle, int64_t max_bytes) {
    return vj::runtime::fs_read_chunk_impl(handle, max_bytes);
}

VjNativeString* vj_fs_read_chunk_checked(int64_t handle, int64_t max_bytes) {
    return vj::runtime::fs_read_chunk_checked_impl(handle, max_bytes);
}

int64_t vj_fs_write_chunk(int64_t handle, const VjNativeString* content) {
    return vj::runtime::fs_write_chunk_impl(handle, content);
}

int64_t vj_fs_write_chunk_checked(int64_t handle, const VjNativeString* content) {
    return vj::runtime::fs_write_chunk_checked_impl(handle, content);
}

bool vj_fs_flush_handle(int64_t handle) {
    return vj::runtime::fs_flush_handle_impl(handle);
}

bool vj_fs_flush_handle_checked(int64_t handle) {
    return vj::runtime::fs_flush_handle_checked_impl(handle);
}

bool vj_fs_seek(int64_t handle, int64_t offset, const VjNativeString* origin) {
    return vj::runtime::fs_seek_impl(handle, offset, origin);
}

bool vj_fs_seek_checked(int64_t handle, int64_t offset, const VjNativeString* origin) {
    return vj::runtime::fs_seek_checked_impl(handle, offset, origin);
}

int64_t vj_fs_tell(int64_t handle) {
    return vj::runtime::fs_tell_impl(handle);
}

int64_t vj_fs_tell_checked(int64_t handle) {
    return vj::runtime::fs_tell_checked_impl(handle);
}

bool vj_fs_eof(int64_t handle) {
    return vj::runtime::fs_eof_impl(handle);
}

bool vj_fs_eof_checked(int64_t handle) {
    return vj::runtime::fs_eof_checked_impl(handle);
}

bool vj_fs_is_open_checked(int64_t handle) {
    return vj::runtime::fs_is_open_checked_impl(handle);
}

bool vj_fs_is_open(int64_t handle) {
    return vj::runtime::fs_is_open_impl(handle);
}

bool vj_fs_is_file_handle_checked(int64_t handle) {
    return vj::runtime::fs_is_file_handle_checked_impl(handle);
}

bool vj_fs_is_file_handle(int64_t handle) {
    return vj::runtime::fs_is_file_handle_impl(handle);
}

bool vj_fs_is_dir_handle_checked(int64_t handle) {
    return vj::runtime::fs_is_dir_handle_checked_impl(handle);
}

bool vj_fs_is_dir_handle(int64_t handle) {
    return vj::runtime::fs_is_dir_handle_impl(handle);
}

VjNativeString* vj_fs_read_dir_next(int64_t handle) {
    return vj::runtime::fs_read_dir_next_impl(handle);
}

VjNativeString* vj_fs_read_file(const VjNativeString* path) {
    return vj::runtime::fs_read_file_impl(path);
}

int64_t vj_fs_read_async(const VjNativeString* path) {
    return vj::runtime::fs_read_async_impl(path);
}

int64_t vj_fs_write_async(const VjNativeString* path, const VjNativeString* content) {
    return vj::runtime::fs_write_async_impl(path, content);
}

int64_t vj_fs_list_dir_async(const VjNativeString* path) {
    return vj::runtime::fs_list_dir_async_impl(path);
}

int64_t vj_fs_read_dir(const VjNativeString* path) {
    return vj::runtime::fs_read_dir_impl(path);
}

int64_t vj_fs_write_file(const VjNativeString* path, const VjNativeString* content) {
    return vj::runtime::fs_write_file_impl(path, content);
}

int64_t vj_fs_append_file(const VjNativeString* path, const VjNativeString* content) {
    return vj::runtime::fs_append_file_impl(path, content);
}

int64_t vj_fs_append_file_checked(const VjNativeString* path, const VjNativeString* content) {
    return vj::runtime::fs_append_file_checked_impl(path, content);
}

int64_t vj_fs_exists(const VjNativeString* path) {
    return vj::runtime::fs_exists_impl(path);
}

int64_t vj_fs_exists_checked(const VjNativeString* path) {
    return vj::runtime::fs_exists_checked_impl(path);
}

int64_t vj_fs_mkdir(const VjNativeString* path) {
    return vj::runtime::fs_mkdir_impl(path);
}

int64_t vj_fs_mkdir_all(const VjNativeString* path) {
    return vj::runtime::fs_mkdir_all_impl(path);
}

int64_t vj_fs_permissions(const VjNativeString* path) {
    return vj::runtime::fs_permissions_impl(path);
}

int64_t vj_fs_set_permissions(const VjNativeString* path, int64_t mode) {
    return vj::runtime::fs_set_permissions_impl(path, mode);
}

VjNativeString* vj_fs_temp_path(void) {
    return vj::runtime::fs_temp_path_impl();
}

VjNativeString* vj_fs_temp_file(const VjNativeString* prefix, const VjNativeString* suffix) {
    return vj::runtime::fs_temp_file_impl(prefix, suffix);
}

VjNativeString* vj_fs_temp_dir(const VjNativeString* prefix) {
    return vj::runtime::fs_temp_dir_impl(prefix);
}

VjNativeString* vj_fs_read_checked(const VjNativeString* path) {
    return vj::runtime::fs_read_checked_impl(path);
}

int64_t vj_fs_write_checked(const VjNativeString* path, const VjNativeString* content) {
    return vj::runtime::fs_write_checked_impl(path, content);
}

int64_t vj_fs_list_dir_checked(const VjNativeString* path) {
    return vj::runtime::fs_list_dir_checked_impl(path);
}

int64_t vj_fs_mkdir_all_checked(const VjNativeString* path) {
    return vj::runtime::fs_mkdir_all_checked_impl(path);
}

int64_t vj_fs_delete_checked(const VjNativeString* path) {
    return vj::runtime::fs_delete_checked_impl(path);
}

int64_t vj_fs_permissions_checked(const VjNativeString* path) {
    return vj::runtime::fs_permissions_checked_impl(path);
}

int64_t vj_fs_set_permissions_checked(const VjNativeString* path, int64_t mode) {
    return vj::runtime::fs_set_permissions_checked_impl(path, mode);
}

VjNativeString* vj_fs_temp_file_checked(const VjNativeString* prefix, const VjNativeString* suffix) {
    return vj::runtime::fs_temp_file_checked_impl(prefix, suffix);
}

VjNativeString* vj_fs_temp_dir_checked(const VjNativeString* prefix) {
    return vj::runtime::fs_temp_dir_checked_impl(prefix);
}

int64_t vj_fs_remove(const VjNativeString* path) {
    return vj::runtime::fs_remove_impl(path);
}

int64_t vj_fs_is_file(const VjNativeString* path) {
    return vj::runtime::fs_is_file_impl(path);
}

int64_t vj_fs_is_dir(const VjNativeString* path) {
    return vj::runtime::fs_is_dir_impl(path);
}

int64_t vj_fs_file_size(const VjNativeString* path) {
    return vj::runtime::fs_file_size_impl(path);
}

int64_t vj_fs_file_size_checked(const VjNativeString* path) {
    return vj::runtime::fs_file_size_checked_impl(path);
}

int64_t vj_fs_last_modified(const VjNativeString* path) {
    return vj::runtime::fs_last_modified_impl(path);
}

int64_t vj_fs_last_modified_checked(const VjNativeString* path) {
    return vj::runtime::fs_last_modified_checked_impl(path);
}

int64_t vj_fs_is_file_checked(const VjNativeString* path) {
    return vj::runtime::fs_is_file_checked_impl(path);
}

int64_t vj_fs_is_dir_checked(const VjNativeString* path) {
    return vj::runtime::fs_is_dir_checked_impl(path);
}

int64_t vj_fs_copy_file(const VjNativeString* src, const VjNativeString* dst) {
    return vj::runtime::fs_copy_file_impl(src, dst);
}

int64_t vj_fs_copy_file_checked(const VjNativeString* src, const VjNativeString* dst) {
    return vj::runtime::fs_copy_file_checked_impl(src, dst);
}

int64_t vj_fs_rename(const VjNativeString* old_path, const VjNativeString* new_path) {
    return vj::runtime::fs_rename_impl(old_path, new_path);
}

int64_t vj_fs_rename_checked(const VjNativeString* old_path, const VjNativeString* new_path) {
    return vj::runtime::fs_rename_checked_impl(old_path, new_path);
}

VjNativeString* vj_fs_absolute_path(const VjNativeString* path) {
    return vj::runtime::fs_absolute_path_impl(path);
}

void vj_fs_set_script_path(const char* path) {
    vj::runtime::fs_set_script_path_impl(path);
}

VjNativeString* vj_fs_script_file(void) {
    return vj::runtime::fs_script_file_impl();
}

VjNativeString* vj_fs_script_dir(void) {
    return vj::runtime::fs_script_dir_impl();
}
}
