/**
 * @file leak_detect.h
 * @brief Memory leak detection for VJ runtime
 * 
 * Provides comprehensive memory leak detection including:
 * - Allocation tracking with source location
 * - Stack trace capture (where available)
 * - Leak reporting at program exit
 * - Double-free detection
 * - Use-after-free detection (with sentinel patterns)
 * - Memory boundary checking
 */

#ifndef VJ_LEAK_DETECT_HPP
#define VJ_LEAK_DETECT_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Configuration
// ============================================================================

/** Maximum number of allocations to track */
#ifndef VJ_LEAK_MAX_ALLOCS
#define VJ_LEAK_MAX_ALLOCS 65536
#endif

/** Maximum source file path length */
#ifndef VJ_LEAK_MAX_PATH
#define VJ_LEAK_MAX_PATH 256
#endif

/** Maximum stack trace depth */
#ifndef VJ_LEAK_MAX_STACK_DEPTH
#define VJ_LEAK_MAX_STACK_DEPTH 16
#endif

/** Sentinel pattern for freed memory (helps detect use-after-free) */
#define VJ_LEAK_FREED_PATTERN 0xDEADBEEF

/** Sentinel pattern for allocation boundaries */
#define VJ_LEAK_BOUNDARY_PATTERN 0xFEEDFACE

/** Boundary check size (bytes before and after allocation) */
#define VJ_LEAK_BOUNDARY_SIZE 8

// ============================================================================
// Types
// ============================================================================

/**
 * @brief Allocation record with source location
 */
struct VjAllocRecord {
    void* ptr;                          /**< Allocated pointer */
    size_t size;                        /**< Allocation size */
    const char* file;                   /**< Source file */
    int line;                           /**< Source line */
    const char* func;                   /**< Function name */
    uint64_t timestamp;                 /**< Allocation timestamp */
    uint64_t alloc_id;                  /**< Unique allocation ID */
    void* stack[VJ_LEAK_MAX_STACK_DEPTH]; /**< Stack trace (if available) */
    int stack_depth;                    /**< Stack trace depth */
    bool freed;                         /**< Whether allocation was freed */
    uint64_t free_timestamp;            /**< When freed (if freed) */
};

/**
 * @brief Leak detector statistics
 */
struct VjLeakStats {
    size_t total_allocations;           /**< Total allocations made */
    size_t total_frees;                 /**< Total frees made */
    size_t current_allocations;         /**< Currently active allocations */
    size_t current_bytes;               /**< Currently allocated bytes */
    size_t peak_allocations;            /**< Peak allocation count */
    size_t peak_bytes;                  /**< Peak allocated bytes */
    size_t total_bytes_allocated;       /**< Total bytes ever allocated */
    size_t total_bytes_freed;           /**< Total bytes ever freed */
    size_t double_frees_detected;       /**< Double free attempts detected */
    size_t boundary_violations;         /**< Boundary overwrite detections */
    size_t null_frees;                  /**< Frees of NULL pointer */
    size_t untracked_frees;             /**< Frees of untracked pointers */
};

/**
 * @brief Leak detection options
 */
struct VjLeakOptions {
    bool track_stack_traces;            /**< Capture stack traces */
    bool fill_freed_memory;             /**< Fill freed memory with pattern */
    bool check_boundaries;              /**< Add boundary sentinels */
    bool abort_on_double_free;          /**< Abort on double free */
    bool abort_on_boundary_violation;   /**< Abort on boundary violation */
    bool report_on_exit;                /**< Report leaks at exit */
    size_t max_tracked_allocs;          /**< Maximum allocations to track */
};

/**
 * @brief Leak detector state
 */
struct VjLeakDetector;

// ============================================================================
// Default Options
// ============================================================================

/**
 * @brief Get default leak detection options
 */
static inline VjLeakOptions vj_leak_default_options(void) {
    return VjLeakOptions{
        false, true, true, false, false, true, VJ_LEAK_MAX_ALLOCS,
    };
}

// ============================================================================
// Lifecycle
// ============================================================================

/**
 * @brief Create a new leak detector
 * @param options Configuration options (NULL for defaults)
 * @return New detector or NULL on error
 */
VjLeakDetector* vj_leak_create(const VjLeakOptions* options);

/**
 * @brief Destroy a leak detector
 * @param detector Detector to destroy
 */
void vj_leak_destroy(VjLeakDetector* detector);

