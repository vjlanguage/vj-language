/**
 * @file path_lexical.cpp
 * @brief Filesystem-independent path operations for std.path.
 */

#include <cstddef>
#include <cstring>
#include <cstdio>
#include <strings.h> // NOLINT(misc-include-cleaner): POSIX case-insensitive comparison.
#include <unistd.h>

#include "vj/path_stdlib_impl.hpp"

static constexpr size_t VJ_LEXICAL_PATH_MAX = 4096;
static constexpr char VJ_SEP = '/';

static bool lexical_absolute(const char* path) {
    return (path != nullptr) && path[0] == VJ_SEP;
}

static char* lexical_copy(char* buffer, size_t size, const char* value) {
    if (!buffer || size == 0 || !value) return nullptr;
    size_t const length = strlen(value);
    if (length >= size) return nullptr;
    memcpy(buffer, value, length + 1);
    return buffer;
}

#define vj_lexical_path_join vj_lexical_path_join_impl
#define vj_lexical_path_normalize vj_lexical_path_normalize_impl
#define vj_lexical_path_absolute vj_lexical_path_absolute_impl
#define vj_lexical_path_relative vj_lexical_path_relative_impl
#define vj_lexical_path_dirname vj_lexical_path_dirname_impl
#define vj_lexical_path_basename vj_lexical_path_basename_impl
#define vj_lexical_path_extension vj_lexical_path_extension_impl
#define vj_lexical_path_stem vj_lexical_path_stem_impl
#define vj_lexical_path_with_extension vj_lexical_path_with_extension_impl
#define vj_lexical_path_is_absolute vj_lexical_path_is_absolute_impl
#define vj_lexical_path_is_relative vj_lexical_path_is_relative_impl
#define vj_lexical_path_has_extension vj_lexical_path_has_extension_impl
#define vj_lexical_path_equals vj_lexical_path_equals_impl
#define vj_lexical_path_starts_with vj_lexical_path_starts_with_impl

