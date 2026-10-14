/**
 * @file path.cpp
 * @brief VJ Path and Filesystem Library Implementation
 */

#define _DEFAULT_SOURCE  // NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming): required feature-test macro.
#define _BSD_SOURCE      // NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp,readability-identifier-naming): required feature-test macro.

#include "../utils/vj_alloc.hpp"
#include "vj/dir.hpp"
#include "vj/path.hpp"
#include "vj/platform.hpp"
#include "vj/path_legacy_impl.hpp"

#include <cstdlib>

#include <cstring>
#include <strings.h> // NOLINT(misc-include-cleaner): POSIX case-insensitive path comparison.
#include <cstdio>
#include <cerrno>
#include <cstdarg>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/time.h>

// NOLINTBEGIN(misc-include-cleaner): POSIX filesystem APIs are selected by
// platform conditionals below and clang-tidy cannot model every branch.

static char* vj_path_next_token(char* input, const char* delimiters, char** state) {
#ifdef _WIN32
    return strtok_s(input, delimiters, state);
#else
    return strtok_r(input, delimiters, state);
#endif
}

#define vj_path_join vj_path_join_impl
#define vj_path_join_v vj_path_join_v_impl
#define vj_path_normalize vj_path_normalize_impl
#define vj_path_absolute vj_path_absolute_impl
#define vj_path_relative vj_path_relative_impl
#define vj_path_dirname vj_path_dirname_impl
#define vj_path_basename vj_path_basename_impl
#define vj_path_extension vj_path_extension_impl
#define vj_path_stem vj_path_stem_impl
#define vj_path_with_extension vj_path_with_extension_impl
#define vj_path_is_absolute vj_path_is_absolute_impl
#define vj_path_is_relative vj_path_is_relative_impl
#define vj_path_has_extension vj_path_has_extension_impl
#define vj_path_equals vj_path_equals_impl
#define vj_path_starts_with vj_path_starts_with_impl
#define vj_path_exists vj_path_exists_impl
#define vj_path_is_file vj_path_is_file_impl
#define vj_path_is_dir vj_path_is_dir_impl
#define vj_path_is_symlink vj_path_is_symlink_impl
#define vj_path_type vj_path_type_impl
#define vj_file_info vj_file_info_impl
#define vj_file_size vj_file_size_impl
#define vj_file_mtime vj_file_mtime_impl
#define vj_file_read vj_file_read_impl
#define vj_file_read_text vj_file_read_text_impl
#define vj_file_write vj_file_write_impl
#define vj_file_write_text vj_file_write_text_impl
#define vj_file_append vj_file_append_impl
#define vj_file_append_text vj_file_append_text_impl
#define vj_file_copy vj_file_copy_impl
#define vj_file_move vj_file_move_impl
#define vj_file_delete vj_file_delete_impl
#define vj_file_touch vj_file_touch_impl
#define vj_dir_create vj_dir_create_impl
#define vj_mkdir_p vj_mkdir_p_impl
#define vj_dir_delete vj_dir_delete_impl
#define vj_dir_delete_recursive vj_dir_delete_recursive_impl
#define vj_dir_list vj_dir_list_impl
#define vj_dir_list_free vj_dir_list_free_impl
#define vj_dir_walk vj_dir_walk_impl
#define vj_glob_match vj_glob_match_impl
#define vj_glob vj_glob_impl
#define vj_glob_free vj_glob_free_impl
#define vj_temp_file vj_temp_file_impl
#define vj_temp_dir vj_temp_dir_impl
#define vj_temp_path vj_temp_path_impl
#define vj_getcwd vj_getcwd_impl
#define vj_chdir vj_chdir_impl
#define vj_home_dir vj_home_dir_impl
#define vj_path_expand_home vj_path_expand_home_impl
#define vj_path_readable vj_path_readable_impl
#define vj_path_writable vj_path_writable_impl
#define vj_path_executable vj_path_executable_impl
#define vj_chmod vj_chmod_impl

