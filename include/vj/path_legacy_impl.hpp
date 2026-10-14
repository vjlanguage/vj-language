#pragma once

#include "vj/path.hpp"
#include <stdarg.h>

namespace vj::stdlib {

char* vj_path_join_impl(char*, size_t, const char*, const char*);
char* vj_path_join_v_impl(char*, size_t, const char*, ...);
char* vj_path_join_v_list_impl(char*, size_t, const char*, va_list);
char* vj_path_normalize_impl(char*, size_t, const char*);
char* vj_path_absolute_impl(char*, size_t, const char*);
char* vj_path_relative_impl(char*, size_t, const char*, const char*);
char* vj_path_dirname_impl(char*, size_t, const char*);
char* vj_path_basename_impl(char*, size_t, const char*);
const char* vj_path_extension_impl(const char*);
char* vj_path_stem_impl(char*, size_t, const char*);
char* vj_path_with_extension_impl(char*, size_t, const char*, const char*);
bool vj_path_is_absolute_impl(const char*);
bool vj_path_is_relative_impl(const char*);
bool vj_path_has_extension_impl(const char*, const char*);
bool vj_path_equals_impl(const char*, const char*);
bool vj_path_starts_with_impl(const char*, const char*);
bool vj_path_exists_impl(const char*);
bool vj_path_is_file_impl(const char*);
bool vj_path_is_dir_impl(const char*);
bool vj_path_is_symlink_impl(const char*);
VjFileType vj_path_type_impl(const char*);
bool vj_file_info_impl(const char*, VjFileInfo*);
ssize_t vj_file_size_impl(const char*);
time_t vj_file_mtime_impl(const char*);
char* vj_file_read_impl(const char*, size_t*);
char* vj_file_read_text_impl(const char*);
bool vj_file_write_impl(const char*, const void*, size_t);
bool vj_file_write_text_impl(const char*, const char*);
bool vj_file_append_impl(const char*, const void*, size_t);
bool vj_file_append_text_impl(const char*, const char*);
bool vj_file_copy_impl(const char*, const char*);
bool vj_file_move_impl(const char*, const char*);
bool vj_file_delete_impl(const char*);
bool vj_file_touch_impl(const char*);
bool vj_dir_create_impl(const char*, bool);
bool vj_mkdir_p_impl(const char*);
bool vj_dir_delete_impl(const char*);
bool vj_dir_delete_recursive_impl(const char*);
bool vj_dir_list_impl(const char*, VjDirEntry**, size_t*);
void vj_dir_list_free_impl(VjDirEntry*, size_t);
bool vj_dir_walk_impl(const char*, VjWalkCallback, void*, const VjWalkOptions*);
bool vj_glob_match_impl(const char*, const char*);
bool vj_glob_impl(const char*, char***, size_t*);
void vj_glob_free_impl(char**, size_t);
int vj_temp_file_impl(char*, size_t, const char*, const char*);
char* vj_temp_dir_impl(char*, size_t, const char*);
const char* vj_temp_path_impl(void);
char* vj_getcwd_impl(char*, size_t);
bool vj_chdir_impl(const char*);
const char* vj_home_dir_impl(void);
char* vj_path_expand_home_impl(char*, size_t, const char*);
bool vj_path_readable_impl(const char*);
bool vj_path_writable_impl(const char*);
bool vj_path_executable_impl(const char*);
bool vj_chmod_impl(const char*, mode_t);

} // namespace vj::stdlib
