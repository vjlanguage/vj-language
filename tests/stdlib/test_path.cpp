/**
 * @file test_path.cpp
 * @brief Tests for VJ Path and Filesystem Library
 */

#include <cstdio>
#include <sys/_types/_ssize_t.h>
#include <cstdint>
#include "../test.h"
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

TEST(test_path_join_basic) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_join(buf, sizeof(buf), "/home", "user") != nullptr,
           "Join should succeed");
    ASSERT(strcmp(buf, "/home/user") == 0, "Join result");
    
    ASSERT(vj_path_join(buf, sizeof(buf), "/home/", "user") != nullptr,
           "Join with trailing slash");
    ASSERT(strcmp(buf, "/home/user") == 0, "Join with trailing slash result");
    
    ASSERT(vj_path_join(buf, sizeof(buf), "a", "b") != nullptr,
           "Join relative paths");
    ASSERT(strcmp(buf, "a/b") == 0, "Join relative result");
    
    TEST_PASS();
}

TEST(test_path_join_empty) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_join(buf, sizeof(buf), "", "path") != nullptr,
           "Join with empty base");
    ASSERT(strcmp(buf, "path") == 0, "Empty base result");
    
    ASSERT(vj_path_join(buf, sizeof(buf), "base", "") != nullptr,
           "Join with empty path");
    ASSERT(strcmp(buf, "base") == 0, "Empty path result");
    
    ASSERT(vj_path_join(buf, sizeof(buf), "", "") != nullptr,
           "Join empty strings");
    ASSERT(strcmp(buf, "") == 0, "Both empty result");
    
    TEST_PASS();
}

TEST(test_path_join_absolute) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_join(buf, sizeof(buf), "/home/user", "/etc/config") != nullptr,
           "Join with absolute path");
    ASSERT(strcmp(buf, "/etc/config") == 0, "Absolute path takes precedence");
    
    TEST_PASS();
}

TEST(test_path_join_variadic) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_join_v(buf, sizeof(buf), "/home", "user", "docs", nullptr) != nullptr,
           "Variadic join");
    ASSERT(strcmp(buf, "/home/user/docs") == 0, "Variadic join result");
    
    TEST_PASS();
}

// ============================================================================
// Path Normalize Tests
// ============================================================================

TEST(test_path_normalize_dots) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_normalize(buf, sizeof(buf), "/home/./user") != nullptr,
           "Normalize with .");
    ASSERT(strcmp(buf, "/home/user") == 0, "Dot removed");
    
    ASSERT(vj_path_normalize(buf, sizeof(buf), "/home/user/../admin") != nullptr,
           "Normalize with ..");
    ASSERT(strcmp(buf, "/home/admin") == 0, "Dotdot resolved");
    
    TEST_PASS();
}

TEST(test_path_normalize_double_slash) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_normalize(buf, sizeof(buf), "/home//user///docs") != nullptr,
           "Normalize double slashes");
    ASSERT(strcmp(buf, "/home/user/docs") == 0, "Double slashes removed");
    
    TEST_PASS();
}

TEST(test_path_normalize_relative) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_normalize(buf, sizeof(buf), "a/b/../c") != nullptr,
           "Normalize relative path");
    ASSERT(strcmp(buf, "a/c") == 0, "Relative normalized");
    
    ASSERT(vj_path_normalize(buf, sizeof(buf), "./a/b") != nullptr,
           "Normalize with leading dot");
    ASSERT(strcmp(buf, "a/b") == 0, "Leading dot removed");
    
    TEST_PASS();
}

// ============================================================================
// Path Components Tests
// ============================================================================

