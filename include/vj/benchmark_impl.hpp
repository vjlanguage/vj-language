#pragma once
/**
 * @file benchmark_impl.hpp
 * @brief C++ implementation declarations for the benchmark facade.
 */

#include "vj/benchmark.hpp"

namespace vj::utils {

VJBenchmark* vj_benchmark_create(const char* name);
void vj_benchmark_destroy(VJBenchmark* bench);
void vj_benchmark_set_warmup(VJBenchmark* bench, size_t warmup);
void vj_benchmark_set_iterations(VJBenchmark* bench, size_t iterations);
void vj_benchmark_set_setup(VJBenchmark* bench, VJBenchSetupFunc setup, void* userdata);
void vj_benchmark_set_teardown(VJBenchmark* bench, VJBenchSetupFunc teardown, void* userdata);
void vj_benchmark_set_threshold(VJBenchmark* bench, double threshold);
VJBenchResult* vj_benchmark_run(VJBenchmark* bench, const char* name, size_t iterations,
                                VJBenchFunc func, void* userdata);
VJBenchResult* vj_benchmark_run_throughput(VJBenchmark* bench, const char* name,
                                           size_t iterations, size_t bytes_per_iteration,
                                           VJBenchFunc func, void* userdata);
void vj_benchmark_begin(VJBenchmark* bench, const char* name);
void vj_benchmark_end(VJBenchmark* bench, const char* name);
VJBenchResult* vj_benchmark_finalize(VJBenchmark* bench, const char* name);
size_t vj_benchmark_count(const VJBenchmark* bench);
const VJBenchResult* vj_benchmark_get_result(const VJBenchmark* bench, size_t index);
const VJBenchResult* vj_benchmark_find_result(const VJBenchmark* bench, const char* name);
bool vj_benchmark_has_regression(const VJBenchmark* bench);
char* vj_benchmark_format_time(uint64_t ns, char* buffer, size_t buffer_size);
char* vj_benchmark_format_throughput(double bytes_per_sec, char* buffer, size_t buffer_size);
void vj_benchmark_report(const VJBenchmark* bench, FILE* output, VJBenchFormat format);
bool vj_benchmark_save(const VJBenchmark* bench, const char* filename, VJBenchFormat format);
bool vj_benchmark_load_baseline(VJBenchmark* bench, const char* filename);
bool vj_benchmark_save_baseline(const VJBenchmark* bench, const char* filename);
uint64_t vj_benchmark_now_ns(void);
void vj_benchmark_do_not_optimize(void* ptr);
void vj_benchmark_clobber_memory(void);

}  // namespace vj::utils
