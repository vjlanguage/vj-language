// String buffer implementation for vjlanguage

#ifndef VJ_BUFFER_HPP
#define VJ_BUFFER_HPP

#include <stddef.h>
#include <stdbool.h>

struct Buffer {
    char* data;
    size_t length;
    size_t capacity;
};

/*
 * Ownership (B2-MEM-01):
 * - `buffer_create*` returns a caller-owned handle; `buffer_destroy` is required.
 * - `buffer_cstr` borrows internal storage valid until the next mutating call or destroy.
 * - `buffer_to_string` transfers a heap copy to the caller and destroys the buffer.
 * - Append inputs are borrowed for the duration of the call only.
 */

// Create and destroy
Buffer* buffer_create(void);
Buffer* buffer_create_with_capacity(size_t capacity);
void buffer_destroy(Buffer* buf);

// Append operations
void buffer_append(Buffer* buf, const char* str);
void buffer_append_char(Buffer* buf, char c);
void buffer_append_length(Buffer* buf, const char* str, size_t length);
void buffer_append_format(Buffer* buf, const char* format, ...);

// String operations
const char* buffer_cstr(const Buffer* buf);
char* buffer_to_string(Buffer* buf);
size_t buffer_length(const Buffer* buf);
void buffer_clear(Buffer* buf);

// Utility
bool buffer_is_empty(const Buffer* buf);
void buffer_reserve(Buffer* buf, size_t capacity);

#endif // VJ_BUFFER_H
