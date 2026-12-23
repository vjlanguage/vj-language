/**
 * @file package.cpp
 * @brief VJ Package Manager (C++20 migration, Week 14 Day 69)
 *
 */

#include "../utils/vj_alloc.hpp"
#include "../module/package_resolver.hpp"
#include "registry_https.hpp"
#include "vj/package.hpp"
#include "vj/arena.hpp"
#include "vj/hashtable.hpp"
#include "vj/utils/hashtable.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define PATH_SEPARATOR '\\'
#define mkdir(path, mode) _mkdir(path)
#else
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PATH_SEPARATOR '/'
#endif

// ============================================================================
// Helper Functions
// ============================================================================

static bool directory_exists(const char* path) {
#ifdef _WIN32
    DWORD attrib = GetFileAttributesA(path);
    return (attrib != INVALID_FILE_ATTRIBUTES && (attrib & FILE_ATTRIBUTE_DIRECTORY));
#else
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

static bool path_is_absolute(const char* path) {
    if (!path || path[0] == '\0') {
        return false;
    }
#ifdef _WIN32
    return (strlen(path) > 2 && isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' &&
            (path[2] == '\\' || path[2] == '/')) ||
           (path[0] == '\\' && path[1] == '\\');
#else
    return path[0] == '/';
#endif
}

/**
 * @brief Check if a file exists
 */
static bool file_exists(const char* path) {
#ifdef _WIN32
    DWORD attrib = GetFileAttributesA(path);
    return (attrib != INVALID_FILE_ATTRIBUTES && !(attrib & FILE_ATTRIBUTE_DIRECTORY));
#else
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
#endif
}

/**
 * @brief Create directory recursively (mkdir -p)
 */
static bool mkdir_recursive(const char* path) {
    char tmp[512];
    char* p = nullptr;
    size_t len;

    snprintf(tmp, sizeof(tmp), "%s", path);
    len = strlen(tmp);
    if (tmp[len - 1] == PATH_SEPARATOR) {
        tmp[len - 1] = '\0';
    }

    for (p = tmp + 1; *p; p++) {
        if (*p == PATH_SEPARATOR) {
            *p = '\0';
            if (!directory_exists(tmp)) {
                if (mkdir(tmp, 0755) != 0) {
                    return false;
                }
            }
            *p = PATH_SEPARATOR;
        }
    }

    if (!directory_exists(tmp)) {
        return mkdir(tmp, 0755) == 0;
    }
    return true;
}

/**
 * @brief Copy a file from source to destination
 */
static bool copy_file(const char* src, const char* dst) {
    FILE* in = fopen(src, "rb");
    if (!in) {
        return false;
    }

    FILE* out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return false;
    }

    char buffer[4096];
    size_t bytes;

    while ((bytes = fread(buffer, 1, sizeof(buffer), in)) > 0) {
        if (fwrite(buffer, 1, bytes, out) != bytes) {
            fclose(in);
            fclose(out);
            return false;
        }
    }

    fclose(in);
    fclose(out);
    return true;
}

/**
 * @brief Remove a directory recursively
 */
static bool remove_directory_recursive(const char* path) {
#ifdef _WIN32
    WIN32_FIND_DATAA ffd;
    char search_path[512];
    HANDLE hFind;

    snprintf(search_path, sizeof(search_path), "%s\\*", path);
    hFind = FindFirstFileA(search_path, &ffd);

    if (hFind == INVALID_HANDLE_VALUE) {
        return false;
    }

    do {
        if (strcmp(ffd.cFileName, ".") == 0 || strcmp(ffd.cFileName, "..") == 0) {
            continue;
        }

        char full_path[512];
        snprintf(full_path, sizeof(full_path), "%s\\%s", path, ffd.cFileName);

        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            remove_directory_recursive(full_path);
        } else {
            DeleteFileA(full_path);
        }
    } while (FindNextFileA(hFind, &ffd));

    FindClose(hFind);
    return RemoveDirectoryA(path) != 0;
#else
    std::error_code error;
    std::filesystem::directory_iterator entries{std::filesystem::path(path), error};
    if (error) {
        return false;
    }

    std::filesystem::directory_iterator const end;
    while (!error && entries != end) {
        std::string const name = entries->path().filename().string();
        if (name == "." || name == "..") {
            entries.increment(error);
            continue;
        }

        std::string const full_path = entries->path().string();
        std::error_code status_error;
        if (std::filesystem::is_directory(entries->status(status_error))) {
            if (!status_error) remove_directory_recursive(full_path.c_str());
        } else if (!status_error) {
            std::remove(full_path.c_str());
        }
        entries.increment(error);
    }
    if (error) return false;
    return rmdir(path) == 0;
#endif
}

/**
 * @brief Copy a directory recursively
 */
static bool copy_directory_recursive(const char* src, const char* dst) {
    if (!mkdir_recursive(dst)) {
        return false;
    }

#ifdef _WIN32
    WIN32_FIND_DATAA ffd;
    char search_path[512];
    HANDLE hFind;

    snprintf(search_path, sizeof(search_path), "%s\\*", src);
    hFind = FindFirstFileA(search_path, &ffd);

    if (hFind == INVALID_HANDLE_VALUE) {
        return false;
    }

    do {
        if (strcmp(ffd.cFileName, ".") == 0 || strcmp(ffd.cFileName, "..") == 0) {
            continue;
        }

        char src_path[512], dst_path[512];
        snprintf(src_path, sizeof(src_path), "%s\\%s", src, ffd.cFileName);
        snprintf(dst_path, sizeof(dst_path), "%s\\%s", dst, ffd.cFileName);

        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!copy_directory_recursive(src_path, dst_path)) {
                FindClose(hFind);
                return false;
            }
        } else {
            if (!copy_file(src_path, dst_path)) {
                FindClose(hFind);
                return false;
            }
        }
    } while (FindNextFileA(hFind, &ffd));

    FindClose(hFind);
    return true;
#else
    std::error_code error;
    std::filesystem::directory_iterator entries{std::filesystem::path(src), error};
    if (error) {
        return false;
    }

    std::filesystem::directory_iterator const end;
    while (!error && entries != end) {
        std::string const name = entries->path().filename().string();
        if (name == "." || name == "..") {
            entries.increment(error);
            continue;
        }

        std::string const src_path = entries->path().string();
        std::string const dst_path = std::filesystem::path(dst).append(name).string();
        std::error_code status_error;
        if (std::filesystem::is_directory(entries->status(status_error))) {
            if (!status_error && !copy_directory_recursive(src_path.c_str(), dst_path.c_str())) {
                return false;
            }
        } else if (!status_error) {
            if (!copy_file(src_path.c_str(), dst_path.c_str())) {
                return false;
            }
        }
        entries.increment(error);
    }
    return !static_cast<bool>(error);
#endif
}

static bool package_tree_directory_is_generated(const std::string& name) {
    return name == ".git" || name == ".zig-cache" || name == "zig-out" ||
           name == "dist" || name == "vj_packages" || name == "node_modules" ||
           name == ".vj-run-cache";
}

// Publish the package source closure, not only its declared entry file. A VJ
// package's entry imports sibling modules and may reference templates/assets;
// copying only `main` creates an artifact that looks installed but cannot be
// resolved or executed from a clean project root.
static bool copy_package_source_tree(const char* src, const char* dst) {
    if (!src || !dst) return false;

    std::error_code error;
    const std::filesystem::path source_root(src);
    const std::filesystem::path destination_root(dst);
    std::filesystem::create_directories(destination_root, error);
    if (error) return false;
    const std::filesystem::path absolute_destination =
        std::filesystem::absolute(destination_root, error);
    if (error) return false;

    std::filesystem::recursive_directory_iterator entries(source_root, error);
    if (error) return false;
    const std::filesystem::recursive_directory_iterator end;
    while (entries != end) {
        const std::filesystem::path current = entries->path();
        const std::filesystem::path absolute_current = std::filesystem::absolute(current, error);
        if (error) return false;
        const std::filesystem::path destination_relative =
            std::filesystem::relative(absolute_destination, absolute_current, error);
        if (error) return false;
        const std::string destination_relative_text = destination_relative.generic_string();
        if (destination_relative_text.empty() || destination_relative_text == "." ||
            (destination_relative_text.rfind("..", 0) != 0 &&
             destination_relative_text[0] != '/')) {
            if (entries->is_directory(error)) {
                if (error) return false;
                entries.disable_recursion_pending();
            }
            entries.increment(error);
            if (error) return false;
            continue;
        }
        const std::string name = current.filename().string();
        if (entries->is_directory(error)) {
            if (error) return false;
            if (package_tree_directory_is_generated(name)) {
                entries.disable_recursion_pending();
                entries.increment(error);
                continue;
            }
            const std::filesystem::path relative =
                std::filesystem::relative(current, source_root, error);
            if (error) return false;
            std::filesystem::create_directories(destination_root / relative, error);
            if (error) return false;
        } else if (entries->is_regular_file(error)) {
            if (error) return false;
            if (name == "vj.lock") {
                entries.increment(error);
                continue;
            }
            const std::filesystem::path relative =
                std::filesystem::relative(current, source_root, error);
            if (error) return false;
            const std::filesystem::path destination = destination_root / relative;
            std::filesystem::create_directories(destination.parent_path(), error);
            if (error) return false;
            std::filesystem::copy_file(current, destination,
                                       std::filesystem::copy_options::overwrite_existing, error);
            if (error) return false;
        }
        entries.increment(error);
        if (error) return false;
    }
    return true;
}

static void build_project_path(char* out, size_t out_size, const char* root, const char* path) {
    if (!out || out_size == 0) {
        return;
    }

    if (!path || path[0] == '\0') {
        snprintf(out, out_size, "%s", root ? root : ".");
        return;
    }

    if (path_is_absolute(path)) {
        snprintf(out, out_size, "%s", path);
        return;
    }

    snprintf(out, out_size, "%s/%s", root ? root : ".", path);
}

static char* string_dup(Arena* arena, const char* str, size_t len) {
    if (!str || len == 0) {
        return nullptr;
    }
    char* dup = static_cast<char*>(arena_alloc(arena, len + 1));
    if (dup) {
        memcpy(dup, str, len);
        dup[len] = '\0';
    }
    return dup;
}

static bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

static size_t parse_number(const char* str, size_t len, uint32_t* out) {
    *out = 0;
    size_t i = 0;
    while (i < len && is_digit(str[i])) {
        *out = (*out * 10) + (str[i] - '0');
        i++;
    }
    return i;
}

static char* trim_in_place(char* str) {
    if (!str) {
        return nullptr;
    }

    while (*str && isspace(static_cast<unsigned char>(*str))) {
        str++;
    }

    char* end = str + strlen(str);
    while (end > str && isspace(static_cast<unsigned char>(*(end - 1)))) {
        end--;
    }
    *end = '\0';

    return str;
}

static bool parse_lockfile_quoted_value(char* value, char** out_value, size_t* out_len) {
    if (!value || !out_value || !out_len) {
        return false;
    }

    char* trimmed = trim_in_place(value);
    size_t const len = strlen(trimmed);
    if (len < 2 || trimmed[0] != '"' || trimmed[len - 1] != '"') {
        return false;
    }

    trimmed[len - 1] = '\0';
    *out_value = trimmed + 1;
    *out_len = len - 2;
    return true;
}

static bool parse_lockfile_dependency_list(Arena* arena, char* value, const char*** out_dependencies,
                                           size_t* out_count) {
    if (!arena || !value || !out_dependencies || !out_count) {
        return false;
    }

    char* trimmed = trim_in_place(value);
    size_t const len = strlen(trimmed);
    if (len < 2 || trimmed[0] != '[' || trimmed[len - 1] != ']') {
        return false;
    }

    trimmed[len - 1] = '\0';
    char* cursor = trimmed + 1;
    cursor = trim_in_place(cursor);
    if (*cursor == '\0') {
        *out_dependencies = nullptr;
        *out_count = 0;
        return true;
    }

    size_t count = 1;
    for (char const* p = cursor; *p; ++p) {
        if (*p == ',') {
            count++;
        }
    }

    const char** dependencies =
        static_cast<const char**>(arena_alloc(arena, count * sizeof(const char*)));
    if (!dependencies) {
        return false;
    }

    size_t index = 0;
    while (*cursor) {
        char* next = strchr(cursor, ',');
        if (next) {
            *next = '\0';
        }

        char* parsed_value = nullptr;
        size_t parsed_len = 0;
        if (!parse_lockfile_quoted_value(cursor, &parsed_value, &parsed_len)) {
            return false;
        }

        dependencies[index] = string_dup(arena, parsed_value, parsed_len);
        if (!dependencies[index]) {
            return false;
        }
        index++;

        if (!next) {
            break;
        }
        cursor = trim_in_place(next + 1);
    }

    *out_dependencies = dependencies;
    *out_count = index;
    return true;
}

static int run_package_script_command(const char* project_root, const char* command) {
    if (!command) {
        return -1;
    }

    const char* root = (project_root && project_root[0] != '\0') ? project_root : ".";

#ifdef _WIN32
    char shell_command[2048];
    int const command_length = snprintf(shell_command, sizeof(shell_command),
                                        "cmd.exe /C %s", command);
    if (command_length < 0 || static_cast<size_t>(command_length) >= sizeof(shell_command)) {
        return -1;
    }

    STARTUPINFOA startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessA(nullptr, shell_command, nullptr, nullptr, FALSE, 0, nullptr, root,
                        &startup, &process)) {
        return -1;
    }

    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exit_code = 1;
    GetExitCodeProcess(process.hProcess, &exit_code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<int>(exit_code);
#else
    // NOLINTNEXTLINE(misc-include-cleaner) -- pid_t is owned by the POSIX SDK header.
    pid_t const child = fork();
    if (child < 0) {
        return -1;
    }

    if (child == 0) {
        if (chdir(root) != 0) {
            _exit(127);
        }
        execl("/bin/sh", "sh", "-c", command, static_cast<char*>(nullptr));
        _exit(127);
    }

    int status = 0;
    pid_t waited = 0;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0) {
        return -1;
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    return -1;
#endif
}

static bool run_package_lifecycle_script(VJPackageManager* pm, const char* script_name,
                                         bool required_for_install) {
    if (!pm || !pm->project || !pm->project->scripts || !script_name) {
        return true;
    }

    const char* command =
        static_cast<const char*>(hashtable_get(pm->project->scripts, script_name));
    if (!command) {
        return true;
    }

    printf("Running script '%s': %s\n\n", script_name, command);

    const char* root = pm->config.project_root ? pm->config.project_root : ".";
    int const exit_code = run_package_script_command(root, command);
    if (exit_code == 0) {
        return true;
    }

    if (required_for_install) {
        pm->last_error = "Lifecycle script failed";
    }
    fprintf(stderr, "Error: Script '%s' failed with exit code %d\n", script_name, exit_code);
    return false;
}

// ============================================================================
// Version Parsing
// ============================================================================

static VJVersionParseResult version_parse_failure(VJVersionParseError error,
                                                  const char* message) {
    return {.value = {}, .error = error, .message = message};
}

static VJVersionParseResult version_parse_success(const VJVersion& version) {
    return {.value = version, .error = VJVersionParseError::NONE, .message = nullptr};
}

VJVersionParseResult version_parse(const char* str, size_t len) {
    if (!str || len == 0) {
        return version_parse_failure(VJVersionParseError::INVALID_ARGUMENT,
                                     "version string and length are required");
    }

    VJVersion version = {};

    size_t pos = 0;

    // Skip leading 'v' or 'V' if present
    if (pos < len && (str[pos] == 'v' || str[pos] == 'V')) {
        pos++;
    }

    // Parse major version
    size_t consumed = parse_number(str + pos, len - pos, &version.major);
    if (consumed == 0) {
        return version_parse_failure(VJVersionParseError::INVALID_FORMAT,
                                     "version string has invalid format");
    }
    pos += consumed;

    // Expect '.'
    if (pos >= len || str[pos] != '.') {
        if (pos == len) {
            return version_parse_success(version);
        }
        return version_parse_failure(VJVersionParseError::INVALID_FORMAT,
                                     "version string has invalid format");
    }
    pos++;

    // Parse minor version
    consumed = parse_number(str + pos, len - pos, &version.minor);
    if (consumed == 0) {
        return version_parse_failure(VJVersionParseError::INVALID_FORMAT,
                                     "version string has invalid format");
    }
    pos += consumed;

    // Optional patch
    if (pos < len && str[pos] == '.') {
        pos++;
        consumed = parse_number(str + pos, len - pos, &version.patch);
        if (consumed == 0) {
            return version_parse_failure(VJVersionParseError::INVALID_FORMAT,
                                         "version string has invalid format");
        }
        pos += consumed;
    }

    // Optional prerelease (after '-')
    if (pos < len && str[pos] == '-') {
        pos++;
        version.prerelease = str + pos;
        size_t const prerelease_start = pos;
        while (pos < len && str[pos] != '+') {
            if (str[pos] == '.' && (pos == prerelease_start || str[pos - 1] == '.')) {
                return version_parse_failure(VJVersionParseError::INVALID_FORMAT,
                                             "version string has invalid format");
            }
            pos++;
        }
        if (pos == prerelease_start || str[pos - 1] == '.') {
            return version_parse_failure(VJVersionParseError::INVALID_FORMAT,
                                         "version string has invalid format");
        }
        version.prerelease_length = pos - prerelease_start;
    }

    // Optional build metadata (after '+')
    if (pos < len && str[pos] == '+') {
        pos++;
        version.build = str + pos;
        version.build_length = len - pos;
        pos = len;
    }

    if (pos < len && str[pos] != '-' && str[pos] != '+') {
        return version_parse_failure(VJVersionParseError::INVALID_FORMAT,
                                     "version string has invalid format");
    }

    return version_parse_success(version);
}

static int compare_prerelease_identifier(const char* a, size_t a_length, const char* b,
                                         size_t b_length) {
    bool a_numeric = a_length > 0;
    bool b_numeric = b_length > 0;
    for (size_t i = 0; i < a_length; ++i) {
        a_numeric = a_numeric && is_digit(a[i]);
    }
    for (size_t i = 0; i < b_length; ++i) {
        b_numeric = b_numeric && is_digit(b[i]);
    }
    if (a_numeric != b_numeric) {
        return a_numeric ? -1 : 1;
    }
    if (a_numeric && a_length != b_length) {
        return a_length < b_length ? -1 : 1;
    }
    size_t const min_length = a_length < b_length ? a_length : b_length;
    int const compared = memcmp(a, b, min_length);
    if (compared != 0) {
        return compared;
    }
    if (a_length != b_length) {
        return a_length < b_length ? -1 : 1;
    }
    return 0;
}

int version_compare(const VJVersion* a, const VJVersion* b) {
    if (!a || !b) {
        return 0;
    }

    // Compare major
    if (a->major != b->major) {
        return a->major > b->major ? 1 : -1;
    }

    // Compare minor
    if (a->minor != b->minor) {
        return a->minor > b->minor ? 1 : -1;
    }

    // Compare patch
    if (a->patch != b->patch) {
        return a->patch > b->patch ? 1 : -1;
    }

    // Compare prerelease
    // No prerelease > with prerelease (1.0.0 > 1.0.0-alpha)
    bool const a_has_pre = (a->prerelease != nullptr) && a->prerelease_length > 0;
    bool const b_has_pre = (b->prerelease != nullptr) && b->prerelease_length > 0;

    if (!a_has_pre && b_has_pre) {
        return 1;
    }
    if (a_has_pre && !b_has_pre) {
        return -1;
    }

    if (a_has_pre && b_has_pre) {
        size_t a_pos = 0;
        size_t b_pos = 0;
        while (a_pos < a->prerelease_length && b_pos < b->prerelease_length) {
            size_t const a_start = a_pos;
            size_t const b_start = b_pos;
            while (a_pos < a->prerelease_length && a->prerelease[a_pos] != '.') {
                ++a_pos;
            }
            while (b_pos < b->prerelease_length && b->prerelease[b_pos] != '.') {
                ++b_pos;
            }
            int const compared = compare_prerelease_identifier(
                a->prerelease + a_start, a_pos - a_start, b->prerelease + b_start,
                b_pos - b_start);
            if (compared != 0) {
                return compared;
            }
            if (a_pos < a->prerelease_length) {
                ++a_pos;
            }
            if (b_pos < b->prerelease_length) {
                ++b_pos;
            }
        }
        if (a_pos < a->prerelease_length) {
            return 1;
        }
        if (b_pos < b->prerelease_length) {
            return -1;
        }
    }

    return 0;
}

