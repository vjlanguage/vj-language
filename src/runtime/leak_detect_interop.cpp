/**
 * @file leak_detect_interop.cpp
 * @brief C ABI bridge for the C++20 leak-detection implementation.
 */

#include "vj/runtime/leak_detect_impl.hpp"

#include "vj/leak_detect.hpp"

VjLeakDetector* vj_leak_create(const VjLeakOptions* options) {
    return vj::runtime::leak_create_impl(options);
}

void vj_leak_destroy(VjLeakDetector* detector) {
    vj::runtime::leak_destroy_impl(detector);
}

VjLeakDetector* vj_leak_global(void) {
    return vj::runtime::leak_global_impl();
}

void vj_leak_shutdown(void) {
    vj::runtime::leak_shutdown_impl();
}

void vj_leak_track_alloc(VjLeakDetector* detector, void* ptr, size_t size, const char* file, int line, const char* func) {
    vj::runtime::leak_track_alloc_impl(detector, ptr, size, file, line, func);
}

bool vj_leak_track_free(VjLeakDetector* detector, void* ptr, const char* file, int line, const char* func) {
    return vj::runtime::leak_track_free_impl(detector, ptr, file, line, func);
}

void vj_leak_track_realloc(VjLeakDetector* detector, void* old_ptr, void* new_ptr, size_t new_size, const char* file, int line, const char* func) {
    vj::runtime::leak_track_realloc_impl(detector, old_ptr, new_ptr, new_size, file, line, func);
}

void* vj_leak_malloc(VjLeakDetector* detector, size_t size, const char* file, int line, const char* func) {
    return vj::runtime::leak_malloc_impl(detector, size, file, line, func);
}

void* vj_leak_calloc(VjLeakDetector* detector, size_t count, size_t size, const char* file, int line, const char* func) {
    return vj::runtime::leak_calloc_impl(detector, count, size, file, line, func);
}

void* vj_leak_realloc(VjLeakDetector* detector, void* ptr, size_t size, const char* file, int line, const char* func) {
    return vj::runtime::leak_realloc_impl(detector, ptr, size, file, line, func);
}

void vj_leak_free(VjLeakDetector* detector, void* ptr, const char* file, int line, const char* func) {
    vj::runtime::leak_free_impl(detector, ptr, file, line, func);
}

void vj_leak_get_stats(VjLeakDetector* detector, VjLeakStats* stats) {
    vj::runtime::leak_get_stats_impl(detector, stats);
}

size_t vj_leak_count(VjLeakDetector* detector) {
    return vj::runtime::leak_count_impl(detector);
}

size_t vj_leak_bytes(VjLeakDetector* detector) {
    return vj::runtime::leak_bytes_impl(detector);
}

bool vj_leak_is_tracked(VjLeakDetector* detector, void* ptr) {
    return vj::runtime::leak_is_tracked_impl(detector, ptr);
}

const VjAllocRecord* vj_leak_get_record(VjLeakDetector* detector, void* ptr) {
    return vj::runtime::leak_get_record_impl(detector, ptr);
}

void vj_leak_report(VjLeakDetector* detector, VjLeakReportType type) {
    vj::runtime::leak_report_impl(detector, type);
}

bool vj_leak_report_to_file(VjLeakDetector* detector, VjLeakReportType type, VjLeakReportFormat format, const char* filename) {
    return vj::runtime::leak_report_to_file_impl(detector, type, format, filename);
}

char* vj_leak_report_to_string(VjLeakDetector* detector, VjLeakReportType type, VjLeakReportFormat format) {
    return vj::runtime::leak_report_to_string_impl(detector, type, format);
}

size_t vj_leak_foreach(VjLeakDetector* detector, VjLeakCallback* callback, void* user_data) {
    return vj::runtime::leak_foreach_impl(detector, callback, user_data);
}

size_t vj_leak_check_boundaries(VjLeakDetector* detector) {
    return vj::runtime::leak_check_boundaries_impl(detector);
}

bool vj_leak_check_ptr_boundaries(VjLeakDetector* detector, void* ptr) {
    return vj::runtime::leak_check_ptr_boundaries_impl(detector, ptr);
}

void vj_leak_set_enabled(VjLeakDetector* detector, bool enabled) {
    vj::runtime::leak_set_enabled_impl(detector, enabled);
}

bool vj_leak_is_enabled(VjLeakDetector* detector) {
    return vj::runtime::leak_is_enabled_impl(detector);
}

void vj_leak_reset(VjLeakDetector* detector) {
    vj::runtime::leak_reset_impl(detector);
}

uint64_t vj_leak_mark(VjLeakDetector* detector) {
    return vj::runtime::leak_mark_impl(detector);
}

size_t vj_leak_check_since(VjLeakDetector* detector, uint64_t marker) {
    return vj::runtime::leak_check_since_impl(detector, marker);
}
