/**
 * @file test_path.cpp
 * @brief Tests for VJ Path and Filesystem Library
 */

#include <cstdio>
#include <sys/_types/_ssize_t.h>
#include <cstdint>
#include "doctest/doctest.h"
#include "vj/dir.hpp"
#include "vj/path.hpp"

#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>

// ============================================================================
// Test Utilities
// ============================================================================

static char test_dir[VJ_PATH_MAX];
static bool test_dir_created = false;

static void setup_test_dir(void) {
    if (!test_dir_created) {
        if (vj_temp_dir(test_dir, sizeof(test_dir), "vj_path_test_") == nullptr) {
            fprintf(stderr, "Failed to create test directory\n");
            std::abort();
        }
        test_dir_created = true;
    }
}

static void cleanup_test_dir(void) {
    if (test_dir_created) {
        vj_dir_delete_recursive(test_dir);
        test_dir_created = false;
    }
}

static void create_test_file(const char* filename, const char* content) {
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, filename);
    vj_file_write_text(path, content);
}

static void create_test_subdir(const char* dirname) {
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, dirname);
    vj_mkdir_p(path);
}

// ============================================================================
// Path Join Tests
// ============================================================================

TEST_CASE("path join basic") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_join(buf, sizeof(buf), "/home", "user") != nullptr), "Join should succeed");
    REQUIRE_MESSAGE((strcmp(buf, "/home/user") == 0), "Join result");
    
    REQUIRE_MESSAGE((vj_path_join(buf, sizeof(buf), "/home/", "user") != nullptr), "Join with trailing slash");
    REQUIRE_MESSAGE((strcmp(buf, "/home/user") == 0), "Join with trailing slash result");
    
    REQUIRE_MESSAGE((vj_path_join(buf, sizeof(buf), "a", "b") != nullptr), "Join relative paths");
    REQUIRE_MESSAGE((strcmp(buf, "a/b") == 0), "Join relative result");
    
}

TEST_CASE("path join empty") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_join(buf, sizeof(buf), "", "path") != nullptr), "Join with empty base");
    REQUIRE_MESSAGE((strcmp(buf, "path") == 0), "Empty base result");
    
    REQUIRE_MESSAGE((vj_path_join(buf, sizeof(buf), "base", "") != nullptr), "Join with empty path");
    REQUIRE_MESSAGE((strcmp(buf, "base") == 0), "Empty path result");
    
    REQUIRE_MESSAGE((vj_path_join(buf, sizeof(buf), "", "") != nullptr), "Join empty strings");
    REQUIRE_MESSAGE((strcmp(buf, "") == 0), "Both empty result");
    
}

TEST_CASE("path join absolute") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_join(buf, sizeof(buf), "/home/user", "/etc/config") != nullptr), "Join with absolute path");
    REQUIRE_MESSAGE((strcmp(buf, "/etc/config") == 0), "Absolute path takes precedence");
    
}

TEST_CASE("path join variadic") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_join_v(buf, sizeof(buf), "/home", "user", "docs", nullptr) != nullptr), "Variadic join");
    REQUIRE_MESSAGE((strcmp(buf, "/home/user/docs") == 0), "Variadic join result");
    
}

// ============================================================================
// Path Normalize Tests
// ============================================================================

TEST_CASE("path normalize dots") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_normalize(buf, sizeof(buf), "/home/./user") != nullptr), "Normalize with .");
    REQUIRE_MESSAGE((strcmp(buf, "/home/user") == 0), "Dot removed");
    
    REQUIRE_MESSAGE((vj_path_normalize(buf, sizeof(buf), "/home/user/../admin") != nullptr), "Normalize with ..");
    REQUIRE_MESSAGE((strcmp(buf, "/home/admin") == 0), "Dotdot resolved");
    
}

TEST_CASE("path normalize double slash") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_normalize(buf, sizeof(buf), "/home//user///docs") != nullptr), "Normalize double slashes");
    REQUIRE_MESSAGE((strcmp(buf, "/home/user/docs") == 0), "Double slashes removed");
    
}

TEST_CASE("path normalize relative") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_normalize(buf, sizeof(buf), "a/b/../c") != nullptr), "Normalize relative path");
    REQUIRE_MESSAGE((strcmp(buf, "a/c") == 0), "Relative normalized");
    
    REQUIRE_MESSAGE((vj_path_normalize(buf, sizeof(buf), "./a/b") != nullptr), "Normalize with leading dot");
    REQUIRE_MESSAGE((strcmp(buf, "a/b") == 0), "Leading dot removed");
    
}

