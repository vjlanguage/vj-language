/**
 * @file test_test_runner.cpp
 * @brief Tests for the VJ test runner
 */

#include "test.h"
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

static void test_runner_create_default(void) {
    VjTestRunner* runner = vj_test_runner_create(nullptr);
    TEST_ASSERT(runner != nullptr, "runner should be created with default config");
    vj_test_runner_destroy(runner);
}

static void test_runner_create_with_config(void) {
    VjTestRunnerConfig config{};
    config.output_format = VJ_TEST_OUTPUT_JSON;
    config.fail_fast = true;
    config.parallel = true;
    config.max_workers = 4;
    config.timeout_ms = 10000;
    config.filter_pattern = "test_*";
    config.run_only_marked = false;

    VjTestRunner* runner = vj_test_runner_create(&config);
    TEST_ASSERT(runner != nullptr, "runner should be created with custom config");
    vj_test_runner_destroy(runner);
}

static void test_runner_destroy_null(void) {
    // Should not crash
    vj_test_runner_destroy(nullptr);
}

// ============================================================================
// Test Discovery Tests
// ============================================================================

static void test_discovery_create(void) {
    VjTestDiscovery* discovery = vj_test_discovery_create();
    TEST_ASSERT(discovery != nullptr, "discovery should be created");
    TEST_ASSERT(discovery->test_count == 0, "test_count should start at 0");
    vj_test_discovery_free(discovery);
}

static void test_discovery_scan_file(void) {
    setup_test_directory();
    create_sample_test_file();
    
    VjTestRunner* runner = vj_test_runner_create(nullptr);
    TEST_ASSERT(runner != nullptr, "runner should be created");

    int const count = vj_test_runner_discover(runner, test_file_path);
    TEST_ASSERT(count == 4, "discovery should find tests and lifecycle functions by name");

    VjTestDiscovery const* discovery = vj_test_runner_get_discovery(runner);
    TEST_ASSERT(discovery != nullptr, "discovery should exist after discover");
    
    vj_test_runner_destroy(runner);
    cleanup_test_directory();
}

static void test_discovery_nonexistent_file(void) {
    VjTestRunner* runner = vj_test_runner_create(nullptr);
    TEST_ASSERT(runner != nullptr, "runner should be created");

    int const count = vj_test_runner_discover(runner, "/nonexistent/file.vj");
    TEST_ASSERT(count == 0, "nonexistent file should return 0 tests");
    
    vj_test_runner_destroy(runner);
}

// ============================================================================
// Test Execution Tests
// ============================================================================

static void test_runner_run_empty(void) {
    VjTestRunner* runner = vj_test_runner_create(nullptr);
    TEST_ASSERT(runner != nullptr, "runner should be created");

    VjTestResults const* results = vj_test_runner_run(runner);
    TEST_ASSERT(results != nullptr, "results should be returned");
    
    vj_test_runner_destroy(runner);
}

// ============================================================================
// Coverage Tests
// ============================================================================

static void test_coverage_create(void) {
    VjCoverageContext* cov = vj_coverage_create();
    TEST_ASSERT(cov != nullptr, "coverage context should be created");
    vj_coverage_destroy(cov);
}

static void test_coverage_start_stop(void) {
    VjCoverageContext* cov = vj_coverage_create();
    TEST_ASSERT(cov != nullptr, "coverage context should be created");
    
    vj_coverage_start(cov);
    TEST_ASSERT(cov->enabled == true, "coverage should be enabled after start");
    
    vj_coverage_stop(cov);
    TEST_ASSERT(cov->enabled == false, "coverage should be disabled after stop");
    
    vj_coverage_destroy(cov);
}