namespace vj::stdlib {


// ============================================================================
// Path Manipulation
// ============================================================================

char* vj_path_join(char* buffer, size_t buffer_size, 
                   const char* base, const char* path) {
    if (!buffer || buffer_size == 0) return nullptr;
    
    // Handle nullptr or empty strings
    if (!base || base[0] == '\0') {
        if (!path || path[0] == '\0') {
            buffer[0] = '\0';
            return buffer;
        }
        strncpy(buffer, path, buffer_size - 1);
        buffer[buffer_size - 1] = '\0';
        return buffer;
    }
    
    if (!path || path[0] == '\0') {
        strncpy(buffer, base, buffer_size - 1);
        buffer[buffer_size - 1] = '\0';
        return buffer;
    }
    
    // If path is absolute, just use it
    if (vj_path_is_absolute(path)) {
        strncpy(buffer, path, buffer_size - 1);
        buffer[buffer_size - 1] = '\0';
        return buffer;
    }

    size_t const base_len = strlen(base);
    size_t const path_len = strlen(path);

    // Check if base ends with separator
    bool const base_has_sep = (base_len > 0 && base[base_len - 1] == VJ_PATH_SEP);

    // Calculate needed size
    size_t const needed = base_len + (base_has_sep ? 0 : 1) + path_len + 1;
    if (needed > buffer_size) return nullptr;
    
    memcpy(buffer, base, base_len);
    size_t position = base_len;
    if (!base_has_sep) {
        buffer[position++] = VJ_PATH_SEP;
    }
    memcpy(buffer + position, path, path_len + 1);
    
    return buffer;
}

char* vj_path_join_v_list_impl(char* buffer, size_t buffer_size, const char* first,
                               va_list args) {
    if (!buffer || buffer_size == 0) return nullptr;
    
    if (!first) {
        buffer[0] = '\0';
        return buffer;
    }
    
    strncpy(buffer, first, buffer_size - 1);
    buffer[buffer_size - 1] = '\0';
    
    const char* part;
    char temp[VJ_PATH_MAX];
    
    while ((part = va_arg(args, const char*)) != nullptr) {
        if (vj_path_join(temp, sizeof(temp), buffer, part)) { // NOLINT(readability-suspicious-call-argument): first argument is the destination buffer.
            strncpy(buffer, temp, buffer_size - 1);
            buffer[buffer_size - 1] = '\0';
        } else {
            return nullptr;
        }
    }
    
    return buffer;
}

char* vj_path_join_v(char* buffer, size_t buffer_size, const char* first, ...) {
    va_list args;
    va_start(args, first);
    char* result = vj_path_join_v_list_impl(buffer, buffer_size, first, args);
    va_end(args);
    return result;
}

char* vj_path_normalize(char* buffer, size_t buffer_size, const char* path) {
    if (!buffer || buffer_size == 0 || !path) return nullptr;
    
    char temp[VJ_PATH_MAX];
    char* parts[256];
    int part_count = 0;
    char* state = nullptr;
    
    strncpy(temp, path, sizeof(temp) - 1);
    temp[sizeof(temp) - 1] = '\0';

    bool const is_absolute = vj_path_is_absolute(temp);

    // Split by separator
    char* token = vj_path_next_token(temp, VJ_PATH_SEP_STR, &state);
    while (token && part_count < 256) {
        if (strcmp(token, ".") == 0) {
            // Skip current directory
        } else if (strcmp(token, "..") == 0) {
            // Go up one level
            if (part_count > 0 && strcmp(parts[part_count - 1], "..") != 0) {
                part_count--;
            } else if (!is_absolute) {
                parts[part_count++] = token;
            }
        } else if (token[0] != '\0') {
            parts[part_count++] = token;
        }
        token = vj_path_next_token(nullptr, VJ_PATH_SEP_STR, &state);
    }
    
    // Rebuild path
    buffer[0] = '\0';
    size_t pos = 0;
    
    if (is_absolute) {
        buffer[pos++] = VJ_PATH_SEP;
        buffer[pos] = '\0';
    }
    
    for (int i = 0; i < part_count; i++) {
        if (i > 0) {
            if (pos + 1 >= buffer_size) return nullptr;
            buffer[pos++] = VJ_PATH_SEP;
        }
        size_t const len = strlen(parts[i]);
        if (pos + len >= buffer_size) return nullptr;
        memcpy(&buffer[pos], parts[i], len + 1);
        pos += len;
    }
    
    if (pos == 0) {
        buffer[0] = '.';
        buffer[1] = '\0';
    }
    
    return buffer;
}

char* vj_path_absolute(char* buffer, size_t buffer_size, const char* path) {
    if (!buffer || buffer_size == 0 || !path) return nullptr;
    
    if (vj_path_is_absolute(path)) {
        return vj_path_normalize(buffer, buffer_size, path);
    }
    
    char cwd[VJ_PATH_MAX];
    if (!vj_getcwd(cwd, sizeof(cwd))) return nullptr;
    
    char temp[VJ_PATH_MAX];
    if (!vj_path_join(temp, sizeof(temp), cwd, path)) return nullptr;
    
    return vj_path_normalize(buffer, buffer_size, temp);
}

char* vj_path_relative(char* buffer, size_t buffer_size,
                       const char* base, const char* target) {
    if (!buffer || buffer_size == 0 || !base || !target) return nullptr;
    
    char abs_base[VJ_PATH_MAX];
    char abs_target[VJ_PATH_MAX];
    
    if (!vj_path_absolute(abs_base, sizeof(abs_base), base)) return nullptr;
    if (!vj_path_absolute(abs_target, sizeof(abs_target), target)) return nullptr;
    
    // Split paths into components
    char base_copy[VJ_PATH_MAX];
    char target_copy[VJ_PATH_MAX];
    memcpy(base_copy, abs_base, strlen(abs_base) + 1);
    memcpy(target_copy, abs_target, strlen(abs_target) + 1);
    
    char* base_parts[256];
    char* target_parts[256];
    int base_count = 0;
    int target_count = 0;
    char* base_state = nullptr;
    char* target_state = nullptr;

    char* tok = vj_path_next_token(base_copy, VJ_PATH_SEP_STR, &base_state);
    while (tok && base_count < 256) {
        base_parts[base_count++] = tok;
        tok = vj_path_next_token(nullptr, VJ_PATH_SEP_STR, &base_state);
    }
    
    memcpy(target_copy, abs_target, strlen(abs_target) + 1);
    tok = vj_path_next_token(target_copy, VJ_PATH_SEP_STR, &target_state);
    while (tok && target_count < 256) {
        target_parts[target_count++] = tok;
        tok = vj_path_next_token(nullptr, VJ_PATH_SEP_STR, &target_state);
    }
    
    // Find common prefix
    int common = 0;
    while (common < base_count && common < target_count &&
           strcmp(base_parts[common], target_parts[common]) == 0) {
        common++;
    }
    
    // Build relative path
    buffer[0] = '\0';
    size_t pos = 0;
    
    // Add ".." for each remaining base component
    for (int i = common; i < base_count; i++) {
        if (pos > 0) {
            buffer[pos++] = VJ_PATH_SEP;
        }
        buffer[pos++] = '.';
        buffer[pos++] = '.';
    }
    
    // Add target components
    for (int i = common; i < target_count; i++) {
        if (pos > 0) {
            buffer[pos++] = VJ_PATH_SEP;
        }
        size_t const len = strlen(target_parts[i]);
        if (pos + len >= buffer_size) return nullptr;
        memcpy(&buffer[pos], target_parts[i], len + 1);
        pos += len;
    }
    
    buffer[pos] = '\0';
    
    if (pos == 0) {
        buffer[0] = '.';
        buffer[1] = '\0';
    }
    
    return buffer;
}

// ============================================================================
// Path Components
// ============================================================================

char* vj_path_dirname(char* buffer, size_t buffer_size, const char* path) {
    if (!buffer || buffer_size == 0 || !path) return nullptr;

    size_t const len = strlen(path);

    // Find last separator
    const char* last_sep = nullptr;
    for (size_t i = len; i > 0; i--) {
        if (path[i - 1] == VJ_PATH_SEP) {
            last_sep = &path[i - 1];
            break;
        }
    }
    
    if (!last_sep) {
        // No separator - directory is current
        buffer[0] = '.';
        buffer[1] = '\0';
    } else if (last_sep == path) {
        // Separator at start - directory is root
        buffer[0] = VJ_PATH_SEP;
        buffer[1] = '\0';
    } else {
        size_t const dir_len = last_sep - path;
        if (dir_len >= buffer_size) return nullptr;
        strncpy(buffer, path, dir_len);
        buffer[dir_len] = '\0';
    }
    
    return buffer;
}

char* vj_path_basename(char* buffer, size_t buffer_size, const char* path) {
    if (!buffer || buffer_size == 0 || !path) return nullptr;
    
    size_t len = strlen(path);
    
    // Skip trailing separators
    while (len > 0 && path[len - 1] == VJ_PATH_SEP) {
        len--;
    }
    
    if (len == 0) {
        buffer[0] = VJ_PATH_SEP;
        buffer[1] = '\0';
        return buffer;
    }
    
    // Find last separator
    const char* start = path;
    for (size_t i = len; i > 0; i--) {
        if (path[i - 1] == VJ_PATH_SEP) {
            start = &path[i];
            break;
        }
    }

    size_t const base_len = len - (start - path);
    if (base_len >= buffer_size) return nullptr;
    
    strncpy(buffer, start, base_len);
    buffer[base_len] = '\0';
    
    return buffer;
}

const char* vj_path_extension(const char* path) {
    if (!path) return nullptr;
    
    const char* base = path;
    size_t const len = strlen(path);

    // Find base name first
    for (size_t i = len; i > 0; i--) {
        if (path[i - 1] == VJ_PATH_SEP) {
            base = &path[i];
            break;
        }
    }
    
    // Find last dot in base name
    const char* dot = nullptr;
    for (const char* p = base; *p; p++) {
        if (*p == '.') dot = p;
    }
    
    // No extension if dot is at start or not found
    if (!dot || dot == base) return nullptr;
    
    return dot + 1;
}

char* vj_path_stem(char* buffer, size_t buffer_size, const char* path) {
    if (!buffer || buffer_size == 0 || !path) return nullptr;
    
    char basename_buf[VJ_PATH_MAX];
    if (!vj_path_basename(basename_buf, sizeof(basename_buf), path)) return nullptr;
    
    const char* ext = vj_path_extension(path);
    size_t stem_len;
    
    if (ext) {
        stem_len = strlen(basename_buf) - strlen(ext) - 1;
    } else {
        stem_len = strlen(basename_buf);
    }
    
    if (stem_len >= buffer_size) return nullptr;
    
    strncpy(buffer, basename_buf, stem_len);
    buffer[stem_len] = '\0';
    
    return buffer;
}

char* vj_path_with_extension(char* buffer, size_t buffer_size,
                             const char* path, const char* new_ext) {
    if (!buffer || buffer_size == 0 || !path) return nullptr;
    
    char dirname_buf[VJ_PATH_MAX];
    char stem_buf[VJ_PATH_MAX];
    
    if (!vj_path_dirname(dirname_buf, sizeof(dirname_buf), path)) return nullptr;
    if (!vj_path_stem(stem_buf, sizeof(stem_buf), path)) return nullptr;
    
    // Build new path
    if (new_ext && new_ext[0] != '\0') {
        const char* ext = new_ext[0] == '.' ? new_ext + 1 : new_ext;
        if (strcmp(dirname_buf, ".") == 0) {
            snprintf(buffer, buffer_size, "%s.%s", stem_buf, ext);
        } else {
            snprintf(buffer, buffer_size, "%s%c%s.%s", dirname_buf, VJ_PATH_SEP, stem_buf, ext);
        }
    } else {
        if (strcmp(dirname_buf, ".") == 0) {
            strncpy(buffer, stem_buf, buffer_size - 1);
            buffer[buffer_size - 1] = '\0';
        } else {
            snprintf(buffer, buffer_size, "%s%c%s", dirname_buf, VJ_PATH_SEP, stem_buf);
        }
    }
    
    return buffer;
}

// ============================================================================
// Path Queries
// ============================================================================

bool vj_path_is_absolute(const char* path) {
    if (!path || path[0] == '\0') return false;
    
#ifdef _WIN32
    // Windows: starts with drive letter or UNC
    if ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) {
        return path[1] == ':' && (path[2] == '\\' || path[2] == '/');
    }
    return (path[0] == '\\' && path[1] == '\\');
#else
    return path[0] == '/';
#endif
}