static bool same_package_version(const VJVersion& a, const VJVersion& b) {
    return a.major == b.major && a.minor == b.minor && a.patch == b.patch &&
           a.prerelease_length == b.prerelease_length &&
           (a.prerelease_length == 0 ||
            memcmp(a.prerelease, b.prerelease, a.prerelease_length) == 0) &&
           a.build_length == b.build_length &&
           (a.build_length == 0 || memcmp(a.build, b.build, a.build_length) == 0);
}

static VJVersionToStringResult version_to_string_failure(VJVersionToStringError error,
                                                         const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJVersionToStringResult version_to_string_success(const char* value) {
    return {.value = value, .error = VJVersionToStringError::NONE, .message = nullptr};
}

VJVersionToStringResult version_to_string(const VJVersion* version, Arena* arena) {
    if (!version || !arena) {
        return version_to_string_failure(VJVersionToStringError::INVALID_ARGUMENT,
                                         "version and arena are required");
    }

    char buffer[128];
    int len;

    if (version->prerelease && version->prerelease_length > 0) {
        if (version->build && version->build_length > 0) {
            len = snprintf(buffer, sizeof(buffer), "%u.%u.%u-%.*s+%.*s", version->major,
                           version->minor, version->patch, (int)version->prerelease_length,
                           version->prerelease, (int)version->build_length, version->build);
        } else {
            len = snprintf(buffer, sizeof(buffer), "%u.%u.%u-%.*s", version->major, version->minor,
                           version->patch, (int)version->prerelease_length, version->prerelease);
        }
    } else if (version->build && version->build_length > 0) {
        len = snprintf(buffer, sizeof(buffer), "%u.%u.%u+%.*s", version->major, version->minor,
                       version->patch, (int)version->build_length, version->build);
    } else {
        len = snprintf(buffer, sizeof(buffer), "%u.%u.%u", version->major, version->minor,
                       version->patch);
    }

    if (len < 0 || static_cast<size_t>(len) >= sizeof(buffer)) {
        return version_to_string_failure(VJVersionToStringError::INVALID_FORMAT,
                                         "formatted version exceeds the supported length");
    }

    const char* value = string_dup(arena, buffer, static_cast<size_t>(len));
    if (!value) {
        return version_to_string_failure(VJVersionToStringError::ALLOCATION_FAILED,
                                         "formatted version could not be allocated");
    }
    return version_to_string_success(value);
}

// ============================================================================
// Version Constraint Parsing
// ============================================================================

static VJVersionConstraintParseResult version_constraint_parse_failure(
    VJVersionConstraintParseError error, const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJVersionConstraintParseResult version_constraint_parse_success(
    VJVersionConstraint* constraint) {
    return {.value = constraint,
            .error = VJVersionConstraintParseError::NONE,
            .message = nullptr};
}

VJVersionConstraintParseResult version_constraint_parse(const char* str, size_t len,
                                                        Arena* arena) {
    if (!str || len == 0 || !arena) {
        return version_constraint_parse_failure(
            VJVersionConstraintParseError::INVALID_ARGUMENT,
            "constraint string, length, and arena are required");
    }

    VJVersionConstraint* constraint =
        static_cast<VJVersionConstraint*>(arena_alloc(arena, sizeof(VJVersionConstraint)));
    if (!constraint) {
        return version_constraint_parse_failure(VJVersionConstraintParseError::ALLOCATION_FAILED,
                                                "version constraint could not be allocated");
    }

    memset(constraint, 0, sizeof(VJVersionConstraint));

    size_t pos = 0;

    // Skip whitespace
    while (pos < len && (str[pos] == ' ' || str[pos] == '\t')) {
        pos++;
    }

    // Parse operator
    if (pos < len && str[pos] == '^') {
        constraint->op = VJVersionOp::VERSION_OP_CARET;
        pos++;
    } else if (pos < len && str[pos] == '~') {
        constraint->op = VJVersionOp::VERSION_OP_TILDE;
        pos++;
    } else if (pos < len && str[pos] == '*') {
        constraint->op = VJVersionOp::VERSION_OP_STAR;
        return version_constraint_parse_success(constraint);
    } else if (pos + 1 < len && str[pos] == '>' && str[pos + 1] == '=') {
        constraint->op = VJVersionOp::VERSION_OP_GE;
        pos += 2;
    } else if (pos + 1 < len && str[pos] == '<' && str[pos + 1] == '=') {
        constraint->op = VJVersionOp::VERSION_OP_LE;
        pos += 2;
    } else if (pos < len && str[pos] == '>') {
        constraint->op = VJVersionOp::VERSION_OP_GT;
        pos++;
    } else if (pos < len && str[pos] == '<') {
        constraint->op = VJVersionOp::VERSION_OP_LT;
        pos++;
    } else if (pos < len && str[pos] == '=') {
        constraint->op = VJVersionOp::VERSION_OP_EQ;
        pos++;
    } else {
        // Default: exact version
        constraint->op = VJVersionOp::VERSION_OP_EQ;
    }

    // Skip whitespace
    while (pos < len && (str[pos] == ' ' || str[pos] == '\t')) {
        pos++;
    }

    // Find end of version (space or end of string)
    size_t const version_start = pos;
    while (pos < len && str[pos] != ' ' && str[pos] != '\t') {
        pos++;
    }

    if (version_start == pos) {
        return version_constraint_parse_failure(VJVersionConstraintParseError::INVALID_FORMAT,
                                                "version constraint is missing a version");
    }

    // Parse version
    VJVersionParseResult const parsed = version_parse(str + version_start, pos - version_start);
    if (parsed.error != VJVersionParseError::NONE) {
        return version_constraint_parse_failure(VJVersionConstraintParseError::INVALID_FORMAT,
                                                "version constraint has invalid version");
    }
    constraint->version = parsed.value;

    // Check for compound constraint (space-separated)
    while (pos < len && (str[pos] == ' ' || str[pos] == '\t')) {
        pos++;
    }

    if (pos < len) {
        // Parse next constraint as AND
        VJVersionConstraintParseResult const next =
            version_constraint_parse(str + pos, len - pos, arena);
        if (next.error != VJVersionConstraintParseError::NONE) {
            return version_constraint_parse_failure(next.error, next.message);
        }
        constraint->next = next.value;
    }

    return version_constraint_parse_success(constraint);
}

bool version_satisfies(const VJVersion* version, const VJVersionConstraint* constraint) {
    if (!version || !constraint) {
        return false;
    }

    // Check current constraint
    bool satisfies = false;
    int const cmp = version_compare(version, &constraint->version);

    switch (constraint->op) {
        case VJVersionOp::VERSION_OP_EQ:
            satisfies = (cmp == 0);
            break;

        case VJVersionOp::VERSION_OP_GT:
            satisfies = (cmp > 0);
            break;

        case VJVersionOp::VERSION_OP_GE:
            satisfies = (cmp >= 0);
            break;

        case VJVersionOp::VERSION_OP_LT:
            satisfies = (cmp < 0);
            break;

        case VJVersionOp::VERSION_OP_LE:
            satisfies = (cmp <= 0);
            break;

        case VJVersionOp::VERSION_OP_CARET:
            // ^1.2.3 := >=1.2.3 <2.0.0 (compatible with major)
            if (cmp < 0) {
                satisfies = false;
            } else if (constraint->version.major == 0) {
                // ^0.x.y is more restrictive
                if (constraint->version.minor == 0) {
                    // ^0.0.z := =0.0.z
                    satisfies = (cmp == 0);
                } else {
                    // ^0.y.z := >=0.y.z <0.(y+1).0
                    satisfies =
                        (version->major == 0 && version->minor == constraint->version.minor);
                }
            } else {
                satisfies = (version->major == constraint->version.major);
            }
            break;

        case VJVersionOp::VERSION_OP_TILDE:
            // ~1.2.3 := >=1.2.3 <1.3.0 (compatible with minor)
            satisfies = (cmp >= 0 && version->major == constraint->version.major &&
                         version->minor == constraint->version.minor);
            break;

        case VJVersionOp::VERSION_OP_STAR:
            // * matches any version
            satisfies = true;
            break;
        }

    // Check compound constraints (AND)
    if (satisfies && constraint->next) {
        satisfies = version_satisfies(version, constraint->next);
    }

    return satisfies;
}

static VJVersionConstraintToStringResult version_constraint_to_string_failure(
    VJVersionConstraintToStringError error, const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJVersionConstraintToStringResult version_constraint_to_string_success(const char* value) {
    return {.value = value,
            .error = VJVersionConstraintToStringError::NONE,
            .message = nullptr};
}

VJVersionConstraintToStringResult version_constraint_to_string(
    const VJVersionConstraint* constraint, Arena* arena) {
    if (!constraint || !arena) {
        return version_constraint_to_string_failure(
            VJVersionConstraintToStringError::INVALID_ARGUMENT,
            "version constraint and arena are required");
    }

    char buffer[256];
    const char* op_str;

    switch (constraint->op) {
        case VJVersionOp::VERSION_OP_EQ:
            op_str = "";
            break;
        case VJVersionOp::VERSION_OP_GT:
            op_str = ">";
            break;
        case VJVersionOp::VERSION_OP_GE:
            op_str = ">=";
            break;
        case VJVersionOp::VERSION_OP_LT:
            op_str = "<";
            break;
        case VJVersionOp::VERSION_OP_LE:
            op_str = "<=";
            break;
        case VJVersionOp::VERSION_OP_CARET:
            op_str = "^";
            break;
        case VJVersionOp::VERSION_OP_TILDE:
            op_str = "~";
            break;
        case VJVersionOp::VERSION_OP_STAR: {
            const char* star = string_dup(arena, "*", 1);
            if (!star) {
                return version_constraint_to_string_failure(
                    VJVersionConstraintToStringError::ALLOCATION_FAILED,
                    "formatted version constraint could not be allocated");
            }
            return version_constraint_to_string_success(star);
        }
        default:
            return version_constraint_to_string_failure(
                VJVersionConstraintToStringError::INVALID_FORMAT,
                "version constraint has an unknown operator");
    }

    VJVersionToStringResult const version_result = version_to_string(&constraint->version, arena);
    if (version_result.error != VJVersionToStringError::NONE) {
        return version_constraint_to_string_failure(
            version_result.error == VJVersionToStringError::ALLOCATION_FAILED
                ? VJVersionConstraintToStringError::ALLOCATION_FAILED
                : VJVersionConstraintToStringError::INVALID_FORMAT,
            version_result.message ? version_result.message : "version formatting failed");
    }

    int len = snprintf(buffer, sizeof(buffer), "%s%s", op_str, version_result.value);
    if (len < 0 || static_cast<size_t>(len) >= sizeof(buffer)) {
        return version_constraint_to_string_failure(
            VJVersionConstraintToStringError::INVALID_FORMAT,
            "formatted version constraint exceeds the supported length");
    }

    if (constraint->next) {
        VJVersionConstraintToStringResult const next_result =
            version_constraint_to_string(constraint->next, arena);
        if (next_result.error != VJVersionConstraintToStringError::NONE) {
            return next_result;
        }
        size_t const remaining = sizeof(buffer) - static_cast<size_t>(len);
        int const suffix_len = snprintf(buffer + len, remaining, " %s", next_result.value);
        if (suffix_len < 0 || static_cast<size_t>(suffix_len) >= remaining) {
            return version_constraint_to_string_failure(
                VJVersionConstraintToStringError::INVALID_FORMAT,
                "formatted version constraint exceeds the supported length");
        }
        len += suffix_len;
    }

    const char* value = string_dup(arena, buffer, static_cast<size_t>(len));
    if (!value) {
        return version_constraint_to_string_failure(
            VJVersionConstraintToStringError::ALLOCATION_FAILED,
            "formatted version constraint could not be allocated");
    }
    return version_constraint_to_string_success(value);
}

// ============================================================================
// Package Creation
// ============================================================================

static VJPackageCreateResult package_create_failure(VJPackageCreateError error,
                                                    const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJPackageCreateResult package_create_success(VJPackage* package) {
    return {.value = package, .error = VJPackageCreateError::NONE, .message = nullptr};
}

VJPackageCreateResult package_create(Arena* arena, const char* name, size_t name_len) {
    if (!arena || !name || name_len == 0) {
        return package_create_failure(VJPackageCreateError::INVALID_ARGUMENT,
                                      "arena, package name, and name length are required");
    }

    VJPackage* package = static_cast<VJPackage*>(arena_alloc(arena, sizeof(VJPackage)));
    if (!package) {
        return package_create_failure(VJPackageCreateError::PACKAGE_ALLOCATION_FAILED,
                                      "package allocation failed");
    }

    memset(package, 0, sizeof(VJPackage));

    package->name = string_dup(arena, name, name_len);
    if (!package->name) {
        return package_create_failure(VJPackageCreateError::NAME_ALLOCATION_FAILED,
                                      "package name allocation failed");
    }
    package->name_length = name_len;
    package->version.major = 1;
    package->version.minor = 0;
    package->version.patch = 0;
    package->arena = arena;
    package->scripts = hashtable_create(16);
    if (!package->scripts) {
        return package_create_failure(VJPackageCreateError::SCRIPT_TABLE_ALLOCATION_FAILED,
                                      "package scripts table allocation failed");
    }

    return package_create_success(package);
}

void package_free(VJPackage* package) {
    if (!package) {
        return;
    }

    if (package->scripts) {
        hashtable_destroy(package->scripts);
    }
}

static VJPackageDependencyAddResult package_dependency_add_failure(
    VJPackageDependencyAddError error, const char* message) {
    return {.value = false, .error = error, .message = message};
}

static VJPackageDependencyAddResult package_dependency_add_success() {
    return {.value = true, .error = VJPackageDependencyAddError::NONE, .message = nullptr};
}

VJPackageDependencyAddResult package_add_dependency(VJPackage* package, VJDependency* dep,
                                                    Arena* arena) {
    if (!package || !dep || !arena) {
        return package_dependency_add_failure(VJPackageDependencyAddError::INVALID_ARGUMENT,
                                              "package, dependency, and arena are required");
    }

    VJDependency** target_deps;
    size_t* target_count;

    switch (dep->type) {
        case VJDependencyType::DEP_DEV:
            target_deps = &package->dev_dependencies;
            target_count = &package->dev_dependency_count;
            break;
        case VJDependencyType::DEP_PEER:
            target_deps = &package->peer_dependencies;
            target_count = &package->peer_dependency_count;
            break;
        default:
            target_deps = &package->dependencies;
            target_count = &package->dependency_count;
            break;
    }

    size_t const new_count = *target_count + 1;
    VJDependency* new_deps =
        static_cast<VJDependency*>(arena_alloc(arena, new_count * sizeof(VJDependency)));
    if (!new_deps) {
        return package_dependency_add_failure(VJPackageDependencyAddError::ALLOCATION_FAILED,
                                              "dependency list allocation failed");
    }

    if (*target_deps && *target_count > 0) {
        memcpy(new_deps, *target_deps, *target_count * sizeof(VJDependency));
    }

    new_deps[*target_count] = *dep;
    *target_deps = new_deps;
    *target_count = new_count;
    return package_dependency_add_success();
}

static VJPackageDependencyLookupResult package_dependency_lookup_failure(
    VJPackageDependencyLookupError error, const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJPackageDependencyLookupResult package_dependency_lookup_success(VJDependency* dependency) {
    return {.value = dependency,
            .error = VJPackageDependencyLookupError::NONE,
            .message = nullptr};
}

VJPackageDependencyLookupResult package_get_dependency(VJPackage* package, const char* name,
                                                        size_t len) {
    if (!package || !name || len == 0) {
        return package_dependency_lookup_failure(VJPackageDependencyLookupError::INVALID_ARGUMENT,
                                                 "package, dependency name, and name length are required");
    }

    // Check runtime dependencies
    for (size_t i = 0; i < package->dependency_count; i++) {
        if (package->dependencies[i].name_length == len &&
            memcmp(package->dependencies[i].name, name, len) == 0) {
            return package_dependency_lookup_success(&package->dependencies[i]);
        }
    }

    // Check dev dependencies
    for (size_t i = 0; i < package->dev_dependency_count; i++) {
        if (package->dev_dependencies[i].name_length == len &&
            memcmp(package->dev_dependencies[i].name, name, len) == 0) {
            return package_dependency_lookup_success(&package->dev_dependencies[i]);
        }
    }

    return package_dependency_lookup_failure(VJPackageDependencyLookupError::NOT_FOUND,
                                             "dependency was not found");
}

// ============================================================================
// Simple JSON Parsing for vj.json
// ============================================================================

struct JSONParser {
    const char* src;
    size_t len;
    size_t pos;
    Arena* arena;
};

static void json_skip_whitespace(JSONParser* p) {
    while (p->pos < p->len && (p->src[p->pos] == ' ' || p->src[p->pos] == '\t' ||
                               p->src[p->pos] == '\n' || p->src[p->pos] == '\r')) {
        p->pos++;
    }
}

static bool json_expect(JSONParser* p, char c) {
    json_skip_whitespace(p);
    if (p->pos < p->len && p->src[p->pos] == c) {
        p->pos++;
        return true;
    }
    return false;
}

static char* json_parse_string(JSONParser* p) {
    json_skip_whitespace(p);
    if (p->pos >= p->len || p->src[p->pos] != '"') {
        return nullptr;
    }
    p->pos++;  // Skip opening quote

    size_t const start = p->pos;
    while (p->pos < p->len && p->src[p->pos] != '"') {
        if (p->src[p->pos] == '\\' && p->pos + 1 < p->len) {
            p->pos++;  // Skip escape
        }
        p->pos++;
    }

    size_t const length = p->pos - start;
    char* result = string_dup(p->arena, p->src + start, length);

    if (p->pos < p->len) {
        p->pos++;  // Skip closing quote
    }

    return result;
}

static bool json_parse_dependencies(JSONParser* p, VJPackage* package,
                                    VJDependencyType type) {
    if (!json_expect(p, '{')) {
        return false;
    }

    while (p->pos < p->len) {
        json_skip_whitespace(p);
        if (p->pos >= p->len) {
            return false;
        }
        if (p->src[p->pos] == '}') {
            p->pos++;
            break;
        }

        // Parse dependency name
        char const* name = json_parse_string(p);
        if (!name) {
            return false;
        }

        if (!json_expect(p, ':')) {
            return false;
        }

        // Parse version constraint
        char const* constraint_str = json_parse_string(p);
        if (!constraint_str) {
            return false;
        }

        // Create dependency
        VJDependency dep;
        dep.name = name;
        dep.name_length = strlen(name);
        VJVersionConstraintParseResult const parsed_constraint =
            version_constraint_parse(constraint_str, strlen(constraint_str), p->arena);
        dep.constraint = parsed_constraint.value;
        if (parsed_constraint.error != VJVersionConstraintParseError::NONE) {
            return false;
        }
        dep.type = type;
        dep.is_resolved = false;
        dep.resolved_package = nullptr;

        VJPackageDependencyAddResult const added = package_add_dependency(package, &dep, p->arena);
        if (!added.value) {
            return false;
        }

        // Skip comma if present
        json_skip_whitespace(p);
        if (p->pos < p->len && p->src[p->pos] == ',') {
            p->pos++;
        }
    }

    return true;
}

static bool json_parse_scripts(JSONParser* p, VJPackage* package) {
    if (!package || !package->scripts || !json_expect(p, '{')) {
        return false;
    }

    while (p->pos < p->len) {
        json_skip_whitespace(p);
        if (p->pos >= p->len) {
            return false;
        }
        if (p->src[p->pos] == '}') {
            p->pos++;
            break;
        }

        char const* name = json_parse_string(p);
        if (!name) {
            return false;
        }

        if (!json_expect(p, ':')) {
            return false;
        }

        char* command = json_parse_string(p);
        if (!command) {
            return false;
        }

        if (!hashtable_set(package->scripts, name, command)) {
            return false;
        }

        json_skip_whitespace(p);
        if (p->pos < p->len && p->src[p->pos] == ',') {
            p->pos++;
        }
    }

    return true;
}

static VJPackageLoadResult package_load_failure(VJPackageLoadError error, const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJPackageLoadResult package_load_success(VJPackage* package) {
    return {.value = package, .error = VJPackageLoadError::NONE, .message = nullptr};
}

VJPackageLoadResult package_load_manifest(Arena* arena, const char* path) { // NOLINT(readability-function-size): manifest validation stays in one transaction.
    if (!arena || !path) {
        return package_load_failure(VJPackageLoadError::INVALID_ARGUMENT,
                                    "manifest arena and path are required");
    }

    // Read file
    FILE* f = fopen(path, "rb");
    if (!f) {
        return package_load_failure(errno == ENOENT ? VJPackageLoadError::NOT_FOUND
                                                    : VJPackageLoadError::READ_FAILED,
                                    errno == ENOENT ? "manifest file was not found"
                                                    : "manifest file could not be opened");
    }

    fseek(f, 0, SEEK_END);
    long const size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size <= 0) {
        fclose(f);
        return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                    "manifest file is empty");
    }

    char* content = static_cast<char*>(vj_heap_alloc(size + 1));
    if (!content) {
        fclose(f);
        return package_load_failure(VJPackageLoadError::OUT_OF_MEMORY,
                                    "manifest contents could not be allocated");
    }

    size_t const read = fread(content, 1, size, f);
    fclose(f);
    content[read] = '\0';

    // Parse JSON
    JSONParser parser = {.src = content, .len = read, .pos = 0, .arena = arena};

    VJPackage* package = nullptr;

    if (!json_expect(&parser, '{')) {
        vj_heap_free(content);
        return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                    "manifest must start with an object");
    }

    bool closed_object = false;
    VJVersion pending_version = {};
    bool has_pending_version = false;

    // Parse fields
    while (parser.pos < parser.len) {
        json_skip_whitespace(&parser);
        if (parser.pos >= parser.len) {
            vj_heap_free(content);
            return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                        "manifest object is not closed");
        }
        if (parser.src[parser.pos] == '}') {
            parser.pos++;
            closed_object = true;
            break;
        }

        char const* key = json_parse_string(&parser);
        if (!key) {
            vj_heap_free(content);
            return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                        "manifest field name must be a string");
        }

        if (!json_expect(&parser, ':')) {
            vj_heap_free(content);
            return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                        "manifest field is missing a colon");
        }

        if (strcmp(key, "name") == 0) {
            char const* name = json_parse_string(&parser);
            if (!package && name) {
                VJPackageCreateResult const created = package_create(arena, name, strlen(name));
                if (created.error != VJPackageCreateError::NONE) {
                    vj_heap_free(content);
                    if (created.error == VJPackageCreateError::INVALID_ARGUMENT) {
                        return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                                    created.message);
                    }
                    return package_load_failure(VJPackageLoadError::OUT_OF_MEMORY,
                                                created.message);
                }
                package = created.value;
                if (has_pending_version) {
                    package->version = pending_version;
                }
            } else if (!name) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest name must be a string");
            }
        } else if (strcmp(key, "version") == 0) {
            char const* version_str = json_parse_string(&parser);
            if (!version_str) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest version must be a string");
            }
            VJVersionParseResult const parsed = version_parse(version_str, strlen(version_str));
            if (parsed.error != VJVersionParseError::NONE) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest version is invalid");
            }
            if (package) {
                package->version = parsed.value;
            } else {
                pending_version = parsed.value;
                has_pending_version = true;
            }
        } else if (strcmp(key, "workspace") == 0) {
            vj_heap_free(content);
            return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                        "invalid workspace manifest or unsupported package command");
        } else if (strcmp(key, "description") == 0) {
            char const* desc = json_parse_string(&parser);
            if (!desc) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest description must be a string");
            }
            if (package) {
                package->description = desc;
                package->description_length = strlen(desc);
            }
        } else if (strcmp(key, "main") == 0) {
            char const* main = json_parse_string(&parser);
            if (!main) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest main must be a string");
            }
            if (package) {
                package->main = main;
                package->main_length = strlen(main);
            }
        } else if (strcmp(key, "author") == 0) {
            char const* author = json_parse_string(&parser);
            if (!author) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest author must be a string");
            }
            if (package) {
                package->author = author;
                package->author_length = strlen(author);
            }
        } else if (strcmp(key, "license") == 0) {
            char const* license = json_parse_string(&parser);
            if (!license) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest license must be a string");
            }
            if (package) {
                package->license = license;
                package->license_length = strlen(license);
            }
        } else if (strcmp(key, "dependencies") == 0) {
            if (!package || !json_parse_dependencies(&parser, package, VJDependencyType::DEP_RUNTIME)) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest dependencies are invalid");
            }
        } else if (strcmp(key, "devDependencies") == 0) {
            if (!package || !json_parse_dependencies(&parser, package, VJDependencyType::DEP_DEV)) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest devDependencies are invalid");
            }
        } else if (strcmp(key, "scripts") == 0) {
            if (!package || !json_parse_scripts(&parser, package)) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest scripts are invalid");
            }
        } else {
            // Skip unknown field value
            json_skip_whitespace(&parser);
            if (parser.pos >= parser.len) {
                vj_heap_free(content);
                return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                            "manifest field has no value");
            }
            if (parser.src[parser.pos] == '"') {
                json_parse_string(&parser);
            } else if (parser.src[parser.pos] == '{') {
                int depth = 1;
                parser.pos++;
                while (parser.pos < parser.len && depth > 0) {
                    if (parser.src[parser.pos] == '{') {
                        depth++;
                    } else if (parser.src[parser.pos] == '}') {
                        depth--;
                    }
                    parser.pos++;
                }
            } else if (parser.src[parser.pos] == '[') {
                int depth = 1;
                parser.pos++;
                while (parser.pos < parser.len && depth > 0) {
                    if (parser.src[parser.pos] == '[') {
                        depth++;
                    } else if (parser.src[parser.pos] == ']') {
                        depth--;
                    }
                    parser.pos++;
                }
            } else {
                // Number or boolean
                while (parser.pos < parser.len && parser.src[parser.pos] != ',' &&
                       parser.src[parser.pos] != '}') {
                    parser.pos++;
                }
            }
        }

        // Skip comma if present
        json_skip_whitespace(&parser);
        if (parser.pos < parser.len && parser.src[parser.pos] == ',') {
            parser.pos++;
        }
    }

    json_skip_whitespace(&parser);
    if (!closed_object || parser.pos != parser.len || !package || package->name_length == 0) {
        vj_heap_free(content);
        return package_load_failure(VJPackageLoadError::INVALID_MANIFEST,
                                    "manifest must contain a complete named object");
    }

    vj_heap_free(content);

    if (package) {
        package->path = string_dup(arena, path, strlen(path));
        package->path_length = strlen(path);
        package->is_local = true;
    }

    return package_load_success(package);
}

