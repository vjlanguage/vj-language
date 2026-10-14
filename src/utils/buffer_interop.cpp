// Stage 9 ownership warning: this is a non-canonical C ABI bridge. Check the
// VJ Language C++ source-layer root cause in the owning C++ buffer implementation first;
// only edit this file when the exported bridge contract itself is broken.
// Compatibility-maintained only: keep this bridge synchronized with the
// canonical owner when ABI forwarding changes, but do not land primary
// behavior fixes here.

#include "vj/utils/buffer.hpp"
#include "vj/buffer.hpp"
#include <cstddef>

#include <cstdarg>

Buffer* buffer_create(void) {
    return vj::utils::buffer_create_impl();
}

Buffer* buffer_create_with_capacity(size_t capacity) {
    return vj::utils::buffer_create_with_capacity_impl(capacity);
}

void buffer_destroy(Buffer* buf) {
    vj::utils::buffer_destroy_impl(buf);
}

void buffer_append(Buffer* buf, const char* str) {
    vj::utils::buffer_append_impl(buf, str);
}

void buffer_append_char(Buffer* buf, char c) {
    vj::utils::buffer_append_char_impl(buf, c);
}

void buffer_append_length(Buffer* buf, const char* str, size_t length) {
    vj::utils::buffer_append_length_impl(buf, str, length);
}

void buffer_append_format(Buffer* buf, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj::utils::buffer_vappend_format_impl(buf, format, args);
    va_end(args);
}

const char* buffer_cstr(const Buffer* buf) {
    return vj::utils::buffer_cstr_impl(buf);
}

char* buffer_to_string(Buffer* buf) {
    return vj::utils::buffer_to_string_impl(buf);
}

size_t buffer_length(const Buffer* buf) {
    return vj::utils::buffer_length_impl(buf);
}

void buffer_clear(Buffer* buf) {
    vj::utils::buffer_clear_impl(buf);
}

bool buffer_is_empty(const Buffer* buf) {
    return vj::utils::buffer_is_empty_impl(buf);
}

void buffer_reserve(Buffer* buf, size_t capacity) {
    vj::utils::buffer_reserve_impl(buf, capacity);
}
