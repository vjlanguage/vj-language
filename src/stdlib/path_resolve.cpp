/**
 * @file path_resolve.cpp
 * @brief Filesystem-aware path resolution for std.path.
 *
 * resolveWithin: resolve a relative child under a canonical root directory
 *   with symlink containment checking.
 * resolveSymlinks: honest realpath with no fallback.
 *
 * All filesystem I/O lives here; path_lexical.cpp remains FS-free.
 */

#include <cstddef>
#include <cstring>
#include <cstdlib>
#include <cerrno>
#include "vj/path_stdlib_impl.hpp"
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#define vj_lexical_path_normalize vj_lexical_path_normalize_impl
#define vj_lexical_path_is_absolute vj_lexical_path_is_absolute_impl
#define vj_path_resolve_symlinks vj_path_resolve_symlinks_impl
#define vj_path_resolve_within vj_path_resolve_within_impl

static constexpr size_t VJ_RESOLVE_PATH_MAX = 4096;

static bool is_contained(const char* path, const char* root) {
    size_t const root_len = strlen(root);
    if (root_len == 0) return false;
#ifdef _WIN32
    if (_strnicmp(path, root, root_len) != 0) return false;
#else
    if (strncmp(path, root, root_len) != 0) return false;
#endif
    return path[root_len] == '\0' || path[root_len] == '/';
}

#ifdef _WIN32
static void normalize_windows_separators(char* path) {
    for (char* cursor = path; cursor && *cursor; ++cursor) {
        if (*cursor == '\\') *cursor = '/';
    }
}

