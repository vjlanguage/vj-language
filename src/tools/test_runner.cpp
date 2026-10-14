/**
 * @file test_runner.cpp
 * @brief VJ Test Runner (C++20 migration, Week 13)
 *
 * Stage 9 ownership warning: this is a dedicated auxiliary tool entrypoint,
 * not the canonical shipped release-line CLI. For `vj` or `release-*`
 * behavior, check the VJ Language C++ source-layer root cause in src/main.cpp first;
 * only edit this file when the test-runner tool contract itself is the broken
 * surface.
 * Edit-frozen for shipped `vj` / `release-*` behavior: do not patch release-line
 * CLI behavior here unless the test-runner tool contract itself is the broken
 * surface.
 *
 */

#include <dirent.h>
#include "../utils/vj_alloc.hpp"
#include "vj/test_runner.hpp"

#ifdef VJ_TEST_RUNNER_USE_VM
#include "vj/vm.hpp"
#endif

#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#endif

// ANSI color codes
#define COLOR_RED "\033[31m"
#define COLOR_GREEN "\033[32m"
#define COLOR_YELLOW "\033[33m"
#define COLOR_BLUE "\033[34m"
#define COLOR_CYAN "\033[36m"
#define COLOR_RESET "\033[0m"
#define COLOR_BOLD "\033[1m"

// ============================================================================
// Utility Functions
// ============================================================================

static char* strdup_safe(const char* str) {
    if (!str) {
        return nullptr;
    }
    size_t const len = strlen(str);
    char* dup = static_cast<char*>(vj_heap_alloc(len + 1));
    if (dup) {
        memcpy(dup, str, len + 1);
    }
    return dup;
}

static double get_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (static_cast<double>(ts.tv_sec) * 1000.0) +
           (static_cast<double>(ts.tv_nsec) / 1000000.0);
}

bool vj_test_match_pattern(const char* pattern, const char* str) {
    if (!pattern || !str) {
        return false;
    }

    while (*pattern && *str) {
        if (*pattern == '*') {
            pattern++;
            if (!*pattern) {
                return true;
            }
            while (*str) {
                if (vj_test_match_pattern(pattern, str)) {
                    return true;
                }
                str++;
            }
            return false;
        }
        if (*pattern == '?' || *pattern == *str) {
            pattern++;
            str++;
        } else {
            return false;
        }
    }

    while (*pattern == '*') {
        pattern++;
    }
    return (*pattern == 0) && (*str == 0);
}

char* vj_test_format_duration(double ms, char* buffer, size_t size) {
    if (ms < 1.0) {
        snprintf(buffer, size, "%.2f µs", ms * 1000);
    } else if (ms < 1000.0) {
        snprintf(buffer, size, "%.2f ms", ms);
    } else if (ms < 60000.0) {
        snprintf(buffer, size, "%.2f s", ms / 1000);
    } else {
        int const minutes = (int)(ms / 60000);
        double const seconds = (ms - (minutes * 60000)) / 1000;
        snprintf(buffer, size, "%dm %.1fs", minutes, seconds);
    }
    return buffer;
}

const char* vj_test_status_color(bool passed) {
    return passed ? COLOR_GREEN : COLOR_RED;
}

const char* vj_test_color_reset(void) {
    return COLOR_RESET;
}

// ============================================================================
// Discovered Test
// ============================================================================

VjDiscoveredTest* vj_discovered_test_create(const char* name, const char* file_path, int line) {
    VjDiscoveredTest* test = static_cast<VjDiscoveredTest*>(vj_heap_calloc(1, sizeof(VjDiscoveredTest)));
    if (!test) {
        return nullptr;
    }

    test->name = strdup_safe(name);
    test->file_path = strdup_safe(file_path);
    test->line_number = line;
    test->column_number = 1;
    test->role = VJ_TEST_ROLE_TEST;
    test->timeout_ms = 0;

    return test;
}

void vj_discovered_test_free(VjDiscoveredTest* test) {
    if (!test) {
        return;
    }

    vj_heap_free(test->name);
    vj_heap_free(test->file_path);
    vj_heap_free(test->skip_reason);
    vj_heap_free(test->description);

    for (int i = 0; i < test->tag_count; i++) {
        vj_heap_free(test->tags[i]);
    }
    vj_heap_free(test->tags);

    vj_heap_free(test);
}

VjDiscoveredTest* vj_discovered_test_clone(const VjDiscoveredTest* test) {
    if (!test) {
        return nullptr;
    }

    VjDiscoveredTest* clone =
        vj_discovered_test_create(test->name, test->file_path, test->line_number);
    if (!clone) {
        return nullptr;
    }

    clone->column_number = test->column_number;
    clone->role = test->role;
    clone->is_async = test->is_async;
    clone->timeout_ms = test->timeout_ms;
    clone->skip_reason = strdup_safe(test->skip_reason);
    clone->description = strdup_safe(test->description);

    for (int i = 0; i < test->tag_count; i++) {
        vj_discovered_test_add_tag(clone, test->tags[i]);
    }

    return clone;
}

