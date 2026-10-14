/**
 * @file test_runner.hpp
 * @brief VJ Test Runner - Automatic test discovery and execution
 * 
 * This module provides automatic test discovery using ordinary function naming
 * conventions, along with code coverage tracking and snapshot testing.
 */

#ifndef VJ_TEST_RUNNER_HPP
#define VJ_TEST_RUNNER_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// ============================================================================
// Configuration
// ============================================================================

#ifndef VJ_TEST_MAX_PATH
    #define VJ_TEST_MAX_PATH 4096
#endif

#ifndef VJ_TEST_MAX_DISCOVERED
    #define VJ_TEST_MAX_DISCOVERED 8192
#endif

#ifndef VJ_TEST_DEFAULT_TIMEOUT_MS
    #define VJ_TEST_DEFAULT_TIMEOUT_MS 30000
#endif

#ifndef VJ_TEST_DEFAULT_SNAPSHOT_DIR
    #define VJ_TEST_DEFAULT_SNAPSHOT_DIR "__snapshots__"
#endif

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjTestRunner;
struct VjTestRunnerConfig;
struct VjTestDiscovery;
struct VjDiscoveredTest;
struct VjCoverageContext;
struct VjCoverageReport;
struct VjCoverageFileSummary;
struct VjSnapshotContext;
struct VjSnapshotDiff;
struct VjTestResults;

// ============================================================================
// Test Function Roles
// ============================================================================

/**
 * @brief Roles inferred from canonical test function names
 */
enum VjTestFunctionRole {
    VJ_TEST_ROLE_TEST = 0,
    VJ_TEST_ROLE_BEFORE_EACH,
    VJ_TEST_ROLE_AFTER_EACH,
    VJ_TEST_ROLE_BEFORE_ALL,
    VJ_TEST_ROLE_AFTER_ALL,
    VJ_TEST_ROLE_BENCHMARK
};

// ============================================================================
// Output Formats (needed by VjTestRunnerConfig)
// ============================================================================

/**
 * @brief Output format types for test results
 */
enum VjTestOutputFormat {
    VJ_TEST_OUTPUT_TEXT,
    VJ_TEST_OUTPUT_JSON,
    VJ_TEST_OUTPUT_JUNIT,
    VJ_TEST_OUTPUT_TAP,
    VJ_TEST_OUTPUT_MARKDOWN
};

// ============================================================================
// Discovered Test
// ============================================================================

struct VjDiscoveredTest {
    char* name;
    char* file_path;
    int line_number;
    int column_number;
    
    VjTestFunctionRole role;
    
    bool is_async;
    int timeout_ms;
    char* skip_reason;
    char* description;
    
    char** tags;
    int tag_count;
    
    void* user_data;
};

VjDiscoveredTest* vj_discovered_test_create(const char* name, const char* file_path, int line);
void vj_discovered_test_free(VjDiscoveredTest* test);
VjDiscoveredTest* vj_discovered_test_clone(const VjDiscoveredTest* test);
void vj_discovered_test_add_tag(VjDiscoveredTest* test, const char* tag);

// ============================================================================
// Test Discovery
// ============================================================================

struct VjDiscoveryOptions {
    bool recursive;
    bool include_benchmarks;
    const char* file_pattern;
    const char** exclude_patterns;
    int exclude_count;
};

struct VjTestDiscovery {
    VjDiscoveredTest** tests;
    int test_count;
    int test_capacity;
    
    VjDiscoveredTest** before_each;
    int before_each_count;
    
    VjDiscoveredTest** after_each;
    int after_each_count;
    
    VjDiscoveredTest** before_all;
    int before_all_count;
    
    VjDiscoveredTest** after_all;
    int after_all_count;
    
    VjDiscoveredTest** benchmarks;
    int benchmark_count;
    
    char** errors;
    int error_count;
    
    VjDiscoveryOptions options;
};

VjTestDiscovery* vj_test_discovery_create(void);
VjTestDiscovery* vj_test_discovery_create_with_options(const VjDiscoveryOptions* options);
void vj_test_discovery_free(VjTestDiscovery* discovery);
int vj_test_discovery_scan_file(VjTestDiscovery* discovery, const char* file_path);
int vj_test_discovery_scan_dir(VjTestDiscovery* discovery, const char* dir_path, bool recursive);
int vj_test_discovery_scan_paths(VjTestDiscovery* discovery, const char** paths, int count);
int vj_test_discovery_filter(VjTestDiscovery* discovery, const char* pattern);
VjDiscoveredTest** vj_test_discovery_get_tests(VjTestDiscovery* discovery, int* out_count);
VjDiscoveryOptions vj_discovery_options_default(void);

// ============================================================================
// Test Runner Configuration
// ============================================================================

enum VjTestReportFormat {
    VJ_TEST_REPORT_TEXT,
    VJ_TEST_REPORT_JSON,
    VJ_TEST_REPORT_JUNIT,
    VJ_TEST_REPORT_TAP,
    VJ_TEST_REPORT_DOT,
    VJ_TEST_REPORT_MARKDOWN
};