// ============================================================================
// Path Components Tests
// ============================================================================

TEST_CASE("path dirname") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_dirname(buf, sizeof(buf), "/home/user/file.txt") != nullptr), "Get dirname");
    REQUIRE_MESSAGE((strcmp(buf, "/home/user") == 0), "Dirname result");
    
    REQUIRE_MESSAGE((vj_path_dirname(buf, sizeof(buf), "/home") != nullptr), "Get dirname of root child");
    REQUIRE_MESSAGE((strcmp(buf, "/") == 0), "Root dirname");
    
    REQUIRE_MESSAGE((vj_path_dirname(buf, sizeof(buf), "file.txt") != nullptr), "Get dirname of file only");
    REQUIRE_MESSAGE((strcmp(buf, ".") == 0), "No dir returns dot");
    
}

TEST_CASE("path basename") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_basename(buf, sizeof(buf), "/home/user/file.txt") != nullptr), "Get basename");
    REQUIRE_MESSAGE((strcmp(buf, "file.txt") == 0), "Basename result");
    
    REQUIRE_MESSAGE((vj_path_basename(buf, sizeof(buf), "/home/user/") != nullptr), "Get basename with trailing slash");
    REQUIRE_MESSAGE((strcmp(buf, "user") == 0), "Trailing slash stripped");
    
    REQUIRE_MESSAGE((vj_path_basename(buf, sizeof(buf), "simple") != nullptr), "Get basename of simple name");
    REQUIRE_MESSAGE((strcmp(buf, "simple") == 0), "Simple basename");
    
}

TEST_CASE("path extension") {
    const char* ext;
    
    ext = vj_path_extension("file.txt");
    REQUIRE_MESSAGE((ext != nullptr && strcmp(ext, "txt") == 0), "Get extension");
    
    ext = vj_path_extension("archive.tar.gz");
    REQUIRE_MESSAGE((ext != nullptr && strcmp(ext, "gz") == 0), "Get last extension");
    
    ext = vj_path_extension("noextension");
    REQUIRE_MESSAGE((ext == nullptr), "No extension returns nullptr");
    
    ext = vj_path_extension(".hidden");
    REQUIRE_MESSAGE((ext == nullptr), "Hidden file with no extension");
    
}

TEST_CASE("path stem") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_stem(buf, sizeof(buf), "/path/to/file.txt") != nullptr), "Get stem");
    REQUIRE_MESSAGE((strcmp(buf, "file") == 0), "Stem result");
    
    REQUIRE_MESSAGE((vj_path_stem(buf, sizeof(buf), "archive.tar.gz") != nullptr), "Get stem with multiple dots");
    REQUIRE_MESSAGE((strcmp(buf, "archive.tar") == 0), "Multi-dot stem");
    
    REQUIRE_MESSAGE((vj_path_stem(buf, sizeof(buf), "noextension") != nullptr), "Get stem without extension");
    REQUIRE_MESSAGE((strcmp(buf, "noextension") == 0), "No extension stem");
    
}

TEST_CASE("path with extension") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_with_extension(buf, sizeof(buf), "file.txt", "md") != nullptr), "Change extension");
    REQUIRE_MESSAGE((strcmp(buf, "file.md") == 0), "Extension changed");
    
    REQUIRE_MESSAGE((vj_path_with_extension(buf, sizeof(buf), "file.txt", ".md") != nullptr), "Change extension with dot");
    REQUIRE_MESSAGE((strcmp(buf, "file.md") == 0), "Extension with dot");
    
    REQUIRE_MESSAGE((vj_path_with_extension(buf, sizeof(buf), "file.txt", "") != nullptr), "Remove extension");
    REQUIRE_MESSAGE((strcmp(buf, "file") == 0), "Extension removed");
    
}

// ============================================================================
// Path Query Tests
// ============================================================================

TEST_CASE("path is absolute") {
    REQUIRE_MESSAGE((vj_path_is_absolute("/home/user")), "Unix absolute path");
    REQUIRE_MESSAGE((vj_path_is_absolute("/")), "Root is absolute");
    REQUIRE_MESSAGE((!vj_path_is_absolute("home/user")), "Relative path");
    REQUIRE_MESSAGE((!vj_path_is_absolute("./file")), "Dot relative path");
    
}