/**
 * @brief Get or create the global leak detector
 * @return Global detector instance
 */
VjLeakDetector* vj_leak_global(void);

/**
 * @brief Shutdown global detector and report leaks
 */
void vj_leak_shutdown(void);

// ============================================================================
// Allocation Tracking
// ============================================================================

/**
 * @brief Track a malloc allocation
 * @param detector Leak detector
 * @param ptr Allocated pointer
 * @param size Allocation size
 * @param file Source file
 * @param line Source line
 * @param func Function name
 */
void vj_leak_track_alloc(VjLeakDetector* detector,
                          void* ptr,
                          size_t size,
                          const char* file,
                          int line,
                          const char* func);

/**
 * @brief Track a free operation
 * @param detector Leak detector
 * @param ptr Pointer being freed
 * @param file Source file
 * @param line Source line
 * @param func Function name
 * @return true if valid free, false if error detected
 */
bool vj_leak_track_free(VjLeakDetector* detector,
                         void* ptr,
                         const char* file,
                         int line,
                         const char* func);

/**
 * @brief Track a realloc operation
 * @param detector Leak detector
 * @param old_ptr Original pointer
 * @param new_ptr New pointer
 * @param new_size New size
 * @param file Source file
 * @param line Source line
 * @param func Function name
 */
void vj_leak_track_realloc(VjLeakDetector* detector,
                            void* old_ptr,
                            void* new_ptr,
                            size_t new_size,
                            const char* file,
                            int line,
                            const char* func);

// ============================================================================
// Wrapped Allocation Functions
// ============================================================================

/**
 * @brief Allocate memory with leak tracking
 * @param detector Leak detector
 * @param size Size to allocate
 * @param file Source file
 * @param line Source line
 * @param func Function name
 * @return Allocated pointer or NULL
 */
void* vj_leak_malloc(VjLeakDetector* detector,
                      size_t size,
                      const char* file,
                      int line,
                      const char* func);

/**
 * @brief Allocate zeroed memory with leak tracking
 */
void* vj_leak_calloc(VjLeakDetector* detector,
                      size_t count,
                      size_t size,
                      const char* file,
                      int line,
                      const char* func);

/**
 * @brief Reallocate memory with leak tracking
 */
void* vj_leak_realloc(VjLeakDetector* detector,
                       void* ptr,
                       size_t size,
                       const char* file,
                       int line,
                       const char* func);

/**
 * @brief Free memory with leak tracking
 */
void vj_leak_free(VjLeakDetector* detector,
                   void* ptr,
                   const char* file,
                   int line,
                   const char* func);

// ============================================================================
// Query Functions
// ============================================================================

/**
 * @brief Get current leak detection statistics
 * @param detector Leak detector
 * @param stats Output statistics
 */
void vj_leak_get_stats(VjLeakDetector* detector, VjLeakStats* stats);

/**
 * @brief Get number of current leaks
 * @param detector Leak detector
 * @return Number of unfreed allocations
 */
size_t vj_leak_count(VjLeakDetector* detector);

/**
 * @brief Get total leaked bytes
 * @param detector Leak detector
 * @return Total bytes in unfreed allocations
 */
size_t vj_leak_bytes(VjLeakDetector* detector);

/**
 * @brief Check if a pointer is currently tracked
 * @param detector Leak detector
 * @param ptr Pointer to check
 * @return true if pointer is tracked and not freed
 */
bool vj_leak_is_tracked(VjLeakDetector* detector, void* ptr);

/**
 * @brief Get allocation record for a pointer
 * @param detector Leak detector
 * @param ptr Pointer to look up
 * @return Allocation record or NULL if not found
 */
const VjAllocRecord* vj_leak_get_record(VjLeakDetector* detector, void* ptr);

// ============================================================================
// Reporting
// ============================================================================

/**
 * @brief Report type
 */
enum class VjLeakReportType : int {
    VJ_LEAK_REPORT_SUMMARY,       /**< Summary only */
    VJ_LEAK_REPORT_BRIEF,         /**< Brief with top leaks */
    VJ_LEAK_REPORT_DETAILED,      /**< Full details */
    VJ_LEAK_REPORT_ALL            /**< Everything including freed */
};

/**
 * @brief Report format
 */
enum class VjLeakReportFormat : int {
    VJ_LEAK_FORMAT_TEXT,          /**< Human-readable text */
    VJ_LEAK_FORMAT_JSON,          /**< JSON format */
    VJ_LEAK_FORMAT_CSV            /**< CSV format */
};

