/** @file vj_native_fs.cpp */
#include "../utils/vj_alloc.hpp"
#include "vj/runtime/vj_native_fs_impl.hpp"
#include "vj/runtime/vj_native_fs_runtime_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/runtime/vj_native_collections_runtime_impl.hpp"
#include "vj/runtime/vj_native_task_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "stdlib/task_libuv.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <mutex>
#include <new>
#include <string>
#include <system_error>
#include <vector>

#include "runtime/fs_error_contract.hpp"
#include "runtime/fs_absolute_path.hpp"
#include "runtime/fs_create_directory.hpp"
#include "runtime/fs_exists_entry.hpp"
#include "runtime/fs_remove_entry.hpp"
#include "runtime/fs_write_entry.hpp"
#include "vj/runtime/native_resource_token.hpp"
#include "runtime/vj_native_runtime.hpp"

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <sys/stat.h>
#ifndef PATH_MAX
#define PATH_MAX MAX_PATH
#endif
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#else
#include <dirent.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace vj::runtime {

namespace {

enum class NativeFsHandleKind : uint8_t {
    FILE,
    DIRECTORY,
};

struct NativeFsHandleRecord {
    int64_t handle = 0;
    NativeFsHandleKind kind = NativeFsHandleKind::FILE;
    bool closed = false;
    FILE* file = nullptr;
#ifdef _WIN32
    HANDLE directory = INVALID_HANDLE_VALUE;
    WIN32_FIND_DATAA directory_entry{};
    bool directory_first_pending = false;
#else
    DIR* directory = nullptr;
#endif
};

// Native execution carries opaque resource values through the i64 ABI. Keep
// that ABI width, but make filesystem tokens self-identifying so a forged
// integer cannot be mistaken for a live resource from this or another domain.
static uint64_t g_native_fs_next_sequence = 1;

static uint8_t native_fs_token_kind(NativeFsHandleKind kind) {
    return kind == NativeFsHandleKind::FILE ? 1 : 2;
}

static int64_t native_fs_make_token(NativeFsHandleKind kind) {
    uint64_t sequence = g_native_fs_next_sequence++ &
                        VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK;
    if (sequence == 0) {
        sequence = g_native_fs_next_sequence++ &
                   VJ_NATIVE_RESOURCE_TOKEN_SEQUENCE_MASK;
    }
    return vj_native_resource_make_token(VjNativeResourceDomain::Filesystem,
                                         native_fs_token_kind(kind), sequence);
}

static std::mutex& native_fs_handle_mutex() {
    static auto* mutex = new std::mutex();
    return *mutex;
}

static std::vector<NativeFsHandleRecord*>& native_fs_handles() {
    static auto* handles = new std::vector<NativeFsHandleRecord*>();
    return *handles;
}

static NativeFsHandleRecord* native_fs_find_locked(int64_t handle) {
    if (!vj_native_resource_token_matches(handle,
                                          VjNativeResourceDomain::Filesystem)) {
        return nullptr;
    }
    for (NativeFsHandleRecord* record : native_fs_handles()) {
        if (record && record->handle == handle) return record;
    }
    return nullptr;
}

static int64_t native_fs_register(NativeFsHandleRecord* record) {
    if (!record) return 0;
    native_register_runtime_cleanup_impl();
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    record->handle = native_fs_make_token(record->kind);
    native_fs_handles().push_back(record);
    return record->handle;
}

static bool native_fs_string_valid(const VjNativeString* value) {
    return (value != nullptr) && value->length >= 0 &&
           fs_string_matches_length(value->chars, static_cast<size_t>(value->length));
}

static bool native_fs_path_valid(const VjNativeString* value) {
    return value && value->length > 0 &&
           fs_path_matches_length(value->chars, static_cast<size_t>(value->length));
}

static const char* native_fs_mode_string(const VjNativeString* value) {
    if (!native_fs_string_valid(value)) return nullptr;
    if (std::strcmp(value->chars, "r") == 0) return "rb";
    if (std::strcmp(value->chars, "w") == 0) return "wb";
    if (std::strcmp(value->chars, "a") == 0) return "ab";
    if (std::strcmp(value->chars, "r+") == 0) return "r+b";
    if (std::strcmp(value->chars, "w+") == 0) return "w+b";
    if (std::strcmp(value->chars, "a+") == 0) return "a+b";
    return nullptr;
}

static bool native_fs_seek_file(FILE* file, int64_t offset, int origin) {
    // NOLINTBEGIN(misc-include-cleaner)
#ifdef _WIN32
    return _fseeki64(file, offset, origin) == 0;
#else
    return fseeko(file, static_cast<off_t>(offset), origin) == 0;
#endif
}

static int64_t native_fs_tell_file(FILE* file) {
#ifdef _WIN32
    return static_cast<int64_t>(_ftelli64(file));
#else
    return static_cast<int64_t>(ftello(file));
#endif
}
// NOLINTEND(misc-include-cleaner)

static void native_fs_release_record(NativeFsHandleRecord* record) {
    if (!record || record->closed) return;
    record->closed = true;
    if (record->kind == NativeFsHandleKind::FILE) {
        FILE* file = record->file;
        record->file = nullptr;
        if (file) std::fclose(file);
        return;
    }
#ifdef _WIN32
    HANDLE directory = record->directory;
    record->directory = INVALID_HANDLE_VALUE;
    record->directory_first_pending = false;
    if (directory != INVALID_HANDLE_VALUE) FindClose(directory);
#else
    DIR* directory = record->directory;
    record->directory = nullptr;
    if (directory) closedir(directory);
#endif
}

}  // namespace

VjNativeString* string_clone_impl(const VjNativeString* s) {
    if (!s) return native_make_string_impl("", 0);
    return native_make_string_impl(s->chars, static_cast<size_t>(s->length));
}

int64_t box_owned_string_impl(VjNativeString* value) {
    int64_t const boxed = vj_box_string_value(value);
    vj_heap_free(value);
    return boxed;
}

bool reflect_fs_handle_exists_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    return native_fs_find_locked(handle) != nullptr;
}

void fs_handle_cleanup_impl(void) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    for (NativeFsHandleRecord* record : native_fs_handles()) {
        native_fs_release_record(record);
        delete record;
    }
    native_fs_handles().clear();
}

int64_t fs_open_impl(const VjNativeString* path, const VjNativeString* mode) {
    const char* native_mode = native_fs_mode_string(mode);
    if (!native_fs_path_valid(path) || !native_mode) return 0;
    FILE* file = std::fopen(path->chars, native_mode);
    if (!file) return 0;
    auto* record = new (std::nothrow) NativeFsHandleRecord();
    if (!record) {
        std::fclose(file);
        return 0;
    }
    record->kind = NativeFsHandleKind::FILE;
    record->file = file;
    return native_fs_register(record);
}

