/**
 * @file perf_tracker.cpp
 * @brief Performance Tracking System Implementation
 */

#include "vj/runtime/perf_tracker_impl.hpp"

#include "../utils/vj_alloc.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <ctime>
#include <time.h>
#include "vendor/yyjson/src/yyjson.h"

namespace vj::runtime::detail {

// ============================================================================
// Internal Types
// ============================================================================

#define MAX_BENCHMARKS 1024
#define MAX_HISTORY 1000

struct BenchmarkData {
    char name[128];
    PerfMeasurement* history;
    size_t history_count;
    size_t history_capacity;
    PerfMeasurement baseline;
    bool has_baseline;
};

struct PerfTrackerState {
    char db_path[256];
    char current_commit[64];
    
    BenchmarkData benchmarks[MAX_BENCHMARKS];
    size_t benchmark_count;
    
    size_t total_measurements;
};

// ============================================================================
// Helper Functions
// ============================================================================

// This implementation exposes a C ABI; preserve explicit internal linkage
// for its file-local helper routines.
// NOLINTBEGIN(misc-use-anonymous-namespace)

static BenchmarkData* find_benchmark(PerfTrackerState* tracker, const char* name) {
    for (size_t i = 0; i < tracker->benchmark_count; i++) {
        if (strcmp(tracker->benchmarks[i].name, name) == 0) {
            return &tracker->benchmarks[i];
        }
    }
    return nullptr;
}

static BenchmarkData* find_or_create_benchmark(PerfTrackerState* tracker, const char* name) {
    BenchmarkData* bd = find_benchmark(tracker, name);
    if (bd) return bd;
    
    if (tracker->benchmark_count >= MAX_BENCHMARKS) {
        return nullptr;
    }
    
    bd = &tracker->benchmarks[tracker->benchmark_count++];
    strncpy(bd->name, name, sizeof(bd->name) - 1);
    bd->history = nullptr;
    bd->history_count = 0;
    bd->history_capacity = 0;
    bd->has_baseline = false;
    
    return bd;
}

static void add_to_history(BenchmarkData* bd, const PerfMeasurement* m) {
    if (bd->history_count >= bd->history_capacity) {
        size_t new_cap = bd->history_capacity == 0 ? 64 : bd->history_capacity * 2;
        if (new_cap > MAX_HISTORY) new_cap = MAX_HISTORY;
        
        PerfMeasurement* new_history = static_cast<PerfMeasurement*>(vj_heap_realloc(bd->history, 
                                                new_cap * sizeof(PerfMeasurement)));
        if (!new_history) return;
        
        bd->history = new_history;
        bd->history_capacity = new_cap;
    }
    
    // If at max, shift out oldest
    if (bd->history_count >= MAX_HISTORY) {
        memmove(bd->history, bd->history + 1, 
                (MAX_HISTORY - 1) * sizeof(PerfMeasurement));
        bd->history_count = MAX_HISTORY - 1;
    }
    
    bd->history[bd->history_count++] = *m;
    
    if (!bd->has_baseline) {
        bd->baseline = *m;
        bd->has_baseline = true;
    }
}

// Linear regression helper
static void linear_regression(const double* x, const double* y, size_t n,
                              double* slope, double* r_squared) {
    if (n < 2) {
        *slope = 0;
        *r_squared = 0;
        return;
    }

    double sum_x = 0;
    double sum_y = 0;
    double sum_xy = 0;
    double sum_xx = 0;
    for (size_t i = 0; i < n; i++) {
        sum_x += x[i];
        sum_y += y[i];
        sum_xy += x[i] * y[i];
        sum_xx += x[i] * x[i];
    }

    double const n_d = (double)n;
    double const denom = (n_d * sum_xx) - (sum_x * sum_x);
    if (fabs(denom) < 1e-10) {
        *slope = 0;
        *r_squared = 0;
        return;
    }

    *slope = ((n_d * sum_xy) - (sum_x * sum_y)) / denom;
    double const intercept = (sum_y - (*slope * sum_x)) / n_d;

    // Calculate R²
    double const mean_y = sum_y / n_d;
    double ss_tot = 0;
    double ss_res = 0;
    for (size_t i = 0; i < n; i++) {
        double const y_pred = (*slope * x[i]) + intercept;
        ss_res += (y[i] - y_pred) * (y[i] - y_pred);
        ss_tot += (y[i] - mean_y) * (y[i] - mean_y);
    }

    *r_squared = (ss_tot > 0) ? (1.0 - (ss_res / ss_tot)) : 0;
}

// ============================================================================
// JSON Loading Helper
// ============================================================================

static bool load_tracker_from_json(PerfTrackerState* tracker, FILE* f) {
    // Read entire file into memory
    fseek(f, 0, SEEK_END);
    long const file_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    if (file_size <= 0 || file_size > (long)10 * 1024 * 1024) {  // Max 10MB
        return false;
    }
    
    char* json_str = static_cast<char*>(vj_heap_alloc(file_size + 1));
    if (!json_str) return false;

    size_t const read = fread(json_str, 1, file_size, f);
    json_str[read] = '\0';
    
    // Parse JSON
    yyjson_doc* doc = yyjson_read(json_str, read, 0);
    vj_heap_free(json_str);

    if (!doc) return false;

    yyjson_val* root = yyjson_doc_get_root(doc);
    if (!root || !yyjson_is_obj(root)) {
        yyjson_doc_free(doc);
        return false;
    }

    // Load total measurements
    yyjson_val* total = yyjson_obj_get(root, "total_measurements");
    if (total && yyjson_is_num(total)) {
        tracker->total_measurements = (size_t)yyjson_get_uint(total);
    }

    // Load benchmarks
    yyjson_val* benchmarks = yyjson_obj_get(root, "benchmarks");
    if (benchmarks && yyjson_is_arr(benchmarks)) {
        yyjson_arr_iter benchmark_iter = yyjson_arr_iter_with(benchmarks);
        yyjson_val* benchmark = nullptr;
        while ((benchmark = yyjson_arr_iter_next(&benchmark_iter))) {
            if (tracker->benchmark_count >= MAX_BENCHMARKS) break;

            yyjson_val* name = yyjson_obj_get(benchmark, "name");
            if (!name || !yyjson_is_str(name)) continue;

            BenchmarkData* bd = find_or_create_benchmark(tracker, yyjson_get_str(name));
            if (!bd) continue;

            // Load baseline
            yyjson_val* baseline_mean = yyjson_obj_get(benchmark, "baseline_mean_ns");
            if (baseline_mean && yyjson_is_num(baseline_mean)) {
                bd->baseline.mean_ns = yyjson_get_real(baseline_mean);
                bd->has_baseline = true;
            }

            // Load history
            yyjson_val* history = yyjson_obj_get(benchmark, "history");
            if (history && yyjson_is_arr(history)) {
                yyjson_arr_iter history_iter = yyjson_arr_iter_with(history);
                yyjson_val* entry = nullptr;
                while ((entry = yyjson_arr_iter_next(&history_iter))) {
                    if (bd->history_count >= MAX_HISTORY) break;

                    yyjson_val* timestamp = yyjson_obj_get(entry, "timestamp");
                    yyjson_val* mean_ns = yyjson_obj_get(entry, "mean_ns");

                    if (!timestamp || !mean_ns) continue;
                    if (!yyjson_is_num(timestamp) || !yyjson_is_num(mean_ns)) continue;

                    PerfMeasurement m = {};
                    strncpy(m.name, bd->name, sizeof(m.name) - 1);
                    m.timestamp = (time_t)yyjson_get_sint(timestamp);
                    m.mean_ns = yyjson_get_real(mean_ns);

                    add_to_history(bd, &m);
                }
            }

            // Load latest details if available
            yyjson_val* latest = yyjson_obj_get(benchmark, "latest");
            if (latest && yyjson_is_obj(latest) && bd->history_count > 0) {
                PerfMeasurement* last = &bd->history[bd->history_count - 1];

                yyjson_val* stddev = yyjson_obj_get(latest, "stddev_ns");
                if (stddev && yyjson_is_num(stddev)) {
                    last->stddev_ns = yyjson_get_real(stddev);
                }

                yyjson_val* min_ns = yyjson_obj_get(latest, "min_ns");
                if (min_ns && yyjson_is_num(min_ns)) {
                    last->min_ns = yyjson_get_real(min_ns);
                }

                yyjson_val* max_ns = yyjson_obj_get(latest, "max_ns");
                if (max_ns && yyjson_is_num(max_ns)) {
                    last->max_ns = yyjson_get_real(max_ns);
                }

                yyjson_val* commit = yyjson_obj_get(latest, "commit");
                if (commit && yyjson_is_str(commit)) {
                    strncpy(last->commit_hash, yyjson_get_str(commit),
                            sizeof(last->commit_hash) - 1);
                }
            }
        }
    }

    yyjson_doc_free(doc);
    return true;
}

// NOLINTEND(misc-use-anonymous-namespace)

// Forward declarations for internal cross-calls
bool perf_tracker_export_json_state(PerfTrackerState* tracker, const char* path);
bool perf_tracker_record_state(PerfTrackerState* tracker, const PerfMeasurement* measurement);
void perf_tracker_get_summary_state(PerfTrackerState* tracker, size_t* total_benchmarks, size_t* total_measurements, size_t* regressed_count, size_t* improved_count);

// ============================================================================
// Tracker Lifecycle
// ============================================================================

PerfTrackerState* perf_tracker_create_state(const char* db_path) {
    PerfTrackerState* tracker = static_cast<PerfTrackerState*>(vj_heap_calloc(1, sizeof(PerfTrackerState)));
    if (!tracker) return nullptr;
    
    if (db_path) {
        strncpy(tracker->db_path, db_path, sizeof(tracker->db_path) - 1);
        
        // Try to load existing data from JSON
        FILE* f = fopen(db_path, "r");
        if (f) {
            if (!load_tracker_from_json(tracker, f)) {
                // Failed to load, but that's okay - start fresh
                tracker->benchmark_count = 0;
                tracker->total_measurements = 0;
            }
            fclose(f);
        }
    }
    
    return tracker;
}

void perf_tracker_destroy_state(PerfTrackerState* tracker) {
    if (!tracker) return;
    
    // Save data if path specified
    if (tracker->db_path[0]) {
        perf_tracker_export_json_state(tracker, tracker->db_path);
    }
    
    // Free history arrays
    for (size_t i = 0; i < tracker->benchmark_count; i++) {
        vj_heap_free(tracker->benchmarks[i].history);
    }
    
    vj_heap_free(tracker);
}

// ============================================================================
// Recording
// ============================================================================

bool perf_tracker_record_state(PerfTrackerState* tracker, 
                            const PerfMeasurement* measurement) {
    if (!tracker || !measurement) return false;
    
    BenchmarkData* bd = find_or_create_benchmark(tracker, measurement->name);
    if (!bd) return false;

    PerfMeasurement m = *measurement;

    // Set timestamp if not set
    if (m.timestamp == 0) {
        m.timestamp = time(nullptr);
    }
    
    // Set commit if available
    if (m.commit_hash[0] == '\0' && tracker->current_commit[0]) {
        strncpy(m.commit_hash, tracker->current_commit, sizeof(m.commit_hash) - 1);
    }
    
    add_to_history(bd, &m);
    tracker->total_measurements++;
    
    return true;
}

size_t perf_tracker_record_batch_state(PerfTrackerState* tracker,
                                     const PerfMeasurement* measurements,
                                     size_t count) {
    size_t recorded = 0;
    for (size_t i = 0; i < count; i++) {
        if (perf_tracker_record_state(tracker, &measurements[i])) {
            recorded++;
        }
    }
    return recorded;
}

void perf_tracker_set_commit_state(PerfTrackerState* tracker, const char* commit_hash) {
    if (tracker && commit_hash) {
        strncpy(tracker->current_commit, commit_hash, 
                sizeof(tracker->current_commit) - 1);
    }
}

// ============================================================================
// Querying
// ============================================================================

bool perf_tracker_get_latest_state(PerfTrackerState* tracker,
                                 const char* name,
                                 PerfMeasurement* out) {
    if (!tracker || !name || !out) return false;

    BenchmarkData const* bd = find_benchmark(tracker, name);
    if (!bd || bd->history_count == 0) return false;
    
    *out = bd->history[bd->history_count - 1];
    return true;
}

bool perf_tracker_get_baseline_state(PerfTrackerState* tracker,
                                   const char* name,
                                   PerfMeasurement* out) {
    if (!tracker || !name || !out) return false;

    BenchmarkData const* bd = find_benchmark(tracker, name);
    if (!bd || !bd->has_baseline) return false;
    
    *out = bd->baseline;
    return true;
}

bool perf_tracker_get_history_state(PerfTrackerState* tracker,
                                  const char* name,
                                  size_t limit,
                                  PerfMeasurement* out,
                                  size_t* out_count) {
    if (!tracker || !name || !out || !out_count) return false;

    BenchmarkData const* bd = find_benchmark(tracker, name);
    if (!bd) {
        *out_count = 0;
        return true;
    }
    
    size_t count = bd->history_count;
    if (limit > 0 && limit < count) {
        count = limit;
    }
    
    // Copy from end (most recent)
    size_t const start = bd->history_count - count;
    for (size_t i = 0; i < count; i++) {
        out[i] = bd->history[start + i];
    }
    
    *out_count = count;
    return true;
}

size_t perf_tracker_get_names_state(PerfTrackerState* tracker,
                                  char names[][128],
                                  size_t max_names) {
    if (!tracker || !names) return 0;

    size_t count = tracker->benchmark_count;
    count = std::min(count, max_names);

    for (size_t i = 0; i < count; i++) {
        strncpy(names[i], tracker->benchmarks[i].name, 127);
        names[i][127] = '\0';
    }
    
    return count;
}

// ============================================================================
// Analysis
// ============================================================================

bool perf_tracker_analyze_trend_state(PerfTrackerState* tracker,
                                    const char* name,
                                    size_t window_days,
                                    PerfTrend* out) {
    if (!tracker || !name || !out) return false;

    BenchmarkData const* bd = find_benchmark(tracker, name);
    if (!bd || bd->history_count < 2) return false;
    
    memset(out, 0, sizeof(PerfTrend));
    strncpy(out->name, name, sizeof(out->name) - 1);
    
    // Get samples within window
    time_t const now = time(nullptr);
    time_t const cutoff = now - (time_t)(window_days * 24 * 60 * 60);

    double* x = static_cast<double*>(vj_heap_alloc(bd->history_count * sizeof(double)));
    double* y = static_cast<double*>(vj_heap_alloc(bd->history_count * sizeof(double)));
    size_t n = 0;
    
    for (size_t i = 0; i < bd->history_count; i++) {
        if (bd->history[i].timestamp >= cutoff) {
            // Days from first sample
            x[n] = (double)(bd->history[i].timestamp - cutoff) / (24.0 * 60 * 60);
            y[n] = bd->history[i].mean_ns;
            n++;
        }
    }
    
    out->num_samples = n;
    
    if (n > 0) {
        out->current_mean_ns = y[n - 1];
    }
    
    if (bd->has_baseline) {
        out->baseline_mean_ns = bd->baseline.mean_ns;
        if (bd->baseline.mean_ns > 0) {
            out->change_percent = ((out->current_mean_ns - bd->baseline.mean_ns) 
                                   / bd->baseline.mean_ns) * 100.0;
        }
    }
    
    if (n >= 2) {
        linear_regression(x, y, n, &out->trend_slope, &out->trend_r_squared);
        
        // Determine trend status
        // Slope is ns/day, so positive means getting slower
        double daily_change_percent = 0;
        if (out->current_mean_ns > 0) {
            daily_change_percent = (out->trend_slope / out->current_mean_ns) * 100.0;
        }
        
        if (daily_change_percent > 0.1) {  // Getting slower by > 0.1%/day
            out->is_regressing = true;
        } else if (daily_change_percent < -0.1) {  // Getting faster
            out->is_improving = true;
        } else {
            out->is_stable = true;
        }
    } else {
        out->is_stable = true;
    }
    
    vj_heap_free(x);
    vj_heap_free(y);
    
    return true;
}

size_t perf_tracker_detect_regressions_state(PerfTrackerState* tracker,
                                           double threshold_percent,
                                           char regressions[][128],
                                           size_t max_regressions) {
    if (!tracker || !regressions) return 0;
    
    size_t count = 0;
    
    for (size_t i = 0; i < tracker->benchmark_count && count < max_regressions; i++) {
        BenchmarkData* bd = &tracker->benchmarks[i];
        if (!bd->has_baseline || bd->history_count == 0) continue;

        PerfMeasurement const* latest = &bd->history[bd->history_count - 1];
        double const baseline = bd->baseline.mean_ns;

        if (baseline > 0) {
            double const change = ((latest->mean_ns - baseline) / baseline) * 100.0;
            if (change > threshold_percent) {
                strncpy(regressions[count], bd->name, 127);
                regressions[count][127] = '\0';
                count++;
            }
        }
    }
    
    return count;
}

void perf_tracker_get_summary_state(PerfTrackerState* tracker,
                                  size_t* total_benchmarks,
                                  size_t* total_measurements,
                                  size_t* regressed_count,
                                  size_t* improved_count) {
    if (!tracker) return;
    
    if (total_benchmarks) *total_benchmarks = tracker->benchmark_count;
    if (total_measurements) *total_measurements = tracker->total_measurements;

    size_t regressed = 0;
    size_t improved = 0;

    for (size_t i = 0; i < tracker->benchmark_count; i++) {
        BenchmarkData const* bd = &tracker->benchmarks[i];
        if (!bd->has_baseline || bd->history_count == 0) continue;

        PerfMeasurement const* latest = &bd->history[bd->history_count - 1];
        double const baseline = bd->baseline.mean_ns;

        if (baseline > 0) {
            double const change = ((latest->mean_ns - baseline) / baseline) * 100.0;
            if (change > 5.0) {
                regressed++;
            } else if (change < -5.0) {
                improved++;
            }
        }
    }
    
    if (regressed_count) *regressed_count = regressed;
    if (improved_count) *improved_count = improved;
}

// ============================================================================
// Export
// ============================================================================

bool perf_tracker_export_json_state(PerfTrackerState* tracker, const char* path) {
    if (!tracker || !path) return false;
    
    FILE* f = fopen(path, "w");
    if (!f) return false;
    
    fprintf(f, "{\n");
    fprintf(f, "  \"generated\": %ld,\n", (long)time(nullptr));
    fprintf(f, "  \"benchmark_count\": %zu,\n", tracker->benchmark_count);
    fprintf(f, "  \"total_measurements\": %zu,\n", tracker->total_measurements);
    fprintf(f, "  \"benchmarks\": [\n");
    
    for (size_t i = 0; i < tracker->benchmark_count; i++) {
        BenchmarkData* bd = &tracker->benchmarks[i];
        
        fprintf(f, "    {\n");
        fprintf(f, "      \"name\": \"%s\",\n", bd->name);
        fprintf(f, "      \"sample_count\": %zu,\n", bd->history_count);
        
        if (bd->has_baseline) {
            fprintf(f, "      \"baseline_mean_ns\": %.2f,\n", bd->baseline.mean_ns);
        }
        
        if (bd->history_count > 0) {
            PerfMeasurement* latest = &bd->history[bd->history_count - 1];
            fprintf(f, "      \"latest\": {\n");
            fprintf(f, "        \"mean_ns\": %.2f,\n", latest->mean_ns);
            fprintf(f, "        \"stddev_ns\": %.2f,\n", latest->stddev_ns);
            fprintf(f, "        \"min_ns\": %.2f,\n", latest->min_ns);
            fprintf(f, "        \"max_ns\": %.2f,\n", latest->max_ns);
            fprintf(f, "        \"timestamp\": %ld,\n", (long)latest->timestamp);
            fprintf(f, "        \"commit\": \"%s\"\n", latest->commit_hash);
            fprintf(f, "      },\n");
            
            // Change from baseline
            if (bd->has_baseline && bd->baseline.mean_ns > 0) {
                double const change =
                    ((latest->mean_ns - bd->baseline.mean_ns) / bd->baseline.mean_ns) * 100.0;
                fprintf(f, "      \"change_percent\": %.2f,\n", change);
            }
        }
        
        // History array
        fprintf(f, "      \"history\": [\n");
        for (size_t j = 0; j < bd->history_count; j++) {
            PerfMeasurement const* m = &bd->history[j];
            fprintf(f, "        {\"timestamp\": %ld, \"mean_ns\": %.2f}%s\n",
                    (long)m->timestamp, m->mean_ns,
                    j < bd->history_count - 1 ? "," : "");
        }
        fprintf(f, "      ]\n");
        
        fprintf(f, "    }%s\n", i < tracker->benchmark_count - 1 ? "," : "");
    }
    
    fprintf(f, "  ]\n");
    fprintf(f, "}\n");
    
    fclose(f);
    return true;
}

bool perf_tracker_export_chart_data_state(PerfTrackerState* tracker,
                                        const char* name,
                                        const char* path) {
    if (!tracker || !path) return false;
    
    FILE* f = fopen(path, "w");
    if (!f) return false;
    
    // CSV format for easy charting
    fprintf(f, "timestamp,benchmark,mean_ns,stddev_ns\n");
    
    for (size_t i = 0; i < tracker->benchmark_count; i++) {
        BenchmarkData* bd = &tracker->benchmarks[i];
        
        // Filter by name if specified
        if (name && strstr(bd->name, name) == nullptr) continue;
        
        for (size_t j = 0; j < bd->history_count; j++) {
            PerfMeasurement const* m = &bd->history[j];
            fprintf(f, "%ld,%s,%.2f,%.2f\n",
                    (long)m->timestamp, bd->name, m->mean_ns, m->stddev_ns);
        }
    }
    
    fclose(f);
    return true;
}

bool perf_tracker_generate_report_state(PerfTrackerState* tracker, const char* path) {
    if (!tracker || !path) return false;
    
    FILE* f = fopen(path, "w");
    if (!f) return false;
    
    // Generate HTML report
    fprintf(f, "<!DOCTYPE html>\n");
    fprintf(f, "<html lang=\"en\">\n");
    fprintf(f, "<head>\n");
    fprintf(f, "  <meta charset=\"UTF-8\">\n");
    fprintf(f, "  <title>VJ Language Performance Report</title>\n");
    fprintf(f, "  <style>\n");
    fprintf(f, "    body { font-family: -apple-system, sans-serif; margin: 40px; }\n");
    fprintf(f, "    h1 { color: #333; }\n");
    fprintf(f, "    table { border-collapse: collapse; width: 100%%; }\n");
    fprintf(f, "    th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n");
    fprintf(f, "    th { background: #f4f4f4; }\n");
    fprintf(f, "    .improved { color: green; }\n");
    fprintf(f, "    .regressed { color: red; }\n");
    fprintf(f, "    .stable { color: gray; }\n");
    fprintf(f, "  </style>\n");
    fprintf(f, "</head>\n");
    fprintf(f, "<body>\n");
    fprintf(f, "  <h1>VJ Language Performance Report</h1>\n");
    {
        time_t const now = time(nullptr);
        fprintf(f, "  <p>Generated: %s</p>\n", ctime(&now)); // NOLINT(concurrency-mt-unsafe)
    }
    
    // Summary
    size_t total;
    size_t measurements;
    size_t regressed;
    size_t improved;
    perf_tracker_get_summary_state(tracker, &total, &measurements, &regressed, &improved);
    
    fprintf(f, "  <h2>Summary</h2>\n");
    fprintf(f, "  <ul>\n");
    fprintf(f, "    <li>Total benchmarks: %zu</li>\n", total);
    fprintf(f, "    <li>Total measurements: %zu</li>\n", measurements);
    fprintf(f, "    <li class=\"regressed\">Regressed: %zu</li>\n", regressed);
    fprintf(f, "    <li class=\"improved\">Improved: %zu</li>\n", improved);
    fprintf(f, "  </ul>\n");
    
    // Results table
    fprintf(f, "  <h2>Results</h2>\n");
    fprintf(f, "  <table>\n");
    fprintf(f, "    <tr>\n");
    fprintf(f, "      <th>Benchmark</th>\n");
    fprintf(f, "      <th>Current (ns)</th>\n");
    fprintf(f, "      <th>Baseline (ns)</th>\n");
    fprintf(f, "      <th>Change</th>\n");
    fprintf(f, "      <th>Status</th>\n");
    fprintf(f, "    </tr>\n");
    
    for (size_t i = 0; i < tracker->benchmark_count; i++) {
        BenchmarkData* bd = &tracker->benchmarks[i];
        if (bd->history_count == 0) continue;

        PerfMeasurement const* latest = &bd->history[bd->history_count - 1];
        double change = 0;
        const char* status = "stable";
        const char* css = "stable";
        
        if (bd->has_baseline && bd->baseline.mean_ns > 0) {
            change = ((latest->mean_ns - bd->baseline.mean_ns) 
                     / bd->baseline.mean_ns) * 100.0;
            if (change > 5.0) {
                status = "regressed";
                css = "regressed";
            } else if (change < -5.0) {
                status = "improved";
                css = "improved";
            }
        }
        
        fprintf(f, "    <tr>\n");
        fprintf(f, "      <td>%s</td>\n", bd->name);
        fprintf(f, "      <td>%.2f</td>\n", latest->mean_ns);
        fprintf(f, "      <td>%.2f</td>\n", bd->has_baseline ? bd->baseline.mean_ns : 0);
        fprintf(f, "      <td class=\"%s\">%+.1f%%</td>\n", css, change);
        fprintf(f, "      <td class=\"%s\">%s</td>\n", css, status);
        fprintf(f, "    </tr>\n");
    }
    
    fprintf(f, "  </table>\n");
    fprintf(f, "</body>\n");
    fprintf(f, "</html>\n");
    
    fclose(f);
    return true;
}

// ============================================================================
// Maintenance
// ============================================================================

size_t perf_tracker_prune_state(PerfTrackerState* tracker,
                              size_t keep_days,
                              size_t keep_min) {
    if (!tracker) return 0;

    time_t const now = time(nullptr);
    time_t const cutoff = now - (time_t)(keep_days * 24 * 60 * 60);
    size_t deleted = 0;
    
    for (size_t i = 0; i < tracker->benchmark_count; i++) {
        BenchmarkData* bd = &tracker->benchmarks[i];
        
        // Count how many to keep
        size_t keep = 0;
        for (size_t j = 0; j < bd->history_count; j++) {
            if (bd->history[j].timestamp >= cutoff) {
                keep++;
            }
        }
        
        // Ensure minimum
        if (keep < keep_min && bd->history_count >= keep_min) {
            keep = keep_min;
        }
        
        // Remove old entries
        if (keep < bd->history_count) {
            size_t const to_remove = bd->history_count - keep;
            deleted += to_remove;
            
            memmove(bd->history, bd->history + to_remove, 
                    keep * sizeof(PerfMeasurement));
            bd->history_count = keep;
        }
    }
    
    return deleted;
}

bool perf_tracker_update_baseline_state(PerfTrackerState* tracker) {
    if (!tracker) return false;
    
    for (size_t i = 0; i < tracker->benchmark_count; i++) {
        BenchmarkData* bd = &tracker->benchmarks[i];
        if (bd->history_count > 0) {
            bd->baseline = bd->history[bd->history_count - 1];
            bd->has_baseline = true;
        }
    }
    
    return true;
}

}  // namespace vj::runtime::detail

