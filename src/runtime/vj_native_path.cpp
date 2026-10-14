/** @file vj_native_path.cpp */
#include "vj/runtime/vj_native_path_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/path_stdlib_impl.hpp"

#include <cstring>

#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

namespace {

constexpr size_t kNativePathMax = 4096;

bool path_input_valid(const VjNativeString* path) {
    return (path != nullptr) && path->length >= 0 && path->length < static_cast<int64_t>(kNativePathMax) &&
           std::strlen(path->chars) == static_cast<size_t>(path->length);
}

VjNativeString* path_buffer_result(char* (*operation)(char*, size_t, const char*),
                                   const VjNativeString* path) {
    if (!path_input_valid(path)) {
        return native_make_string_impl("", 0);
    }
    char buffer[kNativePathMax];
    char const* result = operation(buffer, sizeof(buffer), path->chars);
    return result ? native_make_string_cstr_impl(result) : native_make_string_impl("", 0);
}

}  // namespace

VjNativeString* path_normalize_impl(const VjNativeString* path) {
    return path_buffer_result(vj::stdlib::vj_lexical_path_normalize_impl, path);
}

VjNativeString* path_dirname_impl(const VjNativeString* path) {
    return path_buffer_result(vj::stdlib::vj_lexical_path_dirname_impl, path);
}

VjNativeString* path_basename_impl(const VjNativeString* path) {
    return path_buffer_result(vj::stdlib::vj_lexical_path_basename_impl, path);
}

VjNativeString* path_stem_impl(const VjNativeString* path) {
    return path_buffer_result(vj::stdlib::vj_lexical_path_stem_impl, path);
}

VjNativeString* path_join_impl(const VjNativeString* base, const VjNativeString* path) {
    if (!path_input_valid(base) || !path_input_valid(path)) {
        return native_make_string_impl("", 0);
    }
    char buffer[kNativePathMax];
    return vj::stdlib::vj_lexical_path_join_impl(buffer, sizeof(buffer), base->chars, path->chars)
               ? native_make_string_cstr_impl(buffer)
               : native_make_string_impl("", 0);
}

VjNativeString* path_relative_impl(const VjNativeString* base, const VjNativeString* target) {
    if (!path_input_valid(base) || !path_input_valid(target)) {
        return native_make_string_impl("", 0);
    }
    char buffer[kNativePathMax];
    return vj::stdlib::vj_lexical_path_relative_impl(buffer, sizeof(buffer), base->chars, target->chars)
               ? native_make_string_cstr_impl(buffer)
               : native_make_string_impl("", 0);
}

VjNativeString* path_extension_impl(const VjNativeString* path) {
    return path_input_valid(path) ? native_make_string_cstr_impl(vj::stdlib::vj_lexical_path_extension_impl(path->chars))
                                  : native_make_string_impl("", 0);
}

VjNativeString* path_validate_impl(const VjNativeString* path) {
    if (!path || std::strlen(path->chars) != static_cast<size_t>(path->length)) {
        return native_make_string_cstr_impl("invalidPath");
    }
    if (path->length >= static_cast<int64_t>(kNativePathMax)) {
        return native_make_string_cstr_impl("tooLarge");
    }
    return native_make_string_cstr_impl("ok");
}

VjNativeString* path_with_extension_impl(const VjNativeString* path, const VjNativeString* extension) {
    if (!path_input_valid(path) || !path_input_valid(extension)) {
        return native_make_string_impl("", 0);
    }
    char buffer[kNativePathMax];
    return vj::stdlib::vj_lexical_path_with_extension_impl(buffer, sizeof(buffer), path->chars, extension->chars)
               ? native_make_string_cstr_impl(buffer)
               : native_make_string_impl("", 0);
}

bool path_is_absolute_impl(const VjNativeString* path) {
    return path_input_valid(path) && vj::stdlib::vj_lexical_path_is_absolute_impl(path->chars);
}

bool path_is_relative_impl(const VjNativeString* path) {
    return path_input_valid(path) && vj::stdlib::vj_lexical_path_is_relative_impl(path->chars);
}

bool path_has_extension_impl(const VjNativeString* path, const VjNativeString* extension) {
    return path_input_valid(path) && path_input_valid(extension) &&
           vj::stdlib::vj_lexical_path_has_extension_impl(path->chars, extension->chars);
}

bool path_equals_impl(const VjNativeString* path, const VjNativeString* other) {
    return path_input_valid(path) && path_input_valid(other) &&
           vj::stdlib::vj_lexical_path_equals_impl(path->chars, other->chars);
}

bool path_starts_with_impl(const VjNativeString* path, const VjNativeString* prefix) {
    return path_input_valid(path) && path_input_valid(prefix) &&
           vj::stdlib::vj_lexical_path_starts_with_impl(path->chars, prefix->chars);
}

VjNativeString* path_resolve_within_impl(const VjNativeString* root, const VjNativeString* child) {
    if (!path_input_valid(root) || !path_input_valid(child)) {
        return native_make_string_impl("", 0);
    }
    char buffer[kNativePathMax];
    return vj::stdlib::vj_path_resolve_within_impl(buffer, sizeof(buffer), root->chars, child->chars)
               ? native_make_string_cstr_impl(buffer)
               : native_make_string_impl("", 0);
}

VjNativeString* path_resolve_symlinks_impl(const VjNativeString* path) {
    if (!path_input_valid(path)) {
        return native_make_string_impl("", 0);
    }
    char buffer[kNativePathMax];
    return vj::stdlib::vj_path_resolve_symlinks_impl(buffer, sizeof(buffer), path->chars)
               ? native_make_string_cstr_impl(buffer)
               : native_make_string_impl("", 0);
}

}  // namespace vj::runtime
