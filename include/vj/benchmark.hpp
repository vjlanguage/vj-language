/**
 * @file benchmark.h
 * @brief Benchmark framework for vjlanguage performance testing
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides a comprehensive benchmarking framework for measuring
 * and tracking performance of vjlanguage components. It includes:
 * - Warmup iterations for JIT/cache warming
 * - Statistical analysis (mean, stddev, min, max, median)
 * - Multiple output formats (text, JSON, CSV)
 * - Comparison against baseline metrics
 * 
 * @par Example Usage:
 * @code
 * VJBenchmark* bench = vj_benchmark_create("Lexer Benchmarks");
 * 
 * VJ_BENCHMARK(bench, "tokenize_simple", 1000) {
 *     lexer_init(&lexer, source);
 *     while (!lexer_is_at_end(&lexer)) {
 *         lexer_next_token(&lexer);
 *     }
 * }
 * 
 * vj_benchmark_report(bench, stdout, VJ_BENCH_FORMAT_TEXT);
 * vj_benchmark_destroy(bench);
 * @endcode
 * 
 * @see profiler.h for runtime profiling
 */

#ifndef VJ_BENCHMARK_HPP
#define VJ_BENCHMARK_HPP

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// Configuration
// ============================================================================

/** Maximum number of benchmarks in a suite */
#ifndef VJ_BENCH_MAX_BENCHMARKS
    #define VJ_BENCH_MAX_BENCHMARKS 256
#endif

/** Maximum name length for benchmarks */
#ifndef VJ_BENCH_NAME_LENGTH
    #define VJ_BENCH_NAME_LENGTH 128
#endif

/** Default number of warmup iterations */
#ifndef VJ_BENCH_DEFAULT_WARMUP
    #define VJ_BENCH_DEFAULT_WARMUP 10
#endif

/** Default number of benchmark iterations */
#ifndef VJ_BENCH_DEFAULT_ITERATIONS
    #define VJ_BENCH_DEFAULT_ITERATIONS 100
#endif

/** Maximum samples to store for percentile calculations */
#ifndef VJ_BENCH_MAX_SAMPLES
    #define VJ_BENCH_MAX_SAMPLES 10000
#endif

// ============================================================================
// Types
// ============================================================================

/**
 * @brief Output format for benchmark reports
 */
enum VJBenchFormat : int {
    VJ_BENCH_FORMAT_TEXT,    /**< Human-readable text format */
    VJ_BENCH_FORMAT_JSON,    /**< JSON format for parsing */
    VJ_BENCH_FORMAT_CSV,     /**< CSV format for spreadsheets */
    VJ_BENCH_FORMAT_MARKDOWN /**< Markdown table format */
};

/**
 * @brief Result status of a benchmark comparison
 */
enum VJBenchResultStatus : int {
    VJ_BENCH_RESULT_OK,       /**< Performance within tolerance */
    VJ_BENCH_RESULT_IMPROVED, /**< Performance improved */
    VJ_BENCH_RESULT_REGRESSED,/**< Performance regressed */
    VJ_BENCH_RESULT_NO_BASELINE /**< No baseline to compare */
};

/**
 * @brief Statistical results for a single benchmark
 */
struct VJBenchResult {
    char name[VJ_BENCH_NAME_LENGTH]; /**< Benchmark name */
    
    /* Timing statistics (in nanoseconds) */
    uint64_t total_time_ns;    /**< Total time for all iterations */
    uint64_t min_time_ns;      /**< Minimum iteration time */
    uint64_t max_time_ns;      /**< Maximum iteration time */
    double mean_time_ns;       /**< Mean iteration time */
    double stddev_ns;          /**< Standard deviation */
    double median_ns;          /**< Median iteration time */
    double p95_ns;             /**< 95th percentile */
    double p99_ns;             /**< 99th percentile */
    
    /* Throughput metrics */
    double ops_per_sec;        /**< Operations per second */
    size_t bytes_processed;    /**< Total bytes processed (if set) */
    double throughput_mbps;    /**< Throughput in MB/s (if bytes set) */
    
    /* Iteration info */
    size_t iterations;         /**< Number of iterations run */
    size_t warmup_iterations;  /**< Number of warmup iterations */
    
    /* Comparison results */
    VJBenchResultStatus status;      /**< Comparison status */
    double baseline_mean_ns;         /**< Baseline mean (if available) */
    double change_percent;           /**< Percent change from baseline */
};

/**
 * @brief Benchmark suite containing multiple benchmarks
 */
struct VJBenchmark;

/**
 * @brief Function pointer type for benchmark functions
 * 
 * @param userdata User-provided context data
 */
using VJBenchFunc = void(void* userdata);

