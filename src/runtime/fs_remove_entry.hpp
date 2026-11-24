#ifndef VJ_RUNTIME_FS_REMOVE_ENTRY_HPP
#define VJ_RUNTIME_FS_REMOVE_ENTRY_HPP

#include <cerrno>
#include <cstddef>
#include <cstdint>

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "runtime/fs_path_contract.hpp"

namespace vj::runtime {

enum class FsRemoveEntryResult : int64_t {
    IoFailure = -1,
    NotRemovableFileEntry = 0,
    RemovedOrMissing = 1,
    InvalidPath = -2,
};

inline int64_t fs_remove_entry(const char* path, int64_t length) {
    if (length <= 0 || !fs_path_matches_length(path, static_cast<std::size_t>(length))) {
        return static_cast<int64_t>(FsRemoveEntryResult::InvalidPath);
    }

#ifdef _WIN32
    DWORD const attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD const error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
            return static_cast<int64_t>(FsRemoveEntryResult::RemovedOrMissing);
        }
        errno = error == ERROR_ACCESS_DENIED ? EACCES : EIO;
        return static_cast<int64_t>(FsRemoveEntryResult::IoFailure);
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0) {
            return static_cast<int64_t>(FsRemoveEntryResult::NotRemovableFileEntry);
        }
        if (_rmdir(path) == 0) {
            return static_cast<int64_t>(FsRemoveEntryResult::RemovedOrMissing);
        }
    } else if (_unlink(path) == 0) {
        return static_cast<int64_t>(FsRemoveEntryResult::RemovedOrMissing);
    }
#else
    struct stat entry {};
    if (lstat(path, &entry) != 0) {
        return static_cast<int64_t>(errno == ENOENT || errno == ENOTDIR
                                        ? FsRemoveEntryResult::RemovedOrMissing
                                        : FsRemoveEntryResult::IoFailure);
    }
    if (!S_ISREG(entry.st_mode) && !S_ISLNK(entry.st_mode)) {
        return static_cast<int64_t>(FsRemoveEntryResult::NotRemovableFileEntry);
    }
    if (unlink(path) == 0) {
        return static_cast<int64_t>(FsRemoveEntryResult::RemovedOrMissing);
    }
#endif
    return static_cast<int64_t>(errno == ENOENT || errno == ENOTDIR
                                    ? FsRemoveEntryResult::RemovedOrMissing
                                    : FsRemoveEntryResult::IoFailure);
}

}  // namespace vj::runtime

#endif  // VJ_RUNTIME_FS_REMOVE_ENTRY_HPP