struct ManifestScriptsWriteContext {
    FILE* file;
    size_t remaining;
};

static VJPackageSaveResult package_save_failure(VJPackageSaveError error, const char* message) {
    return {.error = error, .message = message};
}

static VJPackageSaveResult package_save_success() {
    return {.error = VJPackageSaveError::NONE, .message = nullptr};
}

VJPackageSaveResult package_save_manifest(const VJPackage* package, const char* path) {
    if (!package || !path) {
        return package_save_failure(VJPackageSaveError::INVALID_ARGUMENT,
                                    "manifest package and path are required");
    }

    FILE* f = fopen(path, "w");
    if (!f) {
        return package_save_failure(VJPackageSaveError::OPEN_FAILED,
                                    "manifest file could not be opened for writing");
    }

    fprintf(f, "{\n");
    fprintf(f, "  \"name\": \"%.*s\",\n", (int)package->name_length, package->name);
    fprintf(f, "  \"version\": \"%u.%u.%u\",\n", package->version.major, package->version.minor,
            package->version.patch);

    if (package->description) {
        fprintf(f, "  \"description\": \"%.*s\",\n", (int)package->description_length,
                package->description);
    }

    if (package->main) {
        fprintf(f, "  \"main\": \"%.*s\",\n", (int)package->main_length, package->main);
    }

    if (package->author) {
        fprintf(f, "  \"author\": \"%.*s\",\n", (int)package->author_length, package->author);
    }

    if (package->license) {
        fprintf(f, "  \"license\": \"%.*s\",\n", (int)package->license_length, package->license);
    }

    // Dependencies
    if (package->dependency_count > 0) {
        fprintf(f, "  \"dependencies\": {\n");
        for (size_t i = 0; i < package->dependency_count; i++) {
            VJDependency const* dep = &package->dependencies[i];
            VJVersionConstraintToStringResult const formatted_constraint =
                version_constraint_to_string(dep->constraint, package->arena);
            if (formatted_constraint.error != VJVersionConstraintToStringError::NONE) {
                fclose(f);
                return package_save_failure(
                    VJPackageSaveError::CONSTRAINT_FORMAT_FAILED,
                    formatted_constraint.message ? formatted_constraint.message
                                                  : "dependency constraint formatting failed");
            }
            fprintf(f, "    \"%.*s\": \"%s\"%s\n", (int)dep->name_length, dep->name,
                    formatted_constraint.value,
                    i < package->dependency_count - 1 ? "," : "");
        }
        fprintf(f, "  },\n");
    }

    // Dev dependencies
    if (package->dev_dependency_count > 0) {
        fprintf(f, "  \"devDependencies\": {\n");
        for (size_t i = 0; i < package->dev_dependency_count; i++) {
            VJDependency const* dep = &package->dev_dependencies[i];
            VJVersionConstraintToStringResult const formatted_constraint =
                version_constraint_to_string(dep->constraint, package->arena);
            if (formatted_constraint.error != VJVersionConstraintToStringError::NONE) {
                fclose(f);
                return package_save_failure(
                    VJPackageSaveError::CONSTRAINT_FORMAT_FAILED,
                    formatted_constraint.message ? formatted_constraint.message
                                                  : "dependency constraint formatting failed");
            }
            fprintf(f, "    \"%.*s\": \"%s\"%s\n", (int)dep->name_length, dep->name,
                    formatted_constraint.value,
                    i < package->dev_dependency_count - 1 ? "," : "");
        }
        fprintf(f, package->scripts && !hashtable_is_empty(package->scripts) ? "  },\n"
                                                                            : "  }\n");
    }

    if (package->scripts && !hashtable_is_empty(package->scripts)) {
        fprintf(f, "  \"scripts\": {\n");
        ManifestScriptsWriteContext context = {
            .file = f,
            .remaining = hashtable_size(package->scripts),
        };
        vj::utils::hashtable_foreach_impl(
            package->scripts, [&context](const char* key, void* value) {
                if (!key || !value) {
                    return;
                }
                const char* command = static_cast<const char*>(value);
                fprintf(context.file, "    \"%s\": \"%s\"%s\n", key, command,
                        context.remaining > 1 ? "," : "");
                if (context.remaining > 0) {
                    context.remaining--;
                }
            });
        fprintf(f, "  }\n");
    }

    fprintf(f, "}\n");

    if (ferror(f)) {
        fclose(f);
        return package_save_failure(VJPackageSaveError::WRITE_FAILED,
                                    "manifest write failed");
    }
    if (fclose(f) != 0) {
        return package_save_failure(VJPackageSaveError::WRITE_FAILED,
                                    "manifest close failed after writing");
    }
    return package_save_success();
}

// ============================================================================
// Lock File
// ============================================================================

