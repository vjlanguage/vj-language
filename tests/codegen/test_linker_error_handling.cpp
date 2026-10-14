/**
 * @file test_linker_error_handling.cpp
 * @brief Error handling and edge case tests for native linker
 */

#include "vj/native_codegen.hpp"
#include "vj/linker_diagnostics.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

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

// ============================================================================
// nullptr Safety Tests
// ============================================================================

TEST(null_linker_destroy) {
    // Should not crash
    native_linker_destroy(nullptr);
}

TEST(null_linker_configure) {
    // All these should handle nullptr gracefully
    native_linker_set_output(nullptr, "out");
    native_linker_set_entry(nullptr, "_start");
    native_linker_set_shared(nullptr, true);
    native_linker_set_pie(nullptr, true);
    native_linker_set_static(nullptr, true);
    native_linker_set_verbose(nullptr, true);
    native_linker_set_strip(nullptr, true);
}

TEST(null_linker_add_inputs) {
    native_linker_add_object(nullptr, "test.o");
    native_linker_add_archive(nullptr, "lib.a");
    native_linker_add_shared_lib(nullptr, "c");
    native_linker_add_library_path(nullptr, "/usr/lib");
    native_linker_add_rpath(nullptr, "/usr/lib");
}

TEST(null_linker_features) {
    native_linker_set_lto(nullptr, LTO_MODE_FULL);
    native_linker_set_incremental(nullptr, true);
    native_linker_set_cache_dir(nullptr, ".cache");
    native_linker_set_linker_script(nullptr, "script.ld");
    native_linker_set_gc_sections(nullptr, true);
}

TEST(null_linker_debug) {
    native_linker_set_debug_info(nullptr, DEBUG_INFO_FULL);
    native_linker_set_split_debug(nullptr, true);
    native_linker_set_dwarf_version(nullptr, 4);
}

TEST(null_linker_security) {
    native_linker_set_stack_protector(nullptr, true);
    native_linker_set_relro(nullptr, true);
    native_linker_set_nx(nullptr, true);
    native_linker_set_fortify(nullptr, true);
}

TEST(null_linker_versioning) {
    native_linker_set_current_version(nullptr, "1.0.0");
    native_linker_set_compatibility_version(nullptr, "1.0.0");
    native_linker_set_soname(nullptr, "libtest.so.1");
}

TEST(null_linker_getters) {
    // These should return nullptr/false/default values for nullptr linker
    ASSERT_NULL(native_linker_get_output_path(nullptr));
    ASSERT_FALSE(native_linker_is_shared(nullptr));
    ASSERT_FALSE(native_linker_is_pie(nullptr));
    ASSERT_FALSE(native_linker_is_static(nullptr));
    ASSERT_FALSE(native_linker_is_verbose(nullptr));
    ASSERT_EQ(native_linker_get_lto_mode(nullptr), LTO_MODE_OFF);
}

// ============================================================================
// Invalid Input Tests
// ============================================================================

TEST(empty_output_path) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Empty string should be handled
    native_linker_set_output(linker, "");
    
    native_linker_destroy(linker);
}

TEST(null_output_path) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // nullptr path should be handled
    native_linker_set_output(linker, nullptr);
    
    native_linker_destroy(linker);
}

TEST(empty_object_path) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Empty path should be handled
    native_linker_add_object(linker, "");
    
    native_linker_destroy(linker);
}

TEST(null_object_path) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // nullptr path should be handled
    native_linker_add_object(linker, nullptr);
    
    native_linker_destroy(linker);
}

TEST(empty_library_name) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Empty library name
    native_linker_add_shared_lib(linker, "");
    
    native_linker_destroy(linker);
}

TEST(null_library_name) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // nullptr library name
    native_linker_add_shared_lib(linker, nullptr);
    
    native_linker_destroy(linker);
}

TEST(invalid_dwarf_version) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Invalid DWARF versions should be handled
    native_linker_set_dwarf_version(linker, 0);
    native_linker_set_dwarf_version(linker, -1);
    native_linker_set_dwarf_version(linker, 999);
    
    native_linker_destroy(linker);
}

TEST(very_long_paths) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Very long path (but within reason)
    char long_path[1024];
    memset(long_path, 'a', 1000);
    long_path[1000] = '\0';
    
    native_linker_set_output(linker, long_path);
    native_linker_add_object(linker, long_path);
    
    native_linker_destroy(linker);
}

