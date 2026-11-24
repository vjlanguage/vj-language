#ifndef VJ_RUNTIME_FS_ABSOLUTE_PATH_HPP
#define VJ_RUNTIME_FS_ABSOLUTE_PATH_HPP

#include <cstddef>
#include <filesystem>
#include <optional>

#include "runtime/fs_path_contract.hpp"

namespace vj::runtime {

inline std::optional<std::filesystem::path> fs_absolute_path(
    const std::filesystem::path& current_directory,
    const char* path,
    std::size_t length
) {
    if (!current_directory.is_absolute() || !fs_path_matches_length(path, length)) {
        return std::nullopt;
    }

    const std::filesystem::path requested(path);
    const auto absolute = requested.is_absolute() ? requested : current_directory / requested;
    auto normalized = absolute.lexically_normal();
    if (normalized != normalized.root_path() && normalized.filename().empty()) {
        normalized = normalized.parent_path();
    }
    return normalized;
}

}  // namespace vj::runtime

#endif  // VJ_RUNTIME_FS_ABSOLUTE_PATH_HPP