namespace vj::runtime {
VjPerfTracker* perf_tracker_create_impl(const char* db_path) {
    return reinterpret_cast<VjPerfTracker*>(detail::perf_tracker_create_state(db_path));
}

void perf_tracker_destroy_impl(VjPerfTracker* tracker) {
    detail::perf_tracker_destroy_state(reinterpret_cast<detail::PerfTrackerState*>(tracker));
}

bool perf_tracker_record_impl(VjPerfTracker* tracker, const PerfMeasurement* measurement) {
    return detail::perf_tracker_record_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), measurement);
}

size_t perf_tracker_record_batch_impl(VjPerfTracker* tracker, const PerfMeasurement* measurements, size_t count) {
    return detail::perf_tracker_record_batch_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), measurements, count);
}

void perf_tracker_set_commit_impl(VjPerfTracker* tracker, const char* commit_hash) {
    detail::perf_tracker_set_commit_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), commit_hash);
}

bool perf_tracker_get_latest_impl(VjPerfTracker* tracker, const char* name, PerfMeasurement* out) {
    return detail::perf_tracker_get_latest_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), name, out);
}

bool perf_tracker_get_baseline_impl(VjPerfTracker* tracker, const char* name, PerfMeasurement* out) {
    return detail::perf_tracker_get_baseline_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), name, out);
}

