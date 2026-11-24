/**
 * @file path.h
 * @brief VJ Path and Filesystem Library
 * 
 * Provides path manipulation and filesystem operations:
 * - Path manipulation (join, normalize, relative, absolute)
 * - Path components (basename, dirname, extension)
 * - File operations (read, write, copy, move, delete)
 * - Directory operations (create, list, walk)
 * - File metadata (size, timestamps, permissions)
 * - Temporary files/directories
 */

#ifndef VJ_PATH_HPP
#define VJ_PATH_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include "vj/dir.hpp"

// ============================================================================
// Path Separator
// ============================================================================

#ifdef _WIN32
#define VJ_PATH_SEP '\\'
#define VJ_PATH_SEP_STR "\\"
#else
#define VJ_PATH_SEP '/'
#define VJ_PATH_SEP_STR "/"
#endif

#ifndef VJ_PATH_MAX
#define VJ_PATH_MAX 4096
#endif

// ============================================================================
// File Info
// ============================================================================

/**
 * @brief File information structure
 */
struct VjFileInfo {
    char path[VJ_PATH_MAX];    ///< Full path
    VjFileType type;           ///< File type
    size_t size;               ///< Size in bytes
    time_t atime;              ///< Access time
    time_t mtime;              ///< Modification time
    time_t ctime;              ///< Status change time (creation on Windows)
    mode_t mode;               ///< File mode/permissions
#ifdef _WIN32
    uint64_t uid;              ///< Platform owner identifier (not exposed by Win32)
    uint64_t gid;              ///< Platform group identifier (not exposed by Win32)
    uint64_t inode;            ///< Platform file identifier
    uint64_t device;            ///< Platform volume identifier
    uint64_t nlinks;            ///< Platform link count
#else
    uid_t uid;                 ///< Owner user ID
    gid_t gid;                 ///< Owner group ID
    ino_t inode;               ///< Inode number
    dev_t device;              ///< Device ID
    nlink_t nlinks;            ///< Number of hard links
#endif
};

// ============================================================================
// Path Manipulation
// ============================================================================

/**
 * @brief Join two paths
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param base Base path
 * @param path Path to join
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_join(char* buffer, size_t buffer_size, 
                   const char* base, const char* path);

/**
 * @brief Join multiple paths (variadic)
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param first First path component
 * @param ... Additional components, terminated by NULL
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_join_v(char* buffer, size_t buffer_size, const char* first, ...);

/**
 * @brief Normalize a path (resolve . and ..)
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param path Path to normalize
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_normalize(char* buffer, size_t buffer_size, const char* path);

/**
 * @brief Get absolute path
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param path Relative or absolute path
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_absolute(char* buffer, size_t buffer_size, const char* path);

/**
 * @brief Get relative path from base to target
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param base Base path
 * @param target Target path
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_relative(char* buffer, size_t buffer_size,
                       const char* base, const char* target);

// ============================================================================
// Path Components
// ============================================================================

/**
 * @brief Get directory component of path
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param path Path
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_dirname(char* buffer, size_t buffer_size, const char* path);

/**
 * @brief Get base name (file name) component of path
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param path Path
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_basename(char* buffer, size_t buffer_size, const char* path);

/**
 * @brief Get file extension
 * @param path Path
 * @return Pointer to extension (within path string) or NULL if none
 */
const char* vj_path_extension(const char* path);

/**
 * @brief Get file stem (filename without extension)
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param path Path
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_stem(char* buffer, size_t buffer_size, const char* path);

/**
 * @brief Change extension of a path
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @param path Original path
 * @param new_ext New extension (with or without leading dot)
 * @return Pointer to buffer or NULL on error
 */
char* vj_path_with_extension(char* buffer, size_t buffer_size,
                             const char* path, const char* new_ext);

// ============================================================================
// Path Queries
// ============================================================================

/**
 * @brief Check if path is absolute
 */
