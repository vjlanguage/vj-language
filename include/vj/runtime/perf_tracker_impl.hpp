#pragma once
/**
 * @file perf_tracker_impl.hpp
 * @brief C++20 performance tracker implementation hooks.
 *
 * Backing implementation in `src/runtime/perf_tracker.cpp`; C callers use
 * `perf_tracker_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#include "vj/perf_tracker.hpp"

namespace vj::runtime {

VjPerfTracker* perf_tracker_create_impl(const char* db_path);
void perf_tracker_destroy_impl(VjPerfTracker* tracker);
bool perf_tracker_record_impl(VjPerfTracker* tracker, const PerfMeasurement* measurement);
size_t perf_tracker_record_batch_impl(VjPerfTracker* tracker, const PerfMeasurement* measurements, size_t count);
void perf_tracker_set_commit_impl(VjPerfTracker* tracker, const char* commit_hash);
bool perf_tracker_get_latest_impl(VjPerfTracker* tracker, const char* name, PerfMeasurement* out);
bool perf_tracker_get_baseline_impl(VjPerfTracker* tracker, const char* name, PerfMeasurement* out);
bool perf_tracker_get_history_impl(VjPerfTracker* tracker, const char* name, size_t limit, PerfMeasurement* out, size_t* out_count);
size_t perf_tracker_get_names_impl(VjPerfTracker* tracker, char names[][128], size_t max_names);
bool perf_tracker_analyze_trend_impl(VjPerfTracker* tracker, const char* name, size_t window_days, PerfTrend* out);
size_t perf_tracker_detect_regressions_impl(VjPerfTracker* tracker, double threshold_percent, char regressions[][128], size_t max_regressions);
void perf_tracker_get_summary_impl(VjPerfTracker* tracker, size_t* total_benchmarks, size_t* total_measurements, size_t* regressed_count, size_t* improved_count);
bool perf_tracker_export_json_impl(VjPerfTracker* tracker, const char* path);
bool perf_tracker_export_chart_data_impl(VjPerfTracker* tracker, const char* name, const char* path);
bool perf_tracker_generate_report_impl(VjPerfTracker* tracker, const char* path);
size_t perf_tracker_prune_impl(VjPerfTracker* tracker, size_t keep_days, size_t keep_min);
bool perf_tracker_update_baseline_impl(VjPerfTracker* tracker);

}  // namespace vj::runtime
