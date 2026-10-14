/** @file vj_native_string_ops_interop.cpp */
#include "vj/runtime/vj_native_string_ops_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
VjNativeString* vj_string_concat_parts(int64_t array_bits) {
    return vj::runtime::native_string_concat_parts_impl(array_bits);
}

VjNativeString* vj_string_concat(const VjNativeString* left, const VjNativeString* right) {
    return vj::runtime::string_concat_impl(left, right);
}

VjNativeString* vj_string_char_at(const VjNativeString* string, int64_t index) {
    return vj::runtime::string_char_at_impl(string, index);
}

VjNativeString* vj_string_substring(const VjNativeString* string, int64_t start, int64_t end) {
    return vj::runtime::string_substring_impl(string, start, end);
}

int64_t vj_string_index_of(const VjNativeString* haystack, const VjNativeString* needle) {
    return vj::runtime::string_index_of_impl(haystack, needle);
}

VjNativeString* vj_string_to_upper(const VjNativeString* string) {
    return vj::runtime::string_to_upper_impl(string);
}

VjNativeString* vj_string_to_lower(const VjNativeString* string) {
    return vj::runtime::string_to_lower_impl(string);
}

VjNativeString* vj_string_trim(const VjNativeString* string) {
    return vj::runtime::string_trim_impl(string);
}

bool vj_string_starts_with(const VjNativeString* string, const VjNativeString* prefix) {
    return vj::runtime::string_starts_with_impl(string, prefix);
}

bool vj_string_ends_with(const VjNativeString* string, const VjNativeString* suffix) {
    return vj::runtime::string_ends_with_impl(string, suffix);
}

bool vj_string_contains(const VjNativeString* haystack, const VjNativeString* needle) {
    return vj::runtime::string_contains_impl(haystack, needle);
}

VjNativeString* vj_string_replace(const VjNativeString* string, const VjNativeString* old_sub,
                                  const VjNativeString* new_sub) {
    return vj::runtime::string_replace_impl(string, old_sub, new_sub);
}

VjNativeString* vj_string_normalize(const VjNativeString* string, const VjNativeString* form) {
    return vj::runtime::string_normalize_impl(string, form);
}

int64_t vj_string_split(const VjNativeString* string, const VjNativeString* delimiter) {
    return vj::runtime::string_split_impl(string, delimiter);
}
}