bool vj_path_is_absolute(const char* path);

/**
 * @brief Check if path is relative
 */
bool vj_path_is_relative(const char* path);

/**
 * @brief Check if path has extension
 */
bool vj_path_has_extension(const char* path, const char* ext);

/**
 * @brief Compare paths (case-sensitive on Unix, case-insensitive on Windows)
 */
bool vj_path_equals(const char* path1, const char* path2);

/**
 * @brief Check if child is under parent directory
 */
bool vj_path_starts_with(const char* path, const char* prefix);

// ============================================================================
// File Existence and Type
// ============================================================================

// These three names are also owned by the platform facade and retain its
// exported C ABI until that shared boundary is migrated.
#ifdef __cplusplus
extern "C" {
#endif
/**
 * @brief Check if path exists
 */
bool vj_path_exists(const char* path);

/**
 * @brief Check if path is a file
 */
bool vj_path_is_file(const char* path);

/**
 * @brief Check if path is a directory
 */
bool vj_path_is_dir(const char* path);
#ifdef __cplusplus
}
#endif

/**
 * @brief Check if path is a symbolic link
 */
bool vj_path_is_symlink(const char* path);

/**
 * @brief Get file type
 */
VjFileType vj_path_type(const char* path);

// ============================================================================
// File Information
// ============================================================================

/**
 * @brief Get file information
 * @param path File path
 * @param info Output info structure
 * @return true on success
 */
bool vj_file_info(const char* path, VjFileInfo* info);

/**
 * @brief Get file size
 * @return File size in bytes, or -1 on error
 */
ssize_t vj_file_size(const char* path);

/**
 * @brief Get file modification time
 */
time_t vj_file_mtime(const char* path);

// ============================================================================
// File Operations
// ============================================================================

/**
 * @brief Read entire file into buffer
 * @param path File path
 * @param size Output size (can be NULL)
 * @return Allocated buffer with file contents, or NULL on error
 *         Caller must free the buffer
 */
char* vj_file_read(const char* path, size_t* size);

/**
 * @brief Read file as text (null-terminated)
 * @param path File path
 * @return Allocated string, or NULL on error
 */
char* vj_file_read_text(const char* path);

/**
 * @brief Write buffer to file
 * @param path File path
 * @param data Data to write
 * @param size Data size
 * @return true on success
 */
bool vj_file_write(const char* path, const void* data, size_t size);

/**
 * @brief Write text to file
 * @param path File path
 * @param text Text to write
 * @return true on success
 */
bool vj_file_write_text(const char* path, const char* text);

/**
 * @brief Append data to file
 */
bool vj_file_append(const char* path, const void* data, size_t size);

/**
 * @brief Append text to file
 */
bool vj_file_append_text(const char* path, const char* text);

/**
 * @brief Copy file
 * @param src Source path
 * @param dst Destination path
 * @return true on success
 */
bool vj_file_copy(const char* src, const char* dst);

/**
 * @brief Move/rename file
 * @param src Source path
 * @param dst Destination path
 * @return true on success
 */
bool vj_file_move(const char* src, const char* dst);

/**
 * @brief Delete file
 * @param path File path
 * @return true on success
 */
bool vj_file_delete(const char* path);

/**
 * @brief Touch file (create if not exists, update mtime if exists)
 */
bool vj_file_touch(const char* path);

// ============================================================================
// Directory Operations
// ============================================================================

/**
 * @brief Create directory
 * @param path Directory path
 * @param recursive Create parent directories if true
 * @return true on success
 */
bool vj_dir_create(const char* path, bool recursive);

/**
 * @brief Create directory (alias for vj_dir_create with recursive=true)
 */
bool vj_mkdir_p(const char* path);

/**
 * @brief Delete empty directory
 */
bool vj_dir_delete(const char* path);

/**
 * @brief Delete directory recursively
 */
bool vj_dir_delete_recursive(const char* path);

