#include "vj/path.hpp"
#include "vj/path_legacy_impl.hpp"
#include <stdarg.h>

#define VJ_PATH_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_PATH_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_PATH_FACADE(char*, vj_path_join, (char* b, size_t n, const char* a, const char* p), (b, n, a, p))
VJ_PATH_FACADE(char*, vj_path_normalize, (char* b, size_t n, const char* p), (b, n, p))
VJ_PATH_FACADE(char*, vj_path_absolute, (char* b, size_t n, const char* p), (b, n, p))
VJ_PATH_FACADE(char*, vj_path_relative, (char* b, size_t n, const char* a, const char* t), (b, n, a, t))
VJ_PATH_FACADE(char*, vj_path_dirname, (char* b, size_t n, const char* p), (b, n, p))
VJ_PATH_FACADE(char*, vj_path_basename, (char* b, size_t n, const char* p), (b, n, p))
VJ_PATH_FACADE(const char*, vj_path_extension, (const char* p), (p))
VJ_PATH_FACADE(char*, vj_path_stem, (char* b, size_t n, const char* p), (b, n, p))
VJ_PATH_FACADE(char*, vj_path_with_extension, (char* b, size_t n, const char* p, const char* e), (b, n, p, e))
VJ_PATH_FACADE(bool, vj_path_is_absolute, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_path_is_relative, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_path_has_extension, (const char* p, const char* e), (p, e))
VJ_PATH_FACADE(bool, vj_path_equals, (const char* a, const char* b), (a, b))
VJ_PATH_FACADE(bool, vj_path_starts_with, (const char* p, const char* x), (p, x))
VJ_PATH_FACADE(bool, vj_path_exists, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_path_is_file, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_path_is_dir, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_path_is_symlink, (const char* p), (p))
VJ_PATH_FACADE(VjFileType, vj_path_type, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_file_info, (const char* p, VjFileInfo* i), (p, i))
VJ_PATH_FACADE(ssize_t, vj_file_size, (const char* p), (p))
VJ_PATH_FACADE(time_t, vj_file_mtime, (const char* p), (p))
VJ_PATH_FACADE(char*, vj_file_read, (const char* p, size_t* n), (p, n))
VJ_PATH_FACADE(char*, vj_file_read_text, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_file_write, (const char* p, const void* d, size_t n), (p, d, n))
VJ_PATH_FACADE(bool, vj_file_write_text, (const char* p, const char* t), (p, t))
VJ_PATH_FACADE(bool, vj_file_append, (const char* p, const void* d, size_t n), (p, d, n))
VJ_PATH_FACADE(bool, vj_file_append_text, (const char* p, const char* t), (p, t))
VJ_PATH_FACADE(bool, vj_file_copy, (const char* a, const char* b), (a, b))
VJ_PATH_FACADE(bool, vj_file_move, (const char* a, const char* b), (a, b))
VJ_PATH_FACADE(bool, vj_file_delete, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_file_touch, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_dir_create, (const char* p, bool r), (p, r))
VJ_PATH_FACADE(bool, vj_mkdir_p, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_dir_delete, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_dir_delete_recursive, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_dir_list, (const char* p, VjDirEntry** e, size_t* n), (p, e, n))
VJ_PATH_VOID_FACADE(vj_dir_list_free, (VjDirEntry* e, size_t n), (e, n))
VJ_PATH_FACADE(bool, vj_dir_walk, (const char* p, VjWalkCallback* c, void* u, const VjWalkOptions* o), (p, c, u, o))
VJ_PATH_FACADE(bool, vj_glob_match, (const char* p, const char* x), (p, x))
VJ_PATH_FACADE(bool, vj_glob, (const char* p, char*** m, size_t* n), (p, m, n))
VJ_PATH_VOID_FACADE(vj_glob_free, (char** m, size_t n), (m, n))
VJ_PATH_FACADE(int, vj_temp_file, (char* b, size_t n, const char* p, const char* s), (b, n, p, s))
VJ_PATH_FACADE(char*, vj_temp_dir, (char* b, size_t n, const char* p), (b, n, p))
VJ_PATH_FACADE(const char*, vj_temp_path, (void), ())
VJ_PATH_FACADE(char*, vj_getcwd, (char* b, size_t n), (b, n))
VJ_PATH_FACADE(bool, vj_chdir, (const char* p), (p))
VJ_PATH_FACADE(const char*, vj_home_dir, (void), ())
VJ_PATH_FACADE(char*, vj_path_expand_home, (char* b, size_t n, const char* p), (b, n, p))
VJ_PATH_FACADE(bool, vj_path_readable, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_path_writable, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_path_executable, (const char* p), (p))
VJ_PATH_FACADE(bool, vj_chmod, (const char* p, mode_t m), (p, m))

char* vj_path_join_v(char* b, size_t n, const char* first, ...) {
    va_list args;
    va_start(args, first);
    char* result = vj::stdlib::vj_path_join_v_list_impl(b, n, first, args);
    va_end(args);
    return result;

#undef VJ_PATH_FACADE
#undef VJ_PATH_VOID_FACADE

}
