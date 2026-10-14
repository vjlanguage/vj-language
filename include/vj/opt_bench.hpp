/**
 * @file opt_bench.h
 * @brief Optimization Benchmarking Suite for VJ Language
 *
 * Provides infrastructure for measuring and comparing the effectiveness
 * of optimization passes. Benchmarks measure:
 * - Compilation time impact
 * - Runtime performance improvement
 * - Code size changes
 * - Memory usage
 */

#ifndef VJ_OPT_BENCH_HPP
#define VJ_OPT_BENCH_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// Forward declarations
struct IRModule;
struct IRFunction;
struct VjOptimizer;

// ============================================================================
// Timing Utilities
// ============================================================================

/**
 * @brief High-resolution timer
 */
struct BenchTimer {
    uint64_t start_ns;      /**< Start time in nanoseconds */
    uint64_t end_ns;        /**< End time in nanoseconds */
    uint64_t elapsed_ns;    /**< Elapsed time in nanoseconds */
};

/**
 * @brief Start the timer
 */
void bench_timer_start(BenchTimer* timer);

/**
 * @brief Stop the timer and calculate elapsed time
 */
void bench_timer_stop(BenchTimer* timer);

/**
 * @brief Get elapsed time in milliseconds
 */
double bench_timer_ms(const BenchTimer* timer);

/**
 * @brief Get elapsed time in microseconds
 */
double bench_timer_us(const BenchTimer* timer);

// ============================================================================
// Benchmark Results
// ============================================================================

/**
 * @brief Single benchmark measurement
 */
struct BenchMeasurement {
    const char* name;           /**< Benchmark name */
    double time_ms;             /**< Execution time in ms */
    size_t iterations;          /**< Number of iterations */
    double ops_per_sec;         /**< Operations per second */
    size_t memory_bytes;        /**< Memory used */
};

/**
 * @brief Optimization comparison results
 */
struct OptCompare {
    const char* pass_name;          /**< Optimization pass name */
    double compile_time_before_ms;  /**< Compile time without opt */
    double compile_time_after_ms;   /**< Compile time with opt */
    double runtime_before_ms;       /**< Runtime without opt */
    double runtime_after_ms;        /**< Runtime with opt */
    size_t code_size_before;        /**< Code size without opt */
    size_t code_size_after;         /**< Code size with opt */
    double speedup;                 /**< Runtime speedup factor */
    double size_reduction;          /**< Size reduction percentage */
};

/**
 * @brief Complete benchmark suite results
 */
struct BenchResults {
    BenchMeasurement* measurements;     /**< Individual measurements */
    size_t measurement_count;           /**< Number of measurements */
    OptCompare* comparisons;            /**< Optimization comparisons */
    size_t comparison_count;            /**< Number of comparisons */
    double total_time_ms;               /**< Total benchmark time */
    size_t total_iterations;            /**< Total iterations run */
};

// ============================================================================
// Benchmark Configuration
// ============================================================================

/**
 * @brief Benchmark configuration
 */
struct BenchConfig {
    size_t warmup_iterations;       /**< Warmup iterations before timing */
    size_t min_iterations;          /**< Minimum iterations per benchmark */
    size_t max_iterations;          /**< Maximum iterations */
    double min_time_ms;             /**< Minimum time to run each benchmark */
    bool measure_memory;            /**< Measure memory usage */
    bool compare_opt_levels;        /**< Compare O0/O1/O2/O3 */
    bool compare_individual_passes; /**< Compare each pass individually */
    bool verbose;                   /**< Verbose output */
    FILE* output;                   /**< Output file (NULL for stdout) */
};

// ============================================================================
// Benchmark Test Cases
// ============================================================================

/**
 * @brief Benchmark test function signature
 */
using BenchFunc = void(void* context);

/**
 * @brief Benchmark test case
 */
struct BenchCase {
    const char* name;           /**< Test case name */
    const char* description;    /**< Test description */
    BenchFunc* setup;           /**< Setup function (optional) */
    BenchFunc* benchmark;       /**< Benchmark function */
    BenchFunc* teardown;        /**< Teardown function (optional) */
    void* context;              /**< User context */
};

// ============================================================================
// Benchmark Suite API
// ============================================================================

/**
 * @brief Create benchmark results container
 */
BenchResults* bench_results_create(void);

/**
 * @brief Destroy benchmark results
 */
void bench_results_destroy(BenchResults* results);

/**
 * @brief Get default benchmark configuration
 */
BenchConfig bench_default_config(void);

/**
 * @brief Run a single benchmark case
 */
BenchMeasurement bench_run_case(const BenchCase* test, const BenchConfig* config);

/**
 * @brief Run multiple benchmark cases
 */
BenchResults* bench_run_suite(const BenchCase* tests, size_t count,
                              const BenchConfig* config);

/**
 * @brief Compare optimization levels on a function
 */
OptCompare* bench_compare_opt_levels(struct IRFunction* func,
                                     const BenchConfig* config,
                                     size_t* count);

/**
 * @brief Compare individual optimization passes
 */
OptCompare* bench_compare_passes(struct IRFunction* func,
                                 const BenchConfig* config,
                                 size_t* count);

// ============================================================================
// Built-in Benchmark Cases
// ============================================================================

/**
 * @brief Fibonacci benchmark (tests recursion/tail call)
 */
void bench_fibonacci(void* context);

/**
 * @brief Loop benchmark (tests loop optimizations)
 */
void bench_loop_sum(void* context);

/**
 * @brief Array operations benchmark
 */
void bench_array_ops(void* context);

/**
 * @brief String operations benchmark
 */
void bench_string_ops(void* context);

/**
 * @brief Constant folding benchmark
 */
void bench_constant_fold(void* context);

/**
 * @brief Dead code elimination benchmark
 */
void bench_dead_code(void* context);

/**
 * @brief CSE benchmark
 */
void bench_common_subexpr(void* context);

/**
 * @brief Inlining benchmark
 */
void bench_inlining(void* context);

/**
 * @brief Get built-in benchmark cases
 */
const BenchCase* bench_get_builtin_cases(size_t* count);

// ============================================================================
// Reporting
// ============================================================================

/**
 * @brief Print benchmark results to file
 */
void bench_print_results(const BenchResults* results, FILE* out);

/**
 * @brief Print optimization comparison table
 */
void bench_print_comparison(const OptCompare* comparisons, size_t count,
                            FILE* out);

/**
 * @brief Export results to JSON
 */
bool bench_export_json(const BenchResults* results, const char* filename);

/**
 * @brief Export results to CSV
 */
bool bench_export_csv(const BenchResults* results, const char* filename);

// ============================================================================
// Main Entry Point
// ============================================================================

/**
 * @brief Run complete optimization benchmark suite
 */
int bench_run_optimization_suite(const BenchConfig* config);

#endif /* VJ_OPT_BENCH_H */
