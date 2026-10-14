#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

int64_t regex_new_impl(const VjNativeString* pattern, int64_t flags);
bool regex_test_impl(int64_t handle, const VjNativeString* input);
bool regex_free_impl(int64_t handle);
VjNativeString* regex_match_impl(int64_t handle, const VjNativeString* input);
int64_t regex_find_all_impl(int64_t handle, const VjNativeString* input);
VjNativeString* regex_replace_impl(int64_t handle, const VjNativeString* input,
                                     const VjNativeString* replacement);
VjNativeString* regex_replace_all_impl(int64_t handle, const VjNativeString* input,
                                       const VjNativeString* replacement);
int64_t regex_split_impl(int64_t handle, const VjNativeString* input);

}  // namespace vj::runtime