static VJLockfileCreateResult lockfile_create_failure(VJLockfileCreateError error,
                                                      const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJLockfileCreateResult lockfile_create_success(VJLockFile* lockfile) {
    return {.value = lockfile, .error = VJLockfileCreateError::NONE, .message = nullptr};
}

VJLockfileCreateResult lockfile_create(Arena* arena) {
    if (!arena) {
        return lockfile_create_failure(VJLockfileCreateError::INVALID_ARGUMENT,
                                        "lockfile arena is required");
    }

    VJLockFile* lockfile = static_cast<VJLockFile*>(arena_alloc(arena, sizeof(VJLockFile)));
    if (!lockfile) {
        return lockfile_create_failure(VJLockfileCreateError::ALLOCATION_FAILED,
                                        "lockfile allocation failed");
    }

    memset(lockfile, 0, sizeof(VJLockFile));
    lockfile->lockfile_version = "1";
    lockfile->arena = arena;

    return lockfile_create_success(lockfile);
}

static VJLockfileLoadResult lockfile_load_failure(VJLockfileLoadError error, const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJLockfileLoadResult lockfile_load_success(VJLockFile* lockfile) {
    return {.value = lockfile, .error = VJLockfileLoadError::NONE, .message = nullptr};
}

VJLockfileLoadResult lockfile_load(Arena* arena, const char* path) { // NOLINT(readability-function-size): lockfile parsing and validation are one transaction.
    if (!arena || !path) {
        return lockfile_load_failure(VJLockfileLoadError::INVALID_ARGUMENT,
                                     "lockfile arena and path are required");
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return lockfile_load_failure(errno == ENOENT ? VJLockfileLoadError::NOT_FOUND
                                                     : VJLockfileLoadError::OPEN_FAILED,
                                     errno == ENOENT ? "lockfile was not found"
                                                     : "lockfile could not be opened");
    }

    VJLockfileCreateResult const created = lockfile_create(arena);
    if (created.error != VJLockfileCreateError::NONE) {
        return lockfile_load_failure(VJLockfileLoadError::OUT_OF_MEMORY,
                                     created.message);
    }
    VJLockFile* lockfile = created.value;

    std::string line;
    VJLockEntry current_entry = {};
    bool in_package = false;
    bool has_version = false;

    auto flush_entry = [&]() -> VJLockfileLoadResult {
        if (in_package && !has_version) {
            return lockfile_load_failure(VJLockfileLoadError::INVALID_LOCKFILE,
                                         "lockfile package version is required");
        }
        if (current_entry.name && current_entry.name_length > 0) {
            VJLockfileEntryAddResult const added = lockfile_add_entry(lockfile, &current_entry, arena);
            if (!added.value) {
                return lockfile_load_failure(VJLockfileLoadError::OUT_OF_MEMORY,
                                             "lockfile entry allocation failed");
            }
        }
        current_entry = {};
        has_version = false;
        return lockfile_load_success(lockfile);
    };

    while (std::getline(input, line)) {
        char* trimmed = trim_in_place(line.data());
        if (*trimmed == '\0' || *trimmed == '#') {
            continue;
        }

        if (strcmp(trimmed, "[[package]]") == 0) {
            auto const flushed = flush_entry();
            if (!flushed.value) {
                return flushed;
            }
            in_package = true;
            continue;
        }

        char* equals = strchr(trimmed, '=');
        char* colon = strchr(trimmed, ':');
        if (!equals && !colon) {
            continue;
        }

        bool const is_top_level = ((colon != nullptr) && ((equals == nullptr) || colon < equals));
        char* separator = is_top_level ? colon : equals;
        *separator = '\0';

        char const* key = trim_in_place(trimmed);
        char* value = trim_in_place(separator + 1);

        if (is_top_level) {
            char* parsed_value = nullptr;
            size_t parsed_len = 0;
            if (strcmp(key, "lockfile_version") == 0 &&
                parse_lockfile_quoted_value(value, &parsed_value, &parsed_len)) {
                lockfile->lockfile_version = string_dup(arena, parsed_value, parsed_len);
            } else if (strcmp(key, "lockfile_version") == 0) {
                lockfile->lockfile_version = string_dup(arena, value, strlen(value));
            }
            continue;
        }

        if (!in_package) {
            continue;
        }

        if (strcmp(key, "name") == 0) {
            char* parsed_value = nullptr;
            size_t parsed_len = 0;
            if (!parse_lockfile_quoted_value(value, &parsed_value, &parsed_len)) {
                return lockfile_load_failure(VJLockfileLoadError::INVALID_LOCKFILE,
                                             "lockfile package name is invalid");
            }
            current_entry.name = string_dup(arena, parsed_value, parsed_len);
            current_entry.name_length = parsed_len;
        } else if (strcmp(key, "version") == 0) {
            char* parsed_value = nullptr;
            size_t parsed_len = 0;
            if (!parse_lockfile_quoted_value(value, &parsed_value, &parsed_len)) {
                return lockfile_load_failure(VJLockfileLoadError::INVALID_LOCKFILE,
                                             "lockfile package version is invalid");
            }
            const char* version_text = string_dup(arena, parsed_value, parsed_len);
            if (!version_text) {
                return lockfile_load_failure(VJLockfileLoadError::OUT_OF_MEMORY,
                                             "lockfile package version could not be allocated");
            }
            VJVersionParseResult const parsed = version_parse(version_text, parsed_len);
            if (parsed.error != VJVersionParseError::NONE) {
                return lockfile_load_failure(VJLockfileLoadError::INVALID_LOCKFILE,
                                             "lockfile package version is invalid");
            }
            current_entry.version = parsed.value;
            has_version = true;
        } else if (strcmp(key, "source") == 0) {
            char* parsed_value = nullptr;
            size_t parsed_len = 0;
            if (!parse_lockfile_quoted_value(value, &parsed_value, &parsed_len)) {
                return lockfile_load_failure(VJLockfileLoadError::INVALID_LOCKFILE,
                                             "lockfile package source is invalid");
            }
            current_entry.resolved_url = string_dup(arena, parsed_value, parsed_len);
            current_entry.resolved_url_length = parsed_len;
        } else if (strcmp(key, "integrity") == 0) {
            char* parsed_value = nullptr;
            size_t parsed_len = 0;
            if (!parse_lockfile_quoted_value(value, &parsed_value, &parsed_len)) {
                return lockfile_load_failure(VJLockfileLoadError::INVALID_LOCKFILE,
                                             "lockfile package integrity is invalid");
            }
            current_entry.integrity = string_dup(arena, parsed_value, parsed_len);
            current_entry.integrity_length = parsed_len;
        } else if (strcmp(key, "dependencies") == 0) {
            if (!parse_lockfile_dependency_list(arena, value, &current_entry.dependencies,
                                                &current_entry.dependency_count)) {
                return lockfile_load_failure(VJLockfileLoadError::INVALID_LOCKFILE,
                                             "lockfile dependency list is invalid");
            }
        }
    }

    if (input.bad()) {
        return lockfile_load_failure(VJLockfileLoadError::INVALID_LOCKFILE,
                                     "lockfile could not be read");
    }
    return flush_entry();
}

static VJLockfileEntryAddResult lockfile_entry_add_failure(VJLockfileEntryAddError error,
                                                           const char* message) {
    return {.value = false, .error = error, .message = message};
}

static VJLockfileEntryAddResult lockfile_entry_add_success() {
    return {.value = true, .error = VJLockfileEntryAddError::NONE, .message = nullptr};
}

VJLockfileEntryAddResult lockfile_add_entry(VJLockFile* lockfile,
                                            const VJLockEntry* entry,
                                            Arena* arena) {
    if (!lockfile || !entry || !arena) {
        return lockfile_entry_add_failure(VJLockfileEntryAddError::INVALID_ARGUMENT,
                                          "lockfile, entry, and arena are required");
    }

    size_t const new_count = lockfile->entry_count + 1;
    VJLockEntry* new_entries =
        static_cast<VJLockEntry*>(arena_alloc(arena, new_count * sizeof(VJLockEntry)));
    if (!new_entries) {
        return lockfile_entry_add_failure(VJLockfileEntryAddError::ALLOCATION_FAILED,
                                          "lockfile entry list allocation failed");
    }

    if (lockfile->entries && lockfile->entry_count > 0) {
        memcpy(new_entries, lockfile->entries, lockfile->entry_count * sizeof(VJLockEntry));
    }

    new_entries[lockfile->entry_count] = *entry;
    lockfile->entries = new_entries;
    lockfile->entry_count = new_count;
    return lockfile_entry_add_success();
}

static VJLockfileEntryLookupResult lockfile_entry_lookup_failure(
    VJLockfileEntryLookupError error, const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJLockfileEntryLookupResult lockfile_entry_lookup_success(VJLockEntry* entry) {
    return {.value = entry, .error = VJLockfileEntryLookupError::NONE, .message = nullptr};
}

VJLockfileEntryLookupResult lockfile_get_entry(VJLockFile* lockfile,
                                               const char* name,
                                               size_t len) {
    if (!lockfile || !name || len == 0) {
        return lockfile_entry_lookup_failure(VJLockfileEntryLookupError::INVALID_ARGUMENT,
                                             "lockfile, entry name, and name length are required");
    }

    for (size_t i = 0; i < lockfile->entry_count; i++) {
        if (lockfile->entries[i].name_length == len &&
            memcmp(lockfile->entries[i].name, name, len) == 0) {
            return lockfile_entry_lookup_success(&lockfile->entries[i]);
        }
    }

    return lockfile_entry_lookup_failure(VJLockfileEntryLookupError::NOT_FOUND,
                                         "lockfile entry was not found");
}

static VJLockfileSaveResult lockfile_save_failure(VJLockfileSaveError error, const char* message) {
    return {.error = error, .message = message};
}

static VJLockfileSaveResult lockfile_save_success() {
    return {.error = VJLockfileSaveError::NONE, .message = nullptr};
}

VJLockfileSaveResult lockfile_save(const VJLockFile* lockfile, const char* path) {
    if (!lockfile || !path) {
        return lockfile_save_failure(VJLockfileSaveError::INVALID_ARGUMENT,
                                     "lockfile and path are required");
    }

    std::vector<const char*> versions;
    versions.reserve(lockfile->entry_count);
    for (size_t i = 0; i < lockfile->entry_count; ++i) {
        auto const formatted = version_to_string(&lockfile->entries[i].version, lockfile->arena);
        if (!formatted.value) {
            return lockfile_save_failure(VJLockfileSaveError::WRITE_FAILED, formatted.message);
        }
        versions.push_back(formatted.value);
    }

    FILE* f = fopen(path, "w");
    if (!f) {
        return lockfile_save_failure(VJLockfileSaveError::OPEN_FAILED,
                                     "lockfile could not be opened for writing");
    }

    fprintf(f, "# VJ Language Lock File (vj.lock)\n");
    fprintf(f, "# This file is auto-generated. Do not edit manually.\n\n");
    fprintf(f, "lockfile_version: %s\n\n", lockfile->lockfile_version);

    for (size_t i = 0; i < lockfile->entry_count; i++) {
        VJLockEntry const* entry = &lockfile->entries[i];

        fprintf(f, "[[package]]\n");
        fprintf(f, "name = \"%.*s\"\n", (int)entry->name_length, entry->name);
        fprintf(f, "version = \"%s\"\n", versions[i]);

        if (entry->resolved_url) {
            fprintf(f, "source = \"%.*s\"\n", (int)entry->resolved_url_length, entry->resolved_url);
        }

        if (entry->integrity) {
            fprintf(f, "integrity = \"%.*s\"\n", (int)entry->integrity_length, entry->integrity);
        }

        fprintf(f, "dependencies = [");
        for (size_t j = 0; j < entry->dependency_count; j++) {
            fprintf(f, "\"%s\"%s", entry->dependencies[j],
                    j < entry->dependency_count - 1 ? ", " : "");
        }
        fprintf(f, "]\n");

        fprintf(f, "\n");
    }

    if (ferror(f)) {
        fclose(f);
        return lockfile_save_failure(VJLockfileSaveError::WRITE_FAILED,
                                     "lockfile write failed");
    }
    if (fclose(f) != 0) {
        return lockfile_save_failure(VJLockfileSaveError::WRITE_FAILED,
                                     "lockfile close failed after writing");
    }
    return lockfile_save_success();
}

static const char** lockfile_copy_dependency_names(Arena* arena, const VJPackage* package,
                                                   size_t* out_count) {
    if (!arena || !package || !out_count) {
        return nullptr;
    }

    *out_count = package->dependency_count;
    if (package->dependency_count == 0) {
        return nullptr;
    }

    const char** dependencies = static_cast<const char**>(
        arena_alloc(arena, package->dependency_count * sizeof(const char*)));
    if (!dependencies) {
        *out_count = 0;
        return nullptr;
    }

    for (size_t i = 0; i < package->dependency_count; i++) {
        dependencies[i] = string_dup(arena, package->dependencies[i].name,
                                     package->dependencies[i].name_length);
        if (!dependencies[i]) {
            *out_count = 0;
            return nullptr;
        }
    }

    return dependencies;
}

static bool path_is_absolute_local(const char* path) {
    if (!path || !*path) {
        return false;
    }
#ifdef _WIN32
    return (strlen(path) >= 3 && isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' &&
            (path[2] == '/' || path[2] == '\\')) ||
           (path[0] == '\\' && path[1] == '\\');
#else
    return path[0] == '/';
#endif
}

static bool lockfile_format_local_source_path(VJPackageManager* pm, const char* package_path,
                                              char* buffer, size_t buffer_size) {
    if (!pm || !package_path || !buffer || buffer_size == 0) {
        return false;
    }

    const char* root = pm->config.project_root ? pm->config.project_root : ".";
    if (!path_is_absolute_local(package_path)) {
        return snprintf(buffer, buffer_size, "%s", package_path) > 0 &&
               strlen(package_path) < buffer_size;
    }

    size_t root_len = strlen(root);
    while (root_len > 0 && (root[root_len - 1] == '/' || root[root_len - 1] == '\\')) {
        root_len--;
    }

    if (root_len > 0 && strncmp(package_path, root, root_len) == 0 &&
        (package_path[root_len] == '/' || package_path[root_len] == '\\')) {
        const char* relative_path = package_path + root_len + 1;
        return snprintf(buffer, buffer_size, "%s", relative_path) > 0 &&
               strlen(relative_path) < buffer_size;
    }

    return snprintf(buffer, buffer_size, "%s", package_path) > 0 &&
           strlen(package_path) < buffer_size;
}

static bool lockfile_collect_installed_package(VJPackageManager* pm, VJLockFile* lockfile,
                                               const char* packages_dir, const char* package_name,
                                               size_t package_name_len,
                                               const std::unordered_map<std::string, std::string>& sources = {}) {
    if (!pm || !lockfile || !packages_dir || !package_name) {
        return false;
    }

    VJLockfileEntryLookupResult const existing =
        lockfile_get_entry(lockfile, package_name, package_name_len);
    if (existing.error == VJLockfileEntryLookupError::INVALID_ARGUMENT) {
        pm->last_error = existing.message ? existing.message : "lockfile entry lookup failed";
        return false;
    }
    if (existing.value) {
        return true;
    }

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/%.*s/vj.json", packages_dir,
             (int)package_name_len, package_name);

    VJPackage const* installed_pkg = package_load_manifest(pm->arena, manifest_path).value;
    if (!installed_pkg) {
        return false;
    }

    VJLockEntry entry = {};
    entry.name = string_dup(pm->arena, package_name, package_name_len);
    entry.name_length = package_name_len;
    entry.version = installed_pkg->version;

    char source_url[512];
    char installed_pkg_path[512];
    snprintf(installed_pkg_path, sizeof(installed_pkg_path), "%s/%.*s", packages_dir,
             (int)package_name_len, package_name);
    const auto remote = sources.find(std::string(package_name, package_name_len));
    if (remote == sources.end()) {
        if (!lockfile_format_local_source_path(pm, installed_pkg_path, source_url, sizeof(source_url))) {
            return false;
        }
        entry.resolved_url = string_dup(pm->arena, source_url, strlen(source_url));
        entry.resolved_url_length = entry.resolved_url ? strlen(source_url) : 0;
    } else {
        entry.resolved_url = string_dup(pm->arena, remote->second.c_str(), remote->second.size());
        entry.resolved_url_length = entry.resolved_url ? remote->second.size() : 0;
    }
    entry.integrity = nullptr;
    entry.integrity_length = 0;
    entry.dependencies = lockfile_copy_dependency_names(pm->arena, installed_pkg,
                                                        &entry.dependency_count);
    if (installed_pkg->dependency_count > 0 && !entry.dependencies) {
        return false;
    }

    VJLockfileEntryAddResult const added = lockfile_add_entry(lockfile, &entry, pm->arena);
    if (!added.value) {
        pm->last_error = added.message ? added.message : "lockfile entry could not be allocated";
        return false;
    }

    for (size_t i = 0; i < installed_pkg->dependency_count; i++) {
        const VJDependency* dep = &installed_pkg->dependencies[i];
        if (!lockfile_collect_installed_package(pm, lockfile, packages_dir, dep->name,
                                                dep->name_length, sources)) {
            return false;
        }
    }

    return true;
}

// ============================================================================
// Registry and Package Fetching
// ============================================================================

/**
 * @brief Fetch package metadata from registry
 * 
 * Tries to find package from:
 * 1. Local cache (packages_dir/.cache)
 * 2. Local registry (file:// URLs)
 * 3. No other shipped Stage 9 source lane; non-file remote/private registries
 *    are rejected by the real vjpm CLI before package-manager setup.
 */
enum class VJRegistryMetadataError : int {
    NONE,
    INVALID_ARGUMENT,
    PACKAGE_NOT_FOUND,
    MANIFEST_LOAD_FAILED,
};

struct VJRegistryMetadataResult {
    VJPackage* value;
    VJRegistryMetadataError error;
    const char* message;
};

static VJRegistryMetadataResult registry_metadata_failure(VJRegistryMetadataError error,
                                                           const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJRegistryMetadataResult registry_metadata_success(VJPackage* package) {
    return {.value = package, .error = VJRegistryMetadataError::NONE, .message = nullptr};
}

static VJRegistryMetadataResult registry_fetch_metadata(VJPackageManager* pm, const char* name,
                                                         size_t name_len,
                                                         VJVersionConstraint* constraint) {
    if (!pm || !name || name_len == 0) {
        return registry_metadata_failure(VJRegistryMetadataError::INVALID_ARGUMENT,
                                         "package manager, package name, and name length are required");
    }

    const char* packages_dir = pm->config.packages_dir ? pm->config.packages_dir : "vj_packages";
    char cache_dir[512];
    char pkg_path[512];
    char manifest_path[512];

    // Check if package is already installed
    snprintf(pkg_path, sizeof(pkg_path), "%s/%.*s", packages_dir, (int)name_len, name);
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", pkg_path);

    if (file_exists(manifest_path)) {
        VJPackageLoadResult const loaded = package_load_manifest(pm->arena, manifest_path);
        VJPackage* pkg = loaded.value;
        if (!pkg) {
            return registry_metadata_failure(VJRegistryMetadataError::MANIFEST_LOAD_FAILED,
                                             loaded.message ? loaded.message
                                                            : "package manifest could not be loaded");
        }
        if (pkg && constraint) {
            // Verify version satisfies constraint
            if (version_satisfies(&pkg->version, constraint)) {
                return registry_metadata_success(pkg);
            }
        } else if (pkg) {
            return registry_metadata_success(pkg);
        }
    }

    // Check local cache
    snprintf(cache_dir, sizeof(cache_dir), "%s/.cache/%.*s", packages_dir, (int)name_len, name);
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", cache_dir);

    if (file_exists(manifest_path)) {
        VJPackageLoadResult const loaded = package_load_manifest(pm->arena, manifest_path);
        if (!loaded.value) {
            return registry_metadata_failure(VJRegistryMetadataError::MANIFEST_LOAD_FAILED,
                                             loaded.message ? loaded.message
                                                            : "package manifest could not be loaded");
        }
        if (!constraint || version_satisfies(&loaded.value->version, constraint)) {
            return registry_metadata_success(loaded.value);
        }
    }

    // Check registry directories (for local file-based registry)
    for (size_t i = 0; i < pm->registry_count; i++) {
        if (!pm->registries[i]) {
            continue;
        }
        VJRegistryConfig const* reg = &pm->registries[i]->config;
        if (!reg->url) {
            continue;
        }

        // Handle file:// URLs for local registry
        if (strncmp(reg->url, "file://", 7) == 0) {
            const char* local_path = reg->url + 7;
            snprintf(manifest_path, sizeof(manifest_path), "%s/%.*s/vj.json", local_path,
                     (int)name_len, name);

            if (file_exists(manifest_path)) {
                VJPackageLoadResult const loaded = package_load_manifest(pm->arena, manifest_path);
                if (!loaded.value) {
                    return registry_metadata_failure(
                        VJRegistryMetadataError::MANIFEST_LOAD_FAILED,
                        loaded.message ? loaded.message : "package manifest could not be loaded");
                }
                if (!constraint || version_satisfies(&loaded.value->version, constraint)) {
                    return registry_metadata_success(loaded.value);
                }
            }
        }
    }

    return registry_metadata_failure(VJRegistryMetadataError::PACKAGE_NOT_FOUND,
                                     "package metadata was not found in configured sources");
}

/**
 * @brief Install a package from registry to local packages directory
 */
enum class VJRegistryInstallError : int {
    NONE,
    INVALID_ARGUMENT,
    PACKAGE_NOT_FOUND,
    COPY_FAILED,
};

struct VJRegistryInstallResult {
    bool value;
    VJVersion version;
    VJRegistryInstallError error;
    const char* message;
};

static VJRegistryInstallResult registry_install_failure(VJRegistryInstallError error,
                                                        const char* message) {
    return {.value = false, .version = {}, .error = error, .message = message};
}

static VJRegistryInstallResult registry_install_success(const VJVersion& version) {
    return {.value = true,
            .version = version,
            .error = VJRegistryInstallError::NONE,
            .message = nullptr};
}

enum class PackageInstallSource { Installed, Cache, Registry, Remote };

struct PackageInstallCandidate {
    VJPackage* manifest;
    std::string root;
    PackageInstallSource source;
    bool cache_on_install;
    std::string remote_source;
    std::shared_ptr<void> remote_lifetime;
};

static std::string package_path(std::string_view root, std::string_view name) {
    std::string path(root);
    path += '/';
    path.append(name);
    return path;
}

static std::string installed_package_path(const VJPackageManager* pm, std::string_view name) {
    const char* packages_dir = pm->config.packages_dir ? pm->config.packages_dir : "vj_packages";
    return package_path(packages_dir, name);
}

static std::string cached_package_path(const VJPackageManager* pm, std::string_view name) {
    return package_path(installed_package_path(pm, ".cache"), name);
}

static std::vector<PackageInstallCandidate> package_install_candidates(
    VJPackageManager* pm, std::string_view name, bool allow_cache,
    bool include_installed = true, const VJVersion* remote_version = nullptr) {
    std::vector<PackageInstallCandidate> candidates;
    auto add_candidate = [&](std::string root, PackageInstallSource source,
                             bool cache_on_install = false,
                             std::string remote_source = {},
                             std::shared_ptr<void> lifetime = {}) {
        auto const path = package_path(root, "vj.json");
        if (!file_exists(path.c_str())) {
            return;
        }
        VJPackage* const manifest = package_load_manifest(pm->arena, path.c_str()).value;
        if (!manifest || std::string_view(manifest->name, manifest->name_length) != name) {
            return;
        }
        bool const already_present = std::any_of(candidates.begin(), candidates.end(),
            [&](const PackageInstallCandidate& candidate) {
                return same_package_version(candidate.manifest->version, manifest->version);
            });
        if (!already_present) {
            candidates.push_back({manifest, std::move(root), source, cache_on_install,
                                  std::move(remote_source), std::move(lifetime)});
        }
    };
    bool https_source = false;
    for (size_t i = 0; i < pm->registry_count; ++i) {
        const auto* registry = pm->registries[i];
        https_source = https_source || (registry && registry->config.url &&
                                        strncmp(registry->config.url, "https://", 8) == 0);
    }
    if (https_source && !remote_version) {
        pm->last_error = "HTTPS registry dependencies require an exact version or an existing lock entry";
    }
    if (include_installed && !https_source) {
        add_candidate(installed_package_path(pm, name), PackageInstallSource::Installed);
    }
    if (allow_cache && !https_source) {
        add_candidate(cached_package_path(pm, name), PackageInstallSource::Cache);
    }
    for (size_t i = 0; i < pm->registry_count; ++i) {
        VJPackageRegistry const* registry = pm->registries[i];
        if (registry && registry->config.url && strncmp(registry->config.url, "file://", 7) == 0) {
            add_candidate(package_path(registry->config.url + 7, name), PackageInstallSource::Registry,
                          registry->config.use_cache);
        } else if (registry && registry->config.url && remote_version &&
                   strncmp(registry->config.url, "https://", 8) == 0) {
            VjRegistryPackage fetched;
            std::string error;
            if (vj_registry_fetch_exact(registry->config.url,
                    registry->config.artifact_origin ? registry->config.artifact_origin : "",
                    name, *remote_version, fetched, error)) {
                add_candidate(fetched.directory.string(), PackageInstallSource::Remote, false,
                              std::move(fetched.artifact_url), std::move(fetched.lifetime));
            } else {
                pm->last_error = string_dup(pm->arena, error.c_str(), error.size());
            }
        }
    }
    return candidates;
}

static bool install_package_candidate(VJPackageManager* pm, std::string_view name,
                                      const PackageInstallCandidate& candidate) {
    if (candidate.source == PackageInstallSource::Installed) {
        return true;
    }
    auto const destination = installed_package_path(pm, name);
    if (candidate.source == PackageInstallSource::Remote) {
        namespace fs = std::filesystem;
        std::error_code error;
        const auto staged = destination + ".vjpm-stage";
        const auto previous = destination + ".vjpm-previous";
        fs::remove_all(staged, error);
        if (error) return false;
        if (fs::exists(previous, error)) {
            if (fs::exists(destination, error)) {
                fs::remove_all(previous, error);
            } else {
                fs::rename(previous, destination, error);
            }
        }
        if (error || !copy_directory_recursive(candidate.root.c_str(), staged.c_str())) return false;
        const bool had_previous = fs::exists(destination, error);
        if (error) return false;
        if (had_previous) {
            fs::rename(destination, previous, error);
            if (error) return false;
        }
        fs::rename(staged, destination, error);
        if (error) {
            if (had_previous) {
                std::error_code rollback;
                fs::rename(previous, destination, rollback);
            }
            return false;
        }
        if (had_previous) fs::remove_all(previous, error);
        auto const manifest_path = package_path(destination, "vj.json");
        candidate.manifest->path = string_dup(pm->arena, manifest_path.c_str(), manifest_path.size());
        candidate.manifest->path_length = manifest_path.size();
        return true;
    }
    if (directory_exists(destination.c_str()) && !remove_directory_recursive(destination.c_str())) {
        return false;
    }
    if (!copy_directory_recursive(candidate.root.c_str(), destination.c_str())) {
        return false;
    }
    if (candidate.cache_on_install) {
        auto const cache = cached_package_path(pm, name);
        copy_directory_recursive(destination.c_str(), cache.c_str());
    }
    auto const manifest_path = package_path(destination, "vj.json");
    candidate.manifest->path = string_dup(pm->arena, manifest_path.c_str(), manifest_path.size());
    candidate.manifest->path_length = manifest_path.size();
    return true;
}

static VJRegistryInstallResult registry_install_package(VJPackageManager* pm, const char* name,
                                                        size_t name_len,
                                                        VJVersionConstraint* constraint,
                                                        bool allow_cache) {
    if (!pm || !name) {
        return registry_install_failure(VJRegistryInstallError::INVALID_ARGUMENT,
                                        "package manager and package name are required");
    }
    std::string_view const identity(name, name_len);
    for (auto const& candidate : package_install_candidates(pm, identity, allow_cache, false)) {
        if (constraint && !version_satisfies(&candidate.manifest->version, constraint)) {
            continue;
        }
        if (!install_package_candidate(pm, identity, candidate)) {
            pm->last_error = "Failed to copy package to vj_packages";
            return registry_install_failure(VJRegistryInstallError::COPY_FAILED, pm->last_error);
        }
        return registry_install_success(candidate.manifest->version);
    }
    pm->last_error = "Package not found in configured registries";
    return registry_install_failure(VJRegistryInstallError::PACKAGE_NOT_FOUND, pm->last_error);
}

static bool registry_has_update_candidate(VJPackageManager* pm, const VJDependency& dependency) {
    std::string_view const name(dependency.name, dependency.name_length);
    for (auto const& candidate : package_install_candidates(pm, name, false, false)) {
        if (!dependency.constraint ||
            version_satisfies(&candidate.manifest->version, dependency.constraint)) {
            return true;
        }
    }
    return false;
}

static VJRegistryPublishResult registry_publish_failure(VJRegistryPublishError error,
                                                        const char* message) {
    return {.value = false, .error = error, .message = message};
}

static VJRegistryPublishResult registry_publish_success() {
    return {.value = true, .error = VJRegistryPublishError::NONE, .message = nullptr};
}

VJRegistryPublishResult registry_publish_package(VJPackageRegistry* registry,
                                                 const VJPackage* package,
                                                 const char* package_root_path) {
    if (!registry || !package || !package->name || package->name_length == 0 || !package_root_path) {
        return registry_publish_failure(VJRegistryPublishError::INVALID_ARGUMENT,
                                        "registry, package, and package root are required");
    }

    const char* registry_url = registry->config.url;
    if (!registry_url || strncmp(registry_url, "file://", 7) != 0) {
        return registry_publish_failure(VJRegistryPublishError::UNSUPPORTED_REGISTRY,
                                        "only file-backed registries are supported");
    }

    const char* registry_root = registry_url + 7;
    if (!mkdir_recursive(registry_root)) {
        return registry_publish_failure(VJRegistryPublishError::REGISTRY_DIRECTORY_FAILED,
                                        "registry directory could not be created");
    }

    char package_dir[512];
    snprintf(package_dir, sizeof(package_dir), "%s/%.*s", registry_root, (int)package->name_length,
             package->name);
    if (directory_exists(package_dir) && !remove_directory_recursive(package_dir)) {
        return registry_publish_failure(VJRegistryPublishError::EXISTING_PACKAGE_REMOVE_FAILED,
                                        "existing published package could not be removed");
    }
    if (!mkdir_recursive(package_dir)) {
        return registry_publish_failure(VJRegistryPublishError::PACKAGE_DIRECTORY_FAILED,
                                        "published package directory could not be created");
    }

    if (!copy_package_source_tree(package_root_path, package_dir)) {
        return registry_publish_failure(VJRegistryPublishError::SOURCE_COPY_FAILED,
                                        "package source tree could not be copied");
    }

    // Write manifests after copying so a source checkout's optional package.json
    // cannot overwrite the package metadata selected for this publication.
    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", package_dir);
    VJPackageSaveResult const vj_manifest = package_save_manifest(package, manifest_path);
    if (vj_manifest.error != VJPackageSaveError::NONE) {
        return registry_publish_failure(VJRegistryPublishError::MANIFEST_SAVE_FAILED,
                                        vj_manifest.message ? vj_manifest.message
                                                            : "published manifest could not be saved");
    }
    char npm_manifest_path[512];
    snprintf(npm_manifest_path, sizeof(npm_manifest_path), "%s/package.json", package_dir);
    VJPackageSaveResult const npm_manifest = package_save_manifest(package, npm_manifest_path);
    if (npm_manifest.error != VJPackageSaveError::NONE) {
        return registry_publish_failure(VJRegistryPublishError::MANIFEST_SAVE_FAILED,
                                        npm_manifest.message ? npm_manifest.message
                                                              : "published npm manifest could not be saved");
    }

    if (package->main && package->main_length > 0) {
        char published_main_path[512];
        snprintf(published_main_path, sizeof(published_main_path), "%s/%.*s", package_dir,
                 (int)package->main_length, package->main);
        if (!file_exists(published_main_path)) {
            return registry_publish_failure(VJRegistryPublishError::MAIN_FILE_MISSING,
                                            "published package main file is missing");
        }
    }

    return registry_publish_success();
}

static constexpr size_t no_requesting_package = SIZE_MAX;

struct DependencyRequirement {
    VJDependency* dependency;
    size_t requested_by;

    std::string_view name() const { return {dependency->name, dependency->name_length}; }
};

struct DependencyCandidates {
    VJLockEntry const* locked = nullptr;
    std::vector<PackageInstallCandidate> available;
    bool has_locked_version = false;
    const char* remote_error = nullptr;
};

struct DependencyInstallGraph {
    std::vector<DependencyRequirement> requirements;
    std::unordered_map<std::string_view, DependencyCandidates> candidates;
    std::unordered_map<std::string_view, const PackageInstallCandidate*> selected;
    std::vector<std::string_view> install_order;
};

static bool dependency_graph_error(VJPackageManager* pm, const char* reason,
                                   const std::vector<std::string_view>& path) {
    std::string message(reason);
    message += ": ";
    for (size_t i = 0; i < path.size(); ++i) {
        if (i != 0) {
            message += " -> ";
        }
        message.append(path[i]);
    }
    pm->last_error = string_dup(pm->arena, message.c_str(), message.size());
    return false;
}

static bool dependency_requirement_error(VJPackageManager* pm, const DependencyInstallGraph& graph,
                                         size_t next, const char* reason) {
    std::vector<std::string_view> path;
    for (size_t index = next; index != no_requesting_package;
         index = graph.requirements[index].requested_by) {
        path.push_back(graph.requirements[index].name());
    }
    std::reverse(path.begin(), path.end());
    return dependency_graph_error(pm, reason, path);
}

enum class DependencyVisit { Unvisited, Active, Ordered };

static bool order_install_dependencies(
    VJPackageManager* pm, DependencyInstallGraph& graph, std::string_view name,
    std::vector<std::string_view>& active,
    std::unordered_map<std::string_view, DependencyVisit>& visits) {
    auto const [node, added] = visits.try_emplace(name, DependencyVisit::Active);
    auto& visit = node->second;
    if (!added) {
        if (visit == DependencyVisit::Ordered) {
            return true;
        }
        active.push_back(name);
        return dependency_graph_error(pm, "Dependency cycle", active);
    }
    active.push_back(name);
    VJPackage const& package = *graph.selected.at(name)->manifest;
    for (size_t i = 0; i < package.dependency_count; ++i) {
        VJDependency const& dependency = package.dependencies[i];
        if (!order_install_dependencies(pm, graph, {dependency.name, dependency.name_length},
                                        active, visits)) {
            return false;
        }
    }
    active.pop_back();
    visit = DependencyVisit::Ordered;
    graph.install_order.push_back(name);
    return true;
}

static bool locked_edges_match(const VJLockEntry& locked, const VJPackage& package) {
    if (locked.dependency_count != package.dependency_count) {
        return false;
    }
    if (package.dependency_count == 0) {
        return true;
    }
    std::vector<std::string_view> actual;
    std::vector<std::string_view> expected;
    actual.reserve(package.dependency_count);
    expected.reserve(locked.dependency_count);
    for (size_t i = 0; i < package.dependency_count; ++i) {
        VJDependency const& dependency = package.dependencies[i];
        actual.emplace_back(dependency.name, dependency.name_length);
        expected.emplace_back(locked.dependencies[i]);
    }
    std::sort(actual.begin(), actual.end());
    std::sort(expected.begin(), expected.end());
    return actual == expected;
}

static void sort_requirements(std::vector<DependencyRequirement>& requirements, size_t first) {
    std::stable_sort(requirements.begin() + static_cast<std::ptrdiff_t>(first), requirements.end(),
        [](const DependencyRequirement& a, const DependencyRequirement& b) {
            return a.name() < b.name();
        });
}

static constexpr char missing_dependency_candidate[] =
    "Package not found in staged local packages or configured registries";
static constexpr char missing_locked_candidate[] = "Locked dependency version is unavailable";

static const DependencyCandidates& dependency_candidates(VJPackageManager* pm,
                                                        DependencyInstallGraph& graph,
                                                        std::string_view name,
                                                        const VJVersionConstraint* constraint) {
    auto const [entry, added] = graph.candidates.try_emplace(name);
    auto& candidates = entry->second;
    if (added) {
        candidates.locked = pm->lockfile
                                ? lockfile_get_entry(pm->lockfile, name.data(), name.size()).value
                                : nullptr;
        const VJVersion* remote_version = nullptr;
        if (pm->config.frozen_lockfile && candidates.locked) {
            remote_version = &candidates.locked->version;
        } else if (constraint && constraint->op == VJVersionOp::VERSION_OP_EQ &&
                   !constraint->next) {
            remote_version = &constraint->version;
        }
        pm->last_error = nullptr;
        candidates.available = package_install_candidates(pm, name, true, true, remote_version);
        candidates.remote_error = pm->last_error;
        if (candidates.locked) {
            auto const unlocked = std::stable_partition(candidates.available.begin(), candidates.available.end(),
                [&](const PackageInstallCandidate& candidate) {
                    return same_package_version(candidate.manifest->version,
                                                candidates.locked->version);
                });
            candidates.has_locked_version = unlocked != candidates.available.begin();
        }
    }
    return candidates;
}

static bool locked_version_unavailable(const DependencyCandidates& candidates,
                                       const VJVersionConstraint* constraint) {
    return candidates.locked && !candidates.has_locked_version &&
           (!constraint || version_satisfies(&candidates.locked->version, constraint));
}

static bool validate_direct_candidates(VJPackageManager* pm, DependencyInstallGraph& graph) {
    for (size_t i = 0; i < graph.requirements.size(); ++i) {
        auto const& requirement = graph.requirements[i];
        auto const* constraint = requirement.dependency->constraint;
        auto const& candidates = dependency_candidates(pm, graph, requirement.name(), constraint);
        if (std::none_of(candidates.available.begin(), candidates.available.end(), [&](const auto& candidate) {
                return !constraint || version_satisfies(&candidate.manifest->version, constraint);
            })) {
            return dependency_requirement_error(pm, graph, i,
                candidates.remote_error ? candidates.remote_error :
                locked_version_unavailable(candidates, constraint) ? missing_locked_candidate
                                                                   : missing_dependency_candidate);
        }
    }
    return true;
}

static bool validate_missing_locked_versions(VJPackageManager* pm,
                                             const DependencyInstallGraph& graph) {
    std::unordered_set<std::string_view> superseded;
    for (auto const& requirement : graph.requirements) {
        auto const name = requirement.name();
        auto const& candidates = graph.candidates.at(name);
        auto const* constraint = requirement.dependency->constraint;
        if (candidates.locked && !candidates.has_locked_version && constraint &&
            !version_satisfies(&candidates.locked->version, constraint)) {
            superseded.insert(name);
        }
    }
    for (size_t i = 0; i < graph.requirements.size(); ++i) {
        auto const& requirement = graph.requirements[i];
        auto const name = requirement.name();
        if (locked_version_unavailable(graph.candidates.at(name), requirement.dependency->constraint) &&
            !superseded.contains(name)) {
            return dependency_requirement_error(pm, graph, i, missing_locked_candidate);
        }
    }
    return true;
}

static bool resolve_install_dependencies(VJPackageManager* pm, DependencyInstallGraph& graph,
                                         size_t next = 0) {
    for (; next < graph.requirements.size(); ++next) {
        auto const requirement = graph.requirements[next];
        auto const name = requirement.name();
        auto const* constraint = requirement.dependency->constraint;
        if (auto const chosen = graph.selected.find(name); chosen != graph.selected.end()) {
            if (constraint && !version_satisfies(&chosen->second->manifest->version, constraint)) {
                return dependency_requirement_error(pm, graph, next, "Dependency version conflict");
            }
            continue;
        }

        auto const& candidates = dependency_candidates(pm, graph, name, constraint);
        auto const* locked = candidates.locked;
        if (pm->config.frozen_lockfile &&
            (!locked || (constraint && !version_satisfies(&locked->version, constraint)))) {
            return dependency_requirement_error(pm, graph, next,
                                                "Frozen install requires a compatible lock entry");
        }
        bool const missing_locked = locked_version_unavailable(candidates, constraint);
        if (pm->config.frozen_lockfile && missing_locked) {
            return dependency_requirement_error(pm, graph, next,
                                                candidates.remote_error ? candidates.remote_error
                                                                        : missing_locked_candidate);
        }
        bool tried_candidate = false;
        size_t const requirement_count = graph.requirements.size();
        for (auto const& candidate : candidates.available) {
            VJPackage& package = *candidate.manifest;
            if (constraint && !version_satisfies(&package.version, constraint)) {
                continue;
            }
            if (pm->config.frozen_lockfile) {
                if (!same_package_version(package.version, locked->version)) {
                    continue;
                }
                const auto locked_source = std::string_view(locked->resolved_url ? locked->resolved_url : "",
                                                             locked->resolved_url_length);
                if (candidate.source == PackageInstallSource::Remote &&
                    candidate.remote_source != locked_source) {
                    return dependency_requirement_error(pm, graph, next,
                                                        "Frozen install differs from locked registry source");
                }
                if (candidate.source != PackageInstallSource::Remote &&
                    locked_source.starts_with("https://")) {
                    continue;
                }
                if (!locked_edges_match(*locked, package)) {
                    return dependency_requirement_error(pm, graph, next,
                                                        "Frozen install differs from locked dependencies");
                }
            }
            tried_candidate = true;
            graph.selected.emplace(name, &candidate);
            for (size_t i = 0; i < package.dependency_count; ++i) {
                graph.requirements.push_back({&package.dependencies[i], next});
            }
            sort_requirements(graph.requirements, requirement_count);
            if (resolve_install_dependencies(pm, graph, next + 1)) {
                return true;
            }
            graph.requirements.resize(requirement_count);
            graph.selected.erase(name);
        }
        return tried_candidate ? false : dependency_requirement_error(pm, graph, next,
            candidates.remote_error ? candidates.remote_error :
            missing_locked ? missing_locked_candidate : missing_dependency_candidate);
    }

    if (!pm->config.frozen_lockfile && !validate_missing_locked_versions(pm, graph)) {
        return false;
    }
    graph.install_order.clear();
    std::vector<std::string_view> active;
    std::unordered_map<std::string_view, DependencyVisit> visits;
    for (auto const& requirement : graph.requirements) {
        if (requirement.requested_by == no_requesting_package &&
            !order_install_dependencies(pm, graph, requirement.name(), active, visits)) {
            return false;
        }
    }
    return true;
}

static bool set_frozen_lockfile_error(VJPackageManager* pm, const char* dependency_kind,
                                      const VJDependency* dep, const char* detail) {
    if (!pm || !dependency_kind || !dep || !detail) {
        return false;
    }

    char buffer[512];
    snprintf(buffer, sizeof(buffer),
             "Frozen install requires vj.lock to match %s %.*s: %s", dependency_kind,
             (int)dep->name_length, dep->name, detail);
    pm->last_error = string_dup(pm->arena, buffer, strlen(buffer));
    return false;
}

static bool validate_frozen_dependency_against_lockfile(VJPackageManager* pm,
                                                        const VJDependency* dep,
                                                        const char* dependency_kind) {
    if (!pm || !dep || !dependency_kind) {
        return false;
    }

    VJLockfileEntryLookupResult const lookup =
        pm->lockfile ? lockfile_get_entry(pm->lockfile, dep->name, dep->name_length)
                     : lockfile_entry_lookup_failure(VJLockfileEntryLookupError::INVALID_ARGUMENT,
                                                     "lockfile is required");
    if (!lookup.value) {
        const char* detail = lookup.error == VJLockfileEntryLookupError::INVALID_ARGUMENT
                                 ? lookup.message
                                 : "missing direct lock entry";
        return set_frozen_lockfile_error(pm, dependency_kind, dep, detail);
    }
    VJLockEntry const* locked_entry = lookup.value;

    if (dep->constraint && !version_satisfies(&locked_entry->version, dep->constraint)) {
        return set_frozen_lockfile_error(pm, dependency_kind, dep,
                                         "locked version no longer satisfies vj.json");
    }

    return true;
}

static bool validate_frozen_manifest_against_lockfile(VJPackageManager* pm) {
    if (!pm || !pm->lockfile || !pm->project) {
        return false;
    }

    for (size_t i = 0; i < pm->project->dependency_count; i++) {
        if (!validate_frozen_dependency_against_lockfile(pm, &pm->project->dependencies[i],
                                                         "dependency")) {
            return false;
        }
    }

    if (!pm->config.production) {
        for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
            if (!validate_frozen_dependency_against_lockfile(pm,
                                                             &pm->project->dev_dependencies[i],
                                                             "devDependency")) {
                return false;
            }
        }
    }

    return true;
}

static bool pm_configure_registries(VJPackageManager* pm, const VJPackageManagerConfig* config) {
    if (!pm) {
        return false;
    }

    pm->registries = nullptr;
    pm->registry_count = 0;

    if (!config || !config->registries || config->registry_count == 0) {
        return true;
    }

    auto** registries = static_cast<VJPackageRegistry**>(
        arena_alloc(pm->arena, sizeof(VJPackageRegistry*) * config->registry_count));
    if (!registries) {
        pm->last_error = "Failed to allocate registry list";
        return false;
    }

    memset(reinterpret_cast<void*>(registries), 0,
           sizeof(VJPackageRegistry*) * config->registry_count);

    for (size_t i = 0; i < config->registry_count; i++) {
        VJPackageRegistry* registry =
            static_cast<VJPackageRegistry*>(arena_alloc(pm->arena, sizeof(VJPackageRegistry)));
        if (!registry) {
            pm->last_error = "Failed to allocate registry";
            return false;
        }

        memset(registry, 0, sizeof(VJPackageRegistry));
        registry->config = config->registries[i];
        registry->arena = pm->arena;
        registries[i] = registry;
    }

    pm->registries = registries;
    pm->registry_count = config->registry_count;
    return true;
}

// ============================================================================
// Package Manager
// ============================================================================

static VJPackageManagerCreateResult package_manager_create_failure(
    VJPackageManagerCreateError error, const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJPackageManagerCreateResult package_manager_create_success(VJPackageManager* manager) {
    return {.value = manager,
            .error = VJPackageManagerCreateError::NONE,
            .message = nullptr};
}

VJPackageManagerCreateResult pm_create(Arena* arena, const VJPackageManagerConfig* config) {
    if (!arena) {
        return package_manager_create_failure(VJPackageManagerCreateError::INVALID_ARGUMENT,
                                              "arena is required");
    }

    VJPackageManager* pm =
        static_cast<VJPackageManager*>(arena_alloc(arena, sizeof(VJPackageManager)));
    if (!pm) {
        return package_manager_create_failure(VJPackageManagerCreateError::ALLOCATION_FAILED,
                                              "package manager allocation failed");
    }

    memset(pm, 0, sizeof(VJPackageManager));
    pm->arena = arena;

    if (config) {
        pm->config = *config;
    } else {
        // Default config
        pm->config.packages_dir = "vj_packages";
        pm->config.production = false;
        pm->config.frozen_lockfile = false;
    }

    if (!pm_configure_registries(pm, config)) {
        return package_manager_create_failure(VJPackageManagerCreateError::REGISTRY_CONFIGURATION_FAILED,
                                              pm->last_error ? pm->last_error
                                                             : "registry configuration failed");
    }

    pm->installed = hashtable_create(64);
    if (!pm->installed) {
        return package_manager_create_failure(
            VJPackageManagerCreateError::INSTALLED_CACHE_ALLOCATION_FAILED,
            "installed package cache allocation failed");
    }

    return package_manager_create_success(pm);
}

void pm_free(VJPackageManager* pm) {
    if (!pm) {
        return;
    }

    if (pm->installed) {
        hashtable_destroy(pm->installed);
    }
}

static VJPackageInitResult package_init_failure(VJPackageInitError error, const char* message) {
    return {.value = nullptr, .error = error, .message = message};
}

static VJPackageInitResult package_init_success(VJPackage* package) {
    return {.value = package, .error = VJPackageInitError::NONE, .message = nullptr};
}

VJPackageInitResult pm_init(VJPackageManager* pm, bool interactive) {
    if (!pm) {
        return package_init_failure(VJPackageInitError::INVALID_ARGUMENT,
                                    "package manager is required");
    }

    char name[256] = "my-project";
    char description[512] = "";
    char author[256] = "";
    char license[64] = "MIT";

    if (interactive) {
        printf("Package name: ");
        if (fgets(name, sizeof(name), stdin)) {
            name[strcspn(name, "\n")] = 0;
        }

        printf("Description: ");
        if (fgets(description, sizeof(description), stdin)) {
            description[strcspn(description, "\n")] = 0;
        }

        printf("Author: ");
        if (fgets(author, sizeof(author), stdin)) {
            author[strcspn(author, "\n")] = 0;
        }

        printf("License (MIT): ");
        char license_input[64];
        if (fgets(license_input, sizeof(license_input), stdin)) {
            license_input[strcspn(license_input, "\n")] = 0;
            if (strlen(license_input) > 0) {
                snprintf(license, sizeof(license), "%s", license_input);
            }
        }
    }

    VJPackageCreateResult const created = package_create(pm->arena, name, strlen(name));
    if (created.error != VJPackageCreateError::NONE) {
        pm->last_error = created.message ? created.message : "package could not be allocated";
        return package_init_failure(VJPackageInitError::ALLOCATION_FAILED, pm->last_error);
    }
    VJPackage* package = created.value;

    package->description = string_dup(pm->arena, description, strlen(description));
    package->description_length = strlen(description);
    package->author = string_dup(pm->arena, author, strlen(author));
    package->author_length = strlen(author);
    package->license = string_dup(pm->arena, license, strlen(license));
    package->license_length = strlen(license);
    package->main = "src/main.vj";
    package->main_length = 11;

    // Save manifest
    const char* manifest_path = pm->config.project_root ? pm->config.project_root : ".";
    char path[512];
    snprintf(path, sizeof(path), "%s/vj.json", manifest_path);

    VJPackageSaveResult const saved = package_save_manifest(package, path);
    if (saved.error != VJPackageSaveError::NONE) {
        pm->last_error = saved.message ? saved.message : "manifest could not be saved";
        return package_init_failure(VJPackageInitError::SAVE_FAILED, pm->last_error);
    }

    pm->project = package;

    printf("Created vj.json\n");

    return package_init_success(package);
}

static VJPackageInstallResult package_install_failure(VJPackageInstallError error,
                                                      const char* message) {
    return {.value = false, .error = error, .message = message};
}

static VJPackageInstallResult package_install_success() {
    return {.value = true, .error = VJPackageInstallError::NONE, .message = nullptr};
}

struct WorkspaceMember {
    std::string root;
    std::string path;
    std::shared_ptr<const VjPackageManifest> manifest;
    VJVersion version;
    std::vector<size_t> dependencies;
};

struct WorkspaceGraph {
    std::vector<WorkspaceMember> members;
    std::map<std::string_view, size_t> names;
};

static std::string load_workspace_graph(VjPackageResolutionSession& session,
                                        const std::string& root,
                                        const VjPackageManifest& workspace, WorkspaceGraph& graph) {
    std::unordered_map<std::string, size_t> member_roots;
    graph.members.reserve(workspace.workspace_members.size());

    auto add_member = [&](const std::string& location) -> std::string {
        auto const spelling = std::filesystem::path(root) / location;
        std::string member_root;
        if (!session.admit_root(spelling.string().c_str(), member_root)) {
            return "Cannot resolve workspace member: " + location;
        }
        auto const relative = std::filesystem::path(member_root).lexically_relative(root);
        if (relative.empty() || *relative.begin() == "..") {
            return "Workspace member is outside the root: " + location;
        }
        auto manifest = session.admit_manifest(member_root);
        if (!manifest || manifest->name.empty() || (manifest->workspace && member_root != root)) {
            return "Invalid workspace member manifest: " + location;
        }
        auto const& version_text = manifest->version;
        auto const parsed = version_parse(version_text.data(), version_text.size());
        if (parsed.error != VJVersionParseError::NONE) {
            return "Invalid workspace member version: " + manifest->name;
        }
        size_t const index = graph.members.size();
        if (!member_roots.emplace(member_root, index).second) {
            return "Duplicate workspace member path: " + location;
        }
        if (!graph.names.emplace(manifest->name, index).second) {
            return "Duplicate workspace package name: " + manifest->name;
        }
        graph.members.push_back({std::move(member_root), relative.generic_string(),
                                 std::move(manifest), parsed.value, {}});
        return {};
    };
    for (auto const& location : workspace.workspace_members) {
        auto const error = add_member(location);
        if (!error.empty()) {
            return error;
        }
    }
    if (!workspace.name.empty() && !member_roots.contains(root)) {
        auto const error = add_member(".");
        if (!error.empty()) {
            return error;
        }
    }

    for (auto& member : graph.members) {
        for (auto const& [name, path] : member.manifest->dependencies) {
            auto const edge = member.manifest->name + " -> " + name;
            if (member.manifest->installed_versions.contains(name)) {
                return "Workspace dependency requires a local path: " + edge;
            }
            auto const spelling = std::filesystem::path(member.root) / path;
            std::string target_root;
            if (!session.admit_root(spelling.string().c_str(), target_root)) {
                return "Cannot resolve workspace dependency: " + edge + " (" + path + ")";
            }
            auto const target = member_roots.find(target_root);
            if (target == member_roots.end()) {
                return "Workspace dependency is not a declared member: " + edge;
            }
            if (graph.members[target->second].manifest->name != name) {
                return "Workspace dependency name does not match target: " + edge;
            }
            member.dependencies.push_back(target->second);
        }
    }
    return {};
}

static bool visit_workspace_member(VJPackageManager* pm, const WorkspaceGraph& graph, size_t index,
                                    std::vector<DependencyVisit>& visits,
                                    std::vector<std::string_view>& active) {
    if (visits[index] == DependencyVisit::Ordered) {
        return true;
    }
    auto const& member = graph.members[index];
    active.push_back(member.manifest->name);
    if (visits[index] == DependencyVisit::Active) {
        return dependency_graph_error(pm, "Dependency cycle", active);
    }
    visits[index] = DependencyVisit::Active;
    for (size_t const dependency : member.dependencies) {
        if (!visit_workspace_member(pm, graph, dependency, visits, active)) {
            return false;
        }
    }
    visits[index] = DependencyVisit::Ordered;
    active.pop_back();
    return true;
}

static bool workspace_lock_matches(const VJLockEntry& entry, const WorkspaceMember& member,
                                    const WorkspaceGraph& graph) {
    if (!same_package_version(entry.version, member.version) ||
        !entry.resolved_url ||
        std::string_view(entry.resolved_url, entry.resolved_url_length) != member.path ||
        entry.dependency_count != member.dependencies.size()) {
        return false;
    }
    std::vector<std::string_view> locked_names;
    locked_names.reserve(entry.dependency_count);
    for (size_t i = 0; i < entry.dependency_count; ++i) {
        locked_names.emplace_back(entry.dependencies[i]);
    }
    std::sort(locked_names.begin(), locked_names.end());
    return std::equal(locked_names.begin(), locked_names.end(), member.dependencies.begin(),
                      [&](std::string_view name, size_t index) {
                          return name == graph.members[index].manifest->name;
                      });
}

static bool build_workspace_lock(VJLockFile& lockfile, const WorkspaceGraph& graph) {
    auto* arena = lockfile.arena;
    if (!graph.members.empty()) {
        lockfile.entries =
            static_cast<VJLockEntry*>(arena_alloc(arena, graph.members.size() * sizeof(VJLockEntry)));
        if (!lockfile.entries) {
            return false;
        }
    }
    for (auto const& [name, index] : graph.names) {
        auto const& member = graph.members[index];
        auto const& version = member.manifest->version;
        VJLockEntry entry{};
        entry.name = string_dup(arena, name.data(), name.size());
        entry.name_length = name.size();
        entry.resolved_url = string_dup(arena, member.path.data(), member.path.size());
        entry.resolved_url_length = member.path.size();
        auto const* version_text = string_dup(arena, version.data(), version.size());
        if (!entry.name || !entry.resolved_url || !version_text) {
            return false;
        }
        entry.version = version_parse(version_text, version.size()).value;
        entry.dependency_count = member.dependencies.size();
        if (entry.dependency_count != 0) {
            entry.dependencies = static_cast<const char**>(
                arena_alloc(arena, entry.dependency_count * sizeof(const char*)));
            if (!entry.dependencies) {
                return false;
            }
        }
        for (size_t i = 0; i < entry.dependency_count; ++i) {
            auto const& dependency = graph.members[member.dependencies[i]].manifest->name;
            entry.dependencies[i] = string_dup(arena, dependency.data(), dependency.size());
            if (!entry.dependencies[i]) {
                return false;
            }
        }
        lockfile.entries[lockfile.entry_count++] = entry;
    }
    return true;
}

static VJPackageInstallResult install_workspace(VJPackageManager* pm,
                                                 VjPackageResolutionSession& session,
                                                 const std::string& root,
                                                 const VjPackageManifest& workspace) {
    auto fail = [&](VJPackageInstallError code, std::string_view message) {
        pm->last_error = string_dup(pm->arena, message.data(), message.size());
        return package_install_failure(code, pm->last_error);
    };
    WorkspaceGraph graph;
    auto const error = load_workspace_graph(session, root, workspace, graph);
    if (!error.empty()) {
        return fail(VJPackageInstallError::MANIFEST_LOAD_FAILED, error);
    }
    std::vector<DependencyVisit> visits(graph.members.size(), DependencyVisit::Unvisited);
    std::vector<std::string_view> active;
    for (auto const& [name, index] : graph.names) {
        if (!visit_workspace_member(pm, graph, index, visits, active)) {
            return package_install_failure(VJPackageInstallError::DEPENDENCY_INSTALL_FAILED,
                                           pm->last_error);
        }
    }

    auto const lock_path = (std::filesystem::path(root) / "vj.lock").string();
    if (pm->config.frozen_lockfile) {
        auto const loaded = lockfile_load(pm->arena, lock_path.c_str());
        if (!loaded.value) {
            if (loaded.error == VJLockfileLoadError::NOT_FOUND) {
                return fail(VJPackageInstallError::FROZEN_LOCKFILE_MISSING,
                            "Frozen install requires an existing vj.lock");
            }
            return fail(VJPackageInstallError::LOCKFILE_LOAD_FAILED, loaded.message);
        }
        auto const& lockfile = *loaded.value;
        if (!lockfile.lockfile_version || strcmp(lockfile.lockfile_version, "1") != 0 ||
            lockfile.entry_count != graph.members.size()) {
            return fail(VJPackageInstallError::FROZEN_MANIFEST_MISMATCH,
                        "Frozen install requires vj.lock to match the workspace member list");
        }
        std::vector<bool> locked(graph.members.size());
        for (size_t i = 0; i < lockfile.entry_count; ++i) {
            auto const& entry = lockfile.entries[i];
            std::string_view const name(entry.name, entry.name_length);
            auto const member = graph.names.find(name);
            if (member == graph.names.end() || locked[member->second] ||
                !workspace_lock_matches(entry, graph.members[member->second], graph)) {
                return fail(VJPackageInstallError::FROZEN_MANIFEST_MISMATCH,
                            "Frozen install differs from locked workspace package: " +
                            std::string(name));
            }
            locked[member->second] = true;
        }
        pm->lockfile = loaded.value;
    } else {
        auto const created = lockfile_create(pm->arena);
        if (!created.value) {
            return fail(VJPackageInstallError::LOCKFILE_CREATE_FAILED, created.message);
        }
        if (!build_workspace_lock(*created.value, graph)) {
            return fail(VJPackageInstallError::LOCKFILE_GRAPH_FAILED,
                        "Workspace lock entries could not be allocated");
        }
        auto const saved = lockfile_save(created.value, lock_path.c_str());
        if (saved.error != VJLockfileSaveError::NONE) {
            return fail(VJPackageInstallError::LOCKFILE_SAVE_FAILED, saved.message);
        }
        pm->lockfile = created.value;
    }
    printf("Resolved %zu workspace packages.\n", graph.members.size());
    return package_install_success();
}

VJPackageInstallResult pm_install(VJPackageManager* pm) { // NOLINT(readability-function-size): install transaction is intentionally linear.
    if (!pm) {
        return package_install_failure(VJPackageInstallError::INVALID_ARGUMENT,
                                       "package manager is required");
    }
    pm->last_error = nullptr;

    // Load manifest if not loaded
    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            VjPackageResolutionSession session;
            std::string workspace_root;
            if (session.admit_root(root, workspace_root)) {
                auto const workspace = session.admit_manifest(workspace_root);
                if (workspace && workspace->workspace) {
                    return install_workspace(pm, session, workspace_root, *workspace);
                }
            }
            pm->last_error = manifest.message ? manifest.message
                                               : "Failed to load vj.json";
            return package_install_failure(VJPackageInstallError::MANIFEST_LOAD_FAILED,
                                           pm->last_error);
        }
    }

    const char* root = pm->config.project_root ? pm->config.project_root : ".";
    char lock_path[512];
    snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", root);

    pm->lockfile = nullptr;
    if (file_exists(lock_path)) {
        VJLockfileLoadResult const loaded = lockfile_load(pm->arena, lock_path);
        pm->lockfile = loaded.value;
        if (!pm->lockfile) {
            pm->last_error = loaded.message ? loaded.message : "Failed to load vj.lock";
            return package_install_failure(VJPackageInstallError::LOCKFILE_LOAD_FAILED,
                                           pm->last_error);
        }
    } else if (pm->config.frozen_lockfile) {
        pm->last_error = "Frozen install requires an existing vj.lock";
        return package_install_failure(VJPackageInstallError::FROZEN_LOCKFILE_MISSING,
                                       pm->last_error);
    }

    if (pm->config.frozen_lockfile && !validate_frozen_manifest_against_lockfile(pm)) {
        return package_install_failure(VJPackageInstallError::FROZEN_MANIFEST_MISMATCH,
                                       pm->last_error);
    }

    printf("Installing dependencies...\n");

    if (!run_package_lifecycle_script(pm, "preinstall", true)) {
        return package_install_failure(VJPackageInstallError::PREINSTALL_FAILED,
                                       pm->last_error ? pm->last_error : "preinstall failed");
    }

    DependencyInstallGraph graph;
    auto add_roots = [&](VJDependency* deps, size_t count) {
        for (size_t i = 0; i < count; ++i) {
            graph.requirements.push_back({&deps[i], no_requesting_package});
        }
    };
    add_roots(pm->project->dependencies, pm->project->dependency_count);
    if (!pm->config.production) {
        add_roots(pm->project->dev_dependencies, pm->project->dev_dependency_count);
    }
    size_t const installed_count = graph.requirements.size();
    sort_requirements(graph.requirements, 0);
    if ((!pm->config.frozen_lockfile && !validate_direct_candidates(pm, graph)) ||
        !resolve_install_dependencies(pm, graph)) {
        return package_install_failure(VJPackageInstallError::DEPENDENCY_INSTALL_FAILED,
                                       pm->last_error);
    }
    if (pm->config.frozen_lockfile && !pm->config.production) {
        for (size_t i = 0; i < pm->lockfile->entry_count; ++i) {
            auto const& entry = pm->lockfile->entries[i];
            std::string_view const name(entry.name, entry.name_length);
            if (!graph.selected.contains(name)) {
                dependency_graph_error(pm, "Frozen install found an unused vj.lock entry", {name});
                return package_install_failure(VJPackageInstallError::FROZEN_MANIFEST_MISMATCH,
                                               pm->last_error);
            }
        }
    }

    const char* packages_dir = pm->config.packages_dir ? pm->config.packages_dir : "vj_packages";
    mkdir_recursive(installed_package_path(pm, ".cache").c_str());
    std::unordered_map<std::string, std::string> registry_sources;
    for (auto const name : graph.install_order) {
        auto const& candidate = *graph.selected.at(name);
        if (candidate.source == PackageInstallSource::Remote) {
            registry_sources.emplace(std::string(name), candidate.remote_source);
        }
        if (!install_package_candidate(pm, name, candidate)) {
            dependency_graph_error(pm, "Failed to copy package to vj_packages", {name});
            return package_install_failure(VJPackageInstallError::DEPENDENCY_INSTALL_FAILED,
                                           pm->last_error);
        }
    }
    for (auto const& requirement : graph.requirements) {
        VJDependency& dependency = *requirement.dependency;
        VJPackage* const package = graph.selected.at(requirement.name())->manifest;
        dependency.is_resolved = true;
        dependency.resolved_package = package;
        if (requirement.requested_by == no_requesting_package) {
            printf("    ✓ %.*s@%u.%u.%u\n", (int)dependency.name_length, dependency.name,
                   package->version.major, package->version.minor, package->version.patch);
        }
    }
    pm->last_error = nullptr;

    // Generate lock file with actual installed versions
    if (!pm->config.frozen_lockfile) {
        VJLockfileCreateResult const created = lockfile_create(pm->arena);
        if (created.error != VJLockfileCreateError::NONE) {
            pm->last_error = created.message ? created.message : "Failed to create vj.lock";
            return package_install_failure(VJPackageInstallError::LOCKFILE_CREATE_FAILED,
                                           pm->last_error);
        }
        pm->lockfile = created.value;

        for (size_t i = 0; i < pm->project->dependency_count; i++) {
            VJDependency const* dep = &pm->project->dependencies[i];
            if (!lockfile_collect_installed_package(pm, pm->lockfile, packages_dir, dep->name,
                                                    dep->name_length, registry_sources)) {
                pm->last_error = "Failed to collect installed package graph for vj.lock";
                return package_install_failure(VJPackageInstallError::LOCKFILE_GRAPH_FAILED,
                                               pm->last_error);
            }
        }

        if (!pm->config.production) {
            for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
                VJDependency const* dep = &pm->project->dev_dependencies[i];
                if (!lockfile_collect_installed_package(pm, pm->lockfile, packages_dir, dep->name,
                                                        dep->name_length, registry_sources)) {
                    pm->last_error = "Failed to collect installed package graph for vj.lock";
                    return package_install_failure(VJPackageInstallError::LOCKFILE_GRAPH_FAILED,
                                                   pm->last_error);
                }
            }
        }

        VJLockfileSaveResult const saved = lockfile_save(pm->lockfile, lock_path);
        if (saved.error != VJLockfileSaveError::NONE) {
            pm->last_error = saved.message ? saved.message : "Failed to save vj.lock";
            return package_install_failure(VJPackageInstallError::LOCKFILE_SAVE_FAILED,
                                           pm->last_error);
        }
    }

    printf("\nInstalled %zu packages.\n", installed_count);

    if (!run_package_lifecycle_script(pm, "postinstall", true)) {
        return package_install_failure(VJPackageInstallError::POSTINSTALL_FAILED,
                                       pm->last_error ? pm->last_error : "postinstall failed");
    }
    return package_install_success();
}