TEST_CASE("path is relative") {
    REQUIRE_MESSAGE((vj_path_is_relative("home/user")), "Relative path");
    REQUIRE_MESSAGE((vj_path_is_relative("./file")), "Dot relative");
    REQUIRE_MESSAGE((!vj_path_is_relative("/home/user")), "Absolute path");
    
}

TEST_CASE("path has extension") {
    REQUIRE_MESSAGE((vj_path_has_extension("file.txt", "txt")), "Has txt extension");
    REQUIRE_MESSAGE((vj_path_has_extension("file.txt", ".txt")), "Has .txt extension");
    REQUIRE_MESSAGE((vj_path_has_extension("file.TXT", "txt")), "Case insensitive");
    REQUIRE_MESSAGE((!vj_path_has_extension("file.txt", "md")), "Different extension");
    REQUIRE_MESSAGE((!vj_path_has_extension("noext", "txt")), "No extension");
    
}

TEST_CASE("path starts with") {
    REQUIRE_MESSAGE((vj_path_starts_with("/home/user/docs", "/home")), "Starts with");
    REQUIRE_MESSAGE((vj_path_starts_with("/home/user", "/home/user")), "Exact match");
    REQUIRE_MESSAGE((!vj_path_starts_with("/home/user", "/home/username")), "Partial mismatch");
    
}

// ============================================================================
// File Existence and Type Tests
// ============================================================================

TEST_CASE("path exists") {
    setup_test_dir();
    create_test_file("exists_test.txt", "content");
    
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "exists_test.txt");
    
    REQUIRE_MESSAGE((vj_path_exists(path)), "Existing file should exist");
    REQUIRE_MESSAGE((!vj_path_exists("/nonexistent/path/file")), "Nonexistent should not exist");
    REQUIRE_MESSAGE((vj_path_exists(test_dir)), "Test directory should exist");
    
}

TEST_CASE("path is file and dir") {
    setup_test_dir();
    create_test_file("regular_file.txt", "content");
    create_test_subdir("test_subdir");

    char file_path[VJ_PATH_MAX];
    char dir_path[VJ_PATH_MAX];
    vj_path_join(file_path, sizeof(file_path), test_dir, "regular_file.txt");
    vj_path_join(dir_path, sizeof(dir_path), test_dir, "test_subdir");
    
    REQUIRE_MESSAGE((vj_path_is_file(file_path)), "Should be file");
    REQUIRE_MESSAGE((!vj_path_is_dir(file_path)), "File should not be dir");
    REQUIRE_MESSAGE((vj_path_is_dir(dir_path)), "Should be directory");
    REQUIRE_MESSAGE((!vj_path_is_file(dir_path)), "Dir should not be file");
    
}

TEST_CASE("path type") {
    setup_test_dir();
    create_test_file("type_test.txt", "content");
    create_test_subdir("type_subdir");

    char file_path[VJ_PATH_MAX];
    char dir_path[VJ_PATH_MAX];
    vj_path_join(file_path, sizeof(file_path), test_dir, "type_test.txt");
    vj_path_join(dir_path, sizeof(dir_path), test_dir, "type_subdir");
    
    REQUIRE_MESSAGE((vj_path_type(file_path) == VjFileType::VJ_FILE_REGULAR), "File type");
    REQUIRE_MESSAGE((vj_path_type(dir_path) == VjFileType::VJ_FILE_DIRECTORY), "Dir type");
    REQUIRE_MESSAGE((vj_path_type("/nonexistent") == VjFileType::VJ_FILE_UNKNOWN), "Unknown type");
    
}

// ============================================================================
// File Info Tests
// ============================================================================

TEST_CASE("file info") {
    setup_test_dir();
    const char* content = "Hello, World!";
    create_test_file("info_test.txt", content);
    
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "info_test.txt");
    
    VjFileInfo info;
    REQUIRE_MESSAGE((vj_file_info(path, &info)), "Get file info");
    REQUIRE_MESSAGE((info.type == VjFileType::VJ_FILE_REGULAR), "Info type");
    REQUIRE_MESSAGE(((size_t)info.size == strlen(content)), "Info size");
    REQUIRE_MESSAGE((info.mtime > 0), "mtime should be set");
    
}