bool vj_path_is_relative(const char* path) {
    return !vj_path_is_absolute(path);
}

bool vj_path_has_extension(const char* path, const char* ext) {
    if (!path || !ext) return false;
    
    const char* path_ext = vj_path_extension(path);
    if (!path_ext) return false;
    
    const char* cmp_ext = ext[0] == '.' ? ext + 1 : ext;
    return strcasecmp(path_ext, cmp_ext) == 0;
}

bool vj_path_equals(const char* path1, const char* path2) {
    if (!path1 || !path2) return path1 == path2;
    
#ifdef _WIN32
    return strcasecmp(path1, path2) == 0;
#else
    return strcmp(path1, path2) == 0;
#endif
}

bool vj_path_starts_with(const char* path, const char* prefix) {
    if (!path || !prefix) return false;

    size_t const path_len = strlen(path);
    size_t const prefix_len = strlen(prefix);

    if (prefix_len > path_len) return false;
    
    if (strncmp(path, prefix, prefix_len) != 0) return false;
    
    // Must end at separator boundary
    if (prefix_len == path_len) return true;
    if (path[prefix_len] == VJ_PATH_SEP) return true;
    if (prefix_len > 0 && prefix[prefix_len - 1] == VJ_PATH_SEP) return true;
    
    return false;
}