TEST(special_characters_in_paths) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Special characters
    native_linker_set_output(linker, "test with spaces.out");
    native_linker_add_object(linker, "file-with-dashes.o");
    native_linker_add_object(linker, "file_with_underscores.o");
    native_linker_add_object(linker, "file.with.dots.o");
    
    native_linker_destroy(linker);
}

// ============================================================================
// Conflicting Configuration Tests
// ============================================================================

TEST(conflicting_modes_shared_static) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Set both shared and static (last one should win)
    native_linker_set_shared(linker, true);
    native_linker_set_static(linker, true);
    
    ASSERT_TRUE(native_linker_is_static(linker));
    
    native_linker_destroy(linker);
}

TEST(pie_with_shared) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // PIE with shared library
    native_linker_set_shared(linker, true);
    native_linker_set_pie(linker, true);
    
    native_linker_destroy(linker);
}

TEST(strip_with_debug) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Strip symbols with debug info (conflicting)
    native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    native_linker_set_strip(linker, true);
    
    native_linker_destroy(linker);
}

TEST(lto_mode_changes) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Change LTO mode multiple times
    native_linker_set_lto(linker, LTO_MODE_FULL);
    ASSERT_EQ(native_linker_get_lto_mode(linker), LTO_MODE_FULL);
    
    native_linker_set_lto(linker, LTO_MODE_THIN);
    ASSERT_EQ(native_linker_get_lto_mode(linker), LTO_MODE_THIN);
    
    native_linker_set_lto(linker, LTO_MODE_OFF);
    ASSERT_EQ(native_linker_get_lto_mode(linker), LTO_MODE_OFF);
    
    native_linker_destroy(linker);
}

// ============================================================================
// Resource Limits Tests
// ============================================================================

TEST(many_duplicate_objects) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Add same object many times
    for (int i = 0; i < 100; i++) {
        native_linker_add_object(linker, "duplicate.o");
    }
    
    native_linker_destroy(linker);
}

TEST(many_duplicate_libraries) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Add same library many times
    for (int i = 0; i < 100; i++) {
        native_linker_add_shared_lib(linker, "c");
    }
    
    native_linker_destroy(linker);
}

TEST(many_library_paths) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Add many library paths
    for (int i = 0; i < 50; i++) {
        char path[256];
        snprintf(path, sizeof(path), "/usr/lib%d", i);
        native_linker_add_library_path(linker, path);
    }
    
    native_linker_destroy(linker);
}

TEST(many_rpaths) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Add many rpaths
    for (int i = 0; i < 50; i++) {
        char path[256];
        snprintf(path, sizeof(path), "/opt/lib%d", i);
        native_linker_add_rpath(linker, path);
    }
    
    native_linker_destroy(linker);
}

TEST(configuration_after_add_inputs) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Add inputs first
    native_linker_add_object(linker, "file1.o");
    native_linker_add_object(linker, "file2.o");
    
    // Then configure (should still work)
    native_linker_set_output(linker, "test.out");
    native_linker_set_lto(linker, LTO_MODE_FULL);
    native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    
    native_linker_destroy(linker);
}

// ============================================================================
// Diagnostics Error Tests
// ============================================================================

TEST(linker_error_null_message) {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, nullptr);
    
    // Should handle nullptr message
    ASSERT_NOT_NULL(error);
    
    linker_error_free(error);
}

TEST(linker_error_empty_message) {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "");
    
    // Should handle empty message
    ASSERT_NOT_NULL(error);
    
    linker_error_free(error);
}

TEST(linker_error_null_operations) {
    // Should not crash with nullptr error
    linker_error_add_context(nullptr, nullptr, nullptr, 0);
    linker_error_add_suggestion(nullptr, "suggestion");
    linker_error_add_related(nullptr, "symbol");
    linker_error_free(nullptr);
}

TEST(linker_error_many_contexts) {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "test");
    
    // Add many suggestions
    for (int i = 0; i < 50; i++) {
        char suggestion[256];
        snprintf(suggestion, sizeof(suggestion), "Suggestion %d", i);
        linker_error_add_suggestion(error, suggestion);
    }
    
    linker_error_free(error);
}


// ============================================================================
// State Consistency Tests
// ============================================================================