static VJPackageAddResult package_add_failure(VJPackageAddError error, const char* message) {
    return {.value = false, .error = error, .message = message};
}

static VJPackageAddResult package_add_success() {
    return {.value = true, .error = VJPackageAddError::NONE, .message = nullptr};
}

VJPackageAddResult pm_add(VJPackageManager* pm, const char* name, const char* constraint_str,
                          bool is_dev) {
    if (!pm || !name) {
        return package_add_failure(VJPackageAddError::INVALID_ARGUMENT,
                                   "package manager and dependency name are required");
    }
    pm->last_error = nullptr;
    if (name[0] == '\0') {
        pm->last_error = "dependency name must not be empty";
        return package_add_failure(VJPackageAddError::INVALID_ARGUMENT, pm->last_error);
    }

    // Load manifest if not loaded
    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            pm->last_error = manifest.message ? manifest.message
                                               : "No vj.json found. Run 'vj init' first.";
            return package_add_failure(VJPackageAddError::MANIFEST_LOAD_FAILED, pm->last_error);
        }
    }

    // Create dependency
    VJDependency dep;
    dep.name = string_dup(pm->arena, name, strlen(name));
    if (!dep.name) {
        pm->last_error = "dependency name could not be allocated";
        return package_add_failure(VJPackageAddError::NAME_ALLOCATION_FAILED, pm->last_error);
    }
    dep.name_length = strlen(name);
    dep.type = is_dev ? VJDependencyType::DEP_DEV : VJDependencyType::DEP_RUNTIME;
    dep.is_resolved = false;
    dep.resolved_package = nullptr;

    if (constraint_str) {
        VJVersionConstraintParseResult const parsed_constraint =
            version_constraint_parse(constraint_str, strlen(constraint_str), pm->arena);
        dep.constraint = parsed_constraint.value;
        if (parsed_constraint.error != VJVersionConstraintParseError::NONE) {
            pm->last_error = parsed_constraint.message ? parsed_constraint.message
                                                        : "dependency version constraint is invalid";
            return package_add_failure(
                parsed_constraint.error == VJVersionConstraintParseError::ALLOCATION_FAILED
                    ? VJPackageAddError::CONSTRAINT_ALLOCATION_FAILED
                    : VJPackageAddError::CONSTRAINT_PARSE_FAILED,
                pm->last_error);
        }
    } else {
        // Default to latest (^latest version)
        dep.constraint = static_cast<decltype(dep.constraint)>(
            arena_alloc(pm->arena, sizeof(VJVersionConstraint)));
        if (!dep.constraint) {
            pm->last_error = "dependency version constraint could not be allocated";
            return package_add_failure(VJPackageAddError::CONSTRAINT_ALLOCATION_FAILED,
                                       pm->last_error);
        }
        dep.constraint->op = VJVersionOp::VERSION_OP_CARET;
        dep.constraint->version.major = 1;
        dep.constraint->version.minor = 0;
        dep.constraint->version.patch = 0;
        dep.constraint->next = nullptr;
    }

    VJPackageDependencyAddResult const added =
        package_add_dependency(pm->project, &dep, pm->arena);
    if (!added.value) {
        pm->last_error = "dependency list could not be allocated";
        return package_add_failure(VJPackageAddError::DEPENDENCY_ALLOCATION_FAILED,
                                   pm->last_error);
    }

    // Save manifest
    const char* root = pm->config.project_root ? pm->config.project_root : ".";
    char path[512];
    snprintf(path, sizeof(path), "%s/vj.json", root);

    VJPackageSaveResult const saved = package_save_manifest(pm->project, path);
    if (saved.error != VJPackageSaveError::NONE) {
        pm->last_error = saved.message ? saved.message : "Failed to save vj.json";
        return package_add_failure(VJPackageAddError::MANIFEST_SAVE_FAILED, pm->last_error);
    }

    printf("Added %s to %s\n", name, is_dev ? "devDependencies" : "dependencies");

    // Install the package
    VJPackageInstallResult const installed = pm_install(pm);
    if (!installed.value) {
        pm->last_error = installed.message ? installed.message : "Failed to install dependency";
        return package_add_failure(VJPackageAddError::INSTALL_FAILED, pm->last_error);
    }
    return package_add_success();
}

