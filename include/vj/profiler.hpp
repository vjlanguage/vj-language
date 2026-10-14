/**
 * vjlanguage Profiler Utilities
 * 
 * Provides lightweight profiling tools for performance measurement
 * and optimization. Includes function timing, memory tracking,
 * and integration with external profiling tools.
 * 
 * Usage:
 *   #define VJ_PROFILER_ENABLED  // Enable profiling (before including)
 *   #include "vj/profiler.hpp"
 * 
 *   VJ_PROFILE_FUNCTION();  // Profile entire function
 *   VJ_PROFILE_SCOPE("parsing");  // Profile a named scope
 *   
 *   // Manual timing
 *   VJProfiler* p = vj_profiler_create();
 *   vj_profiler_start(p, "compile");
 *   // ... do work ...
 *   vj_profiler_stop(p, "compile");
 *   vj_profiler_report(p, stdout);
 *   vj_profiler_destroy(p);
 */

#ifndef VJ_PROFILER_HPP
#define VJ_PROFILER_HPP

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>

// ============================================================================
// Compile-time Configuration
// ============================================================================

// Enable profiling at compile time
#ifndef VJ_PROFILER_ENABLED
    #if defined(DEBUG) || defined(_DEBUG) || defined(VJ_DEBUG_ENABLED)
        #define VJ_PROFILER_ENABLED 1
    #else
        #define VJ_PROFILER_ENABLED 0
    #endif
#endif

// Maximum number of profile entries
#ifndef VJ_PROFILER_MAX_ENTRIES
    #define VJ_PROFILER_MAX_ENTRIES 1024
#endif

// Maximum depth of nested scopes
#ifndef VJ_PROFILER_MAX_DEPTH
    #define VJ_PROFILER_MAX_DEPTH 64
#endif

// Maximum name length for profile entries
#ifndef VJ_PROFILER_NAME_LENGTH
    #define VJ_PROFILER_NAME_LENGTH 128
#endif

// ============================================================================
// Data Structures
// ============================================================================

/**
 * Statistics for a single profiled region
 */
struct VJProfileEntry {
    char name[VJ_PROFILER_NAME_LENGTH];
    uint64_t call_count;        // Number of times this region was executed
    uint64_t total_time_ns;     // Total time spent in nanoseconds
    uint64_t min_time_ns;       // Minimum single execution time
    uint64_t max_time_ns;       // Maximum single execution time
    uint64_t self_time_ns;      // Time excluding child calls
    size_t memory_allocated;    // Total bytes allocated in this region
    size_t memory_freed;        // Total bytes freed in this region
    size_t peak_memory;         // Peak memory usage in this region
};

/**
 * Active scope for hierarchical timing
 */
struct VJProfileScope {
    const char* name;
    uint64_t start_time_ns;
    size_t entry_index;
};

/**
 * Output format for reports
 */
enum class VJProfileFormat : int {
    VJ_PROFILE_FORMAT_TEXT,     // Human-readable text
    VJ_PROFILE_FORMAT_CSV,      // CSV for spreadsheets
    VJ_PROFILE_FORMAT_JSON,     // JSON for tools
    VJ_PROFILE_FORMAT_FLAMEGRAPH // Folded stacks for flamegraph.pl
};

/**
 * Sort order for reports
 */
enum class VJProfileSortOrder : int {
    VJ_PROFILE_SORT_NAME,       // Alphabetical by name
    VJ_PROFILE_SORT_CALLS,      // By call count (descending)
    VJ_PROFILE_SORT_TOTAL_TIME, // By total time (descending)
    VJ_PROFILE_SORT_SELF_TIME,  // By self time (descending)
    VJ_PROFILE_SORT_AVG_TIME,   // By average time (descending)
    VJ_PROFILE_SORT_MAX_TIME    // By max time (descending)
};

/**
 * Main profiler structure
 */
struct VJProfiler {
    VJProfileEntry entries[VJ_PROFILER_MAX_ENTRIES];
    size_t entry_count;
    
    VJProfileScope scope_stack[VJ_PROFILER_MAX_DEPTH];
    size_t scope_depth;
    
    uint64_t start_time_ns;     // When profiling started
    bool enabled;               // Runtime enable/disable
    bool track_memory;          // Track memory allocations
    
    // Memory tracking state
    size_t current_memory;      // Current allocated memory
    size_t peak_memory;         // Peak memory usage
    size_t total_allocations;   // Total allocation count
    size_t total_frees;         // Total free count
};

