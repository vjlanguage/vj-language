/**
 * @file mem_profile_interop.cpp
 * @brief C ABI bridge for the C++20 memory profiling implementation.
 */
#include "vj/runtime/mem_profile_impl.hpp"

#include "vj/mem_profile.hpp"

VjMemProfiler* vj_default_profiler = nullptr;

VjMemProfiler* vj_mem_profiler_create(void) {
    return vj::runtime::mem_profiler_create_impl();
}

VjMemProfiler* vj_mem_profiler_create_with_config(const VjProfileConfig* config) {
    return vj::runtime::mem_profiler_create_with_config_impl(config);
}

void vj_mem_profiler_destroy(VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_destroy_impl(profiler);
}

void vj_mem_profiler_enable(VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_enable_impl(profiler);
}

void vj_mem_profiler_disable(VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_disable_impl(profiler);
}

void vj_mem_profiler_pause(VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_pause_impl(profiler);
}

void vj_mem_profiler_resume(VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_resume_impl(profiler);
}

void vj_mem_profiler_reset(VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_reset_impl(profiler);
}

void vj_mem_profiler_alloc(VjMemProfiler* profiler, void* ptr, size_t size, const char* file, int line, const char* function) {
    vj::runtime::mem_profiler_alloc_impl(profiler, ptr, size, file, line, function);
}

void vj_mem_profiler_free(VjMemProfiler* profiler, void* ptr) {
    vj::runtime::mem_profiler_free_impl(profiler, ptr);
}

void vj_mem_profiler_realloc(VjMemProfiler* profiler, void* old_ptr, void* new_ptr, size_t new_size, const char* file, int line, const char* function) {
    vj::runtime::mem_profiler_realloc_impl(profiler, old_ptr, new_ptr, new_size, file, line, function);
}

void vj_mem_profiler_gc_start(VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_gc_start_impl(profiler);
}

void vj_mem_profiler_gc_end(VjMemProfiler* profiler, size_t freed_bytes) {
    vj::runtime::mem_profiler_gc_end_impl(profiler, freed_bytes);
}

const VjProfileStats* vj_mem_profiler_stats(const VjMemProfiler* profiler) {
    return vj::runtime::mem_profiler_stats_impl(profiler);
}

const VjAllocSiteStats* vj_mem_profiler_sites(const VjMemProfiler* profiler, size_t* count) {
    return vj::runtime::mem_profiler_sites_impl(profiler, count);
}

size_t vj_mem_profiler_top_sites_by_bytes(const VjMemProfiler* profiler, size_t n, VjAllocSiteStats* out) {
    return vj::runtime::mem_profiler_top_sites_by_bytes_impl(profiler, n, out);
}

size_t vj_mem_profiler_top_sites_by_count(const VjMemProfiler* profiler, size_t n, VjAllocSiteStats* out) {
    return vj::runtime::mem_profiler_top_sites_by_count_impl(profiler, n, out);
}

const VjSizeHistogram* vj_mem_profiler_histogram(const VjMemProfiler* profiler) {
    return vj::runtime::mem_profiler_histogram_impl(profiler);
}

const VjMemTimeline* vj_mem_profiler_timeline(const VjMemProfiler* profiler) {
    return vj::runtime::mem_profiler_timeline_impl(profiler);
}

double vj_mem_profiler_fragmentation(const VjMemProfiler* profiler) {
    return vj::runtime::mem_profiler_fragmentation_impl(profiler);
}

size_t vj_mem_profiler_find_leaks(const VjMemProfiler* profiler, double threshold_ms, VjTrackedAlloc* out, size_t max_count) {
    return vj::runtime::mem_profiler_find_leaks_impl(profiler, threshold_ms, out, max_count);
}

size_t vj_mem_profiler_bytes_by_type(const VjMemProfiler* profiler, const char* type_keyword) {
    return vj::runtime::mem_profiler_bytes_by_type_impl(profiler, type_keyword);
}

size_t vj_mem_profiler_report(const VjMemProfiler* profiler, VjReportFormat format, char* buffer, size_t buffer_size) {
    return vj::runtime::mem_profiler_report_impl(profiler, format, buffer, buffer_size);
}

void vj_mem_profiler_print_summary(const VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_print_summary_impl(profiler);
}

void vj_mem_profiler_print_histogram(const VjMemProfiler* profiler) {
    vj::runtime::mem_profiler_print_histogram_impl(profiler);
}

void vj_mem_profiler_print_top_sites(const VjMemProfiler* profiler, size_t n) {
    vj::runtime::mem_profiler_print_top_sites_impl(profiler, n);
}
