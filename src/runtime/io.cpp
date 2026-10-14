/**
 * @file io.cpp
 * @brief I/O operations implementation
 */

#include "vj/runtime/io_impl.hpp"

#include "../utils/vj_alloc.hpp"

#include "vj/io.hpp"

#include <cstdarg>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define mkdir(path, mode) _mkdir(path)
#endif

namespace vj::runtime {

namespace {

VjFile g_stdin_file = {};
VjFile g_stdout_file = {};
VjFile g_stderr_file = {};
bool g_streams_initialized = false;

bool file_seek_64(FILE* file, int64_t offset, int origin) {
#ifdef _WIN32
    return _fseeki64(file, offset, origin) == 0;
#else
    return fseeko(file, static_cast<off_t>(offset), origin) == 0;
#endif
}

int64_t file_tell_64(FILE* file) {
#ifdef _WIN32
    return static_cast<int64_t>(_ftelli64(file));
#else
    return static_cast<int64_t>(ftello(file));
#endif
}

void init_standard_streams(void) {
    if (g_streams_initialized) return;

    g_stdin_file.handle = stdin;
    g_stdin_file.path = const_cast<char*>("<stdin>");
    g_stdin_file.mode = VJ_FILE_READ;
    g_stdin_file.is_open = true;

    g_stdout_file.handle = stdout;
    g_stdout_file.path = const_cast<char*>("<stdout>");
    g_stdout_file.mode = VJ_FILE_WRITE;
    g_stdout_file.is_open = true;

    g_stderr_file.handle = stderr;
    g_stderr_file.path = const_cast<char*>("<stderr>");
    g_stderr_file.mode = VJ_FILE_WRITE;
    g_stderr_file.is_open = true;

    g_streams_initialized = true;
}

const char* mode_to_string(VjFileMode mode) {
    const unsigned flags = static_cast<unsigned>(mode);
    bool const read = (flags & VJ_FILE_READ) != 0U;
    bool const write = (flags & VJ_FILE_WRITE) != 0U;
    bool const append = (flags & VJ_FILE_APPEND) != 0U;
    bool const binary = (flags & VJ_FILE_BINARY) != 0U;

    if (append) {
        if (read) return binary ? "a+b" : "a+";
        return binary ? "ab" : "a";
    }
    if (write && read) {
        if (flags & VJ_FILE_CREATE) {
            return binary ? "w+b" : "w+";
        }
        return binary ? "r+b" : "r+";
    }
    if (write) {
        return binary ? "wb" : "w";
    }
    return binary ? "rb" : "r";
}

}  // namespace

VjFile* stdin_impl(void) {
    init_standard_streams();
    return &g_stdin_file;
}

VjFile* stdout_impl(void) {
    init_standard_streams();
    return &g_stdout_file;
}

VjFile* stderr_impl(void) {
    init_standard_streams();
    return &g_stderr_file;
}

VjFile* file_open_impl(const char* path, VjFileMode mode) {
    if (!path) return nullptr;

    VjFile* file = static_cast<VjFile*>(vj_heap_calloc(1, sizeof(VjFile)));
    if (!file) return nullptr;

    file->handle = fopen(path, mode_to_string(mode));
    if (!file->handle) {
        file->error_code = errno;
        vj_heap_free(file);
        return nullptr;
    }

    file->path = vj_heap_strdup(path);
    file->mode = mode;
    file->is_open = true;
    file->is_eof = false;
    file->error_code = 0;

    return file;
}

void file_close_impl(VjFile* file) {
    if (!file) return;

    if (file == &g_stdin_file || file == &g_stdout_file || file == &g_stderr_file) {
        return;
    }

    if (file->handle) {
        fclose(file->handle);
        file->handle = nullptr;
    }

    if (file->path) {
        vj_heap_free(file->path);
    }

    file->is_open = false;
    vj_heap_free(file);
}

int64_t file_read_impl(VjFile* file, void* buffer, size_t size) {
    if (!file || !file->is_open || !buffer) return -1;

    size_t const bytes = fread(buffer, 1, size, file->handle);

    if (bytes == 0) {
        if (feof(file->handle)) {
            file->is_eof = true;
        } else if (ferror(file->handle)) {
            file->error_code = errno;
            return -1;
        }
    }

    return static_cast<int64_t>(bytes);
}

int64_t file_read_line_impl(VjFile* file, char* buffer, size_t max_len) {
    if (!file || !file->is_open || !buffer || max_len == 0) return -1;

    if (fgets(buffer, static_cast<int>(max_len), file->handle) == nullptr) {
        if (feof(file->handle)) {
            file->is_eof = true;
        } else {
            file->error_code = errno;
        }
        return -1;
    }

    size_t len = strlen(buffer);

    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[--len] = '\0';
    }
    if (len > 0 && buffer[len - 1] == '\r') {
        buffer[--len] = '\0';
    }