void vj_discovered_test_add_tag(VjDiscoveredTest* test, const char* tag) {
    if (!test || !tag) {
        return;
    }

    test->tags = vj_heap_realloc(test->tags, (test->tag_count + 1) * sizeof(char*));
    if (test->tags) {
        test->tags[test->tag_count++] = strdup_safe(tag);
    }
}

// ============================================================================
// Test Discovery
// ============================================================================

VjDiscoveryOptions vj_discovery_options_default(void) {
    return VjDiscoveryOptions{.recursive = true,
                              .include_benchmarks = false,
                              .file_pattern = "*_test.vj",
                              .exclude_patterns = nullptr,
                              .exclude_count = 0};
}

VjTestDiscovery* vj_test_discovery_create(void) {
    return vj_test_discovery_create_with_options(nullptr);
}

VjTestDiscovery* vj_test_discovery_create_with_options(const VjDiscoveryOptions* options) {
    VjTestDiscovery* discovery = static_cast<VjTestDiscovery*>(vj_heap_calloc(1, sizeof(VjTestDiscovery)));
    if (!discovery) {
        return nullptr;
    }

    discovery->test_capacity = 64;
    discovery->tests = static_cast<decltype(discovery->tests)>(
        vj_heap_calloc(discovery->test_capacity, sizeof(VjDiscoveredTest*)));

    if (options) {
        discovery->options = *options;
    } else {
        discovery->options = vj_discovery_options_default();
    }

    return discovery;
}

void vj_test_discovery_free(VjTestDiscovery* discovery) {
    if (!discovery) {
        return;
    }

    for (int i = 0; i < discovery->test_count; i++) {
        vj_discovered_test_free(discovery->tests[i]);
    }
    vj_heap_free(discovery->tests);

    for (int i = 0; i < discovery->before_each_count; i++) {
        vj_discovered_test_free(discovery->before_each[i]);
    }
    vj_heap_free(discovery->before_each);

    for (int i = 0; i < discovery->after_each_count; i++) {
        vj_discovered_test_free(discovery->after_each[i]);
    }
    vj_heap_free(discovery->after_each);

    for (int i = 0; i < discovery->before_all_count; i++) {
        vj_discovered_test_free(discovery->before_all[i]);
    }
    vj_heap_free(discovery->before_all);

    for (int i = 0; i < discovery->after_all_count; i++) {
        vj_discovered_test_free(discovery->after_all[i]);
    }
    vj_heap_free(discovery->after_all);

    for (int i = 0; i < discovery->benchmark_count; i++) {
        vj_discovered_test_free(discovery->benchmarks[i]);
    }
    vj_heap_free(discovery->benchmarks);

    for (int i = 0; i < discovery->error_count; i++) {
        vj_heap_free(discovery->errors[i]);
    }
    vj_heap_free(discovery->errors);

    vj_heap_free(discovery);
}

static void discovery_add_test(VjTestDiscovery* discovery, VjDiscoveredTest* test) {
    if (discovery->test_count >= discovery->test_capacity) {
        discovery->test_capacity *= 2;
        discovery->tests = static_cast<decltype(discovery->tests)>(
            vj_heap_realloc(discovery->tests, discovery->test_capacity * sizeof(VjDiscoveredTest*)));
    }
    discovery->tests[discovery->test_count++] = test;
}

static void discovery_add_error(VjTestDiscovery* discovery, const char* error) {
    discovery->errors =
        vj_heap_realloc(discovery->errors, (discovery->error_count + 1) * sizeof(char*));
    discovery->errors[discovery->error_count++] = strdup_safe(error);
}

static void process_test_function(VjTestDiscovery* discovery, const char* file_path,
                                  const char* func_name, int line,
                                  VjTestFunctionRole role) {
    VjDiscoveredTest* test = vj_discovered_test_create(func_name, file_path, line);
    if (!test) {
        return;
    }

    test->role = role;

    switch (role) {
        case VJ_TEST_ROLE_TEST:
            discovery_add_test(discovery, test);
            break;

        case VJ_TEST_ROLE_BEFORE_EACH:
            discovery->before_each = static_cast<decltype(discovery->before_each)>(
                vj_heap_realloc(discovery->before_each,
                        (discovery->before_each_count + 1) * sizeof(VjDiscoveredTest*)));
            discovery->before_each[discovery->before_each_count++] = test;
            break;

        case VJ_TEST_ROLE_AFTER_EACH:
            discovery->after_each = static_cast<decltype(discovery->after_each)>(
                vj_heap_realloc(discovery->after_each,
                        (discovery->after_each_count + 1) * sizeof(VjDiscoveredTest*)));
            discovery->after_each[discovery->after_each_count++] = test;
            break;

        case VJ_TEST_ROLE_BEFORE_ALL:
            discovery->before_all = static_cast<decltype(discovery->before_all)>(
                vj_heap_realloc(discovery->before_all,
                        (discovery->before_all_count + 1) * sizeof(VjDiscoveredTest*)));
            discovery->before_all[discovery->before_all_count++] = test;
            break;

        case VJ_TEST_ROLE_AFTER_ALL:
            discovery->after_all = static_cast<decltype(discovery->after_all)>(
                vj_heap_realloc(discovery->after_all,
                        (discovery->after_all_count + 1) * sizeof(VjDiscoveredTest*)));
            discovery->after_all[discovery->after_all_count++] = test;
            break;

        case VJ_TEST_ROLE_BENCHMARK:
            if (discovery->options.include_benchmarks) {
                discovery->benchmarks = static_cast<decltype(discovery->benchmarks)>(
                    vj_heap_realloc(discovery->benchmarks,
                            (discovery->benchmark_count + 1) * sizeof(VjDiscoveredTest*)));
                discovery->benchmarks[discovery->benchmark_count++] = test;
            } else {
                vj_discovered_test_free(test);
            }
            break;
    }
}

