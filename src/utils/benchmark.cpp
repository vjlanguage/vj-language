/**
 * @file benchmark.cpp
 * @brief Benchmark framework implementation for vjlanguage
 * 
 * Provides comprehensive benchmarking with statistical analysis,
 * multiple output formats, and baseline comparison support.
 */


#include "vj_alloc.hpp"
#include "vj/utils/raii_guards.hpp"
#include "vj/benchmark.hpp"

#include <cstring>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cerrno>


#ifdef __APPLE__
#include <mach/mach_time.h>
#elif defined(_WIN32)
#include <windows.h>
#else
#include <ctime>
#endif

struct VJBenchSamples {
    uint64_t* samples;
    size_t count;
    size_t capacity;
    uint64_t start_time;
    bool timing_active;
};

struct VJBenchBaseline {
    char name[VJ_BENCH_NAME_LENGTH];
    double baseline_mean_ns;
    bool has_baseline;
};

struct VJBenchmark {
    char name[VJ_BENCH_NAME_LENGTH];

    VJBenchResult results[VJ_BENCH_MAX_BENCHMARKS];
    size_t result_count;

    VJBenchSamples active_samples;
    char active_name[VJ_BENCH_NAME_LENGTH];

    VJBenchBaseline baselines[VJ_BENCH_MAX_BENCHMARKS];
    size_t baseline_count;

    size_t warmup_iterations;
    size_t default_iterations;
    double threshold_percent;

    VJBenchSetupFunc* setup;
    VJBenchSetupFunc* teardown;
    void* setup_userdata;
    void* teardown_userdata;
};

