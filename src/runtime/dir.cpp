/**
 * @file dir.cpp
 * @brief Runtime ownership for public directory handles.
 */

#include "vj/runtime/dir_impl.hpp"

#include "../utils/vj_alloc.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <system_error>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

struct VjDir {
#ifdef _WIN32
    HANDLE dir;
    WIN32_FIND_DATAA entry;
    bool first_pending;
#else
    std::filesystem::directory_iterator* dir;
#endif
    char path[VJ_PATH_MAX];
};

#ifndef _WIN32
namespace {

VjFileType dir_entry_type(const char* path) {
    struct stat st;
    if (lstat(path, &st) != 0) return VjFileType::VJ_FILE_UNKNOWN;
    if (S_ISREG(st.st_mode)) return VjFileType::VJ_FILE_REGULAR;
    if (S_ISDIR(st.st_mode)) return VjFileType::VJ_FILE_DIRECTORY;
    if (S_ISLNK(st.st_mode)) return VjFileType::VJ_FILE_SYMLINK;
    if (S_ISBLK(st.st_mode)) return VjFileType::VJ_FILE_BLOCK;
    if (S_ISCHR(st.st_mode)) return VjFileType::VJ_FILE_CHAR;
    if (S_ISFIFO(st.st_mode)) return VjFileType::VJ_FILE_FIFO;
    if (S_ISSOCK(st.st_mode)) return VjFileType::VJ_FILE_SOCKET;
    return VjFileType::VJ_FILE_UNKNOWN;
}

}  // namespace
#endif

namespace vj::runtime {

VjDir* dir_open_impl(const char* path) {
    if (!path || std::strlen(path) >= VJ_PATH_MAX) return nullptr;
#ifdef _WIN32
    char pattern[VJ_PATH_MAX];
    const bool has_separator =
        path[0] != '\0' && (path[std::strlen(path) - 1] == '\\' ||
                            path[std::strlen(path) - 1] == '/');
    int pattern_length =
        std::snprintf(pattern, sizeof(pattern), has_separator ? "%s*" : "%s\\*", path);
    if (pattern_length < 0 || static_cast<size_t>(pattern_length) >= sizeof(pattern)) return nullptr;
    WIN32_FIND_DATAA first_entry;
    HANDLE native = FindFirstFileA(pattern, &first_entry);
    if (native == INVALID_HANDLE_VALUE) return nullptr;
#else
    std::error_code error;
    auto* native = new (std::nothrow) std::filesystem::directory_iterator(
        std::filesystem::path(path), error);
    if (!native || error) {
        delete native;
        return nullptr;
    }
#endif
    VjDir* dir = static_cast<VjDir*>(vj_heap_alloc(sizeof(VjDir)));
    if (!dir) {
#ifdef _WIN32
        FindClose(native);
#else
        delete native;
#endif
        return nullptr;
    }
    dir->dir = native;
#ifdef _WIN32
    dir->entry = first_entry;
    dir->first_pending = true;
#endif
    std::snprintf(dir->path, sizeof(dir->path), "%s", path);
    return dir;
}

VjDir* dir_open_checked_impl(const char* path, int* native_error) {
    if (native_error) *native_error = 0;
    if (!path || std::strlen(path) >= VJ_PATH_MAX) {
        if (native_error) *native_error = EINVAL;
        return nullptr;
    }
#ifdef _WIN32
    char pattern[VJ_PATH_MAX];
    const bool has_separator =
        path[0] != '\0' && (path[std::strlen(path) - 1] == '\\' ||
                            path[std::strlen(path) - 1] == '/');
    int const pattern_length =
        std::snprintf(pattern, sizeof(pattern), has_separator ? "%s*" : "%s\\*", path);
    if (pattern_length < 0 || static_cast<size_t>(pattern_length) >= sizeof(pattern)) {
        if (native_error) *native_error = EINVAL;
        return nullptr;
    }
    WIN32_FIND_DATAA first_entry;
    HANDLE native = FindFirstFileA(pattern, &first_entry);
    if (native == INVALID_HANDLE_VALUE) {
        if (native_error) *native_error = errno ? errno : ENOENT;
        return nullptr;
    }
#else
    std::error_code error;
    auto* native = new (std::nothrow) std::filesystem::directory_iterator(
        std::filesystem::path(path), error);
    if (!native || error) {
        if (native_error) *native_error = error ? error.value() : ENOMEM;
        delete native;
        return nullptr;
    }
#endif
    VjDir* dir = static_cast<VjDir*>(vj_heap_alloc(sizeof(VjDir)));
    if (!dir) {
#ifdef _WIN32
        FindClose(native);
#else
        delete native;
#endif
        if (native_error) *native_error = ENOMEM;
        return nullptr;
    }
    dir->dir = native;
#ifdef _WIN32
    dir->entry = first_entry;
    dir->first_pending = true;
#endif
    std::snprintf(dir->path, sizeof(dir->path), "%s", path);
    return dir;
}

bool dir_read_impl(VjDir* dir, VjDirEntry* entry) {
    if (!dir || !dir->dir || !entry) return false;
    while (true) {
        const char* name;
#ifdef _WIN32
        if (dir->first_pending) {
            dir->first_pending = false;
        } else if (!FindNextFileA(dir->dir, &dir->entry)) {
            return false;
        }
        name = dir->entry.cFileName;
#else
        std::error_code error;
        std::filesystem::directory_iterator const end;
        if (*dir->dir == end) return false;
        std::string const native_name = (*dir->dir)->path().filename().string();
        dir->dir->increment(error);
        if (error) return false;
        name = native_name.c_str();
#endif
        if (std::strcmp(name, ".") == 0 || std::strcmp(name, "..") == 0) continue;
        if (std::strlen(name) >= sizeof(entry->name)) continue;
        std::snprintf(entry->name, sizeof(entry->name), "%s", name);
        const size_t path_length = std::strlen(dir->path);
        const bool has_separator =
            path_length > 0 && (dir->path[path_length - 1] == '/' ||
                                dir->path[path_length - 1] == '\\');
#ifdef _WIN32
        const char* format = has_separator ? "%s%s" : "%s\\%s";
#else
        const char* format = has_separator ? "%s%s" : "%s/%s";
#endif
        int const written =
            std::snprintf(entry->path, sizeof(entry->path), format, dir->path, name);
        if (written < 0 || static_cast<size_t>(written) >= sizeof(entry->path)) continue;
#ifdef _WIN32
        entry->type = (dir->entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                          ? VjFileType::VJ_FILE_DIRECTORY
                          : VjFileType::VJ_FILE_REGULAR;
#else
        entry->type = dir_entry_type(entry->path);
#endif
        return true;
    }
}

void dir_close_impl(VjDir* dir) {
    if (!dir) return;
#ifdef _WIN32
    HANDLE native = dir->dir;
    dir->dir = INVALID_HANDLE_VALUE;
    if (native != INVALID_HANDLE_VALUE) FindClose(native);
#else
    std::filesystem::directory_iterator const* native = dir->dir;
    dir->dir = nullptr;
    delete native;
#endif
    vj_heap_free(dir);
}

}  // namespace vj::runtime
