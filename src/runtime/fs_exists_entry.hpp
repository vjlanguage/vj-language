#ifndef VJ_RUNTIME_FS_EXISTS_ENTRY_HPP
#define VJ_RUNTIME_FS_EXISTS_ENTRY_HPP

#include <cstddef>
#include <sys/stat.h>

#include "runtime/fs_path_contract.hpp"

namespace vj::runtime {

inline bool fs_exists_entry(const char* path, std::size_t length) {
    if (!fs_path_matches_length(path, length)) return false;

    struct stat status {};
    return stat(path, &status) == 0;
}

}  // namespace vj::runtime

#endif  // VJ_RUNTIME_FS_EXISTS_ENTRY_HPP
