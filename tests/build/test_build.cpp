/**
 * @file test_build.cpp
 * @brief Tests for VJ Language Build System
 */

#include "vj/arena.hpp"
#include <cstdint>
#include "vj/build.hpp"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <unistd.h>


// ============================================================================
// Test Macros
// ============================================================================

#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        printf("FAILED\n  Assertion failed: %s\n  At line %d: %s\n", \
               #cond, __LINE__, msg); \
        return 1; \
    } \
} while(0)

// ============================================================================
// Test Helpers
// ============================================================================

static Arena* test_arena = nullptr;

static void setup(void) {
    test_arena = arena_create(static_cast<size_t>(64) * 1024);
}

static void teardown(void) {
    if (test_arena) {
        arena_destroy(test_arena);
        test_arena = nullptr;
    }
}

// ============================================================================
// Compiler Options Tests
// ============================================================================

static int test_compiler_options_default(void) {
    printf("  Testing compiler_options_default... ");

    VJCompilerOptions const opts = compiler_options_default();

    ASSERT(opts.opt_level == OPT_NONE, "Default opt level should be NONE");
    ASSERT(opts.debug_info == false, "Default debug_info should be false");
    ASSERT(opts.enable_assertions == true, "Default assertions should be enabled");
    ASSERT(opts.inline_functions == false, "Default inlining should be false");
    
    printf("PASSED\n");
    return 0;
}

static int test_compiler_options_debug(void) {
    printf("  Testing compiler_options_debug... ");

    VJCompilerOptions const opts = compiler_options_debug();

    ASSERT(opts.debug_info == true, "Debug info should be enabled");
    ASSERT(opts.enable_assertions == true, "Assertions should be enabled in debug");
    
    printf("PASSED\n");
    return 0;
}

static int test_compiler_options_release(void) {
    printf("  Testing compiler_options_release... ");

    VJCompilerOptions const opts = compiler_options_release();

    ASSERT(opts.opt_level == OPT_STANDARD, "Release should use standard optimization");
    ASSERT(opts.debug_info == false, "Debug info should be disabled in release");
    ASSERT(opts.enable_assertions == false, "Assertions should be disabled in release");
    ASSERT(opts.inline_functions == true, "Inlining should be enabled in release");
    ASSERT(opts.dead_code_elimination == true, "DCE should be enabled in release");
    ASSERT(opts.constant_folding == true, "Constant folding should be enabled");
    
    printf("PASSED\n");
    return 0;
}

static int test_linker_options_default(void) {
    printf("  Testing vj_linker_options_default... ");

    VJLinkerOptions const opts = vj_linker_options_default();

    ASSERT(opts.entry_point != nullptr, "Entry point should be set");
    ASSERT(strcmp(opts.entry_point, "main") == 0, "Default entry point should be 'main'");
    ASSERT(opts.strip_symbols == false, "Strip symbols should be false by default");
    ASSERT(opts.position_independent == true, "PIC should be enabled by default");
    
    printf("PASSED\n");
    return 0;
}

// ============================================================================
// Build Target Tests
// ============================================================================