namespace vj::stdlib {

char* vj_lexical_path_join(char* buffer, size_t size, const char* base, const char* path) {
    if (!buffer || size == 0 || !base || !path) return nullptr;
    if (path[0] == VJ_SEP) return lexical_copy(buffer, size, path);
    if (base[0] == '\0') return lexical_copy(buffer, size, path);
    if (path[0] == '\0') return lexical_copy(buffer, size, base);
    size_t const base_len = strlen(base);
    size_t const path_len = strlen(path);
    bool const separator = base_len > 0 && base[base_len - 1] == VJ_SEP;
    size_t const needed = base_len + (separator ? 0 : 1) + path_len + 1;
    if (needed > size) return nullptr;
    memcpy(buffer, base, base_len); // NOLINT(bugprone-not-null-terminated-result): terminator is copied with path below.
    size_t position = base_len;
    if (!separator) buffer[position++] = VJ_SEP;
    memcpy(buffer + position, path, path_len + 1);
    return buffer;
}

char* vj_lexical_path_normalize(char* buffer, size_t size, const char* path) {
    if (!buffer || size == 0 || !path || strlen(path) >= VJ_LEXICAL_PATH_MAX) return nullptr;
    char input[VJ_LEXICAL_PATH_MAX];
    memcpy(input, path, strlen(path) + 1);
    char* parts[VJ_LEXICAL_PATH_MAX / 2];
    size_t count = 0;
    char* cursor = input;
    bool const absolute = lexical_absolute(path);
    while (*cursor) {
        while (*cursor == VJ_SEP) ++cursor;
        if (!*cursor) break;
        char* start = cursor;
        while (*cursor && *cursor != VJ_SEP) ++cursor;
        if (*cursor) *cursor++ = '\0';
        if (strcmp(start, ".") == 0) continue;
        if (strcmp(start, "..") == 0) {
            if (count > 0 && strcmp(parts[count - 1], "..") != 0) {
                --count;
            } else if (!absolute) {
                parts[count++] = start;
            }
        } else {
            parts[count++] = start;
        }
    }
    size_t position = 0;
    if (absolute) buffer[position++] = VJ_SEP;
    for (size_t index = 0; index < count; ++index) {
        if (index > 0) buffer[position++] = VJ_SEP;
        size_t const part_len = strlen(parts[index]);
        if (position + part_len >= size) return nullptr;
        memcpy(buffer + position, parts[index], part_len);
        position += part_len;
    }
    if (position == 0) buffer[position++] = '.';
    buffer[position] = '\0';
    return buffer;
}

char* vj_lexical_path_absolute(char* buffer, size_t size, const char* path) {
    if (!buffer || size == 0 || !path) return nullptr;
    if (lexical_absolute(path)) return vj_lexical_path_normalize(buffer, size, path);
    char cwd[VJ_LEXICAL_PATH_MAX];
    if (!getcwd(cwd, sizeof(cwd))) return nullptr;
    char joined[VJ_LEXICAL_PATH_MAX];
    if (!vj_lexical_path_join(joined, sizeof(joined), cwd, path)) return nullptr;
    return vj_lexical_path_normalize(buffer, size, joined);
}

char* vj_lexical_path_relative(char* buffer, size_t size, const char* base, const char* target) {
    if (!buffer || size == 0 || !base || !target) return nullptr;
    char base_abs[VJ_LEXICAL_PATH_MAX];
    char target_abs[VJ_LEXICAL_PATH_MAX];
    if (!vj_lexical_path_absolute(base_abs, sizeof(base_abs), base) ||
        !vj_lexical_path_absolute(target_abs, sizeof(target_abs), target)) return nullptr;
    char base_copy[VJ_LEXICAL_PATH_MAX];
    char target_copy[VJ_LEXICAL_PATH_MAX];
    memcpy(base_copy, base_abs, strlen(base_abs) + 1);
    memcpy(target_copy, target_abs, strlen(target_abs) + 1);
    const char* base_parts[VJ_LEXICAL_PATH_MAX / 2];
    const char* target_parts[VJ_LEXICAL_PATH_MAX / 2];
    size_t base_count = 0;
    size_t target_count = 0;
    // NOLINTNEXTLINE(misc-const-correctness): cursor writes string terminators while splitting.
    char* cursor = base_copy;
    while (*cursor) {
        while (*cursor == VJ_SEP) ++cursor;
        if (!*cursor) break;
        base_parts[base_count++] = cursor;
        while (*cursor && *cursor != VJ_SEP) ++cursor;
        if (*cursor) *cursor++ = '\0';
    }
    cursor = target_copy;
    while (*cursor) {
        while (*cursor == VJ_SEP) ++cursor;
        if (!*cursor) break;
        target_parts[target_count++] = cursor;
        while (*cursor && *cursor != VJ_SEP) ++cursor;
        if (*cursor) *cursor++ = '\0';
    }
    size_t common = 0;
    while (common < base_count && common < target_count && strcmp(base_parts[common], target_parts[common]) == 0) ++common;
    buffer[0] = '\0';
    size_t position = 0;
    for (size_t i = common; i < base_count; ++i) {
        if (position > 0 && position + 1 >= size) return nullptr;
        if (position > 0) buffer[position++] = VJ_SEP;
        if (position + 2 >= size) return nullptr;
        buffer[position++] = '.';
        buffer[position++] = '.';
    }
    for (size_t i = common; i < target_count; ++i) {
        if (position > 0 && position + 1 >= size) return nullptr;
        if (position > 0) buffer[position++] = VJ_SEP;
        size_t const length = strlen(target_parts[i]);
        if (position + length >= size) return nullptr;
        memcpy(buffer + position, target_parts[i], length);
        position += length;
    }
    if (position == 0) buffer[position++] = '.';
    buffer[position] = '\0';
    return buffer;
}

char* vj_lexical_path_dirname(char* buffer, size_t size, const char* path) {
    if (!buffer || size == 0 || !path) return nullptr;
    const char* last = strrchr(path, VJ_SEP);
    if (!last) return lexical_copy(buffer, size, ".");
    if (last == path) return lexical_copy(buffer, size, "/");
    size_t const length = (size_t)(last - path);
    if (length >= size) return nullptr;
    memcpy(buffer, path, length);
    buffer[length] = '\0';
    return buffer;
}

char* vj_lexical_path_basename(char* buffer, size_t size, const char* path) {
    if (!buffer || size == 0 || !path) return nullptr;
    size_t length = strlen(path);
    while (length > 0 && path[length - 1] == VJ_SEP) --length;
    if (length == 0) return lexical_copy(buffer, size, "/");
    const char* start = path + length;
    while (start > path && start[-1] != VJ_SEP) --start;
    size_t const result_length = length - (size_t)(start - path);
    if (result_length >= size) return nullptr;
    memcpy(buffer, start, result_length);
    buffer[result_length] = '\0';
    return buffer;
}

const char* vj_lexical_path_extension(const char* path) {
    if (!path) return nullptr;
    const char* base = strrchr(path, VJ_SEP);
    base = base ? base + 1 : path;
    const char* dot = strrchr(base, '.');
    return dot && dot != base ? dot + 1 : nullptr;
}

char* vj_lexical_path_stem(char* buffer, size_t size, const char* path) {
    if (!vj_lexical_path_basename(buffer, size, path)) return nullptr;
    const char* extension = vj_lexical_path_extension(path);
    if (extension) buffer[strlen(buffer) - strlen(extension) - 1] = '\0';
    return buffer;
}

char* vj_lexical_path_with_extension(char* buffer, size_t size, const char* path, const char* extension) {
    char directory[VJ_LEXICAL_PATH_MAX];
    char stem[VJ_LEXICAL_PATH_MAX];
    if (!vj_lexical_path_dirname(directory, sizeof(directory), path) ||
        !vj_lexical_path_stem(stem, sizeof(stem), path)) return nullptr;
    const char* clean_extension = "";
    if (extension) {
        clean_extension = extension[0] == '.' ? extension + 1 : extension;
    }
    if (directory[0] == '.' && directory[1] == '\0') {
        int const written =
            snprintf(buffer, size, "%s%s%s", stem, clean_extension[0] ? "." : "", clean_extension);
        return written >= 0 && (size_t)written < size ? buffer : nullptr;
    }
    int const written = snprintf(buffer, size, "%s/%s%s%s", directory, stem,
                                 clean_extension[0] ? "." : "", clean_extension);
    return written >= 0 && (size_t)written < size ? buffer : nullptr;
}

bool vj_lexical_path_is_absolute(const char* path) { return lexical_absolute(path); }
bool vj_lexical_path_is_relative(const char* path) { return !lexical_absolute(path); }
bool vj_lexical_path_has_extension(const char* path, const char* extension) {
    const char* actual = vj_lexical_path_extension(path);
    if (!actual || !extension) return false;
    return strcasecmp(actual, extension[0] == '.' ? extension + 1 : extension) == 0; // NOLINT(misc-include-cleaner): POSIX case-insensitive comparison.
}
bool vj_lexical_path_equals(const char* path, const char* other) {
    return (path != nullptr) && (other != nullptr) && strcmp(path, other) == 0;
}
bool vj_lexical_path_starts_with(const char* path, const char* prefix) {
    if (!path || !prefix) return false;
    size_t const length = strlen(prefix);
    return strncmp(path, prefix, length) == 0 &&
           (path[length] == '\0' || path[length] == VJ_SEP || (length > 0 && prefix[length - 1] == VJ_SEP));
}

} // namespace vj::stdlib

#undef vj_lexical_path_join
#undef vj_lexical_path_normalize
#undef vj_lexical_path_absolute
#undef vj_lexical_path_relative
#undef vj_lexical_path_dirname
#undef vj_lexical_path_basename
#undef vj_lexical_path_extension
#undef vj_lexical_path_stem
#undef vj_lexical_path_with_extension
#undef vj_lexical_path_is_absolute
#undef vj_lexical_path_is_relative
#undef vj_lexical_path_has_extension
#undef vj_lexical_path_equals
#undef vj_lexical_path_starts_with