// ============================================================================
// File Existence and Type
// ============================================================================

bool vj_path_exists(const char* path) {
    if (!path) return false;
    struct stat st;
    return stat(path, &st) == 0;
}

bool vj_path_is_file(const char* path) {
    if (!path) return false;
    struct stat st;
    if (stat(path, &st) != 0) return false;
    return S_ISREG(st.st_mode);
}

bool vj_path_is_dir(const char* path) {
    if (!path) return false;
    struct stat st;
    if (stat(path, &st) != 0) return false;
    return S_ISDIR(st.st_mode);
}

bool vj_path_is_symlink(const char* path) {
    if (!path) return false;
    struct stat st;
    if (lstat(path, &st) != 0) return false;
    return S_ISLNK(st.st_mode);
}

VjFileType vj_path_type(const char* path) {
    if (!path) return VjFileType::VJ_FILE_UNKNOWN;
    
    struct stat st;
    if (lstat(path, &st) != 0) return VjFileType::VJ_FILE_UNKNOWN;
    
    if (S_ISREG(st.st_mode)) return VjFileType::VJ_FILE_REGULAR;
    if (S_ISDIR(st.st_mode)) return VjFileType::VJ_FILE_DIRECTORY;
    if (S_ISLNK(st.st_mode)) return VjFileType::VJ_FILE_SYMLINK;
    if (S_ISBLK(st.st_mode)) return VjFileType::VJ_FILE_BLOCK;
    if (S_ISCHR(st.st_mode)) return VjFileType::VJ_FILE_CHAR;
    if (S_ISFIFO(st.st_mode)) return VjFileType::VJ_FILE_FIFO;
    if (S_ISSOCK(st.st_mode)) return VjFileType::VJ_FILE_SOCKET;
    
    return VjFileType::VJ_FILE_UNKNOWN;
}