TEST(test_path_dirname) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_dirname(buf, sizeof(buf), "/home/user/file.txt") != nullptr,
           "Get dirname");
    ASSERT(strcmp(buf, "/home/user") == 0, "Dirname result");
    
    ASSERT(vj_path_dirname(buf, sizeof(buf), "/home") != nullptr,
           "Get dirname of root child");
    ASSERT(strcmp(buf, "/") == 0, "Root dirname");
    
    ASSERT(vj_path_dirname(buf, sizeof(buf), "file.txt") != nullptr,
           "Get dirname of file only");
    ASSERT(strcmp(buf, ".") == 0, "No dir returns dot");
    
    TEST_PASS();
}

TEST(test_path_basename) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_basename(buf, sizeof(buf), "/home/user/file.txt") != nullptr,
           "Get basename");
    ASSERT(strcmp(buf, "file.txt") == 0, "Basename result");
    
    ASSERT(vj_path_basename(buf, sizeof(buf), "/home/user/") != nullptr,
           "Get basename with trailing slash");
    ASSERT(strcmp(buf, "user") == 0, "Trailing slash stripped");
    
    ASSERT(vj_path_basename(buf, sizeof(buf), "simple") != nullptr,
           "Get basename of simple name");
    ASSERT(strcmp(buf, "simple") == 0, "Simple basename");
    
    TEST_PASS();
}

TEST(test_path_extension) {
    const char* ext;
    
    ext = vj_path_extension("file.txt");
    ASSERT(ext != nullptr && strcmp(ext, "txt") == 0, "Get extension");
    
    ext = vj_path_extension("archive.tar.gz");
    ASSERT(ext != nullptr && strcmp(ext, "gz") == 0, "Get last extension");
    
    ext = vj_path_extension("noextension");
    ASSERT(ext == nullptr, "No extension returns nullptr");
    
    ext = vj_path_extension(".hidden");
    ASSERT(ext == nullptr, "Hidden file with no extension");
    
    TEST_PASS();
}

TEST(test_path_stem) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_stem(buf, sizeof(buf), "/path/to/file.txt") != nullptr,
           "Get stem");
    ASSERT(strcmp(buf, "file") == 0, "Stem result");
    
    ASSERT(vj_path_stem(buf, sizeof(buf), "archive.tar.gz") != nullptr,
           "Get stem with multiple dots");
    ASSERT(strcmp(buf, "archive.tar") == 0, "Multi-dot stem");
    
    ASSERT(vj_path_stem(buf, sizeof(buf), "noextension") != nullptr,
           "Get stem without extension");
    ASSERT(strcmp(buf, "noextension") == 0, "No extension stem");
    
    TEST_PASS();
}

TEST(test_path_with_extension) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_with_extension(buf, sizeof(buf), "file.txt", "md") != nullptr,
           "Change extension");
    ASSERT(strcmp(buf, "file.md") == 0, "Extension changed");
    
    ASSERT(vj_path_with_extension(buf, sizeof(buf), "file.txt", ".md") != nullptr,
           "Change extension with dot");
    ASSERT(strcmp(buf, "file.md") == 0, "Extension with dot");
    
    ASSERT(vj_path_with_extension(buf, sizeof(buf), "file.txt", "") != nullptr,
           "Remove extension");
    ASSERT(strcmp(buf, "file") == 0, "Extension removed");
    
    TEST_PASS();
}

// ============================================================================
// Path Query Tests
// ============================================================================

TEST(test_path_is_absolute) {
    ASSERT(vj_path_is_absolute("/home/user"), "Unix absolute path");
    ASSERT(vj_path_is_absolute("/"), "Root is absolute");
    ASSERT(!vj_path_is_absolute("home/user"), "Relative path");
    ASSERT(!vj_path_is_absolute("./file"), "Dot relative path");
    
    TEST_PASS();
}

TEST(test_path_is_relative) {
    ASSERT(vj_path_is_relative("home/user"), "Relative path");
    ASSERT(vj_path_is_relative("./file"), "Dot relative");
    ASSERT(!vj_path_is_relative("/home/user"), "Absolute path");
    
    TEST_PASS();
}