struct VjTestRunnerConfig {
    bool verbose;
    bool quiet;
    bool colors;
    VjTestReportFormat format;
    VjTestOutputFormat output_format;  // Alias for format in enum form
    FILE* output;
    const char* output_file;
    
    bool fail_fast;
    bool parallel;
    int num_threads;
    size_t max_workers;  // Alias for num_threads
    int timeout_ms;
    bool shuffle;
    uint32_t seed;
    int retry_count;
    
    const char* filter;
    const char* filter_pattern;  // Alias for filter
    const char* grep;
    bool only_changed;
    bool run_only_marked;  // Run only @only marked tests
    
    bool coverage_enabled;
    const char* coverage_dir;
    double coverage_threshold;
    bool coverage_fail_under;
    
    const char* snapshot_dir;
    bool update_snapshots;
    bool ci_mode;
    
    bool watch;
    
    void (*on_test_start)(const VjDiscoveredTest* test, void* user_data);
    void (*on_test_finish)(const VjDiscoveredTest* test, bool passed, void* user_data);
    void* hook_user_data;
};

VjTestRunnerConfig vj_test_runner_config_default(void);

// ============================================================================
// Test Results
// ============================================================================

/**
 * @brief Individual test result
 */
struct VjTestResult {
    char* name;
    char* file_path;
    int line_number;
    
    bool passed;
    bool skipped;
    char* error_message;
    char* stack_trace;
    
    double duration_ms;
};

/**
 * @brief Aggregate test results
 */
struct VjTestResults {
    VjTestResult* tests;
    int test_count;
    
    int passed;
    int failed;
    int skipped;
    int total;
    
    double total_duration_ms;
    double start_time;
    double end_time;
};

// ============================================================================
// Test Runner
// ============================================================================

enum VjTestRunnerState {
    VJ_RUNNER_IDLE,
    VJ_RUNNER_DISCOVERING,
    VJ_RUNNER_RUNNING,
    VJ_RUNNER_FINISHED,
    VJ_RUNNER_CANCELLED
};

struct VjTestRunner {
    VjTestRunnerConfig config;
    VjTestDiscovery* discovery;
    VjCoverageContext* coverage;
    VjSnapshotContext* snapshots;
    
    VjTestRunnerState state;
    VjTestResults* results;
    
    int tests_run;
    int tests_passed;
    int tests_failed;
    int tests_skipped;
    
    double start_time_ms;
    double end_time_ms;
    
    void* internal;
};

VjTestRunner* vj_test_runner_create(const VjTestRunnerConfig* config);
void vj_test_runner_destroy(VjTestRunner* runner);
int vj_test_runner_discover(VjTestRunner* runner, const char* file_or_dir);
int vj_test_runner_discover_paths(VjTestRunner* runner, const char** paths, int count);
int vj_test_runner_add_file(VjTestRunner* runner, const char* file_path);
VjTestDiscovery* vj_test_runner_get_discovery(VjTestRunner* runner);
VjTestResults* vj_test_runner_run(VjTestRunner* runner);
VjTestResults* vj_test_runner_run_filtered(VjTestRunner* runner, const char* filter);
bool vj_test_runner_run_single(VjTestRunner* runner, const char* test_name);
void vj_test_runner_cancel(VjTestRunner* runner);
VjTestResults* vj_test_runner_get_results(VjTestRunner* runner);
VjTestRunnerState vj_test_runner_get_state(VjTestRunner* runner);
void vj_test_runner_print_summary(VjTestRunner* runner);
void vj_test_runner_print_results(VjTestRunner* runner, FILE* output);
char* vj_test_runner_export(VjTestRunner* runner, VjTestOutputFormat format);
bool vj_test_runner_export_to_file(VjTestRunner* runner, VjTestReportFormat format, const char* filepath);

// ============================================================================
// Code Coverage
// ============================================================================

struct VjCoverageLine {
    int line_number;
    int hit_count;
    bool is_executable;
};

struct VjCoverageFunction {
    char* name;
    int start_line;
    int end_line;
    int hit_count;
};

struct VjCoverageBranch {
    int line_number;
    int branch_id;
    int hit_count;
    bool is_true_branch;
};

struct VjCoverageFileSummary {
    char* file_path;
    
    VjCoverageLine* lines;
    int line_count;
    int lines_covered;
    int lines_executable;
    double line_coverage;
    
    VjCoverageFunction* functions;
    int function_count;
    int functions_covered;
    double function_coverage;
    
    VjCoverageBranch* branches;
    int branch_count;
    int branches_covered;
    double branch_coverage;
};

struct VjCoverageReport {
    VjCoverageFileSummary* files;
    int file_count;
    
    size_t lines_total;
    size_t lines_covered;
    double line_percentage;
    
