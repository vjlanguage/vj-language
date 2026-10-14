/**
 * @file test_native_linker_integration.cpp
 * @brief Integration tests for native linker with LLD
 */

#include "vj/native_codegen.hpp"
extern "C" {
#include "vj/linker_diagnostics.hpp"
}
#include "../process_utils.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif


// ============================================================================
// Test Framework
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Testing %s...", #name); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf(" PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf(" FAILED at line %d: %s\n", __LINE__, #cond); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))
#define ASSERT_NOT_NULL(p) ASSERT((p) != nullptr)
#define ASSERT_NULL(p) ASSERT((p) == nullptr)
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)

// Helper to create a simple object file for testing
[[maybe_unused]] static const char* create_test_object(const char* filename, const char* content) {
    FILE* f = fopen(filename, "w");
    if (!f) return nullptr;
    fprintf(f, "%s", content);
    fclose(f);
    
    // Compile to object file without passing a command through a shell.
    char object_filename[256];
    snprintf(object_filename, sizeof(object_filename), "%s.o", filename);
    char* const compiler_args[] = {const_cast<char*>("cc"), const_cast<char*>("-c"),
                                   const_cast<char*>(filename), const_cast<char*>("-o"),
                                   object_filename, nullptr};
    if (!vj_test_run_process("cc", compiler_args)) return nullptr;
    
    static char objfile[256];
    snprintf(objfile, sizeof(objfile), "%s", object_filename);
    return objfile;
}

// ============================================================================
// Basic Linker Tests
// ============================================================================

TEST(native_linker_create_destroy) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    ASSERT_NOT_NULL(linker);
    
    native_linker_destroy(linker);
}

TEST(native_linker_add_object) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // add_object returns void, just call it
    native_linker_add_object(linker, "test.o");
    
    native_linker_destroy(linker);
}

TEST(native_linker_add_shared_lib) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_shared_lib(linker, "c");
    native_linker_add_shared_lib(linker, "m");
    
    native_linker_destroy(linker);
}

TEST(native_linker_set_output) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_output(linker, "test.out");
    
    // Verify output was set
    const char* output = native_linker_get_output_path(linker);
    ASSERT_NOT_NULL(output);
    ASSERT_STR_EQ(output, "test.out");
    
    native_linker_destroy(linker);
}

TEST(native_linker_set_entry_point) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_entry(linker, "_start");
    
    const char* entry = native_linker_get_entry_point(linker);
    ASSERT_STR_EQ(entry, "_start");
    
    native_linker_destroy(linker);
}

TEST(native_linker_shared_library) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_shared(linker, true);
    
    ASSERT_TRUE(native_linker_is_shared(linker));
    
    native_linker_destroy(linker);
}

TEST(native_linker_pie_mode) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_pie(linker, true);
    
    ASSERT_TRUE(native_linker_is_pie(linker));
    
    native_linker_destroy(linker);
}

TEST(native_linker_static_linking) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_static(linker, true);
    
    ASSERT_TRUE(native_linker_is_static(linker));
    
    native_linker_destroy(linker);
}

// ============================================================================
// Phase 5 Features Tests
// ============================================================================

TEST(native_linker_lto_modes) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Test off
    native_linker_set_lto(linker, LTO_MODE_OFF);
    ASSERT_EQ(native_linker_get_lto_mode(linker), LTO_MODE_OFF);
    
    // Test full
    native_linker_set_lto(linker, LTO_MODE_FULL);
    ASSERT_EQ(native_linker_get_lto_mode(linker), LTO_MODE_FULL);
    
    // Test thin
    native_linker_set_lto(linker, LTO_MODE_THIN);
    ASSERT_EQ(native_linker_get_lto_mode(linker), LTO_MODE_THIN);
    
    native_linker_destroy(linker);
}

TEST(native_linker_incremental_linking) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_incremental(linker, true);
    native_linker_set_cache_dir(linker, ".cache");
    
    ASSERT_TRUE(native_linker_is_incremental(linker));
    ASSERT_STR_EQ(native_linker_get_cache_dir(linker), ".cache");
    
    native_linker_destroy(linker);
}

TEST(native_linker_linker_script) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_linker_script(linker, "custom.ld");
    
    ASSERT_STR_EQ(native_linker_get_linker_script(linker), "custom.ld");
    
    native_linker_destroy(linker);
}

TEST(native_linker_gc_sections) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_gc_sections(linker, true);
    native_linker_set_print_gc_stats(linker, true);
    
    ASSERT_TRUE(native_linker_is_gc_sections(linker));
    ASSERT_TRUE(native_linker_is_print_gc_stats(linker));
    
    native_linker_destroy(linker);
}

TEST(native_linker_debug_info) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    native_linker_set_split_debug(linker, true);
    native_linker_set_dwarf_version(linker, 4);
    
    ASSERT_EQ(native_linker_get_debug_info(linker), DEBUG_INFO_FULL);
    ASSERT_TRUE(native_linker_is_split_debug(linker));
    ASSERT_EQ(native_linker_get_dwarf_version(linker), 4);
    
    native_linker_destroy(linker);
}

