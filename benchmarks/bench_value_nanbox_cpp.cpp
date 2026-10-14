/**
 * @file bench_value_nanbox_cpp.cpp
 * @brief NaN-boxed VjValue benchmarks via C++20 ValueView wrapper.
 */

extern "C" {
#include "vj/benchmark.hpp"
#include "vj/value.hpp"
}

#include "vj/value_view.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

struct NanboxCtx {
    int ops;
};

static void bench_nanbox_view_pack_unpack(void* userdata) {
    auto* ctx = static_cast<NanboxCtx*>(userdata);
    int64_t sum = 0;
    volatile int ops = ctx->ops;

    for (int i = 0; i < ops; i++) {
        vj::ValueView view{vj_value_int(static_cast<int64_t>(i))};
        if (view.is_int()) {
            sum += view.as_int();
        }
    }

    VJ_BENCH_KEEP(sum);
}

static void bench_nanbox_view_type_checks(void* userdata) {
    auto* ctx = static_cast<NanboxCtx*>(userdata);
    int hits = 0;
    volatile int ops = ctx->ops;

    for (int i = 0; i < ops; i++) {
        const vj::ValueView values[4] = {
            vj::ValueView{vj_value_null()},
            vj::ValueView{vj_value_bool((i & 1) != 0)},
            vj::ValueView{vj_value_int(i)},
            vj::ValueView{vj_value_double(static_cast<double>(i) * 0.5)},
        };

        for (const auto& view : values) {
            switch (view.tag()) {
                case vj::VjValueTagEnum::Null:
                    hits += 1;
                    break;
                case vj::VjValueTagEnum::Bool:
                    hits += view.as_bool() ? 1 : 0;
                    break;
                case vj::VjValueTagEnum::Int:
                    hits += static_cast<int>(view.as_int());
                    break;
                case vj::VjValueTagEnum::Double:
                    hits += static_cast<int>(view.as_double());
                    break;
                default:
                    break;
            }
        }
    }

    VJ_BENCH_KEEP(hits);
}

int main(int argc, char** argv) {
    size_t iterations = 100;
    const char* format = "text";
    const char* output_file = nullptr;

    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = static_cast<size_t>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
        } else if (std::strcmp(argv[i], "-h") == 0 || std::strcmp(argv[i], "--help") == 0) {
            std::printf("Usage: %s [-i N] [-f text|json] [-o FILE]\n", argv[0]);
            return 0;
        }
    }

    static_assert(sizeof(VjValue) == sizeof(uint64_t), "VjValue must remain 64-bit NaN-box");
    static_assert(sizeof(vj::ValueView) == sizeof(VjValue), "ValueView must not add overhead");

    NanboxCtx ctx = { .ops = 10000 };

    VJBenchmark* bench = vj_benchmark_create("VjValue NaN-box (C++ ValueView)");
    vj_benchmark_set_warmup(bench, 10);
    vj_benchmark_run(bench, "value/cpp_view_pack_unpack", iterations, bench_nanbox_view_pack_unpack, &ctx);
    vj_benchmark_run(bench, "value/cpp_view_type_checks", iterations, bench_nanbox_view_type_checks, &ctx);

    VJBenchFormat fmt = VJ_BENCH_FORMAT_TEXT;
    if (std::strcmp(format, "json") == 0) {
        fmt = VJ_BENCH_FORMAT_JSON;
    }

    if (output_file) {
        vj_benchmark_save(bench, output_file, fmt);
        std::printf("Results saved to: %s\n", output_file);
    } else {
        vj_benchmark_report(bench, stdout, fmt);
    }

    vj_benchmark_destroy(bench);
    return 0;
}
