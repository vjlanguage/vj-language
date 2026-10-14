/** @file vj_native_bytes_interop.cpp */
#include "vj/runtime/vj_native_bytes_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
int64_t vj_bytes_from_string(const VjNativeString* text) {
    return vj::runtime::bytes_from_string_impl(text);
}

int64_t vj_bytes_from_base64(const VjNativeString* text) {
    return vj::runtime::bytes_from_base64_impl(text);
}

int64_t vj_bytes_from_hex(const VjNativeString* text) {
    return vj::runtime::bytes_from_hex_impl(text);
}

int64_t vj_bytes_alloc(int64_t length) {
    return vj::runtime::bytes_alloc_impl(length);
}

int64_t vj_crypto_random_bytes_native(int64_t length) {
    return vj::runtime::crypto_random_bytes_native_impl(length);
}

int64_t vj_bytes_len(int64_t handle) {
    return vj::runtime::bytes_len_impl(handle);
}

bool vj_bytes_is_bytes(int64_t handle) {
    return vj::runtime::bytes_is_bytes_impl(handle);
}

int64_t vj_bytes_get(int64_t handle, int64_t index) {
    return vj::runtime::bytes_get_impl(handle, index);
}

bool vj_bytes_set(int64_t handle, int64_t index, int64_t byte_val) {
    return vj::runtime::bytes_set_impl(handle, index, byte_val);
}

int64_t vj_bytes_slice(int64_t handle, int64_t start, int64_t end) {
    return vj::runtime::bytes_slice_impl(handle, start, end);
}

int64_t vj_bytes_concat(int64_t left, int64_t right) {
    return vj::runtime::bytes_concat_impl(left, right);
}

bool vj_bytes_equals(int64_t left, int64_t right) {
    return vj::runtime::bytes_equals_impl(left, right);
}

VjNativeString* vj_bytes_to_string(int64_t handle) {
    return vj::runtime::bytes_to_string_impl(handle);
}

VjNativeString* vj_bytes_to_base64(int64_t handle) {
    return vj::runtime::bytes_to_base64_impl(handle);
}

VjNativeString* vj_bytes_to_hex(int64_t handle) {
    return vj::runtime::bytes_to_hex_impl(handle);
}
}