static void test_coverage_hit(void) {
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

static void test_snapshot_create(void) {
    setup_test_directory();
    
    VjSnapshotContext* snap = vj_snapshot_create(test_dir);
    TEST_ASSERT(snap != nullptr, "snapshot context should be created");
    TEST_ASSERT(strcmp(snap->snapshot_dir, test_dir) == 0, "snapshot_dir should match");
    
    vj_snapshot_destroy(snap);
    cleanup_test_directory();
}

static void test_snapshot_set_test(void) {
    setup_test_directory();
    
    VjSnapshotContext* snap = vj_snapshot_create(test_dir);
    vj_snapshot_set_test(snap, "test.vj", "test_example");
    
    TEST_ASSERT(strcmp(snap->test_file, "test.vj") == 0, "test_file should be set");
    TEST_ASSERT(strcmp(snap->test_name, "test_example") == 0, "test_name should be set");
    
    vj_snapshot_destroy(snap);
    cleanup_test_directory();
}

static void test_snapshot_assert_inline(void) {
    VjSnapshotContext* snap = vj_snapshot_create(nullptr);

    VjSnapshotResult const match = vj_snapshot_assert_inline(snap, "hello", "hello");
    TEST_ASSERT(match == VJ_SNAPSHOT_MATCH, "identical strings should match");

    VjSnapshotResult const mismatch = vj_snapshot_assert_inline(snap, "hello", "world");
    TEST_ASSERT(mismatch == VJ_SNAPSHOT_MISMATCH, "different strings should mismatch");
    
    vj_snapshot_destroy(snap);
}

// ============================================================================
// CLI Argument Parsing Tests
// ============================================================================

static void test_cli_parse_help(void) {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "--help";
    char* argv[] = {arg0, arg1, arg2};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(3, argv, &args);
    TEST_ASSERT(result == true, "parse should succeed");
    TEST_ASSERT(args.show_help == true, "show_help should be true");
    
    vj_test_cli_free_args(&args);
}

static void test_cli_parse_verbose(void) {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "-v";
    char* argv[] = {arg0, arg1, arg2};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(3, argv, &args);
    TEST_ASSERT(result == true, "parse should succeed");
    TEST_ASSERT(args.verbose == true, "verbose should be true");
    
    vj_test_cli_free_args(&args);
}

static void test_cli_parse_coverage(void) {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "--coverage";
    char arg3[] = "--cov-html";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    TEST_ASSERT(result == true, "parse should succeed");
    TEST_ASSERT(args.enable_coverage == true, "enable_coverage should be true");
    TEST_ASSERT(args.cov_html == true, "cov_html should be true");
    
    vj_test_cli_free_args(&args);
}

static void test_cli_parse_jobs(void) {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "-j";
    char arg3[] = "8";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    TEST_ASSERT(result == true, "parse should succeed");
    TEST_ASSERT(args.parallel_jobs == 8, "parallel_jobs should be 8");
    
    vj_test_cli_free_args(&args);
}

static void test_cli_parse_filter(void) {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "-f";
    char arg3[] = "parser*";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    TEST_ASSERT(result == true, "parse should succeed");
    TEST_ASSERT(args.filter_pattern != nullptr, "filter_pattern should be set");
    TEST_ASSERT(strcmp(args.filter_pattern, "parser*") == 0, "filter should match");
    
    vj_test_cli_free_args(&args);
}

static void test_cli_parse_format(void) {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "--format";
    char arg3[] = "junit";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    TEST_ASSERT(result == true, "parse should succeed");
    TEST_ASSERT(args.format == VJ_TEST_OUTPUT_JUNIT, "format should be JUNIT");
    
    vj_test_cli_free_args(&args);
}

static void test_cli_parse_snapshot_options(void) {
    char arg0[] = "vj";
    char arg1[] = "test";
    char arg2[] = "--update-snapshots";
    char arg3[] = "--ci";
    char* argv[] = {arg0, arg1, arg2, arg3};
    VjTestCliArgs args;
    memset(&args, 0, sizeof(args));

    bool const result = vj_test_cli_parse(4, argv, &args);
    TEST_ASSERT(result == true, "parse should succeed");
    TEST_ASSERT(args.update_snapshots == true, "update_snapshots should be true");
    TEST_ASSERT(args.ci_mode == true, "ci_mode should be true");
    
    vj_test_cli_free_args(&args);
}

// ============================================================================
// Utility Tests
// ============================================================================

static void test_match_pattern(void) {
    TEST_ASSERT(vj_test_match_pattern("*", "anything") == true, "* matches anything");
    TEST_ASSERT(vj_test_match_pattern("test_*", "test_foo") == true, "prefix match");
    TEST_ASSERT(vj_test_match_pattern("*_test", "foo_test") == true, "suffix match");
    TEST_ASSERT(vj_test_match_pattern("test_?", "test_x") == true, "? matches single char");
    TEST_ASSERT(vj_test_match_pattern("foo", "bar") == false, "exact mismatch");
}

static void test_format_duration(void) {
    char buf[64];
    
    vj_test_format_duration(0.5, buf, sizeof(buf));
    // Check for either micro symbol or ASCII 'u'
    TEST_ASSERT(buf[0] != '\0', "sub-ms format not empty");
    
    vj_test_format_duration(100.0, buf, sizeof(buf));
    TEST_ASSERT(strstr(buf, "ms") != nullptr, "100ms shows milliseconds");
    
    vj_test_format_duration(5000.0, buf, sizeof(buf));
    TEST_ASSERT(strstr(buf, "s") != nullptr, "5000ms shows seconds");
}

// ============================================================================
// Main
// ============================================================================

static void run_runner_lifecycle_tests(void) {
    TEST_RUN(test_runner_create_default);
    TEST_RUN(test_runner_create_with_config);
    TEST_RUN(test_runner_destroy_null);

    TEST_RUN(test_discovery_create);
    TEST_RUN(test_discovery_scan_file);
    TEST_RUN(test_discovery_nonexistent_file);
    TEST_RUN(test_runner_run_empty);
}

static void run_runner_coverage_tests(void) {
    TEST_RUN(test_coverage_create);
    TEST_RUN(test_coverage_start_stop);
    TEST_RUN(test_coverage_hit);

    TEST_RUN(test_snapshot_create);
    TEST_RUN(test_snapshot_set_test);
    TEST_RUN(test_snapshot_assert_inline);
}

static void run_runner_cli_tests(void) {
    TEST_RUN(test_cli_parse_help);
    TEST_RUN(test_cli_parse_verbose);
    TEST_RUN(test_cli_parse_coverage);
    TEST_RUN(test_cli_parse_jobs);
    TEST_RUN(test_cli_parse_filter);
    TEST_RUN(test_cli_parse_format);
    TEST_RUN(test_cli_parse_snapshot_options);
}

static void run_runner_utility_tests(void) {
    TEST_RUN(test_match_pattern);
    TEST_RUN(test_format_duration);
}

int main(void) {
    TEST_BEGIN();

    run_runner_lifecycle_tests();
    run_runner_coverage_tests();
    run_runner_cli_tests();
    run_runner_utility_tests();
    TEST_END();
}
