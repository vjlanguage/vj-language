/**
 * @file leak_detect.cpp
 * @brief Memory leak detection implementation
 */

#include "vj/runtime/leak_detect_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <stdint.h>
#include <time.h>
#include <stdlib.h>
#include <stdatomic.h>

namespace vj::runtime::detail {

// ============================================================================
// Internal Structures
// ============================================================================

/**
 * @brief Hash table bucket for allocation records
 */
struct AllocBucket {
    VjAllocRecord* records;
    size_t count;
    size_t capacity;
};

/**
 * @brief Leak detector state
 */
struct LeakDetectorState {
    VjLeakOptions options;
    
    // Hash table for fast pointer lookup
    AllocBucket* buckets;
    size_t bucket_count;
    
    // All records (for iteration)
    VjAllocRecord* all_records;
    size_t record_count;
    size_t record_capacity;
    
    // Statistics
    VjLeakStats stats;
    
    // State
    bool enabled;
    atomic_uint_fast64_t next_alloc_id;
    uint64_t current_marker;
};

// Global detector
static LeakDetectorState* g_global_detector = nullptr; // NOLINT(misc-use-anonymous-namespace)
static bool g_atexit_registered = false; // NOLINT(misc-use-anonymous-namespace)

// ============================================================================
// Hash Table Helpers
// ============================================================================

static size_t ptr_hash(void* ptr, size_t bucket_count) // NOLINT(misc-use-anonymous-namespace)
{
    uintptr_t h = (uintptr_t)ptr;
    h ^= h >> 16;
    h *= 0x85ebca6b;
    h ^= h >> 13;
    h *= 0xc2b2ae35;
    h ^= h >> 16;
    return h % bucket_count;
}

static VjAllocRecord* find_record(LeakDetectorState* detector, void* ptr) // NOLINT(misc-use-anonymous-namespace)
{
    if (!detector || !ptr) return nullptr;

    size_t const idx = ptr_hash(ptr, detector->bucket_count);
    AllocBucket const* bucket = &detector->buckets[idx];

    for (size_t i = 0; i < bucket->count; i++) {
        if (bucket->records[i].ptr == ptr) {
            return &bucket->records[i];
        }
    }
    return nullptr;
}

static bool add_record(LeakDetectorState* detector, const VjAllocRecord* record) // NOLINT(misc-use-anonymous-namespace)
{
    if (!detector || !record) return false;
    
    // Add to hash table
    size_t const idx = ptr_hash(record->ptr, detector->bucket_count);
    AllocBucket* bucket = &detector->buckets[idx];
    
    if (bucket->count >= bucket->capacity) {
        size_t const new_cap = bucket->capacity ? bucket->capacity * 2 : 4;
        VjAllocRecord* new_records = static_cast<VjAllocRecord*>(vj_heap_realloc(bucket->records, 
                                              new_cap * sizeof(VjAllocRecord)));
        if (!new_records) return false;
        bucket->records = new_records;
        bucket->capacity = new_cap;
    }
    
    bucket->records[bucket->count++] = *record;
    
    // Add to all_records for iteration
    if (detector->record_count >= detector->record_capacity) {
        size_t new_cap = detector->record_capacity ? detector->record_capacity * 2 : 64;
        new_cap = std::min(new_cap, detector->options.max_tracked_allocs);
        if (detector->record_count >= new_cap) {
            return true;  // Limit reached, but hash table still updated
        }
        VjAllocRecord* new_all = static_cast<VjAllocRecord*>(vj_heap_realloc(detector->all_records,
                                          new_cap * sizeof(VjAllocRecord)));
        if (!new_all) return true;
        detector->all_records = new_all;
        detector->record_capacity = new_cap;
    }
    
    detector->all_records[detector->record_count++] = *record;
    
    return true;
}

static uint64_t get_timestamp(void) // NOLINT(misc-use-anonymous-namespace)
{
    struct timespec ts;
    // POSIX monotonic clock API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ((uint64_t)ts.tv_sec * 1000000000ULL) + (uint64_t)ts.tv_nsec;
}

// ============================================================================
// Boundary Checking Helpers
// ============================================================================

static void* get_user_ptr(void* real_ptr, bool check_boundaries) // NOLINT(misc-use-anonymous-namespace)
{
    if (!check_boundaries) return real_ptr;
    return (char*)real_ptr + VJ_LEAK_BOUNDARY_SIZE;
}

static void* get_real_ptr(void* user_ptr, bool check_boundaries) // NOLINT(misc-use-anonymous-namespace)
{
    if (!check_boundaries) return user_ptr;
    return (char*)user_ptr - VJ_LEAK_BOUNDARY_SIZE;
}

static size_t get_real_size(size_t user_size, bool check_boundaries) // NOLINT(misc-use-anonymous-namespace)
{
    if (!check_boundaries) return user_size;
    return user_size + ((size_t)2 * VJ_LEAK_BOUNDARY_SIZE);
}

static void write_boundary(void* real_ptr, size_t user_size) // NOLINT(misc-use-anonymous-namespace)
{
    // Callers allocate get_real_size(user_size), so both boundary regions fit
    // exactly around the requested user payload.
    uint32_t* front = (uint32_t*)real_ptr;
    for (size_t i = 0; i < VJ_LEAK_BOUNDARY_SIZE / sizeof(uint32_t); i++) {
        front[i] = VJ_LEAK_BOUNDARY_PATTERN; // NOLINT(clang-analyzer-security.ArrayBound)
    }
    
    uint32_t* back = (uint32_t*)((char*)real_ptr + VJ_LEAK_BOUNDARY_SIZE + user_size);
    for (size_t i = 0; i < VJ_LEAK_BOUNDARY_SIZE / sizeof(uint32_t); i++) {
        back[i] = VJ_LEAK_BOUNDARY_PATTERN;
    }
}

static bool check_boundary(void* real_ptr, size_t user_size) // NOLINT(misc-use-anonymous-namespace)
{
    uint32_t const* front = (uint32_t*)real_ptr;
    for (size_t i = 0; i < VJ_LEAK_BOUNDARY_SIZE / sizeof(uint32_t); i++) {
        if (front[i] != VJ_LEAK_BOUNDARY_PATTERN) return false;
    }

    uint32_t const* back = (uint32_t*)((char*)real_ptr + VJ_LEAK_BOUNDARY_SIZE + user_size);
    for (size_t i = 0; i < VJ_LEAK_BOUNDARY_SIZE / sizeof(uint32_t); i++) {
        if (back[i] != VJ_LEAK_BOUNDARY_PATTERN) return false;
    }
    
    return true;
}

static void fill_freed_pattern(void* ptr, size_t size) // NOLINT(misc-use-anonymous-namespace)
{
    uint32_t* p = (uint32_t*)ptr;
    size_t const count = size / sizeof(uint32_t);
    for (size_t i = 0; i < count; i++) {
        p[i] = VJ_LEAK_FREED_PATTERN;
    }
}

// ============================================================================
// Lifecycle
// ============================================================================

LeakDetectorState* leak_create_state(const VjLeakOptions* options);
void leak_destroy_state(LeakDetectorState* detector);
LeakDetectorState* leak_global_state(void);
void leak_shutdown_state(void);
void leak_report_state(LeakDetectorState* detector, VjLeakReportType type);
void* leak_malloc_state(LeakDetectorState* detector, size_t size, const char* file, int line, const char* func);
void leak_free_state(LeakDetectorState* detector, void* ptr, const char* file, int line, const char* func);
char* leak_report_to_string_state(LeakDetectorState* detector, VjLeakReportType type, VjLeakReportFormat format);

static void atexit_handler(void) // NOLINT(misc-use-anonymous-namespace)
{
    if (g_global_detector) {
        if (g_global_detector->options.report_on_exit) {
            leak_report_state(g_global_detector, VjLeakReportType::VJ_LEAK_REPORT_BRIEF);
        }
        leak_destroy_state(g_global_detector);
        g_global_detector = nullptr;
    }
}

LeakDetectorState* leak_create_state(const VjLeakOptions* options) {
    LeakDetectorState* detector = static_cast<LeakDetectorState*>(vj_heap_calloc(1, sizeof(LeakDetectorState)));
    if (!detector) return nullptr;
    
    detector->options = options ? *options : vj_leak_default_options();
    detector->enabled = true;
    atomic_init(&detector->next_alloc_id, 1);
    
    // Initialize hash table
    detector->bucket_count = 1024;
    detector->buckets = static_cast<decltype(detector->buckets)>(vj_heap_calloc(detector->bucket_count, sizeof(AllocBucket)));
    if (!detector->buckets) {
        vj_heap_free(detector);
        return nullptr;
    }
    
    return detector;
}

void leak_destroy_state(LeakDetectorState* detector) {
    if (!detector) return;
    
    // Free hash table buckets
    for (size_t i = 0; i < detector->bucket_count; i++) {
        vj_heap_free(detector->buckets[i].records);
    }
    vj_heap_free(detector->buckets);
    
    // Free all_records
    vj_heap_free(detector->all_records);
    
    vj_heap_free(detector);
}

LeakDetectorState* leak_global_state(void) {
    if (!g_global_detector) {
        g_global_detector = leak_create_state(nullptr);
        if (!g_atexit_registered && g_global_detector) {
            atexit(atexit_handler);
            g_atexit_registered = true;
        }
    }
    return g_global_detector;
}

void leak_shutdown_state(void) {
    if (g_global_detector) {
        leak_report_state(g_global_detector, VjLeakReportType::VJ_LEAK_REPORT_BRIEF);
        leak_destroy_state(g_global_detector);
        g_global_detector = nullptr;
    }
}

// ============================================================================
// Allocation Tracking
// ============================================================================

void leak_track_alloc_state(LeakDetectorState* detector,
                          void* ptr,
                          size_t size,
                          const char* file,
                          int line,
                          const char* func) {
    if (!detector || !detector->enabled || !ptr) return;

    VjAllocRecord const record = {.ptr = ptr,
                                  .size = size,
                                  .file = file,
                                  .line = line,
                                  .func = func,
                                  .timestamp = get_timestamp(),
                                  .alloc_id = atomic_fetch_add(&detector->next_alloc_id, 1),
                                  .stack = {},
                                  .stack_depth = 0,
                                  .freed = false,
                                  .free_timestamp = 0};

    add_record(detector, &record);
    
    // Update stats
    detector->stats.total_allocations++;
    detector->stats.total_bytes_allocated += size;
    detector->stats.current_allocations++;
    detector->stats.current_bytes += size;

    detector->stats.peak_allocations =
        std::max(detector->stats.current_allocations, detector->stats.peak_allocations);
    detector->stats.peak_bytes =
        std::max(detector->stats.current_bytes, detector->stats.peak_bytes);
}

bool leak_track_free_state(LeakDetectorState* detector,
                         void* ptr,
                         const char* file,
                         int line,
                         const char* func) {
    if (!detector || !detector->enabled) return true;
    
    if (!ptr) {
        detector->stats.null_frees++;
        return true;
    }
    
    VjAllocRecord* record = find_record(detector, ptr);
    
    if (!record) {
        detector->stats.untracked_frees++;
        return false;
    }
    
    if (record->freed) {
        detector->stats.double_frees_detected++;
        fprintf(stderr, "[LEAK] Double free detected!\n");
        fprintf(stderr, "  Pointer: %p\n", ptr);
        fprintf(stderr, "  Originally allocated at: %s:%d (%s)\n",
                record->file, record->line, record->func);
        fprintf(stderr, "  First freed, now freed again at: %s:%d (%s)\n",
                file, line, func);
        
        if (detector->options.abort_on_double_free) {
            // Terminal abort is the configured response to double-free corruption.
            // NOLINTNEXTLINE(misc-include-cleaner)
            abort();
        }
        return false;
    }
    
    // Check boundaries before freeing
    if (detector->options.check_boundaries) {
        void* real_ptr = get_real_ptr(ptr, true);
        if (!check_boundary(real_ptr, record->size)) {
            detector->stats.boundary_violations++;
            fprintf(stderr, "[LEAK] Boundary violation detected!\n");
            fprintf(stderr, "  Pointer: %p\n", ptr);
            fprintf(stderr, "  Allocated at: %s:%d (%s)\n",
                    record->file, record->line, record->func);
            fprintf(stderr, "  Freed at: %s:%d (%s)\n",
                    file, line, func);
            
            if (detector->options.abort_on_boundary_violation) {
                // Terminal abort is the configured response to boundary corruption.
                // NOLINTNEXTLINE(misc-include-cleaner)
                abort();
            }
        }
    }
    
    record->freed = true;
    record->free_timestamp = get_timestamp();
    
    // Update stats
    detector->stats.total_frees++;
    detector->stats.total_bytes_freed += record->size;
    detector->stats.current_allocations--;
    detector->stats.current_bytes -= record->size;
    
    return true;
}

void leak_track_realloc_state(LeakDetectorState* detector,
                            void* old_ptr,
                            void* new_ptr,
                            size_t new_size,
                            const char* file,
                            int line,
                            const char* func) {
    if (!detector || !detector->enabled) return;
    
    if (old_ptr) {
        leak_track_free_state(detector, old_ptr, file, line, func);
    }
    if (new_ptr) {
        leak_track_alloc_state(detector, new_ptr, new_size, file, line, func);
    }
}

// ============================================================================
// Wrapped Allocation Functions
// ============================================================================

void* leak_malloc_state(LeakDetectorState* detector,
                      size_t size,
                      const char* file,
                      int line,
                      const char* func) {
    bool const check_bounds = (detector != nullptr) && detector->options.check_boundaries;
    size_t const real_size = get_real_size(size, check_bounds);

    void* real_ptr = vj_heap_alloc(real_size);
    if (!real_ptr) return nullptr;
    
    void* user_ptr = get_user_ptr(real_ptr, check_bounds);
    
    if (check_bounds) {
        write_boundary(real_ptr, size);
    }
    
    leak_track_alloc_state(detector, user_ptr, size, file, line, func);
    
    return user_ptr;
}

void* leak_calloc_state(LeakDetectorState* detector,
                      size_t count,
                      size_t size,
                      const char* file,
                      int line,
                      const char* func) {
    size_t const total = count * size;
    void* ptr = leak_malloc_state(detector, total, file, line, func);
    if (ptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void* leak_realloc_state(LeakDetectorState* detector,
                       void* ptr,
                       size_t size,
                       const char* file,
                       int line,
                       const char* func) {
    if (!ptr) {
        return leak_malloc_state(detector, size, file, line, func);
    }
    
    if (size == 0) {
        leak_free_state(detector, ptr, file, line, func);
        return nullptr;
    }
    
    // Get old size
    VjAllocRecord const* record = find_record(detector, ptr);
    size_t const old_size = record ? record->size : 0;

    // Allocate new
    void* new_ptr = leak_malloc_state(detector, size, file, line, func);
    if (!new_ptr) return nullptr;
    
    // Copy old data
    size_t const copy_size = old_size < size ? old_size : size;
    memcpy(new_ptr, ptr, copy_size);
    
    // Free old
    leak_free_state(detector, ptr, file, line, func);
    
    return new_ptr;
}

void leak_free_state(LeakDetectorState* detector,
                   void* ptr,
                   const char* file,
                   int line,
                   const char* func) {
    if (!ptr) return;

    VjAllocRecord const* record = find_record(detector, ptr);
    size_t const size = record ? record->size : 0;

    bool const valid = leak_track_free_state(detector, ptr, file, line, func);

    bool const check_bounds = (detector != nullptr) && detector->options.check_boundaries;
    void* real_ptr = get_real_ptr(ptr, check_bounds);
    
    if (valid && detector && detector->options.fill_freed_memory && size > 0) {
        fill_freed_pattern(ptr, size);
    }
    
    // Only free if tracking was valid or no tracking
    if (valid || !detector) {
        vj_heap_free(real_ptr);
    }
}

// ============================================================================
// Query Functions
// ============================================================================

void leak_get_stats_state(LeakDetectorState* detector, VjLeakStats* stats) {
    if (!detector || !stats) return;
    *stats = detector->stats;
}

size_t leak_count_state(LeakDetectorState* detector) {
    if (!detector) return 0;
    return detector->stats.current_allocations;
}

size_t leak_bytes_state(LeakDetectorState* detector) {
    if (!detector) return 0;
    return detector->stats.current_bytes;
}

bool leak_is_tracked_state(LeakDetectorState* detector, void* ptr) {
    VjAllocRecord const* record = find_record(detector, ptr);
    return (record != nullptr) && !record->freed;
}

const VjAllocRecord* leak_get_record_state(LeakDetectorState* detector, void* ptr) {
    return find_record(detector, ptr);
}

// ============================================================================
// Reporting
// ============================================================================

void leak_report_state(LeakDetectorState* detector, VjLeakReportType type) {
    if (!detector) return;

    VjLeakStats const stats = detector->stats;

    fprintf(stderr, "\n=== Memory Leak Report ===\n\n");
    
    // Summary
    fprintf(stderr, "Total Allocations: %zu\n", stats.total_allocations);
    fprintf(stderr, "Total Frees: %zu\n", stats.total_frees);
    fprintf(stderr, "Current Leaks: %zu (%zu bytes)\n",
            stats.current_allocations, stats.current_bytes);
    fprintf(stderr, "Peak Usage: %zu allocations, %zu bytes\n",
            stats.peak_allocations, stats.peak_bytes);
    
    if (stats.double_frees_detected > 0) {
        fprintf(stderr, "Double Frees Detected: %zu\n", stats.double_frees_detected);
    }
    if (stats.boundary_violations > 0) {
        fprintf(stderr, "Boundary Violations: %zu\n", stats.boundary_violations);
    }
    
    if (type == VjLeakReportType::VJ_LEAK_REPORT_SUMMARY) {
        fprintf(stderr, "\n");
        return;
    }
    
    // List leaks
    if (stats.current_allocations > 0) {
        fprintf(stderr, "\nLeaked Allocations:\n");
        fprintf(stderr, "-------------------\n");
        
        size_t shown = 0;
    size_t const max_show = (type == VjLeakReportType::VJ_LEAK_REPORT_BRIEF) ? 10 : SIZE_MAX;

        for (size_t b = 0; b < detector->bucket_count && shown < max_show; b++) {
            AllocBucket const* bucket = &detector->buckets[b];
            for (size_t i = 0; i < bucket->count && shown < max_show; i++) {
                VjAllocRecord const* record = &bucket->records[i];
                if (!record->freed) {
                    fprintf(stderr, "  %p: %zu bytes at %s:%d (%s)\n",
                            record->ptr, record->size,
                            record->file ? record->file : "unknown",
                            record->line,
                            record->func ? record->func : "unknown");
                    shown++;
                }
            }
        }
        
        if (shown < stats.current_allocations) {
            fprintf(stderr, "  ... and %zu more\n",
                    stats.current_allocations - shown);
        }
    }
    
    fprintf(stderr, "\n");
}

bool leak_report_to_file_state(LeakDetectorState* detector,
                             VjLeakReportType type,
                             VjLeakReportFormat format,
                             const char* filename) {
    if (!detector || !filename) return false;
    
    char* content = leak_report_to_string_state(detector, type, format);
    if (!content) return false;
    
    FILE* f = fopen(filename, "w");
    if (!f) {
        vj_heap_free(content);
        return false;
    }
    
    fputs(content, f);
    fclose(f);
    vj_heap_free(content);
    
    return true;
}

char* leak_report_to_string_state(LeakDetectorState* detector,
                                VjLeakReportType type,
                                VjLeakReportFormat format) {
    if (!detector) return nullptr;
    
    // Estimate buffer size
    size_t const buf_size = 4096 + (detector->stats.current_allocations * 256);
    char* buf = static_cast<char*>(vj_heap_alloc(buf_size));
    if (!buf) return nullptr;
    
    size_t pos = 0;
    
    if (format == VjLeakReportFormat::VJ_LEAK_FORMAT_JSON) {
        pos += snprintf(buf + pos, buf_size - pos, "{\n");
        pos += snprintf(buf + pos, buf_size - pos, "  \"summary\": {\n");
        pos += snprintf(buf + pos, buf_size - pos,
                        "    \"total_allocations\": %zu,\n",
                        detector->stats.total_allocations);
        pos += snprintf(buf + pos, buf_size - pos,
                        "    \"total_frees\": %zu,\n",
                        detector->stats.total_frees);
        pos += snprintf(buf + pos, buf_size - pos,
                        "    \"current_leaks\": %zu,\n",
                        detector->stats.current_allocations);
        pos += snprintf(buf + pos, buf_size - pos,
                        "    \"leaked_bytes\": %zu\n",
                        detector->stats.current_bytes);
        pos += snprintf(buf + pos, buf_size - pos, "  }");
        
        if (type != VjLeakReportType::VJ_LEAK_REPORT_SUMMARY) {
            pos += snprintf(buf + pos, buf_size - pos, ",\n  \"leaks\": [\n");
            bool first = true;
            for (size_t b = 0; b < detector->bucket_count; b++) {
                AllocBucket const* bucket = &detector->buckets[b];
                for (size_t i = 0; i < bucket->count; i++) {
                    VjAllocRecord const* record = &bucket->records[i];
                    if (!record->freed || type == VjLeakReportType::VJ_LEAK_REPORT_ALL) {
                        if (!first) pos += snprintf(buf + pos, buf_size - pos, ",\n");
                        pos += snprintf(buf + pos, buf_size - pos,
                                        "    {\"ptr\": \"%p\", \"size\": %zu, "
                                        "\"file\": \"%s\", \"line\": %d, "
                                        "\"func\": \"%s\", \"freed\": %s}",
                                        record->ptr, record->size,
                                        record->file ? record->file : "",
                                        record->line,
                                        record->func ? record->func : "",
                                        record->freed ? "true" : "false");
                        first = false;
                    }
                }
            }
            pos += snprintf(buf + pos, buf_size - pos, "\n  ]");
        }
        
        snprintf(buf + pos, buf_size - pos, "\n}\n");
    } else if (format == VjLeakReportFormat::VJ_LEAK_FORMAT_CSV) {
        pos += snprintf(buf + pos, buf_size - pos,
                        "ptr,size,file,line,func,freed\n");
        for (size_t b = 0; b < detector->bucket_count; b++) {
            AllocBucket const* bucket = &detector->buckets[b];
            for (size_t i = 0; i < bucket->count; i++) {
                VjAllocRecord const* record = &bucket->records[i];
                if (!record->freed || type == VjLeakReportType::VJ_LEAK_REPORT_ALL) {
                    pos += snprintf(buf + pos, buf_size - pos,
                                    "%p,%zu,%s,%d,%s,%s\n",
                                    record->ptr, record->size,
                                    record->file ? record->file : "",
                                    record->line,
                                    record->func ? record->func : "",
                                    record->freed ? "true" : "false");
                }
            }
        }
    } else {
        // Text format
        pos += snprintf(buf + pos, buf_size - pos,
                        "Memory Leak Report\n==================\n\n");
        pos += snprintf(buf + pos, buf_size - pos,
                        "Total Allocations: %zu\n",
                        detector->stats.total_allocations);
        pos += snprintf(buf + pos, buf_size - pos,
                        "Total Frees: %zu\n",
                        detector->stats.total_frees);
        pos += snprintf(buf + pos, buf_size - pos,
                        "Current Leaks: %zu (%zu bytes)\n\n",
                        detector->stats.current_allocations,
                        detector->stats.current_bytes);
        
        if (type != VjLeakReportType::VJ_LEAK_REPORT_SUMMARY && detector->stats.current_allocations > 0) {
            pos += snprintf(buf + pos, buf_size - pos, "Leaked Allocations:\n");
            for (size_t b = 0; b < detector->bucket_count; b++) {
                AllocBucket const* bucket = &detector->buckets[b];
                for (size_t i = 0; i < bucket->count; i++) {
                    VjAllocRecord const* record = &bucket->records[i];
                    if (!record->freed) {
                        pos += snprintf(buf + pos, buf_size - pos,
                                        "  %p: %zu bytes at %s:%d (%s)\n",
                                        record->ptr, record->size,
                                        record->file ? record->file : "unknown",
                                        record->line,
                                        record->func ? record->func : "unknown");
                    }
                }
            }
        }
    }
    
    return buf;
}

// ============================================================================
// Iteration
// ============================================================================

size_t leak_foreach_state(LeakDetectorState* detector,
                        VjLeakCallback* callback,
                        void* user_data) {
    if (!detector || !callback) return 0;
    
    size_t count = 0;
    // Iterate through all hash buckets
    for (size_t b = 0; b < detector->bucket_count; b++) {
        AllocBucket const* bucket = &detector->buckets[b];
        for (size_t i = 0; i < bucket->count; i++) {
            VjAllocRecord const* record = &bucket->records[i];
            if (!record->freed) {
                if (!callback(record, user_data)) return count;
                count++;
            }
        }
    }
    return count;
}

// ============================================================================
// Boundary Checking
// ============================================================================

size_t leak_check_boundaries_state(LeakDetectorState* detector) {
    if (!detector || !detector->options.check_boundaries) return 0;
    
    size_t violations = 0;
    for (size_t b = 0; b < detector->bucket_count; b++) {
        AllocBucket const* bucket = &detector->buckets[b];
        for (size_t i = 0; i < bucket->count; i++) {
            VjAllocRecord const* record = &bucket->records[i];
            if (!record->freed) {
                void* real_ptr = get_real_ptr(record->ptr, true);
                if (!check_boundary(real_ptr, record->size)) {
                    violations++;
                    fprintf(stderr, "[LEAK] Boundary violation: %p at %s:%d\n",
                            record->ptr, record->file, record->line);
                }
            }
        }
    }
    
    detector->stats.boundary_violations += violations;
    return violations;
}

bool leak_check_ptr_boundaries_state(LeakDetectorState* detector, void* ptr) {
    if (!detector || !detector->options.check_boundaries || !ptr) return true;

    VjAllocRecord const* record = find_record(detector, ptr);
    if (!record || record->freed) return true;
    
    void* real_ptr = get_real_ptr(ptr, true);
    return check_boundary(real_ptr, record->size);
}

// ============================================================================
// Debug Support
// ============================================================================

void leak_set_enabled_state(LeakDetectorState* detector, bool enabled) {
    if (detector) detector->enabled = enabled;
}

bool leak_is_enabled_state(LeakDetectorState* detector) {
    return (detector != nullptr) && detector->enabled;
}

void leak_reset_state(LeakDetectorState* detector) {
    if (!detector) return;
    
    // Clear hash table
    for (size_t i = 0; i < detector->bucket_count; i++) {
        detector->buckets[i].count = 0;
    }
    
    // Clear all records
    detector->record_count = 0;
    
    // Reset stats
    memset(&detector->stats, 0, sizeof(detector->stats));
    
    // Reset ID counter
    atomic_store(&detector->next_alloc_id, 1);
}

uint64_t leak_mark_state(LeakDetectorState* detector) {
    if (!detector) return 0;
    return detector->current_marker = atomic_load(&detector->next_alloc_id);
}

size_t leak_check_since_state(LeakDetectorState* detector, uint64_t marker) {
    if (!detector) return 0;
    
    size_t count = 0;
    // Iterate through all hash buckets
    for (size_t b = 0; b < detector->bucket_count; b++) {
        AllocBucket const* bucket = &detector->buckets[b];
        for (size_t i = 0; i < bucket->count; i++) {
            VjAllocRecord const* record = &bucket->records[i];
            if (!record->freed && record->alloc_id >= marker) {
                count++;
            }
        }
    }
    return count;
}


}  // namespace vj::runtime::detail

namespace vj::runtime {
VjLeakDetector* leak_create_impl(const VjLeakOptions* options) {
    return reinterpret_cast<VjLeakDetector*>(detail::leak_create_state(options));
}

void leak_destroy_impl(VjLeakDetector* detector) {
    detail::leak_destroy_state(reinterpret_cast<detail::LeakDetectorState*>(detector));
}

VjLeakDetector* leak_global_impl(void) {
    return reinterpret_cast<VjLeakDetector*>(detail::leak_global_state());
}

void leak_shutdown_impl(void) {
    detail::leak_shutdown_state();
}

void leak_track_alloc_impl(VjLeakDetector* detector, void* ptr, size_t size, const char* file, int line, const char* func) {
    detail::leak_track_alloc_state(reinterpret_cast<detail::LeakDetectorState*>(detector), ptr, size, file, line, func);
}

bool leak_track_free_impl(VjLeakDetector* detector, void* ptr, const char* file, int line, const char* func) {
    return detail::leak_track_free_state(reinterpret_cast<detail::LeakDetectorState*>(detector), ptr, file, line, func);
}

void leak_track_realloc_impl(VjLeakDetector* detector, void* old_ptr, void* new_ptr, size_t new_size, const char* file, int line, const char* func) {
    detail::leak_track_realloc_state(reinterpret_cast<detail::LeakDetectorState*>(detector), old_ptr, new_ptr, new_size, file, line, func);
}

void* leak_malloc_impl(VjLeakDetector* detector, size_t size, const char* file, int line, const char* func) {
    return detail::leak_malloc_state(reinterpret_cast<detail::LeakDetectorState*>(detector), size, file, line, func);
}

void* leak_calloc_impl(VjLeakDetector* detector, size_t count, size_t size, const char* file, int line, const char* func) {
    return detail::leak_calloc_state(reinterpret_cast<detail::LeakDetectorState*>(detector), count, size, file, line, func);
}

void* leak_realloc_impl(VjLeakDetector* detector, void* ptr, size_t size, const char* file, int line, const char* func) {
    return detail::leak_realloc_state(reinterpret_cast<detail::LeakDetectorState*>(detector), ptr, size, file, line, func);
}

void leak_free_impl(VjLeakDetector* detector, void* ptr, const char* file, int line, const char* func) {
    detail::leak_free_state(reinterpret_cast<detail::LeakDetectorState*>(detector), ptr, file, line, func);
}

void leak_get_stats_impl(VjLeakDetector* detector, VjLeakStats* stats) {
    detail::leak_get_stats_state(reinterpret_cast<detail::LeakDetectorState*>(detector), stats);
}

size_t leak_count_impl(VjLeakDetector* detector) {
    return detail::leak_count_state(reinterpret_cast<detail::LeakDetectorState*>(detector));
}

size_t leak_bytes_impl(VjLeakDetector* detector) {
    return detail::leak_bytes_state(reinterpret_cast<detail::LeakDetectorState*>(detector));
}

bool leak_is_tracked_impl(VjLeakDetector* detector, void* ptr) {
    return detail::leak_is_tracked_state(reinterpret_cast<detail::LeakDetectorState*>(detector), ptr);
}

const VjAllocRecord* leak_get_record_impl(VjLeakDetector* detector, void* ptr) {
    return detail::leak_get_record_state(reinterpret_cast<detail::LeakDetectorState*>(detector), ptr);
}

void leak_report_impl(VjLeakDetector* detector, VjLeakReportType type) {
    detail::leak_report_state(reinterpret_cast<detail::LeakDetectorState*>(detector), type);
}

bool leak_report_to_file_impl(VjLeakDetector* detector, VjLeakReportType type, VjLeakReportFormat format, const char* filename) {
    return detail::leak_report_to_file_state(reinterpret_cast<detail::LeakDetectorState*>(detector), type, format, filename);
}

char* leak_report_to_string_impl(VjLeakDetector* detector, VjLeakReportType type, VjLeakReportFormat format) {
    return detail::leak_report_to_string_state(reinterpret_cast<detail::LeakDetectorState*>(detector), type, format);
}

size_t leak_foreach_impl(VjLeakDetector* detector, VjLeakCallback* callback, void* user_data) {
    return detail::leak_foreach_state(reinterpret_cast<detail::LeakDetectorState*>(detector), callback, user_data);
}

size_t leak_check_boundaries_impl(VjLeakDetector* detector) {
    return detail::leak_check_boundaries_state(reinterpret_cast<detail::LeakDetectorState*>(detector));
}

bool leak_check_ptr_boundaries_impl(VjLeakDetector* detector, void* ptr) {
    return detail::leak_check_ptr_boundaries_state(reinterpret_cast<detail::LeakDetectorState*>(detector), ptr);
}

void leak_set_enabled_impl(VjLeakDetector* detector, bool enabled) {
    detail::leak_set_enabled_state(reinterpret_cast<detail::LeakDetectorState*>(detector), enabled);
}

bool leak_is_enabled_impl(VjLeakDetector* detector) {
    return detail::leak_is_enabled_state(reinterpret_cast<detail::LeakDetectorState*>(detector));
}

void leak_reset_impl(VjLeakDetector* detector) {
    detail::leak_reset_state(reinterpret_cast<detail::LeakDetectorState*>(detector));
}

uint64_t leak_mark_impl(VjLeakDetector* detector) {
    return detail::leak_mark_state(reinterpret_cast<detail::LeakDetectorState*>(detector));
}

size_t leak_check_since_impl(VjLeakDetector* detector, uint64_t marker) {
    return detail::leak_check_since_state(reinterpret_cast<detail::LeakDetectorState*>(detector), marker);
}

}  // namespace vj::runtime
