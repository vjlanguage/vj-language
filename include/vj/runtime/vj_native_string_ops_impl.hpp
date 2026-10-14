#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

VjNativeString* string_concat_impl(const VjNativeString* left, const VjNativeString* right);
VjNativeString* string_char_at_impl(const VjNativeString* string, int64_t index);
VjNativeString* string_substring_impl(const VjNativeString* string, int64_t start, int64_t end);
int64_t string_index_of_impl(const VjNativeString* haystack, const VjNativeString* needle);
VjNativeString* string_to_upper_impl(const VjNativeString* string);
VjNativeString* string_to_lower_impl(const VjNativeString* string);
VjNativeString* string_trim_impl(const VjNativeString* string);
bool string_starts_with_impl(const VjNativeString* string, const VjNativeString* prefix);
bool string_ends_with_impl(const VjNativeString* string, const VjNativeString* suffix);
bool string_contains_impl(const VjNativeString* haystack, const VjNativeString* needle);
VjNativeString* string_replace_impl(const VjNativeString* string, const VjNativeString* old_sub,
                                    const VjNativeString* new_sub);
VjNativeString* string_normalize_impl(const VjNativeString* string, const VjNativeString* form);
int64_t string_split_impl(const VjNativeString* string, const VjNativeString* delimiter);

}  // namespace vj::runtime
