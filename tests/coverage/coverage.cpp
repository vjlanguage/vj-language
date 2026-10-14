/**
 * VJ Language Test Coverage Implementation
 */

#include "coverage.h"
#include "../process_utils.h"
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include <cstdio>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>
#include <_string.h>
#include <sys/stat.h>

// ============================================================================
// Globals
// ============================================================================

static CoverageConfig g_config = {};
static bool g_initialized = false;
static char* g_session_name = nullptr;

// ============================================================================
// Configuration
// ============================================================================

CoverageConfig coverage_config_default(void) {
    return (CoverageConfig){
        .enabled = true,
        .track_branches = true,
        .track_functions = true,
        .output_dir = "coverage-report",
        .source_dir = "src",
        .min_line_coverage = 0.80,      // 80% minimum
        .min_branch_coverage = 0.70,    // 70% minimum
        .min_function_coverage = 0.90   // 90% minimum
    };
}

// ============================================================================
// Initialization
// ============================================================================

bool coverage_init(const CoverageConfig* config) {
    if (g_initialized) {
        return true;
    }
    
    if (config) {
        g_config = *config;
    } else {
        g_config = coverage_config_default();
    }
    
    // Create output directory if it doesn't exist
    if (g_config.output_dir) {
        mkdir(g_config.output_dir, 0755);
    }
    
    g_initialized = true;
    return true;
}

void coverage_shutdown(void) {
    if (g_session_name) {
        free(g_session_name);
        g_session_name = nullptr;
    }
    g_initialized = false;
}

bool coverage_session_start(const char* session_name) {
    if (!g_initialized) {
        return false;
    }
    
    if (g_session_name) {
        free(g_session_name);
    }
    
    g_session_name = session_name ? strdup(session_name) : nullptr;
    return true;
}

bool coverage_session_end(void) {
    if (g_session_name) {
        free(g_session_name);
        g_session_name = nullptr;
    }
    return true;
}

void coverage_reset(void) {
    // Reset gcov counters by removing .gcda files
    if (g_config.output_dir) {
        std::error_code error;
        std::filesystem::recursive_directory_iterator const end;
        for (std::filesystem::recursive_directory_iterator it(
                 ".", std::filesystem::directory_options::skip_permission_denied, error);
             it != end && !error; it.increment(error)) {
            if (it->is_regular_file(error) && it->path().extension() == ".gcda") {
                std::filesystem::remove(it->path(), error);
            }
        }
    }
}

// ============================================================================
// Report Generation
// ============================================================================

static int parse_decimal(const char* text) {
    if (text == nullptr) return 0;
    errno = 0;
    char* end = nullptr;
    long const value = strtol(text, &end, 10);
    if (end == text || errno == ERANGE || value < INT_MIN || value > INT_MAX) {
        return 0;
    }
    return static_cast<int>(value);
}

static CoverageStats parse_lcov_summary(const char* lcov_file) {
    CoverageStats stats = {};
    FILE* fp = fopen(lcov_file, "r");
    if (!fp) return stats;
    
    char line[1024];
    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "LF:", 3) == 0) {
            stats.total_lines += parse_decimal(line + 3);
        } else if (strncmp(line, "LH:", 3) == 0) {
            stats.covered_lines += parse_decimal(line + 3);
        } else if (strncmp(line, "BRF:", 4) == 0) {
            stats.total_branches += parse_decimal(line + 4);
        } else if (strncmp(line, "BRH:", 4) == 0) {
            stats.covered_branches += parse_decimal(line + 4);
        } else if (strncmp(line, "FNF:", 4) == 0) {
            stats.total_functions += parse_decimal(line + 4);
        } else if (strncmp(line, "FNH:", 4) == 0) {
            stats.covered_functions += parse_decimal(line + 4);
        }
    }
    
    fclose(fp);
    
    if (stats.total_lines > 0) {
        stats.line_coverage_pct = static_cast<double>(stats.covered_lines) /
                                  static_cast<double>(stats.total_lines) * 100.0;
    }
    if (stats.total_branches > 0) {
        stats.branch_coverage_pct = static_cast<double>(stats.covered_branches) /
                                    static_cast<double>(stats.total_branches) * 100.0;
    }
    if (stats.total_functions > 0) {
        stats.function_coverage_pct = static_cast<double>(stats.covered_functions) /
                                      static_cast<double>(stats.total_functions) * 100.0;
    }
    
    return stats;
}