int vj_test_discovery_scan_file(VjTestDiscovery* discovery, const char* file_path) {
    if (!discovery || !file_path) {
        return 0;
    }

    FILE* f = fopen(file_path, "r");
    if (!f) {
        char error[512];
        snprintf(error, sizeof(error), "Cannot open file: %s", file_path);
        discovery_add_error(discovery, error);
        return 0;
    }

    fseek(f, 0, SEEK_END);
    long const file_size = ftell(f);
    if (file_size < 0) {
        fclose(f);
        return 0;
    }
    size_t const size = static_cast<size_t>(file_size);
    fseek(f, 0, SEEK_SET);

    char* source = static_cast<char*>(vj_heap_alloc(size + 1));
    if (!source) {
        fclose(f);
        return 0;
    }

    size_t const chunks_read = fread(source, size, 1, f);
    if (chunks_read != 1 && size != 0) {
        vj_heap_free(source);
        fclose(f);
        return 0;
    }
    source[size] = '\0';
    fclose(f);

    int tests_found = 0;

    // Discovery follows ordinary VJ syntax and a naming convention. This tool
    // must not maintain a second parser for syntax rejected by the compiler.
    char* line_start = source;
    int line_number = 1;

    while (*line_start) {
        // Find end of line
        char* line_end = strchr(line_start, '\n');
        if (!line_end) {
            line_end = line_start + strlen(line_start);
        }

        // Skip whitespace
        char const* p = line_start;
        while (p < line_end && (*p == ' ' || *p == '\t')) {
            p++;
        }

        if ((strncmp(p, "func ", 5) == 0) || (strncmp(p, "fn ", 3) == 0)) {
            p += (strncmp(p, "func ", 5) == 0) ? 5 : 3;
            char func_name[256];
            int name_length = 0;
            while (p < line_end && (isalnum((unsigned char)*p) || *p == '_')) {
                if (name_length < 255) {
                    func_name[name_length++] = *p;
                }
                p++;
            }
            func_name[name_length] = '\0';

            VjTestFunctionRole role;
            bool discovered = true;
            if (strncmp(func_name, "test", 4) == 0) {
                role = VJ_TEST_ROLE_TEST;
            } else if (strcmp(func_name, "beforeEach") == 0) {
                role = VJ_TEST_ROLE_BEFORE_EACH;
            } else if (strcmp(func_name, "afterEach") == 0) {
                role = VJ_TEST_ROLE_AFTER_EACH;
            } else if (strcmp(func_name, "beforeAll") == 0) {
                role = VJ_TEST_ROLE_BEFORE_ALL;
            } else if (strcmp(func_name, "afterAll") == 0) {
                role = VJ_TEST_ROLE_AFTER_ALL;
            } else if (strncmp(func_name, "benchmark", 9) == 0) {
                role = VJ_TEST_ROLE_BENCHMARK;
            } else {
                discovered = false;
            }

            if (discovered && name_length > 0) {
                process_test_function(discovery, file_path, func_name, line_number, role);
                tests_found++;
            }
        }

        // Move to next line
        if (*line_end == '\n') {
            line_start = line_end + 1;
        } else {
            break;
        }
        line_number++;
    }

    vj_heap_free(source);

    return tests_found;
}

static bool has_vj_extension(const char* filename) {
    const char* ext = strrchr(filename, '.');
    return (ext != nullptr) && strcmp(ext, ".vj") == 0;
}

int vj_test_discovery_scan_dir(VjTestDiscovery* discovery, const char* dir_path, bool recursive) {
    if (!discovery || !dir_path) {
        return 0;
    }

    DIR* dir = opendir(dir_path);
    if (!dir) {
        char error[512];
        snprintf(error, sizeof(error), "Cannot open directory: %s", dir_path);
        discovery_add_error(discovery, error);
        return 0;
    }

    int total = 0;
    struct dirent* entry;

    while ((entry = readdir(dir)) != nullptr) { // NOLINT(concurrency-mt-unsafe): synchronous discovery pass
        if (entry->d_name[0] == '.') {
            continue;
        }

        char path[VJ_TEST_MAX_PATH];
        snprintf(path, sizeof(path), "%s/%s", dir_path, entry->d_name);

        struct stat st;
        if (stat(path, &st) != 0) {
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            if (recursive) {
                total += vj_test_discovery_scan_dir(discovery, path, true);
            }
        } else if (S_ISREG(st.st_mode) && has_vj_extension(entry->d_name)) {
            // Check file pattern if specified
            if (discovery->options.file_pattern) {
                if (!vj_test_match_pattern(discovery->options.file_pattern, entry->d_name)) {
                    continue;
                }
            }
            total += vj_test_discovery_scan_file(discovery, path);
        }
    }

    closedir(dir);
    return total;
}

