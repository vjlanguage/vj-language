/**
 * VJ Language Test Coverage Infrastructure
 * 
 * Provides code coverage tracking and reporting for the VJ compiler test suite.
 * Integrates with gcov/lcov for detailed coverage analysis.
 */

#ifndef VJ_TEST_COVERAGE_H
#define VJ_TEST_COVERAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

extern "C" {

// ============================================================================
// Coverage Configuration
// ============================================================================

typedef struct {
    bool enabled;                    // Enable coverage tracking
    bool track_branches;             // Track branch coverage
    bool track_functions;            // Track function coverage
    const char* output_dir;          // Output directory for reports
    const char* source_dir;          // Source directory to analyze
    double min_line_coverage;        // Minimum line coverage threshold (0.0-1.0)
    double min_branch_coverage;      // Minimum branch coverage threshold
    double min_function_coverage;    // Minimum function coverage threshold
} CoverageConfig;

// ============================================================================
// Coverage Statistics
// ============================================================================

typedef struct {
    uint64_t total_lines;
    uint64_t covered_lines;
    uint64_t total_branches;
    uint64_t covered_branches;
    uint64_t total_functions;
    uint64_t covered_functions;
    double line_coverage_pct;
    double branch_coverage_pct;
    double function_coverage_pct;
} CoverageStats;

typedef struct {
    const char* filename;
    uint64_t total_lines;
    uint64_t covered_lines;
    double coverage_pct;
    uint32_t* line_hits;             // Hit count per line
    size_t line_count;
} FileCoverage;

typedef struct {
    FileCoverage* files;
    size_t file_count;
    CoverageStats totals;
} CoverageReport;

// ============================================================================
// Core API
// ============================================================================

/**
 * Get default coverage configuration
 */
CoverageConfig coverage_config_default(void);

/**
 * Initialize coverage tracking
 */
bool coverage_init(const CoverageConfig* config);

/**
 * Shutdown coverage tracking and flush data
 */
void coverage_shutdown(void);

/**
 * Start a new coverage session
 */
bool coverage_session_start(const char* session_name);

/**
 * End current coverage session
 */
bool coverage_session_end(void);

/**
 * Reset all coverage counters
 */
void coverage_reset(void);

// ============================================================================
// Reporting
// ============================================================================

/**
 * Generate coverage report
 */
CoverageReport* coverage_generate_report(void);

/**
 * Free coverage report
 */
void coverage_report_free(CoverageReport* report);

/**
 * Print coverage summary to stdout
 */
void coverage_print_summary(const CoverageReport* report);

/**
 * Export coverage to HTML format
 */
bool coverage_export_html(const CoverageReport* report, const char* output_path);

/**
 * Export coverage to LCOV format
 */
bool coverage_export_lcov(const CoverageReport* report, const char* output_path);

/**
 * Export coverage to JSON format
 */
bool coverage_export_json(const CoverageReport* report, const char* output_path);

/**
 * Export coverage to Cobertura XML format (for CI tools)
 */
bool coverage_export_cobertura(const CoverageReport* report, const char* output_path);

// ============================================================================
// Threshold Checking
// ============================================================================

/**
 * Check if coverage meets minimum thresholds
 */
bool coverage_check_thresholds(const CoverageReport* report, const CoverageConfig* config);

/**
 * Get list of files below threshold
 */
typedef struct {
    const char** filenames;
    double* coverages;
    size_t count;
} UncoveredFiles;

UncoveredFiles* coverage_get_uncovered_files(const CoverageReport* report, double threshold);
void coverage_uncovered_files_free(UncoveredFiles* files);

// ============================================================================
// Integration with gcov/lcov
// ============================================================================

/**
 * Run gcov on compiled object files
 */
bool coverage_run_gcov(const char* object_dir, const char* source_dir);

/**
 * Run lcov to generate combined coverage
 */
bool coverage_run_lcov(const char* output_file);

/**
 * Generate HTML report using genhtml
 */
bool coverage_run_genhtml(const char* lcov_file, const char* output_dir);

// ============================================================================
// Merge and Diff
// ============================================================================

/**
 * Merge multiple coverage reports
 */
CoverageReport* coverage_merge_reports(CoverageReport** reports, size_t count);

/**
 * Compare two coverage reports
 */
typedef struct {
    double line_coverage_delta;
    double branch_coverage_delta;
    double function_coverage_delta;
    const char** improved_files;
    size_t improved_count;
    const char** regressed_files;
    size_t regressed_count;
} CoverageDiff;

CoverageDiff* coverage_diff(const CoverageReport* baseline, const CoverageReport* current);
void coverage_diff_free(CoverageDiff* diff);

}

#endif // VJ_TEST_COVERAGE_H
