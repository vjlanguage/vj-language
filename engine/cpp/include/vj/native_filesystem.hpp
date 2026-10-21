#pragma once
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <span>
#include <string>
#include <system_error>
#include <variant>
#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace vj::engine::cpp {
enum class NativeFilesystemOperation {
    AbsolutePath, Canonicalize, Exists, Metadata, IsFile, IsDirectory,
    CreateDirectory, WriteBytes, WriteBytesNew, RemoveFile, CommitFile
};
struct NativeFileMetadata {
    bool is_file, is_directory;
    std::int64_t length, modified_unix_seconds;
};
// Detached native output only. No ValueStore, task, or source type enters here.
using NativeFilesystemResult = std::variant<bool, std::string, NativeFileMetadata, std::error_code>;
inline NativeFilesystemResult native_filesystem_call(NativeFilesystemOperation operation,
    const std::filesystem::path& cwd, std::string_view raw,
    std::span<const std::uint8_t> contents = {}) {
    if (raw.empty() || raw.find('\0') != std::string_view::npos)
        return std::make_error_code(std::errc::invalid_argument);
    std::filesystem::path path{raw};
    if (path.is_relative()) path = cwd / path;
    using O = NativeFilesystemOperation;
    if (operation == O::AbsolutePath) return path.lexically_normal().string();
    if (operation == O::Canonicalize) {
        std::error_code failure;
        auto result = std::filesystem::canonical(path, failure);
        if (failure) return failure;
        return result.string();
    }
#if defined(__unix__) || defined(__APPLE__)
    const auto native = path.string();
    const auto os_error = [](int code) { return std::error_code(code, std::generic_category()); };
    if (operation == O::WriteBytes || operation == O::WriteBytesNew) {
        int fd;
        const bool exclusive = operation == O::WriteBytesNew;
        do { fd = ::open(native.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC |
            (exclusive ? O_EXCL : O_TRUNC), 0666); } while (fd < 0 && errno == EINTR);
        if (fd < 0) {
            if (exclusive && errno == EEXIST) return false;
            return os_error(errno);
        }
        struct Descriptor { int fd; ~Descriptor() { if (fd >= 0) ::close(fd); } } owner{fd};
        std::size_t offset = 0;
        while (offset < contents.size()) {
            const auto count = std::min(contents.size() - offset,
                static_cast<std::size_t>(std::numeric_limits<ssize_t>::max()));
            const auto written = ::write(fd, contents.data() + offset, count);
            if (written < 0 && errno == EINTR) continue;
            if (written <= 0) return os_error(written < 0 ? errno : EIO);
            offset += static_cast<std::size_t>(written);
        }
        owner.fd = -1;
        if (::close(fd) < 0) return os_error(errno);
        return true;
    }
    struct stat status{};
    int queried;
    do { queried = ::stat(native.c_str(), &status); } while (queried < 0 && errno == EINTR);
    if (operation == O::CreateDirectory) {
        if (queried == 0 && S_ISDIR(status.st_mode)) return true;
        if (::mkdir(native.c_str(), 0777) == 0) return true;
        const auto failure = errno;
        if (failure == EEXIST && ::stat(native.c_str(), &status) == 0 && S_ISDIR(status.st_mode))
            return true;
        return os_error(failure);
    }
    if (queried < 0) {
        const auto failure = errno;
        if ((failure == ENOENT || failure == ENOTDIR) && operation != O::Metadata)
            return operation == O::RemoveFile;
        return os_error(failure);
    }
    switch (operation) {
    case O::Exists: return true;
    case O::IsFile: return bool(S_ISREG(status.st_mode));
    case O::IsDirectory: return bool(S_ISDIR(status.st_mode));
    case O::RemoveFile:
        if (!S_ISREG(status.st_mode)) return std::make_error_code(std::errc::invalid_argument);
        if (::unlink(native.c_str()) < 0 && errno != ENOENT) return os_error(errno);
        return true;
    case O::Metadata:
        if (status.st_size < 0) return std::make_error_code(std::errc::value_too_large);
        return NativeFileMetadata{bool(S_ISREG(status.st_mode)), bool(S_ISDIR(status.st_mode)),
            static_cast<std::int64_t>(status.st_size), static_cast<std::int64_t>(status.st_mtime)};
    default: break;
    }
#endif
    return std::make_error_code(std::errc::not_supported);
}
} // namespace vj::engine::cpp