int64_t fs_open_dir_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) return 0;
    auto* record = new (std::nothrow) NativeFsHandleRecord();
    if (!record) return 0;
    record->kind = NativeFsHandleKind::DIRECTORY;
#ifdef _WIN32
    std::string pattern(path->chars, static_cast<size_t>(path->length));
    if (!pattern.empty() && pattern.back() != '\\' && pattern.back() != '/') pattern.push_back('\\');
    pattern.push_back('*');
    record->directory = FindFirstFileA(pattern.c_str(), &record->directory_entry);
    if (record->directory == INVALID_HANDLE_VALUE) {
        delete record;
        return 0;
    }
    record->directory_first_pending = true;
#else
    record->directory = opendir(path->chars);
    if (!record->directory) {
        delete record;
        return 0;
    }
#endif
    return native_fs_register(record);
}

bool fs_close_handle_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord* record = native_fs_find_locked(handle);
    if (!record) return false;
    if (record->closed) return true;
    native_fs_release_record(record);
    return true;
}

VjNativeString* fs_read_chunk_impl(int64_t handle, int64_t max_bytes) {
    if (max_bytes <= 0 ||
        static_cast<uint64_t>(max_bytes) > std::numeric_limits<size_t>::max() - 1) {
        return native_make_string_impl("", 0);
    }
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
        return native_make_string_impl("", 0);
    }
    size_t const size = static_cast<size_t>(max_bytes);
    char* buffer = static_cast<char*>(vj_heap_alloc(size));
    if (!buffer) return native_make_string_impl("", 0);
    size_t const count = std::fread(buffer, 1, size, record->file);
    VjNativeString* result =
        count == 0 ? native_make_string_impl("", 0) : native_make_string_impl(buffer, count);
    vj_heap_free(buffer);
    return result;
}

int64_t fs_write_chunk_impl(int64_t handle, const VjNativeString* content) {
    if (!content || content->length < 0 || !vj_native_string_data(content)) return -1;
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
        return -1;
    }
    size_t const size = static_cast<size_t>(content->length);
    size_t const written = std::fwrite(content->chars, 1, size, record->file);
    return written < size && std::ferror(record->file) ? -1 : static_cast<int64_t>(written);
}

bool fs_flush_handle_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    return (record != nullptr) && !record->closed && record->kind == NativeFsHandleKind::FILE &&
           (record->file != nullptr) && std::fflush(record->file) == 0;
}

bool fs_seek_impl(int64_t handle, int64_t offset, const VjNativeString* origin) {
    if (!native_fs_string_valid(origin)) return false;
    int whence;
    if (std::strcmp(origin->chars, "set") == 0) {
        whence = SEEK_SET;
    } else if (std::strcmp(origin->chars, "cur") == 0) {
        whence = SEEK_CUR;
    } else if (std::strcmp(origin->chars, "end") == 0) {
        whence = SEEK_END;
    } else {
        return false;
    }
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    return (record != nullptr) && !record->closed && record->kind == NativeFsHandleKind::FILE &&
           (record->file != nullptr) && native_fs_seek_file(record->file, offset, whence);
}

int64_t fs_tell_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
        return -1;
    }
    int64_t const position = native_fs_tell_file(record->file);
    return position < 0 ? -1 : position;
}

bool fs_eof_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    return (record != nullptr) && !record->closed && record->kind == NativeFsHandleKind::FILE &&
           (record->file != nullptr) && (std::feof(record->file) != 0);
}

bool fs_is_open_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    return (record != nullptr) && !record->closed;
}

bool fs_is_file_handle_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    return (record != nullptr) && record->kind == NativeFsHandleKind::FILE;
}

bool fs_is_dir_handle_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord const* record = native_fs_find_locked(handle);
    return (record != nullptr) && record->kind == NativeFsHandleKind::DIRECTORY;
}

// NOLINTBEGIN(misc-include-cleaner)
VjNativeString* fs_read_dir_next_impl(int64_t handle) {
    std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
    NativeFsHandleRecord* record = native_fs_find_locked(handle);
    if (!record || record->closed || record->kind != NativeFsHandleKind::DIRECTORY) {
        return native_make_string_impl("", 0);
    }
    while (true) {
        const char* name = nullptr;
#ifdef _WIN32
        if (record->directory == INVALID_HANDLE_VALUE) return native_make_string_impl("", 0);
        if (record->directory_first_pending) {
            record->directory_first_pending = false;
        } else if (!FindNextFileA(record->directory, &record->directory_entry)) {
            return native_make_string_impl("", 0);
        }
        name = record->directory_entry.cFileName;
#else
        if (!record->directory) return native_make_string_impl("", 0);
        // The owning runtime mutex is held for the complete directory-handle
        // operation, so this DIR stream is never concurrently advanced.
        // NOLINTNEXTLINE(concurrency-mt-unsafe)
        struct dirent* entry = readdir(record->directory);
        if (!entry) return native_make_string_impl("", 0);
        name = entry->d_name;
#endif
        if (std::strcmp(name, ".") != 0 && std::strcmp(name, "..") != 0) {
            return native_make_string_cstr_impl(name);
        }
    }
}

VjNativeString* fs_read_file_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        return native_make_string_impl("", 0);
    }
    FILE* f = fopen(path->chars, "rb");
    if (!f) return native_make_string_impl("", 0);
    if (!native_fs_seek_file(f, 0, SEEK_END)) {
        fclose(f);
        return native_make_string_impl("", 0);
    }
    int64_t const size = native_fs_tell_file(f);
    if (!native_fs_seek_file(f, 0, SEEK_SET)) {
        fclose(f);
        return native_make_string_impl("", 0);
    }
    if (size <= 0) { fclose(f); return native_make_string_impl("", 0); }
    if (static_cast<uint64_t>(size) > std::numeric_limits<size_t>::max() - 1) {
        fclose(f);
        return native_make_string_impl("", 0);
    }
    char* buf = (char*)vj_heap_alloc(static_cast<size_t>(size) + 1);
    if (!buf) {
        fclose(f);
        return native_make_string_impl("", 0);
    }
    size_t const read = fread(buf, 1, (size_t)size, f);
    buf[read] = '\0';
    fclose(f);
    VjNativeString* result = native_make_string_impl(buf, read);
    vj_heap_free(buf);
    return result;
}

struct NativeFsReadAsyncContext {
    std::string path;
    std::vector<char> contents;
};

struct NativeFsWriteAsyncContext {
    std::string path;
    std::string contents;
    bool success = false;
};

struct NativeFsListDirAsyncContext {
    std::string path;
    std::vector<std::string> names;
    bool success = false;
};