TEST(multiple_destroys) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_destroy(linker);
    
    // Second destroy on nullptr should be safe (but can't test on freed ptr)
    // This test just ensures single destroy works
}

TEST(mixed_order_configuration) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Configure in random order
    native_linker_set_lto(linker, LTO_MODE_THIN);
    native_linker_add_object(linker, "file1.o");
    native_linker_set_output(linker, "out");
    native_linker_set_debug_info(linker, DEBUG_INFO_LINE);
    native_linker_add_shared_lib(linker, "c");
    native_linker_set_pie(linker, true);
    native_linker_add_library_path(linker, "/usr/lib");
    native_linker_set_verbose(linker, true);
    
    // All settings should be retained
    ASSERT_EQ(native_linker_get_lto_mode(linker), LTO_MODE_THIN);
    ASSERT_STR_EQ(native_linker_get_output_path(linker), "out");
    ASSERT_EQ(native_linker_get_debug_info(linker), DEBUG_INFO_LINE);
    ASSERT_TRUE(native_linker_is_pie(linker));
    ASSERT_TRUE(native_linker_is_verbose(linker));
    
    native_linker_destroy(linker);
}

TEST(toggle_boolean_options) {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Toggle options multiple times
    native_linker_set_verbose(linker, true);
    ASSERT_TRUE(native_linker_is_verbose(linker));
    
    native_linker_set_verbose(linker, false);
    ASSERT_FALSE(native_linker_is_verbose(linker));
    
    native_linker_set_verbose(linker, true);
    ASSERT_TRUE(native_linker_is_verbose(linker));
    
    native_linker_destroy(linker);
}

// ============================================================================
// Test Runner
// ============================================================================

static void run_linker_null_tests(void) {
    // nullptr safety
    printf("nullptr Safety Tests:\n");
    RUN_TEST(null_linker_destroy);
    RUN_TEST(null_linker_configure);
    RUN_TEST(null_linker_add_inputs);
    RUN_TEST(null_linker_features);
    RUN_TEST(null_linker_debug);
    RUN_TEST(null_linker_security);
    RUN_TEST(null_linker_versioning);
    RUN_TEST(null_linker_getters);
}

static void run_linker_input_tests(void) {
    // Invalid inputs
    printf("\nInvalid Input Tests:\n");
    RUN_TEST(empty_output_path);
    RUN_TEST(null_output_path);
    RUN_TEST(empty_object_path);
    RUN_TEST(null_object_path);
    RUN_TEST(empty_library_name);
    RUN_TEST(null_library_name);
    RUN_TEST(invalid_dwarf_version);
    RUN_TEST(very_long_paths);
    RUN_TEST(special_characters_in_paths);
}

static void run_linker_configuration_tests(void) {
    // Conflicting configurations
    printf("\nConflicting Configuration Tests:\n");
    RUN_TEST(conflicting_modes_shared_static);
    RUN_TEST(pie_with_shared);
    RUN_TEST(strip_with_debug);
    RUN_TEST(lto_mode_changes);
}

static void run_linker_resource_tests(void) {
    // Resource limits
    printf("\nResource Limit Tests:\n");
    RUN_TEST(many_duplicate_objects);
    RUN_TEST(many_duplicate_libraries);
    RUN_TEST(many_library_paths);
    RUN_TEST(many_rpaths);
    RUN_TEST(configuration_after_add_inputs);
}

static void run_linker_diagnostic_tests(void) {
    // Diagnostics errors
    printf("\nDiagnostics Error Tests:\n");
    RUN_TEST(linker_error_null_message);
    RUN_TEST(linker_error_empty_message);
    RUN_TEST(linker_error_null_operations);
    RUN_TEST(linker_error_many_contexts);
}

static void run_linker_state_tests(void) {
    // State consistency
    printf("\nState Consistency Tests:\n");
    RUN_TEST(multiple_destroys);
    RUN_TEST(mixed_order_configuration);
    RUN_TEST(toggle_boolean_options);
}

int main(void) {
    printf("=== Linker Error Handling & Edge Case Tests ===\n\n");
    run_linker_null_tests();
    run_linker_input_tests();
    run_linker_configuration_tests();
    run_linker_resource_tests();
    run_linker_diagnostic_tests();
    run_linker_state_tests();
    
    printf("\n=== Results: %d passed, 0 failed ===\n", tests_passed);
    return 0;
}