    return static_cast<int64_t>(len);
}

char* file_read_all_impl(const char* path, size_t* out_size) {
    VjFile* file = file_open_impl(path, static_cast<VjFileMode>(VJ_FILE_READ | VJ_FILE_BINARY));
    if (!file) return nullptr;

    if (!file_seek_64(file->handle, 0, SEEK_END)) {
        file_close_impl(file);
        return nullptr;
    }
    int64_t const size = file_tell_64(file->handle);
    if (!file_seek_64(file->handle, 0, SEEK_SET)) {
        file_close_impl(file);
        return nullptr;
    }

    if (size < 0) {
        file_close_impl(file);
        return nullptr;
    }

    char* buffer = static_cast<char*>(vj_heap_alloc(static_cast<size_t>(size) + 1));
    if (!buffer) {
        file_close_impl(file);
        return nullptr;
    }

    size_t const bytes = fread(buffer, 1, static_cast<size_t>(size), file->handle);
    buffer[bytes] = '\0';

    if (out_size) {
        *out_size = bytes;
    }

    file_close_impl(file);
    return buffer;
}

int64_t file_write_impl(VjFile* file, const void* data, size_t size) {
    if (!file || !file->is_open || !data) return -1;

    size_t const bytes = fwrite(data, 1, size, file->handle);

    if (bytes < size && ferror(file->handle)) {
        file->error_code = errno;
        return -1;
    }

    return static_cast<int64_t>(bytes);
}

int64_t file_write_string_impl(VjFile* file, const char* str) {
    if (!str) return 0;
    return file_write_impl(file, str, strlen(str));
}

bool file_flush_impl(VjFile* file) {
    if (!file || !file->is_open) return false;
    return fflush(file->handle) == 0;
}

bool file_seek_impl(VjFile* file, int64_t offset, VjSeekOrigin origin) {
    if (!file || !file->is_open) return false;

    int whence;
    switch (origin) {
        case VJ_SEEK_SET: whence = SEEK_SET; break;
        case VJ_SEEK_CUR: whence = SEEK_CUR; break;
        case VJ_SEEK_END: whence = SEEK_END; break;
        default: return false;
    }

    if (!file_seek_64(file->handle, offset, whence)) {
        file->error_code = errno;
        return false;
    }

    file->is_eof = false;
    return true;
}

int64_t file_tell_impl(VjFile* file) {
    if (!file || !file->is_open) return -1;

    int64_t const pos = file_tell_64(file->handle);
    if (pos < 0) {
        file->error_code = errno;
    }
    return pos;
}

int64_t file_size_impl(VjFile* file) {
    if (!file || !file->is_open) return -1;

    int64_t const current = file_tell_64(file->handle);
    if (current < 0) return -1;

    if (!file_seek_64(file->handle, 0, SEEK_END)) return -1;
    int64_t const size = file_tell_64(file->handle);
    if (!file_seek_64(file->handle, current, SEEK_SET)) return -1;

    return size;
}

bool file_eof_impl(VjFile* file) {
    if (!file || !file->is_open) return true;
    return file->is_eof || (feof(file->handle) != 0);
}

bool file_exists_impl(const char* path) {
    if (!path) return false;

    struct stat st;
    return stat(path, &st) == 0;
}

bool is_directory_impl(const char* path) {
    if (!path) return false;

    struct stat st;
    if (stat(path, &st) != 0) return false;

    return S_ISDIR(st.st_mode);
}

bool mkdir_impl(const char* path) {
    if (!path) return false;

#ifdef _WIN32
    return _mkdir(path) == 0 || errno == EEXIST;
#else
    return mkdir(path, 0755) == 0 || errno == EEXIST;
#endif
}

bool remove_impl(const char* path) {
    if (!path) return false;
    return remove(path) == 0;
}

bool rename_impl(const char* old_path, const char* new_path) {
    if (!old_path || !new_path) return false;
    return rename(old_path, new_path) == 0;
}

void print_impl(const char* format, va_list args) {
    vprintf(format, args);
}

void println_impl(const char* format, va_list args) {
    vprintf(format, args);
    printf("\n");
}

void eprint_impl(const char* format, va_list args) {
    vfprintf(stderr, format, args);
}

int64_t read_line_impl(char* buffer, size_t max_len) {
    if (!buffer || max_len == 0) return -1;

    if (fgets(buffer, static_cast<int>(max_len), stdin) == nullptr) {
        return -1;
    }

    size_t len = strlen(buffer);

    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[--len] = '\0';
    }

    return static_cast<int64_t>(len);
}

int getchar_impl(void) {
    return getchar();
}

}  // namespace vj::runtime