/**
 * RAII-style scope guard for automatic timing
 */
struct VJProfileGuard {
    VJProfiler* profiler;
    const char* name;
    size_t entry_index;
};

// ============================================================================
// Global Profiler (optional)
// ============================================================================

/**
 * Get the global profiler instance.
 * Creates one if it doesn't exist.
 */
VJProfiler* vj_profiler_global(void);

/**
 * Reset the global profiler.
 */
void vj_profiler_global_reset(void);

/**
 * Print global profiler report to file.
 */
void vj_profiler_global_report(FILE* output, VJProfileFormat format);

// ============================================================================
// Profiler Lifecycle
// ============================================================================

/**
 * Create a new profiler instance.
 * @return New profiler or NULL on failure
 */
VJProfiler* vj_profiler_create(void);

/**
 * Destroy a profiler instance.
 * @param profiler Profiler to destroy
 */
void vj_profiler_destroy(VJProfiler* profiler);

/**
 * Reset profiler state (clear all entries).
 * @param profiler Profiler to reset
 */
void vj_profiler_reset(VJProfiler* profiler);

/**
 * Enable or disable profiling at runtime.
 * @param profiler Profiler instance
 * @param enabled Whether to enable profiling
 */
void vj_profiler_set_enabled(VJProfiler* profiler, bool enabled);

/**
 * Enable or disable memory tracking.
 * @param profiler Profiler instance
 * @param enabled Whether to track memory
 */
void vj_profiler_set_memory_tracking(VJProfiler* profiler, bool enabled);

// ============================================================================
// Timing Functions
// ============================================================================

/**
 * Start timing a named region.
 * @param profiler Profiler instance
 * @param name Name of the region (should be unique)
 */
void vj_profiler_start(VJProfiler* profiler, const char* name);

/**
 * Stop timing a named region.
 * @param profiler Profiler instance
 * @param name Name of the region (must match start)
 */
void vj_profiler_stop(VJProfiler* profiler, const char* name);

/**
 * Start timing a scope (hierarchical, supports nesting).
 * @param profiler Profiler instance
 * @param name Name of the scope
 * @return Entry index for the scope
 */
size_t vj_profiler_scope_enter(VJProfiler* profiler, const char* name);

/**
 * Exit a scope.
 * @param profiler Profiler instance
 */
void vj_profiler_scope_exit(VJProfiler* profiler);

/**
 * Get current timestamp in nanoseconds.
 * @return Current time in nanoseconds
 */
uint64_t vj_profiler_timestamp_ns(void);

// ============================================================================
// Memory Tracking
// ============================================================================

/**
 * Record a memory allocation.
 * @param profiler Profiler instance
 * @param size Size of allocation in bytes
 */
void vj_profiler_alloc(VJProfiler* profiler, size_t size);

/**
 * Record a memory deallocation.
 * @param profiler Profiler instance
 * @param size Size of freed memory in bytes
 */
void vj_profiler_free(VJProfiler* profiler, size_t size);

// ============================================================================
// Reporting
// ============================================================================

/**
 * Generate a profiling report.
 * @param profiler Profiler instance
 * @param output File to write to
 * @param format Output format
 */
void vj_profiler_report(VJProfiler* profiler, FILE* output, VJProfileFormat format);

/**
 * Generate a sorted profiling report.
 * @param profiler Profiler instance
 * @param output File to write to
 * @param format Output format
 * @param sort_order How to sort entries
 */
void vj_profiler_report_sorted(VJProfiler* profiler, FILE* output, 
                                VJProfileFormat format, VJProfileSortOrder sort_order);

/**
 * Write report to file by path.
 * @param profiler Profiler instance
 * @param path File path
 * @param format Output format
 * @return true on success
 */
bool vj_profiler_report_to_file(VJProfiler* profiler, const char* path, 
                                 VJProfileFormat format);

/**
 * Get entry by name.
 * @param profiler Profiler instance
 * @param name Entry name
 * @return Entry or NULL if not found
 */
const VJProfileEntry* vj_profiler_get_entry(VJProfiler* profiler, const char* name);

/**
 * Get entry by index.
 * @param profiler Profiler instance
 * @param index Entry index
 * @return Entry or NULL if out of bounds
 */
const VJProfileEntry* vj_profiler_get_entry_at(VJProfiler* profiler, size_t index);

/**
 * Get number of entries.
 * @param profiler Profiler instance
 * @return Entry count
 */