TEST_CASE("file size") {
    setup_test_dir();
    const char* content = "Test content for size";
    create_test_file("size_test.txt", content);
    
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "size_test.txt");

    ssize_t const size = vj_file_size(path);
    REQUIRE_MESSAGE(((size_t)size == strlen(content)), "File size matches");
    
}

// ============================================================================
// File Operations Tests
// ============================================================================

TEST_CASE("file read write") {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "rw_test.txt");
    
    const char* content = "Hello, VJ Language!";
    REQUIRE_MESSAGE((vj_file_write_text(path, content)), "Write file");
    
    char* read_content = vj_file_read_text(path);
    REQUIRE_MESSAGE((read_content != nullptr), "Read file");
    REQUIRE_MESSAGE((strcmp(read_content, content) == 0), "Content matches");
    free(read_content);
    
}

TEST_CASE("file read binary") {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "binary_test.bin");
    
    uint8_t data[] = {0x00, 0x01, 0xFF, 0xFE, 0x00, 0x7F};
    REQUIRE_MESSAGE((vj_file_write(path, data, sizeof(data))), "Write binary");
    
    size_t size;
    char* read_data = vj_file_read(path, &size);
    REQUIRE_MESSAGE((read_data != nullptr), "Read binary");
    REQUIRE_MESSAGE((size == sizeof(data)), "Binary size");
    REQUIRE_MESSAGE((memcmp(read_data, data, size) == 0), "Binary content matches");
    free(read_data);
    
}

TEST_CASE("file append") {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "append_test.txt");
    
    REQUIRE_MESSAGE((vj_file_write_text(path, "Line 1\n")), "Write initial");
    REQUIRE_MESSAGE((vj_file_append_text(path, "Line 2\n")), "Append");
    
    char* content = vj_file_read_text(path);
    REQUIRE_MESSAGE((content != nullptr), "Read appended file");
    REQUIRE_MESSAGE((strcmp(content, "Line 1\nLine 2\n") == 0), "Appended content");
    free(content);
    
}

TEST_CASE("file copy") {
    setup_test_dir();
    char src[VJ_PATH_MAX];
    char dst[VJ_PATH_MAX];
    vj_path_join(src, sizeof(src), test_dir, "copy_src.txt");
    vj_path_join(dst, sizeof(dst), test_dir, "copy_dst.txt");
    
    const char* content = "Content to copy";
    REQUIRE_MESSAGE((vj_file_write_text(src, content)), "Write source");
    REQUIRE_MESSAGE((vj_file_copy(src, dst)), "Copy file");
    REQUIRE_MESSAGE((vj_path_exists(dst)), "Destination exists");
    
    char* copied = vj_file_read_text(dst);
    REQUIRE_MESSAGE((copied != nullptr && strcmp(copied, content) == 0), "Content matches");
    free(copied);
    
}

TEST_CASE("file move") {
    setup_test_dir();
    char src[VJ_PATH_MAX];
    char dst[VJ_PATH_MAX];
    vj_path_join(src, sizeof(src), test_dir, "move_src.txt");
    vj_path_join(dst, sizeof(dst), test_dir, "move_dst.txt");
    
    REQUIRE_MESSAGE((vj_file_write_text(src, "Move me")), "Write source");
    REQUIRE_MESSAGE((vj_file_move(src, dst)), "Move file");
    REQUIRE_MESSAGE((!vj_path_exists(src)), "Source should not exist");
    REQUIRE_MESSAGE((vj_path_exists(dst)), "Destination should exist");
    
}

TEST_CASE("file delete") {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "delete_test.txt");
    
    REQUIRE_MESSAGE((vj_file_write_text(path, "Delete me")), "Create file");
    REQUIRE_MESSAGE((vj_path_exists(path)), "File should exist");
    REQUIRE_MESSAGE((vj_file_delete(path)), "Delete file");
    REQUIRE_MESSAGE((!vj_path_exists(path)), "File should be deleted");
    
}

TEST_CASE("file touch") {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "touch_test.txt");
    
    REQUIRE_MESSAGE((!vj_path_exists(path)), "File should not exist initially");
    REQUIRE_MESSAGE((vj_file_touch(path)), "Touch creates file");
    REQUIRE_MESSAGE((vj_path_exists(path)), "File should exist after touch");
    REQUIRE_MESSAGE((vj_file_size(path) == 0), "Touch creates empty file");
    
}

