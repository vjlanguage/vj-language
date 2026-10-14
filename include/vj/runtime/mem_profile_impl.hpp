#pragma once
/**
 * @file mem_profile_impl.hpp
 * @brief C++20 memory profiling implementation hooks.
 *
 * Backing implementation in `src/runtime/mem_profile.cpp`; C callers use
 * `mem_profile_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "vj/mem_profile.hpp"

namespace vj::runtime {

VjMemProfiler* mem_profiler_create_impl(void);
VjMemProfiler* mem_profiler_create_with_config_impl(const VjProfileConfig* config);
void mem_profiler_destroy_impl(VjMemProfiler* profiler);
void mem_profiler_enable_impl(VjMemProfiler* profiler);
void mem_profiler_disable_impl(VjMemProfiler* profiler);
void mem_profiler_pause_impl(VjMemProfiler* profiler);
void mem_profiler_resume_impl(VjMemProfiler* profiler);
void mem_profiler_reset_impl(VjMemProfiler* profiler);
void mem_profiler_alloc_impl(VjMemProfiler* profiler, void* ptr, size_t size, const char* file, int line, const char* function);
void mem_profiler_free_impl(VjMemProfiler* profiler, void* ptr);
void mem_profiler_realloc_impl(VjMemProfiler* profiler, void* old_ptr, void* new_ptr, size_t new_size, const char* file, int line, const char* function);
void mem_profiler_gc_start_impl(VjMemProfiler* profiler);
void mem_profiler_gc_end_impl(VjMemProfiler* profiler, size_t freed_bytes);
const VjProfileStats* mem_profiler_stats_impl(const VjMemProfiler* profiler);
const VjAllocSiteStats* mem_profiler_sites_impl(const VjMemProfiler* profiler, size_t* count);
size_t mem_profiler_top_sites_by_bytes_impl(const VjMemProfiler* profiler, size_t n, VjAllocSiteStats* out);
size_t mem_profiler_top_sites_by_count_impl(const VjMemProfiler* profiler, size_t n, VjAllocSiteStats* out);
const VjSizeHistogram* mem_profiler_histogram_impl(const VjMemProfiler* profiler);
const VjMemTimeline* mem_profiler_timeline_impl(const VjMemProfiler* profiler);
double mem_profiler_fragmentation_impl(const VjMemProfiler* profiler);
size_t mem_profiler_find_leaks_impl(const VjMemProfiler* profiler, double threshold_ms, VjTrackedAlloc* out, size_t max_count);
size_t mem_profiler_bytes_by_type_impl(const VjMemProfiler* profiler, const char* type_keyword);
size_t mem_profiler_report_impl(const VjMemProfiler* profiler, VjReportFormat format, char* buffer, size_t buffer_size);
void mem_profiler_print_summary_impl(const VjMemProfiler* profiler);
void mem_profiler_print_histogram_impl(const VjMemProfiler* profiler);
void mem_profiler_print_top_sites_impl(const VjMemProfiler* profiler, size_t n);

}  // namespace vj::runtime
