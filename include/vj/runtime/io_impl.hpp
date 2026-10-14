#pragma once
/**
 * @file io_impl.hpp
 * @brief C++20 runtime I/O implementation hooks.
 *
 * Backing implementation in `src/runtime/io.cpp`; C callers use `io_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>

#include "vj/io.hpp"

namespace vj::runtime {

VjFile* stdin_impl(void);
VjFile* stdout_impl(void);
VjFile* stderr_impl(void);
VjFile* file_open_impl(const char* path, VjFileMode mode);
void file_close_impl(VjFile* file);
int64_t file_read_impl(VjFile* file, void* buffer, size_t size);
int64_t file_read_line_impl(VjFile* file, char* buffer, size_t max_len);
char* file_read_all_impl(const char* path, size_t* out_size);
int64_t file_write_impl(VjFile* file, const void* data, size_t size);
int64_t file_write_string_impl(VjFile* file, const char* str);
bool file_flush_impl(VjFile* file);
bool file_seek_impl(VjFile* file, int64_t offset, VjSeekOrigin origin);
int64_t file_tell_impl(VjFile* file);
int64_t file_size_impl(VjFile* file);
bool file_eof_impl(VjFile* file);
bool file_exists_impl(const char* path);
bool is_directory_impl(const char* path);
bool mkdir_impl(const char* path);
bool remove_impl(const char* path);
bool rename_impl(const char* old_path, const char* new_path);
void print_impl(const char* format, va_list args);
void println_impl(const char* format, va_list args);
void eprint_impl(const char* format, va_list args);
int64_t read_line_impl(char* buffer, size_t max_len);
int getchar_impl(void);

}  // namespace vj::runtime
