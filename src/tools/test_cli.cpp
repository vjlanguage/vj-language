/**
 * @file test_cli.cpp
 * @brief CLI interface for VJ test runner
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/test_runner.hpp"

#include <cstdlib>
#include <cerrno>
#include <climits>
#include <cstring>
#include <cstdio>
#include <getopt.h>
#include <filesystem>
#include <string>
#include <system_error>
#include <sys/stat.h>


// ============================================================================
// Help Text
// ============================================================================

static bool parse_positive_int(const char* text, int* result) {
    if (!text || !result || text[0] == '\0') return false;
    errno = 0;
    char* end = nullptr;
    long const value = strtol(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0' || value < 1 ||
        value > INT_MAX) {
        return false;
    }
    *result = static_cast<int>(value);
    return true;
}

static bool parse_timeout(const char* text, uint64_t* result) {
    if (!text || !result || text[0] == '\0' || text[0] == '-') return false;
    errno = 0;
    char* end = nullptr;
    unsigned long long const value = strtoull(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0') return false;
    *result = static_cast<uint64_t>(value);
    return true;
}

static const char* help_text =
    "Usage: vj test [OPTIONS] [PATTERN]\n"
    "\n"
    "Run tests in VJ projects.\n"
    "\n"
    "Arguments:\n"
    "  PATTERN            Filter tests by name pattern (supports wildcards)\n"
    "\n"
    "Options:\n"
    "  -h, --help         Show this help message\n"
    "  -V, --version      Show version information\n"
    "  -v, --verbose      Enable verbose output\n"
    "  -q, --quiet        Minimal output (only failures)\n"
    "  -j, --jobs N       Number of parallel test threads (default: auto)\n"
    "  -t, --timeout MS   Default test timeout in milliseconds (default: 5000)\n"
    "  -f, --filter NAME  Run only tests matching NAME\n"
    "  --only             Run only tests marked with @only\n"
    "  --skip-slow        Skip tests marked with @slow\n"
    "\n"
    "Coverage Options:\n"
    "  --coverage         Enable code coverage tracking\n"
    "  --coverage-dir D   Directory for coverage output (default: coverage)\n"
    "  --cov-text         Output coverage as text\n"
    "  --cov-html         Output coverage as HTML\n"
    "  --cov-lcov         Output coverage as LCOV format\n"
    "  --cov-json         Output coverage as JSON\n"
    "\n"
    "Snapshot Options:\n"
    "  --update-snapshots Update all snapshots\n"
    "  --snapshot-dir D   Directory for snapshots (default: __snapshots__)\n"
    "  --ci               CI mode: fail on new/updated snapshots\n"
    "\n"
    "Output Options:\n"
    "  --format FMT       Output format: text, json, junit, tap, markdown\n"
    "  --output FILE      Write output to FILE\n"
    "  --color always|never|auto   Control colored output\n"
    "\n"
    "Examples:\n"
    "  vj test                      # Run all tests\n"
    "  vj test --coverage           # Run with coverage\n"
    "  vj test -f \"parser*\"         # Run tests matching 'parser*'\n"
    "  vj test --update-snapshots   # Update snapshot files\n"
    "  vj test -j4 --format junit   # Parallel tests with JUnit output\n"
    "";

static const char* version_text = "vj test version 1.0.0\n";

// ============================================================================
// Argument Parsing
// ============================================================================

static struct option long_options[] = {
    {"help",             no_argument,       nullptr, 'h'},
    {"version",          no_argument,       nullptr, 'V'},
    {"verbose",          no_argument,       nullptr, 'v'},
    {"quiet",            no_argument,       nullptr, 'q'},
    {"jobs",             required_argument, nullptr, 'j'},
    {"timeout",          required_argument, nullptr, 't'},
    {"filter",           required_argument, nullptr, 'f'},
    {"only",             no_argument,       nullptr, 'O'},
    {"skip-slow",        no_argument,       nullptr, 'S'},
    {"coverage",         no_argument,       nullptr, 'C'},
    {"coverage-dir",     required_argument, nullptr, 'd'},
    {"cov-text",         no_argument,       nullptr, 'T'},
    {"cov-html",         no_argument,       nullptr, 'H'},
    {"cov-lcov",         no_argument,       nullptr, 'L'},
    {"cov-json",         no_argument,       nullptr, 'J'},
    {"update-snapshots", no_argument,       nullptr, 'U'},
    {"snapshot-dir",     required_argument, nullptr, 's'},
    {"ci",               no_argument,       nullptr, 'I'},
    {"format",           required_argument, nullptr, 'F'},
    {"output",           required_argument, nullptr, 'o'},
    {"color",            required_argument, nullptr, 'c'},
    {nullptr,               0,                 nullptr,  0 }
};

bool vj_test_cli_parse(int argc, char** argv, VjTestCliArgs* args) {
    if (!args) return false;
    
    // Set defaults
    memset(args, 0, sizeof(VjTestCliArgs));
    args->parallel_jobs = -1;  // Auto-detect
    args->timeout_ms = VJ_TEST_DEFAULT_TIMEOUT_MS;
    args->format = VJ_TEST_OUTPUT_TEXT;
    args->color_mode = 2;  // auto
    
    // Collect input paths
    args->input_paths = static_cast<decltype(args->input_paths)>(vj_heap_calloc(argc, sizeof(char*)));
    args->input_count = 0;
    
    // Reset getopt, including libc implementations that retain permutation
    // state when a parser is invoked repeatedly in one process.
    optind = 0;

    int c;
    while ((c = getopt_long(argc, argv, "hVvqj:t:f:o:OSCd:THLJUs:IF:c:", long_options, nullptr)) != -1) { // NOLINT(concurrency-mt-unsafe): single-threaded CLI parsing
        switch (c) {
            case 'h':
                args->show_help = true;
                return true;
            case 'V':
                args->show_version = true;
                return true;
            case 'v':
                args->verbose = true;
                break;
            case 'q':
                args->quiet = true;
                break;
            case 'j':
                if (!parse_positive_int(optarg, &args->parallel_jobs)) return false;
                break;
            case 't':
                if (!parse_timeout(optarg, &args->timeout_ms)) return false;
                break;
            case 'f':
                args->filter_pattern = optarg;
                break;
            case 'O':
                args->only_marked = true;
                break;
            case 'S':
                args->skip_slow = true;
                break;
            case 'C':
                args->enable_coverage = true;
                break;
            case 'd':
                args->coverage_dir = optarg;
                break;
            case 'T':
                args->cov_text = true;
                break;
            case 'H':
                args->cov_html = true;
                break;
            case 'L':
                args->cov_lcov = true;
                break;
            case 'J':
                args->cov_json = true;
                break;
            case 'U':
                args->update_snapshots = true;
                break;
            case 's':
                args->snapshot_dir = optarg;
                break;
            case 'I':
                args->ci_mode = true;
                break;
            case 'F':
                if (strcmp(optarg, "json") == 0) {
                    args->format = VJ_TEST_OUTPUT_JSON;
                } else if (strcmp(optarg, "junit") == 0) {
                    args->format = VJ_TEST_OUTPUT_JUNIT;
                } else if (strcmp(optarg, "tap") == 0) {
                    args->format = VJ_TEST_OUTPUT_TAP;
                } else if (strcmp(optarg, "markdown") == 0) {
                    args->format = VJ_TEST_OUTPUT_MARKDOWN;
                } else {
                    args->format = VJ_TEST_OUTPUT_TEXT;
                }
                break;
            case 'o':
                args->output_path = optarg;
                break;
            case 'c':
                if (strcmp(optarg, "always") == 0) {
                    args->color_mode = 1;
                } else if (strcmp(optarg, "never") == 0) {
                    args->color_mode = 0;
                } else {
                    args->color_mode = 2;
                }
                break;
            case '?':
            default:
                return false;
        }
    }
    
    // Collect remaining arguments as input paths
    while (optind < argc) {
        args->input_paths[args->input_count++] = argv[optind++];
    }
    
    return true;
}

void vj_test_cli_free_args(VjTestCliArgs* args) {
    if (!args) return;
    vj_heap_free(args->input_paths);
    args->input_paths = nullptr;
    args->input_count = 0;
}

// ============================================================================
// File Discovery
// ============================================================================

static bool is_vj_test_file(const char* path) {
    size_t const len = strlen(path);

    // Check for .test.vj or _test.vj suffix
    if (len > 8) {
        if (strcmp(path + len - 8, ".test.vj") == 0) return true;
        if (strcmp(path + len - 8, "_test.vj") == 0) return true;
    }
    
    // Check if in tests/ directory
    if (strstr(path, "/tests/") && len > 3 && strcmp(path + len - 3, ".vj") == 0) {
        return true;
    }
    
    return false;
}

static int discover_test_files(const char* dir, char*** files, int* count, int* capacity) {
    if (!dir || !files || !count || !capacity || *capacity < 1) return -1;

    std::error_code error;
    std::filesystem::recursive_directory_iterator iterator(
        dir, std::filesystem::directory_options::skip_permission_denied, error);
    if (error) return -1;

    for (const std::filesystem::recursive_directory_iterator end;
         iterator != end; iterator.increment(error)) {
        if (error) {
            error.clear();
            continue;
        }
        if (!iterator->is_regular_file(error) || error) {
            error.clear();
            continue;
        }

        std::string const path = iterator->path().string();
        if (path.size() >= VJ_TEST_MAX_PATH || !is_vj_test_file(path.c_str())) continue;

        {
            if (*count >= *capacity) {
                *capacity *= 2;
                char** resized = vj_heap_realloc(*files, *capacity * sizeof(char*));
                if (!resized) return -1;
                *files = resized;
            }
            (*files)[(*count)++] = vj_heap_strdup(path.c_str());
        }
    }

    return error ? -1 : 0;
}

// ============================================================================
// Main Entry Point
// ============================================================================

static void discover_cli_tests(const VjTestCliArgs* args, char*** files,
                               int* file_count, int* file_capacity,
                               VjTestRunner* runner) {
    if (args->input_count == 0) {
        discover_test_files(".", files, file_count, file_capacity);
    } else {
        for (int index = 0; index < args->input_count; ++index) {
            struct stat status;
            if (stat(args->input_paths[index], &status) != 0) continue;
            if (S_ISDIR(status.st_mode)) {
                discover_test_files(args->input_paths[index], files, file_count, file_capacity);
            } else if (S_ISREG(status.st_mode)) {
                if (*file_count >= *file_capacity) {
                    *file_capacity *= 2;
                    *files = vj_heap_realloc(*files, *file_capacity * sizeof(char*));
                }
                (*files)[(*file_count)++] = vj_heap_strdup(args->input_paths[index]);
            }
        }
    }
    if (!args->quiet) printf("Discovering tests...\n");
    for (int index = 0; index < *file_count; ++index) {
        vj_test_runner_discover(runner, (*files)[index]);
    }
    if (!args->quiet) {
        VjTestDiscovery const* discovery = vj_test_runner_get_discovery(runner);
        printf("Found %d tests in %d files\n\n", discovery->test_count, *file_count);
    }
}

static void print_cli_coverage(const VjTestCliArgs* args, VjCoverageContext* coverage) {
    if (coverage == nullptr) return;
    if (args->cov_text) {
        VjCoverageReport* report = vj_coverage_report(coverage);
        if (report != nullptr) {
            printf("\nCoverage Summary:\n");
            printf("  Lines: %.1f%% (%zu/%zu)\n", report->line_percentage,
                   report->lines_covered, report->lines_total);
            printf("  Functions: %.1f%% (%zu/%zu)\n", report->function_percentage,
                   report->functions_covered, report->functions_total);
            vj_coverage_report_free(report);
        }
    }
    const char* directory = args->coverage_dir != nullptr ? args->coverage_dir : "coverage";
    if (args->cov_html) {
        char path[256];
        snprintf(path, sizeof(path), "%s/index.html", directory);
        vj_coverage_export_html(coverage, path);
        printf("Coverage report: %s\n", path);
    }
    if (args->cov_lcov) {
        char path[256];
        snprintf(path, sizeof(path), "%s/coverage.lcov", directory);
        vj_coverage_export_lcov(coverage, path);
    }
    if (args->cov_json) {
        char path[256];
        snprintf(path, sizeof(path), "%s/coverage.json", directory);
        vj_coverage_export_json(coverage, path);
    }
}

int vj_test_cli_main(int argc, char** argv) {
    VjTestCliArgs args;
    
    if (!vj_test_cli_parse(argc, argv, &args)) {
        vj_test_cli_free_args(&args);
        fprintf(stderr, "Error: Invalid arguments. Use --help for usage.\n");
        return 1;
    }
    
    if (args.show_help) {
        printf("%s", help_text);
        vj_test_cli_free_args(&args);
        return 0;
    }
    
    if (args.show_version) {
        printf("%s", version_text);
        vj_test_cli_free_args(&args);
        return 0;
    }
    
    // Configure test runner
    VjTestRunnerConfig config{};
    config.format = VJ_TEST_REPORT_TEXT;
    config.output_format = args.format;
    config.parallel = args.parallel_jobs > 1;
    config.max_workers = args.parallel_jobs > 0 ? (size_t)args.parallel_jobs : 4;
    config.timeout_ms = static_cast<int>(args.timeout_ms);
    config.filter_pattern = args.filter_pattern;
    config.run_only_marked = args.only_marked;

    VjTestRunner* runner = vj_test_runner_create(&config);
    if (!runner) {
        fprintf(stderr, "Error: Failed to create test runner\n");
        vj_test_cli_free_args(&args);
        return 1;
    }
    
    // Setup coverage if enabled
    VjCoverageContext* coverage = nullptr;
    if (args.enable_coverage) {
        coverage = vj_coverage_create();
        if (coverage) {
            vj_coverage_start(coverage);
        }
    }
    
    // Setup snapshots
    VjSnapshotContext* snapshots = vj_snapshot_create(args.snapshot_dir);
    if (snapshots) {
        snapshots->update_mode = args.update_snapshots;
        snapshots->ci_mode = args.ci_mode;
    }
    
    // Discover test files
    char** test_files = static_cast<char**>(vj_heap_alloc(256 * sizeof(char*)));
    int file_count = 0;
    int file_capacity = 256;
    
    discover_cli_tests(&args, &test_files, &file_count, &file_capacity, runner);
    
    // Run tests
    VjTestResults const* results = vj_test_runner_run(runner);

    // Stop coverage
    if (coverage) {
        vj_coverage_stop(coverage);
    }
    
    // Print results
    FILE* output = stdout;
    FILE* file_output = nullptr;
    
    if (args.output_path) {
        file_output = fopen(args.output_path, "w");
        if (file_output) output = file_output;
    }
    
    if (!args.quiet || results->failed > 0) {
        vj_test_runner_print_results(runner, output);
    }
    
    // Export results
    if (args.format != VJ_TEST_OUTPUT_TEXT) {
        char* export_data = vj_test_runner_export(runner, args.format);
        if (export_data) {
            fprintf(output, "%s", export_data);
            vj_heap_free(export_data);
        }
    }
    
    print_cli_coverage(&args, coverage);
    
    // Print snapshot summary
    if (snapshots && (snapshots->snapshots_added > 0 || snapshots->snapshots_updated > 0 ||
                      snapshots->snapshots_failed > 0)) {
        vj_snapshot_print_summary(snapshots, output);
    }
    
    // Cleanup
    if (file_output) fclose(file_output);

    int const exit_code = (results->failed > 0) ? 1 : 0;

    // Cleanup
    for (int i = 0; i < file_count; i++) {
        vj_heap_free(test_files[i]);
    }
    vj_heap_free(test_files);
    
    if (coverage) vj_coverage_destroy(coverage);
    if (snapshots) vj_snapshot_destroy(snapshots);
    vj_test_runner_destroy(runner);
    vj_test_cli_free_args(&args);
    
    return exit_code;
}