bool perf_tracker_get_history_impl(VjPerfTracker* tracker, const char* name, size_t limit, PerfMeasurement* out, size_t* out_count) {
    return detail::perf_tracker_get_history_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), name, limit, out, out_count);
}

size_t perf_tracker_get_names_impl(VjPerfTracker* tracker, char names[][128], size_t max_names) {
    return detail::perf_tracker_get_names_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), names, max_names);
}

bool perf_tracker_analyze_trend_impl(VjPerfTracker* tracker, const char* name, size_t window_days, PerfTrend* out) {
    return detail::perf_tracker_analyze_trend_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), name, window_days, out);
}

size_t perf_tracker_detect_regressions_impl(VjPerfTracker* tracker, double threshold_percent, char regressions[][128], size_t max_regressions) {
    return detail::perf_tracker_detect_regressions_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), threshold_percent, regressions, max_regressions);
}

void perf_tracker_get_summary_impl(VjPerfTracker* tracker, size_t* total_benchmarks, size_t* total_measurements, size_t* regressed_count, size_t* improved_count) {
    detail::perf_tracker_get_summary_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), total_benchmarks, total_measurements, regressed_count, improved_count);
}

bool perf_tracker_export_json_impl(VjPerfTracker* tracker, const char* path) {
    return detail::perf_tracker_export_json_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), path);
}

bool perf_tracker_export_chart_data_impl(VjPerfTracker* tracker, const char* name, const char* path) {
    return detail::perf_tracker_export_chart_data_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), name, path);
}

bool perf_tracker_generate_report_impl(VjPerfTracker* tracker, const char* path) {
    return detail::perf_tracker_generate_report_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), path);
}

size_t perf_tracker_prune_impl(VjPerfTracker* tracker, size_t keep_days, size_t keep_min) {
    return detail::perf_tracker_prune_state(reinterpret_cast<detail::PerfTrackerState*>(tracker), keep_days, keep_min);
}

bool perf_tracker_update_baseline_impl(VjPerfTracker* tracker) {
    return detail::perf_tracker_update_baseline_state(reinterpret_cast<detail::PerfTrackerState*>(tracker));
}

}  // namespace vj::runtime