CoverageReport* coverage_generate_report(void) {
    CoverageReport* report = static_cast<CoverageReport*>(calloc(1, sizeof(CoverageReport)));
    if (!report) return nullptr;
    
    // Run lcov to collect coverage data
    char lcov_file[256];
    snprintf(lcov_file, sizeof(lcov_file), "%s/coverage.info", 
             g_config.output_dir ? g_config.output_dir : ".");
    
    if (coverage_run_lcov(lcov_file)) {
        report->totals = parse_lcov_summary(lcov_file);
    }
    
    return report;
}

void coverage_report_free(CoverageReport* report) {
    if (!report) return;
    
    for (size_t i = 0; i < report->file_count; i++) {
        free(report->files[i].line_hits);
    }
    free(report->files);
    free(report);
}

// ============================================================================
// Printing
// ============================================================================

void coverage_print_summary(const CoverageReport* report) {
    if (!report) return;
    
    printf("\n");
    printf("================================================================================\n");
    printf("                           COVERAGE SUMMARY\n");
    printf("================================================================================\n");
    printf("\n");
    
    printf("  Lines:     %6.2f%% (%llu / %llu)\n", 
           report->totals.line_coverage_pct,
           (unsigned long long)report->totals.covered_lines,
           (unsigned long long)report->totals.total_lines);
    
    printf("  Branches:  %6.2f%% (%llu / %llu)\n",
           report->totals.branch_coverage_pct,
           (unsigned long long)report->totals.covered_branches,
           (unsigned long long)report->totals.total_branches);
    
    printf("  Functions: %6.2f%% (%llu / %llu)\n",
           report->totals.function_coverage_pct,
           (unsigned long long)report->totals.covered_functions,
           (unsigned long long)report->totals.total_functions);
    
    printf("\n");
    printf("================================================================================\n");
    
    // Print status
    bool const pass = report->totals.line_coverage_pct >= g_config.min_line_coverage * 100;
    if (pass) {
        printf("  Status: \033[32mPASS\033[0m (meets %.0f%% threshold)\n", 
               g_config.min_line_coverage * 100);
    } else {
        printf("  Status: \033[31mFAIL\033[0m (below %.0f%% threshold)\n",
               g_config.min_line_coverage * 100);
    }
    printf("================================================================================\n\n");
}

// ============================================================================
// Export Functions
// ============================================================================

bool coverage_export_html(const CoverageReport* report, const char* output_path) {
    (void)report;
    
    char lcov_file[256];
    snprintf(lcov_file, sizeof(lcov_file), "%s/coverage.info",
             g_config.output_dir ? g_config.output_dir : ".");
    
    return coverage_run_genhtml(lcov_file, output_path);
}

bool coverage_export_lcov(const CoverageReport* report, const char* output_path) {
    (void)report;
    return coverage_run_lcov(output_path);
}

bool coverage_export_json(const CoverageReport* report, const char* output_path) {
    if (!report || !output_path) return false;
    
    FILE* fp = fopen(output_path, "w");
    if (!fp) return false;
    
    fprintf(fp, "{\n");
    fprintf(fp, "  \"summary\": {\n");
    fprintf(fp, "    \"lines\": { \"total\": %llu, \"covered\": %llu, \"pct\": %.2f },\n",
            (unsigned long long)report->totals.total_lines,
            (unsigned long long)report->totals.covered_lines,
            report->totals.line_coverage_pct);
    fprintf(fp, "    \"branches\": { \"total\": %llu, \"covered\": %llu, \"pct\": %.2f },\n",
            (unsigned long long)report->totals.total_branches,
            (unsigned long long)report->totals.covered_branches,
            report->totals.branch_coverage_pct);
    fprintf(fp, "    \"functions\": { \"total\": %llu, \"covered\": %llu, \"pct\": %.2f }\n",
            (unsigned long long)report->totals.total_functions,
            (unsigned long long)report->totals.covered_functions,
            report->totals.function_coverage_pct);
    fprintf(fp, "  },\n");
    fprintf(fp, "  \"timestamp\": %ld,\n", time(nullptr));
    fprintf(fp, "  \"files\": []\n");
    fprintf(fp, "}\n");
    
    fclose(fp);
    return true;
}

