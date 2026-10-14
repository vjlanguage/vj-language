/**
 * @file bench_interface_dispatch.cpp
 * @brief Compare direct static calls with an explicit interface function table.
 */

extern "C" {
#include "vj/benchmark.hpp"
}

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

struct Speaker {
    int64_t bias;
};

using SpeakFn = int64_t (*)(const Speaker&, int64_t);

struct InterfaceSpeaker {
    const Speaker* receiver;
    SpeakFn speak;
};

struct DispatchContext {
    Speaker speaker;
    InterfaceSpeaker interface_speaker;
    int64_t input;
};

#if defined(__clang__) || defined(__GNUC__)
#define VJ_NOINLINE __attribute__((noinline))
#else
#define VJ_NOINLINE
#endif

static VJ_NOINLINE int64_t speak_static(const Speaker& speaker, int64_t input) {
    return speaker.bias + input;
}

static VJ_NOINLINE int64_t speak_dynamic(const Speaker& speaker, int64_t input) {
    return speaker.bias + input;
}

static void bench_static_dispatch(void* userdata) {
    auto* const context = static_cast<DispatchContext*>(userdata);
    int64_t result = 0;
    for (int i = 0; i < 1000; ++i) {
        result += speak_static(context->speaker, context->input + i);
    }
    VJ_BENCH_KEEP(result);
}

static void bench_dynamic_dispatch(void* userdata) {
    auto* const context = static_cast<DispatchContext*>(userdata);
    int64_t result = 0;
    for (int i = 0; i < 1000; ++i) {
        result += context->interface_speaker.speak(
            *context->interface_speaker.receiver, context->input + i);
    }
    VJ_BENCH_KEEP(result);
}

int main(int argc, char** argv) {
    size_t iterations = 100;
    const char* format = "text";
    const char* output_file = nullptr;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = static_cast<size_t>(std::strtoull(argv[++i], nullptr, 10));
        } else if (std::strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
        }
    }

    DispatchContext context{
        .speaker = {.bias = 7},
        .interface_speaker = {.receiver = &context.speaker, .speak = speak_dynamic},
        .input = 11,
    };

    VJBenchmark* const benchmark = vj_benchmark_create("Interface Dispatch Comparison");
    vj_benchmark_set_warmup(benchmark, 10);
    vj_benchmark_run(benchmark, "dispatch/static", iterations, bench_static_dispatch, &context);
    vj_benchmark_run(benchmark, "dispatch/dynamic-interface", iterations,
                     bench_dynamic_dispatch, &context);

    VJBenchFormat output_format = VJ_BENCH_FORMAT_TEXT;
    if (std::strcmp(format, "json") == 0) {
        output_format = VJ_BENCH_FORMAT_JSON;
    }
    if (output_file) {
        vj_benchmark_save(benchmark, output_file, output_format);
    } else {
        vj_benchmark_report(benchmark, stdout, output_format);
    }
    vj_benchmark_destroy(benchmark);
    return 0;
}