// ============================================================================
// File Information
// ============================================================================

bool vj_file_info(const char* path, VjFileInfo* info) {
    if (!path || !info) return false;
    
    struct stat st;
    if (stat(path, &st) != 0) return false;
    
    strncpy(info->path, path, VJ_PATH_MAX - 1);
    info->path[VJ_PATH_MAX - 1] = '\0';
    info->type = vj_path_type(path);
    info->size = st.st_size;
    info->atime = st.st_atime;
    info->mtime = st.st_mtime;
    info->ctime = st.st_ctime;
    info->mode = st.st_mode;
    info->uid = st.st_uid;
    info->gid = st.st_gid;
    info->inode = st.st_ino;
    info->device = st.st_dev;
    info->nlinks = st.st_nlink;
    
    return true;
}

ssize_t vj_file_size(const char* path) {
    if (!path) return -1;
    
    struct stat st;
    if (stat(path, &st) != 0) return -1;
    
    return st.st_size;
}

time_t vj_file_mtime(const char* path) {
    if (!path) return 0;
    
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    
    return st.st_mtime;
}

// ============================================================================
// File Operations
// ============================================================================

char* vj_file_read(const char* path, size_t* size) {
    if (!path) return nullptr;
    
    FILE* f = fopen(path, "rb");
    if (!f) return nullptr;
    
    fseek(f, 0, SEEK_END);
    long const file_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    if (file_size < 0) {
        fclose(f);
        return nullptr;
    }
    
    char* buffer = static_cast<char*>(vj_heap_alloc(file_size + 1));
    if (!buffer) {
        fclose(f);
        return nullptr;
    }

    size_t const read_size = fread(buffer, 1, file_size, f);
    fclose(f);
    
    if (read_size != (size_t)file_size) {
        vj_heap_free(buffer);
        return nullptr;
    }
    
    buffer[file_size] = '\0';
    if (size) *size = file_size;
    
    return buffer;
}

char* vj_file_read_text(const char* path) {
    return vj_file_read(path, nullptr);
}

bool vj_file_write(const char* path, const void* data, size_t size) {
    if (!path) return false;
    
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    
    if (data && size > 0) {
        size_t const written = fwrite(data, 1, size, f);
        fclose(f);
        return written == size;
    }
    
    fclose(f);
    return true;
}

bool vj_file_write_text(const char* path, const char* text) {
    if (!text) return vj_file_write(path, nullptr, 0);
    return vj_file_write(path, text, strlen(text));
}

bool vj_file_append(const char* path, const void* data, size_t size) {
    if (!path || !data) return false;
    
    FILE* f = fopen(path, "ab");
    if (!f) return false;

    size_t const written = fwrite(data, 1, size, f);
    fclose(f);
    
    return written == size;
}

bool vj_file_append_text(const char* path, const char* text) {
    if (!text) return false;
    return vj_file_append(path, text, strlen(text));
}

bool vj_file_copy(const char* src, const char* dst) {
    if (!src || !dst) return false;
    
    size_t size;
    char* data = vj_file_read(src, &size);
    if (!data) return false;

    bool const result = vj_file_write(dst, data, size);
    vj_heap_free(data);
    
    return result;
}

bool vj_file_move(const char* src, const char* dst) {
    if (!src || !dst) return false;
    return rename(src, dst) == 0;
}

bool vj_file_delete(const char* path) {
    if (!path) return false;
    return unlink(path) == 0;
}

bool vj_file_touch(const char* path) {
    if (!path) return false;
    
    if (vj_path_exists(path)) {
        // Update timestamps
        return utimes(path, nullptr) == 0;
    }  // Create empty file
    FILE* f = fopen(path, "w");
    if (!f) {
        return false;
    }
    fclose(f);
    return true;
}

// ============================================================================
// Directory Operations
// ============================================================================

static bool mkdir_single(const char* path) {
    return mkdir(path, 0755) == 0 || errno == EEXIST;
}

