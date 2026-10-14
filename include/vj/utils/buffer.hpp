#pragma once
/**
 * @file buffer.hpp
 * @brief C++20 growable string buffer hooks.
 *
 * @namespace vj::utils
 * @see buffer_interop.cpp
 */

#include "vj/buffer.hpp"

#include <cstdarg>
#include <cstddef>

namespace vj::utils {

/** Typed C++ backing store for the legacy `Buffer` C header. */
class StringBuffer;

StringBuffer* buffer_storage(Buffer* buf);
const StringBuffer* buffer_storage(const Buffer* buf);

Buffer* buffer_create_impl(void);
Buffer* buffer_create_with_capacity_impl(size_t capacity);
void buffer_destroy_impl(Buffer* buf);
void buffer_append_impl(Buffer* buf, const char* str);
void buffer_append_char_impl(Buffer* buf, char c);
void buffer_append_length_impl(Buffer* buf, const char* str, size_t length);
void buffer_vappend_format_impl(Buffer* buf, const char* format, va_list args);
void buffer_append_format_impl(Buffer* buf, const char* format, ...);
const char* buffer_cstr_impl(const Buffer* buf);
char* buffer_to_string_impl(Buffer* buf);
size_t buffer_length_impl(const Buffer* buf);
void buffer_clear_impl(Buffer* buf);
bool buffer_is_empty_impl(const Buffer* buf);
void buffer_reserve_impl(Buffer* buf, size_t capacity);

}  // namespace vj::utils
