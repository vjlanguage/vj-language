/** @file vj_native_regex_interop.cpp */
#include "vj/runtime/vj_native_regex_impl.hpp"
#include "runtime/vj_native_runtime.hpp"

extern "C" {
int64_t vj_regex_new(const VjNativeString* pattern, int64_t flags) {
    return vj::runtime::regex_new_impl(pattern, flags);
}

bool vj_regex_test(int64_t handle, const VjNativeString* input) {
    return vj::runtime::regex_test_impl(handle, input);
}

bool vj_regex_free(int64_t handle) {
    return vj::runtime::regex_free_impl(handle);
}

VjNativeString* vj_regex_match(int64_t handle, const VjNativeString* input) {
    return vj::runtime::regex_match_impl(handle, input);
}

int64_t vj_regex_find_all(int64_t handle, const VjNativeString* input) {
    return vj::runtime::regex_find_all_impl(handle, input);
}

VjNativeString* vj_regex_replace(int64_t handle, const VjNativeString* input,
                                 const VjNativeString* replacement) {
    return vj::runtime::regex_replace_impl(handle, input, replacement);
}

VjNativeString* vj_regex_replace_all(int64_t handle, const VjNativeString* input,
                                     const VjNativeString* replacement) {
    return vj::runtime::regex_replace_all_impl(handle, input, replacement);
}

int64_t vj_regex_split(int64_t handle, const VjNativeString* input) {
    return vj::runtime::regex_split_impl(handle, input);
}
}
