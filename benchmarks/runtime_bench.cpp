// Runtime performance benchmarks for the canonical Stage 9 runtime lane.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

#include "vj/allocator.hpp"
#include "vj/benchmark.hpp"
#include "vj/gc.hpp"
#include "vj/gen_gc.hpp"
#include "vj/runtime_ds.hpp"
#include "vj/shape.hpp"

typedef struct {
    GenGC* gc;
} GcBenchCtx;

typedef struct {
    FastAllocator* alloc;
} AllocBenchCtx;

typedef struct {
    ShapeRegistry* registry;
    Shape* shape;
    size_t next_field;
} ShapeBenchCtx;

typedef struct {
    RingBuffer ring;
    uint64_t next_value;
} RingBenchCtx;

static bool g_quiet_mode = false;

static void destroy_shape_ctx(ShapeBenchCtx* ctx);

static constexpr size_t kGcOpsPerSample = 256;
static constexpr size_t kAllocOpsPerSample = 256;
static constexpr size_t kLookupOpsPerSample = 512;
static constexpr size_t kRingOpsPerSample = 512;

static void bench_gc_alloc_sample(void* userdata) {
    GcBenchCtx* ctx = (GcBenchCtx*)userdata;
    void* last_obj = nullptr;
    for (size_t i = 0; i < kGcOpsPerSample; ++i) {
        void* obj = gen_gc_alloc(ctx->gc, GC_TYPE_OBJECT, 64);
        if (!obj) {
            gen_gc_minor_collect(ctx->gc);
            obj = gen_gc_alloc(ctx->gc, GC_TYPE_OBJECT, 64);
        }
        last_obj = obj;
    }
    VJ_BENCH_KEEP(last_obj);
}

static void bench_small_alloc_sample(void* userdata) {
    AllocBenchCtx* ctx = (AllocBenchCtx*)userdata;
    for (size_t i = 0; i < kAllocOpsPerSample; ++i) {
        void* ptr = fast_alloc(ctx->alloc, 32);
        if (!ptr) {
            return;
        }
        ((volatile char*)ptr)[0] = 1;
        fast_free(ctx->alloc, ptr, 32);
    }
}

static void bench_property_lookup_sample(void* userdata) {
    static const char* const kFields[] = {
        "field0", "field1", "field2", "field3", "field4",
        "field5", "field6", "field7", "field8", "field9",
    };
    ShapeBenchCtx* ctx = (ShapeBenchCtx*)userdata;
    const PropertyDescriptor* prop = nullptr;
    for (size_t i = 0; i < kLookupOpsPerSample; ++i) {
        const char* field = kFields[ctx->next_field % 10];
        ctx->next_field++;
        prop = shape_lookup_property(ctx->shape, field);
    }
    VJ_BENCH_KEEP(prop);
}

static void bench_ring_push_pop_sample(void* userdata) {
    RingBenchCtx* ctx = (RingBenchCtx*)userdata;
    uint64_t value = 0;
    for (size_t i = 0; i < kRingOpsPerSample; ++i) {
        if (!ring_try_push(&ctx->ring, ctx->next_value++)) {
            uint64_t discarded = 0;
            (void)ring_try_pop(&ctx->ring, &discarded);
            (void)ring_try_push(&ctx->ring, ctx->next_value++);
        }
        (void)ring_try_pop(&ctx->ring, &value);
    }
    VJ_BENCH_KEEP(value);
}

static void bench_runtime_startup_sample(void* userdata) {
    (void)userdata;
    GenGC* gc = gen_gc_create_default();
    FastAllocator* alloc = fast_alloc_create();
    ShapeRegistry* registry = shape_registry_create();
    if (registry) {
        shape_registry_destroy(registry);
    }
    if (alloc) {
        fast_alloc_destroy(alloc);
    }
    if (gc) {
        gen_gc_destroy(gc);
    }
}

static bool init_gc_ctx(GcBenchCtx* ctx) {
    ctx->gc = gen_gc_create_default();
    return ctx->gc != nullptr;
}

static void destroy_gc_ctx(GcBenchCtx* ctx) {
    if (ctx->gc) {
        gen_gc_destroy(ctx->gc);
        ctx->gc = nullptr;
    }
}

static bool init_alloc_ctx(AllocBenchCtx* ctx) {
    ctx->alloc = fast_alloc_create();
    return ctx->alloc != nullptr;
}

static void destroy_alloc_ctx(AllocBenchCtx* ctx) {
    if (ctx->alloc) {
        fast_alloc_destroy(ctx->alloc);
        ctx->alloc = nullptr;
    }
}