// ============================================================================
// Directory Operations Tests
// ============================================================================

TEST_CASE("dir create") {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "new_dir");
    
    REQUIRE_MESSAGE((vj_dir_create(path, false)), "Create directory");
    REQUIRE_MESSAGE((vj_path_is_dir(path)), "Should be directory");
    
    // Test recursive creation
    char deep_path[VJ_PATH_MAX];
    vj_path_join(deep_path, sizeof(deep_path), test_dir, "a/b/c/d");
    REQUIRE_MESSAGE((vj_dir_create(deep_path, true)), "Create recursive");
    REQUIRE_MESSAGE((vj_path_is_dir(deep_path)), "Deep path should be directory");
    
}

TEST_CASE("mkdir p") {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "deep/nested/directory");
    
    REQUIRE_MESSAGE((vj_mkdir_p(path)), "mkdir_p");
    REQUIRE_MESSAGE((vj_path_is_dir(path)), "Deep directory should exist");
    
}

TEST_CASE("dir list") {
    setup_test_dir();
    create_test_file("list1.txt", "1");
    create_test_file("list2.txt", "2");
    create_test_subdir("list_dir");
    
    VjDirEntry* entries;
    size_t count;
    
    REQUIRE_MESSAGE((vj_dir_list(test_dir, &entries, &count)), "List directory");
    REQUIRE_MESSAGE((count >= 3), "Should have at least 3 entries");

    bool found_file = false;
    bool found_dir = false;
    for (size_t i = 0; i < count; i++) {
        if (strcmp(entries[i].name, "list1.txt") == 0) found_file = true;
        if (strcmp(entries[i].name, "list_dir") == 0) found_dir = true;
    }
    
    REQUIRE_MESSAGE((found_file), "Should find file");
    REQUIRE_MESSAGE((found_dir), "Should find directory");
    
    vj_dir_list_free(entries, count);
    
}

TEST_CASE("dir delete recursive") {
    setup_test_dir();
    
    char dir_path[VJ_PATH_MAX];
    vj_path_join(dir_path, sizeof(dir_path), test_dir, "delete_tree");
    vj_mkdir_p(dir_path);

    char sub_path[VJ_PATH_MAX];
    char file_path[VJ_PATH_MAX];
    vj_path_join(sub_path, sizeof(sub_path), dir_path, "subdir");
    vj_mkdir_p(sub_path);
    
    vj_path_join(file_path, sizeof(file_path), sub_path, "file.txt");
    vj_file_write_text(file_path, "nested file");
    
    REQUIRE_MESSAGE((vj_dir_delete_recursive(dir_path)), "Delete recursive");
    REQUIRE_MESSAGE((!vj_path_exists(dir_path)), "Directory should be deleted");
    
}

// ============================================================================
// Directory Walking Tests
// ============================================================================

static int walk_count;

static bool walk_callback(const char* path, const VjDirEntry* entry,
                         int depth, void* user_data) {
    (void)path;
    (void)entry;
    (void)depth;
    (void)user_data;
    walk_count++;
    return true;
}

TEST_CASE("dir walk") {
    setup_test_dir();
    
    char walk_dir[VJ_PATH_MAX];
    vj_path_join(walk_dir, sizeof(walk_dir), test_dir, "walk_test");
    vj_mkdir_p(walk_dir);

    char file1[VJ_PATH_MAX];
    char file2[VJ_PATH_MAX];
    char subdir[VJ_PATH_MAX];
    vj_path_join(file1, sizeof(file1), walk_dir, "file1.txt");
    vj_path_join(subdir, sizeof(subdir), walk_dir, "subdir");
    vj_path_join(file2, sizeof(file2), subdir, "file2.txt");
    
    vj_file_write_text(file1, "1");
    vj_mkdir_p(subdir);
    vj_file_write_text(file2, "2");
    
    walk_count = 0;
    VjWalkOptions const opts = {
        .max_depth = -1, .follow_symlinks = false, .include_hidden = true, .dirs_first = false};
    REQUIRE_MESSAGE((vj_dir_walk(walk_dir, walk_callback, nullptr, &opts)), "Walk directory");
    REQUIRE_MESSAGE((walk_count >= 3), "Should walk at least 3 items");
    
}

// ============================================================================
// Glob Tests
// ============================================================================