TEST(test_path_has_extension) {
    ASSERT(vj_path_has_extension("file.txt", "txt"), "Has txt extension");
    ASSERT(vj_path_has_extension("file.txt", ".txt"), "Has .txt extension");
    ASSERT(vj_path_has_extension("file.TXT", "txt"), "Case insensitive");
    ASSERT(!vj_path_has_extension("file.txt", "md"), "Different extension");
    ASSERT(!vj_path_has_extension("noext", "txt"), "No extension");
    
    TEST_PASS();
}

TEST(test_path_starts_with) {
    ASSERT(vj_path_starts_with("/home/user/docs", "/home"), "Starts with");
    ASSERT(vj_path_starts_with("/home/user", "/home/user"), "Exact match");
    ASSERT(!vj_path_starts_with("/home/user", "/home/username"), "Partial mismatch");
    
    TEST_PASS();
}

// ============================================================================
// File Existence and Type Tests
// ============================================================================

TEST(test_path_exists) {
    setup_test_dir();
    create_test_file("exists_test.txt", "content");
    
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "exists_test.txt");
    
    ASSERT(vj_path_exists(path), "Existing file should exist");
    ASSERT(!vj_path_exists("/nonexistent/path/file"), "Nonexistent should not exist");
    ASSERT(vj_path_exists(test_dir), "Test directory should exist");
    
    TEST_PASS();
}

TEST(test_path_is_file_and_dir) {
    setup_test_dir();
    create_test_file("regular_file.txt", "content");
    create_test_subdir("test_subdir");

    char file_path[VJ_PATH_MAX];
    char dir_path[VJ_PATH_MAX];
    vj_path_join(file_path, sizeof(file_path), test_dir, "regular_file.txt");
    vj_path_join(dir_path, sizeof(dir_path), test_dir, "test_subdir");
    
    ASSERT(vj_path_is_file(file_path), "Should be file");
    ASSERT(!vj_path_is_dir(file_path), "File should not be dir");
    ASSERT(vj_path_is_dir(dir_path), "Should be directory");
    ASSERT(!vj_path_is_file(dir_path), "Dir should not be file");
    
    TEST_PASS();
}

TEST(test_path_type) {
    setup_test_dir();
    create_test_file("type_test.txt", "content");
    create_test_subdir("type_subdir");

    char file_path[VJ_PATH_MAX];
    char dir_path[VJ_PATH_MAX];
    vj_path_join(file_path, sizeof(file_path), test_dir, "type_test.txt");
    vj_path_join(dir_path, sizeof(dir_path), test_dir, "type_subdir");
    
    ASSERT(vj_path_type(file_path) == VjFileType::VJ_FILE_REGULAR, "File type");
    ASSERT(vj_path_type(dir_path) == VjFileType::VJ_FILE_DIRECTORY, "Dir type");
    ASSERT(vj_path_type("/nonexistent") == VjFileType::VJ_FILE_UNKNOWN, "Unknown type");
    
    TEST_PASS();
}

// ============================================================================
// File Info Tests
// ============================================================================

TEST(test_file_info) {
    setup_test_dir();
    const char* content = "Hello, World!";
    create_test_file("info_test.txt", content);
    
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "info_test.txt");
    
    VjFileInfo info;
    ASSERT(vj_file_info(path, &info), "Get file info");
    ASSERT(info.type == VjFileType::VJ_FILE_REGULAR, "Info type");
    ASSERT((size_t)info.size == strlen(content), "Info size");
    ASSERT(info.mtime > 0, "mtime should be set");
    
    TEST_PASS();
}

TEST(test_file_size) {
    setup_test_dir();
    const char* content = "Test content for size";
    create_test_file("size_test.txt", content);
    
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "size_test.txt");

    ssize_t const size = vj_file_size(path);
    ASSERT((size_t)size == strlen(content), "File size matches");
    
    TEST_PASS();
}

// ============================================================================
// File Operations Tests
// ============================================================================