bool vj_dir_create(const char* path, bool recursive) {
    if (!path) return false;
    
    if (!recursive) {
        return mkdir(path, 0755) == 0;
    }
    
    // Create recursively
    char temp[VJ_PATH_MAX];
    strncpy(temp, path, sizeof(temp) - 1);
    temp[sizeof(temp) - 1] = '\0';
    
    size_t len = strlen(temp);
    if (len == 0) return false;
    
    // Remove trailing separator
    if (temp[len - 1] == VJ_PATH_SEP) {
        temp[len - 1] = '\0';
        len--;
    }
    
    for (size_t i = 1; i <= len; i++) {
        if (temp[i] == VJ_PATH_SEP || temp[i] == '\0') {
            char const c = temp[i];
            temp[i] = '\0';
            
            if (!mkdir_single(temp)) {
                return false;
            }
            
            temp[i] = c;
        }
    }
    
    return true;
}

bool vj_mkdir_p(const char* path) {
    return vj_dir_create(path, true);
}

bool vj_dir_delete(const char* path) {
    if (!path) return false;
    return rmdir(path) == 0;
}

bool vj_dir_delete_recursive(const char* path) {
    if (!path) return false;
    
    if (!vj_path_is_dir(path)) {
        return vj_file_delete(path);
    }
    
    VjDir* dir = vj_dir_open(path);
    if (!dir) return false;
    
    VjDirEntry entry;
    bool success = true;
    
    while (vj_dir_read(dir, &entry)) {
        if (strcmp(entry.name, ".") == 0 || strcmp(entry.name, "..") == 0) {
            continue;
        }
        
        char child_path[VJ_PATH_MAX];
        if (!vj_path_join(child_path, sizeof(child_path), path, entry.name)) {
            success = false;
            continue;
        }
        
        if (entry.type == VjFileType::VJ_FILE_DIRECTORY) {
            if (!vj_dir_delete_recursive(child_path)) {
                success = false;
            }
        } else {
            if (!vj_file_delete(child_path)) {
                success = false;
            }
        }
    }
    
    vj_dir_close(dir);
    
    if (success) {
        return rmdir(path) == 0;
    }
    
    return false;
}

bool vj_dir_list(const char* path, VjDirEntry** entries, size_t* count) {
    if (!path || !entries || !count) return false;
    
    VjDir* dir = vj_dir_open(path);
    if (!dir) return false;
    
    // First pass: count entries
    VjDirEntry entry;
    size_t n = 0;
    while (vj_dir_read(dir, &entry)) {
        if (strcmp(entry.name, ".") != 0 && strcmp(entry.name, "..") != 0) {
            n++;
        }
    }
    
    vj_dir_close(dir);
    
    // Allocate array
    *entries = static_cast<VjDirEntry*>(vj_heap_alloc(n * sizeof(VjDirEntry)));
    if (!*entries) return false;
    
    // Second pass: fill entries
    dir = vj_dir_open(path);
    if (!dir) {
        vj_heap_free(*entries);
        return false;
    }
    
    size_t i = 0;
    while (vj_dir_read(dir, &entry) && i < n) {
        if (strcmp(entry.name, ".") != 0 && strcmp(entry.name, "..") != 0) {
            (*entries)[i++] = entry;
        }
    }
    
    vj_dir_close(dir);
    *count = i;
    
    return true;
}

void vj_dir_list_free(VjDirEntry* entries, size_t count) {
    (void)count;
    vj_heap_free(entries);
}

// ============================================================================
// Directory Walking
// ============================================================================

static bool walk_recursive(const char* path, VjWalkCallback* callback,
                          void* user_data, const VjWalkOptions* options, int depth) {
    if (options && options->max_depth >= 0 && depth > options->max_depth) {
        return true;
    }
    
    VjDir* dir = vj_dir_open(path);
    if (!dir) return true;  // Skip unreadable directories
    
    VjDirEntry entry;
    
    while (vj_dir_read(dir, &entry)) {
        if (strcmp(entry.name, ".") == 0 || strcmp(entry.name, "..") == 0) {
            continue;
        }
        
        // Skip hidden files if not requested
        if (options && !options->include_hidden && entry.name[0] == '.') {
            continue;
        }
        
        // Handle symlinks
        if (entry.type == VjFileType::VJ_FILE_SYMLINK) {
            if (options && options->follow_symlinks) {
                entry.type = vj_path_type(entry.path);
            }
        }
        
        // Call callback for directories first if dirs_first
        if (entry.type == VjFileType::VJ_FILE_DIRECTORY && options && options->dirs_first) {
            if (!callback(entry.path, &entry, depth, user_data)) {
                vj_dir_close(dir);
                return false;
            }
        }
        
        // Recurse into directories
        if (entry.type == VjFileType::VJ_FILE_DIRECTORY) {
            if (!walk_recursive(entry.path, callback, user_data, options, depth + 1)) {
                vj_dir_close(dir);
                return false;
            }
        }
        
        // Call callback for files and directories (if not dirs_first)
        if (entry.type != VjFileType::VJ_FILE_DIRECTORY || (options && !options->dirs_first)) {
            if (!callback(entry.path, &entry, depth, user_data)) {
                vj_dir_close(dir);
                return false;
            }
        }
    }
    
    vj_dir_close(dir);
    return true;
}

