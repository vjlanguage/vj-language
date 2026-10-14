#pragma once

#include <stdbool.h>
#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

VjNativeString* path_normalize_impl(const VjNativeString* path);
VjNativeString* path_dirname_impl(const VjNativeString* path);
VjNativeString* path_basename_impl(const VjNativeString* path);
VjNativeString* path_stem_impl(const VjNativeString* path);
VjNativeString* path_join_impl(const VjNativeString* base, const VjNativeString* path);
VjNativeString* path_relative_impl(const VjNativeString* base, const VjNativeString* target);
VjNativeString* path_extension_impl(const VjNativeString* path);
VjNativeString* path_validate_impl(const VjNativeString* path);
VjNativeString* path_with_extension_impl(const VjNativeString* path, const VjNativeString* extension);
bool path_is_absolute_impl(const VjNativeString* path);
bool path_is_relative_impl(const VjNativeString* path);
bool path_has_extension_impl(const VjNativeString* path, const VjNativeString* extension);
bool path_equals_impl(const VjNativeString* path, const VjNativeString* other);
bool path_starts_with_impl(const VjNativeString* path, const VjNativeString* prefix);
VjNativeString* path_resolve_within_impl(const VjNativeString* root, const VjNativeString* child);
VjNativeString* path_resolve_symlinks_impl(const VjNativeString* path);

}  // namespace vj::runtime
