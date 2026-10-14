/**
 * @file bench_xxhash.cpp
 * @brief Google Benchmark port of the xxHash perf test  (T-10.5)
 *
 * Measures XXH64 throughput on various input sizes.
 * Build: zig build bench-cpp -Dgoogle-benchmark=true
 */

#include <benchmark/benchmark.h>
#include <cstring>
#include <string>

extern "C" {
#include "vj_xxhash.hpp"
}

// ---------------------------------------------------------------------------
// Short path string (typical VJ import identifier)
// ---------------------------------------------------------------------------
static void BM_XXH64_ShortPath(benchmark::State& state) {
    const char* path = "/project/src/main.vj";
    const std::size_t len = std::strlen(path);
    for (auto _ : state) {
        benchmark::DoNotOptimize(XXH64(path, len, 0));
    }
    state.SetBytesProcessed(static_cast<int64_t>(state.iterations()) *
                            static_cast<int64_t>(len));
}
BENCHMARK(BM_XXH64_ShortPath);

// ---------------------------------------------------------------------------
// Long path string (deep nested module path)
// ---------------------------------------------------------------------------
static void BM_XXH64_LongPath(benchmark::State& state) {
    const char* path = "/Users/macbook/lab/vj/stdlib/express/router/middleware/auth/jwtValidator.vj";
    const std::size_t len = std::strlen(path);
    for (auto _ : state) {
        benchmark::DoNotOptimize(XXH64(path, len, 0));
    }
    state.SetBytesProcessed(static_cast<int64_t>(state.iterations()) *
                            static_cast<int64_t>(len));
}
BENCHMARK(BM_XXH64_LongPath);

// ---------------------------------------------------------------------------
// Variable-size buffer (parametric)
// ---------------------------------------------------------------------------
static void BM_XXH64_Buffer(benchmark::State& state) {
    const std::size_t sz = static_cast<std::size_t>(state.range(0));
    std::string buf(sz, 'x');
    for (auto _ : state) {
        benchmark::DoNotOptimize(XXH64(buf.data(), sz, 0));
    }
    state.SetBytesProcessed(static_cast<int64_t>(state.iterations()) *
                            static_cast<int64_t>(sz));
}
BENCHMARK(BM_XXH64_Buffer)->Range(8, 8 << 12);  // 8 B … 32 KB

BENCHMARK_MAIN();
