/**
 * @file io.h
 * @brief I/O operations for the VJ runtime
 * 
 * Provides file I/O, console I/O, and stream operations
 * for VJ programs.
 */

#ifndef VJ_IO_HPP
#define VJ_IO_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// ============================================================================
// Forward Declarations
// ============================================================================

// VjValue is defined in vj/value.hpp as a union
// Do not forward declare it here - include value.h if needed

// ============================================================================
// File Types
// ============================================================================

/**
 * File open modes.
 */
// File modes are a bitmask, not a closed enumeration: callers may combine
// any of these flags. Keep the storage type explicit so static analyzers do
// not reject valid combinations such as READ | WRITE | BINARY.
#ifdef __cplusplus
using VjFileMode = uint32_t;
#else
typedef uint32_t VjFileMode;
#endif
enum {
    VJ_FILE_READ       = 1 << 0,  /**< Read mode */
    VJ_FILE_WRITE      = 1 << 1,  /**< Write mode */
    VJ_FILE_APPEND     = 1 << 2,  /**< Append mode */
    VJ_FILE_CREATE     = 1 << 3,  /**< Create if not exists */
    VJ_FILE_TRUNCATE   = 1 << 4,  /**< Truncate existing */
    VJ_FILE_BINARY     = 1 << 5,  /**< Binary mode */
};

/**
 * Seek origins.
 */
enum VjSeekOrigin {
    VJ_SEEK_SET,  /**< From beginning */
    VJ_SEEK_CUR,  /**< From current position */
    VJ_SEEK_END,  /**< From end */
};

/**
 * VJ file handle.
 */
struct VjFile {
    FILE* handle;          /**< Native file handle */
    char* path;            /**< File path */
    VjFileMode mode;       /**< Open mode */
    bool is_open;          /**< Is file open */
    bool is_eof;           /**< End of file reached */
    int error_code;        /**< Last error code */
};

// ============================================================================
// File Operations
// ============================================================================

/**
 * Open a file.
 * @param path File path
 * @param mode Open mode flags
 * @return File handle or NULL on error
 */
VjFile* vj_file_open(const char* path, VjFileMode mode);

/**
 * Close a file.
 * @param file File to close
 */
void vj_file_close(VjFile* file);

/**
 * Read from file.
 * @param file File to read
 * @param buffer Buffer to read into
 * @param size Max bytes to read
 * @return Bytes read or -1 on error
 */
int64_t vj_file_read(VjFile* file, void* buffer, size_t size);

/**
 * Read line from file.
 * @param file File to read
 * @param buffer Buffer for line
 * @param max_len Max line length
 * @return Line length or -1 on error/EOF
 */
int64_t vj_file_read_line(VjFile* file, char* buffer, size_t max_len);

/**
 * Read entire file to string.
 * @param path File path
 * @param out_size Output size (optional)
 * @return File contents or NULL
 */
char* vj_file_read_all(const char* path, size_t* out_size);

/**
 * Write to file.
 * @param file File to write
 * @param data Data to write
 * @param size Bytes to write
 * @return Bytes written or -1 on error
 */
int64_t vj_file_write(VjFile* file, const void* data, size_t size);

/**
 * Write string to file.
 * @param file File to write
 * @param str String to write
 * @return Bytes written or -1 on error
 */
int64_t vj_file_write_string(VjFile* file, const char* str);

/**
 * Flush file buffer.
 * @param file File to flush
 * @return true on success
 */
bool vj_file_flush(VjFile* file);

/**
 * Seek in file.
 * @param file File to seek
 * @param offset Offset
 * @param origin Seek origin
 * @return true on success
 */
bool vj_file_seek(VjFile* file, int64_t offset, VjSeekOrigin origin);

/**
 * Get current position in file.
 * @param file The file
 * @return Current position or -1 on error
 */
int64_t vj_file_tell(VjFile* file);

/**
 * Get file size.
 * @param file The file
 * @return File size or -1 on error
 */
int64_t vj_file_size(VjFile* file);

/**
 * Check if at end of file.
 * @param file The file
 * @return true if at EOF
 */
bool vj_file_eof(VjFile* file);

// ============================================================================
// File System Operations
// ============================================================================

/**
 * Check if file exists.
 * @param path File path
 * @return true if exists
 */
bool vj_file_exists(const char* path);

/**
 * Check if path is a directory.
 * @param path Path to check
 * @return true if directory
 */
bool vj_is_directory(const char* path);

/**
 * Create directory.
 * @param path Directory path
 * @return true on success
 */
bool vj_mkdir(const char* path);

/**
 * Remove file or empty directory.
 * @param path Path to remove
 * @return true on success
 */
bool vj_remove(const char* path);

/**
 * Rename/move file.
 * @param old_path Old path
 * @param new_path New path
 * @return true on success
 */
bool vj_rename(const char* old_path, const char* new_path);

// ============================================================================
// Console I/O
// ============================================================================

/**
 * Print to stdout.
 * @param format Printf-style format
 * @param ... Format arguments
 */
void vj_print(const char* format, ...);

/**
 * Print line to stdout.
 * @param format Printf-style format
 * @param ... Format arguments
 */
void vj_println(const char* format, ...);

/**
 * Print to stderr.
 * @param format Printf-style format
 * @param ... Format arguments
 */
void vj_eprint(const char* format, ...);

/**
 * Read line from stdin.
 * @param buffer Buffer for input
 * @param max_len Max length
 * @return Characters read or -1 on error
 */
int64_t vj_read_line(char* buffer, size_t max_len);

/**
 * Read single character from stdin.
 * @return Character or -1 on error/EOF
 */
int vj_getchar(void);

// ============================================================================
// Standard Streams
// ============================================================================

/**
 * Get stdin file handle.
 * @return stdin as VjFile
 */
VjFile* vj_stdin(void);

/**
 * Get stdout file handle.
 * @return stdout as VjFile
 */
VjFile* vj_stdout(void);

/**
 * Get stderr file handle.
 * @return stderr as VjFile
 */
VjFile* vj_stderr(void);

#endif /* VJ_IO_H */
