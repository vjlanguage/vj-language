/**
 * @file bench_runner.cpp
 * @brief VJ Language Benchmark Runner
 * 
 * Unified benchmark runner that:
 * - Runs all benchmark suites
 * - Supports filtering by category/name
 * - Outputs in multiple formats
 * - Compares against baselines
 * - Detects regressions
 */

extern "C" {
#include "vj/benchmark.hpp"
}


#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/stat.h>

#ifdef _WIN32
    #include <direct.h>
    #define mkdir(path, mode) _mkdir(path)
#endif

// ============================================================================
// Configuration
// ============================================================================

typedef struct {
    // Execution options
    size_t warmup_iterations;
    size_t min_iterations;
    double min_time_ms;
    bool verbose;
    bool quiet;
    
    // Filtering
    const char* filter_category;  // nullptr = all
    const char* filter_name;      // nullptr = all
    
    // Output
    const char* output_dir;
    bool export_json;
    bool export_csv;
    bool export_markdown;
    
    // Comparison
    const char* baseline_file;
    double regression_threshold;  // Percentage
    bool fail_on_regression;
    
    // Categories to run
    bool run_lexer;
    bool run_parser;
    bool run_compiler;
    bool run_optimizer;
    bool run_runtime;
    bool run_memory;
    bool run_crypto;
    bool run_concurrency;
    bool run_all;
} RunnerConfig;

static RunnerConfig default_config(void) {
    return (RunnerConfig){
        .warmup_iterations = 10,
        .min_iterations = 100,
        .min_time_ms = 100.0,
        .verbose = false,
        .quiet = false,
        
        .filter_category = nullptr,
        .filter_name = nullptr,
        
        .output_dir = "benchmarks/results",
        .export_json = true,
        .export_csv = false,
        .export_markdown = false,
        
        .baseline_file = "benchmarks/baseline.json",
        .regression_threshold = 5.0,  // 5% regression threshold
        .fail_on_regression = false,
        
        .run_lexer = false,
        .run_parser = false,
        .run_compiler = false,
        .run_optimizer = false,
        .run_runtime = false,
        .run_memory = false,
        .run_crypto = false,
        .run_concurrency = false,
        .run_all = true,
    };
}

// ============================================================================
// Result Tracking
// ============================================================================

typedef struct {
    size_t total;
    size_t passed;
    size_t regressed;
    size_t improved;
    size_t no_baseline;
    
    double total_time_ms;
    double fastest_ns;
    double slowest_ns;
    const char* fastest_name;
    const char* slowest_name;
} RunnerStats;

static void stats_init(RunnerStats* stats) {
    memset(stats, 0, sizeof(RunnerStats));
    stats->fastest_ns = 1e18;
    stats->slowest_ns = 0;
}

static void stats_update(RunnerStats* stats, const VJBenchResult* result) {
    stats->total++;
    
    switch (result->status) {
        case VJ_BENCH_RESULT_OK:
        case VJ_BENCH_RESULT_IMPROVED:
            stats->passed++;
            if (result->status == VJ_BENCH_RESULT_IMPROVED) {
                stats->improved++;
            }
            break;
        case VJ_BENCH_RESULT_REGRESSED:
            stats->regressed++;
            break;
        case VJ_BENCH_RESULT_NO_BASELINE:
            stats->no_baseline++;
            stats->passed++;  // New benchmarks count as passed
            break;
    }
    
    stats->total_time_ms += result->mean_time_ns / 1e6;
    
    if (result->mean_time_ns < stats->fastest_ns) {
        stats->fastest_ns = result->mean_time_ns;
        stats->fastest_name = result->name;
    }
    if (result->mean_time_ns > stats->slowest_ns) {
        stats->slowest_ns = result->mean_time_ns;
        stats->slowest_name = result->name;
    }
}

// ============================================================================
// Baseline Management
// ============================================================================

typedef struct {
    char name[128];
    double mean_ns;
    double stddev_ns;
} BaselineEntry;

typedef struct {
    BaselineEntry* entries;
    size_t count;
    size_t capacity;
} Baseline;

