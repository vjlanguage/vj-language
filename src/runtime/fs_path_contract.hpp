#ifndef VJ_RUNTIME_FS_PATH_CONTRACT_HPP
#define VJ_RUNTIME_FS_PATH_CONTRACT_HPP

#include <cstddef>
#include <cstring>

namespace vj::runtime {

inline bool fs_string_matches_length(const char* value, std::size_t length) {
    return value && std::strlen(value) == length;
}

inline bool fs_path_matches_length(const char* path, std::size_t length) {
    return length > 0 && fs_string_matches_length(path, length);
}

}  // namespace vj::runtime

#endif  // VJ_RUNTIME_FS_PATH_CONTRACT_HPP
