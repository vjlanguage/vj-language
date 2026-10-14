/**
 * @file benchmark_interop.cpp
 * @brief C ABI bridge for the C++20 benchmark implementation.
 */

#include "vj/benchmark_impl.hpp"

extern "C" {

VJBenchmark* vj_benchmark_create(const char* name) {
    return ::vj::utils::vj_benchmark_create(name);
}

void vj_benchmark_destroy(VJBenchmark* bench) {
    ::vj::utils::vj_benchmark_destroy(bench);
}

void vj_benchmark_set_warmup(VJBenchmark* bench, size_t warmup) {
    ::vj::utils::vj_benchmark_set_warmup(bench, warmup);
}

void vj_benchmark_set_iterations(VJBenchmark* bench, size_t iterations) {
    ::vj::utils::vj_benchmark_set_iterations(bench, iterations);
}

void vj_benchmark_set_setup(VJBenchmark* bench, VJBenchSetupFunc* setup, void* userdata) {
    ::vj::utils::vj_benchmark_set_setup(bench, setup, userdata);
}

void vj_benchmark_set_teardown(VJBenchmark* bench, VJBenchSetupFunc* teardown, void* userdata) {
    ::vj::utils::vj_benchmark_set_teardown(bench, teardown, userdata);
}

void vj_benchmark_set_threshold(VJBenchmark* bench, double threshold) {
    ::vj::utils::vj_benchmark_set_threshold(bench, threshold);
}

VJBenchResult* vj_benchmark_run(VJBenchmark* bench, const char* name, size_t iterations,
                                VJBenchFunc* func, void* userdata) {
    return ::vj::utils::vj_benchmark_run(bench, name, iterations, func, userdata);
}

VJBenchResult* vj_benchmark_run_throughput(VJBenchmark* bench, const char* name, size_t iterations,
                                           size_t bytes_per_iteration, VJBenchFunc* func,
                                           void* userdata) {
    return ::vj::utils::vj_benchmark_run_throughput(bench, name, iterations, bytes_per_iteration,
                                                    func, userdata);
}

void vj_benchmark_begin(VJBenchmark* bench, const char* name) {
    ::vj::utils::vj_benchmark_begin(bench, name);
}

void vj_benchmark_end(VJBenchmark* bench, const char* name) {
    ::vj::utils::vj_benchmark_end(bench, name);
}

VJBenchResult* vj_benchmark_finalize(VJBenchmark* bench, const char* name) {
    return ::vj::utils::vj_benchmark_finalize(bench, name);
}

size_t vj_benchmark_count(const VJBenchmark* bench) {
    return ::vj::utils::vj_benchmark_count(bench);
}

const VJBenchResult* vj_benchmark_get_result(const VJBenchmark* bench, size_t index) {
    return ::vj::utils::vj_benchmark_get_result(bench, index);
}

const VJBenchResult* vj_benchmark_find_result(const VJBenchmark* bench, const char* name) {
    return ::vj::utils::vj_benchmark_find_result(bench, name);
}

bool vj_benchmark_has_regression(const VJBenchmark* bench) {
    return ::vj::utils::vj_benchmark_has_regression(bench);
}

char* vj_benchmark_format_time(uint64_t ns, char* buffer, size_t buffer_size) {
    return ::vj::utils::vj_benchmark_format_time(ns, buffer, buffer_size);
}

char* vj_benchmark_format_throughput(double bytes_per_sec, char* buffer, size_t buffer_size) {
    return ::vj::utils::vj_benchmark_format_throughput(bytes_per_sec, buffer, buffer_size);
}

void vj_benchmark_report(const VJBenchmark* bench, FILE* output, VJBenchFormat format) {
    ::vj::utils::vj_benchmark_report(bench, output, format);
}

bool vj_benchmark_save(const VJBenchmark* bench, const char* filename, VJBenchFormat format) {
    return ::vj::utils::vj_benchmark_save(bench, filename, format);
}

bool vj_benchmark_load_baseline(VJBenchmark* bench, const char* filename) {
    return ::vj::utils::vj_benchmark_load_baseline(bench, filename);
}

bool vj_benchmark_save_baseline(const VJBenchmark* bench, const char* filename) {
    return ::vj::utils::vj_benchmark_save_baseline(bench, filename);
}

uint64_t vj_benchmark_now_ns(void) {
    return ::vj::utils::vj_benchmark_now_ns();
}

void vj_benchmark_do_not_optimize(void* ptr) {
    ::vj::utils::vj_benchmark_do_not_optimize(ptr);
}

void vj_benchmark_clobber_memory(void) {
    ::vj::utils::vj_benchmark_clobber_memory();
}

}  // extern "C"
