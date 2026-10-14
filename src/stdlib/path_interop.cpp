#include "vj/path_stdlib_impl.hpp"

extern "C" {

#define VJ_PATH_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }

VJ_PATH_FACADE(char*, vj_lexical_path_join, (char* buffer, size_t size, const char* base, const char* path), (buffer, size, base, path))
VJ_PATH_FACADE(char*, vj_lexical_path_normalize, (char* buffer, size_t size, const char* path), (buffer, size, path))
VJ_PATH_FACADE(char*, vj_lexical_path_absolute, (char* buffer, size_t size, const char* path), (buffer, size, path))
VJ_PATH_FACADE(char*, vj_lexical_path_relative, (char* buffer, size_t size, const char* base, const char* target), (buffer, size, base, target))
VJ_PATH_FACADE(char*, vj_lexical_path_dirname, (char* buffer, size_t size, const char* path), (buffer, size, path))
VJ_PATH_FACADE(char*, vj_lexical_path_basename, (char* buffer, size_t size, const char* path), (buffer, size, path))
VJ_PATH_FACADE(const char*, vj_lexical_path_extension, (const char* path), (path))
VJ_PATH_FACADE(char*, vj_lexical_path_stem, (char* buffer, size_t size, const char* path), (buffer, size, path))
VJ_PATH_FACADE(char*, vj_lexical_path_with_extension, (char* buffer, size_t size, const char* path, const char* extension), (buffer, size, path, extension))
VJ_PATH_FACADE(bool, vj_lexical_path_is_absolute, (const char* path), (path))
VJ_PATH_FACADE(bool, vj_lexical_path_is_relative, (const char* path), (path))
VJ_PATH_FACADE(bool, vj_lexical_path_has_extension, (const char* path, const char* extension), (path, extension))
VJ_PATH_FACADE(bool, vj_lexical_path_equals, (const char* path, const char* other), (path, other))
VJ_PATH_FACADE(bool, vj_lexical_path_starts_with, (const char* path, const char* prefix), (path, prefix))
VJ_PATH_FACADE(char*, vj_path_resolve_symlinks, (char* buffer, size_t size, const char* path), (buffer, size, path))
VJ_PATH_FACADE(char*, vj_path_resolve_within, (char* buffer, size_t size, const char* root, const char* child), (buffer, size, root, child))

}

#undef VJ_PATH_FACADE