static bool native_fs_read_file_bytes(const std::string& path,
                                      std::vector<char>* contents) {
    if (!contents) return false;
    contents->clear();

    FILE* const file = std::fopen(path.c_str(), "rb");
    if (!file) return false;
    if (!native_fs_seek_file(file, 0, SEEK_END)) {
        std::fclose(file);
        return false;
    }
    int64_t const size = native_fs_tell_file(file);
    if (size < 0 || static_cast<uintmax_t>(size) > std::numeric_limits<size_t>::max() ||
        !native_fs_seek_file(file, 0, SEEK_SET)) {
        std::fclose(file);
        return false;
    }
    contents->resize(static_cast<size_t>(size));
    size_t const read_size = contents->empty()
        ? 0
        : std::fread(contents->data(), 1, contents->size(), file);
    std::fclose(file);
    if (read_size != contents->size()) {
        contents->clear();
        return false;
    }
    return true;
}

static void native_fs_read_async_work(void* user_data) {
    auto* const context = static_cast<NativeFsReadAsyncContext*>(user_data);
    if (!context) return;
    // The worker owns only copied path/bytes. It never enters the VJ runtime;
    // the owner callback below is the sole publication boundary.
    (void)native_fs_read_file_bytes(context->path, &context->contents);
}

static bool native_fs_read_async_after(void* user_data, int status,
                                       uint64_t* out_value_bits) {
    auto* const context = static_cast<NativeFsReadAsyncContext*>(user_data);
    if (status != 0 || !context || !out_value_bits) return false;

    const char* data = context->contents.empty() ? "" : context->contents.data();
    VjNativeString* const result =
        vj_string_from_bytes(data, static_cast<int64_t>(context->contents.size()));
    if (!result) return false;
    int64_t const boxed = vj_box_string_value(result);
    vj_heap_free(result);
    if (!boxed) return false;
    *out_value_bits = static_cast<uint64_t>(boxed);
    return true;
}

static void native_fs_read_async_destroy(void* user_data) {
    delete static_cast<NativeFsReadAsyncContext*>(user_data);
}

static void native_fs_write_async_work(void* user_data) {
    auto* const context = static_cast<NativeFsWriteAsyncContext*>(user_data);
    if (!context) return;
    FILE* const file = std::fopen(context->path.c_str(), "wb");
    if (!file) return;
    size_t const written = context->contents.empty()
        ? 0
        : std::fwrite(context->contents.data(), 1, context->contents.size(), file);
    bool const flushed = std::fflush(file) == 0;
    int const closed = std::fclose(file);
    context->success = written == context->contents.size() && flushed && closed == 0;
}

static bool native_fs_write_async_after(void* user_data, int status,
                                        uint64_t* out_value_bits) {
    auto* const context = static_cast<NativeFsWriteAsyncContext*>(user_data);
    if (status != 0 || !context || !out_value_bits) return false;
    *out_value_bits = static_cast<uint64_t>(native_box_bool_value_impl(context->success));
    return true;
}

static void native_fs_write_async_destroy(void* user_data) {
    delete static_cast<NativeFsWriteAsyncContext*>(user_data);
}

static void native_fs_list_dir_async_work(void* user_data) {
    auto* const context = static_cast<NativeFsListDirAsyncContext*>(user_data);
    if (!context) return;
#ifndef _WIN32
    DIR* const dir = opendir(context->path.c_str());
    if (!dir) return;
    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        if (std::strcmp(entry->d_name, ".") != 0 &&
            std::strcmp(entry->d_name, "..") != 0) {
            context->names.emplace_back(entry->d_name);
        }
    }
    int const close_result = closedir(dir);
    if (close_result == 0) {
        std::sort(context->names.begin(), context->names.end());
        context->success = true;
    }
#endif
}

static bool native_fs_list_dir_async_after(void* user_data, int status,
                                           uint64_t* out_value_bits) {
    auto* const context = static_cast<NativeFsListDirAsyncContext*>(user_data);
    if (status != 0 || !context || !out_value_bits || !context->success) return false;
    int64_t result = vj_array_new();
    if (!result) return false;
    for (const std::string& name : context->names) {
        VjNativeString* const value = native_make_string_impl(name.c_str(), name.size());
        if (!value) return false;
        int64_t const boxed = vj_box_string_value(value);
        vj_heap_free(value);
        if (!boxed) return false;
        result = vj_array_push(result, boxed);
        if (!result) return false;
    }
    *out_value_bits = static_cast<uint64_t>(result);
    return true;
}

static void native_fs_list_dir_async_destroy(void* user_data) {
    delete static_cast<NativeFsListDirAsyncContext*>(user_data);
}

int64_t fs_read_async_impl(const VjNativeString* path) {
    if (!vj_task_uv_available() || !native_fs_path_valid(path)) {
        return 0;
    }

    auto* const context = new (std::nothrow) NativeFsReadAsyncContext();
    if (!context) return 0;
    context->path.assign(vj_native_string_data(path), static_cast<size_t>(path->length));

    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) {
        delete context;
        return 0;
    }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_fs_read_async_work,
                               native_fs_read_async_after,
                               native_fs_read_async_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }

    NativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t fs_write_async_impl(const VjNativeString* path, const VjNativeString* content) {
    if (!vj_task_uv_available() || !path || !content || path->length < 0 || content->length < 0 ||
        !vj_native_string_data(path) || !vj_native_string_data(content) ||
        !fs_path_matches_length(vj_native_string_data(path), static_cast<size_t>(path->length))) {
        return 0;
    }

    auto* const context = new (std::nothrow) NativeFsWriteAsyncContext();
    if (!context) return 0;
    context->path.assign(vj_native_string_data(path), static_cast<size_t>(path->length));
    context->contents.assign(vj_native_string_data(content),
                             static_cast<size_t>(content->length));

    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) {
        delete context;
        return 0;
    }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_fs_write_async_work,
                               native_fs_write_async_after,
                               native_fs_write_async_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    NativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t fs_list_dir_async_impl(const VjNativeString* path) {
    if (!vj_task_uv_available() || !native_fs_path_valid(path)) {
        return 0;
    }
    auto* const context = new (std::nothrow) NativeFsListDirAsyncContext();
    if (!context) return 0;
    context->path.assign(vj_native_string_data(path), static_cast<size_t>(path->length));
    native_register_runtime_cleanup_impl();
    vj_async_set_ownership(vj_native_async_ownership());
    VjPromise* const promise = vj_promise_create();
    if (!promise) { delete context; return 0; }
    VjFuture* const future = vj_promise_get_future(promise);
    if (!future) {
        vj_promise_destroy(promise);
        delete context;
        return 0;
    }
    if (!vj_task_uv_start_work(promise, native_fs_list_dir_async_work,
                               native_fs_list_dir_async_after,
                               native_fs_list_dir_async_destroy, context)) {
        vj_promise_destroy(promise);
        vj_future_release(future);
        delete context;
        return 0;
    }
    NativeTaskHandle const task = native_task_wrap_future_impl(future);
    if (task == VJ_NATIVE_TASK_HANDLE_INVALID) {
        vj_task_uv_detach_future(future);
        vj_future_release(future);
        return 0;
    }
    return static_cast<int64_t>(task);
}