static bool init_shape_ctx(ShapeBenchCtx* ctx) {
    ctx->registry = shape_registry_create();
    ctx->shape = nullptr;
    ctx->next_field = 0;
    if (!ctx->registry) {
        return false;
    }

    ctx->shape = shape_get_empty(ctx->registry);
    for (int i = 0; i < 10; ++i) {
        char field_name[16];
        std::snprintf(field_name, sizeof(field_name), "field%d", i);
        ctx->shape = shape_add_property(ctx->registry, ctx->shape, field_name,
                                        static_cast<PropertyAttributes>(PROP_ATTR_DEFAULT));
        if (!ctx->shape) {
            destroy_shape_ctx(ctx);
            return false;
        }
    }
    return true;
}

static void destroy_shape_ctx(ShapeBenchCtx* ctx) {
    if (ctx->registry) {
        shape_registry_destroy(ctx->registry);
        ctx->registry = nullptr;
        ctx->shape = nullptr;
    }
}

static bool init_ring_ctx(RingBenchCtx* ctx) {
    ctx->next_value = 0;
    ring_init(&ctx->ring, 1024);
    return ctx->ring.capacity > 0 && ctx->ring.data != nullptr;
}

static void destroy_ring_ctx(RingBenchCtx* ctx) {
    ring_destroy(&ctx->ring);
}

static VJBenchFormat parse_format(const char* format) {
    if (std::strcmp(format, "json") == 0) {
        return VJ_BENCH_FORMAT_JSON;
    }
    if (std::strcmp(format, "csv") == 0) {
        return VJ_BENCH_FORMAT_CSV;
    }
    if (std::strcmp(format, "markdown") == 0) {
        return VJ_BENCH_FORMAT_MARKDOWN;
    }
    return VJ_BENCH_FORMAT_TEXT;
}

static void scale_result_ops(VJBenchResult* result, size_t ops_per_sample) {
    if (!result || ops_per_sample <= 1) {
        return;
    }
    result->ops_per_sec *= (double)ops_per_sample;
    if (result->throughput_mbps > 0.0) {
        result->throughput_mbps *= (double)ops_per_sample;
    }
}

static int run_selected_benchmarks(
    VJBenchmark* bench,
    size_t iterations,
    bool run_gc,
    bool run_alloc,
    bool run_shape,
    bool run_ds,
    bool run_startup
) {
    if (run_gc) {
        GcBenchCtx ctx{};
        if (!init_gc_ctx(&ctx)) {
            std::fprintf(stderr, "failed to create GC benchmark context\n");
            return 1;
        }
        VJBenchResult* result = vj_benchmark_run_throughput(
            bench,
            "Nursery allocation (64 bytes)",
            iterations,
            64 * kGcOpsPerSample,
            bench_gc_alloc_sample,
            &ctx
        );
        scale_result_ops(result, kGcOpsPerSample);
        destroy_gc_ctx(&ctx);
    }

    if (run_alloc) {
        AllocBenchCtx ctx{};
        if (!init_alloc_ctx(&ctx)) {
            std::fprintf(stderr, "failed to create allocator benchmark context\n");
            return 1;
        }
        VJBenchResult* result = vj_benchmark_run_throughput(
            bench,
            "Small alloc (32 bytes)",
            iterations,
            32 * kAllocOpsPerSample,
            bench_small_alloc_sample,
            &ctx
        );
        scale_result_ops(result, kAllocOpsPerSample);
        destroy_alloc_ctx(&ctx);
    }

    if (run_shape) {
        ShapeBenchCtx ctx{};
        if (!init_shape_ctx(&ctx)) {
            std::fprintf(stderr, "failed to create shape benchmark context\n");
            return 1;
        }
        VJBenchResult* result = vj_benchmark_run_throughput(
            bench,
            "Property lookup",
            iterations,
            0,
            bench_property_lookup_sample,
            &ctx
        );
        scale_result_ops(result, kLookupOpsPerSample);
        destroy_shape_ctx(&ctx);
    }

    if (run_ds) {
        RingBenchCtx ctx{};
        if (!init_ring_ctx(&ctx)) {
            std::fprintf(stderr, "failed to create ring benchmark context\n");
            return 1;
        }
        VJBenchResult* result = vj_benchmark_run_throughput(
            bench,
            "Push/Pop throughput",
            iterations,
            sizeof(uint64_t) * kRingOpsPerSample,
            bench_ring_push_pop_sample,
            &ctx
        );
        scale_result_ops(result, kRingOpsPerSample);
        destroy_ring_ctx(&ctx);
    }

    if (run_startup) {
        vj_benchmark_run(
            bench,
            "Runtime core bootstrap",
            iterations,
            bench_runtime_startup_sample,
            nullptr
        );
    }

    return 0;
}