TEST_CASE("glob match") {
    REQUIRE_MESSAGE((vj_glob_match("*.txt", "file.txt")), "Match *.txt");
    REQUIRE_MESSAGE((!vj_glob_match("*.txt", "file.md")), "No match *.txt");
    REQUIRE_MESSAGE((vj_glob_match("file?.txt", "file1.txt")), "Match ?");
    REQUIRE_MESSAGE((!vj_glob_match("file?.txt", "file12.txt")), "No match ?");
    REQUIRE_MESSAGE((vj_glob_match("*", "anything")), "Match *");
    REQUIRE_MESSAGE((vj_glob_match("test*file", "test_my_file")), "Match * in middle");
    
}

TEST_CASE("glob character class") {
    REQUIRE_MESSAGE((vj_glob_match("[abc]", "a")), "Match [abc]");
    REQUIRE_MESSAGE((vj_glob_match("[abc]", "b")), "Match [abc]");
    REQUIRE_MESSAGE((!vj_glob_match("[abc]", "d")), "No match [abc]");
    REQUIRE_MESSAGE((vj_glob_match("[a-z]", "m")), "Match [a-z]");
    REQUIRE_MESSAGE((!vj_glob_match("[a-z]", "M")), "No match [a-z] uppercase");
    
}

TEST_CASE("glob") {
    setup_test_dir();
    
    // Create a subdirectory for glob testing to avoid other test files
    char glob_dir[VJ_PATH_MAX];
    vj_path_join(glob_dir, sizeof(glob_dir), test_dir, "glob_subdir");
    vj_mkdir_p(glob_dir);

    char f1[VJ_PATH_MAX];
    char f2[VJ_PATH_MAX];
    char f3[VJ_PATH_MAX];
    vj_path_join(f1, sizeof(f1), glob_dir, "glob1.txt");
    vj_path_join(f2, sizeof(f2), glob_dir, "glob2.txt");
    vj_path_join(f3, sizeof(f3), glob_dir, "glob.md");
    
    vj_file_write_text(f1, "1");
    vj_file_write_text(f2, "2");
    vj_file_write_text(f3, "md");
    
    char pattern[VJ_PATH_MAX];
    snprintf(pattern, sizeof(pattern), "%s/*.txt", glob_dir);
    
    char** matches;
    size_t count;
    REQUIRE_MESSAGE((vj_glob(pattern, &matches, &count)), "Glob");
    REQUIRE_MESSAGE((count == 2), "Two txt matches");
    
    vj_glob_free(matches, count);
    
}

// ============================================================================
// Temp Files Tests
// ============================================================================

TEST_CASE("temp file") {
    char path[VJ_PATH_MAX];
    int const fd = vj_temp_file(path, sizeof(path), "vj_test_", ".tmp");

    REQUIRE_MESSAGE((fd >= 0), "Create temp file");
    REQUIRE_MESSAGE((vj_path_exists(path)), "Temp file exists");
    
    const char* ext = vj_path_extension(path);
    REQUIRE_MESSAGE((ext != nullptr && strcmp(ext, "tmp") == 0), "Has .tmp extension");
    
    close(fd);
    unlink(path);
    
}

TEST_CASE("temp dir") {
    char path[VJ_PATH_MAX];
    REQUIRE_MESSAGE((vj_temp_dir(path, sizeof(path), "vj_test_") != nullptr), "Create temp dir");
    REQUIRE_MESSAGE((vj_path_is_dir(path)), "Is directory");
    
    rmdir(path);
    
}

TEST_CASE("temp path") {
    const char* tmp = vj_temp_path();
    REQUIRE_MESSAGE((tmp != nullptr), "Get temp path");
    REQUIRE_MESSAGE((vj_path_is_dir(tmp)), "Temp path is directory");
    
}

// ============================================================================
// Special Directories Tests
// ============================================================================

TEST_CASE("getcwd chdir") {
    char cwd[VJ_PATH_MAX];
    REQUIRE_MESSAGE((vj_getcwd(cwd, sizeof(cwd)) != nullptr), "Get cwd");
    REQUIRE_MESSAGE((vj_path_is_absolute(cwd)), "CWD is absolute");
    
    // Change to temp dir and back
    setup_test_dir();
    char original[VJ_PATH_MAX];
    vj_getcwd(original, sizeof(original));
    
    REQUIRE_MESSAGE((vj_chdir(test_dir)), "Change directory");
    REQUIRE_MESSAGE((vj_chdir(original)), "Change back");
    
}