int64_t fs_read_dir_impl(const VjNativeString* path) {
    int64_t entries = vj_array_new();
    if (!entries) {
        return 0;
    }
    if (!path || path->length <= 0 ||
        static_cast<uint64_t>(path->length) >= static_cast<uint64_t>(PATH_MAX) ||
        !native_fs_path_valid(path)) {
        return entries;
    }

    char dir_buf[PATH_MAX];
    size_t const copy_len = static_cast<size_t>(path->length);
    memcpy(dir_buf, path->chars, copy_len);
    dir_buf[copy_len] = '\0';
    std::vector<std::string> names;

#ifdef _WIN32
    char pattern[PATH_MAX];
    snprintf(pattern, sizeof(pattern), "%s\\*", dir_buf);
    WIN32_FIND_DATAA find_data;
    HANDLE find = FindFirstFileA(pattern, &find_data);
    if (find == INVALID_HANDLE_VALUE) {
        return entries;
    }

    do {
        const char* name = find_data.cFileName;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
            continue;
        }
        names.emplace_back(name);
    } while (FindNextFileA(find, &find_data));
    FindClose(find);
#else
    DIR* dir = opendir(dir_buf);
    if (!dir) {
        return entries;
    }

    struct dirent* entry = nullptr;
    // Each call owns a fresh DIR stream; no other thread can access it.
    // NOLINTNEXTLINE(concurrency-mt-unsafe)
    while ((entry = readdir(dir)) != nullptr) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        names.emplace_back(entry->d_name);
    }
    closedir(dir);
#endif

    std::sort(names.begin(), names.end());
    for (const std::string& name : names) {
        VjNativeString* boxed = native_make_string_impl(name.c_str(), name.size());
        if (!boxed) return 0;
        entries = vj_array_push(entries, box_owned_string_impl(boxed));
    }

    return entries;
}

int64_t fs_write_file_impl(const VjNativeString* path, const VjNativeString* content) {
    if (!path || !content) return 0;
    if (path->length < 0 || content->length < 0) return 0;
    return fs_write_entry(
        path->chars,
        static_cast<size_t>(path->length),
        content->chars,
        static_cast<size_t>(content->length),
        false
    ) ? 1 : 0;
}

int64_t fs_append_file_impl(const VjNativeString* path, const VjNativeString* content) {
    if (!path || !content) return 0;
    if (path->length < 0 || content->length < 0) return 0;
    return fs_write_entry(
        path->chars,
        static_cast<size_t>(path->length),
        content->chars,
        static_cast<size_t>(content->length),
        true
    ) ? 1 : 0;
}

int64_t fs_exists_impl(const VjNativeString* path) {
    if (!path || path->length < 0) return 0;
    return fs_exists_entry(path->chars, static_cast<size_t>(path->length)) ? 1 : 0;
}

int64_t fs_mkdir_impl(const VjNativeString* path) {
    if (!path || path->length < 0) return 0;
    return fs_create_directory(path->chars, static_cast<size_t>(path->length)) ? 1 : 0;
}

int64_t fs_mkdir_all_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) return 0;
    std::error_code ec;
    std::filesystem::create_directories(path->chars, ec);
    return !ec && std::filesystem::is_directory(path->chars, ec) && !ec ? 1 : 0;
}

int64_t fs_permissions_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) return -1;
    struct stat st;
    if (stat(path->chars, &st) != 0) return -1;
    int mode = 0;
#ifdef _WIN32
    if (st.st_mode & _S_IREAD) mode |= 0x100 | 0x020 | 0x004;
    if (st.st_mode & _S_IWRITE) mode |= 0x080 | 0x010 | 0x002;
#else
    if (st.st_mode & S_IRUSR) mode |= 0x100;
    if (st.st_mode & S_IWUSR) mode |= 0x080;
    if (st.st_mode & S_IXUSR) mode |= 0x040;
    if (st.st_mode & S_IRGRP) mode |= 0x020;
    if (st.st_mode & S_IWGRP) mode |= 0x010;
    if (st.st_mode & S_IXGRP) mode |= 0x008;
    if (st.st_mode & S_IROTH) mode |= 0x004;
    if (st.st_mode & S_IWOTH) mode |= 0x002;
    if (st.st_mode & S_IXOTH) mode |= 0x001;
#endif
    return mode;
}

int64_t fs_set_permissions_impl(const VjNativeString* path, int64_t mode) {
    if (!native_fs_path_valid(path) || mode < 0 || mode > 0x1ff) return 0;
#ifdef _WIN32
    return 0;
#else
    mode_t native_mode = 0;
    if (mode & 0x100) native_mode |= S_IRUSR;
    if (mode & 0x080) native_mode |= S_IWUSR;
    if (mode & 0x040) native_mode |= S_IXUSR;
    if (mode & 0x020) native_mode |= S_IRGRP;
    if (mode & 0x010) native_mode |= S_IWGRP;
    if (mode & 0x008) native_mode |= S_IXGRP;
    if (mode & 0x004) native_mode |= S_IROTH;
    if (mode & 0x002) native_mode |= S_IWOTH;
    if (mode & 0x001) native_mode |= S_IXOTH;
    return chmod(path->chars, native_mode) == 0 ? 1 : 0;
#endif
}

static bool native_fs_temp_component_valid(const VjNativeString* value) {
    return (value != nullptr) && strlen(value->chars) == (size_t)value->length &&
           strchr(value->chars, '/') == nullptr && strchr(value->chars, '\\') == nullptr;
}

VjNativeString* fs_temp_path_impl(void) {
    std::error_code ec;
    std::string const path = std::filesystem::temp_directory_path(ec).string();
    return ec ? native_make_string_impl("", 0) : native_make_string_impl(path.c_str(), path.size());
}

VjNativeString* fs_temp_file_impl(const VjNativeString* prefix, const VjNativeString* suffix) {
    if (!native_fs_temp_component_valid(prefix) || !native_fs_temp_component_valid(suffix)) return native_make_string_impl("", 0);
#ifndef _WIN32
    std::error_code ec;
    std::string const base = std::filesystem::temp_directory_path(ec).string();
    if (ec || base.size() + prefix->length + suffix->length + 8 >= PATH_MAX) return native_make_string_impl("", 0);
    std::string pattern = base + "/" + std::string(prefix->chars, prefix->length) + "XXXXXX" + std::string(suffix->chars, suffix->length);
    std::vector<char> buffer(pattern.begin(), pattern.end()); buffer.push_back('\0');
    int const fd = mkstemps(buffer.data(), static_cast<int>(suffix->length));
    if (fd < 0) return native_make_string_impl("", 0);
    close(fd);
    return native_make_string_cstr_impl(buffer.data());
#else
    return native_make_string_impl("", 0);
#endif
}

