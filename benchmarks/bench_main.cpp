/**
 * @file bench_main.cpp
 * @brief Optimization Benchmark Runner Main Program
 *
 * Command-line tool to run optimization benchmarks.
 */

extern "C" {
#include "vj/opt_bench.hpp"
}


#include <cstdio>
#include <cstdlib>
#include <cstring>

static void print_usage(const char* program) {
    printf("Usage: %s [options]\n", program);
    printf("\nOptions:\n");
    printf("  -h, --help              Show this help message\n");
    printf("  -v, --verbose           Verbose output\n");
    printf("  -q, --quiet             Quiet mode (minimal output)\n");
    printf("  -n, --iterations N      Set minimum iterations\n");
    printf("  -t, --time MS           Set minimum time per benchmark (ms)\n");
    printf("  --compare-levels        Compare optimization levels (O0-O3)\n");
    printf("  --compare-passes        Compare individual passes\n");
    printf("  --json FILE             Export results to JSON\n");
    printf("  --csv FILE              Export results to CSV\n");
    printf("\n");
}

int main(int argc, char* argv[]) {
    BenchConfig config = bench_default_config();
    const char* json_file = nullptr;
    const char* csv_file = nullptr;
    bool quiet = false;

    // Parse arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            config.verbose = true;
        } else if (strcmp(argv[i], "-q") == 0 || strcmp(argv[i], "--quiet") == 0) {
            quiet = true;
        } else if (strcmp(argv[i], "-n") == 0 || strcmp(argv[i], "--iterations") == 0) {
            if (i + 1 < argc) {
                config.min_iterations = (size_t)atoi(argv[++i]);
            }
        } else if (strcmp(argv[i], "-t") == 0 || strcmp(argv[i], "--time") == 0) {
            if (i + 1 < argc) {
                config.min_time_ms = atof(argv[++i]);
            }
        } else if (strcmp(argv[i], "--compare-levels") == 0) {
            config.compare_opt_levels = true;
        } else if (strcmp(argv[i], "--compare-passes") == 0) {
            config.compare_individual_passes = true;
        } else if (strcmp(argv[i], "--json") == 0) {
            if (i + 1 < argc) {
                json_file = argv[++i];
            }
        } else if (strcmp(argv[i], "--csv") == 0) {
            if (i + 1 < argc) {
                csv_file = argv[++i];
            }
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (quiet) {
        config.verbose = false;
    }

    // Run benchmarks
    int result = bench_run_optimization_suite(&config);

    // Export if requested
    if (result == 0) {
        size_t case_count;
        const BenchCase* cases = bench_get_builtin_cases(&case_count);
        BenchResults* results = bench_run_suite(cases, case_count, &config);

        if (results) {
            if (json_file) {
                if (bench_export_json(results, json_file)) {
                    printf("Results exported to %s\n", json_file);
                } else {
                    fprintf(stderr, "Failed to export JSON to %s\n", json_file);
                }
            }

            if (csv_file) {
                if (bench_export_csv(results, csv_file)) {
                    printf("Results exported to %s\n", csv_file);
                } else {
                    fprintf(stderr, "Failed to export CSV to %s\n", csv_file);
                }
            }

            bench_results_destroy(results);
        }
    }

    return result;
}