TEST(native_linker_security_features) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_stack_protector(linker, true);
    native_linker_set_relro(linker, true);
    native_linker_set_nx(linker, true);
    native_linker_set_fortify(linker, true);
    
    ASSERT_TRUE(native_linker_is_stack_protector(linker));
    ASSERT_TRUE(native_linker_is_relro_full(linker));
    ASSERT_TRUE(native_linker_is_nx_enabled(linker));
    ASSERT_TRUE(native_linker_is_fortify(linker));
    
    native_linker_destroy(linker);
}

TEST(native_linker_library_versioning) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_soname(linker, "libtest.so.1");
    native_linker_set_compatibility_version(linker, "1.0.0");
    native_linker_set_current_version(linker, "1.2.3");
    
    ASSERT_STR_EQ(native_linker_get_soname(linker), "libtest.so.1");
    ASSERT_STR_EQ(native_linker_get_compat_version(linker), "1.0.0");
    ASSERT_STR_EQ(native_linker_get_current_version(linker), "1.2.3");
    
    native_linker_destroy(linker);
}

#ifdef __APPLE__
TEST(native_linker_frameworks) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_framework_path(linker, "/System/Library/Frameworks");
    native_linker_add_framework(linker, "Foundation");
    native_linker_add_framework(linker, "CoreFoundation");
    
    native_linker_destroy(linker);
}

TEST(native_linker_universal_binary) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_architecture(linker, "x86_64");
    native_linker_add_architecture(linker, "arm64");
    native_linker_set_create_universal(linker, true);
    
    ASSERT_TRUE(native_linker_is_create_universal(linker));
    
    native_linker_destroy(linker);
}
#endif

// ============================================================================
// Configuration Tests
// ============================================================================

TEST(native_linker_verbose_mode) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_verbose(linker, true);
    
    ASSERT_TRUE(native_linker_is_verbose(linker));
    
    native_linker_destroy(linker);
}

TEST(native_linker_strip_symbols) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_strip(linker, true);
    
    ASSERT_TRUE(native_linker_is_strip(linker));
    
    native_linker_destroy(linker);
}

TEST(native_linker_rpaths) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_rpath(linker, "/usr/local/lib");
    native_linker_add_rpath(linker, "$ORIGIN/lib");
    
    native_linker_destroy(linker);
}

TEST(native_linker_library_paths) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_library_path(linker, "/usr/lib");
    native_linker_add_library_path(linker, "/usr/local/lib");
    
    native_linker_destroy(linker);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(native_linker_null_checks) {
    // These should not crash
    native_linker_destroy(nullptr);
    native_linker_add_object(nullptr, "test.o");
    native_linker_set_output(nullptr, "out");
    
    // Creating with no objects should still work
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    ASSERT_NOT_NULL(linker);
    native_linker_destroy(linker);
}

TEST(native_linker_empty_strings) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Empty strings should be handled gracefully
    native_linker_set_output(linker, "");
    native_linker_set_entry(linker, "");
    native_linker_add_shared_lib(linker, "");
    
    native_linker_destroy(linker);
}

TEST(native_linker_many_objects) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Add many objects to test dynamic array expansion
    for (int i = 0; i < 100; i++) {
        char name[64];
        snprintf(name, sizeof(name), "test%d.o", i);
        native_linker_add_object(linker, name);
    }
    
    native_linker_destroy(linker);
}

TEST(native_linker_many_libraries) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    for (int i = 0; i < 50; i++) {
        char name[64];
        snprintf(name, sizeof(name), "lib%d", i);
        native_linker_add_shared_lib(linker, name);
    }
    
    native_linker_destroy(linker);
}

// ============================================================================
// Compatibility Tests
// ============================================================================

TEST(native_linker_all_features_together) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Configure all features at once
    native_linker_set_output(linker, "test.exe");
    native_linker_set_entry(linker, "main");
    native_linker_set_verbose(linker, true);
    native_linker_set_shared(linker, false);
    native_linker_set_pie(linker, true);
    native_linker_set_static(linker, false);
    native_linker_set_strip(linker, false);
    
    native_linker_set_lto(linker, LTO_MODE_THIN);
    native_linker_set_incremental(linker, true);
    native_linker_set_cache_dir(linker, ".cache");
    native_linker_set_gc_sections(linker, true);
    native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    native_linker_set_dwarf_version(linker, 5);
    native_linker_set_relro(linker, true);
    native_linker_set_nx(linker, true);
    
    // All features should be set correctly
    ASSERT_STR_EQ(native_linker_get_output_path(linker), "test.exe");
    ASSERT_TRUE(native_linker_is_pie(linker));
    ASSERT_EQ(native_linker_get_lto_mode(linker), LTO_MODE_THIN);
    ASSERT_TRUE(native_linker_is_gc_sections(linker));
    ASSERT_TRUE(native_linker_is_relro_full(linker));
    
    native_linker_destroy(linker);
}