VjNativeString* fs_temp_dir_impl(const VjNativeString* prefix) {
    if (!native_fs_temp_component_valid(prefix)) return native_make_string_impl("", 0);
#ifndef _WIN32
    std::error_code ec;
    std::string const base = std::filesystem::temp_directory_path(ec).string();
    if (ec || base.size() + prefix->length + 8 >= PATH_MAX) return native_make_string_impl("", 0);
    std::string pattern = base + "/" + std::string(prefix->chars, prefix->length) + "XXXXXX";
    std::vector<char> buffer(pattern.begin(), pattern.end()); buffer.push_back('\0');
    return mkdtemp(buffer.data()) ? native_make_string_cstr_impl(buffer.data()) : native_make_string_impl("", 0);
#else
    return native_make_string_impl("", 0);
#endif
}

static int64_t native_fs_error_object(const VjFsErrorRecord& record) {
    int64_t const object = vj_rt_object_new(7);
    if (!object) return 0;
    const char* const names[] = {"domain",    "code",    "operation", "path",
                                       "otherPath", "message", "nativeCode"};
    const std::string values[] = {record.domain, record.code, record.operation, record.path,
                                  record.other_path, record.message};
    for (size_t i = 0; i < 6; ++i) {
        vj_rt_object_set_field_name(object, static_cast<int64_t>(i), names[i]);
        VjNativeString* value = native_make_string_impl(values[i].c_str(), values[i].size());
        int64_t const boxed = vj_box_string_value(value);
        vj_heap_free(value);
        vj_rt_object_set_field(object, static_cast<int64_t>(i), boxed);
    }
    vj_rt_object_set_field_name(object, 6, names[6]);
    vj_rt_object_set_field(object, 6, (int64_t)(0x7ffa000000000000ULL |
                                                ((uint64_t)record.native_code & 0x0000FFFFFFFFFFFFULL)));
    return object;
}

static VjNativeString* native_fs_raise_string(const VjFsErrorRecord& record) {
    int64_t const object = native_fs_error_object(record);
    VjNativeString* message = native_make_string_impl(record.message.c_str(), record.message.size());
    if (!object || !message) {
        vj_heap_free(message);
        return nullptr;
    }
    vj_native_throw_fs_error(object, message);
    return nullptr;
}

VjNativeString* fs_read_chunk_checked_impl(int64_t handle, int64_t max_bytes) {
    if (max_bytes <= 0 ||
        static_cast<uint64_t>(max_bytes) > std::numeric_limits<size_t>::max() - 1) {
        native_fs_raise_string(vj_fs_invalid_argument_error("readChunk"));
        return nullptr;
    }

    VjNativeString* result = nullptr;
    int error = 0;
    bool invalid_handle = false;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord const* record = native_fs_find_locked(handle);
        if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
            invalid_handle = true;
        } else {
            size_t const size = static_cast<size_t>(max_bytes);
            char* buffer = static_cast<char*>(vj_heap_alloc(size));
            if (!buffer) {
                error = ENOMEM;
            } else {
                size_t const count = std::fread(buffer, 1, size, record->file);
                if (count == 0 && std::ferror(record->file)) {
                    error = errno ? errno : EIO;
                } else {
                    result = native_make_string_impl(buffer, count);
                    if (!result) error = ENOMEM;
                }
                vj_heap_free(buffer);
            }
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("readChunk"));
        return nullptr;
    }
    if (error) {
        native_fs_raise_string(vj_fs_error_from_errno("readChunk", "", "", error));
        return nullptr;
    }
    return result;
}

int64_t fs_tell_checked_impl(int64_t handle) {
    bool invalid_handle = false;
    int error = 0;
    int64_t position = -1;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord const* record = native_fs_find_locked(handle);
        if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
            invalid_handle = true;
        } else {
            position = native_fs_tell_file(record->file);
            if (position < 0) error = errno ? errno : EIO;
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("tell"));
        return -1;
    }
    if (error) {
        native_fs_raise_string(vj_fs_error_from_errno("tell", "", "", error));
        return -1;
    }
    return position;
}

bool fs_eof_checked_impl(int64_t handle) {
    bool invalid_handle = false;
    bool at_end = false;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord const* record = native_fs_find_locked(handle);
        if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
            invalid_handle = true;
        } else {
            at_end = std::feof(record->file) != 0;
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("eof"));
        return false;
    }
    return at_end;
}

bool fs_is_open_checked_impl(int64_t handle) {
    bool invalid_handle = false;
    bool is_open = false;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord const* record = native_fs_find_locked(handle);
        if (!record) {
            invalid_handle = true;
        } else {
            is_open = !record->closed;
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("isOpen"));
        return false;
    }
    return is_open;
}

bool fs_is_file_handle_checked_impl(int64_t handle) {
    bool invalid_handle = false;
    bool is_file = false;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord const* record = native_fs_find_locked(handle);
        if (!record) {
            invalid_handle = true;
        } else {
            is_file = record->kind == NativeFsHandleKind::FILE;
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("isFileHandle"));
        return false;
    }
    return is_file;
}

bool fs_is_dir_handle_checked_impl(int64_t handle) {
    bool invalid_handle = false;
    bool is_directory = false;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord const* record = native_fs_find_locked(handle);
        if (!record) {
            invalid_handle = true;
        } else {
            is_directory = record->kind == NativeFsHandleKind::DIRECTORY;
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("isDirHandle"));
        return false;
    }
    return is_directory;
}

bool fs_seek_checked_impl(int64_t handle, int64_t offset, const VjNativeString* origin) {
    if (!native_fs_string_valid(origin)) {
        native_fs_raise_string(vj_fs_invalid_argument_error("seek"));
        return false;
    }
    int whence;
    if (std::strcmp(origin->chars, "set") == 0) {
        whence = SEEK_SET;
    } else if (std::strcmp(origin->chars, "cur") == 0) {
        whence = SEEK_CUR;
    } else if (std::strcmp(origin->chars, "end") == 0) {
        whence = SEEK_END;
    } else {
        native_fs_raise_string(vj_fs_invalid_argument_error("seek"));
        return false;
    }
    bool invalid_handle = false;
    int error = 0;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord const* record = native_fs_find_locked(handle);
        if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
            invalid_handle = true;
        } else if (!native_fs_seek_file(record->file, offset, whence)) {
            error = errno ? errno : EIO;
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("seek"));
        return false;
    }
    if (error) {
        native_fs_raise_string(vj_fs_error_from_errno("seek", "", "", error));
        return false;
    }
    return true;
}

bool fs_flush_handle_checked_impl(int64_t handle) {
    bool invalid_handle = false;
    int error = 0;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord const* record = native_fs_find_locked(handle);
        if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
            invalid_handle = true;
        } else if (std::fflush(record->file) != 0) {
            error = errno ? errno : EIO;
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("flush"));
        return false;
    }
    if (error) {
        native_fs_raise_string(vj_fs_error_from_errno("flush", "", "", error));
        return false;
    }
    return true;
}