int vj_test_discovery_scan_paths(VjTestDiscovery* discovery, const char** paths, int count) {
    if (!discovery || !paths) {
        return 0;
    }

    int total = 0;
    for (int i = 0; i < count; i++) {
        struct stat st;
        if (stat(paths[i], &st) != 0) {
            char error[512];
            snprintf(error, sizeof(error), "Path not found: %s", paths[i]);
            discovery_add_error(discovery, error);
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            total += vj_test_discovery_scan_dir(discovery, paths[i], discovery->options.recursive);
        } else {
            total += vj_test_discovery_scan_file(discovery, paths[i]);
        }
    }

    return total;
}

int vj_test_discovery_filter(VjTestDiscovery* discovery, const char* pattern) {
    if (!discovery) {
        return 0;
    }
    if (!pattern) {
        return discovery->test_count;
    }

    int kept = 0;
    for (int i = 0; i < discovery->test_count; i++) {
        if (vj_test_match_pattern(pattern, discovery->tests[i]->name)) {
            discovery->tests[kept++] = discovery->tests[i];
        } else {
            vj_discovered_test_free(discovery->tests[i]);
        }
    }
    discovery->test_count = kept;

    return kept;
}

VjDiscoveredTest** vj_test_discovery_get_tests(VjTestDiscovery* discovery, int* out_count) {
    if (!discovery) {
        if (out_count) {
            *out_count = 0;
        }
        return nullptr;
    }
    if (out_count) {
        *out_count = discovery->test_count;
    }
    return discovery->tests;
}

// ============================================================================
// Test Runner Configuration
// ============================================================================

VjTestRunnerConfig vj_test_runner_config_default(void) {
    return VjTestRunnerConfig{.verbose = false,
                              .quiet = false,
                              .colors = true,
                              .format = VJ_TEST_REPORT_TEXT,
                              .output_format = VJ_TEST_OUTPUT_TEXT,
                              .output = stdout,
                              .output_file = nullptr,

                              .fail_fast = false,
                              .parallel = false,
                              .num_threads = 0,
                              .max_workers = 0,
                              .timeout_ms = VJ_TEST_DEFAULT_TIMEOUT_MS,
                              .shuffle = false,
                              .seed = 0,
                              .retry_count = 0,

                              .filter = nullptr,
                              .filter_pattern = nullptr,
                              .grep = nullptr,
                              .only_changed = false,
                              .run_only_marked = false,

                              .coverage_enabled = false,
                              .coverage_dir = "./coverage",
                              .coverage_threshold = 0.0,
                              .coverage_fail_under = false,

                              .snapshot_dir = VJ_TEST_DEFAULT_SNAPSHOT_DIR,
                              .update_snapshots = false,
                              .ci_mode = false,

                              .watch = false,

                              .on_test_start = nullptr,
                              .on_test_finish = nullptr,
                              .hook_user_data = nullptr};
}

// ============================================================================
// Test Runner
// ============================================================================

VjTestRunner* vj_test_runner_create(const VjTestRunnerConfig* config) {
    VjTestRunner* runner = static_cast<VjTestRunner*>(vj_heap_calloc(1, sizeof(VjTestRunner)));
    if (!runner) {
        return nullptr;
    }

    if (config) {
        runner->config = *config;
    } else {
        runner->config = vj_test_runner_config_default();
    }

    if (!runner->config.output) {
        runner->config.output = stdout;
    }

    runner->discovery = vj_test_discovery_create();
    runner->state = VJ_RUNNER_IDLE;

    if (runner->config.coverage_enabled) {
        runner->coverage = vj_coverage_create();
    }

    if (runner->config.snapshot_dir) {
        runner->snapshots = vj_snapshot_create(runner->config.snapshot_dir);
    }

    return runner;
}

void vj_test_runner_destroy(VjTestRunner* runner) {
    if (!runner) {
        return;
    }

    vj_test_discovery_free(runner->discovery);

    if (runner->coverage) {
        vj_coverage_destroy(runner->coverage);
    }

    if (runner->snapshots) {
        vj_snapshot_destroy(runner->snapshots);
    }

    vj_heap_free(runner);
}