bool vj_dir_walk(const char* path, VjWalkCallback* callback,
                 void* user_data, const VjWalkOptions* options) {
    if (!path || !callback) return false;

    VjWalkOptions const default_opts = {
        .max_depth = -1, .follow_symlinks = false, .include_hidden = false, .dirs_first = false};

    if (!options) options = &default_opts;
    
    return walk_recursive(path, callback, user_data, options, 0);
}

// ============================================================================
// Glob Pattern Matching
// ============================================================================

bool vj_glob_match(const char* pattern, const char* path) {
    if (!pattern || !path) return false;
    
    while (*pattern && *path) {
        if (*pattern == '*') {
            pattern++;
            if (*pattern == '\0') return true;
            
            while (*path) {
                if (vj_glob_match(pattern, path)) return true;
                path++;
            }
            return false;
        }
        if (*pattern == '?') {
            pattern++;
            path++;
        } else if (*pattern == '[') {
            pattern++;
            bool match = false;
            bool const negate = (*pattern == '!');
            if (negate) {
                pattern++;
            }

            while (*pattern && *pattern != ']') {
                if (pattern[1] == '-' && pattern[2] != ']') {
                    if (*path >= pattern[0] && *path <= pattern[2]) {
                        match = true;
                    }
                    pattern += 3;
                } else {
                    if (*path == *pattern) {
                        match = true;
                    }
                    pattern++;
                }
            }

            if (*pattern == ']') {
                pattern++;
            }
            if (match == negate) {
                return false;
            }
            path++;
        } else {
            if (*pattern != *path) {
                return false;
            }
            pattern++;
            path++;
        }
    }
    
    while (*pattern == '*') pattern++;
    return *pattern == '\0' && *path == '\0';
}

bool vj_glob(const char* pattern, char*** matches, size_t* count) {
    if (!pattern || !matches || !count) return false;
    
    // Simple implementation - just match against current directory
    char dir[VJ_PATH_MAX] = ".";
    const char* file_pattern = pattern;
    
    // Split directory and pattern
    const char* last_sep = nullptr;
    for (const char* p = pattern; *p; p++) {
        if (*p == VJ_PATH_SEP) last_sep = p;
    }
    
    if (last_sep) {
        size_t const dir_len = last_sep - pattern;
        if (dir_len < sizeof(dir)) {
            strncpy(dir, pattern, dir_len);
            dir[dir_len] = '\0';
        }
        file_pattern = last_sep + 1;
    }
    
    VjDir* d = vj_dir_open(dir);
    if (!d) {
        *matches = nullptr;
        *count = 0;
        return true;
    }
    
    // Count matches
    VjDirEntry entry;
    size_t n = 0;
    while (vj_dir_read(d, &entry)) {
        if (strcmp(entry.name, ".") != 0 && strcmp(entry.name, "..") != 0) {
            if (vj_glob_match(file_pattern, entry.name)) {
                n++;
            }
        }
    }
    
    vj_dir_close(d);
    
    if (n == 0) {
        *matches = nullptr;
        *count = 0;
        return true;
    }
    
    // Allocate and fill
    *matches = static_cast<char**>(vj_heap_alloc(n * sizeof(char*)));
    if (!*matches) return false;
    
    d = vj_dir_open(dir);
    if (!d) {
        vj_heap_free(*matches);
        return false;
    }
    
    size_t i = 0;
    while (vj_dir_read(d, &entry) && i < n) {
        if (strcmp(entry.name, ".") != 0 && strcmp(entry.name, "..") != 0) {
            if (vj_glob_match(file_pattern, entry.name)) {
                (*matches)[i] = vj_heap_strdup(entry.path);
                i++;
            }
        }
    }
    
    vj_dir_close(d);
    *count = i;
    
    return true;
}

void vj_glob_free(char** matches, size_t count) {
    if (matches) {
        for (size_t i = 0; i < count; i++) {
            vj_heap_free(matches[i]);
        }
        vj_heap_free(matches);
    }
}

// ============================================================================
// Temporary Files and Directories
// ============================================================================

// On some systems mkstemps/mkdtemp are not standard - provide fallbacks
#ifdef __APPLE__
#include <TargetConditionals.h>

#endif