int64_t fs_close_handle_checked_impl(int64_t handle) {
    bool invalid = false;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord* record = native_fs_find_locked(handle);
        if (!record) {
            invalid = true;
        } else if (!record->closed) {
            native_fs_release_record(record);
        }
    }
    if (invalid) {
        native_fs_raise_string(vj_fs_invalid_handle_error("close"));
        return 0;
    }
    return 1;
}

int64_t fs_write_chunk_checked_impl(int64_t handle, const VjNativeString* content) {
    if (!content || content->length < 0 || !vj_native_string_data(content)) {
        native_fs_raise_string(vj_fs_invalid_argument_error("writeChunk"));
        return -1;
    }
    int64_t written = -1;
    int error = 0;
    bool invalid_handle = false;
    {
        std::lock_guard<std::mutex> const lock(native_fs_handle_mutex());
        NativeFsHandleRecord* record = native_fs_find_locked(handle);
        if (!record || record->closed || record->kind != NativeFsHandleKind::FILE || !record->file) {
            invalid_handle = true;
        } else {
            written = static_cast<int64_t>(std::fwrite(
                content->chars, 1, static_cast<size_t>(content->length), record->file));
            if (written != content->length) error = errno ? errno : EIO;
        }
    }
    if (invalid_handle) {
        native_fs_raise_string(vj_fs_invalid_handle_error("writeChunk"));
        return -1;
    }
    if (error) {
        native_fs_raise_string(vj_fs_error_from_errno("writeChunk", "", "", error));
        return -1;
    }
    return written;
}

int64_t fs_open_dir_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        native_fs_raise_string(vj_fs_invalid_path_error("openDir", path ? path->chars : ""));
        return 0;
    }
    auto* record = new (std::nothrow) NativeFsHandleRecord();
    if (!record) {
        native_fs_raise_string(vj_fs_error_from_errno("openDir", path->chars, "", ENOMEM));
        return 0;
    }
    record->kind = NativeFsHandleKind::DIRECTORY;
#ifdef _WIN32
    std::string pattern(path->chars, static_cast<size_t>(path->length));
    if (!pattern.empty() && pattern.back() != '\\' && pattern.back() != '/') pattern.push_back('\\');
    pattern.push_back('*');
    record->directory = FindFirstFileA(pattern.c_str(), &record->directory_entry);
    if (record->directory == INVALID_HANDLE_VALUE) {
        int const error = errno ? errno : ENOENT;
        delete record;
        native_fs_raise_string(vj_fs_error_from_errno("openDir", path->chars, "", error));
        return 0;
    }
    record->directory_first_pending = true;
#else
    errno = 0;
    record->directory = opendir(path->chars);
    if (!record->directory) {
        int const error = errno ? errno : EIO;
        delete record;
        native_fs_raise_string(vj_fs_error_from_errno("openDir", path->chars, "", error));
        return 0;
    }
#endif
    int64_t const handle = native_fs_register(record);
    if (handle <= 0) {
        native_fs_release_record(record);
        delete record;
        native_fs_raise_string(vj_fs_error_from_errno("openDir", path->chars, "", ENOMEM));
        return 0;
    }
    return handle;
}

int64_t fs_open_checked_impl(const VjNativeString* path, const VjNativeString* mode) {
    if (!native_fs_path_valid(path)) {
        native_fs_raise_string(vj_fs_invalid_path_error("open", path ? path->chars : ""));
        return 0;
    }
    const char* native_mode = native_fs_mode_string(mode);
    if (!native_mode) {
        native_fs_raise_string(vj_fs_invalid_mode_error(path->chars, mode ? mode->chars : ""));
        return 0;
    }
    errno = 0;
    FILE* file = std::fopen(path->chars, native_mode);
    if (!file) {
        native_fs_raise_string(vj_fs_error_from_errno(
            "open", path->chars, "", errno ? errno : EIO));
        return 0;
    }
    auto* record = new (std::nothrow) NativeFsHandleRecord();
    if (!record) {
        std::fclose(file);
        native_fs_raise_string(vj_fs_error_from_errno("open", path->chars, "", ENOMEM));
        return 0;
    }
    record->kind = NativeFsHandleKind::FILE;
    record->file = file;
    int64_t const handle = native_fs_register(record);
    if (handle <= 0) {
        native_fs_release_record(record);
        delete record;
        native_fs_raise_string(vj_fs_error_from_errno("open", path->chars, "", ENOMEM));
        return 0;
    }
    return handle;
}

int64_t fs_append_file_checked_impl(const VjNativeString* path, const VjNativeString* content) {
    if (!native_fs_path_valid(path) || !content || content->length < 0 ||
        !vj_native_string_data(content)) {
        native_fs_raise_string(vj_fs_invalid_path_error("append", path ? path->chars : ""));
        return 0;
    }
    FILE* file = fopen(path->chars, "ab");
    if (!file) {
        native_fs_raise_string(vj_fs_error_from_errno("append", path->chars));
        return 0;
    }
    size_t const written = fwrite(content->chars, 1, static_cast<size_t>(content->length), file);
    int const close_result = fclose(file);
    if (written != static_cast<size_t>(content->length) || close_result != 0) {
        native_fs_raise_string(vj_fs_error_from_errno(
            "append", path->chars, "", errno ? errno : EIO));
        return 0;
    }
    return 1;
}

int64_t fs_exists_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        native_fs_raise_string(vj_fs_invalid_path_error("exists", path ? path->chars : ""));
        return 0;
    }
    struct stat st;
    if (stat(path->chars, &st) == 0) return 1;
    int const error = errno ? errno : EIO;
    if (error == ENOENT || error == ENOTDIR) return 0;
    native_fs_raise_string(vj_fs_error_from_errno("exists", path->chars, "", error));
    return 0;
}

VjNativeString* fs_read_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        VjFsErrorRecord const record = vj_fs_invalid_path_error("read", path ? path->chars : "");
        return native_fs_raise_string(record);
    }
    FILE* file = fopen(path->chars, "rb");
    if (!file) return native_fs_raise_string(vj_fs_error_from_errno("read", path->chars));
    if (fseek(file, 0, SEEK_END) != 0) {
        int const error = errno;
        fclose(file);
        return native_fs_raise_string(vj_fs_error_from_errno("read", path->chars, "", error));
    }
    long const size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) {
        int const error = errno;
        fclose(file);
        return native_fs_raise_string(vj_fs_error_from_errno("read", path->chars, "", error));
    }
    char* buffer = (char*)vj_heap_alloc((size_t)size + 1);
    if (!buffer) { fclose(file); return native_fs_raise_string(vj_fs_error_from_errno("read", path->chars, "", ENOMEM)); }
    size_t const count = fread(buffer, 1, (size_t)size, file);
    int const close_result = fclose(file);
    if (count != (size_t)size || close_result != 0) {
        int const error = errno ? errno : EIO;
        vj_heap_free(buffer);
        return native_fs_raise_string(vj_fs_error_from_errno("read", path->chars, "", error));
    }
    buffer[count] = '\0';
    VjNativeString* result = native_make_string_impl(buffer, count);
    vj_heap_free(buffer);
    if (!result) return native_fs_raise_string(vj_fs_error_from_errno("read", path->chars, "", ENOMEM));
    return result;
}