#ifdef __linux__
static void write_fake_zig(const char* path, int link_exit_code, bool emit_tail_error) {
    FILE* file = fopen(path, "w");
    ASSERT_NOT_NULL(file);
    fprintf(file,
            "#!/bin/sh\n"
            "if [ \"$1\" = \"version\" ]; then echo 0.16.0; exit 0; fi\n"
            "i=0\n"
            "while [ $i -lt 70000 ]; do printf x; i=$((i + 1)); done\n");
    if (emit_tail_error) {
        fprintf(file, "printf '\\nerror: retained-tail-diagnostic\\n'\n");
    }
    fprintf(file, "exit %d\n", link_exit_code);
    ASSERT_EQ(fclose(file), 0);
    ASSERT_EQ(chmod(path, 0700), 0);
}

TEST(native_linker_drains_large_success_output) {
    char fake_zig[256];
    snprintf(fake_zig, sizeof(fake_zig), "/tmp/vj-fake-zig-success-%ld.sh",
             static_cast<long>(getpid()));
    write_fake_zig(fake_zig, 0, false);
    ASSERT_EQ(setenv("VJ_ZIG", fake_zig, 1), 0);
    ASSERT_EQ(setenv("VJ_USE_SYSTEM_LINKER", "1", 1), 0);

    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    native_linker_add_object(linker, "unused.o");
    native_linker_set_output(linker, "/tmp/vj-fake-link-success");
    char* error = nullptr;
    ASSERT_TRUE(native_linker_link(linker, &error));
    ASSERT_NULL(error);
    native_linker_destroy(linker);

    unsetenv("VJ_USE_SYSTEM_LINKER");
    unsetenv("VJ_ZIG");
    unlink(fake_zig);
}

TEST(native_linker_retains_large_output_error_tail) {
    char fake_zig[256];
    snprintf(fake_zig, sizeof(fake_zig), "/tmp/vj-fake-zig-failure-%ld.sh",
             static_cast<long>(getpid()));
    write_fake_zig(fake_zig, 7, true);
    ASSERT_EQ(setenv("VJ_ZIG", fake_zig, 1), 0);
    ASSERT_EQ(setenv("VJ_USE_SYSTEM_LINKER", "1", 1), 0);

    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    native_linker_add_object(linker, "unused.o");
    native_linker_set_output(linker, "/tmp/vj-fake-link-failure");
    char* error = nullptr;
    ASSERT_FALSE(native_linker_link(linker, &error));
    ASSERT_NOT_NULL(error);
    ASSERT_NOT_NULL(strstr(error, "Linker failed with exit code 7"));
    ASSERT_NOT_NULL(strstr(error, "error: retained-tail-diagnostic"));
    native_linker_free_error(error);
    native_linker_destroy(linker);

    unsetenv("VJ_USE_SYSTEM_LINKER");
    unsetenv("VJ_ZIG");
    unlink(fake_zig);
}
#endif

// ============================================================================
// Test Runner
// ============================================================================

static void run_native_linker_basic_tests(void) {
    // Basic tests
    RUN_TEST(native_linker_create_destroy);
    RUN_TEST(native_linker_add_object);
    RUN_TEST(native_linker_add_shared_lib);
    RUN_TEST(native_linker_set_output);
    RUN_TEST(native_linker_set_entry_point);
    RUN_TEST(native_linker_shared_library);
    RUN_TEST(native_linker_pie_mode);
    RUN_TEST(native_linker_static_linking);
}

static void run_native_linker_feature_tests(void) {
    // Phase 5 features
    RUN_TEST(native_linker_lto_modes);
    RUN_TEST(native_linker_incremental_linking);
    RUN_TEST(native_linker_linker_script);
    RUN_TEST(native_linker_gc_sections);
    RUN_TEST(native_linker_debug_info);
    RUN_TEST(native_linker_security_features);
    RUN_TEST(native_linker_library_versioning);
    
#ifdef __APPLE__
    RUN_TEST(native_linker_frameworks);
    RUN_TEST(native_linker_universal_binary);
#endif
}

static void run_native_linker_configuration_tests(void) {
    // Configuration
    RUN_TEST(native_linker_verbose_mode);
    RUN_TEST(native_linker_strip_symbols);
    RUN_TEST(native_linker_rpaths);
    RUN_TEST(native_linker_library_paths);
}

static void run_native_linker_edge_tests(void) {
    // Edge cases
    RUN_TEST(native_linker_null_checks);
    RUN_TEST(native_linker_empty_strings);
    RUN_TEST(native_linker_many_objects);
    RUN_TEST(native_linker_many_libraries);
}

static void run_native_linker_compatibility_tests(void) {
    // Compatibility
    RUN_TEST(native_linker_all_features_together);
#ifdef __linux__
    RUN_TEST(native_linker_drains_large_success_output);
    RUN_TEST(native_linker_retains_large_output_error_tail);
#endif
}

int main(void) {
    printf("=== Native Linker Integration Tests ===\n\n");
    run_native_linker_basic_tests();
    run_native_linker_feature_tests();
    run_native_linker_configuration_tests();
    run_native_linker_edge_tests();
    run_native_linker_compatibility_tests();
    
    printf("\n=== Results: %d passed, 0 failed ===\n", tests_passed);
    return 0;
}