int vj_temp_file(char* buffer, size_t buffer_size,
                 const char* prefix, const char* suffix) {
    if (!buffer || buffer_size == 0) return -1;
    
    const char* temp_dir = vj_temp_path();
    const char* pfx = prefix ? prefix : "vj_tmp_";
    const char* sfx = suffix ? suffix : "";
    
    if (suffix && suffix[0] != '\0') {
        snprintf(buffer, buffer_size, "%s/%sXXXXXX%s", temp_dir, pfx, sfx);
        int const fd = mkstemps(buffer, (int)strlen(sfx));
        return fd;
    }
    snprintf(buffer, buffer_size, "%s/%sXXXXXX", temp_dir, pfx);
    int const fd = mkstemp(buffer);
    return fd;
}

char* vj_temp_dir(char* buffer, size_t buffer_size, const char* prefix) {
    if (!buffer || buffer_size == 0) return nullptr;
    
    const char* temp_dir = vj_temp_path();
    const char* pfx = prefix ? prefix : "vj_tmp_";
    
    snprintf(buffer, buffer_size, "%s/%sXXXXXX", temp_dir, pfx);
    
    if (mkdtemp(buffer) == nullptr) {
        return nullptr;
    }
    
    return buffer;
}

const char* vj_temp_path(void) {
    const char* temp = vj_platform_getenv("TMPDIR");
    if (temp) return temp;
    
    temp = vj_platform_getenv("TMP");
    if (temp) return temp;
    
    temp = vj_platform_getenv("TEMP");
    if (temp) return temp;
    
    return "/tmp";
}

// ============================================================================
// Special Directories
// ============================================================================

char* vj_getcwd(char* buffer, size_t buffer_size) {
    if (!buffer || buffer_size == 0) return nullptr;
    return getcwd(buffer, buffer_size);
}

bool vj_chdir(const char* path) {
    if (!path) return false;
    return chdir(path) == 0;
}

const char* vj_home_dir(void) {
    const char* home = vj_platform_getenv("HOME");
    if (home) return home;
    
    return vj_platform_get_home_dir();
}

char* vj_path_expand_home(char* buffer, size_t buffer_size, const char* path) {
    if (!buffer || buffer_size == 0 || !path) return nullptr;
    
    if (path[0] != '~') {
        strncpy(buffer, path, buffer_size - 1);
        buffer[buffer_size - 1] = '\0';
        return buffer;
    }
    
    const char* home = vj_home_dir();
    if (!home) return nullptr;
    
    if (path[1] == '\0' || path[1] == VJ_PATH_SEP) {
        return vj_path_join(buffer, buffer_size, home, path + 1);
    }
    
    // ~user expansion not supported
    strncpy(buffer, path, buffer_size - 1);
    buffer[buffer_size - 1] = '\0';
    return buffer;
}

// ============================================================================
// Permissions
// ============================================================================

bool vj_path_readable(const char* path) {
    if (!path) return false;
    return access(path, R_OK) == 0;
}

bool vj_path_writable(const char* path) {
    if (!path) return false;
    return access(path, W_OK) == 0;
}

bool vj_path_executable(const char* path) {
    if (!path) return false;
    return access(path, X_OK) == 0;
}

bool vj_chmod(const char* path, mode_t mode) {
    if (!path) return false;
    return chmod(path, mode) == 0;
}

} // namespace vj::stdlib

#undef vj_path_join
#undef vj_path_join_v
#undef vj_path_normalize
#undef vj_path_absolute
#undef vj_path_relative
#undef vj_path_dirname
#undef vj_path_basename
#undef vj_path_extension
#undef vj_path_stem
#undef vj_path_with_extension
#undef vj_path_is_absolute
#undef vj_path_is_relative
#undef vj_path_has_extension
#undef vj_path_equals
#undef vj_path_starts_with
#undef vj_path_exists
#undef vj_path_is_file
#undef vj_path_is_dir
#undef vj_path_is_symlink
#undef vj_path_type
#undef vj_file_info
#undef vj_file_size
#undef vj_file_mtime
#undef vj_file_read
#undef vj_file_read_text
#undef vj_file_write
#undef vj_file_write_text
#undef vj_file_append
#undef vj_file_append_text
#undef vj_file_copy
#undef vj_file_move
#undef vj_file_delete
#undef vj_file_touch
#undef vj_dir_create
#undef vj_mkdir_p
#undef vj_dir_delete
#undef vj_dir_delete_recursive
#undef vj_dir_list
#undef vj_dir_list_free
#undef vj_dir_walk
#undef vj_glob_match
#undef vj_glob
#undef vj_glob_free
#undef vj_temp_file
#undef vj_temp_dir
#undef vj_temp_path
#undef vj_getcwd
#undef vj_chdir
#undef vj_home_dir
#undef vj_path_expand_home
#undef vj_path_readable
#undef vj_path_writable
#undef vj_path_executable
#undef vj_chmod
// NOLINTEND(misc-include-cleaner)
