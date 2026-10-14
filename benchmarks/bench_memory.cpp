// Canonical Stage 9 memory benchmark owner for allocator and RSS claims.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <ctime>

#if defined(__APPLE__) || defined(__linux__)
#include <sys/resource.h>
#endif

#include "vj_alloc.hpp"
#include "vj/memory.hpp"

namespace {

struct Clock {
    timespec value;
};

struct BenchResult {
    const char* name;
    const char* category;
    size_t iterations;
    double elapsed_ms;
    double ops_per_sec;
    long rss_before_bytes;
    long rss_after_bytes;
    long rss_delta_bytes;
    long baseline_rss_delta_bytes;
    double change_percent;
    const char* status;
    bool has_baseline;
};

struct BaselineEntry {
    char name[128];
    long rss_delta_bytes;
    bool has_value;
};

struct BaselineSet {
    BaselineEntry entries[32];
    size_t count;
};

static bool g_quiet_mode = false;

static Clock clock_now() {
    Clock clock{};
    clock_gettime(CLOCK_MONOTONIC, &clock.value);
    return clock;
}

static double elapsed_ms(Clock start, Clock end) {
    return (double)(end.value.tv_sec - start.value.tv_sec) * 1000.0 +
           (double)(end.value.tv_nsec - start.value.tv_nsec) / 1e6;
}

static long rss_bytes() {
#if defined(__APPLE__) || defined(__linux__)
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
#if defined(__APPLE__)
    return usage.ru_maxrss;
#else
    return usage.ru_maxrss * 1024L;
#endif
#else
    return 0;
#endif
}

static uint32_t g_lcg_state = 0xDEADBEEF;

static uint32_t lcg_next() {
    g_lcg_state = g_lcg_state * 1664525u + 1013904223u;
    return g_lcg_state;
}

static BenchResult make_result(
    const char* name,
    const char* category,
    size_t iterations,
    double runtime_ms,
    long rss_before,
    long rss_after
) {
    BenchResult result{};
    result.name = name;
    result.category = category;
    result.iterations = iterations;
    result.elapsed_ms = runtime_ms;
    result.ops_per_sec = runtime_ms > 0.0 ? ((double)iterations / runtime_ms) * 1000.0 : 0.0;
    result.rss_before_bytes = rss_before;
    result.rss_after_bytes = rss_after;
    result.rss_delta_bytes = rss_after - rss_before;
    result.baseline_rss_delta_bytes = 0;
    result.change_percent = 0.0;
    result.status = "no_baseline";
    result.has_baseline = false;
    return result;
}

static BenchResult run_alloc_bench(const char* name, const char* category, size_t size, size_t iterations) {
    const long rss_before = rss_bytes();
    const Clock start = clock_now();
    for (size_t i = 0; i < iterations; ++i) {
        void* ptr = vj_alloc(size);
        if (!ptr) {
            break;
        }
        ((volatile char*)ptr)[0] = (char)i;
        ((volatile char*)ptr)[size - 1] = (char)(i >> 8);
        vj_free(ptr, size);
    }
    const Clock end = clock_now();
    const long rss_after = rss_bytes();
    return make_result(name, category, iterations, elapsed_ms(start, end), rss_before, rss_after);
}

static BenchResult run_mixed_bench(size_t iterations) {
    static const size_t kSizes[] = {8, 16, 32, 64, 128, 256, 512, 1024, 4096, 16384, 65536};
    const size_t size_count = sizeof(kSizes) / sizeof(kSizes[0]);

    const long rss_before = rss_bytes();
    const Clock start = clock_now();
    for (size_t i = 0; i < iterations; ++i) {
        const size_t size = kSizes[lcg_next() % size_count];
        void* ptr = vj_alloc(size);
        if (!ptr) {
            break;
        }
        ((volatile char*)ptr)[0] = (char)i;
        vj_free(ptr, size);
    }
    const Clock end = clock_now();
    const long rss_after = rss_bytes();
    return make_result(
        "mixed(8B-64KB)",
        "allocator/mixed",
        iterations,
        elapsed_ms(start, end),
        rss_before,
        rss_after
    );
}

static BenchResult run_calloc_bench(size_t iterations) {
    const long rss_before = rss_bytes();
    const Clock start = clock_now();
    for (size_t i = 0; i < iterations; ++i) {
        void* ptr = vj_calloc(1, 64);
        if (!ptr) {
            break;
        }
        volatile char first = ((volatile char*)ptr)[0];
        (void)first;
        vj_free(ptr, 64);
    }
    const Clock end = clock_now();
    const long rss_after = rss_bytes();
    return make_result("calloc(64B)", "allocator/calloc", iterations, elapsed_ms(start, end), rss_before, rss_after);
}

static BenchResult run_realloc_bench(size_t iterations) {
    const long rss_before = rss_bytes();
    const Clock start = clock_now();
    for (size_t i = 0; i < iterations; ++i) {
        void* ptr = vj_alloc(32);
        if (!ptr) {
            break;
        }
        ((volatile char*)ptr)[0] = (char)i;
        ptr = vj_realloc(ptr, 32, 256);
        if (!ptr) {
            break;
        }
        ((volatile char*)ptr)[255] = (char)(i >> 8);
        vj_free(ptr, 256);
    }
    const Clock end = clock_now();
    const long rss_after = rss_bytes();
    return make_result(
        "realloc(grow-32B->256B)",
        "allocator/realloc",
        iterations,
        elapsed_ms(start, end),
        rss_before,
        rss_after
    );
}

static BenchResult run_fragmentation_bench(size_t iterations) {
    const size_t half = iterations / 2;
    void** live = (void**)std::malloc(sizeof(void*) * half);
    if (!live) {
        return make_result("frag(interleaved-32B)", "allocator/fragmentation", iterations, 0.0, 0, 0);
    }

    const long rss_before = rss_bytes();
    const Clock start = clock_now();
    for (size_t i = 0; i < half; ++i) {
        live[i] = vj_alloc(32);
        if (!live[i]) {
            break;
        }
        ((volatile char*)live[i])[0] = (char)i;
    }
    for (size_t i = 0; i < half; ++i) {
        if (live[i]) {
            vj_free(live[i], 32);
        }
        live[i] = vj_alloc(32);
        if (!live[i]) {
            break;
        }
        ((volatile char*)live[i])[0] = (char)i;
    }
    for (size_t i = 0; i < half; ++i) {
        if (live[i]) {
            vj_free(live[i], 32);
        }
    }
    const Clock end = clock_now();
    const long rss_after = rss_bytes();
    std::free(live);

    const size_t total_ops = half + (half * 2) + half;
    return make_result(
        "frag(interleaved-32B)",
        "allocator/fragmentation",
        total_ops,
        elapsed_ms(start, end),
        rss_before,
        rss_after
    );
}

static bool load_baseline(BaselineSet* baseline, const char* filename) {
    if (!baseline || !filename) {
        return false;
    }

    FILE* file = std::fopen(filename, "r");
    if (!file) {
        return false;
    }

    char line[512];
    char current_name[128] = {};
    while (std::fgets(line, sizeof(line), file)) {
        char* name_ptr = std::strstr(line, "\"name\":");
        if (name_ptr) {
            char* start = std::strchr(name_ptr + 7, '"');
            if (start) {
                ++start;
                char* end = std::strchr(start, '"');
                if (end) {
                    const size_t length = (size_t)(end - start);
                    if (length < sizeof(current_name)) {
                        std::memcpy(current_name, start, length);
                        current_name[length] = '\0';
                    }
                }
            }
        }

        char* rss_ptr = std::strstr(line, "\"rss_delta_bytes\":");
        if (rss_ptr && current_name[0] != '\0' && baseline->count < (sizeof(baseline->entries) / sizeof(baseline->entries[0]))) {
            long rss_delta = 0;
            if (std::sscanf(rss_ptr + std::strlen("\"rss_delta_bytes\":"), "%ld", &rss_delta) == 1) {
                BaselineEntry* entry = &baseline->entries[baseline->count++];
                std::strncpy(entry->name, current_name, sizeof(entry->name) - 1);
                entry->rss_delta_bytes = rss_delta;
                entry->has_value = true;
                current_name[0] = '\0';
            }
        }
    }

    std::fclose(file);
    return baseline->count > 0;
}

static const BaselineEntry* find_baseline(const BaselineSet* baseline, const char* name) {
    if (!baseline || !name) {
        return nullptr;
    }
    for (size_t i = 0; i < baseline->count; ++i) {
        if (baseline->entries[i].has_value && std::strcmp(baseline->entries[i].name, name) == 0) {
            return &baseline->entries[i];
        }
    }
    return nullptr;
}

static void apply_baseline(BenchResult* result, const BaselineSet* baseline, double threshold_percent) {
    if (!result) {
        return;
    }
    const BaselineEntry* entry = find_baseline(baseline, result->name);
    if (!entry) {
        return;
    }

    result->has_baseline = true;
    result->baseline_rss_delta_bytes = entry->rss_delta_bytes;

    if (entry->rss_delta_bytes == 0) {
        if (result->rss_delta_bytes == 0) {
            result->change_percent = 0.0;
            result->status = "ok";
        } else {
            result->change_percent = 100.0;
            result->status = "regressed";
        }
        return;
    }

    result->change_percent = ((double)(result->rss_delta_bytes - entry->rss_delta_bytes) / (double)entry->rss_delta_bytes) * 100.0;
    if (result->change_percent > threshold_percent) {
        result->status = "regressed";
    } else if (result->change_percent < -threshold_percent) {
        result->status = "improved";
    } else {
        result->status = "ok";
    }
}

static bool has_regression(const BenchResult* results, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (results[i].has_baseline && std::strcmp(results[i].status, "regressed") == 0) {
            return true;
        }
    }
    return false;
}