static VJPackageRemoveResult package_remove_failure(VJPackageRemoveError error,
                                                    const char* message) {
    return {.value = false, .error = error, .message = message};
}

static VJPackageRemoveResult package_remove_success() {
    return {.value = true, .error = VJPackageRemoveError::NONE, .message = nullptr};
}

VJPackageRemoveResult pm_remove(VJPackageManager* pm, const char* name) {
    if (!pm || !name) {
        return package_remove_failure(VJPackageRemoveError::INVALID_ARGUMENT,
                                      "package manager and dependency name are required");
    }
    pm->last_error = nullptr;
    if (name[0] == '\0') {
        pm->last_error = "dependency name must not be empty";
        return package_remove_failure(VJPackageRemoveError::INVALID_ARGUMENT, pm->last_error);
    }

    // Load manifest if not loaded
    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            pm->last_error = manifest.message ? manifest.message : "No vj.json found.";
            return package_remove_failure(VJPackageRemoveError::MANIFEST_LOAD_FAILED,
                                          pm->last_error);
        }
    }

    size_t const name_len = strlen(name);
    bool found = false;

    // Remove from dependencies
    for (size_t i = 0; i < pm->project->dependency_count; i++) {
        if (pm->project->dependencies[i].name_length == name_len &&
            memcmp(pm->project->dependencies[i].name, name, name_len) == 0) {
            // Shift remaining
            for (size_t j = i; j < pm->project->dependency_count - 1; j++) {
                pm->project->dependencies[j] = pm->project->dependencies[j + 1];
            }
            pm->project->dependency_count--;
            found = true;
            break;
        }
    }

    // Remove from dev dependencies
    for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
        if (pm->project->dev_dependencies[i].name_length == name_len &&
            memcmp(pm->project->dev_dependencies[i].name, name, name_len) == 0) {
            for (size_t j = i; j < pm->project->dev_dependency_count - 1; j++) {
                pm->project->dev_dependencies[j] = pm->project->dev_dependencies[j + 1];
            }
            pm->project->dev_dependency_count--;
            found = true;
            break;
        }
    }

    if (!found) {
        pm->last_error = "Package not found in dependencies";
        return package_remove_failure(VJPackageRemoveError::NOT_FOUND, pm->last_error);
    }

    // Save manifest
    const char* root = pm->config.project_root ? pm->config.project_root : ".";
    char path[512];
    snprintf(path, sizeof(path), "%s/vj.json", root);

    VJPackageSaveResult const saved = package_save_manifest(pm->project, path);
    if (saved.error != VJPackageSaveError::NONE) {
        pm->last_error = saved.message ? saved.message : "Failed to save vj.json";
        return package_remove_failure(VJPackageRemoveError::MANIFEST_SAVE_FAILED,
                                      pm->last_error);
    }

    printf("Removed %s\n", name);

    return package_remove_success();
}

