#pragma once
#include "vj/utf8_scalars.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <variant>
#include <vector>
#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace vj::engine::cpp {
enum class NativeFilesystemOperation {
    AbsolutePath, Canonicalize, Exists, Metadata, IsFile, IsDirectory,
    CreateDirectory, WriteBytes, WriteBytesNew, RemoveFile, CommitFile, ReadText, ReadBytes, HttpsTransfer, WritePrivateBytes, TryLock, Unlock
};
struct NativeFileMetadata {
    bool is_file, is_directory;
    std::int64_t length, modified_unix_seconds, modified_unix_milliseconds;
};
// Detached native output only. No ValueStore, task, or source type enters here.
using NativeFilesystemResult = std::variant<bool, std::string, std::vector<std::uint8_t>, NativeFileMetadata, std::error_code>;
#if defined(__unix__) || defined(__APPLE__)
inline bool native_filesystem_is_probe(NativeFilesystemOperation operation) noexcept {
    using O = NativeFilesystemOperation;
    return operation==O::Exists || operation==O::IsFile || operation==O::IsDirectory;
}
inline NativeFilesystemResult native_filesystem_probe(NativeFilesystemOperation operation,const char* path) {
    struct stat status{};
    int result;
    do { result=::stat(path,&status); } while(result<0 && errno==EINTR);
    if(result<0){
        const auto failure=errno;
        if(failure==ENOENT || failure==ENOTDIR)return false;
        return std::error_code(failure,std::generic_category());
    }
    using O = NativeFilesystemOperation;
    if(operation==O::Exists)return true;
    if(operation==O::IsFile)return bool(S_ISREG(status.st_mode));
    return bool(S_ISDIR(status.st_mode));
}
#endif
inline NativeFilesystemResult native_filesystem_call(NativeFilesystemOperation operation,
    const std::filesystem::path& cwd, std::string_view raw,
    std::span<const std::uint8_t> contents = {}, std::size_t read_limit = 0) {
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
    if(native_filesystem_is_probe(operation))return native_filesystem_probe(operation,native.c_str());
    const auto os_error = [](int code) { return std::error_code(code, std::generic_category()); };
    if (operation == O::WriteBytes || operation == O::WriteBytesNew || operation == O::WritePrivateBytes) {
        const bool exclusive = operation == O::WriteBytesNew;
        const bool private_replace = operation == O::WritePrivateBytes;
        struct TemporaryPath {
            std::string name;
            bool remove_on_failure = false;
            ~TemporaryPath() {
                if (remove_on_failure && !name.empty()) ::unlink(name.c_str());
            }
        } temporary;
        int fd;
        if (private_replace) {
            std::string pattern = native + ".XXXXXX";
            fd = ::mkstemp(pattern.data());
            if (fd >= 0) {
                temporary.name = std::move(pattern);
                temporary.remove_on_failure = true;
            }
        } else {
            if (exclusive) temporary.name = native;
            do { fd = ::open(native.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC |
                (exclusive ? O_EXCL : O_TRUNC), 0666); } while (fd < 0 && errno == EINTR);
            if (fd >= 0 && exclusive) temporary.remove_on_failure = true;
        }
        if (fd < 0) {
            if (exclusive && errno == EEXIST) return false;
            return os_error(errno);
        }
        struct Descriptor { int fd; ~Descriptor() { if (fd >= 0) ::close(fd); } } owner{fd};
        if (private_replace && (::fcntl(fd, F_SETFD, FD_CLOEXEC) < 0 || ::fchmod(fd, 0600) < 0))
            return os_error(errno);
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
        if (private_replace) {
            if (::rename(temporary.name.c_str(), native.c_str()) < 0) return os_error(errno);
        }
        temporary.remove_on_failure = false;
        return true;
    }
    struct stat status{};
    int queried;
    if (operation == O::RemoveFile) {
        do { queried = ::lstat(native.c_str(), &status); } while (queried < 0 && errno == EINTR);
    } else {
        do { queried = ::stat(native.c_str(), &status); } while (queried < 0 && errno == EINTR);
    }
    if (operation == O::CreateDirectory) {
        if (queried == 0 && S_ISDIR(status.st_mode)) return true;
        if (queried == 0) return false;
        if (::mkdir(native.c_str(), 0777) == 0) return true;
        const auto failure = errno;
        if (failure == EEXIST) {
            do { queried = ::stat(native.c_str(), &status); } while (queried < 0 && errno == EINTR);
            if (queried == 0) return S_ISDIR(status.st_mode);
        }
        return os_error(failure);
    }
    if (queried < 0) {
        const auto failure = errno;
        if ((failure == ENOENT || failure == ENOTDIR) && operation != O::Metadata &&
            operation != O::ReadText && operation != O::ReadBytes)
            return operation == O::RemoveFile;
        return os_error(failure);
    }
    switch (operation) {
    case O::ReadText: {
        if (!S_ISREG(status.st_mode)) return std::make_error_code(std::errc::invalid_argument);
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        const auto length = file.tellg();
        if (length < 0 || static_cast<std::uintmax_t>(length) > std::string{}.max_size())
            return std::make_error_code(std::errc::io_error);
        std::string data(static_cast<std::size_t>(length), '\0');
        if (!file.seekg(0) || !file.read(data.data(), static_cast<std::streamsize>(data.size())))
            return std::make_error_code(std::errc::io_error);
        if (!valid_utf8(data))
            return std::make_error_code(std::errc::illegal_byte_sequence);
        return data;
    }
    case O::ReadBytes: {
        if (!S_ISREG(status.st_mode) || read_limit == 0 || read_limit > 64 * 1024 * 1024)
            return std::make_error_code(std::errc::invalid_argument);
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        const auto length = file.tellg();
        if (length < 0) return std::make_error_code(std::errc::io_error);
        if (static_cast<std::uintmax_t>(length) > read_limit)
            return std::make_error_code(std::errc::value_too_large);
        std::vector<std::uint8_t> data(static_cast<std::size_t>(length));
        if (!file.seekg(0) || (!data.empty() && !file.read(
                reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()))))
            return std::make_error_code(std::errc::io_error);
        return data;
    }
    case O::RemoveFile:
        if (!S_ISREG(status.st_mode) && !S_ISLNK(status.st_mode)) return false;
        if (::unlink(native.c_str()) < 0 && errno != ENOENT) return os_error(errno);
        return true;
    case O::Metadata:
        if (status.st_size < 0) return std::make_error_code(std::errc::value_too_large);
#if defined(__APPLE__)
        return NativeFileMetadata{bool(S_ISREG(status.st_mode)), bool(S_ISDIR(status.st_mode)),
            static_cast<std::int64_t>(status.st_size), static_cast<std::int64_t>(status.st_mtime),
            static_cast<std::int64_t>(status.st_mtimespec.tv_sec) * 1000 +
                static_cast<std::int64_t>(status.st_mtimespec.tv_nsec / 1000000)};
#else
        return NativeFileMetadata{bool(S_ISREG(status.st_mode)), bool(S_ISDIR(status.st_mode)),
            static_cast<std::int64_t>(status.st_size), static_cast<std::int64_t>(status.st_mtime),
            static_cast<std::int64_t>(status.st_mtim.tv_sec) * 1000 +
                static_cast<std::int64_t>(status.st_mtim.tv_nsec / 1000000)};
#endif
    default: break;
    }
#endif
    return std::make_error_code(std::errc::not_supported);
}
} // namespace vj::engine::cpp