/**
 * @brief Function pointer for setup/teardown
 * 
 * @param userdata User-provided context data
 */
using VJBenchSetupFunc = void(void* userdata);

// ============================================================================
// Benchmark Suite API
// ============================================================================

/**
 * @defgroup BenchmarkAPI Benchmark Framework API
 * @brief Public interface for performance benchmarking
 * @{
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Create a new benchmark suite
 * 
 * @param name Name of the benchmark suite
 * @return Pointer to new VJBenchmark, or NULL on failure
 */
VJBenchmark* vj_benchmark_create(const char* name);

/**
 * @brief Destroy a benchmark suite and free resources
 * 
 * @param bench Pointer to the benchmark suite
 */
void vj_benchmark_destroy(VJBenchmark* bench);

/**
 * @brief Set the number of warmup iterations for subsequent benchmarks
 * 
 * @param bench Pointer to the benchmark suite
 * @param warmup Number of warmup iterations
 */
void vj_benchmark_set_warmup(VJBenchmark* bench, size_t warmup);

/**
 * @brief Set the default number of iterations for subsequent benchmarks
 * 
 * @param bench Pointer to the benchmark suite
 * @param iterations Number of iterations
 */
void vj_benchmark_set_iterations(VJBenchmark* bench, size_t iterations);

/**
 * @brief Set setup function called before each benchmark
 * 
 * @param bench Pointer to the benchmark suite
 * @param setup Setup function, or NULL to disable
 * @param userdata Context passed to setup function
 */
void vj_benchmark_set_setup(VJBenchmark* bench, VJBenchSetupFunc* setup, void* userdata);

/**
 * @brief Set teardown function called after each benchmark
 * 
 * @param bench Pointer to the benchmark suite
 * @param teardown Teardown function, or NULL to disable
 * @param userdata Context passed to teardown function
 */
void vj_benchmark_set_teardown(VJBenchmark* bench, VJBenchSetupFunc* teardown, void* userdata);

// ============================================================================
// Running Benchmarks
// ============================================================================

/**
 * @brief Run a benchmark with the specified function
 * 
 * @param bench Pointer to the benchmark suite
 * @param name Name of the benchmark
 * @param iterations Number of iterations (0 for default)
 * @param func Function to benchmark
 * @param userdata Context passed to benchmark function
 * @return Pointer to result, or NULL on failure
 */
VJBenchResult* vj_benchmark_run(
    VJBenchmark* bench,
    const char* name,
    size_t iterations,
    VJBenchFunc* func,
    void* userdata
);

/**
 * @brief Run a benchmark and track bytes processed
 * 
 * @param bench Pointer to the benchmark suite
 * @param name Name of the benchmark
 * @param iterations Number of iterations
 * @param bytes_per_iteration Bytes processed per iteration
 * @param func Function to benchmark
 * @param userdata Context passed to benchmark function
 * @return Pointer to result, or NULL on failure
 */
VJBenchResult* vj_benchmark_run_throughput(
    VJBenchmark* bench,
    const char* name,
    size_t iterations,
    size_t bytes_per_iteration,
    VJBenchFunc* func,
    void* userdata
);

/**
 * @brief Begin manual timing for a benchmark
 * 
 * Use with vj_benchmark_end() for benchmarks that need
 * custom timing control.
 * 
 * @param bench Pointer to the benchmark suite
 * @param name Name of the benchmark
 */
void vj_benchmark_begin(VJBenchmark* bench, const char* name);

/**
 * @brief End manual timing and record the sample
 * 
 * @param bench Pointer to the benchmark suite
 * @param name Name of the benchmark (must match begin)
 */
void vj_benchmark_end(VJBenchmark* bench, const char* name);

/**
 * @brief Finalize a manually-timed benchmark
 * 
 * Call after all begin/end pairs to compute statistics.
 * 
 * @param bench Pointer to the benchmark suite
 * @param name Name of the benchmark
 * @return Pointer to result, or NULL on failure
 */
VJBenchResult* vj_benchmark_finalize(VJBenchmark* bench, const char* name);

// ============================================================================
// Results and Reporting
// ============================================================================

/**
 * @brief Get the number of completed benchmarks
 * 
 * @param bench Pointer to the benchmark suite
 * @return Number of benchmarks
 */
size_t vj_benchmark_count(const VJBenchmark* bench);

/**
 * @brief Get a benchmark result by index
 * 
 * @param bench Pointer to the benchmark suite
 * @param index Index of the benchmark (0-based)
 * @return Pointer to result, or NULL if out of bounds
 */
const VJBenchResult* vj_benchmark_get_result(const VJBenchmark* bench, size_t index);

