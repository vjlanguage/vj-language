/**
 * @file perf_tracker.h
 * @brief Performance Tracking System
 * 
 * Tracks benchmark performance over time:
 * - Historical data storage
 * - Trend analysis
 * - Regression detection
 * - Performance visualization data
 */

#ifndef VJ_PERF_TRACKER_HPP
#define VJ_PERF_TRACKER_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

// ============================================================================
// Types
// ============================================================================

/**
 * @brief A single performance measurement
 */
struct PerfMeasurement {
    char name[128];           /**< Benchmark name */
    char commit_hash[64];     /**< Git commit hash */
    time_t timestamp;         /**< When measurement was taken */
    
    double mean_ns;           /**< Mean execution time (ns) */
    double stddev_ns;         /**< Standard deviation (ns) */
    double min_ns;            /**< Minimum time */
    double max_ns;            /**< Maximum time */
    double p50_ns;            /**< 50th percentile (median) */
    double p95_ns;            /**< 95th percentile */
    double p99_ns;            /**< 99th percentile */
    
    size_t iterations;        /**< Number of iterations */
    size_t bytes_processed;   /**< Bytes processed (if applicable) */
    double throughput_mbps;   /**< Throughput in MB/s */
};

/**
 * @brief Performance trend analysis
 */
struct PerfTrend {
    char name[128];           /**< Benchmark name */
    
    double current_mean_ns;   /**< Current mean */
    double baseline_mean_ns;  /**< Baseline mean */
    double change_percent;    /**< Change from baseline */
    
    double trend_slope;       /**< Slope of trend line (ns/day) */
    double trend_r_squared;   /**< R² of trend line */
    
    bool is_regressing;       /**< True if performance is degrading */
    bool is_improving;        /**< True if performance is improving */
    bool is_stable;           /**< True if performance is stable */
    
    size_t num_samples;       /**< Number of historical samples */
};

/**
 * @brief Performance tracker context
 */
struct VjPerfTracker;

// ============================================================================
// Tracker Lifecycle
// ============================================================================

/**
 * @brief Create a new performance tracker
 * 
 * @param db_path Path to SQLite database (NULL for in-memory)
 * @return Tracker instance, or NULL on failure
 */
VjPerfTracker* vj_perf_tracker_create(const char* db_path);

/**
 * @brief Destroy performance tracker
 */
void vj_perf_tracker_destroy(VjPerfTracker* tracker);

// ============================================================================
// Recording
// ============================================================================

/**
 * @brief Record a performance measurement
 * 
 * @param tracker Tracker instance
 * @param measurement Measurement to record
 * @return true on success
 */
bool vj_perf_tracker_record(VjPerfTracker* tracker, 
                            const PerfMeasurement* measurement);

/**
 * @brief Record multiple measurements
 * 
 * @param tracker Tracker instance
 * @param measurements Array of measurements
 * @param count Number of measurements
 * @return Number of successfully recorded measurements
 */
size_t vj_perf_tracker_record_batch(VjPerfTracker* tracker,
                                     const PerfMeasurement* measurements,
                                     size_t count);

/**
 * @brief Set the current commit hash for subsequent recordings
 * 
 * @param tracker Tracker instance
 * @param commit_hash Git commit hash (or other identifier)
 */
void vj_perf_tracker_set_commit(VjPerfTracker* tracker, const char* commit_hash);

// ============================================================================
// Querying
// ============================================================================

/**
 * @brief Get the latest measurement for a benchmark
 * 
 * @param tracker Tracker instance
 * @param name Benchmark name
 * @param out Output measurement
 * @return true if found
 */
bool vj_perf_tracker_get_latest(VjPerfTracker* tracker,
                                 const char* name,
                                 PerfMeasurement* out);

/**
 * @brief Get baseline (first) measurement for a benchmark
 * 
 * @param tracker Tracker instance
 * @param name Benchmark name
 * @param out Output measurement
 * @return true if found
 */
