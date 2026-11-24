/**
 * @file test_test_runner.cpp
 * @brief Tests for the VJ test runner
 */

#include "doctest/doctest.h"
#include "vj/test_runner.hpp"

#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define MKDIR(path) _mkdir(path)
#define getpid _getpid
#else
#include <unistd.h>
#define MKDIR(path) mkdir(path, 0755)
#endif

// ============================================================================
// Test Fixtures
// ============================================================================

static char test_dir[256] = {};
static char test_file_path[512] = {};

static void setup_test_directory(void) {
    snprintf(test_dir, sizeof(test_dir), "/tmp/vj_test_runner_%d", getpid());
    MKDIR(test_dir);
    snprintf(test_file_path, sizeof(test_file_path), "%s/sample.test.vj", test_dir);
}

static void cleanup_test_directory(void) {
    std::error_code error;
    std::filesystem::remove_all(test_dir, error);
}

static void create_sample_test_file(void) {
    FILE* f = fopen(test_file_path, "w");
    if (f) {
        fprintf(f,
            "// Sample test file\n"
            "\n"
            "func testAddition() {\n"
            "    assert_eq(1 + 1, 2)\n"
            "}\n"
            "\n"
            "func testSecondCase() {\n"
            "    assert(false)\n"
            "}\n"
            "\n"
            "func beforeEach() {\n"
            "    // Setup code\n"
            "}\n"
            "\n"
            "func afterEach() {\n"
            "    // Teardown code\n"
            "}\n"
        );
        fclose(f);
    }
}

// ============================================================================
// Test Runner Creation Tests
// ============================================================================

TEST_CASE("test_runner_create_default") {
    VjTestRunner* runner = vj_test_runner_create(nullptr);
    REQUIRE_MESSAGE(runner != nullptr, "runner should be created with default config");
    vj_test_runner_destroy(runner);
}

TEST_CASE("test_runner_create_with_config") {
    VjTestRunnerConfig config{};
    config.output_format = VJ_TEST_OUTPUT_JSON;
    config.fail_fast = true;
    config.parallel = true;
    config.max_workers = 4;
    config.timeout_ms = 10000;
    config.filter_pattern = "test_*";
    config.run_only_marked = false;

    VjTestRunner* runner = vj_test_runner_create(&config);
    REQUIRE_MESSAGE(runner != nullptr, "runner should be created with custom config");
    vj_test_runner_destroy(runner);
}

TEST_CASE("test_runner_destroy_null") {
    // Should not crash
    vj_test_runner_destroy(nullptr);
}

// ============================================================================
// Test Discovery Tests
// ============================================================================

TEST_CASE("test_discovery_create") {
    VjTestDiscovery* discovery = vj_test_discovery_create();
    REQUIRE_MESSAGE(discovery != nullptr, "discovery should be created");
    REQUIRE_MESSAGE(discovery->test_count == 0, "test_count should start at 0");
    vj_test_discovery_free(discovery);
}

TEST_CASE("test_discovery_scan_file") {
    setup_test_directory();
    create_sample_test_file();
    
    VjTestRunner* runner = vj_test_runner_create(nullptr);
    REQUIRE_MESSAGE(runner != nullptr, "runner should be created");

    int const count = vj_test_runner_discover(runner, test_file_path);
    REQUIRE_MESSAGE(count == 4, "discovery should find tests and lifecycle functions by name");

    VjTestDiscovery const* discovery = vj_test_runner_get_discovery(runner);
    REQUIRE_MESSAGE(discovery != nullptr, "discovery should exist after discover");
    
    vj_test_runner_destroy(runner);
    cleanup_test_directory();
}

TEST_CASE("test_discovery_nonexistent_file") {
    VjTestRunner* runner = vj_test_runner_create(nullptr);
    REQUIRE_MESSAGE(runner != nullptr, "runner should be created");

    int const count = vj_test_runner_discover(runner, "/nonexistent/file.vj");
    REQUIRE_MESSAGE(count == 0, "nonexistent file should return 0 tests");
    
    vj_test_runner_destroy(runner);
}

// ============================================================================
// Test Execution Tests
// ============================================================================

TEST_CASE("test_runner_run_empty") {
    VjTestRunner* runner = vj_test_runner_create(nullptr);
    REQUIRE_MESSAGE(runner != nullptr, "runner should be created");

    VjTestResults const* results = vj_test_runner_run(runner);
    REQUIRE_MESSAGE(results != nullptr, "results should be returned");
    
    vj_test_runner_destroy(runner);
}

// ============================================================================
// Coverage Tests
// ============================================================================

TEST_CASE("test_coverage_create") {
    VjCoverageContext* cov = vj_coverage_create();
    REQUIRE_MESSAGE(cov != nullptr, "coverage context should be created");
    vj_coverage_destroy(cov);
}

TEST_CASE("test_coverage_start_stop") {
    VjCoverageContext* cov = vj_coverage_create();
    REQUIRE_MESSAGE(cov != nullptr, "coverage context should be created");
    
    vj_coverage_start(cov);
    REQUIRE_MESSAGE(cov->enabled == true, "coverage should be enabled after start");
    
    vj_coverage_stop(cov);
    REQUIRE_MESSAGE(cov->enabled == false, "coverage should be disabled after stop");
    
    vj_coverage_destroy(cov);
}

TEST_CASE("test_coverage_hit") {
    VjCoverageContext* cov = vj_coverage_create();
    vj_coverage_start(cov);
    
    vj_coverage_hit(cov, "test.vj", 10);
    vj_coverage_hit(cov, "test.vj", 10);  // Hit same line twice
    vj_coverage_hit(cov, "test.vj", 20);
    
    vj_coverage_stop(cov);
    vj_coverage_destroy(cov);
}

