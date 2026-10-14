/**
 * @file io_interop.cpp
 * @brief C ABI bridge for the C++20 runtime I/O implementation.
 */

#include "vj/runtime/io_impl.hpp"

#include "vj/io.hpp"

#include <cstdarg>

VjFile* vj_stdin(void) {
    return vj::runtime::stdin_impl();
}

VjFile* vj_stdout(void) {
    return vj::runtime::stdout_impl();
}

VjFile* vj_stderr(void) {
    return vj::runtime::stderr_impl();
}

VjFile* vj_file_open(const char* path, VjFileMode mode) {
    return vj::runtime::file_open_impl(path, mode);
}

void vj_file_close(VjFile* file) {
    vj::runtime::file_close_impl(file);
}

int64_t vj_file_read(VjFile* file, void* buffer, size_t size) {
    return vj::runtime::file_read_impl(file, buffer, size);
}

int64_t vj_file_read_line(VjFile* file, char* buffer, size_t max_len) {
    return vj::runtime::file_read_line_impl(file, buffer, max_len);
}

char* vj_file_read_all(const char* path, size_t* out_size) {
    return vj::runtime::file_read_all_impl(path, out_size);
}

int64_t vj_file_write(VjFile* file, const void* data, size_t size) {
    return vj::runtime::file_write_impl(file, data, size);
}

int64_t vj_file_write_string(VjFile* file, const char* str) {
    return vj::runtime::file_write_string_impl(file, str);
}

bool vj_file_flush(VjFile* file) {
    return vj::runtime::file_flush_impl(file);
}

bool vj_file_seek(VjFile* file, int64_t offset, VjSeekOrigin origin) {
    return vj::runtime::file_seek_impl(file, offset, origin);
}

int64_t vj_file_tell(VjFile* file) {
    return vj::runtime::file_tell_impl(file);
}

int64_t vj_file_size(VjFile* file) {
    return vj::runtime::file_size_impl(file);
}

bool vj_file_eof(VjFile* file) {
    return vj::runtime::file_eof_impl(file);
}

bool vj_file_exists(const char* path) {
    return vj::runtime::file_exists_impl(path);
}

bool vj_is_directory(const char* path) {
    return vj::runtime::is_directory_impl(path);
}

bool vj_mkdir(const char* path) {
    return vj::runtime::mkdir_impl(path);
}

bool vj_remove(const char* path) {
    return vj::runtime::remove_impl(path);
}

bool vj_rename(const char* old_path, const char* new_path) {
    return vj::runtime::rename_impl(old_path, new_path);
}

void vj_print(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj::runtime::print_impl(format, args);
    va_end(args);
}

void vj_println(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj::runtime::println_impl(format, args);
    va_end(args);
}

void vj_eprint(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj::runtime::eprint_impl(format, args);
    va_end(args);
}

int64_t vj_read_line(char* buffer, size_t max_len) {
    return vj::runtime::read_line_impl(buffer, max_len);
}

int vj_getchar(void) {
    return vj::runtime::getchar_impl();
}
