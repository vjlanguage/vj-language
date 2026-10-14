#pragma once

#include <cstddef>

namespace vj::stdlib {

char* vj_lexical_path_join_impl(char* buffer, size_t size, const char* base, const char* path);
char* vj_lexical_path_normalize_impl(char* buffer, size_t size, const char* path);
char* vj_lexical_path_absolute_impl(char* buffer, size_t size, const char* path);
char* vj_lexical_path_relative_impl(char* buffer, size_t size, const char* base, const char* target);
char* vj_lexical_path_dirname_impl(char* buffer, size_t size, const char* path);
char* vj_lexical_path_basename_impl(char* buffer, size_t size, const char* path);
const char* vj_lexical_path_extension_impl(const char* path);
char* vj_lexical_path_stem_impl(char* buffer, size_t size, const char* path);
char* vj_lexical_path_with_extension_impl(char* buffer, size_t size, const char* path, const char* extension);
bool vj_lexical_path_is_absolute_impl(const char* path);
bool vj_lexical_path_is_relative_impl(const char* path);
bool vj_lexical_path_has_extension_impl(const char* path, const char* extension);
bool vj_lexical_path_equals_impl(const char* path, const char* other);
bool vj_lexical_path_starts_with_impl(const char* path, const char* prefix);
char* vj_path_resolve_symlinks_impl(char* buffer, size_t size, const char* path);
char* vj_path_resolve_within_impl(char* buffer, size_t size, const char* root, const char* child);

} // namespace vj::stdlib