namespace vj::utils {


// ============================================================================
// Internal Structures
// ============================================================================

// ============================================================================
// Time Functions
// ============================================================================

uint64_t vj_benchmark_now_ns(void) {
#ifdef __APPLE__
    static mach_timebase_info_data_t timebase = {};
    if (timebase.denom == 0) {
        mach_timebase_info(&timebase);
    }
    return mach_absolute_time() * timebase.numer / timebase.denom;
#elif defined(_WIN32)
    static LARGE_INTEGER freq = {};
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (uint64_t)(counter.QuadPart * 1000000000ULL / freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

// ============================================================================
// Statistical Helpers
// ============================================================================

static int compare_uint64(const void* a, const void* b) {
    uint64_t const va = *(const uint64_t*)a;
    uint64_t const vb = *(const uint64_t*)b;
    if (va < vb) return -1;
    if (va > vb) return 1;
    return 0;
}

static void compute_statistics(VJBenchResult* result, uint64_t* samples, size_t count) {
    if (count == 0) return;
    
    // Sort for percentile calculations
    qsort(samples, count, sizeof(uint64_t), compare_uint64);
    
    // Min/Max
    result->min_time_ns = samples[0];
    result->max_time_ns = samples[count - 1];
    
    // Sum and mean
    uint64_t sum = 0;
    for (size_t i = 0; i < count; i++) {
        sum += samples[i];
    }
    result->total_time_ns = sum;
    result->mean_time_ns = (double)sum / (double)count;
    
    // Standard deviation
    double variance = 0.0;
    for (size_t i = 0; i < count; i++) {
        double const diff = (double)samples[i] - result->mean_time_ns;
        variance += diff * diff;
    }
    result->stddev_ns = sqrt(variance / (double)count);
    
    // Median
    if (count % 2 == 0) {
        size_t const middle = count / 2;
        result->median_ns = (static_cast<double>(samples[middle - 1]) +
                             static_cast<double>(samples[middle])) / 2.0;
    } else {
        size_t const middle = count / 2;
        result->median_ns = static_cast<double>(samples[middle]);
    }
    
    // Percentiles
    size_t p95_idx = static_cast<size_t>(static_cast<double>(count) * 0.95);
    size_t p99_idx = static_cast<size_t>(static_cast<double>(count) * 0.99);
    if (p95_idx >= count) p95_idx = count - 1;
    if (p99_idx >= count) p99_idx = count - 1;
    result->p95_ns = (double)samples[p95_idx];
    result->p99_ns = (double)samples[p99_idx];
    
    // Operations per second
    if (result->mean_time_ns > 0) {
        result->ops_per_sec = 1000000000.0 / result->mean_time_ns;
    }
    
    // Throughput if bytes were tracked
    if (result->bytes_processed > 0 && result->mean_time_ns > 0) {
        double const bytes_per_ns =
            (double)result->bytes_processed / (double)count / result->mean_time_ns;
        result->throughput_mbps = bytes_per_ns * 1000.0;  // Convert to MB/s
    }
}

// ============================================================================
// Benchmark Suite Lifecycle
// ============================================================================

VJBenchmark* vj_benchmark_create(const char* name) {
    VJBenchmark* bench = (VJBenchmark*)vj_heap_calloc(1, sizeof(VJBenchmark));
    if (!bench) return nullptr;
    
    if (name) {
        strncpy(bench->name, name, VJ_BENCH_NAME_LENGTH - 1);
    } else {
        strcpy(bench->name, "Benchmarks");
    }
    
    bench->warmup_iterations = VJ_BENCH_DEFAULT_WARMUP;
    bench->default_iterations = VJ_BENCH_DEFAULT_ITERATIONS;
    bench->threshold_percent = 5.0;  // 5% regression threshold
    
    bench->active_samples.capacity = VJ_BENCH_MAX_SAMPLES;
    bench->active_samples.samples = (uint64_t*)vj_heap_alloc(
        bench->active_samples.capacity * sizeof(uint64_t)
    );
    if (!bench->active_samples.samples) {
        vj_heap_free(bench);
        return nullptr;
    }
    
    return bench;
}

void vj_benchmark_destroy(VJBenchmark* bench) {
    if (!bench) return;
    
    if (bench->active_samples.samples) {
        vj_heap_free(bench->active_samples.samples);
    }
    
    vj_heap_free(bench);
}

void vj_benchmark_set_warmup(VJBenchmark* bench, size_t warmup) {
    if (bench) bench->warmup_iterations = warmup;
}

void vj_benchmark_set_iterations(VJBenchmark* bench, size_t iterations) {
    if (bench) bench->default_iterations = iterations;
}

void vj_benchmark_set_setup(VJBenchmark* bench, VJBenchSetupFunc* setup, void* userdata) {
    if (bench) {
        bench->setup = setup;
        bench->setup_userdata = userdata;
    }
}

void vj_benchmark_set_teardown(VJBenchmark* bench, VJBenchSetupFunc* teardown, void* userdata) {
    if (bench) {
        bench->teardown = teardown;
        bench->teardown_userdata = userdata;
    }
}

void vj_benchmark_set_threshold(VJBenchmark* bench, double threshold) {
    if (bench) bench->threshold_percent = threshold;
}

// ============================================================================
// Running Benchmarks
// ============================================================================

VJBenchResult* vj_benchmark_run(
    VJBenchmark* bench,
    const char* name,
    size_t iterations,
    VJBenchFunc* func,
    void* userdata
) {
    return vj_benchmark_run_throughput(bench, name, iterations, 0, func, userdata);
}

VJBenchResult* vj_benchmark_run_throughput(
    VJBenchmark* bench,
    const char* name,
    size_t iterations,
    size_t bytes_per_iteration,
    VJBenchFunc* func,
    void* userdata
) {
    if (!bench || !name || !func) return nullptr;
    if (bench->result_count >= VJ_BENCH_MAX_BENCHMARKS) return nullptr;
    
    if (iterations == 0) {
        iterations = bench->default_iterations;
    }
    
    // Reset samples
    bench->active_samples.count = 0;
    
    // Run warmup iterations
    for (size_t i = 0; i < bench->warmup_iterations; i++) {
        if (bench->setup) bench->setup(bench->setup_userdata);
        func(userdata);
        if (bench->teardown) bench->teardown(bench->teardown_userdata);
    }
    
    // Run timed iterations
    for (size_t i = 0; i < iterations && bench->active_samples.count < bench->active_samples.capacity; i++) {
        if (bench->setup) bench->setup(bench->setup_userdata);

        uint64_t const start = vj_benchmark_now_ns();
        func(userdata);
        uint64_t const end = vj_benchmark_now_ns();

        if (bench->teardown) bench->teardown(bench->teardown_userdata);
        
        bench->active_samples.samples[bench->active_samples.count++] = end - start;
    }
    
    // Create result
    VJBenchResult* result = &bench->results[bench->result_count++];
    memset(result, 0, sizeof(VJBenchResult));
    strncpy(result->name, name, VJ_BENCH_NAME_LENGTH - 1);
    result->iterations = iterations;
    result->warmup_iterations = bench->warmup_iterations;
    result->bytes_processed = bytes_per_iteration * iterations;
    
    // Compute statistics
    compute_statistics(result, bench->active_samples.samples, bench->active_samples.count);
    
    // Compare against baseline
    result->status = VJ_BENCH_RESULT_NO_BASELINE;
    for (size_t i = 0; i < bench->baseline_count; i++) {
        if (strcmp(bench->baselines[i].name, name) == 0 && bench->baselines[i].has_baseline) {
            result->baseline_mean_ns = bench->baselines[i].baseline_mean_ns;
            result->change_percent = ((result->mean_time_ns - result->baseline_mean_ns) / result->baseline_mean_ns) * 100.0;
            
            if (result->change_percent > bench->threshold_percent) {
                result->status = VJ_BENCH_RESULT_REGRESSED;
            } else if (result->change_percent < -bench->threshold_percent) {
                result->status = VJ_BENCH_RESULT_IMPROVED;
            } else {
                result->status = VJ_BENCH_RESULT_OK;
            }
            break;
        }
    }
    
    return result;
}

void vj_benchmark_begin(VJBenchmark* bench, const char* name) {
    if (!bench || !name) return;
    
    if (!bench->active_samples.timing_active) {
        // First call - initialize
        strncpy(bench->active_name, name, VJ_BENCH_NAME_LENGTH - 1);
        bench->active_samples.count = 0;
        bench->active_samples.timing_active = true;
    }
    
    bench->active_samples.start_time = vj_benchmark_now_ns();
}

void vj_benchmark_end(VJBenchmark* bench, const char* name) {
    if (!bench || !name) return;
    if (!bench->active_samples.timing_active) return;
    if (strcmp(bench->active_name, name) != 0) return;

    uint64_t const end = vj_benchmark_now_ns();
    uint64_t const elapsed = end - bench->active_samples.start_time;

    if (bench->active_samples.count < bench->active_samples.capacity) {
        bench->active_samples.samples[bench->active_samples.count++] = elapsed;
    }
}

VJBenchResult* vj_benchmark_finalize(VJBenchmark* bench, const char* name) {
    if (!bench || !name) return nullptr;
    if (!bench->active_samples.timing_active) return nullptr;
    if (strcmp(bench->active_name, name) != 0) return nullptr;
    if (bench->result_count >= VJ_BENCH_MAX_BENCHMARKS) return nullptr;
    
    bench->active_samples.timing_active = false;
    
    VJBenchResult* result = &bench->results[bench->result_count++];
    memset(result, 0, sizeof(VJBenchResult));
    strncpy(result->name, name, VJ_BENCH_NAME_LENGTH - 1);
    result->iterations = bench->active_samples.count;
    result->warmup_iterations = bench->warmup_iterations;
    
    compute_statistics(result, bench->active_samples.samples, bench->active_samples.count);
    
    // Compare against baseline
    result->status = VJ_BENCH_RESULT_NO_BASELINE;
    for (size_t i = 0; i < bench->baseline_count; i++) {
        if (strcmp(bench->baselines[i].name, name) == 0 && bench->baselines[i].has_baseline) {
            result->baseline_mean_ns = bench->baselines[i].baseline_mean_ns;
            result->change_percent = ((result->mean_time_ns - result->baseline_mean_ns) / result->baseline_mean_ns) * 100.0;
            
            if (result->change_percent > bench->threshold_percent) {
                result->status = VJ_BENCH_RESULT_REGRESSED;
            } else if (result->change_percent < -bench->threshold_percent) {
                result->status = VJ_BENCH_RESULT_IMPROVED;
            } else {
                result->status = VJ_BENCH_RESULT_OK;
            }
            break;
        }
    }
    
    return result;
}

// ============================================================================
// Results Access
// ============================================================================

size_t vj_benchmark_count(const VJBenchmark* bench) {
    return bench ? bench->result_count : 0;
}

const VJBenchResult* vj_benchmark_get_result(const VJBenchmark* bench, size_t index) {
    if (!bench || index >= bench->result_count) return nullptr;
    return &bench->results[index];
}

const VJBenchResult* vj_benchmark_find_result(const VJBenchmark* bench, const char* name) {
    if (!bench || !name) return nullptr;
    
    for (size_t i = 0; i < bench->result_count; i++) {
        if (strcmp(bench->results[i].name, name) == 0) {
            return &bench->results[i];
        }
    }
    return nullptr;
}

bool vj_benchmark_has_regression(const VJBenchmark* bench) {
    if (!bench) return false;
    
    for (size_t i = 0; i < bench->result_count; i++) {
        if (bench->results[i].status == VJ_BENCH_RESULT_REGRESSED) {
            return true;
        }
    }
    return false;
}

// ============================================================================
// Formatting Helpers
// ============================================================================

char* vj_benchmark_format_time(uint64_t ns, char* buffer, size_t buffer_size) {
    if (!buffer || buffer_size == 0) return buffer;
    
    if (ns < 1000) {
        snprintf(buffer, buffer_size, "%llu ns", (unsigned long long)ns);
    } else if (ns < 1000000) {
        snprintf(buffer, buffer_size, "%.2f µs", (double)ns / 1000.0);
    } else if (ns < 1000000000) {
        snprintf(buffer, buffer_size, "%.2f ms", (double)ns / 1000000.0);
    } else {
        snprintf(buffer, buffer_size, "%.2f s", (double)ns / 1000000000.0);
    }
    
    return buffer;
}

char* vj_benchmark_format_throughput(double bytes_per_sec, char* buffer, size_t buffer_size) {
    if (!buffer || buffer_size == 0) return buffer;
    
    if (bytes_per_sec < 1024) {
        snprintf(buffer, buffer_size, "%.2f B/s", bytes_per_sec);
    } else if (bytes_per_sec < 1024 * 1024) {
        snprintf(buffer, buffer_size, "%.2f KB/s", bytes_per_sec / 1024.0);
    } else if (bytes_per_sec < 1024 * 1024 * 1024) {
        snprintf(buffer, buffer_size, "%.2f MB/s", bytes_per_sec / (1024.0 * 1024.0));
    } else {
        snprintf(buffer, buffer_size, "%.2f GB/s", bytes_per_sec / (1024.0 * 1024.0 * 1024.0));
    }
    
    return buffer;
}

// ============================================================================
// Reporting
// ============================================================================

static void report_text(const VJBenchmark* bench, FILE* output) {
    char time_buf[64];
    
    fprintf(output, "\n");
    fprintf(output, "═══════════════════════════════════════════════════════════════════════\n");
    fprintf(output, "  %s\n", bench->name);
    fprintf(output, "═══════════════════════════════════════════════════════════════════════\n\n");
    
    for (size_t i = 0; i < bench->result_count; i++) {
        const VJBenchResult* r = &bench->results[i];
        
        fprintf(output, "  %s\n", r->name);
        fprintf(output, "  ───────────────────────────────────────────────────────────────────\n");
        fprintf(output, "    Iterations:   %zu (warmup: %zu)\n", r->iterations, r->warmup_iterations);
        fprintf(output, "    Mean:         %s\n", vj_benchmark_format_time((uint64_t)r->mean_time_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "    Std Dev:      %s (%.1f%%)\n", 
                vj_benchmark_format_time((uint64_t)r->stddev_ns, time_buf, sizeof(time_buf)),
                r->mean_time_ns > 0 ? (r->stddev_ns / r->mean_time_ns * 100.0) : 0.0);
        fprintf(output, "    Min:          %s\n", vj_benchmark_format_time(r->min_time_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "    Max:          %s\n", vj_benchmark_format_time(r->max_time_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "    Median:       %s\n", vj_benchmark_format_time((uint64_t)r->median_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "    P95:          %s\n", vj_benchmark_format_time((uint64_t)r->p95_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "    P99:          %s\n", vj_benchmark_format_time((uint64_t)r->p99_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "    Ops/sec:      %.2f\n", r->ops_per_sec);
        
        if (r->bytes_processed > 0) {
            fprintf(output, "    Throughput:   %.2f MB/s\n", r->throughput_mbps);
        }
        
        if (r->status != VJ_BENCH_RESULT_NO_BASELINE) {
            const char* status_str;
            switch (r->status) {
                case VJ_BENCH_RESULT_OK: status_str = "✓ OK"; break;
                case VJ_BENCH_RESULT_IMPROVED: status_str = "↑ IMPROVED"; break;
                case VJ_BENCH_RESULT_REGRESSED: status_str = "↓ REGRESSED"; break;
                default: status_str = "?"; break;
            }
            fprintf(output, "    Baseline:     %s (%.1f%% %s)\n", 
                    vj_benchmark_format_time((uint64_t)r->baseline_mean_ns, time_buf, sizeof(time_buf)),
                    fabs(r->change_percent),
                    r->change_percent > 0 ? "slower" : "faster");
            fprintf(output, "    Status:       %s\n", status_str);
        }
        
        fprintf(output, "\n");
    }
    
    fprintf(output, "═══════════════════════════════════════════════════════════════════════\n");
}

static const char* benchmark_status_to_json(VJBenchResultStatus status) {
    switch (status) {
        case VJ_BENCH_RESULT_OK:
            return "ok";
        case VJ_BENCH_RESULT_IMPROVED:
            return "improved";
        case VJ_BENCH_RESULT_REGRESSED:
            return "regressed";
        case VJ_BENCH_RESULT_NO_BASELINE:
        default:
            return "no_baseline";
    }
}

static void report_json(const VJBenchmark* bench, FILE* output) {
    fprintf(output, "{\n");
    fprintf(output, "  \"name\": \"%s\",\n", bench->name);
    fprintf(output, "  \"benchmarks\": [\n");
    
    for (size_t i = 0; i < bench->result_count; i++) {
        const VJBenchResult* r = &bench->results[i];
        
        fprintf(output, "    {\n");
        fprintf(output, "      \"name\": \"%s\",\n", r->name);
        fprintf(output, "      \"iterations\": %zu,\n", r->iterations);
        fprintf(output, "      \"warmup_iterations\": %zu,\n", r->warmup_iterations);
        fprintf(output, "      \"mean_ns\": %.2f,\n", r->mean_time_ns);
        fprintf(output, "      \"stddev_ns\": %.2f,\n", r->stddev_ns);
        fprintf(output, "      \"min_ns\": %llu,\n", (unsigned long long)r->min_time_ns);
        fprintf(output, "      \"max_ns\": %llu,\n", (unsigned long long)r->max_time_ns);
        fprintf(output, "      \"median_ns\": %.2f,\n", r->median_ns);
        fprintf(output, "      \"p95_ns\": %.2f,\n", r->p95_ns);
        fprintf(output, "      \"p99_ns\": %.2f,\n", r->p99_ns);
        fprintf(output, "      \"ops_per_sec\": %.2f,\n", r->ops_per_sec);
        fprintf(output, "      \"bytes_processed\": %zu,\n", r->bytes_processed);
        fprintf(output, "      \"throughput_mbps\": %.2f,\n", r->throughput_mbps);
        fprintf(output, "      \"baseline_mean_ns\": %.2f,\n", r->baseline_mean_ns);
        fprintf(output, "      \"change_percent\": %.2f,\n", r->change_percent);
        fprintf(output, "      \"status\": \"%s\"\n", benchmark_status_to_json(r->status));
        fprintf(output, "    }%s\n", i < bench->result_count - 1 ? "," : "");
    }
    
    fprintf(output, "  ]\n");
    fprintf(output, "}\n");
}

static void report_csv(const VJBenchmark* bench, FILE* output) {
    fprintf(output, "name,iterations,warmup,mean_ns,stddev_ns,min_ns,max_ns,median_ns,p95_ns,p99_ns,ops_per_sec,throughput_mbps\n");
    
    for (size_t i = 0; i < bench->result_count; i++) {
        const VJBenchResult* r = &bench->results[i];
        fprintf(output, "%s,%zu,%zu,%.2f,%.2f,%llu,%llu,%.2f,%.2f,%.2f,%.2f,%.2f\n",
                r->name, r->iterations, r->warmup_iterations,
                r->mean_time_ns, r->stddev_ns,
                (unsigned long long)r->min_time_ns, (unsigned long long)r->max_time_ns,
                r->median_ns, r->p95_ns, r->p99_ns,
                r->ops_per_sec, r->throughput_mbps);
    }
}

static void report_markdown(const VJBenchmark* bench, FILE* output) {
    char time_buf[64];
    
    fprintf(output, "# %s\n\n", bench->name);
    fprintf(output, "| Benchmark | Mean | Std Dev | Min | Max | Ops/sec |\n");
    fprintf(output, "|-----------|------|---------|-----|-----|--------|\n");
    
    for (size_t i = 0; i < bench->result_count; i++) {
        const VJBenchResult* r = &bench->results[i];
        fprintf(output, "| %s | %s | ", r->name, 
                vj_benchmark_format_time((uint64_t)r->mean_time_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "%s | ", vj_benchmark_format_time((uint64_t)r->stddev_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "%s | ", vj_benchmark_format_time(r->min_time_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "%s | ", vj_benchmark_format_time(r->max_time_ns, time_buf, sizeof(time_buf)));
        fprintf(output, "%.2f |\n", r->ops_per_sec);
    }
}

void vj_benchmark_report(const VJBenchmark* bench, FILE* output, VJBenchFormat format) {
    if (!bench || !output) return;
    
    switch (format) {
        case VJ_BENCH_FORMAT_TEXT:
            report_text(bench, output);
            break;
        case VJ_BENCH_FORMAT_JSON:
            report_json(bench, output);
            break;
        case VJ_BENCH_FORMAT_CSV:
            report_csv(bench, output);
            break;
        case VJ_BENCH_FORMAT_MARKDOWN:
            report_markdown(bench, output);
            break;
    }
}

bool vj_benchmark_save(const VJBenchmark* bench, const char* filename, VJBenchFormat format) {
    if (!bench || !filename) return false;

    vj::utils::FileHandle output(filename, "w");
    if (!output) return false;

    vj::utils::vj_benchmark_report(bench, output.get(), format);
    return true;
}

// ============================================================================
// Baseline Management
// ============================================================================

bool vj_benchmark_load_baseline(VJBenchmark* bench, const char* filename) {
    if (!bench || !filename) return false;

    vj::utils::FileHandle input(filename, "r");
    if (!input) return false;

    // Simple JSON parsing for baseline data
    char line[512];
    char current_name[VJ_BENCH_NAME_LENGTH] = {};

    while (fgets(line, sizeof(line), input.get())) {
        // Parse "name": "..."
        char* name_ptr = strstr(line, "\"name\":");
        if (name_ptr) {
            char* start = strchr(name_ptr + 7, '"');
            if (start) {
                start++;
                char const* end = strchr(start, '"');
                if (end) {
                    size_t const len = end - start;
                    if (len < VJ_BENCH_NAME_LENGTH) {
                        strncpy(current_name, start, len);
                        current_name[len] = '\0';
                    }
                }
            }
        }
        
        // Parse "mean_ns": ...
        char const* mean_ptr = strstr(line, "\"mean_ns\":");
        if (mean_ptr && current_name[0] && bench->baseline_count < VJ_BENCH_MAX_BENCHMARKS) {
            char* parse_end = nullptr;
            errno = 0;
            double const mean = std::strtod(mean_ptr + 10, &parse_end);
            if (parse_end != mean_ptr + 10 && errno != ERANGE) {
                VJBenchBaseline* baseline = &bench->baselines[bench->baseline_count++];
                strncpy(baseline->name, current_name, VJ_BENCH_NAME_LENGTH - 1);
                baseline->baseline_mean_ns = mean;
                baseline->has_baseline = true;
                current_name[0] = '\0';
            }
        }
    }

    return bench->baseline_count > 0;
}

bool vj_benchmark_save_baseline(const VJBenchmark* bench, const char* filename) {
    return vj::utils::vj_benchmark_save(bench, filename, VJ_BENCH_FORMAT_JSON);
}

// ============================================================================
// Optimization Prevention
// ============================================================================

void vj_benchmark_do_not_optimize(void* ptr) {
    // Use volatile to prevent optimization
    volatile void const* vol_ptr = ptr;
    (void)vol_ptr;
    
#if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile("" : : "r,m"(ptr) : "memory");
#elif defined(_MSC_VER)
    _ReadWriteBarrier();
#endif
}

void vj_benchmark_clobber_memory(void) {
#if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile("" : : : "memory");
#elif defined(_MSC_VER)
    _ReadWriteBarrier();
#endif
}

}  // namespace vj::utils