static Baseline* baseline_load(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return nullptr;
    
    Baseline* bl = static_cast<Baseline*>(calloc(1, sizeof(Baseline)));
    if (!bl) {
        fclose(f);
        return nullptr;
    }
    
    bl->capacity = 256;
    bl->entries = static_cast<decltype(bl->entries)>(calloc(bl->capacity, sizeof(BaselineEntry)));
    
    // Simple JSON parsing (production would use proper JSON parser)
    char line[512];
    BaselineEntry current = {};
    bool in_benchmark = false;
    
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "\"name\":")) {
            char* start = strchr(line, ':');
            if (start) {
                start = strchr(start, '"');
                if (start) {
                    start++;
                    char* end = strchr(start, '"');
                    if (end) {
                        size_t len = end - start;
                        if (len < sizeof(current.name)) {
                            strncpy(current.name, start, len);
                            current.name[len] = '\0';
                            in_benchmark = true;
                        }
                    }
                }
            }
        } else if (strstr(line, "\"mean_ns\":") && in_benchmark) {
            char* start = strchr(line, ':');
            if (start) {
                current.mean_ns = atof(start + 1);
            }
        } else if (strstr(line, "\"stddev_ns\":") && in_benchmark) {
            char* start = strchr(line, ':');
            if (start) {
                current.stddev_ns = atof(start + 1);
            }
        } else if (strstr(line, "},") && in_benchmark) {
            // End of benchmark entry
            if (bl->count >= bl->capacity) {
                bl->capacity *= 2;
                bl->entries = static_cast<decltype(bl->entries)>(realloc(bl->entries, bl->capacity * sizeof(BaselineEntry)));
            }
            bl->entries[bl->count++] = current;
            memset(&current, 0, sizeof(current));
            in_benchmark = false;
        }
    }
    
    fclose(f);
    return bl;
}

static void baseline_free(Baseline* bl) {
    if (bl) {
        free(bl->entries);
        free(bl);
    }
}

static const BaselineEntry* baseline_find(const Baseline* bl, const char* name) {
    if (!bl) return nullptr;
    
    for (size_t i = 0; i < bl->count; i++) {
        if (strcmp(bl->entries[i].name, name) == 0) {
            return &bl->entries[i];
        }
    }
    return nullptr;
}

// ============================================================================
// Output Generation
// ============================================================================

static void ensure_output_dir(const char* dir) {
    struct stat st = {};
    if (stat(dir, &st) == -1) {
        mkdir(dir, 0755);
    }
}

static char* generate_timestamp(void) {
    static char buffer[32];
    time_t t = time(nullptr);
    struct tm* tm = localtime(&t);
    strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", tm);
    return buffer;
}

static void export_summary_text(const RunnerStats* stats, FILE* f) {
    fprintf(f, "\n");
    fprintf(f, "╔══════════════════════════════════════════════════════════════╗\n");
    fprintf(f, "║                    BENCHMARK SUMMARY                        ║\n");
    fprintf(f, "╠══════════════════════════════════════════════════════════════╣\n");
    fprintf(f, "║  Total benchmarks:  %5zu                                    ║\n", stats->total);
    fprintf(f, "║  Passed:            %5zu                                    ║\n", stats->passed);
    fprintf(f, "║  Regressed:         %5zu                                    ║\n", stats->regressed);
    fprintf(f, "║  Improved:          %5zu                                    ║\n", stats->improved);
    fprintf(f, "║  No baseline:       %5zu                                    ║\n", stats->no_baseline);
    fprintf(f, "╠══════════════════════════════════════════════════════════════╣\n");
    fprintf(f, "║  Total time:        %10.2f ms                            ║\n", stats->total_time_ms);
    if (stats->fastest_name) {
        fprintf(f, "║  Fastest:           %10.2f ns  (%s)\n", 
                stats->fastest_ns, stats->fastest_name);
    }
    if (stats->slowest_name) {
        fprintf(f, "║  Slowest:           %10.2f ns  (%s)\n", 
                stats->slowest_ns, stats->slowest_name);
    }
    fprintf(f, "╚══════════════════════════════════════════════════════════════╝\n");
    
    if (stats->regressed > 0) {
        fprintf(f, "\n⚠️  WARNING: %zu benchmark(s) regressed!\n", stats->regressed);
    }
    if (stats->improved > 0) {
        fprintf(f, "\n✅ %zu benchmark(s) improved!\n", stats->improved);
    }
}

// ============================================================================
// Usage
// ============================================================================