    size_t functions_total;
    size_t functions_covered;
    double function_percentage;
    
    size_t branches_total;
    size_t branches_covered;
    double branch_percentage;
    
    double timestamp;
};

struct VjCoverageContext {
    VjCoverageFileSummary** files;
    int file_count;
    int file_capacity;
    
    bool enabled;
    const char* output_dir;
    
    void* internal;
};

VjCoverageContext* vj_coverage_create(void);
void vj_coverage_destroy(VjCoverageContext* ctx);
void vj_coverage_start(VjCoverageContext* ctx);
void vj_coverage_stop(VjCoverageContext* ctx);
void vj_coverage_reset(VjCoverageContext* ctx);
void vj_coverage_hit(VjCoverageContext* ctx, const char* file_path, int line);
void vj_coverage_hit_function(VjCoverageContext* ctx, const char* file_path, const char* func_name);
void vj_coverage_hit_branch(VjCoverageContext* ctx, const char* file_path, int line, int branch_id, bool taken);
VjCoverageReport* vj_coverage_report(VjCoverageContext* ctx);
void vj_coverage_report_free(VjCoverageReport* report);
void vj_coverage_print_summary(const VjCoverageReport* report, FILE* stream);
bool vj_coverage_export_lcov(VjCoverageContext* ctx, const char* filepath);
bool vj_coverage_export_html(VjCoverageContext* ctx, const char* output_dir);
bool vj_coverage_export_json(VjCoverageContext* ctx, const char* filepath);
void vj_coverage_merge(VjCoverageContext* dst, const VjCoverageContext* src);

// ============================================================================
// Snapshot Testing
// ============================================================================

enum VjSnapshotResult {
    VJ_SNAPSHOT_MATCH,
    VJ_SNAPSHOT_MISMATCH,
    VJ_SNAPSHOT_NEW,
    VJ_SNAPSHOT_UPDATED,
    VJ_SNAPSHOT_ERROR
};

struct VjSnapshotDiff {
    char* snapshot_name;
    char* expected;
    char* actual;
    char* diff_text;
    int added_lines;
    int removed_lines;
};

struct VjSnapshotContext {
    const char* snapshot_dir;
    const char* test_file;
    const char* test_name;
    
    bool update_mode;
    bool ci_mode;
    
    int snapshots_matched;
    int snapshots_added;
    int snapshots_updated;
    int snapshots_failed;
    
    VjSnapshotDiff** diffs;
    int diff_count;
    
    void* internal;
};

VjSnapshotContext* vj_snapshot_create(const char* snapshot_dir);
void vj_snapshot_destroy(VjSnapshotContext* ctx);
void vj_snapshot_set_test(VjSnapshotContext* ctx, const char* test_file, const char* test_name);
VjSnapshotResult vj_snapshot_assert(VjSnapshotContext* ctx, const char* name, const char* value);
VjSnapshotResult vj_snapshot_assert_inline(VjSnapshotContext* ctx, const char* value, const char* expected);
bool vj_snapshot_update(VjSnapshotContext* ctx, const char* name, const char* value);
VjSnapshotDiff* vj_snapshot_diff(VjSnapshotContext* ctx, const char* name);
void vj_snapshot_diff_free(VjSnapshotDiff* diff);
void vj_snapshot_print_summary(VjSnapshotContext* ctx, FILE* stream);
int vj_snapshot_prune(VjSnapshotContext* ctx);

// ============================================================================
// CLI Integration
// ============================================================================

/**
 * @brief CLI argument parser result
 */
struct VjTestCliArgs {
    /* Basic flags */
    bool show_help;
    bool show_version;
    bool verbose;
    bool quiet;
    /* Execution options */
    int parallel_jobs;
    uint64_t timeout_ms;
    const char* filter_pattern;
    bool only_marked;
    bool skip_slow;
    
    /* Coverage options */
    bool enable_coverage;
    const char* coverage_dir;
    bool cov_text;
    bool cov_html;
    bool cov_lcov;
    bool cov_json;
    
    /* Snapshot options */
    bool update_snapshots;
    const char* snapshot_dir;
    bool ci_mode;
    
    /* Output options */
    VjTestOutputFormat format;
    const char* output_path;
    int color_mode;  /* 0=never, 1=always, 2=auto */
    
    /* Input paths */
    char** input_paths;
    int input_count;
};

bool vj_test_cli_parse(int argc, char** argv, VjTestCliArgs* args);
void vj_test_cli_free_args(VjTestCliArgs* args);
void vj_test_cli_help(const char* program_name);
void vj_test_cli_version(void);
int vj_test_cli_main(int argc, char** argv);

// ============================================================================
// Utility Functions
// ============================================================================

bool vj_test_match_pattern(const char* pattern, const char* str);
char* vj_test_format_duration(double ms, char* buffer, size_t size);
const char* vj_test_status_color(bool passed);
const char* vj_test_color_reset(void);

#endif /* VJ_TEST_RUNNER_HPP */