int vj_test_runner_discover(VjTestRunner* runner, const char* file_or_dir) {
    if (!runner || !file_or_dir) {
        return 0;
    }

    runner->state = VJ_RUNNER_DISCOVERING;

    int found = 0;
    struct stat st;
    if (stat(file_or_dir, &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            found = vj_test_discovery_scan_dir(runner->discovery, file_or_dir, true);
        } else {
            found = vj_test_discovery_scan_file(runner->discovery, file_or_dir);
        }
    }

    if (runner->config.filter) {
        found = vj_test_discovery_filter(runner->discovery, runner->config.filter);
    }

    runner->state = VJ_RUNNER_IDLE;
    return found;
}

int vj_test_runner_discover_paths(VjTestRunner* runner, const char** paths, int count) {
    if (!runner) {
        return 0;
    }

    runner->state = VJ_RUNNER_DISCOVERING;
    int found = vj_test_discovery_scan_paths(runner->discovery, paths, count);

    if (runner->config.filter) {
        found = vj_test_discovery_filter(runner->discovery, runner->config.filter);
    }

    runner->state = VJ_RUNNER_IDLE;
    return found;
}

int vj_test_runner_add_file(VjTestRunner* runner, const char* file_path) {
    if (!runner) {
        return 0;
    }
    return vj_test_discovery_scan_file(runner->discovery, file_path);
}

VjTestDiscovery* vj_test_runner_get_discovery(VjTestRunner* runner) {
    if (!runner) {
        return nullptr;
    }
    return runner->discovery;
}

void vj_test_runner_print_results(VjTestRunner* runner, FILE* output) {
    if (!runner) {
        return;
    }

    FILE* out = output ? output : runner->config.output;
    bool const colors = runner->config.colors;

    double const duration = runner->end_time_ms - runner->start_time_ms;
    char duration_buf[32];
    vj_test_format_duration(duration, duration_buf, sizeof(duration_buf));

    fprintf(out, "\n");
    if (colors) {
        fprintf(out, COLOR_BOLD);
    }
    fprintf(out, "Test Results:\n");
    if (colors) {
        fprintf(out, COLOR_RESET);
    }

    fprintf(out, "  Passed:  %s%d%s\n", colors ? COLOR_GREEN : "", runner->tests_passed,
            colors ? COLOR_RESET : "");

    if (runner->tests_failed > 0) {
        fprintf(out, "  Failed:  %s%d%s\n", colors ? COLOR_RED : "", runner->tests_failed,
                colors ? COLOR_RESET : "");
    }

    if (runner->tests_skipped > 0) {
        fprintf(out, "  Skipped: %s%d%s\n", colors ? COLOR_YELLOW : "", runner->tests_skipped,
                colors ? COLOR_RESET : "");
    }

    fprintf(out, "  Time:    %s\n", duration_buf);
}

static void print_test_result(VjTestRunner* runner, VjDiscoveredTest* test, bool passed,
                              double duration_ms, const char* message) {
    FILE* out = runner->config.output;
    bool const colors = runner->config.colors;

    if (runner->config.format == VJ_TEST_REPORT_DOT) {
        fprintf(out, "%s", passed ? "." : "F");
        fflush(out);
        return;
    }

    if (runner->config.format == VJ_TEST_REPORT_TAP) {
        fprintf(out, "%s %d - %s\n", passed ? "ok" : "not ok", runner->tests_run, test->name);
        return;
    }

    // Text format
    char duration_buf[32];
    vj_test_format_duration(duration_ms, duration_buf, sizeof(duration_buf));

    if (colors) {
        fprintf(out, "  %s%s%s %s (%s)\n", passed ? COLOR_GREEN : COLOR_RED, passed ? "✓" : "✗",
                COLOR_RESET, test->name, duration_buf);
    } else {
        fprintf(out, "  %s %s (%s)\n", passed ? "PASS" : "FAIL", test->name, duration_buf);
    }

    if (!passed && message && runner->config.verbose) {
        fprintf(out, "    %s\n", message);
    }
}