static void print_usage(const char* program) {
    printf("VJ Language Benchmark Runner\n");
    printf("============================\n\n");
    printf("Usage: %s [OPTIONS]\n\n", program);
    printf("Options:\n");
    printf("  -h, --help              Show this help message\n");
    printf("  -v, --verbose           Verbose output\n");
    printf("  -q, --quiet             Quiet mode (minimal output)\n");
    printf("\n");
    printf("Filtering:\n");
    printf("  --category CATEGORY     Run only benchmarks in category\n");
    printf("  --filter NAME           Run only benchmarks matching name\n");
    printf("  --lexer                 Run lexer benchmarks\n");
    printf("  --parser                Run parser benchmarks\n");
    printf("  --compiler              Run compiler benchmarks\n");
    printf("  --optimizer             Run optimizer benchmarks\n");
    printf("  --runtime               Run runtime benchmarks\n");
    printf("  --memory                Run memory benchmarks\n");
    printf("  --crypto                Run crypto benchmarks\n");
    printf("  --concurrency           Run concurrency benchmarks\n");
    printf("\n");
    printf("Execution:\n");
    printf("  -n, --iterations N      Minimum iterations per benchmark\n");
    printf("  -t, --time MS           Minimum time per benchmark (ms)\n");
    printf("  -w, --warmup N          Warmup iterations\n");
    printf("\n");
    printf("Output:\n");
    printf("  --output-dir DIR        Output directory (default: benchmarks/results)\n");
    printf("  --json                  Export results to JSON\n");
    printf("  --csv                   Export results to CSV\n");
    printf("  --markdown              Export results to Markdown\n");
    printf("\n");
    printf("Comparison:\n");
    printf("  --baseline FILE         Baseline file for comparison\n");
    printf("  --threshold PERCENT     Regression threshold (default: 5%%)\n");
    printf("  --fail-on-regression    Exit with error if regression detected\n");
    printf("\n");
    printf("Examples:\n");
    printf("  %s                      Run all benchmarks\n", program);
    printf("  %s --lexer --parser     Run lexer and parser benchmarks\n", program);
    printf("  %s --filter fib         Run benchmarks matching 'fib'\n", program);
    printf("  %s --json --markdown    Export to JSON and Markdown\n", program);
    printf("\n");
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char* argv[]) {
    RunnerConfig config = default_config();
    
    // Parse arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            config.verbose = true;
        } else if (strcmp(argv[i], "-q") == 0 || strcmp(argv[i], "--quiet") == 0) {
            config.quiet = true;
        } else if (strcmp(argv[i], "--category") == 0 && i + 1 < argc) {
            config.filter_category = argv[++i];
            config.run_all = false;
        } else if (strcmp(argv[i], "--filter") == 0 && i + 1 < argc) {
            config.filter_name = argv[++i];
        } else if (strcmp(argv[i], "--lexer") == 0) {
            config.run_lexer = true;
            config.run_all = false;
        } else if (strcmp(argv[i], "--parser") == 0) {
            config.run_parser = true;
            config.run_all = false;
        } else if (strcmp(argv[i], "--compiler") == 0) {
            config.run_compiler = true;
            config.run_all = false;
        } else if (strcmp(argv[i], "--optimizer") == 0) {
            config.run_optimizer = true;
            config.run_all = false;
        } else if (strcmp(argv[i], "--runtime") == 0) {
            config.run_runtime = true;
            config.run_all = false;
        } else if (strcmp(argv[i], "--memory") == 0) {
            config.run_memory = true;
            config.run_all = false;
        } else if (strcmp(argv[i], "--crypto") == 0) {
            config.run_crypto = true;
            config.run_all = false;
        } else if (strcmp(argv[i], "--concurrency") == 0) {
            config.run_concurrency = true;
            config.run_all = false;
        } else if (strcmp(argv[i], "-n") == 0 || strcmp(argv[i], "--iterations") == 0) {
            if (i + 1 < argc) config.min_iterations = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-t") == 0 || strcmp(argv[i], "--time") == 0) {
            if (i + 1 < argc) config.min_time_ms = atof(argv[++i]);
        } else if (strcmp(argv[i], "-w") == 0 || strcmp(argv[i], "--warmup") == 0) {
            if (i + 1 < argc) config.warmup_iterations = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "--output-dir") == 0 && i + 1 < argc) {
            config.output_dir = argv[++i];
        } else if (strcmp(argv[i], "--json") == 0) {
            config.export_json = true;
        } else if (strcmp(argv[i], "--csv") == 0) {
            config.export_csv = true;
        } else if (strcmp(argv[i], "--markdown") == 0) {
            config.export_markdown = true;
        } else if (strcmp(argv[i], "--baseline") == 0 && i + 1 < argc) {
            config.baseline_file = argv[++i];
        } else if (strcmp(argv[i], "--threshold") == 0 && i + 1 < argc) {
            config.regression_threshold = atof(argv[++i]);
        } else if (strcmp(argv[i], "--fail-on-regression") == 0) {
            config.fail_on_regression = true;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }
    
    // Ensure output directory exists
    ensure_output_dir(config.output_dir);
    
    // Load baseline
    Baseline* baseline = baseline_load(config.baseline_file);
    if (baseline && !config.quiet) {
        printf("Loaded baseline with %zu entries from %s\n", 
               baseline->count, config.baseline_file);
    }
    
    // Create benchmark suite
    VJBenchmark* bench = vj_benchmark_create("VJ Language Benchmarks");
    if (!bench) {
        fprintf(stderr, "Failed to create benchmark suite\n");
        baseline_free(baseline);
        return 1;
    }
    
    vj_benchmark_set_warmup(bench, config.warmup_iterations);
    vj_benchmark_set_iterations(bench, config.min_iterations);
    
    // Print header
    if (!config.quiet) {
        printf("\n");
        printf("╔══════════════════════════════════════════════════════════════╗\n");
        printf("║              VJ LANGUAGE BENCHMARK RUNNER                   ║\n");
        printf("╠══════════════════════════════════════════════════════════════╣\n");
        printf("║  Warmup: %4zu iterations                                    ║\n", 
               config.warmup_iterations);
        printf("║  Min iterations: %4zu                                        ║\n", 
               config.min_iterations);
        printf("║  Min time: %.1f ms                                          ║\n", 
               config.min_time_ms);
        if (baseline) {
            printf("║  Baseline: %s                              ║\n", config.baseline_file);
            printf("║  Threshold: %.1f%%                                          ║\n", 
                   config.regression_threshold);
        }
        printf("╚══════════════════════════════════════════════════════════════╝\n");
        printf("\n");
    }
    
    // Run benchmarks
    RunnerStats stats;
    stats_init(&stats);
    
    // Placeholder: actual benchmark execution would go here
    // This would call into the various benchmark files
    
    if (!config.quiet) {
        printf("Running benchmarks...\n\n");
    }
    
    // Get results
    size_t result_count;
    const VJBenchResult* results = vj_benchmark_get_results(bench, &result_count);
    
    // Process results and compare to baseline
    for (size_t i = 0; i < result_count; i++) {
        VJBenchResult result = results[i];
        
        // Compare to baseline
        const BaselineEntry* bl = baseline_find(baseline, result.name);
        if (bl) {
            result.baseline_mean_ns = bl->mean_ns;
            result.change_percent = ((result.mean_time_ns - bl->mean_ns) / bl->mean_ns) * 100.0;
            
            if (result.change_percent > config.regression_threshold) {
                result.status = VJ_BENCH_RESULT_REGRESSED;
            } else if (result.change_percent < -config.regression_threshold) {
                result.status = VJ_BENCH_RESULT_IMPROVED;
            } else {
                result.status = VJ_BENCH_RESULT_OK;
            }
        } else {
            result.status = VJ_BENCH_RESULT_NO_BASELINE;
        }
        
        stats_update(&stats, &result);
    }
    
    // Print results
    if (!config.quiet) {
        vj_benchmark_report(bench, stdout, VJ_BENCH_FORMAT_TEXT);
        export_summary_text(&stats, stdout);
    }
    
    // Export results
    char filename[512];
    const char* timestamp = generate_timestamp();
    
    if (config.export_json) {
        snprintf(filename, sizeof(filename), "%s/benchmark_%s.json", 
                 config.output_dir, timestamp);
        vj_benchmark_export(bench, filename, VJ_BENCH_FORMAT_JSON);
        if (!config.quiet) {
            printf("Exported JSON: %s\n", filename);
        }
        
        // Also update current.json
        snprintf(filename, sizeof(filename), "%s/current.json", config.output_dir);
        vj_benchmark_export(bench, filename, VJ_BENCH_FORMAT_JSON);
    }
    
    if (config.export_csv) {
        snprintf(filename, sizeof(filename), "%s/benchmark_%s.csv", 
                 config.output_dir, timestamp);
        vj_benchmark_export(bench, filename, VJ_BENCH_FORMAT_CSV);
        if (!config.quiet) {
            printf("Exported CSV: %s\n", filename);
        }
    }
    
    if (config.export_markdown) {
        snprintf(filename, sizeof(filename), "%s/benchmark_%s.md", 
                 config.output_dir, timestamp);
        vj_benchmark_export(bench, filename, VJ_BENCH_FORMAT_MARKDOWN);
        if (!config.quiet) {
            printf("Exported Markdown: %s\n", filename);
        }
    }
    
    // Cleanup
    vj_benchmark_destroy(bench);
    baseline_free(baseline);
    
    // Return error if regression detected and configured to fail
    if (config.fail_on_regression && stats.regressed > 0) {
        fprintf(stderr, "\n❌ FAILED: %zu regression(s) detected\n", stats.regressed);
        return 1;
    }
    
    return 0;
}