static void report_json(FILE* output, const BenchResult* results, size_t count, const char* allocator_name) {
    std::fprintf(output, "{\n");
    std::fprintf(output, "  \"name\": \"Memory Usage Benchmarks\",\n");
    std::fprintf(output, "  \"command\": \"zig build bench-memory\",\n");
    std::fprintf(output, "  \"allocator\": \"%s\",\n", allocator_name);
    std::fprintf(output, "  \"benchmarks\": [\n");
    for (size_t i = 0; i < count; ++i) {
        const BenchResult& result = results[i];
        std::fprintf(output, "    {\n");
        std::fprintf(output, "      \"name\": \"%s\",\n", result.name);
        std::fprintf(output, "      \"category\": \"%s\",\n", result.category);
        std::fprintf(output, "      \"iterations\": %zu,\n", result.iterations);
        std::fprintf(output, "      \"elapsed_ms\": %.3f,\n", result.elapsed_ms);
        std::fprintf(output, "      \"ops_per_sec\": %.2f,\n", result.ops_per_sec);
        std::fprintf(output, "      \"rss_before_bytes\": %ld,\n", result.rss_before_bytes);
        std::fprintf(output, "      \"rss_after_bytes\": %ld,\n", result.rss_after_bytes);
        std::fprintf(output, "      \"rss_delta_bytes\": %ld,\n", result.rss_delta_bytes);
        std::fprintf(output, "      \"baseline_rss_delta_bytes\": %ld,\n", result.baseline_rss_delta_bytes);
        std::fprintf(output, "      \"change_percent\": %.2f,\n", result.change_percent);
        std::fprintf(output, "      \"status\": \"%s\"\n", result.status);
        std::fprintf(output, "    }%s\n", i + 1 < count ? "," : "");
    }
    std::fprintf(output, "  ]\n");
    std::fprintf(output, "}\n");
}

