/**
 * @file bench_value_nanbox.cpp
 * @brief NaN-boxed VjValue hot-path benchmarks (C inline API).
 */

extern "C" {
#include "vj/benchmark.hpp"
#include "vj/value.hpp"
}


#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef struct {
    int ops;
} NanboxCtx;

static void bench_nanbox_pack_unpack(void* userdata) {
    NanboxCtx* ctx = (NanboxCtx*)userdata;
    volatile int64_t sum = 0;

    for (int i = 0; i < ctx->ops; i++) {
        VjValue v = vj_value_int((int64_t)i);
        if (vj_is_int(v)) {
            sum += vj_as_int(v);
        }
    }

    VJ_BENCH_KEEP(sum);
}

static void bench_nanbox_type_checks(void* userdata) {
    NanboxCtx* ctx = (NanboxCtx*)userdata;
    volatile int hits = 0;

    for (int i = 0; i < ctx->ops; i++) {
        VjValue values[4];
        values[0] = vj_value_null();
        values[1] = vj_value_bool(i & 1);
        values[2] = vj_value_int(i);
        values[3] = vj_value_double((double)i * 0.5);

        for (int j = 0; j < 4; j++) {
            if (vj_is_null(values[j])) {
                hits++;
            } else if (vj_is_bool(values[j])) {
                hits += vj_as_bool(values[j]) ? 1 : 0;
            } else if (vj_is_int(values[j])) {
                hits += (int)vj_as_int(values[j]);
            } else if (vj_is_number(values[j])) {
                hits += (int)vj_as_number(values[j]);
            }
        }
    }

    VJ_BENCH_KEEP(hits);
}

static void bench_nanbox_equality(void* userdata) {
    NanboxCtx* ctx = (NanboxCtx*)userdata;
    volatile int eq = 0;

    for (int i = 0; i < ctx->ops; i++) {
        VjValue a = vj_value_int(i);
        VjValue b = vj_value_int(i);
        if (vj_value_equal(a, b)) {
            eq++;
        }
    }

    VJ_BENCH_KEEP(eq);
}

int main(int argc, char** argv) {
    size_t iterations = 100;
    const char* format = "text";
    const char* output_file = nullptr;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = (size_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [-i N] [-f text|json] [-o FILE]\n", argv[0]);
            return 0;
        }
    }

    NanboxCtx ctx = { .ops = 10000 };

    VJBenchmark* bench = vj_benchmark_create("VjValue NaN-box (C API)");
    vj_benchmark_set_warmup(bench, 10);
    vj_benchmark_run(bench, "value/nanbox_pack_unpack", iterations, bench_nanbox_pack_unpack, &ctx);
    vj_benchmark_run(bench, "value/nanbox_type_checks", iterations, bench_nanbox_type_checks, &ctx);
    vj_benchmark_run(bench, "value/nanbox_equality", iterations, bench_nanbox_equality, &ctx);

    VJBenchFormat fmt = VJ_BENCH_FORMAT_TEXT;
    if (strcmp(format, "json") == 0) {
        fmt = VJ_BENCH_FORMAT_JSON;
    }

    if (output_file) {
        vj_benchmark_save(bench, output_file, fmt);
        printf("Results saved to: %s\n", output_file);
    } else {
        vj_benchmark_report(bench, stdout, fmt);
    }

    vj_benchmark_destroy(bench);
    return 0;
}
