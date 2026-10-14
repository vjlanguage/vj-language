#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct VjNativeString;
struct VjObj;

namespace vj::runtime {

bool native_register_bytes_object_impl(::VjObj* object);
bool native_is_registered_bytes_object_impl(const ::VjObj* object);

int64_t bytes_from_string_impl(const VjNativeString* text);
int64_t bytes_from_raw_impl(const uint8_t* data, size_t length);
int64_t bytes_from_base64_impl(const VjNativeString* text);
int64_t bytes_from_hex_impl(const VjNativeString* text);
int64_t bytes_alloc_impl(int64_t length);
int64_t crypto_random_bytes_native_impl(int64_t length);
int64_t bytes_len_impl(int64_t handle);
bool bytes_is_bytes_impl(int64_t handle);
int64_t bytes_get_impl(int64_t handle, int64_t index);
bool bytes_set_impl(int64_t handle, int64_t index, int64_t byte_val);
int64_t bytes_slice_impl(int64_t handle, int64_t start, int64_t end);
int64_t bytes_concat_impl(int64_t left, int64_t right);
bool bytes_equals_impl(int64_t left, int64_t right);
VjNativeString* bytes_to_string_impl(int64_t handle);
VjNativeString* bytes_to_base64_impl(int64_t handle);
VjNativeString* bytes_to_hex_impl(int64_t handle);

}  // namespace vj::runtime