/**
 * @brief Get a benchmark result by name
 * 
 * @param bench Pointer to the benchmark suite
 * @param name Name of the benchmark
 * @return Pointer to result, or NULL if not found
 */
const VJBenchResult* vj_benchmark_find_result(const VJBenchmark* bench, const char* name);

/**
 * @brief Generate a report of all benchmark results
 * 
 * @param bench Pointer to the benchmark suite
 * @param output Output stream (e.g., stdout)
 * @param format Output format
 */
void vj_benchmark_report(const VJBenchmark* bench, FILE* output, VJBenchFormat format);

/**
 * @brief Save benchmark results to a file
 * 
 * @param bench Pointer to the benchmark suite
 * @param filename Path to output file
 * @param format Output format
 * @return true on success, false on failure
 */
bool vj_benchmark_save(const VJBenchmark* bench, const char* filename, VJBenchFormat format);

// ============================================================================
// Baseline Comparison
// ============================================================================

/**
 * @brief Load baseline results from a file
 * 
 * @param bench Pointer to the benchmark suite
 * @param filename Path to baseline file (JSON format)
 * @return true on success, false on failure
 */
bool vj_benchmark_load_baseline(VJBenchmark* bench, const char* filename);

/**
 * @brief Save current results as baseline
 * 
 * @param bench Pointer to the benchmark suite
 * @param filename Path to save baseline
 * @return true on success, false on failure
 */
bool vj_benchmark_save_baseline(const VJBenchmark* bench, const char* filename);

/**
 * @brief Set the regression threshold percentage
 * 
 * If performance degrades by more than this percentage,
 * the benchmark is marked as regressed.
 * 
 * @param bench Pointer to the benchmark suite
 * @param threshold Threshold percentage (e.g., 5.0 for 5%)
 */
void vj_benchmark_set_threshold(VJBenchmark* bench, double threshold);

/**
 * @brief Check if any benchmarks regressed
 * 
 * @param bench Pointer to the benchmark suite
 * @return true if any benchmark regressed, false otherwise
 */
bool vj_benchmark_has_regression(const VJBenchmark* bench);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Get current high-resolution time in nanoseconds
 * 
 * @return Current time in nanoseconds
 */
uint64_t vj_benchmark_now_ns(void);

/**
 * @brief Format a time value for display
 * 
 * Automatically selects appropriate unit (ns, µs, ms, s).
 * 
 * @param ns Time in nanoseconds
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @return Pointer to buffer
 */
char* vj_benchmark_format_time(uint64_t ns, char* buffer, size_t buffer_size);

/**
 * @brief Format a throughput value for display
 * 
 * @param bytes_per_sec Throughput in bytes per second
 * @param buffer Output buffer
 * @param buffer_size Size of output buffer
 * @return Pointer to buffer
 */
char* vj_benchmark_format_throughput(double bytes_per_sec, char* buffer, size_t buffer_size);

/**
 * @brief Prevent compiler from optimizing away a value
 * 
 * Use this to ensure the compiler doesn't optimize away
 * computations in benchmarks.
 * 
 * @param ptr Pointer to value to keep
 */
void vj_benchmark_do_not_optimize(void* ptr);

/**
 * @brief Memory barrier to prevent instruction reordering
 */
void vj_benchmark_clobber_memory(void);

#ifdef __cplusplus
}  // extern "C"
#endif

/** @} */ // end of BenchmarkAPI group

// ============================================================================
// Convenience Macros
// ============================================================================

/**
 * @brief Run a benchmark with inline code
 * 
 * @param bench Benchmark suite
 * @param name Benchmark name
 * @param iters Number of iterations
 * 
 * @code
 * VJ_BENCHMARK(bench, "my_benchmark", 1000) {
 *     // Code to benchmark
 * }
 * @endcode
 */
#define VJ_BENCHMARK(bench, name, iters) \
    for (int _vj_bench_init = (vj_benchmark_begin(bench, name), 1), \
             _vj_bench_iter = 0, \
             _vj_bench_warmup = (bench)->warmup_iterations, \
             _vj_bench_total = (iters) + _vj_bench_warmup; \
         _vj_bench_iter < _vj_bench_total; \
         _vj_bench_iter++, \
         (_vj_bench_iter > _vj_bench_warmup ? vj_benchmark_end(bench, name) : (void)0), \
         (_vj_bench_iter == _vj_bench_total - 1 ? (void)vj_benchmark_finalize(bench, name) : (void)0))

/**
 * @brief Prevent value from being optimized away
 */
#define VJ_BENCH_KEEP(x) vj_benchmark_do_not_optimize(&(x))

/**
 * @brief Memory clobber for benchmarks
 */
#define VJ_BENCH_CLOBBER() vj_benchmark_clobber_memory()

#endif // VJ_BENCHMARK_H