/**
 * @brief List directory contents
 * @param path Directory path
 * @param entries Output array of entries (caller must free each entry.name and the array)
 * @param count Output count
 * @return true on success
 */
bool vj_dir_list(const char* path, VjDirEntry** entries, size_t* count);

/**
 * @brief Free directory entry array from vj_dir_list
 */
void vj_dir_list_free(VjDirEntry* entries, size_t count);

// ============================================================================
// Directory Walking
// ============================================================================

/**
 * @brief Walk callback function
 * @param path Full path
 * @param entry Directory entry
 * @param depth Directory depth (0 = start directory)
 * @param user_data User data
 * @return true to continue walking, false to stop
 */
using VjWalkCallback = bool(const char* path, const VjDirEntry* entry,
                            int depth, void* user_data);

/**
 * @brief Walk options
 */
struct VjWalkOptions {
    int max_depth;             ///< Maximum depth (-1 = unlimited)
    bool follow_symlinks;      ///< Follow symbolic links
    bool include_hidden;       ///< Include hidden files (starting with .)
    bool dirs_first;           ///< Visit directories before their contents
};

/**
 * @brief Walk directory tree
 * @param path Start path
 * @param callback Callback function
 * @param user_data User data passed to callback
 * @param options Walk options (can be NULL for defaults)
 * @return true if walk completed, false if stopped or error
 */
bool vj_dir_walk(const char* path, VjWalkCallback* callback,
                 void* user_data, const VjWalkOptions* options);

// ============================================================================
// Glob Pattern Matching
// ============================================================================

/**
 * @brief Match path against glob pattern
 * @param pattern Glob pattern (supports *, ?, [abc], [a-z])
 * @param path Path to match
 * @return true if matches
 */
bool vj_glob_match(const char* pattern, const char* path);

/**
 * @brief Find files matching glob pattern
 * @param pattern Glob pattern
 * @param matches Output array of matching paths
 * @param count Output count
 * @return true on success
 */
bool vj_glob(const char* pattern, char*** matches, size_t* count);

/**
 * @brief Free glob results
 */
void vj_glob_free(char** matches, size_t count);

// ============================================================================
// Temporary Files and Directories
// ============================================================================

/**
 * @brief Create temporary file
 * @param buffer Output buffer for path
 * @param buffer_size Buffer size
 * @param prefix Optional prefix (can be NULL)
 * @param suffix Optional suffix (can be NULL)
 * @return File descriptor, or -1 on error
 */
int vj_temp_file(char* buffer, size_t buffer_size,
                 const char* prefix, const char* suffix);

/**
 * @brief Create temporary directory
 * @param buffer Output buffer for path
 * @param buffer_size Buffer size
 * @param prefix Optional prefix (can be NULL)
 * @return Pointer to buffer or NULL on error
 */
char* vj_temp_dir(char* buffer, size_t buffer_size, const char* prefix);

/**
 * @brief Get system temporary directory
 */
const char* vj_temp_path(void);

// ============================================================================
// Special Directories
// ============================================================================

/**
 * @brief Get current working directory
 */
char* vj_getcwd(char* buffer, size_t buffer_size);

/**
 * @brief Change current working directory
 */
bool vj_chdir(const char* path);

/**
 * @brief Get home directory
 */
const char* vj_home_dir(void);

/**
 * @brief Expand ~ to home directory
 */
char* vj_path_expand_home(char* buffer, size_t buffer_size, const char* path);

// ============================================================================
// Permissions
// ============================================================================

/**
 * @brief Check if path is readable
 */
bool vj_path_readable(const char* path);

/**
 * @brief Check if path is writable
 */
bool vj_path_writable(const char* path);

/**
 * @brief Check if path is executable
 */
bool vj_path_executable(const char* path);

/**
 * @brief Set file permissions
 */
bool vj_chmod(const char* path, mode_t mode);

#endif // VJ_PATH_H
