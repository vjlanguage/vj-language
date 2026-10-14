/**
 * @file perf_tracker_interop.cpp
 * @brief C ABI bridge for the C++20 performance tracker implementation.
 */
#include "vj/runtime/perf_tracker_impl.hpp"

#include "vj/perf_tracker.hpp"

VjPerfTracker* vj_perf_tracker_create(const char* db_path) {
    return vj::runtime::perf_tracker_create_impl(db_path);
}

void vj_perf_tracker_destroy(VjPerfTracker* tracker) {
    vj::runtime::perf_tracker_destroy_impl(tracker);
}

bool vj_perf_tracker_record(VjPerfTracker* tracker, const PerfMeasurement* measurement) {
    return vj::runtime::perf_tracker_record_impl(tracker, measurement);
}

size_t vj_perf_tracker_record_batch(VjPerfTracker* tracker, const PerfMeasurement* measurements, size_t count) {
    return vj::runtime::perf_tracker_record_batch_impl(tracker, measurements, count);
}

void vj_perf_tracker_set_commit(VjPerfTracker* tracker, const char* commit_hash) {
    vj::runtime::perf_tracker_set_commit_impl(tracker, commit_hash);
}

bool vj_perf_tracker_get_latest(VjPerfTracker* tracker, const char* name, PerfMeasurement* out) {
    return vj::runtime::perf_tracker_get_latest_impl(tracker, name, out);
}

bool vj_perf_tracker_get_baseline(VjPerfTracker* tracker, const char* name, PerfMeasurement* out) {
    return vj::runtime::perf_tracker_get_baseline_impl(tracker, name, out);
}

bool vj_perf_tracker_get_history(VjPerfTracker* tracker, const char* name, size_t limit, PerfMeasurement* out, size_t* out_count) {
    return vj::runtime::perf_tracker_get_history_impl(tracker, name, limit, out, out_count);
}

size_t vj_perf_tracker_get_names(VjPerfTracker* tracker, char names[][128], size_t max_names) {
    return vj::runtime::perf_tracker_get_names_impl(tracker, names, max_names);
}

bool vj_perf_tracker_analyze_trend(VjPerfTracker* tracker, const char* name, size_t window_days, PerfTrend* out) {
    return vj::runtime::perf_tracker_analyze_trend_impl(tracker, name, window_days, out);
}

size_t vj_perf_tracker_detect_regressions(VjPerfTracker* tracker, double threshold_percent, char regressions[][128], size_t max_regressions) {
    return vj::runtime::perf_tracker_detect_regressions_impl(tracker, threshold_percent, regressions, max_regressions);
}

void vj_perf_tracker_get_summary(VjPerfTracker* tracker, size_t* total_benchmarks, size_t* total_measurements, size_t* regressed_count, size_t* improved_count) {
    vj::runtime::perf_tracker_get_summary_impl(tracker, total_benchmarks, total_measurements, regressed_count, improved_count);
}

bool vj_perf_tracker_export_json(VjPerfTracker* tracker, const char* path) {
    return vj::runtime::perf_tracker_export_json_impl(tracker, path);
}

bool vj_perf_tracker_export_chart_data(VjPerfTracker* tracker, const char* name, const char* path) {
    return vj::runtime::perf_tracker_export_chart_data_impl(tracker, name, path);
}

bool vj_perf_tracker_generate_report(VjPerfTracker* tracker, const char* path) {
    return vj::runtime::perf_tracker_generate_report_impl(tracker, path);
}

size_t vj_perf_tracker_prune(VjPerfTracker* tracker, size_t keep_days, size_t keep_min) {
    return vj::runtime::perf_tracker_prune_impl(tracker, keep_days, keep_min);
}

bool vj_perf_tracker_update_baseline(VjPerfTracker* tracker) {
    return vj::runtime::perf_tracker_update_baseline_impl(tracker);
}