size_t vj_profiler_entry_count(VJProfiler* profiler);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * Format time in human-readable form.
 * @param ns Time in nanoseconds
 * @param buffer Output buffer
 * @param size Buffer size
 * @return buffer
 */
const char* vj_profiler_format_time(uint64_t ns, char* buffer, size_t size);

/**
 * Format memory size in human-readable form.
 * @param bytes Size in bytes
 * @param buffer Output buffer
 * @param size Buffer size
 * @return buffer
 */
const char* vj_profiler_format_memory(size_t bytes, char* buffer, size_t size);

// ============================================================================
// Profiling Macros
// ============================================================================

#if VJ_PROFILER_ENABLED

// Profile a named region (manual start/stop)
#define VJ_PROFILE_START(name) \
    vj_profiler_start(vj_profiler_global(), name)

#define VJ_PROFILE_STOP(name) \
    vj_profiler_stop(vj_profiler_global(), name)

// Helper to concatenate tokens
#define VJ_PROFILE_CONCAT_(a, b) a##b
#define VJ_PROFILE_CONCAT(a, b) VJ_PROFILE_CONCAT_(a, b)

// Profile entire function (place at start of function)
#define VJ_PROFILE_FUNCTION() \
    VJ_PROFILE_START(__func__); \
    void VJ_PROFILE_CONCAT(_vj_profile_cleanup_, __LINE__)(void* _unused) { \
        (void)_unused; \
        VJ_PROFILE_STOP(__func__); \
    } \
    int VJ_PROFILE_CONCAT(_vj_profile_guard_, __LINE__) \
        __attribute__((cleanup(VJ_PROFILE_CONCAT(_vj_profile_cleanup_, __LINE__)))) = 0; \
    (void)VJ_PROFILE_CONCAT(_vj_profile_guard_, __LINE__)

// Profile a named scope
#define VJ_PROFILE_SCOPE(name) \
    VJ_PROFILE_START(name); \
    void VJ_PROFILE_CONCAT(_vj_scope_cleanup_, __LINE__)(void* _unused) { \
        (void)_unused; \
        VJ_PROFILE_STOP(name); \
    } \
    int VJ_PROFILE_CONCAT(_vj_scope_guard_, __LINE__) \
        __attribute__((cleanup(VJ_PROFILE_CONCAT(_vj_scope_cleanup_, __LINE__)))) = 0; \
    (void)VJ_PROFILE_CONCAT(_vj_scope_guard_, __LINE__)

// Track memory allocation
#define VJ_PROFILER_ALLOC(size) \
    vj_profiler_alloc(vj_profiler_global(), size)

#define VJ_PROFILER_FREE(size) \
    vj_profiler_free(vj_profiler_global(), size)

// Print report at end of main
#define VJ_PROFILE_REPORT() \
    vj_profiler_global_report(stdout, VJProfileFormat::VJ_PROFILE_FORMAT_TEXT)

#define VJ_PROFILE_REPORT_JSON() \
    vj_profiler_global_report(stdout, VJProfileFormat::VJ_PROFILE_FORMAT_JSON)

// Reset global profiler
#define VJ_PROFILE_RESET() \
    vj_profiler_global_reset()

#else // VJ_PROFILER_ENABLED

// No-op implementations when profiling is disabled
#define VJ_PROFILE_START(name) ((void)0)
#define VJ_PROFILE_STOP(name) ((void)0)
#define VJ_PROFILE_FUNCTION() ((void)0)
#define VJ_PROFILE_SCOPE(name) ((void)0)
#define VJ_PROFILER_ALLOC(size) ((void)0)
#define VJ_PROFILER_FREE(size) ((void)0)
#define VJ_PROFILE_REPORT() ((void)0)
#define VJ_PROFILE_REPORT_JSON() ((void)0)
#define VJ_PROFILE_RESET() ((void)0)

#endif // VJ_PROFILER_ENABLED

// ============================================================================
// Integration with External Tools
// ============================================================================

/**
 * Check if running under a profiler (perf, instruments, etc.)
 * @return true if external profiler detected
 */
bool vj_profiler_external_detected(void);

/**
 * Get name of detected external profiler.
 * @return Profiler name or NULL
 */
const char* vj_profiler_external_name(void);

/**
 * Emit a marker for external profilers (e.g., perf).
 * @param name Marker name
 */
void vj_profiler_marker(const char* name);

#endif // VJ_PROFILER_H