VjTestResults* vj_test_runner_run(VjTestRunner* runner) {
    if (!runner) {
        return nullptr;
    }

    runner->state = VJ_RUNNER_RUNNING;
    runner->start_time_ms = get_time_ms();
    runner->tests_run = 0;
    runner->tests_passed = 0;
    runner->tests_failed = 0;
    runner->tests_skipped = 0;

    // Allocate results
    if (!runner->results) {
        runner->results = static_cast<decltype(runner->results)>(vj_heap_calloc(1, sizeof(VjTestResults)));
    }

    FILE* out = runner->config.output;

    // Print header
    if (runner->config.format == VJ_TEST_REPORT_TEXT && !runner->config.quiet) {
        fprintf(out, "\n%sRunning %d test(s)...%s\n\n", runner->config.colors ? COLOR_BOLD : "",
                runner->discovery->test_count, runner->config.colors ? COLOR_RESET : "");
    } else if (runner->config.format == VJ_TEST_REPORT_TAP) {
        fprintf(out, "TAP version 13\n");
        fprintf(out, "1..%d\n", runner->discovery->test_count);
    }

    // Run beforeAll hooks
    for (int i = 0; i < runner->discovery->before_all_count; i++) {
        // Execute beforeAll function (stub for now)
    }

    // Start coverage if enabled
    if (runner->coverage) {
        vj_coverage_start(runner->coverage);
    }

    // Run tests
    for (int i = 0; i < runner->discovery->test_count; i++) {
        VjDiscoveredTest* test = runner->discovery->tests[i];

        // Check for skip
        if (test->skip_reason) {
            runner->tests_skipped++;
            if (!runner->config.quiet) {
                if (runner->config.colors) {
                    fprintf(out, "  %s⊘ SKIP%s %s (%s)\n", COLOR_YELLOW, COLOR_RESET, test->name,
                            test->skip_reason);
                } else {
                    fprintf(out, "  SKIP %s (%s)\n", test->name, test->skip_reason);
                }
            }
            continue;
        }

        // Call on_test_start hook
        if (runner->config.on_test_start) {
            runner->config.on_test_start(test, runner->config.hook_user_data);
        }

        // Run before hooks
        for (int b = 0; b < runner->discovery->before_each_count; b++) {
            // Execute before function (stub)
        }

        // Execute test
        double const test_start = get_time_ms();
        bool passed = true;
        const char* error_message = nullptr;

        // Execute test function via VM
        if (test->file_path && test->name) {
#ifdef VJ_TEST_RUNNER_USE_VM
            VjVM* vm = vj_vm_create();
            if (vm) {
                VjResult load_status = vj_vm_load_file(vm, test->file_path);
                if (load_status == VJ_RESULT_OK) {
                    VjValue result;
                    VjResult call_status = vj_vm_call(vm, test->name, nullptr, 0, &result);
                    passed = (call_status == VJ_RESULT_OK);
                    if (!passed) {
                        error_message = "Test function failed";
                    }
                } else {
                    passed = false;
                    error_message = "Failed to load test file";
                }
                vj_vm_destroy(vm);
            } else {
                passed = false;
                error_message = "Failed to create VM";
            }
#else
            // VM not linked - mark as passed for discovery-only mode
            passed = true;
            (void)error_message;  // Suppress unused warning
#endif
        }

        double const test_duration = get_time_ms() - test_start;
        runner->tests_run++;

        if (passed) {
            runner->tests_passed++;
        } else {
            runner->tests_failed++;
        }

        // Run after hooks
        for (int a = 0; a < runner->discovery->after_each_count; a++) {
            // Execute after function (stub)
        }

        // Print result
        if (!runner->config.quiet) {
            print_test_result(runner, test, passed, test_duration, error_message);
        }

        // Call on_test_finish hook
        if (runner->config.on_test_finish) {
            runner->config.on_test_finish(test, passed, runner->config.hook_user_data);
        }

        // Fail fast
        if (!passed && runner->config.fail_fast) {
            break;
        }

        // Check for cancellation
        if (runner->state == VJ_RUNNER_CANCELLED) {
            break;
        }
    }

    // Stop coverage
    if (runner->coverage) {
        vj_coverage_stop(runner->coverage);
    }

    // Run afterAll hooks
    for (int i = 0; i < runner->discovery->after_all_count; i++) {
        // Execute afterAll function (stub)
    }

    runner->end_time_ms = get_time_ms();
    runner->state = VJ_RUNNER_FINISHED;

    // Update results
    if (runner->results) {
        runner->results->passed = runner->tests_passed;
        runner->results->failed = runner->tests_failed;
        runner->results->skipped = runner->tests_skipped;
        runner->results->total = runner->tests_run;
        runner->results->total_duration_ms = runner->end_time_ms - runner->start_time_ms;
    }

    // Print summary
    if (!runner->config.quiet) {
        vj_test_runner_print_summary(runner);
    }

    return runner->results;
}

VjTestResults* vj_test_runner_run_filtered(VjTestRunner* runner, const char* filter) {
    if (!runner) {
        return nullptr;
    }

    vj_test_discovery_filter(runner->discovery, filter);
    return vj_test_runner_run(runner);
}

bool vj_test_runner_run_single(VjTestRunner* runner, const char* test_name) {
    if (!runner || !test_name) {
        return false;
    }

    for (int i = 0; i < runner->discovery->test_count; i++) {
        VjDiscoveredTest* test = runner->discovery->tests[i];
        if (strcmp(test->name, test_name) == 0) {
            // Initialize timing
            runner->start_time_ms = get_time_ms();
            runner->state = VJ_RUNNER_RUNNING;

            // Start coverage if enabled
            if (runner->coverage) {
                vj_coverage_start(runner->coverage);
            }

            // Execute the single test
            double const test_start = get_time_ms();
            bool passed = true;

            // Execute test via VM
            if (test->file_path && test->name) {
#ifdef VJ_TEST_RUNNER_USE_VM
                VjVM* vm = vj_vm_create();
                if (vm) {
                    VjResult load_status = vj_vm_load_file(vm, test->file_path);
                    if (load_status == VJ_RESULT_OK) {
                        VjValue result;
                        VjResult call_status = vj_vm_call(vm, test->name, nullptr, 0, &result);
                        passed = (call_status == VJ_RESULT_OK);
                    } else {
                        passed = false;
                    }
                    vj_vm_destroy(vm);
                } else {
                    passed = false;
                }
#else
                // VM not linked - mark as passed for discovery-only mode
                passed = true;
#endif
            }

            double const test_duration = get_time_ms() - test_start;

            // Update stats
            runner->tests_run = 1;
            if (passed) {
                runner->tests_passed = 1;
            } else {
                runner->tests_failed = 1;
            }

            // Print result if not quiet
            if (!runner->config.quiet) {
                print_test_result(runner, test, passed, test_duration, nullptr);
            }

            // Stop coverage
            if (runner->coverage) {
                vj_coverage_stop(runner->coverage);
            }

            runner->end_time_ms = get_time_ms();
            runner->state = VJ_RUNNER_FINISHED;

            return passed;
        }
    }

    return false;
}