bool vj_perf_tracker_get_baseline(VjPerfTracker* tracker,
                                   const char* name,
                                   PerfMeasurement* out);

/**
 * @brief Get historical measurements for a benchmark
 * 
 * @param tracker Tracker instance
 * @param name Benchmark name
 * @param limit Maximum number of measurements (0 = all)
 * @param out Output array (caller allocates)
 * @param out_count Number of measurements returned
 * @return true on success
 */
bool vj_perf_tracker_get_history(VjPerfTracker* tracker,
                                  const char* name,
                                  size_t limit,
                                  PerfMeasurement* out,
                                  size_t* out_count);

/**
 * @brief Get all benchmark names
 * 
 * @param tracker Tracker instance
 * @param names Output array of names (caller allocates)
 * @param max_names Maximum number of names
 * @return Number of names returned
 */
size_t vj_perf_tracker_get_names(VjPerfTracker* tracker,
                                  char names[][128],
                                  size_t max_names);

// ============================================================================
// Analysis
// ============================================================================

/**
 * @brief Analyze trend for a benchmark
 * 
 * @param tracker Tracker instance
 * @param name Benchmark name
 * @param window_days Days of history to analyze
 * @param out Output trend analysis
 * @return true on success
 */
bool vj_perf_tracker_analyze_trend(VjPerfTracker* tracker,
                                    const char* name,
                                    size_t window_days,
                                    PerfTrend* out);

/**
 * @brief Detect regressions across all benchmarks
 * 
 * @param tracker Tracker instance
 * @param threshold_percent Regression threshold (e.g., 5.0 for 5%)
 * @param regressions Output array of regressed benchmark names
 * @param max_regressions Maximum array size
 * @return Number of regressions detected
 */
size_t vj_perf_tracker_detect_regressions(VjPerfTracker* tracker,
                                           double threshold_percent,
                                           char regressions[][128],
                                           size_t max_regressions);

/**
 * @brief Get summary statistics
 * 
 * @param tracker Tracker instance
 * @param total_benchmarks Output: total number of benchmarks
 * @param total_measurements Output: total measurements recorded
 * @param regressed_count Output: number of regressed benchmarks
 * @param improved_count Output: number of improved benchmarks
 */
void vj_perf_tracker_get_summary(VjPerfTracker* tracker,
                                  size_t* total_benchmarks,
                                  size_t* total_measurements,
                                  size_t* regressed_count,
                                  size_t* improved_count);

// ============================================================================
// Export
// ============================================================================

/**
 * @brief Export all data to JSON
 * 
 * @param tracker Tracker instance
 * @param path Output file path
 * @return true on success
 */
bool vj_perf_tracker_export_json(VjPerfTracker* tracker, const char* path);

/**
 * @brief Export trend data for visualization
 * 
 * @param tracker Tracker instance
 * @param name Benchmark name (NULL for all)
 * @param path Output file path
 * @return true on success
 */
bool vj_perf_tracker_export_chart_data(VjPerfTracker* tracker,
                                        const char* name,
                                        const char* path);

/**
 * @brief Generate HTML report
 * 
 * @param tracker Tracker instance
 * @param path Output file path
 * @return true on success
 */
bool vj_perf_tracker_generate_report(VjPerfTracker* tracker, const char* path);

// ============================================================================
// Maintenance
// ============================================================================

/**
 * @brief Prune old measurements
 * 
 * @param tracker Tracker instance
 * @param keep_days Keep measurements from last N days
 * @param keep_min Keep at least N measurements per benchmark
 * @return Number of measurements deleted
 */
size_t vj_perf_tracker_prune(VjPerfTracker* tracker,
                              size_t keep_days,
                              size_t keep_min);

/**
 * @brief Update baseline to current values
 * 
 * @param tracker Tracker instance
 * @return true on success
 */
bool vj_perf_tracker_update_baseline(VjPerfTracker* tracker);

#endif // VJ_PERF_TRACKER_H