bool coverage_export_cobertura(const CoverageReport* report, const char* output_path) {
    if (!report || !output_path) return false;
    
    FILE* fp = fopen(output_path, "w");
    if (!fp) return false;
    
    fprintf(fp, "<?xml version=\"1.0\" ?>\n");
    fprintf(fp, "<!DOCTYPE coverage SYSTEM \"http://cobertura.sourceforge.net/xml/coverage-04.dtd\">\n");
    fprintf(fp, "<coverage version=\"1.0\" timestamp=\"%ld\" lines-valid=\"%llu\" lines-covered=\"%llu\" line-rate=\"%.4f\" branches-valid=\"%llu\" branches-covered=\"%llu\" branch-rate=\"%.4f\" complexity=\"0\">\n",
            time(nullptr),
            (unsigned long long)report->totals.total_lines,
            (unsigned long long)report->totals.covered_lines,
            report->totals.total_lines > 0
                ? static_cast<double>(report->totals.covered_lines) /
                      static_cast<double>(report->totals.total_lines)
                : 0.0,
            (unsigned long long)report->totals.total_branches,
            (unsigned long long)report->totals.covered_branches,
            report->totals.total_branches > 0
                ? static_cast<double>(report->totals.covered_branches) /
                      static_cast<double>(report->totals.total_branches)
                : 0.0);
    fprintf(fp, "  <packages></packages>\n");
    fprintf(fp, "</coverage>\n");
    
    fclose(fp);
    return true;
}

// ============================================================================
// Threshold Checking
// ============================================================================

bool coverage_check_thresholds(const CoverageReport* report, const CoverageConfig* config) {
    if (!report || !config) return false;

    double const line_pct = report->totals.line_coverage_pct / 100.0;
    double const branch_pct = report->totals.branch_coverage_pct / 100.0;
    double const func_pct = report->totals.function_coverage_pct / 100.0;

    if (line_pct < config->min_line_coverage) {
        fprintf(stderr, "Line coverage %.2f%% is below threshold %.2f%%\n",
                line_pct * 100, config->min_line_coverage * 100);
        return false;
    }
    
    if (branch_pct < config->min_branch_coverage) {
        fprintf(stderr, "Branch coverage %.2f%% is below threshold %.2f%%\n",
                branch_pct * 100, config->min_branch_coverage * 100);
        return false;
    }
    
    if (func_pct < config->min_function_coverage) {
        fprintf(stderr, "Function coverage %.2f%% is below threshold %.2f%%\n",
                func_pct * 100, config->min_function_coverage * 100);
        return false;
    }
    
    return true;
}

UncoveredFiles* coverage_get_uncovered_files(const CoverageReport* report, double threshold) {
    if (!report) return nullptr;
    
    UncoveredFiles* result = static_cast<UncoveredFiles*>(calloc(1, sizeof(UncoveredFiles)));
    if (!result) return nullptr;
    
    // Count files below threshold
    size_t count = 0;
    for (size_t i = 0; i < report->file_count; i++) {
        if (report->files[i].coverage_pct < threshold * 100) {
            count++;
        }
    }
    
    if (count == 0) {
        return result;
    }
    
    result->filenames = static_cast<decltype(result->filenames)>(calloc(count, sizeof(char*)));
    result->coverages = static_cast<decltype(result->coverages)>(calloc(count, sizeof(double)));
    result->count = count;
    
    size_t idx = 0;
    for (size_t i = 0; i < report->file_count && idx < count; i++) {
        if (report->files[i].coverage_pct < threshold * 100) {
            result->filenames[idx] = report->files[i].filename;
            result->coverages[idx] = report->files[i].coverage_pct;
            idx++;
        }
    }
    
    return result;
}

void coverage_uncovered_files_free(UncoveredFiles* files) {
    if (!files) return;
    free(const_cast<void*>(reinterpret_cast<const void*>(files->filenames)));
    free(files->coverages);
    free(files);
}

// ============================================================================
// gcov/lcov Integration
// ============================================================================