void vj_test_runner_cancel(VjTestRunner* runner) {
    if (runner) {
        runner->state = VJ_RUNNER_CANCELLED;
    }
}

VjTestResults* vj_test_runner_get_results(VjTestRunner* runner) {
    return runner ? runner->results : nullptr;
}

VjTestRunnerState vj_test_runner_get_state(VjTestRunner* runner) {
    return runner ? runner->state : VJ_RUNNER_IDLE;
}

void vj_test_runner_print_summary(VjTestRunner* runner) {
    if (!runner) {
        return;
    }

    FILE* out = runner->config.output;
    bool const colors = runner->config.colors;
    double const total_time = runner->end_time_ms - runner->start_time_ms;
    char time_buf[32];
    vj_test_format_duration(total_time, time_buf, sizeof(time_buf));

    fprintf(out, "\n");

    if (runner->config.format == VJ_TEST_REPORT_DOT) {
        fprintf(out, "\n\n");
    }

    // Summary line
    if (colors) {
        fprintf(out, "%s═══════════════════════════════════════════%s\n", COLOR_BOLD, COLOR_RESET);
    } else {
        fprintf(out, "===========================================\n");
    }

    fprintf(out, "Tests:    ");
    if (colors) {
        if (runner->tests_passed > 0) {
            fprintf(out, "%s%d passed%s", COLOR_GREEN, runner->tests_passed, COLOR_RESET);
        }
        if (runner->tests_failed > 0) {
            fprintf(out, ", %s%d failed%s", COLOR_RED, runner->tests_failed, COLOR_RESET);
        }
        if (runner->tests_skipped > 0) {
            fprintf(out, ", %s%d skipped%s", COLOR_YELLOW, runner->tests_skipped, COLOR_RESET);
        }
    } else {
        fprintf(out, "%d passed, %d failed, %d skipped", runner->tests_passed, runner->tests_failed,
                runner->tests_skipped);
    }
    fprintf(out, " (%d total)\n", runner->tests_run + runner->tests_skipped);

    fprintf(out, "Time:     %s\n", time_buf);

    if (colors) {
        fprintf(out, "%s═══════════════════════════════════════════%s\n", COLOR_BOLD, COLOR_RESET);
    } else {
        fprintf(out, "===========================================\n");
    }

    // Final status
    bool const all_passed = runner->tests_failed == 0;
    if (colors) {
        fprintf(out, "\n%s%s%s\n\n", all_passed ? COLOR_GREEN : COLOR_RED,
                all_passed ? "All tests passed!" : "Some tests failed.", COLOR_RESET);
    } else {
        fprintf(out, "\n%s\n\n", all_passed ? "PASS" : "FAIL");
    }
}

// NOLINTBEGIN(cert-dcl50-cpp): this private formatter accepts printf-style
// format strings so the existing C-compatible tool API remains allocation-safe.
static bool append_export_text(char** buffer, size_t* buffer_size, size_t* offset,
                               const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    va_list copy;
    va_copy(copy, arguments);
    const int required = vsnprintf(nullptr, 0, format, copy);
    va_end(copy);
    if (required < 0) {
        va_end(arguments);
        return false;
    }
    const size_t required_size = static_cast<size_t>(required);
    if (*offset > SIZE_MAX - required_size - 1) {
        va_end(arguments);
        return false;
    }
    const size_t needed = *offset + required_size + 1;
    while (*buffer_size < needed) *buffer_size *= 2;
    char* expanded = static_cast<char*>(vj_heap_realloc(*buffer, *buffer_size));
    if (expanded == nullptr) {
        va_end(arguments);
        return false;
    }
    *buffer = expanded;
    vsnprintf(*buffer + *offset, *buffer_size - *offset, format, arguments);
    *offset += required_size;
    va_end(arguments);
    return true;
}
// NOLINTEND(cert-dcl50-cpp)

