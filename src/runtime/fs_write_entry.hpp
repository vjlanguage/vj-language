#ifndef VJ_RUNTIME_FS_WRITE_ENTRY_HPP
#define VJ_RUNTIME_FS_WRITE_ENTRY_HPP

#include <cstddef>
#include <cstdio>

#include "runtime/fs_path_contract.hpp"

namespace vj::runtime {

inline bool fs_write_entry(
    const char* path,
    std::size_t path_length,
    const char* contents,
    std::size_t contents_length,
    bool append
) {
    if (!fs_path_matches_length(path, path_length) ||
        (!contents && contents_length != 0)) {
        return false;
    }

    std::FILE* const file = std::fopen(path, append ? "ab" : "wb");
    if (!file) return false;

    std::size_t const written = contents_length == 0
        ? 0
        : std::fwrite(contents, 1, contents_length, file);
    int const close_result = std::fclose(file);
    return written == contents_length && close_result == 0;
}

}  // namespace vj::runtime

#endif  // VJ_RUNTIME_FS_WRITE_ENTRY_HPP