TEST(test_file_read_write) {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "rw_test.txt");
    
    const char* content = "Hello, VJ Language!";
    ASSERT(vj_file_write_text(path, content), "Write file");
    
    char* read_content = vj_file_read_text(path);
    ASSERT(read_content != nullptr, "Read file");
    ASSERT(strcmp(read_content, content) == 0, "Content matches");
    free(read_content);
    
    TEST_PASS();
}

TEST(test_file_read_binary) {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "binary_test.bin");
    
    uint8_t data[] = {0x00, 0x01, 0xFF, 0xFE, 0x00, 0x7F};
    ASSERT(vj_file_write(path, data, sizeof(data)), "Write binary");
    
    size_t size;
    char* read_data = vj_file_read(path, &size);
    ASSERT(read_data != nullptr, "Read binary");
    ASSERT(size == sizeof(data), "Binary size");
    ASSERT(memcmp(read_data, data, size) == 0, "Binary content matches");
    free(read_data);
    
    TEST_PASS();
}

TEST(test_file_append) {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "append_test.txt");
    
    ASSERT(vj_file_write_text(path, "Line 1\n"), "Write initial");
    ASSERT(vj_file_append_text(path, "Line 2\n"), "Append");
    
    char* content = vj_file_read_text(path);
    ASSERT(content != nullptr, "Read appended file");
    ASSERT(strcmp(content, "Line 1\nLine 2\n") == 0, "Appended content");
    free(content);
    
    TEST_PASS();
}

TEST(test_file_copy) {
    setup_test_dir();
    char src[VJ_PATH_MAX];
    char dst[VJ_PATH_MAX];
    vj_path_join(src, sizeof(src), test_dir, "copy_src.txt");
    vj_path_join(dst, sizeof(dst), test_dir, "copy_dst.txt");
    
    const char* content = "Content to copy";
    ASSERT(vj_file_write_text(src, content), "Write source");
    ASSERT(vj_file_copy(src, dst), "Copy file");
    ASSERT(vj_path_exists(dst), "Destination exists");
    
    char* copied = vj_file_read_text(dst);
    ASSERT(copied != nullptr && strcmp(copied, content) == 0, "Content matches");
    free(copied);
    
    TEST_PASS();
}

TEST(test_file_move) {
    setup_test_dir();
    char src[VJ_PATH_MAX];
    char dst[VJ_PATH_MAX];
    vj_path_join(src, sizeof(src), test_dir, "move_src.txt");
    vj_path_join(dst, sizeof(dst), test_dir, "move_dst.txt");
    
    ASSERT(vj_file_write_text(src, "Move me"), "Write source");
    ASSERT(vj_file_move(src, dst), "Move file");
    ASSERT(!vj_path_exists(src), "Source should not exist");
    ASSERT(vj_path_exists(dst), "Destination should exist");
    
    TEST_PASS();
}

TEST(test_file_delete) {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "delete_test.txt");
    
    ASSERT(vj_file_write_text(path, "Delete me"), "Create file");
    ASSERT(vj_path_exists(path), "File should exist");
    ASSERT(vj_file_delete(path), "Delete file");
    ASSERT(!vj_path_exists(path), "File should be deleted");
    
    TEST_PASS();
}

TEST(test_file_touch) {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "touch_test.txt");
    
    ASSERT(!vj_path_exists(path), "File should not exist initially");
    ASSERT(vj_file_touch(path), "Touch creates file");
    ASSERT(vj_path_exists(path), "File should exist after touch");
    ASSERT(vj_file_size(path) == 0, "Touch creates empty file");
    
    TEST_PASS();
}

// ============================================================================
// Directory Operations Tests
// ============================================================================

