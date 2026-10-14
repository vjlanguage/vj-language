#pragma once
/**
 * @file leak_detect_impl.hpp
 * @brief C++20 memory leak detection implementation hooks.
 *
 * Backing implementation in `src/runtime/leak_detect.cpp`; C callers use
 * `leak_detect_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "vj/leak_detect.hpp"

namespace vj::runtime {

VjLeakDetector* leak_create_impl(const VjLeakOptions* options);
void leak_destroy_impl(VjLeakDetector* detector);
VjLeakDetector* leak_global_impl(void);
void leak_shutdown_impl(void);
void leak_track_alloc_impl(VjLeakDetector* detector, void* ptr, size_t size, const char* file, int line, const char* func);
bool leak_track_free_impl(VjLeakDetector* detector, void* ptr, const char* file, int line, const char* func);
void leak_track_realloc_impl(VjLeakDetector* detector, void* old_ptr, void* new_ptr, size_t new_size, const char* file, int line, const char* func);
void* leak_malloc_impl(VjLeakDetector* detector, size_t size, const char* file, int line, const char* func);
void* leak_calloc_impl(VjLeakDetector* detector, size_t count, size_t size, const char* file, int line, const char* func);
void* leak_realloc_impl(VjLeakDetector* detector, void* ptr, size_t size, const char* file, int line, const char* func);
void leak_free_impl(VjLeakDetector* detector, void* ptr, const char* file, int line, const char* func);
void leak_get_stats_impl(VjLeakDetector* detector, VjLeakStats* stats);
size_t leak_count_impl(VjLeakDetector* detector);
size_t leak_bytes_impl(VjLeakDetector* detector);
bool leak_is_tracked_impl(VjLeakDetector* detector, void* ptr);
const VjAllocRecord* leak_get_record_impl(VjLeakDetector* detector, void* ptr);
void leak_report_impl(VjLeakDetector* detector, VjLeakReportType type);
bool leak_report_to_file_impl(VjLeakDetector* detector, VjLeakReportType type, VjLeakReportFormat format, const char* filename);
char* leak_report_to_string_impl(VjLeakDetector* detector, VjLeakReportType type, VjLeakReportFormat format);
size_t leak_foreach_impl(VjLeakDetector* detector, VjLeakCallback* callback, void* user_data);
size_t leak_check_boundaries_impl(VjLeakDetector* detector);
bool leak_check_ptr_boundaries_impl(VjLeakDetector* detector, void* ptr);
void leak_set_enabled_impl(VjLeakDetector* detector, bool enabled);
bool leak_is_enabled_impl(VjLeakDetector* detector);
void leak_reset_impl(VjLeakDetector* detector);
uint64_t leak_mark_impl(VjLeakDetector* detector);
size_t leak_check_since_impl(VjLeakDetector* detector, uint64_t marker);

}  // namespace vj::runtime
