/**
 * @file dir.h
 * @brief Narrow public directory-handle API.
 */

#ifndef VJ_DIR_HPP
#define VJ_DIR_HPP

#include <stdbool.h>
#include <stddef.h>

#ifndef VJ_PATH_MAX
#define VJ_PATH_MAX 4096
#endif

enum class VjFileType : int {
    VJ_FILE_UNKNOWN,
    VJ_FILE_REGULAR,
    VJ_FILE_DIRECTORY,
    VJ_FILE_SYMLINK,
    VJ_FILE_BLOCK,
    VJ_FILE_CHAR,
    VJ_FILE_FIFO,
    VJ_FILE_SOCKET
};

struct VjDirEntry {
    char name[256];
    char path[VJ_PATH_MAX];
    VjFileType type;
};

struct VjDir;

VjDir* vj_dir_open(const char* path);
VjDir* vj_dir_open_checked(const char* path, int* native_error);
bool vj_dir_read(VjDir* dir, VjDirEntry* entry);
void vj_dir_close(VjDir* dir);

#endif /* VJ_DIR_H */