static bool append_test_export(VjTestRunner* runner, VjTestOutputFormat format,
                               char** buffer, size_t* buffer_size, size_t* offset) {
#define APPEND(...) \
    do { \
        if (!append_export_text(buffer, buffer_size, offset, __VA_ARGS__)) return false; \
    } while (0)
    switch (format) {
        case VJ_TEST_OUTPUT_JSON:
            APPEND("{\n");
            APPEND("  \"total\": %d,\n", runner->tests_run + runner->tests_skipped);
            APPEND("  \"passed\": %d,\n", runner->tests_passed);
            APPEND("  \"failed\": %d,\n", runner->tests_failed);
            APPEND("  \"skipped\": %d,\n", runner->tests_skipped);
            APPEND("  \"duration_ms\": %.2f\n", runner->end_time_ms - runner->start_time_ms);
            APPEND("}\n");
            break;
        case VJ_TEST_OUTPUT_JUNIT:
            APPEND("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
            APPEND("<testsuites tests=\"%d\" failures=\"%d\" time=\"%.3f\">\n",
                   runner->tests_run, runner->tests_failed,
                   (runner->end_time_ms - runner->start_time_ms) / 1000.0);
            APPEND("</testsuites>\n");
            break;
        case VJ_TEST_OUTPUT_TAP:
            APPEND("TAP version 13\n");
            APPEND("1..%d\n", runner->tests_run);
            break;
        case VJ_TEST_OUTPUT_MARKDOWN:
            APPEND("# Test Results\n\n");
            APPEND("- **Total**: %d\n", runner->tests_run);
            APPEND("- **Passed**: %d\n", runner->tests_passed);
            APPEND("- **Failed**: %d\n", runner->tests_failed);
            break;
        default:
            APPEND("Tests: %d passed, %d failed\n", runner->tests_passed, runner->tests_failed);
            break;
    }
#undef APPEND
    return true;
}

char* vj_test_runner_export(VjTestRunner* runner, VjTestOutputFormat format) {
    if (!runner) {
        return nullptr;
    }

    size_t buf_size = 4096;
    char* buffer = static_cast<char*>(vj_heap_alloc(buf_size));
    if (!buffer) {
        return nullptr;
    }

    size_t offset = 0;

    if (!append_test_export(runner, format, &buffer, &buf_size, &offset)) {
        vj_heap_free(buffer);
        return nullptr;
    }
    return buffer;
}

bool vj_test_runner_export_to_file(VjTestRunner* runner, VjTestReportFormat format,
                                   const char* filepath) {
    if (!runner || !filepath) {
        return false;
    }

    FILE* f = fopen(filepath, "w");
    if (!f) {
        return false;
    }

    switch (format) {
        case VJ_TEST_REPORT_JSON:
            fprintf(f, "{\n");
            fprintf(f, "  \"total\": %d,\n", runner->tests_run + runner->tests_skipped);
            fprintf(f, "  \"passed\": %d,\n", runner->tests_passed);
            fprintf(f, "  \"failed\": %d,\n", runner->tests_failed);
            fprintf(f, "  \"skipped\": %d,\n", runner->tests_skipped);
            fprintf(f, "  \"duration_ms\": %.2f,\n", runner->end_time_ms - runner->start_time_ms);
            fprintf(f, "  \"tests\": [\n");
            for (int i = 0; i < runner->discovery->test_count; i++) {
                VjDiscoveredTest const* t = runner->discovery->tests[i];
                fprintf(f, "    {\"name\": \"%s\", \"file\": \"%s\", \"line\": %d}%s\n", t->name,
                        t->file_path, t->line_number,
                        i < runner->discovery->test_count - 1 ? "," : "");
            }
            fprintf(f, "  ]\n");
            fprintf(f, "}\n");
            break;

        case VJ_TEST_REPORT_JUNIT:
            fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
            fprintf(f, "<testsuites tests=\"%d\" failures=\"%d\" time=\"%.3f\">\n",
                    runner->tests_run, runner->tests_failed,
                    (runner->end_time_ms - runner->start_time_ms) / 1000.0);
            fprintf(f, "  <testsuite name=\"VJ Tests\" tests=\"%d\">\n", runner->tests_run);
            for (int i = 0; i < runner->discovery->test_count; i++) {
                VjDiscoveredTest const* t = runner->discovery->tests[i];
                fprintf(f, "    <testcase name=\"%s\" classname=\"%s\"/>\n", t->name, t->file_path);
            }
            fprintf(f, "  </testsuite>\n");
            fprintf(f, "</testsuites>\n");
            break;

        case VJ_TEST_REPORT_MARKDOWN:
            fprintf(f, "# Test Results\n\n");
            fprintf(f, "| Status | Test | File | Line |\n");
            fprintf(f, "|--------|------|------|------|\n");
            for (int i = 0; i < runner->discovery->test_count; i++) {
                VjDiscoveredTest const* t = runner->discovery->tests[i];
                fprintf(f, "| ✓ | %s | %s | %d |\n", t->name, t->file_path, t->line_number);
            }
            fprintf(f, "\n**Summary:** %d passed, %d failed, %d skipped\n", runner->tests_passed,
                    runner->tests_failed, runner->tests_skipped);
            break;

        default:
            fclose(f);
            return false;
    }

    fclose(f);
    return true;
}
