/** @file vj_native_path_interop.cpp */
#include "vj/runtime/vj_native_path_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
VjNativeString* vj_native_path_normalize(const VjNativeString* path) {
    return vj::runtime::path_normalize_impl(path);
}

VjNativeString* vj_native_path_dirname(const VjNativeString* path) {
    return vj::runtime::path_dirname_impl(path);
}

VjNativeString* vj_native_path_basename(const VjNativeString* path) {
    return vj::runtime::path_basename_impl(path);
}

VjNativeString* vj_native_path_stem(const VjNativeString* path) {
    return vj::runtime::path_stem_impl(path);
}

VjNativeString* vj_native_path_join(const VjNativeString* base, const VjNativeString* path) {
    return vj::runtime::path_join_impl(base, path);
}

VjNativeString* vj_native_path_relative(const VjNativeString* base, const VjNativeString* target) {
    return vj::runtime::path_relative_impl(base, target);
}

VjNativeString* vj_native_path_extension(const VjNativeString* path) {
    return vj::runtime::path_extension_impl(path);
}

VjNativeString* vj_native_path_validate(const VjNativeString* path) {
    return vj::runtime::path_validate_impl(path);
}

VjNativeString* vj_native_path_with_extension(const VjNativeString* path,
                                              const VjNativeString* extension) {
    return vj::runtime::path_with_extension_impl(path, extension);
}

bool vj_native_path_is_absolute(const VjNativeString* path) {
    return vj::runtime::path_is_absolute_impl(path);
}

bool vj_native_path_is_relative(const VjNativeString* path) {
    return vj::runtime::path_is_relative_impl(path);
}

bool vj_native_path_has_extension(const VjNativeString* path, const VjNativeString* extension) {
    return vj::runtime::path_has_extension_impl(path, extension);
}

bool vj_native_path_equals(const VjNativeString* path, const VjNativeString* other) {
    return vj::runtime::path_equals_impl(path, other);
}

bool vj_native_path_starts_with(const VjNativeString* path, const VjNativeString* prefix) {
    return vj::runtime::path_starts_with_impl(path, prefix);
}

VjNativeString* vj_native_path_resolve_within(const VjNativeString* root, const VjNativeString* child) {
    return vj::runtime::path_resolve_within_impl(root, child);
}

VjNativeString* vj_native_path_resolve_symlinks(const VjNativeString* path) {
    return vj::runtime::path_resolve_symlinks_impl(path);
}
}