/**
 * @brief Report current leaks to stderr
 * @param detector Leak detector
 * @param type Report type
 */
void vj_leak_report(VjLeakDetector* detector, VjLeakReportType type);

/**
 * @brief Report leaks to file
 * @param detector Leak detector
 * @param type Report type
 * @param format Report format
 * @param filename Output filename
 * @return true on success
 */
bool vj_leak_report_to_file(VjLeakDetector* detector,
                             VjLeakReportType type,
                             VjLeakReportFormat format,
                             const char* filename);

/**
 * @brief Get report as string (caller must free)
 * @param detector Leak detector
 * @param type Report type
 * @param format Report format
 * @return Allocated string or NULL
 */
char* vj_leak_report_to_string(VjLeakDetector* detector,
                                VjLeakReportType type,
                                VjLeakReportFormat format);

// ============================================================================
// Iteration
// ============================================================================

/**
 * @brief Leak callback function
 */
using VjLeakCallback = bool(const VjAllocRecord* record, void* user_data);

/**
 * @brief Iterate over all current leaks
 * @param detector Leak detector
 * @param callback Callback for each leak
 * @param user_data User data for callback
 * @return Number of leaks iterated
 */
size_t vj_leak_foreach(VjLeakDetector* detector,
                        VjLeakCallback* callback,
                        void* user_data);

// ============================================================================
// Boundary Checking
// ============================================================================

/**
 * @brief Check all allocations for boundary violations
 * @param detector Leak detector
 * @return Number of violations found
 */
size_t vj_leak_check_boundaries(VjLeakDetector* detector);

/**
 * @brief Check a specific allocation for boundary violation
 * @param detector Leak detector
 * @param ptr Pointer to check
 * @return true if boundaries are intact
 */
bool vj_leak_check_ptr_boundaries(VjLeakDetector* detector, void* ptr);

// ============================================================================
// Convenience Macros
// ============================================================================

/** Use global detector */
#define VJ_LEAK_GLOBAL vj_leak_global()

/** Track allocation with source location */
#define VJ_TRACK_ALLOC(ptr, size) \
    vj_leak_track_alloc(VJ_LEAK_GLOBAL, (ptr), (size), __FILE__, __LINE__, __func__)

/** Track free with source location */
#define VJ_TRACK_FREE(ptr) \
    vj_leak_track_free(VJ_LEAK_GLOBAL, (ptr), __FILE__, __LINE__, __func__)

/** Allocate with tracking */
#define VJ_MALLOC(size) \
    vj_leak_malloc(VJ_LEAK_GLOBAL, (size), __FILE__, __LINE__, __func__)

/** Allocate zeroed with tracking */
#define VJ_CALLOC(count, size) \
    vj_leak_calloc(VJ_LEAK_GLOBAL, (count), (size), __FILE__, __LINE__, __func__)

/** Reallocate with tracking */
#define VJ_REALLOC(ptr, size) \
    vj_leak_realloc(VJ_LEAK_GLOBAL, (ptr), (size), __FILE__, __LINE__, __func__)

/** Free with tracking */
#define VJ_FREE(ptr) \
    vj_leak_free(VJ_LEAK_GLOBAL, (ptr), __FILE__, __LINE__, __func__)

// ============================================================================
// Debug Support
// ============================================================================

/**
 * @brief Enable/disable leak detection
 * @param detector Leak detector
 * @param enabled Whether to enable
 */
void vj_leak_set_enabled(VjLeakDetector* detector, bool enabled);

/**
 * @brief Check if leak detection is enabled
 * @param detector Leak detector
 * @return true if enabled
 */
bool vj_leak_is_enabled(VjLeakDetector* detector);

/**
 * @brief Reset all tracking data
 * @param detector Leak detector
 */
void vj_leak_reset(VjLeakDetector* detector);

/**
 * @brief Mark a point to check for leaks since
 * @param detector Leak detector
 * @return Marker ID for later comparison
 */
uint64_t vj_leak_mark(VjLeakDetector* detector);

/**
 * @brief Check for leaks since a marker
 * @param detector Leak detector
 * @param marker Marker from vj_leak_mark
 * @return Number of leaks since marker
 */
size_t vj_leak_check_since(VjLeakDetector* detector, uint64_t marker);

#endif /* VJ_LEAK_DETECT_H */