static void report_text(FILE* output, const BenchResult* results, size_t count, const char* allocator_name) {
    std::fprintf(output, "\nMemory Usage Benchmarks (%s)\n\n", allocator_name);
    for (size_t i = 0; i < count; ++i) {
        const BenchResult& result = results[i];
        std::fprintf(output, "%s\n", result.name);
        std::fprintf(output, "  ops/sec: %.2f\n", result.ops_per_sec);
        std::fprintf(output, "  rss before: %ld\n", result.rss_before_bytes);
        std::fprintf(output, "  rss after:  %ld\n", result.rss_after_bytes);
        std::fprintf(output, "  rss delta:  %ld\n", result.rss_delta_bytes);
        if (result.has_baseline) {
            std::fprintf(
                output,
                "  baseline:   %ld (%+.2f%%, %s)\n",
                result.baseline_rss_delta_bytes,
                result.change_percent,
                result.status
            );
        }
        std::fprintf(output, "\n");
    }
}

}  // namespace

int main(int argc, char** argv) {
    size_t small_iterations = 2000000;
    size_t medium_iterations = 500000;
    size_t large_iterations = 20000;
    size_t mixed_iterations = 500000;
    size_t calloc_iterations = 500000;
    size_t realloc_iterations = 500000;
    size_t frag_iterations = 200000;
    const char* format = "text";
    const char* output_file = nullptr;
    const char* baseline_file = nullptr;
    double regression_threshold = 5.0;
    bool fail_on_regression = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            const size_t iterations = (size_t)std::strtoull(argv[++i], nullptr, 10);
            small_iterations = iterations;
            medium_iterations = iterations;
            large_iterations = iterations;
            mixed_iterations = iterations;
            calloc_iterations = iterations;
            realloc_iterations = iterations;
            frag_iterations = iterations;
        } else if (std::strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
        } else if (std::strcmp(argv[i], "--baseline") == 0 && i + 1 < argc) {
            baseline_file = argv[++i];
        } else if (std::strcmp(argv[i], "--threshold") == 0 && i + 1 < argc) {
            regression_threshold = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "--fail-on-regression") == 0) {
            fail_on_regression = true;
        } else if (std::strcmp(argv[i], "-q") == 0 || std::strcmp(argv[i], "--quiet") == 0) {
            g_quiet_mode = true;
        } else if (std::strcmp(argv[i], "-h") == 0 || std::strcmp(argv[i], "--help") == 0) {
            std::printf("Memory Usage Benchmarks\n\n");
            std::printf("Usage: %s [OPTIONS]\n\n", argv[0]);
            std::printf("Options:\n");
            std::printf("  -i N                    Iterations per workload override\n");
            std::printf("  -f FORMAT               Output format: text or json\n");
            std::printf("  -o FILE                 Output to file\n");
            std::printf("  --baseline FILE         Baseline JSON file for RSS comparison\n");
            std::printf("  --threshold PCT         Regression threshold percentage (default: 5)\n");
            std::printf("  --fail-on-regression    Exit non-zero if a regression is detected\n");
            std::printf("  -q, --quiet             Suppress progress output\n");
            std::printf("  -h, --help              Show this help\n");
            return 0;
        } else {
            std::fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    if (std::strcmp(format, "json") == 0 || output_file != nullptr) {
        g_quiet_mode = true;
    }

    BaselineSet baseline{};
    if (baseline_file && !load_baseline(&baseline, baseline_file)) {
        std::fprintf(stderr, "failed to load baseline: %s\n", baseline_file);
        return 1;
    }

#ifdef VJ_USE_MIMALLOC
    const char* allocator_name = "mimalloc";
#else
    const char* allocator_name = "system";
#endif

    for (int warmup = 0; warmup < 10000; ++warmup) {
        void* ptr = vj_alloc(64);
        if (!ptr) {
            break;
        }
        vj_free(ptr, 64);
    }

    if (!g_quiet_mode) {
        std::fprintf(stderr, "Running memory benchmark owner lane\n");
    }

    BenchResult results[] = {
        run_alloc_bench("small(32B)", "allocator/small", 32, small_iterations),
        run_alloc_bench("medium(1KB)", "allocator/medium", 1024, medium_iterations),
        run_alloc_bench("large(64KB)", "allocator/large", 65536, large_iterations),
        run_mixed_bench(mixed_iterations),
        run_calloc_bench(calloc_iterations),
        run_realloc_bench(realloc_iterations),
        run_fragmentation_bench(frag_iterations),
    };
    const size_t result_count = sizeof(results) / sizeof(results[0]);

    for (size_t i = 0; i < result_count; ++i) {
        apply_baseline(&results[i], baseline_file ? &baseline : nullptr, regression_threshold);
    }

    FILE* output = stdout;
    if (output_file) {
        output = std::fopen(output_file, "w");
        if (!output) {
            std::fprintf(stderr, "failed to open output file: %s\n", output_file);
            return 1;
        }
    }

    if (std::strcmp(format, "json") == 0) {
        report_json(output, results, result_count, allocator_name);
    } else {
        report_text(output, results, result_count, allocator_name);
    }

    if (output_file) {
        std::fclose(output);
    }

    if (fail_on_regression && has_regression(results, result_count)) {
        return 1;
    }

    return 0;
}