int64_t fs_write_checked_impl(const VjNativeString* path, const VjNativeString* content) {
    if (!native_fs_path_valid(path) || !content || content->length < 0 ||
        !vj_native_string_data(content)) {
        native_fs_raise_string(vj_fs_invalid_path_error("write", path ? path->chars : ""));
        return 0;
    }
    FILE* file = fopen(path->chars, "wb");
    if (!file) { native_fs_raise_string(vj_fs_error_from_errno("write", path->chars)); return 0; }
    size_t const written = fwrite(content->chars, 1, (size_t)content->length, file);
    int const close_result = fclose(file);
    if (written != (size_t)content->length || close_result != 0) {
        native_fs_raise_string(vj_fs_error_from_errno("write", path->chars, "", errno ? errno : EIO));
        return 0;
    }
    return 1;
}

int64_t fs_list_dir_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        native_fs_raise_string(vj_fs_invalid_path_error("listDir", path ? path->chars : "")); return 0;
    }
#ifndef _WIN32
    DIR* dir = opendir(path->chars);
    if (!dir) { native_fs_raise_string(vj_fs_error_from_errno("listDir", path->chars)); return 0; }
    std::vector<std::string> names;
    struct dirent* entry;
    // Each call owns a fresh DIR stream; no other thread can access it.
    // NOLINTNEXTLINE(concurrency-mt-unsafe)
    while ((entry = readdir(dir)) != nullptr) {
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) names.emplace_back(entry->d_name);
    }
    int const close_result = closedir(dir);
    if (close_result != 0) { native_fs_raise_string(vj_fs_error_from_errno("listDir", path->chars)); return 0; }
    std::sort(names.begin(), names.end());
    int64_t result = vj_array_new();
    for (const std::string& name : names) {
        VjNativeString* value = native_make_string_impl(name.c_str(), name.size());
        result = vj_array_push(result, vj_box_string_value(value));
        vj_heap_free(value);
    }
    return result;
#else
    VjFsErrorRecord record; record.code = "unsupported"; record.operation = "listDir"; record.path = path->chars; record.message = "listDir is unsupported on this platform";
    native_fs_raise_string(record); return 0;
#endif
}

int64_t fs_mkdir_all_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) { native_fs_raise_string(vj_fs_invalid_path_error("mkdirAll", path ? path->chars : "")); return 0; }
    std::error_code ec;
    std::filesystem::create_directories(path->chars, ec);
    if (ec || !std::filesystem::is_directory(path->chars, ec) || ec) {
        native_fs_raise_string(vj_fs_error_from_errno("mkdirAll", path->chars, "", ec ? ec.value() : EIO)); return 0;
    }
    return 1;
}

int64_t fs_delete_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) { native_fs_raise_string(vj_fs_invalid_path_error("delete", path ? path->chars : "")); return 0; }
    if (remove(path->chars) == 0 || rmdir(path->chars) == 0) return 1;
    native_fs_raise_string(vj_fs_error_from_errno("delete", path->chars)); return 0;
}

int64_t fs_permissions_checked_impl(const VjNativeString* path) {
    int64_t const result = fs_permissions_impl(path);
    if (result >= 0) return result;
    native_fs_raise_string(vj_fs_error_from_errno("permissions", path ? path->chars : "")); return 0;
}

int64_t fs_set_permissions_checked_impl(const VjNativeString* path, int64_t mode) {
    int64_t const result = fs_set_permissions_impl(path, mode);
    if (result) return result;
    native_fs_raise_string(vj_fs_error_from_errno("setPermissions", path ? path->chars : "")); return 0;
}

VjNativeString* fs_temp_file_checked_impl(const VjNativeString* prefix, const VjNativeString* suffix) {
    VjNativeString* result = fs_temp_file_impl(prefix, suffix);
    if (result && result->length > 0) return result;
    vj_heap_free(result);
    return native_fs_raise_string(vj_fs_error_from_errno("tempFile", ""));
}

VjNativeString* fs_temp_dir_checked_impl(const VjNativeString* prefix) {
    VjNativeString* result = fs_temp_dir_impl(prefix);
    if (result && result->length > 0) return result;
    vj_heap_free(result);
    return native_fs_raise_string(vj_fs_error_from_errno("tempDir", ""));
}

int64_t fs_remove_impl(const VjNativeString* path) {
    if (!path) return 0;
    int64_t const result = fs_remove_entry(path->chars, path->length);
    if (result == static_cast<int64_t>(FsRemoveEntryResult::IoFailure)) {
        native_fs_raise_string(vj_fs_error_from_errno("removeFile", path->chars));
        return 0;
    }
    if (result == static_cast<int64_t>(FsRemoveEntryResult::InvalidPath)) {
        native_fs_raise_string(vj_fs_invalid_path_error("removeFile", path->chars));
        return 0;
    }
    return result;
}

int64_t fs_is_file_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) return 0;
    struct stat st;
    if (stat(path->chars, &st) != 0) return 0;
    return S_ISREG(st.st_mode) ? 1 : 0;
}

int64_t fs_is_dir_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) return 0;
    struct stat st;
    if (stat(path->chars, &st) != 0) return 0;
    return S_ISDIR(st.st_mode) ? 1 : 0;
}

int64_t fs_file_size_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) return -1;
    struct stat st;
    if (stat(path->chars, &st) != 0) return -1;
    return (int64_t)st.st_size;
}

int64_t fs_file_size_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        native_fs_raise_string(vj_fs_invalid_path_error("fileSize", path ? path->chars : ""));
        return 0;
    }
    struct stat st;
    if (stat(path->chars, &st) != 0) {
        native_fs_raise_string(vj_fs_error_from_errno("fileSize", path->chars));
        return 0;
    }
    return (int64_t)st.st_size;
}

int64_t fs_last_modified_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) return -1;
    struct stat st;
    if (stat(path->chars, &st) != 0) return -1;
    return (int64_t)st.st_mtime;
}

int64_t fs_last_modified_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        native_fs_raise_string(vj_fs_invalid_path_error("lastModified", path ? path->chars : ""));
        return 0;
    }
    struct stat st;
    if (stat(path->chars, &st) != 0) {
        native_fs_raise_string(vj_fs_error_from_errno("lastModified", path->chars));
        return 0;
    }
    return (int64_t)st.st_mtime;
}