static VJPackageListResult package_list_failure(VJPackageListError error, const char* message) {
    return {.value = false, .packages_listed = 0, .error = error, .message = message};
}

static VJPackageListResult package_list_success(size_t packages_listed) {
    return {.value = true,
            .packages_listed = packages_listed,
            .error = VJPackageListError::NONE,
            .message = nullptr};
}

VJPackageListResult pm_list(VJPackageManager* pm) {
    if (!pm) {
        return package_list_failure(VJPackageListError::INVALID_ARGUMENT,
                                    "package manager is required");
    }
    pm->last_error = nullptr;

    // Load manifest if not loaded
    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            printf("No vj.json found.\n");
            pm->last_error = manifest.message ? manifest.message : "No vj.json found";
            return package_list_failure(VJPackageListError::MANIFEST_LOAD_FAILED,
                                        pm->last_error);
        }
    }

    printf("%.*s@%u.%u.%u\n", (int)pm->project->name_length, pm->project->name,
           pm->project->version.major, pm->project->version.minor, pm->project->version.patch);
    printf("\nInstalled packages:\n");

    const char* root = pm->config.project_root ? pm->config.project_root : ".";
    const char* packages_dir = pm->config.packages_dir ? pm->config.packages_dir : "vj_packages";
    char packages_path[512];
    build_project_path(packages_path, sizeof(packages_path), root, packages_dir);

    size_t packages_listed = 0;
    if (!directory_exists(packages_path)) {
        printf("  (none)\n");
        return package_list_success(0);
    }

#ifdef _WIN32
    char search_path[512];
    snprintf(search_path, sizeof(search_path), "%s\\*", packages_path);

    WIN32_FIND_DATAA ffd;
    HANDLE hFind = FindFirstFileA(search_path, &ffd);
    if (hFind == INVALID_HANDLE_VALUE) {
        pm->last_error = "failed to scan installed packages";
        return package_list_failure(VJPackageListError::PACKAGE_SCAN_FAILED,
                                    pm->last_error);
    }

    do {
        if (!(ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            continue;
        }
        if (strcmp(ffd.cFileName, ".") == 0 || strcmp(ffd.cFileName, "..") == 0 ||
            strcmp(ffd.cFileName, ".cache") == 0) {
            continue;
        }

        char manifest_path[512];
        snprintf(manifest_path, sizeof(manifest_path), "%s\\%s\\vj.json", packages_path,
                 ffd.cFileName);
        if (!file_exists(manifest_path)) {
            continue;
        }

        VJPackageLoadResult const installed_result = package_load_manifest(pm->arena, manifest_path);
        VJPackage* installed = installed_result.value;
        if (!installed) {
            pm->last_error = installed_result.message ? installed_result.message
                                                       : "failed to load installed package manifest";
            FindClose(hFind);
            return package_list_failure(VJPackageListError::INSTALLED_MANIFEST_LOAD_FAILED,
                                        pm->last_error);
        }

        printf("  %.*s@%u.%u.%u\n", (int)installed->name_length, installed->name,
               installed->version.major, installed->version.minor, installed->version.patch);
        packages_listed++;
    } while (FindNextFileA(hFind, &ffd));

    FindClose(hFind);
#else
    std::error_code error;
    std::filesystem::directory_iterator entries{
        std::filesystem::path(packages_path), error};
    if (error) {
        pm->last_error = "failed to scan installed packages";
        return package_list_failure(VJPackageListError::PACKAGE_SCAN_FAILED,
                                    pm->last_error);
    }

    std::filesystem::directory_iterator const end;
    while (!error && entries != end) {
        std::string const name = entries->path().filename().string();
        if (name == "." || name == ".." || name == ".cache") {
            entries.increment(error);
            continue;
        }

        std::error_code status_error;
        if (!std::filesystem::is_directory(entries->status(status_error)) || status_error) {
            entries.increment(error);
            continue;
        }

        std::string const manifest_path = (entries->path() / "vj.json").string();
        if (!file_exists(manifest_path.c_str())) {
            entries.increment(error);
            continue;
        }

        VJPackageLoadResult const installed_result =
            package_load_manifest(pm->arena, manifest_path.c_str());
        VJPackage const* installed = installed_result.value;
        if (!installed) {
            pm->last_error = installed_result.message
                                 ? installed_result.message
                                 : "failed to load installed package manifest";
            return package_list_failure(VJPackageListError::INSTALLED_MANIFEST_LOAD_FAILED,
                                        pm->last_error);
        }

        printf("  %.*s@%u.%u.%u\n", (int)installed->name_length, installed->name,
               installed->version.major, installed->version.minor, installed->version.patch);
        packages_listed++;
        entries.increment(error);
    }
#endif

    if (error) {
        pm->last_error = "failed to scan installed packages";
        return package_list_failure(VJPackageListError::PACKAGE_SCAN_FAILED,
                                    pm->last_error);
    }

    if (packages_listed == 0) {
        printf("  (none)\n");
    }
    return package_list_success(packages_listed);
}

static VJPackagePublishResult package_publish_failure(VJPackagePublishError error,
                                                      const char* message) {
    return {.value = false, .error = error, .message = message};
}

static VJPackagePublishResult package_publish_success() {
    return {.value = true, .error = VJPackagePublishError::NONE, .message = nullptr};
}

VJPackagePublishResult pm_publish(VJPackageManager* pm) {
    if (!pm) {
        return package_publish_failure(VJPackagePublishError::INVALID_ARGUMENT,
                                       "package manager is required");
    }
    pm->last_error = nullptr;

    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            pm->last_error = manifest.message ? manifest.message : "No vj.json found";
            return package_publish_failure(VJPackagePublishError::MANIFEST_LOAD_FAILED,
                                           pm->last_error);
        }
    }

    if (pm->registry_count == 0 || !pm->registries || !pm->registries[0]) {
        pm->last_error =
            "Publish requires VJPM_REGISTRY=file://... until a shipped public registry exists";
        return package_publish_failure(VJPackagePublishError::REGISTRY_UNCONFIGURED,
                                       pm->last_error);
    }

    const char* project_root = pm->config.project_root ? pm->config.project_root : ".";
    VJRegistryPublishResult const published =
        registry_publish_package(pm->registries[0], pm->project, project_root);
    if (!published.value) {
        pm->last_error = published.message
                             ? published.message
                             : "Failed to publish package to the configured file-backed registry source";
        return package_publish_failure(VJPackagePublishError::PUBLISH_FAILED,
                                       pm->last_error);
    }

    printf("Publishing package...\n");
    printf("Published %.*s@%u.%u.%u to %s\n", (int)pm->project->name_length, pm->project->name,
           pm->project->version.major, pm->project->version.minor, pm->project->version.patch,
           pm->registries[0]->config.url ? pm->registries[0]->config.url : "(unknown registry)");
    return package_publish_success();
}

const char* pm_get_error(VJPackageManager* pm) {
    return pm ? pm->last_error : "Invalid package manager";
}

// ============================================================================
// Debug/Printing
// ============================================================================

void version_print(const VJVersion* version) {
    if (!version) {
        printf("(null version)");
        return;
    }

    printf("%u.%u.%u", version->major, version->minor, version->patch);

    if (version->prerelease && version->prerelease_length > 0) {
        printf("-%.*s", (int)version->prerelease_length, version->prerelease);
    }

    if (version->build && version->build_length > 0) {
        printf("+%.*s", (int)version->build_length, version->build);
    }
}

void package_print(const VJPackage* package) {
    if (!package) {
        printf("(null package)\n");
        return;
    }

    printf("=== Package: %.*s ===\n", (int)package->name_length, package->name);
    printf("Version: ");
    version_print(&package->version);
    printf("\n");

    if (package->description) {
        printf("Description: %.*s\n", (int)package->description_length, package->description);
    }

    if (package->author) {
        printf("Author: %.*s\n", (int)package->author_length, package->author);
    }

    if (package->license) {
        printf("License: %.*s\n", (int)package->license_length, package->license);
    }

    printf("\nDependencies (%zu):\n", package->dependency_count);
    for (size_t i = 0; i < package->dependency_count; i++) {
        VJDependency const* dep = &package->dependencies[i];
        printf("  %.*s\n", (int)dep->name_length, dep->name);
    }

    printf("\nDev Dependencies (%zu):\n", package->dev_dependency_count);
    for (size_t i = 0; i < package->dev_dependency_count; i++) {
        VJDependency const* dep = &package->dev_dependencies[i];
        printf("  %.*s\n", (int)dep->name_length, dep->name);
    }

    printf("===================\n");
}

// ============================================================================
// Update, Run, Outdated, Audit, and Cache Functions
// ============================================================================

static VJPackageUpdateResult package_update_failure(VJPackageUpdateError error,
                                                    const char* message) {
    return {.value = false, .error = error, .message = message};
}

static VJPackageUpdateResult package_update_success() {
    return {.value = true, .error = VJPackageUpdateError::NONE, .message = nullptr};
}

VJPackageUpdateResult pm_update(VJPackageManager* pm, const char* package_name) { // NOLINT(readability-function-size): update transaction is intentionally linear.
    if (!pm) {
        return package_update_failure(VJPackageUpdateError::INVALID_ARGUMENT,
                                      "package manager is required");
    }
    pm->last_error = nullptr;
    if (pm->config.frozen_lockfile) {
        pm->last_error = "Cannot update packages with --frozen";
        return package_update_failure(VJPackageUpdateError::INVALID_ARGUMENT, pm->last_error);
    }

    // Load manifest if not loaded
    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            pm->last_error = manifest.message ? manifest.message
                                               : "No vj.json found. Run 'vj init' first.";
            return package_update_failure(VJPackageUpdateError::MANIFEST_LOAD_FAILED,
                                          pm->last_error);
        }
    }

    const char* packages_dir = pm->config.packages_dir ? pm->config.packages_dir : "vj_packages";
    size_t updated_count = 0;

    if (package_name) {
        // Update specific package
        printf("Updating package: %s\n", package_name);

        size_t const name_len = strlen(package_name);
        VJDependency const* found_dep = nullptr;

        // Find in dependencies
        for (size_t i = 0; i < pm->project->dependency_count; i++) {
            if (pm->project->dependencies[i].name_length == name_len &&
                memcmp(pm->project->dependencies[i].name, package_name, name_len) == 0) {
                found_dep = &pm->project->dependencies[i];
                break;
            }
        }

        // Find in dev dependencies
        if (!found_dep) {
            for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
                if (pm->project->dev_dependencies[i].name_length == name_len &&
                    memcmp(pm->project->dev_dependencies[i].name, package_name, name_len) == 0) {
                    found_dep = &pm->project->dev_dependencies[i];
                    break;
                }
            }
        }

        if (!found_dep) {
            pm->last_error = "Package not found in dependencies";
            return package_update_failure(VJPackageUpdateError::PACKAGE_NOT_FOUND,
                                          pm->last_error);
        }

        // Re-install with latest compatible version
        VJRegistryInstallResult const installed = registry_install_package(
            pm, found_dep->name, found_dep->name_length, found_dep->constraint, false);
        if (installed.value) {
            VJVersion const installed_ver = installed.version;
            printf("  ✓ Updated %s to %u.%u.%u\n", package_name, installed_ver.major,
                   installed_ver.minor, installed_ver.patch);
            updated_count++;
        } else {
            printf("  ✗ Failed to update %s\n", package_name);
            return package_update_failure(VJPackageUpdateError::DEPENDENCY_UPDATE_FAILED,
                                          pm->last_error ? pm->last_error
                                                         : "Failed to update dependency");
        }
    } else {
        // Update all packages
        printf("Updating all packages...\n");
        size_t failed_count = 0;

        for (size_t i = 0; i < pm->project->dependency_count; i++) {
            if (!registry_has_update_candidate(pm, pm->project->dependencies[i])) {
                pm->last_error = "Package not found in configured registries";
                return package_update_failure(VJPackageUpdateError::DEPENDENCY_UPDATE_FAILED,
                                              pm->last_error);
            }
        }
        if (!pm->config.production) {
            for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
                if (!registry_has_update_candidate(pm, pm->project->dev_dependencies[i])) {
                    pm->last_error = "Package not found in configured registries";
                    return package_update_failure(VJPackageUpdateError::DEPENDENCY_UPDATE_FAILED,
                                                  pm->last_error);
                }
            }
        }

        // Update regular dependencies
        for (size_t i = 0; i < pm->project->dependency_count; i++) {
            VJDependency const* dep = &pm->project->dependencies[i];

            VJRegistryInstallResult const installed = registry_install_package(
                pm, dep->name, dep->name_length, dep->constraint, false);
            if (installed.value) {
                VJVersion const installed_ver = installed.version;
                printf("  ✓ Updated %.*s to %u.%u.%u\n", (int)dep->name_length, dep->name,
                       installed_ver.major, installed_ver.minor, installed_ver.patch);
                updated_count++;
            } else {
                printf("  ✗ Failed to update %.*s\n", (int)dep->name_length, dep->name);
                failed_count++;
            }
        }

        // Update dev dependencies
        if (!pm->config.production) {
            for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
                VJDependency const* dep = &pm->project->dev_dependencies[i];

                VJRegistryInstallResult const installed = registry_install_package(
                    pm, dep->name, dep->name_length, dep->constraint, false);
                if (installed.value) {
                    VJVersion const installed_ver = installed.version;
                    printf("  ✓ Updated %.*s to %u.%u.%u\n", (int)dep->name_length, dep->name,
                           installed_ver.major, installed_ver.minor, installed_ver.patch);
                    updated_count++;
                } else {
                    printf("  ✗ Failed to update %.*s\n", (int)dep->name_length, dep->name);
                    failed_count++;
                }
            }
        }

        if (failed_count > 0) {
            if (!pm->last_error || pm->last_error[0] == '\0') {
                pm->last_error = "One or more dependencies could not be updated";
            }
            return package_update_failure(VJPackageUpdateError::DEPENDENCY_UPDATE_FAILED,
                                          pm->last_error);
        }
    }

    // Regenerate lock file
    if (!pm->config.frozen_lockfile && updated_count > 0) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char lock_path[512];
        snprintf(lock_path, sizeof(lock_path), "%s/vj.lock", root);

        VJLockfileCreateResult const created = lockfile_create(pm->arena);
        if (created.error != VJLockfileCreateError::NONE) {
            pm->last_error = created.message ? created.message : "Failed to create vj.lock";
            return package_update_failure(VJPackageUpdateError::LOCKFILE_CREATE_FAILED,
                                          pm->last_error);
        }
        pm->lockfile = created.value;

        for (size_t i = 0; i < pm->project->dependency_count; i++) {
            VJDependency const* dep = &pm->project->dependencies[i];
            if (!lockfile_collect_installed_package(pm, pm->lockfile, packages_dir, dep->name,
                                                    dep->name_length)) {
                pm->last_error = "Failed to collect installed package graph for vj.lock";
                return package_update_failure(VJPackageUpdateError::LOCKFILE_GRAPH_FAILED,
                                              pm->last_error);
            }
        }

        if (!pm->config.production) {
            for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
                VJDependency const* dep = &pm->project->dev_dependencies[i];
                if (!lockfile_collect_installed_package(pm, pm->lockfile, packages_dir, dep->name,
                                                        dep->name_length)) {
                    pm->last_error = "Failed to collect installed package graph for vj.lock";
                    return package_update_failure(VJPackageUpdateError::LOCKFILE_GRAPH_FAILED,
                                                  pm->last_error);
                }
            }
        }

        VJLockfileSaveResult const saved = lockfile_save(pm->lockfile, lock_path);
        if (saved.error != VJLockfileSaveError::NONE) {
            pm->last_error = saved.message ? saved.message : "Failed to save vj.lock";
            return package_update_failure(VJPackageUpdateError::LOCKFILE_SAVE_FAILED,
                                          pm->last_error);
        }
    }

    printf("\nUpdated %zu package(s).\n", updated_count);

    return package_update_success();
}