TEST(test_dir_create) {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "new_dir");
    
    ASSERT(vj_dir_create(path, false), "Create directory");
    ASSERT(vj_path_is_dir(path), "Should be directory");
    
    // Test recursive creation
    char deep_path[VJ_PATH_MAX];
    vj_path_join(deep_path, sizeof(deep_path), test_dir, "a/b/c/d");
    ASSERT(vj_dir_create(deep_path, true), "Create recursive");
    ASSERT(vj_path_is_dir(deep_path), "Deep path should be directory");
    
    TEST_PASS();
}

TEST(test_mkdir_p) {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "deep/nested/directory");
    
    ASSERT(vj_mkdir_p(path), "mkdir_p");
    ASSERT(vj_path_is_dir(path), "Deep directory should exist");
    
    TEST_PASS();
}

TEST(test_dir_list) {
    setup_test_dir();
    create_test_file("list1.txt", "1");
    create_test_file("list2.txt", "2");
    create_test_subdir("list_dir");
    
    VjDirEntry* entries;
    size_t count;
    
    ASSERT(vj_dir_list(test_dir, &entries, &count), "List directory");
    ASSERT(count >= 3, "Should have at least 3 entries");

    bool found_file = false;
    bool found_dir = false;
    for (size_t i = 0; i < count; i++) {
        if (strcmp(entries[i].name, "list1.txt") == 0) found_file = true;
        if (strcmp(entries[i].name, "list_dir") == 0) found_dir = true;
    }
    
    ASSERT(found_file, "Should find file");
    ASSERT(found_dir, "Should find directory");
    
    vj_dir_list_free(entries, count);
    
    TEST_PASS();
}

TEST(test_dir_delete_recursive) {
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
    
    ASSERT(vj_dir_delete_recursive(dir_path), "Delete recursive");
    ASSERT(!vj_path_exists(dir_path), "Directory should be deleted");
    
    TEST_PASS();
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

TEST(test_dir_walk) {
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
    ASSERT(vj_dir_walk(walk_dir, walk_callback, nullptr, &opts), "Walk directory");
    ASSERT(walk_count >= 3, "Should walk at least 3 items");
    
    TEST_PASS();
}

// ============================================================================
// Glob Tests
// ============================================================================

TEST(test_glob_match) {
    ASSERT(vj_glob_match("*.txt", "file.txt"), "Match *.txt");
    ASSERT(!vj_glob_match("*.txt", "file.md"), "No match *.txt");
    ASSERT(vj_glob_match("file?.txt", "file1.txt"), "Match ?");
    ASSERT(!vj_glob_match("file?.txt", "file12.txt"), "No match ?");
    ASSERT(vj_glob_match("*", "anything"), "Match *");
    ASSERT(vj_glob_match("test*file", "test_my_file"), "Match * in middle");
    
    TEST_PASS();
}

TEST(test_glob_character_class) {
    ASSERT(vj_glob_match("[abc]", "a"), "Match [abc]");
    ASSERT(vj_glob_match("[abc]", "b"), "Match [abc]");
    ASSERT(!vj_glob_match("[abc]", "d"), "No match [abc]");
    ASSERT(vj_glob_match("[a-z]", "m"), "Match [a-z]");
    ASSERT(!vj_glob_match("[a-z]", "M"), "No match [a-z] uppercase");
    
    TEST_PASS();
}

TEST(test_glob) {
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
    ASSERT(vj_glob(pattern, &matches, &count), "Glob");
    ASSERT(count == 2, "Two txt matches");
    
    vj_glob_free(matches, count);
    
    TEST_PASS();
}

// ============================================================================
// Temp Files Tests
// ============================================================================

TEST(test_temp_file) {
    char path[VJ_PATH_MAX];
    int const fd = vj_temp_file(path, sizeof(path), "vj_test_", ".tmp");

    ASSERT(fd >= 0, "Create temp file");
    ASSERT(vj_path_exists(path), "Temp file exists");
    
    const char* ext = vj_path_extension(path);
    ASSERT(ext != nullptr && strcmp(ext, "tmp") == 0, "Has .tmp extension");
    
    close(fd);
    unlink(path);
    
    TEST_PASS();
}

TEST(test_temp_dir) {
    char path[VJ_PATH_MAX];
    ASSERT(vj_temp_dir(path, sizeof(path), "vj_test_") != nullptr, "Create temp dir");
    ASSERT(vj_path_is_dir(path), "Is directory");
    
    rmdir(path);
    
    TEST_PASS();
}

TEST(test_temp_path) {
    const char* tmp = vj_temp_path();
    ASSERT(tmp != nullptr, "Get temp path");
    ASSERT(vj_path_is_dir(tmp), "Temp path is directory");
    
    TEST_PASS();
}

// ============================================================================
// Special Directories Tests
// ============================================================================

TEST(test_getcwd_chdir) {
    char cwd[VJ_PATH_MAX];
    ASSERT(vj_getcwd(cwd, sizeof(cwd)) != nullptr, "Get cwd");
    ASSERT(vj_path_is_absolute(cwd), "CWD is absolute");
    
    // Change to temp dir and back
    setup_test_dir();
    char original[VJ_PATH_MAX];
    vj_getcwd(original, sizeof(original));
    
    ASSERT(vj_chdir(test_dir), "Change directory");
    ASSERT(vj_chdir(original), "Change back");
    
    TEST_PASS();
}

TEST(test_home_dir) {
    const char* home = vj_home_dir();
    ASSERT(home != nullptr, "Get home dir");
    ASSERT(vj_path_is_absolute(home), "Home is absolute");
    ASSERT(vj_path_is_dir(home), "Home is directory");
    
    TEST_PASS();
}

TEST(test_path_expand_home) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_expand_home(buf, sizeof(buf), "~/test") != nullptr,
           "Expand home");
    ASSERT(vj_path_is_absolute(buf), "Expanded path is absolute");
    ASSERT(strstr(buf, "test") != nullptr, "Contains test");
    
    ASSERT(vj_path_expand_home(buf, sizeof(buf), "/absolute/path") != nullptr,
           "Don't expand absolute");
    ASSERT(strcmp(buf, "/absolute/path") == 0, "Absolute unchanged");
    
    TEST_PASS();
}