int64_t fs_is_file_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        native_fs_raise_string(vj_fs_invalid_path_error("isFile", path ? path->chars : ""));
        return 0;
    }
    struct stat st;
    if (stat(path->chars, &st) != 0) {
        native_fs_raise_string(vj_fs_error_from_errno("isFile", path->chars));
        return 0;
    }
    return S_ISREG(st.st_mode) ? 1 : 0;
}

int64_t fs_is_dir_checked_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        native_fs_raise_string(vj_fs_invalid_path_error("isDir", path ? path->chars : ""));
        return 0;
    }
    struct stat st;
    if (stat(path->chars, &st) != 0) {
        native_fs_raise_string(vj_fs_error_from_errno("isDir", path->chars));
        return 0;
    }
    return S_ISDIR(st.st_mode) ? 1 : 0;
}

int64_t fs_copy_file_impl(const VjNativeString* src, const VjNativeString* dst) {
    if (!native_fs_path_valid(src) || !native_fs_path_valid(dst)) {
        return 0;
    }
    FILE* fin = fopen(src->chars, "rb");
    if (!fin) return 0;
    FILE* fout = fopen(dst->chars, "wb");
    if (!fout) { fclose(fin); return 0; }
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fin)) > 0) {
        if (fwrite(buf, 1, n, fout) != n) {
            fclose(fin); fclose(fout); return 0;
        }
    }
    fclose(fin);
    fclose(fout);
    return 1;
}

int64_t fs_copy_file_checked_impl(const VjNativeString* src, const VjNativeString* dst) {
    if (!native_fs_path_valid(src) || !native_fs_path_valid(dst)) {
        native_fs_raise_string(vj_fs_invalid_path_error("copyFile", src ? src->chars : ""));
        return 0;
    }
    FILE* fin = fopen(src->chars, "rb");
    if (!fin) {
        native_fs_raise_string(vj_fs_error_from_errno("copyFile", src->chars));
        return 0;
    }
    FILE* fout = fopen(dst->chars, "wb");
    if (!fout) {
        int const error = errno;
        fclose(fin);
        native_fs_raise_string(vj_fs_error_from_errno("copyFile", dst->chars, "", error));
        return 0;
    }
    char buf[8192];
    bool success = true;
    while (true) {
        size_t const count = fread(buf, 1, sizeof(buf), fin);
        if (count > 0 && fwrite(buf, 1, count, fout) != count) {
            success = false;
            break;
        }
        if (count < sizeof(buf)) {
            if (ferror(fin) != 0) success = false;
            break;
        }
    }
    int const source_close = fclose(fin);
    int const destination_close = fclose(fout);
    if (!success || source_close != 0 || destination_close != 0) {
        native_fs_raise_string(vj_fs_error_from_errno(
            "copyFile", dst->chars, "", errno ? errno : EIO));
        return 0;
    }
    return 1;
}

int64_t fs_rename_impl(const VjNativeString* old_path, const VjNativeString* new_path) {
    if (!native_fs_path_valid(old_path) || !native_fs_path_valid(new_path)) {
        return 0;
    }
    return rename(old_path->chars, new_path->chars) == 0 ? 1 : 0;
}

int64_t fs_rename_checked_impl(const VjNativeString* old_path, const VjNativeString* new_path) {
    if (!native_fs_path_valid(old_path) || !native_fs_path_valid(new_path)) {
        native_fs_raise_string(vj_fs_invalid_path_error(
            "rename", old_path ? old_path->chars : ""));
        return 0;
    }
    if (rename(old_path->chars, new_path->chars) == 0) return 1;
    native_fs_raise_string(vj_fs_error_from_errno("rename", new_path->chars));
    return 0;
}

VjNativeString* fs_absolute_path_impl(const VjNativeString* path) {
    if (!native_fs_path_valid(path)) {
        return native_make_string_impl("", 0);
    }
    std::error_code error;
    const auto current_directory = std::filesystem::current_path(error);
    if (error) return string_clone_impl(path);
    const auto absolute = fs_absolute_path(
        current_directory,
        path->chars,
        static_cast<size_t>(path->length)
    );
    if (!absolute) return string_clone_impl(path);
    const std::string normalized = absolute->string();
    return native_make_string_impl(normalized.data(), normalized.size());
}

// NOLINTEND(misc-include-cleaner)
static bool native_current_executable_path(char* buffer, size_t buffer_size) {
    if (!buffer || buffer_size == 0) {
        return false;
    }
#ifdef _WIN32
    DWORD len = GetModuleFileNameA(nullptr, buffer, (DWORD)buffer_size);
    if (len == 0 || len >= buffer_size) {
        buffer[0] = '\0';
        return false;
    }
    buffer[len] = '\0';
    return true;
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size == 0 || size > buffer_size) {
        buffer[0] = '\0';
        return false;
    }
    if (_NSGetExecutablePath(buffer, &size) != 0) {
        buffer[0] = '\0';
        return false;
    }
    char resolved[PATH_MAX];
    if (realpath(buffer, resolved) != nullptr) {
        snprintf(buffer, buffer_size, "%s", resolved);
    }
    return true;
#else
    ssize_t len = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (len <= 0) {
        buffer[0] = '\0';
        return false;
    }
    buffer[len] = '\0';
    return true;
#endif
}

static char g_native_script_path[PATH_MAX] = "";

void fs_set_script_path_impl(const char* path) {
    if (!path || path[0] == '\0') return;
#ifdef _WIN32
    char resolved[MAX_PATH];
    if (_fullpath(resolved, path, sizeof(resolved)) != nullptr) {
        std::snprintf(g_native_script_path, sizeof(g_native_script_path), "%s", resolved);
        return;
    }
#else
    char resolved[PATH_MAX];
    if (realpath(path, resolved) != nullptr) {
        std::snprintf(g_native_script_path, sizeof(g_native_script_path), "%s", resolved);
        return;
    }
#endif
    std::snprintf(g_native_script_path, sizeof(g_native_script_path), "%s", path);
}

VjNativeString* fs_script_file_impl(void) {
    char script_path[PATH_MAX];
    if (g_native_script_path[0] != '\0') {
        return native_make_string_cstr_impl(g_native_script_path);
    }
    if (!native_current_executable_path(script_path, sizeof(script_path))) {
        return vj_fs_cwd();
    }
    return native_make_string_cstr_impl(script_path);
}

VjNativeString* fs_script_dir_impl(void) {
    char script_path[PATH_MAX];
    if (g_native_script_path[0] != '\0') {
        std::snprintf(script_path, sizeof(script_path), "%s", g_native_script_path);
    } else if (!native_current_executable_path(script_path, sizeof(script_path))) {
        return vj_fs_cwd();
    }
    char* last_sep = strrchr(script_path, '/');
    if (!last_sep) {
        last_sep = strrchr(script_path, '\\');
    }
    if (!last_sep) {
        return vj_fs_cwd();
    }
    *last_sep = '\0';
    return native_make_string_cstr_impl(script_path);
}
}  // namespace vj::runtime