TEST_CASE("home dir") {
    const char* home = vj_home_dir();
    REQUIRE_MESSAGE((home != nullptr), "Get home dir");
    REQUIRE_MESSAGE((vj_path_is_absolute(home)), "Home is absolute");
    REQUIRE_MESSAGE((vj_path_is_dir(home)), "Home is directory");
    
}

TEST_CASE("path expand home") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_expand_home(buf, sizeof(buf), "~/test") != nullptr), "Expand home");
    REQUIRE_MESSAGE((vj_path_is_absolute(buf)), "Expanded path is absolute");
    REQUIRE_MESSAGE((strstr(buf, "test") != nullptr), "Contains test");
    
    REQUIRE_MESSAGE((vj_path_expand_home(buf, sizeof(buf), "/absolute/path") != nullptr), "Don't expand absolute");
    REQUIRE_MESSAGE((strcmp(buf, "/absolute/path") == 0), "Absolute unchanged");
    
}

// ============================================================================
// Permissions Tests
// ============================================================================

TEST_CASE("permissions") {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "perm_test.txt");
    vj_file_write_text(path, "test");
    
    REQUIRE_MESSAGE((vj_path_readable(path)), "File is readable");
    REQUIRE_MESSAGE((vj_path_writable(path)), "File is writable");
    
    // Make read-only
    REQUIRE_MESSAGE((vj_chmod(path, 0444)), "Change permissions");
    REQUIRE_MESSAGE((vj_path_readable(path)), "Still readable");
    REQUIRE_MESSAGE((!vj_path_writable(path) || getuid() == 0), "Not writable (unless root)");
    
    // Restore permissions
    vj_chmod(path, 0644);
    
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST_CASE("null safety") {
    char buf[256];
    
    REQUIRE_MESSAGE((vj_path_join(nullptr, 256, "/a", "/b") == nullptr), "Null buffer");
    REQUIRE_MESSAGE((vj_path_join(buf, 0, "/a", "/b") == nullptr), "Zero buffer size");
    REQUIRE_MESSAGE((vj_path_normalize(nullptr, 256, "/path") == nullptr), "Null normalize");
    REQUIRE_MESSAGE((vj_path_dirname(nullptr, 256, "/path") == nullptr), "Null dirname");
    REQUIRE_MESSAGE((vj_path_basename(nullptr, 256, "/path") == nullptr), "Null basename");
    REQUIRE_MESSAGE((vj_path_extension(nullptr) == nullptr), "Null extension");
    REQUIRE_MESSAGE((!vj_path_exists(nullptr)), "Null exists");
    REQUIRE_MESSAGE((!vj_path_is_file(nullptr)), "Null is_file");
    REQUIRE_MESSAGE((!vj_path_is_dir(nullptr)), "Null is_dir");
    
}

// ============================================================================
// Path Absolute and Relative Tests
// ============================================================================

TEST_CASE("path absolute") {
    char buf[VJ_PATH_MAX];
    
    // Absolute path stays absolute
    REQUIRE_MESSAGE((vj_path_absolute(buf, sizeof(buf), "/home/user") != nullptr), "Absolute path");
    REQUIRE_MESSAGE((strcmp(buf, "/home/user") == 0), "Absolute unchanged");
    
    // Relative path becomes absolute
    REQUIRE_MESSAGE((vj_path_absolute(buf, sizeof(buf), "subdir") != nullptr), "Relative to absolute");
    REQUIRE_MESSAGE((vj_path_is_absolute(buf)), "Result is absolute");
    
}

TEST_CASE("path relative") {
    char buf[VJ_PATH_MAX];
    
    REQUIRE_MESSAGE((vj_path_relative(buf, sizeof(buf), "/home/user", "/home/user/docs") != nullptr), "Get relative path");
    REQUIRE_MESSAGE((strcmp(buf, "docs") == 0), "Relative result");
    
    REQUIRE_MESSAGE((vj_path_relative(buf, sizeof(buf), "/home/user/docs", "/home/admin") != nullptr), "Get relative with ..");
    REQUIRE_MESSAGE((strstr(buf, "..") != nullptr), "Contains ..");
    
}


struct TestDirectoryCleanup {
    ~TestDirectoryCleanup() { cleanup_test_dir(); }
};

static TestDirectoryCleanup test_directory_cleanup;
