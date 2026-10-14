/**
 * @file profiler_interop.cpp
 * @brief C ABI bridge for the C++20 profiler implementation.
 */

#include "../debug/diagnostics_profile_report.hpp"
#include "vj/utils/profiler.hpp"

VJProfiler* vj_profiler_global(void) {
    return vj::utils::vj_profiler_global_impl();
}

void vj_profiler_global_reset(void) {
    vj::utils::vj_profiler_global_reset_impl();
}

void vj_profiler_global_report(FILE* output, VJProfileFormat format) {
    vj::utils::vj_profiler_global_report_impl(output, format);
}

bool vj_diagnostics_profile_capture_global(VjDiagnosticsProfileSnapshot** out_snapshot) {
    return vj::utils::vj_diagnostics_profile_capture_global_impl(out_snapshot);
}

void vj_diagnostics_profile_release_snapshot(VjDiagnosticsProfileSnapshot* snapshot) {
    vj::utils::vj_diagnostics_profile_release_snapshot_impl(snapshot);
}

VJProfiler* vj_profiler_create(void) {
    return vj::utils::vj_profiler_create_impl();
}

void vj_profiler_destroy(VJProfiler* profiler) {
    vj::utils::vj_profiler_destroy_impl(profiler);
}

void vj_profiler_reset(VJProfiler* profiler) {
    vj::utils::vj_profiler_reset_impl(profiler);
}

void vj_profiler_set_enabled(VJProfiler* profiler, bool enabled) {
    vj::utils::vj_profiler_set_enabled_impl(profiler, enabled);
}

void vj_profiler_set_memory_tracking(VJProfiler* profiler, bool enabled) {
    vj::utils::vj_profiler_set_memory_tracking_impl(profiler, enabled);
}

void vj_profiler_start(VJProfiler* profiler, const char* name) {
    vj::utils::vj_profiler_start_impl(profiler, name);
}

void vj_profiler_stop(VJProfiler* profiler, const char* name) {
    vj::utils::vj_profiler_stop_impl(profiler, name);
}

size_t vj_profiler_scope_enter(VJProfiler* profiler, const char* name) {
    return vj::utils::vj_profiler_scope_enter_impl(profiler, name);
}

void vj_profiler_scope_exit(VJProfiler* profiler) {
    vj::utils::vj_profiler_scope_exit_impl(profiler);
}

uint64_t vj_profiler_timestamp_ns(void) {
    return vj::utils::vj_profiler_timestamp_ns_impl();
}

void vj_profiler_alloc(VJProfiler* profiler, size_t size) {
    vj::utils::vj_profiler_alloc_impl(profiler, size);
}

void vj_profiler_free(VJProfiler* profiler, size_t size) {
    vj::utils::vj_profiler_free_impl(profiler, size);
}

const char* vj_profiler_format_time(uint64_t ns, char* buffer, size_t size) {
    return vj::utils::vj_profiler_format_time_impl(ns, buffer, size);
}

const char* vj_profiler_format_memory(size_t bytes, char* buffer, size_t size) {
    return vj::utils::vj_profiler_format_memory_impl(bytes, buffer, size);
}

void vj_profiler_report(VJProfiler* profiler, FILE* output, VJProfileFormat format) {
    vj::utils::vj_profiler_report_impl(profiler, output, format);
}

void vj_profiler_report_sorted(VJProfiler* profiler, FILE* output, VJProfileFormat format,
                               VJProfileSortOrder sort_order) {
    vj::utils::vj_profiler_report_sorted_impl(profiler, output, format, sort_order);
}

bool vj_profiler_report_to_file(VJProfiler* profiler, const char* path, VJProfileFormat format) {
    return vj::utils::vj_profiler_report_to_file_impl(profiler, path, format);
}

const VJProfileEntry* vj_profiler_get_entry(VJProfiler* profiler, const char* name) {
    return vj::utils::vj_profiler_get_entry_impl(profiler, name);
}

const VJProfileEntry* vj_profiler_get_entry_at(VJProfiler* profiler, size_t index) {
    return vj::utils::vj_profiler_get_entry_at_impl(profiler, index);
}

size_t vj_profiler_entry_count(VJProfiler* profiler) {
    return vj::utils::vj_profiler_entry_count_impl(profiler);
}

bool vj_profiler_external_detected(void) {
    return vj::utils::vj_profiler_external_detected_impl();
}

const char* vj_profiler_external_name(void) {
    return vj::utils::vj_profiler_external_name_impl();
}

void vj_profiler_marker(const char* name) {
    vj::utils::vj_profiler_marker_impl(name);
}