static VJPackageRunResult package_run_failure(VJPackageRunError error, int exit_code,
                                              const char* message) {
    return {.value = false, .exit_code = exit_code, .error = error, .message = message};
}

static VJPackageRunResult package_run_success() {
    return {.value = true, .exit_code = 0, .error = VJPackageRunError::NONE, .message = nullptr};
}

VJPackageRunResult pm_run(VJPackageManager* pm, const char* script_name) {
    if (!pm || !script_name) {
        return package_run_failure(VJPackageRunError::INVALID_ARGUMENT, -1,
                                   "package manager and script name are required");
    }
    pm->last_error = nullptr;

    // Load manifest if not loaded
    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            pm->last_error = manifest.message ? manifest.message
                                               : "No vj.json found. Run 'vj init' first.";
            return package_run_failure(VJPackageRunError::MANIFEST_LOAD_FAILED, -1,
                                       pm->last_error);
        }
    }

    // Look up script in scripts hashtable
    if (!pm->project->scripts) {
        pm->last_error = "No scripts defined in vj.json";
        return package_run_failure(VJPackageRunError::NO_SCRIPTS, -1, pm->last_error);
    }

    const char* command =
        static_cast<const char*>(hashtable_get(pm->project->scripts, script_name));
    if (!command) {
        pm->last_error = "Requested script was not found in vj.json";
        return package_run_failure(VJPackageRunError::SCRIPT_NOT_FOUND, -1, pm->last_error);
    }

    printf("Running script '%s': %s\n\n", script_name, command);

    const char* root = pm->config.project_root ? pm->config.project_root : ".";
    int const exit_code = run_package_script_command(root, command);
    if (exit_code == -1) {
        pm->last_error = "Failed to execute script";
        return package_run_failure(VJPackageRunError::EXECUTION_FAILED, -1, pm->last_error);
    }
    if (exit_code != 0) {
        pm->last_error = "Package script exited with a non-zero status";
        return package_run_failure(VJPackageRunError::EXECUTION_FAILED, exit_code,
                                   pm->last_error);
    }
    return package_run_success();
}

static VJPackageOutdatedResult package_outdated_failure(VJPackageOutdatedError error,
                                                        const char* message) {
    return {.value = false, .outdated_count = 0, .error = error, .message = message};
}

static VJPackageOutdatedResult package_outdated_success(size_t outdated_count) {
    return {.value = true,
            .outdated_count = outdated_count,
            .error = VJPackageOutdatedError::NONE,
            .message = nullptr};
}

VJPackageOutdatedResult pm_outdated(VJPackageManager* pm) {
    if (!pm) {
        return package_outdated_failure(VJPackageOutdatedError::INVALID_ARGUMENT,
                                        "package manager is required");
    }
    pm->last_error = nullptr;

    // Load manifest if not loaded
    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            printf("No vj.json found.\n");
            pm->last_error = manifest.message ? manifest.message : "No vj.json found";
            return package_outdated_failure(VJPackageOutdatedError::MANIFEST_LOAD_FAILED,
                                            pm->last_error);
        }
    }

    printf("Checking for outdated packages...\n\n");

    const char* packages_dir = pm->config.packages_dir ? pm->config.packages_dir : "vj_packages";
    size_t outdated_count = 0;
    bool const has_deps =
        pm->project->dependency_count > 0 || pm->project->dev_dependency_count > 0;

    if (!has_deps) {
        printf("No dependencies to check.\n");
        return package_outdated_success(outdated_count);
    }

    printf("%-30s %-15s %-15s %-15s\n", "Package", "Current", "Wanted", "Latest");
    printf("%-30s %-15s %-15s %-15s\n", "-------", "-------", "------", "------");

    // Check regular dependencies
    for (size_t i = 0; i < pm->project->dependency_count; i++) {
        VJDependency const* dep = &pm->project->dependencies[i];

        // Get installed version
        char manifest_path[512];
        snprintf(manifest_path, sizeof(manifest_path), "%s/%.*s/vj.json", packages_dir,
                 (int)dep->name_length, dep->name);

        VJPackage const* installed = package_load_manifest(pm->arena, manifest_path).value;

        char current_ver[64] = "none";
        if (installed) {
            snprintf(current_ver, sizeof(current_ver), "%u.%u.%u", installed->version.major,
                     installed->version.minor, installed->version.patch);
        }

        // Get wanted version (from constraint)
        char wanted_ver[64] = "*";
        if (dep->constraint) {
            snprintf(wanted_ver, sizeof(wanted_ver), "%u.%u.%u", dep->constraint->version.major,
                     dep->constraint->version.minor, dep->constraint->version.patch);
        }

        // Try to get latest version from registry
        char latest_ver[64] = "unknown";
        VJRegistryMetadataResult const latest_result =
            registry_fetch_metadata(pm, dep->name, dep->name_length, nullptr);
        VJPackage const* latest = latest_result.value;
        if (latest) {
            snprintf(latest_ver, sizeof(latest_ver), "%u.%u.%u", latest->version.major,
                     latest->version.minor, latest->version.patch);
        }

        // Check if outdated
        bool is_outdated = false;
        if (installed && latest) {
            int const cmp = version_compare(&installed->version, &latest->version);
            is_outdated = (cmp < 0);
        } else if (!installed) {
            is_outdated = true;
        }

        if (is_outdated) {
            printf("%-30.*s %-15s %-15s %-15s\n", (int)dep->name_length, dep->name, current_ver,
                   wanted_ver, latest_ver);
            outdated_count++;
        }
    }

    // Check dev dependencies
    for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
        VJDependency const* dep = &pm->project->dev_dependencies[i];

        char manifest_path[512];
        snprintf(manifest_path, sizeof(manifest_path), "%s/%.*s/vj.json", packages_dir,
                 (int)dep->name_length, dep->name);

        VJPackage const* installed = package_load_manifest(pm->arena, manifest_path).value;

        char current_ver[64] = "none";
        if (installed) {
            snprintf(current_ver, sizeof(current_ver), "%u.%u.%u", installed->version.major,
                     installed->version.minor, installed->version.patch);
        }

        char wanted_ver[64] = "*";
        if (dep->constraint) {
            snprintf(wanted_ver, sizeof(wanted_ver), "%u.%u.%u", dep->constraint->version.major,
                     dep->constraint->version.minor, dep->constraint->version.patch);
        }

        char latest_ver[64] = "unknown";
        VJRegistryMetadataResult const latest_result =
            registry_fetch_metadata(pm, dep->name, dep->name_length, nullptr);
        VJPackage const* latest = latest_result.value;
        if (latest) {
            snprintf(latest_ver, sizeof(latest_ver), "%u.%u.%u", latest->version.major,
                     latest->version.minor, latest->version.patch);
        }

        bool is_outdated = false;
        if (installed && latest) {
            int const cmp = version_compare(&installed->version, &latest->version);
            is_outdated = (cmp < 0);
        } else if (!installed) {
            is_outdated = true;
        }

        if (is_outdated) {
            printf("%-30.*s %-15s %-15s %-15s (dev)\n", (int)dep->name_length, dep->name,
                   current_ver, wanted_ver, latest_ver);
            outdated_count++;
        }
    }

    if (outdated_count == 0) {
        printf("\nAll packages are up to date.\n");
    } else {
        printf("\n%zu package(s) are outdated.\n", outdated_count);
        printf("Run 'vj update' to update all packages.\n");
    }
    return package_outdated_success(outdated_count);
}

static VJPackageAuditResult package_audit_failure(VJPackageAuditError error, const char* message) {
    return {.value = false,
            .vulnerability_count = 0,
            .packages_scanned = 0,
            .error = error,
            .message = message};
}

static VJPackageAuditResult package_audit_success(int vulnerability_count, int packages_scanned) {
    return {.value = true,
            .vulnerability_count = vulnerability_count,
            .packages_scanned = packages_scanned,
            .error = VJPackageAuditError::NONE,
            .message = nullptr};
}

VJPackageAuditResult pm_audit(VJPackageManager* pm) {
    if (!pm) {
        return package_audit_failure(VJPackageAuditError::INVALID_ARGUMENT,
                                     "package manager is required");
    }
    pm->last_error = nullptr;

    // Load manifest if not loaded
    if (!pm->project) {
        const char* root = pm->config.project_root ? pm->config.project_root : ".";
        char path[512];
        snprintf(path, sizeof(path), "%s/vj.json", root);

        VJPackageLoadResult const manifest = package_load_manifest(pm->arena, path);
        pm->project = manifest.value;
        if (!pm->project) {
            fprintf(stderr, "No vj.json found.\n");
            pm->last_error = manifest.message ? manifest.message : "No vj.json found";
            return package_audit_failure(VJPackageAuditError::MANIFEST_LOAD_FAILED,
                                         pm->last_error);
        }
    }

    printf("Auditing packages for security vulnerabilities...\n\n");

    const char* packages_dir = pm->config.packages_dir ? pm->config.packages_dir : "vj_packages";
    int vulnerability_count = 0;
    int packages_scanned = 0;

    enum : uint8_t { SEV_INFO, SEV_LOW, SEV_MODERATE, SEV_HIGH, SEV_CRITICAL };
    int severity_counts[5] = {0};

    // Scan regular dependencies
    for (size_t i = 0; i < pm->project->dependency_count; i++) {
        VJDependency const* dep = &pm->project->dependencies[i];

        char manifest_path[512];
        snprintf(manifest_path, sizeof(manifest_path), "%s/%.*s/vj.json", packages_dir,
                 (int)dep->name_length, dep->name);

        VJPackage const* pkg = package_load_manifest(pm->arena, manifest_path).value;
        if (!pkg) {
            continue;
        }

        packages_scanned++;

        // Check for known vulnerable patterns
        // In a real implementation, this would check against a vulnerability database
        // For now, we check for common issues:

        // 1. Check for very old versions (major version 0)
        if (pkg->version.major == 0 && pkg->version.minor < 5) {
            printf("  %-30.*s  %u.%u.%u\n", (int)dep->name_length, dep->name, pkg->version.major,
                   pkg->version.minor, pkg->version.patch);
            printf("    ⚠ Low: Pre-release version may have undiscovered vulnerabilities\n\n");
            severity_counts[SEV_LOW]++;
            vulnerability_count++;
        }

        // 2. Check for packages without license (potential legal issues)
        if (!pkg->license || pkg->license_length == 0) {
            printf("  %-30.*s  %u.%u.%u\n", (int)dep->name_length, dep->name, pkg->version.major,
                   pkg->version.minor, pkg->version.patch);
            printf("    ⚠ Info: Package has no license specified\n\n");
            severity_counts[SEV_INFO]++;
        }
    }

    // Scan dev dependencies
    for (size_t i = 0; i < pm->project->dev_dependency_count; i++) {
        VJDependency const* dep = &pm->project->dev_dependencies[i];

        char manifest_path[512];
        snprintf(manifest_path, sizeof(manifest_path), "%s/%.*s/vj.json", packages_dir,
                 (int)dep->name_length, dep->name);

        VJPackage const* pkg = package_load_manifest(pm->arena, manifest_path).value;
        if (!pkg) {
            continue;
        }

        packages_scanned++;

        if (pkg->version.major == 0 && pkg->version.minor < 5) {
            printf("  %-30.*s  %u.%u.%u (dev)\n", (int)dep->name_length, dep->name,
                   pkg->version.major, pkg->version.minor, pkg->version.patch);
            printf("    ⚠ Low: Pre-release version may have undiscovered vulnerabilities\n\n");
            severity_counts[SEV_LOW]++;
            vulnerability_count++;
        }
    }

    // Print summary
    printf("─────────────────────────────────────────────\n");
    printf("Scanned %d package(s)\n\n", packages_scanned);

    if (vulnerability_count == 0) {
        printf("✓ No known vulnerabilities found.\n");
    } else {
        printf("Found %d vulnerability issue(s):\n", vulnerability_count);
        if (severity_counts[SEV_CRITICAL] > 0) {
            printf("  • %d critical\n", severity_counts[SEV_CRITICAL]);
        }
        if (severity_counts[SEV_HIGH] > 0) {
            printf("  • %d high\n", severity_counts[SEV_HIGH]);
        }
        if (severity_counts[SEV_MODERATE] > 0) {
            printf("  • %d moderate\n", severity_counts[SEV_MODERATE]);
        }
        if (severity_counts[SEV_LOW] > 0) {
            printf("  • %d low\n", severity_counts[SEV_LOW]);
        }
        if (severity_counts[SEV_INFO] > 0) {
            printf("  • %d info\n", severity_counts[SEV_INFO]);
        }

        printf("\nRun 'vj update' to update packages to patched versions.\n");
    }

    return package_audit_success(vulnerability_count, packages_scanned);
}

static VJPackageCacheCleanResult package_cache_clean_failure(
    VJPackageCacheCleanError error, const char* message) {
    return {.value = false, .removed_entries = 0, .error = error, .message = message};
}

static VJPackageCacheCleanResult package_cache_clean_success(size_t removed_entries) {
    return {.value = true,
            .removed_entries = removed_entries,
            .error = VJPackageCacheCleanError::NONE,
            .message = nullptr};
}

VJPackageCacheCleanResult pm_cache_clean(VJPackageManager* pm) {
    if (!pm) {
        return package_cache_clean_failure(VJPackageCacheCleanError::INVALID_ARGUMENT,
                                           "package manager is required");
    }
    pm->last_error = nullptr;

    printf("Cleaning package cache...\n");

    const char* packages_dir = pm->config.packages_dir ? pm->config.packages_dir : "vj_packages";
    char cache_dir[512];
    snprintf(cache_dir, sizeof(cache_dir), "%s/.cache", packages_dir);

    std::error_code cache_status_error;
    bool const cache_exists = std::filesystem::exists(cache_dir, cache_status_error);
    if (cache_status_error) {
        pm->last_error = "failed to inspect package cache";
        return package_cache_clean_failure(VJPackageCacheCleanError::CACHE_SCAN_FAILED,
                                           pm->last_error);
    }
    if (!cache_exists) {
        printf("Cache directory does not exist. Nothing to clean.\n");
        return package_cache_clean_success(0);
    }
    bool const cache_is_directory = std::filesystem::is_directory(cache_dir, cache_status_error);
    if (cache_status_error || !cache_is_directory) {
        pm->last_error = "package cache path is not a directory";
        return package_cache_clean_failure(VJPackageCacheCleanError::CACHE_SCAN_FAILED,
                                           pm->last_error);
    }

    // Calculate cache size before cleaning
    size_t cache_entries = 0;

#ifdef _WIN32
    WIN32_FIND_DATAA ffd;
    char search_path[512];
    HANDLE hFind;

    snprintf(search_path, sizeof(search_path), "%s\\*", cache_dir);
    hFind = FindFirstFileA(search_path, &ffd);

    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (strcmp(ffd.cFileName, ".") != 0 && strcmp(ffd.cFileName, "..") != 0) {
                cache_entries++;
            }
        } while (FindNextFileA(hFind, &ffd));
        FindClose(hFind);
    }
#else
    std::error_code error;
    std::filesystem::directory_iterator entries{
        std::filesystem::path(cache_dir), error};
    std::filesystem::directory_iterator const end;
    while (!error && entries != end) {
        std::string const name = entries->path().filename().string();
        if (name != "." && name != "..") {
            cache_entries++;
        }
        entries.increment(error);
    }
    if (error) {
        pm->last_error = "failed to scan package cache";
        return package_cache_clean_failure(VJPackageCacheCleanError::CACHE_SCAN_FAILED,
                                           pm->last_error);
    }
#endif

    if (cache_entries == 0) {
        printf("Cache is already empty.\n");
        return package_cache_clean_success(0);
    }

    printf("Found %zu cached package(s).\n", cache_entries);

    // Remove the cache directory and its contents
    if (remove_directory_recursive(cache_dir)) {
        // Recreate empty cache directory
        if (!mkdir_recursive(cache_dir)) {
            pm->last_error = "failed to recreate package cache directory";
            return package_cache_clean_failure(VJPackageCacheCleanError::CACHE_RECREATE_FAILED,
                                               pm->last_error);
        }

        printf("✓ Cleaned %zu cached package(s).\n", cache_entries);
        printf("Cache cleaned successfully.\n");
        return package_cache_clean_success(cache_entries);
    } else {
        fprintf(stderr, "✗ Failed to clean cache directory.\n");
        pm->last_error = "failed to remove package cache directory";
        return package_cache_clean_failure(VJPackageCacheCleanError::CACHE_REMOVE_FAILED,
                                           pm->last_error);
    }
}