// ============================================================================
// Permissions Tests
// ============================================================================

TEST(test_permissions) {
    setup_test_dir();
    char path[VJ_PATH_MAX];
    vj_path_join(path, sizeof(path), test_dir, "perm_test.txt");
    vj_file_write_text(path, "test");
    
    ASSERT(vj_path_readable(path), "File is readable");
    ASSERT(vj_path_writable(path), "File is writable");
    
    // Make read-only
    ASSERT(vj_chmod(path, 0444), "Change permissions");
    ASSERT(vj_path_readable(path), "Still readable");
    ASSERT(!vj_path_writable(path) || getuid() == 0, "Not writable (unless root)");
    
    // Restore permissions
    vj_chmod(path, 0644);
    
    TEST_PASS();
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST(test_null_safety) {
    char buf[256];
    
    ASSERT(vj_path_join(nullptr, 256, "/a", "/b") == nullptr, "Null buffer");
    ASSERT(vj_path_join(buf, 0, "/a", "/b") == nullptr, "Zero buffer size");
    ASSERT(vj_path_normalize(nullptr, 256, "/path") == nullptr, "Null normalize");
    ASSERT(vj_path_dirname(nullptr, 256, "/path") == nullptr, "Null dirname");
    ASSERT(vj_path_basename(nullptr, 256, "/path") == nullptr, "Null basename");
    ASSERT(vj_path_extension(nullptr) == nullptr, "Null extension");
    ASSERT(!vj_path_exists(nullptr), "Null exists");
    ASSERT(!vj_path_is_file(nullptr), "Null is_file");
    ASSERT(!vj_path_is_dir(nullptr), "Null is_dir");
    
    TEST_PASS();
}

// ============================================================================
// Path Absolute and Relative Tests
// ============================================================================

TEST(test_path_absolute) {
    char buf[VJ_PATH_MAX];
    
    // Absolute path stays absolute
    ASSERT(vj_path_absolute(buf, sizeof(buf), "/home/user") != nullptr,
           "Absolute path");
    ASSERT(strcmp(buf, "/home/user") == 0, "Absolute unchanged");
    
    // Relative path becomes absolute
    ASSERT(vj_path_absolute(buf, sizeof(buf), "subdir") != nullptr,
           "Relative to absolute");
    ASSERT(vj_path_is_absolute(buf), "Result is absolute");
    
    TEST_PASS();
}

TEST(test_path_relative) {
    char buf[VJ_PATH_MAX];
    
    ASSERT(vj_path_relative(buf, sizeof(buf), "/home/user", "/home/user/docs") != nullptr,
           "Get relative path");
    ASSERT(strcmp(buf, "docs") == 0, "Relative result");
    
    ASSERT(vj_path_relative(buf, sizeof(buf), "/home/user/docs", "/home/admin") != nullptr,
           "Get relative with ..");
    ASSERT(strstr(buf, "..") != nullptr, "Contains ..");
    
    TEST_PASS();
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("VJ Path Library Tests\n");
    printf("=====================\n\n");
    
    // Path manipulation tests
    RUN_TEST(test_path_join_basic);
    RUN_TEST(test_path_join_empty);
    RUN_TEST(test_path_join_absolute);
    RUN_TEST(test_path_join_variadic);
    RUN_TEST(test_path_normalize_dots);
    RUN_TEST(test_path_normalize_double_slash);
    RUN_TEST(test_path_normalize_relative);
    
    // Path component tests
    RUN_TEST(test_path_dirname);
    RUN_TEST(test_path_basename);
    RUN_TEST(test_path_extension);
    RUN_TEST(test_path_stem);
    RUN_TEST(test_path_with_extension);
    
    // Path query tests
    RUN_TEST(test_path_is_absolute);
    RUN_TEST(test_path_is_relative);
    RUN_TEST(test_path_has_extension);
    RUN_TEST(test_path_starts_with);
    
    // File existence and type tests
    RUN_TEST(test_path_exists);
    RUN_TEST(test_path_is_file_and_dir);
    RUN_TEST(test_path_type);
    
    // File info tests
    RUN_TEST(test_file_info);
    RUN_TEST(test_file_size);
    
    // File operation tests
    RUN_TEST(test_file_read_write);
    RUN_TEST(test_file_read_binary);
    RUN_TEST(test_file_append);
    RUN_TEST(test_file_copy);
    RUN_TEST(test_file_move);
    RUN_TEST(test_file_delete);
    RUN_TEST(test_file_touch);
    
    // Directory operation tests
    RUN_TEST(test_dir_create);
    RUN_TEST(test_mkdir_p);
    RUN_TEST(test_dir_list);
    RUN_TEST(test_dir_delete_recursive);
    
    // Walk tests
    RUN_TEST(test_dir_walk);
    
    // Glob tests
    RUN_TEST(test_glob_match);
    RUN_TEST(test_glob_character_class);
    RUN_TEST(test_glob);
    
    // Temp file tests
    RUN_TEST(test_temp_file);
    RUN_TEST(test_temp_dir);
    RUN_TEST(test_temp_path);
    
    // Special directory tests
    RUN_TEST(test_getcwd_chdir);
    RUN_TEST(test_home_dir);
    RUN_TEST(test_path_expand_home);
    
    // Permission tests
    RUN_TEST(test_permissions);
    
    // Null safety tests
    RUN_TEST(test_null_safety);
    
    // Absolute/relative tests
    RUN_TEST(test_path_absolute);
    RUN_TEST(test_path_relative);
    
    cleanup_test_dir();
    
    TEST_SUITE_END();
}