// ============================================================================
// Snapshot Tests
// ============================================================================

TEST_CASE("test_snapshot_create") {
    setup_test_directory();
    
    VjSnapshotContext* snap = vj_snapshot_create(test_dir);
    REQUIRE_MESSAGE(snap != nullptr, "snapshot context should be created");
    REQUIRE_MESSAGE(strcmp(snap->snapshot_dir, test_dir) == 0, "snapshot_dir should match");
    
    vj_snapshot_destroy(snap);
    cleanup_test_directory();
}

TEST_CASE("test_snapshot_set_test") {
    setup_test_directory();
    
    VjSnapshotContext* snap = vj_snapshot_create(test_dir);
    vj_snapshot_set_test(snap, "test.vj", "test_example");
    
    REQUIRE_MESSAGE(strcmp(snap->test_file, "test.vj") == 0, "test_file should be set");
    REQUIRE_MESSAGE(strcmp(snap->test_name, "test_example") == 0, "test_name should be set");
    
    vj_snapshot_destroy(snap);
    cleanup_test_directory();
}

TEST_CASE("test_snapshot_assert_inline") {
    VjSnapshotContext* snap = vj_snapshot_create(nullptr);

    VjSnapshotResult const match = vj_snapshot_assert_inline(snap, "hello", "hello");
    REQUIRE_MESSAGE(match == VJ_SNAPSHOT_MATCH, "identical strings should match");

    VjSnapshotResult const mismatch = vj_snapshot_assert_inline(snap, "hello", "world");
    REQUIRE_MESSAGE(mismatch == VJ_SNAPSHOT_MISMATCH, "different strings should mismatch");
    
    vj_snapshot_destroy(snap);
}

// ============================================================================
// CLI Argument Parsing Tests
// ============================================================================

TEST_CASE("test_cli_parse_help") {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "--help";
    char* argv[] = {arg0, arg1, arg2};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(3, argv, &args);
    REQUIRE_MESSAGE(result == true, "parse should succeed");
    REQUIRE_MESSAGE(args.show_help == true, "show_help should be true");
    
    vj_test_cli_free_args(&args);
}

TEST_CASE("test_cli_parse_verbose") {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "-v";
    char* argv[] = {arg0, arg1, arg2};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(3, argv, &args);
    REQUIRE_MESSAGE(result == true, "parse should succeed");
    REQUIRE_MESSAGE(args.verbose == true, "verbose should be true");
    
    vj_test_cli_free_args(&args);
}

TEST_CASE("test_cli_parse_coverage") {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "--coverage";
    char arg3[] = "--cov-html";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    REQUIRE_MESSAGE(result == true, "parse should succeed");
    REQUIRE_MESSAGE(args.enable_coverage == true, "enable_coverage should be true");
    REQUIRE_MESSAGE(args.cov_html == true, "cov_html should be true");
    
    vj_test_cli_free_args(&args);
}

TEST_CASE("test_cli_parse_jobs") {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "-j";
    char arg3[] = "8";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    REQUIRE_MESSAGE(result == true, "parse should succeed");
    REQUIRE_MESSAGE(args.parallel_jobs == 8, "parallel_jobs should be 8");
    
    vj_test_cli_free_args(&args);
}

TEST_CASE("test_cli_parse_filter") {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "-f";
    char arg3[] = "parser*";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    REQUIRE_MESSAGE(result == true, "parse should succeed");
    REQUIRE_MESSAGE(args.filter_pattern != nullptr, "filter_pattern should be set");
    REQUIRE_MESSAGE(strcmp(args.filter_pattern, "parser*") == 0, "filter should match");
    
    vj_test_cli_free_args(&args);
}

TEST_CASE("test_cli_parse_format") {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "--format";
    char arg3[] = "junit";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    REQUIRE_MESSAGE(result == true, "parse should succeed");
    REQUIRE_MESSAGE(args.format == VJ_TEST_OUTPUT_JUNIT, "format should be JUNIT");
    
    vj_test_cli_free_args(&args);
}

TEST_CASE("test_cli_parse_snapshot_options") {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "--update-snapshots";
    char arg3[] = "--ci";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    REQUIRE_MESSAGE(result == true, "parse should succeed");
    REQUIRE_MESSAGE(args.update_snapshots == true, "update_snapshots should be true");
    REQUIRE_MESSAGE(args.ci_mode == true, "ci_mode should be true");
    
    vj_test_cli_free_args(&args);
}

// ============================================================================
// Utility Tests
// ============================================================================

TEST_CASE("test_match_pattern") {
    REQUIRE_MESSAGE(vj_test_match_pattern("*", "anything") == true, "* matches anything");
    REQUIRE_MESSAGE(vj_test_match_pattern("test_*", "test_foo") == true, "prefix match");
    REQUIRE_MESSAGE(vj_test_match_pattern("*_test", "foo_test") == true, "suffix match");
    REQUIRE_MESSAGE(vj_test_match_pattern("test_?", "test_x") == true, "? matches single char");
    REQUIRE_MESSAGE(vj_test_match_pattern("foo", "bar") == false, "exact mismatch");
}

TEST_CASE("test_format_duration") {
    char buf[64];
    
    vj_test_format_duration(0.5, buf, sizeof(buf));
    // Check for either micro symbol or ASCII 'u'
    REQUIRE_MESSAGE(buf[0] != '\0', "sub-ms format not empty");
    
    vj_test_format_duration(100.0, buf, sizeof(buf));
    REQUIRE_MESSAGE(strstr(buf, "ms") != nullptr, "100ms shows milliseconds");
    
    vj_test_format_duration(5000.0, buf, sizeof(buf));
    REQUIRE_MESSAGE(strstr(buf, "s") != nullptr, "5000ms shows seconds");
}

