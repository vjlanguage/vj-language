#pragma once
/**
 * @file profiler.hpp
 * @brief C++20 profiler implementation hooks.
 *
 * Backing implementation in `src/utils/profiler.cpp`; C callers use `profiler_interop.cpp`.
 *
 * @namespace vj::utils
 * @see profiler_interop.cpp
 */

#include "vj/profiler.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

struct VjDiagnosticsProfileSnapshot;

namespace vj::utils {

VJProfiler* vj_profiler_global_impl(void);
void vj_profiler_global_reset_impl(void);
void vj_profiler_global_report_impl(FILE* output, VJProfileFormat format);

bool vj_diagnostics_profile_capture_global_impl(VjDiagnosticsProfileSnapshot** out_snapshot);
void vj_diagnostics_profile_release_snapshot_impl(VjDiagnosticsProfileSnapshot* snapshot);

VJProfiler* vj_profiler_create_impl(void);
void vj_profiler_destroy_impl(VJProfiler* profiler);
void vj_profiler_reset_impl(VJProfiler* profiler);
void vj_profiler_set_enabled_impl(VJProfiler* profiler, bool enabled);
void vj_profiler_set_memory_tracking_impl(VJProfiler* profiler, bool enabled);

void vj_profiler_start_impl(VJProfiler* profiler, const char* name);
void vj_profiler_stop_impl(VJProfiler* profiler, const char* name);
size_t vj_profiler_scope_enter_impl(VJProfiler* profiler, const char* name);
void vj_profiler_scope_exit_impl(VJProfiler* profiler);

uint64_t vj_profiler_timestamp_ns_impl(void);
void vj_profiler_alloc_impl(VJProfiler* profiler, size_t size);
void vj_profiler_free_impl(VJProfiler* profiler, size_t size);

const char* vj_profiler_format_time_impl(uint64_t ns, char* buffer, size_t size);
const char* vj_profiler_format_memory_impl(size_t bytes, char* buffer, size_t size);

void vj_profiler_report_impl(VJProfiler* profiler, FILE* output, VJProfileFormat format);
void vj_profiler_report_sorted_impl(VJProfiler* profiler, FILE* output, VJProfileFormat format,
                                    VJProfileSortOrder sort_order);
bool vj_profiler_report_to_file_impl(VJProfiler* profiler, const char* path, VJProfileFormat format);

const VJProfileEntry* vj_profiler_get_entry_impl(VJProfiler* profiler, const char* name);
const VJProfileEntry* vj_profiler_get_entry_at_impl(VJProfiler* profiler, size_t index);
size_t vj_profiler_entry_count_impl(VJProfiler* profiler);

bool vj_profiler_external_detected_impl(void);
const char* vj_profiler_external_name_impl(void);
void vj_profiler_marker_impl(const char* name);

}  // namespace vj::utils