static bool windows_final_path(const char* path, char* output, size_t output_size) {
    if (!path || !output || output_size == 0) return false;
    HANDLE handle = CreateFileA(path, 0,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                nullptr, OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    char resolved[VJ_RESOLVE_PATH_MAX] = {};
    DWORD const length = GetFinalPathNameByHandleA(handle, resolved,
                                                    static_cast<DWORD>(sizeof(resolved)),
                                                    FILE_NAME_NORMALIZED);
    CloseHandle(handle);
    if (length == 0 || length >= sizeof(resolved)) return false;

    const char* source = resolved;
    if (strncmp(source, "\\\\?\\", 4) == 0) source += 4;
    size_t const source_len = strlen(source);
    if (source_len >= output_size) return false;
    memcpy(output, source, source_len + 1);
    normalize_windows_separators(output);
    return true;
}

static bool windows_join(char* output, size_t output_size,
                         const char* base, const char* component, size_t component_len) {
    size_t const base_len = strlen(base);
    if (base_len + 1 + component_len >= output_size) return false;
    memcpy(output, base, base_len);
    output[base_len] = '/';
    memcpy(output + base_len + 1, component, component_len);
    output[base_len + 1 + component_len] = '\0';
    return true;
}
#endif

namespace vj::stdlib {

#ifdef _WIN32

char* vj_path_resolve_symlinks(char* buffer, size_t size, const char* path) {
    if (!buffer || size == 0 || !path || path[0] == '\0') return nullptr;
    char resolved[VJ_RESOLVE_PATH_MAX] = {};
    if (!windows_final_path(path, resolved, sizeof(resolved))) return nullptr;
    size_t const len = strlen(resolved);
    if (len >= size) return nullptr;
    memcpy(buffer, resolved, len + 1);
    return buffer;
}

char* vj_path_resolve_within(char* buffer, size_t size,
                             const char* root, const char* child) {
    if (!buffer || size == 0 || !root || !child || root[0] == '\0' || child[0] == '\0') {
        return nullptr;
    }
    if (vj_lexical_path_is_absolute(child) || child[0] == '\\' ||
        (child[1] != '\0' && child[1] == ':')) return nullptr;

    char root_real[VJ_RESOLVE_PATH_MAX] = {};
    if (!windows_final_path(root, root_real, sizeof(root_real))) return nullptr;
    DWORD const attributes = GetFileAttributesA(root_real);
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) return nullptr;

    size_t root_len = strlen(root_real);
    while (root_len > 1 && root_real[root_len - 1] == '/') root_real[--root_len] = '\0';

    char normalized[VJ_RESOLVE_PATH_MAX] = {};
    if (!vj_lexical_path_normalize(normalized, sizeof(normalized), child)) return nullptr;
    if (normalized[0] == '.' && normalized[1] == '.' &&
        (normalized[2] == '/' || normalized[2] == '\0')) return nullptr;

    const char* component_start[VJ_RESOLVE_PATH_MAX / 2];
    size_t component_len[VJ_RESOLVE_PATH_MAX / 2];
    size_t component_count = 0;
    for (const char* cursor = normalized; *cursor;) {
        while (*cursor == '/') ++cursor;
        if (!*cursor) break;
        if (component_count >= VJ_RESOLVE_PATH_MAX / 2) return nullptr;
        component_start[component_count] = cursor;
        const char* end = cursor;
        while (*end && *end != '/') ++end;
        component_len[component_count++] = static_cast<size_t>(end - cursor);
        cursor = end;
    }
    if (component_count == 0) return nullptr;
    for (size_t i = 0; i < component_count; ++i) {
        if (component_len[i] == 2 && component_start[i][0] == '.' &&
            component_start[i][1] == '.') return nullptr;
    }

    char current[VJ_RESOLVE_PATH_MAX] = {};
    memcpy(current, root_real, root_len + 1);
    size_t current_len = root_len;
    for (size_t i = 0; i < component_count; ++i) {
        char candidate[VJ_RESOLVE_PATH_MAX] = {};
        if (!windows_join(candidate, sizeof(candidate), current,
                          component_start[i], component_len[i])) return nullptr;
        char resolved[VJ_RESOLVE_PATH_MAX] = {};
        if (windows_final_path(candidate, resolved, sizeof(resolved))) {
            if (!is_contained(resolved, root_real)) return nullptr;
            size_t const resolved_len = strlen(resolved);
            memcpy(current, resolved, resolved_len + 1);
            current_len = resolved_len;
            continue;
        }
        if (GetFileAttributesA(candidate) != INVALID_FILE_ATTRIBUTES) return nullptr;
        size_t suffix_len = 0;
        for (size_t j = i; j < component_count; ++j) {
            suffix_len += 1 + component_len[j];
        }
        if (current_len + suffix_len >= size) return nullptr;
        memcpy(buffer, current, current_len);
        size_t position = current_len;
        for (size_t j = i; j < component_count; ++j) {
            buffer[position++] = '/';
            memcpy(buffer + position, component_start[j], component_len[j]);
            position += component_len[j];
        }
        buffer[position] = '\0';
        return is_contained(buffer, root_real) ? buffer : nullptr;
    }

    if (!is_contained(current, root_real) || current_len >= size) return nullptr;
    memcpy(buffer, current, current_len + 1);
    return buffer;
}

#else

char* vj_path_resolve_symlinks(char* buffer, size_t size, const char* path) {
    if (!buffer || size == 0 || !path || path[0] == '\0') return nullptr;
    char resolved[VJ_RESOLVE_PATH_MAX];
    if (!realpath(path, resolved)) return nullptr; // NOLINT(misc-include-cleaner): POSIX realpath declaration.
    size_t const len = strlen(resolved);
    if (len >= size) return nullptr;
    memcpy(buffer, resolved, len + 1);
    return buffer;
}

char* vj_path_resolve_within(char* buffer, size_t size, // NOLINT(readability-function-size): security-sensitive containment flow kept linear for auditability.
                             const char* root, const char* child) {
    if (!buffer || size == 0 || !root || !child) return nullptr;
    if (root[0] == '\0' || child[0] == '\0') return nullptr;

    if (vj_lexical_path_is_absolute(child)) return nullptr;

#ifdef _WIN32
    if (child[0] == '\\' || (child[1] == ':')) return nullptr;
#endif

    char root_real[VJ_RESOLVE_PATH_MAX];
    if (!realpath(root, root_real)) return nullptr;

    struct stat root_st;
    if (stat(root_real, &root_st) != 0 || !S_ISDIR(root_st.st_mode)) return nullptr;

    size_t root_len = strlen(root_real);
    while (root_len > 1 && root_real[root_len - 1] == '/') {
        root_real[--root_len] = '\0';
    }

    char normalized[VJ_RESOLVE_PATH_MAX];
    if (!vj_lexical_path_normalize(normalized, sizeof(normalized), child)) return nullptr;

    if (normalized[0] == '.' && normalized[1] == '.' &&
        (normalized[2] == '/' || normalized[2] == '\0')) return nullptr;

    const char* comp_start[VJ_RESOLVE_PATH_MAX / 2];
    size_t comp_len[VJ_RESOLVE_PATH_MAX / 2];
    size_t comp_count = 0;

    {
        const char* cursor = normalized;
        while (*cursor) {
            while (*cursor == '/') ++cursor;
            if (!*cursor) break;
            comp_start[comp_count] = cursor;
            const char* end = cursor;
            while (*end && *end != '/') ++end;
            comp_len[comp_count] = (size_t)(end - cursor);
            ++comp_count;
            cursor = end;
        }
    }

    if (comp_count == 0) return nullptr;

    for (size_t i = 0; i < comp_count; ++i) {
        if (comp_len[i] == 2 && comp_start[i][0] == '.' && comp_start[i][1] == '.') {
            return nullptr;
        }
    }

    char current[VJ_RESOLVE_PATH_MAX];
    memcpy(current, root_real, root_len);
    current[root_len] = '\0';
    size_t current_len = root_len;

    for (size_t i = 0; i < comp_count; ++i) {
        if (current_len + 1 + comp_len[i] >= sizeof(current)) return nullptr;
        current[current_len] = '/';
        memcpy(current + current_len + 1, comp_start[i], comp_len[i]);
        current_len += 1 + comp_len[i];
        current[current_len] = '\0';

        struct stat st;
        if (lstat(current, &st) != 0) {
            if (errno == ENOENT || errno == ENOTDIR) {
                char parent[VJ_RESOLVE_PATH_MAX];
                size_t parent_len = current_len;
                while (parent_len > 0 && current[parent_len - 1] != '/') --parent_len;
                if (parent_len > 1) --parent_len;
                memcpy(parent, current, parent_len);
                parent[parent_len] = '\0';

                char parent_real[VJ_RESOLVE_PATH_MAX];
                if (realpath(parent, parent_real) && is_contained(parent_real, root_real)) {
                    size_t const pr_len = strlen(parent_real);
                    size_t suffix_len = current_len - parent_len;
                    for (size_t j = i + 1; j < comp_count; ++j) {
                        suffix_len += 1 + comp_len[j];
                    }
                    if (pr_len + suffix_len >= size) return nullptr;

                    memcpy(buffer, parent_real, pr_len);
                    size_t pos = pr_len;
                    memcpy(buffer + pos, current + parent_len, current_len - parent_len);
                    pos += current_len - parent_len;
                    for (size_t j = i + 1; j < comp_count; ++j) {
                        buffer[pos++] = '/';
                        memcpy(buffer + pos, comp_start[j], comp_len[j]);
                        pos += comp_len[j];
                    }
                    buffer[pos] = '\0';
                    return buffer;
                }
                return nullptr;
            }
            return nullptr;
        }

        if (S_ISLNK(st.st_mode)) {
            char resolved[VJ_RESOLVE_PATH_MAX];
            if (!realpath(current, resolved)) return nullptr;
            if (!is_contained(resolved, root_real)) return nullptr;
            size_t const resolved_len = strlen(resolved);
            if (resolved_len >= sizeof(current)) return nullptr;
            memcpy(current, resolved, resolved_len + 1);
            current_len = resolved_len;
        } else {
            char resolved[VJ_RESOLVE_PATH_MAX];
            if (realpath(current, resolved)) {
                if (!is_contained(resolved, root_real)) return nullptr;
                size_t const resolved_len = strlen(resolved);
                if (resolved_len >= sizeof(current)) return nullptr;
                memcpy(current, resolved, resolved_len + 1);
                current_len = resolved_len;
            }
        }
    }

    char final_resolved[VJ_RESOLVE_PATH_MAX];
    if (realpath(current, final_resolved)) {
        if (!is_contained(final_resolved, root_real)) return nullptr;
        size_t const len = strlen(final_resolved);
        if (len >= size) return nullptr;
        memcpy(buffer, final_resolved, len + 1);
        return buffer;
    }

    if (!is_contained(current, root_real)) return nullptr;
    if (current_len >= size) return nullptr;
    memcpy(buffer, current, current_len + 1);
    return buffer;
}

#endif
} // namespace vj::stdlib

#undef vj_lexical_path_normalize
#undef vj_lexical_path_is_absolute
#undef vj_path_resolve_symlinks
#undef vj_path_resolve_within