int main(int argc, char** argv) {
    size_t iterations = 1000;
    const char* format = "text";
    const char* output_file = nullptr;
    const char* baseline_file = nullptr;
    double regression_threshold = 5.0;
    bool fail_on_regression = false;

    bool selected_any = false;
    bool run_gc = false;
    bool run_alloc = false;
    bool run_shape = false;
    bool run_ds = false;
    bool run_startup = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = (size_t)std::strtoull(argv[++i], nullptr, 10);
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
        } else if (std::strcmp(argv[i], "--throughput") == 0) {
            selected_any = true;
            run_gc = true;
            run_alloc = true;
            run_shape = true;
            run_ds = true;
        } else if (std::strcmp(argv[i], "--gc") == 0) {
            selected_any = true;
            run_gc = true;
        } else if (std::strcmp(argv[i], "--alloc") == 0) {
            selected_any = true;
            run_alloc = true;
        } else if (std::strcmp(argv[i], "--shape") == 0) {
            selected_any = true;
            run_shape = true;
        } else if (std::strcmp(argv[i], "--ds") == 0) {
            selected_any = true;
            run_ds = true;
        } else if (std::strcmp(argv[i], "--startup") == 0) {
            selected_any = true;
            run_startup = true;
        } else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            std::printf("Runtime Benchmarks\n\n");
            std::printf("Usage: %s [OPTIONS]\n\n", argv[0]);
            std::printf("Options:\n");
            std::printf("  -i N                    Number of iterations (default: 1000)\n");
            std::printf("  -f FORMAT               Output format: text, json, csv, markdown\n");
            std::printf("  -o FILE                 Output to file\n");
            std::printf("  --baseline FILE         Baseline JSON file for comparison\n");
            std::printf("  --threshold PCT         Regression threshold percentage (default: 5)\n");
            std::printf("  --fail-on-regression    Exit non-zero if a regression is detected\n");
            std::printf("  --throughput            Run the canonical throughput comparison lane\n");
            std::printf("  --startup               Run the runtime startup benchmark lane\n");
            std::printf("  --gc                    Run only the nursery allocation workload\n");
            std::printf("  --alloc                 Run only the allocator workload\n");
            std::printf("  --shape                 Run only the shape-system workload\n");
            std::printf("  --ds                    Run only the ring-buffer workload\n");
            std::printf("  -q, --quiet             Suppress progress output\n");
            std::printf("  -h, --help              Show this help\n");
            return 0;
        } else {
            std::fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    if (!selected_any) {
        run_gc = true;
        run_alloc = true;
        run_shape = true;
        run_ds = true;
        run_startup = true;
    }

    if (std::strcmp(format, "json") == 0 || output_file != nullptr) {
        g_quiet_mode = true;
    }

    const bool throughput_only = !run_startup && (run_gc || run_alloc || run_shape || run_ds);
    const bool startup_only = run_startup && !run_gc && !run_alloc && !run_shape && !run_ds;
    const char* suite_name = "Runtime Benchmarks";
    if (throughput_only) {
        suite_name = "Runtime Throughput Benchmarks";
    } else if (startup_only) {
        suite_name = "Runtime Startup Benchmarks";
    }

    VJBenchmark* bench = vj_benchmark_create(suite_name);
    if (!bench) {
        std::fprintf(stderr, "failed to create benchmark suite\n");
        return 1;
    }

    vj_benchmark_set_iterations(bench, iterations);
    vj_benchmark_set_threshold(bench, regression_threshold);

    if (baseline_file && !vj_benchmark_load_baseline(bench, baseline_file)) {
        std::fprintf(stderr, "failed to load baseline: %s\n", baseline_file);
        vj_benchmark_destroy(bench);
        return 1;
    }

    if (!g_quiet_mode) {
        std::fprintf(stderr, "Running runtime benchmark owner lane\n");
    }

    int run_status = run_selected_benchmarks(
        bench,
        iterations,
        run_gc,
        run_alloc,
        run_shape,
        run_ds,
        run_startup
    );
    if (run_status != 0) {
        vj_benchmark_destroy(bench);
        return run_status;
    }

    VJBenchFormat bench_format = parse_format(format);
    if (output_file) {
        if (!vj_benchmark_save(bench, output_file, bench_format)) {
            std::fprintf(stderr, "failed to save benchmark output: %s\n", output_file);
            vj_benchmark_destroy(bench);
            return 1;
        }
    } else {
        vj_benchmark_report(bench, stdout, bench_format);
    }

    bool has_regression = baseline_file && vj_benchmark_has_regression(bench);
    if (has_regression && fail_on_regression) {
        vj_benchmark_destroy(bench);
        return 1;
    }

    vj_benchmark_destroy(bench);
    return 0;
}