bool coverage_run_gcov(const char* object_dir, const char* source_dir) {
    if (!object_dir || !source_dir) return false;
    std::error_code error;
    bool success = true;
    for (std::filesystem::recursive_directory_iterator it(
             object_dir, std::filesystem::directory_options::skip_permission_denied, error);
         it != std::filesystem::recursive_directory_iterator() && !error; it.increment(error)) {
        if (!it->is_regular_file(error) || it->path().extension() != ".gcno") continue;
        std::string const object_path = it->path().string();
        char* const args[] = {const_cast<char*>("gcov"), const_cast<char*>("-o"),
                              const_cast<char*>(source_dir), const_cast<char*>(object_path.c_str()),
                              nullptr};
        success = vj_test_run_process("gcov", args) && success;
    }
    return success && !error;
}

bool coverage_run_lcov(const char* output_file) {
    if (!output_file) return false;
    char* const args[] = {const_cast<char*>("lcov"), const_cast<char*>("--capture"),
                          const_cast<char*>("--directory"), const_cast<char*>("."),
                          const_cast<char*>("--output-file"), const_cast<char*>(output_file),
                          const_cast<char*>("--rc"), const_cast<char*>("lcov_branch_coverage=1"),
                          nullptr};
    return vj_test_run_process("lcov", args);
}

bool coverage_run_genhtml(const char* lcov_file, const char* output_dir) {
    if (!lcov_file || !output_dir) return false;
    char* const args[] = {const_cast<char*>("genhtml"), const_cast<char*>(lcov_file),
                          const_cast<char*>("--output-directory"), const_cast<char*>(output_dir),
                          const_cast<char*>("--branch-coverage"), nullptr};
    return vj_test_run_process("genhtml", args);
}

// ============================================================================
// Merge and Diff
// ============================================================================

CoverageReport* coverage_merge_reports(CoverageReport** reports, size_t count) {
    if (!reports || count == 0) return nullptr;
    
    CoverageReport* merged = static_cast<CoverageReport*>(calloc(1, sizeof(CoverageReport)));
    if (!merged) return nullptr;
    
    for (size_t i = 0; i < count; i++) {
        if (!reports[i]) continue;
        merged->totals.total_lines += reports[i]->totals.total_lines;
        merged->totals.covered_lines += reports[i]->totals.covered_lines;
        merged->totals.total_branches += reports[i]->totals.total_branches;
        merged->totals.covered_branches += reports[i]->totals.covered_branches;
        merged->totals.total_functions += reports[i]->totals.total_functions;
        merged->totals.covered_functions += reports[i]->totals.covered_functions;
    }
    
    if (merged->totals.total_lines > 0) {
        merged->totals.line_coverage_pct = 
            static_cast<double>(merged->totals.covered_lines) /
            static_cast<double>(merged->totals.total_lines) * 100.0;
    }
    if (merged->totals.total_branches > 0) {
        merged->totals.branch_coverage_pct = 
            static_cast<double>(merged->totals.covered_branches) /
            static_cast<double>(merged->totals.total_branches) * 100.0;
    }
    if (merged->totals.total_functions > 0) {
        merged->totals.function_coverage_pct = 
            static_cast<double>(merged->totals.covered_functions) /
            static_cast<double>(merged->totals.total_functions) * 100.0;
    }
    
    return merged;
}

CoverageDiff* coverage_diff(const CoverageReport* baseline, const CoverageReport* current) {
    if (!baseline || !current) return nullptr;
    
    CoverageDiff* diff = static_cast<CoverageDiff*>(calloc(1, sizeof(CoverageDiff)));
    if (!diff) return nullptr;
    
    diff->line_coverage_delta = current->totals.line_coverage_pct - baseline->totals.line_coverage_pct;
    diff->branch_coverage_delta = current->totals.branch_coverage_pct - baseline->totals.branch_coverage_pct;
    diff->function_coverage_delta = current->totals.function_coverage_pct - baseline->totals.function_coverage_pct;
    
    return diff;
}

void coverage_diff_free(CoverageDiff* diff) {
    if (!diff) return;
    free(const_cast<void*>(reinterpret_cast<const void*>(diff->improved_files)));
    free(const_cast<void*>(reinterpret_cast<const void*>(diff->regressed_files)));
    free(diff);
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
