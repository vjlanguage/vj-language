#ifndef VJ_RUNTIME_FS_CREATE_DIRECTORY_HPP
#define VJ_RUNTIME_FS_CREATE_DIRECTORY_HPP

#include <cstddef>
#include <filesystem>
#include <system_error>

#include "runtime/fs_path_contract.hpp"

namespace vj::runtime {

inline bool fs_create_directory(const char* path, std::size_t length) {
    if (!fs_path_matches_length(path, length)) return false;

    std::error_code error;
    if (std::filesystem::create_directory(path, error)) return true;
    if (error && error != std::errc::file_exists) return false;

    error.clear();
    return std::filesystem::is_directory(path, error) && !error;
}

inline bool fs_create_directory(const char* path) {
    return path && fs_create_directory(path, std::strlen(path));
}

}  // namespace vj::runtime

#endif  // VJ_RUNTIME_FS_CREATE_DIRECTORY_HPP