static int test_build_target_create(void) {
    printf("  Testing build_target_create... ");
    setup();

    VJBuildTarget const* target = build_target_create(test_arena, "test", BUILD_TARGET_DEBUG);
    ASSERT(target != nullptr, "Target should be created");
    ASSERT(strcmp(target->name, "test") == 0, "Target name should match");
    ASSERT(target->type == BUILD_TARGET_DEBUG, "Target type should match");
    ASSERT(target->output_type == OUTPUT_EXECUTABLE, "Default output should be executable");
    
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_target_create_null(void) {
    printf("  Testing build_target_create_null... ");

    VJBuildTarget const* target1 = build_target_create(nullptr, "test", BUILD_TARGET_DEBUG);
    ASSERT(target1 == nullptr, "Should return nullptr for nullptr arena");
    
    setup();
    VJBuildTarget const* target2 = build_target_create(test_arena, nullptr, BUILD_TARGET_DEBUG);
    ASSERT(target2 == nullptr, "Should return nullptr for nullptr name");
    teardown();
    
    printf("PASSED\n");
    return 0;
}

static int test_build_target_types(void) {
    printf("  Testing build_target_types... ");
    setup();

    VJBuildTarget const* debug = build_target_create(test_arena, "debug", BUILD_TARGET_DEBUG);
    ASSERT(debug != nullptr, "Debug target should be created");
    ASSERT(debug->compiler.debug_info == true, "Debug target should have debug info");

    VJBuildTarget const* release = build_target_create(test_arena, "release", BUILD_TARGET_RELEASE);
    ASSERT(release != nullptr, "Release target should be created");
    ASSERT(release->compiler.opt_level == OPT_STANDARD, "Release should have optimization");
    ASSERT(release->linker.strip_symbols == true, "Release should strip symbols");

    VJBuildTarget const* profile = build_target_create(test_arena, "profile", BUILD_TARGET_PROFILE);
    ASSERT(profile != nullptr, "Profile target should be created");
    ASSERT(profile->compiler.opt_level == OPT_BASIC, "Profile should have basic optimization");
    
    teardown();
    printf("PASSED\n");
    return 0;
}

// ============================================================================
// Build Configuration Tests
// ============================================================================

static int test_build_config_default(void) {
    printf("  Testing build_config_default... ");
    setup();

    VJBuildConfig const* config = build_config_default(test_arena, "myproject");
    ASSERT(config != nullptr, "Config should be created");
    ASSERT(strcmp(config->project_name, "myproject") == 0, "Project name should match");
    ASSERT(config->source_dir != nullptr, "Source dir should be set");
    ASSERT(config->build_dir != nullptr, "Build dir should be set");
    ASSERT(config->target_count >= 1, "Should have at least one target");
    ASSERT(config->default_target != nullptr, "Should have default target");
    ASSERT(config->incremental == true, "Incremental should be enabled by default");
    
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_config_null(void) {
    printf("  Testing build_config_null... ");

    VJBuildConfig const* config = build_config_default(nullptr, "test");
    ASSERT(config == nullptr, "Should return nullptr for nullptr arena");
    
    printf("PASSED\n");
    return 0;
}

static int test_build_config_get_target(void) {
    printf("  Testing build_config_get_target... ");
    setup();
    
    VJBuildConfig* config = build_config_default(test_arena, "test");
    ASSERT(config != nullptr, "Config should be created");

    VJBuildTarget const* debug = build_config_get_target(config, "debug");
    ASSERT(debug != nullptr, "Should find debug target");

    VJBuildTarget const* release = build_config_get_target(config, "release");
    ASSERT(release != nullptr, "Should find release target");

    VJBuildTarget const* nonexistent = build_config_get_target(config, "nonexistent");
    ASSERT(nonexistent == nullptr, "Should return nullptr for non-existent target");

    VJBuildTarget const* null_name = build_config_get_target(config, nullptr);
    ASSERT(null_name == nullptr, "Should return nullptr for nullptr name");
    
    teardown();
    printf("PASSED\n");
    return 0;
}

// ============================================================================
// Build Cache Tests
// ============================================================================

static int test_build_cache_create(void) {
    printf("  Testing build_cache_create... ");
    setup();
    
    VJBuildCache* cache = build_cache_create(test_arena, ".vj-cache");
    ASSERT(cache != nullptr, "Cache should be created");
    ASSERT(cache->cache_dir != nullptr, "Cache dir should be set");
    ASSERT(cache->entries != nullptr, "Entries hashtable should be created");
    ASSERT(cache->dirty == false, "Cache should not be dirty initially");
    
    build_cache_free(cache);
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_cache_null(void) {
    printf("  Testing build_cache_null... ");

    VJBuildCache const* cache1 = build_cache_create(nullptr, ".cache");
    ASSERT(cache1 == nullptr, "Should return nullptr for nullptr arena");
    
    setup();
    VJBuildCache const* cache2 = build_cache_create(test_arena, nullptr);
    ASSERT(cache2 == nullptr, "Should return nullptr for nullptr cache_dir");
    teardown();
    
    printf("PASSED\n");
    return 0;
}

static int test_build_cache_needs_rebuild(void) {
    printf("  Testing build_cache_needs_rebuild... ");
    setup();
    
    VJBuildCache* cache = build_cache_create(test_arena, ".vj-cache");
    ASSERT(cache != nullptr, "Cache should be created");
    
    // New file always needs rebuild
    bool needs = build_cache_needs_rebuild(cache, "src/main.vj", 12345, nullptr, 0, nullptr);
    ASSERT(needs == true, "New file should need rebuild");
    
    // nullptr cache should need rebuild
    needs = build_cache_needs_rebuild(nullptr, "src/main.vj", 12345, nullptr, 0, nullptr);
    ASSERT(needs == true, "nullptr cache should need rebuild");
    
    build_cache_free(cache);
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_cache_clear(void) {
    printf("  Testing build_cache_clear... ");
    setup();
    
    VJBuildCache* cache = build_cache_create(test_arena, ".vj-cache");
    ASSERT(cache != nullptr, "Cache should be created");
    
    build_cache_clear(cache);
    ASSERT(cache->dirty == true, "Cache should be dirty after clear");
    
    // Clearing nullptr should not crash
    build_cache_clear(nullptr);
    
    build_cache_free(cache);
    teardown();
    printf("PASSED\n");
    return 0;
}

// ============================================================================
// Build Graph Tests
// ============================================================================

static int test_build_graph_create(void) {
    printf("  Testing build_graph_create... ");
    setup();
    
    VJBuildGraph* graph = build_graph_create(test_arena);
    ASSERT(graph != nullptr, "Graph should be created");
    ASSERT(graph->task_count == 0, "Initial task count should be 0");
    ASSERT(graph->completed_count == 0, "Initial completed count should be 0");
    
    build_graph_free(graph);
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_graph_null(void) {
    printf("  Testing build_graph_null... ");

    VJBuildGraph const* graph = build_graph_create(nullptr);
    ASSERT(graph == nullptr, "Should return nullptr for nullptr arena");
    
    // These should not crash with nullptr
    build_graph_add_dependency(nullptr, nullptr);
    build_graph_sort(nullptr);
    build_graph_next_ready(nullptr);
    build_graph_task_complete(nullptr, nullptr, true);
    build_graph_free(nullptr);
    
    printf("PASSED\n");
    return 0;
}

// ============================================================================
// Build System Tests
// ============================================================================

static int test_build_system_create(void) {
    printf("  Testing build_system_create... ");
    setup();
    
    VJBuildConfig* config = build_config_default(test_arena, "test");
    ASSERT(config != nullptr, "Config should be created");
    
    VJBuildSystem* bs = build_system_create(test_arena, config);
    ASSERT(bs != nullptr, "Build system should be created");
    ASSERT(bs->arena == test_arena, "Arena should be set");
    ASSERT(bs->config == config, "Config should be set");
    ASSERT(bs->cache != nullptr, "Cache should be created");
    ASSERT(bs->graph != nullptr, "Graph should be created");
    ASSERT(bs->building == false, "Should not be building initially");
    
    build_system_free(bs);
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_system_null(void) {
    printf("  Testing build_system_null... ");

    VJBuildSystem const* bs1 = build_system_create(nullptr, nullptr);
    ASSERT(bs1 == nullptr, "Should return nullptr for nullptr args");
    
    setup();
    VJBuildConfig* config = build_config_default(test_arena, "test");

    VJBuildSystem const* bs2 = build_system_create(nullptr, config);
    ASSERT(bs2 == nullptr, "Should return nullptr for nullptr arena");

    VJBuildSystem const* bs3 = build_system_create(test_arena, nullptr);
    ASSERT(bs3 == nullptr, "Should return nullptr for nullptr config");
    
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_system_build(void) {
    printf("  Testing build_system_build... ");
    setup();
    
    // Use an isolated temp directory so we don't pick up .vj files
    // from the source tree that may use unsupported syntax (e.g. extends)
    const char* tmp_src = "/tmp/vj_test_build_src";
    build_mkdir_p(tmp_src);
    
    VJBuildConfig* config = build_config_default(test_arena, "test");
    config->source_dir = tmp_src;
    VJBuildSystem* bs = build_system_create(test_arena, config);
    ASSERT(bs != nullptr, "Build system should be created");

    VJBuildResult const* result = build_system_build(bs, "debug");
    ASSERT(result != nullptr, "Result should be returned");
    ASSERT(result->success == true, "Build should succeed");
    
    result = build_system_build(bs, nullptr);  // Use default target
    ASSERT(result != nullptr, "Result should be returned for default target");
    
    build_system_free(bs);
    // Clean up temp directory
    rmdir(tmp_src);
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_system_clean(void) {
    printf("  Testing build_system_clean... ");
    setup();
    
    VJBuildConfig* config = build_config_default(test_arena, "test");
    VJBuildSystem* bs = build_system_create(test_arena, config);
    
    bool cleaned = build_system_clean(bs, "debug");
    ASSERT(cleaned == true, "Clean should succeed");
    
    cleaned = build_system_clean(bs, "nonexistent");
    ASSERT(cleaned == false, "Clean should fail for non-existent target");
    
    cleaned = build_system_clean(nullptr, "debug");
    ASSERT(cleaned == false, "Clean should fail for nullptr system");
    
    build_system_free(bs);
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_system_jobs(void) {
    printf("  Testing build_system_jobs... ");
    setup();
    
    VJBuildConfig* config = build_config_default(test_arena, "test");
    VJBuildSystem* bs = build_system_create(test_arena, config);
    
    build_system_set_jobs(bs, 4);
    ASSERT(bs->worker_count == 4, "Worker count should be 4");
    
    build_system_set_jobs(bs, 0);
    ASSERT(bs->worker_count == 1, "Worker count should be at least 1");

    int const optimal = build_system_optimal_jobs();
    ASSERT(optimal >= 1, "Optimal jobs should be at least 1");
    
    build_system_free(bs);
    teardown();
    printf("PASSED\n");
    return 0;
}

// ============================================================================
// Utility Function Tests
// ============================================================================

static int test_build_hash_string(void) {
    printf("  Testing build_hash_string... ");

    uint64_t const hash1 = build_hash_string("hello", 5);
    uint64_t const hash2 = build_hash_string("hello", 5);
    uint64_t const hash3 = build_hash_string("world", 5);

    ASSERT(hash1 == hash2, "Same strings should have same hash");
    ASSERT(hash1 != hash3, "Different strings should have different hash");
    ASSERT(build_hash_string(nullptr, 0) == 0, "nullptr string should return 0");
    
    printf("PASSED\n");
    return 0;
}

static int test_build_file_exists(void) {
    printf("  Testing build_file_exists... ");
    
    // Current executable should exist
    bool exists = build_file_exists("/");
    ASSERT(exists == true, "Root directory should exist");
    
    exists = build_file_exists("/nonexistent_file_12345");
    ASSERT(exists == false, "Non-existent file should not exist");
    
    exists = build_file_exists(nullptr);
    ASSERT(exists == false, "nullptr path should return false");
    
    printf("PASSED\n");
    return 0;
}

static int test_build_get_cpu_count(void) {
    printf("  Testing build_get_cpu_count... ");

    int const cpus = build_get_cpu_count();
    ASSERT(cpus >= 1, "CPU count should be at least 1");
    
    printf("PASSED (detected %d CPUs)\n", cpus);
    return 0;
}

static int test_build_mkdir_p(void) {
    printf("  Testing build_mkdir_p... ");
    
    // Test with nullptr
    bool result = build_mkdir_p(nullptr);
    ASSERT(result == false, "Should return false for nullptr");
    
    // Test creating nested directory in /tmp
    result = build_mkdir_p("/tmp/vj_test_build/nested/dir");
    ASSERT(result == true, "Should create nested directory");
    ASSERT(build_file_exists("/tmp/vj_test_build/nested/dir") == true, "Directory should exist");
    
    // Clean up
    rmdir("/tmp/vj_test_build/nested/dir");
    rmdir("/tmp/vj_test_build/nested");
    rmdir("/tmp/vj_test_build");
    
    printf("PASSED\n");
    return 0;
}

// ============================================================================
// Build Script Tests
// ============================================================================

static int test_build_script_create(void) {
    printf("  Testing build_script_create... ");
    setup();

    VJBuildScript const* script =
        build_script_create(test_arena, "prebuild", "./prebuild.sh", SCRIPT_SHELL);
    ASSERT(script != nullptr, "Script should be created");
    ASSERT(strcmp(script->name, "prebuild") == 0, "Script name should match");
    ASSERT(strcmp(script->path, "./prebuild.sh") == 0, "Script path should match");
    ASSERT(script->type == SCRIPT_SHELL, "Script type should match");
    
    teardown();
    printf("PASSED\n");
    return 0;
}

static int test_build_script_null(void) {
    printf("  Testing build_script_null... ");

    VJBuildScript const* script1 = build_script_create(nullptr, "test", "path", SCRIPT_SHELL);
    ASSERT(script1 == nullptr, "Should return nullptr for nullptr arena");
    
    setup();
    VJBuildScript const* script2 = build_script_create(test_arena, nullptr, "path", SCRIPT_SHELL);
    ASSERT(script2 == nullptr, "Should return nullptr for nullptr name");

    VJBuildScript const* script3 = build_script_create(test_arena, "test", nullptr, SCRIPT_SHELL);
    ASSERT(script3 == nullptr, "Should return nullptr for nullptr path");
    teardown();
    
    printf("PASSED\n");
    return 0;
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("=== Build System Tests ===\n\n");
    
    int failed = 0;
    
    printf("Compiler Options Tests:\n");
    failed += test_compiler_options_default();
    failed += test_compiler_options_debug();
    failed += test_compiler_options_release();
    failed += test_linker_options_default();
    
    printf("\nBuild Target Tests:\n");
    failed += test_build_target_create();
    failed += test_build_target_create_null();
    failed += test_build_target_types();
    
    printf("\nBuild Configuration Tests:\n");
    failed += test_build_config_default();
    failed += test_build_config_null();
    failed += test_build_config_get_target();
    
    printf("\nBuild Cache Tests:\n");
    failed += test_build_cache_create();
    failed += test_build_cache_null();
    failed += test_build_cache_needs_rebuild();
    failed += test_build_cache_clear();
    
    printf("\nBuild Graph Tests:\n");
    failed += test_build_graph_create();
    failed += test_build_graph_null();
    
    printf("\nBuild System Tests:\n");
    failed += test_build_system_create();
    failed += test_build_system_null();
    failed += test_build_system_build();
    failed += test_build_system_clean();
    failed += test_build_system_jobs();
    
    printf("\nUtility Function Tests:\n");
    failed += test_build_hash_string();
    failed += test_build_file_exists();
    failed += test_build_get_cpu_count();
    failed += test_build_mkdir_p();
    
    printf("\nBuild Script Tests:\n");
    failed += test_build_script_create();
    failed += test_build_script_null();
    
    printf("\n=== Results: %d/%d tests passed ===\n",
           27 - failed, 27);
    
    return failed;
}
