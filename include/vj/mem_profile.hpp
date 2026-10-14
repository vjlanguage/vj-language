/**
 * @file mem_profile.h
 * @brief Memory Usage Profiling for VJ Runtime
 * 
 * Provides detailed memory usage tracking, allocation statistics,
 * hotspot identification, and memory visualization.
 */

#ifndef VJ_MEM_PROFILE_HPP
#define VJ_MEM_PROFILE_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

// ============================================================================
// Configuration
// ============================================================================

/** Maximum tracked allocation sites */
#ifdef __cplusplus
inline constexpr size_t VJ_PROFILE_MAX_SITES = 1024;

/** Maximum stack depth for allocation tracking */
inline constexpr size_t VJ_PROFILE_MAX_STACK = 32;

/** Maximum size class buckets */
inline constexpr size_t VJ_PROFILE_SIZE_BUCKETS = 16;

/** Histogram bucket thresholds (bytes) */
inline constexpr size_t VJ_PROFILE_BUCKET_0 = 16;
inline constexpr size_t VJ_PROFILE_BUCKET_1 = 32;
inline constexpr size_t VJ_PROFILE_BUCKET_2 = 64;
inline constexpr size_t VJ_PROFILE_BUCKET_3 = 128;
inline constexpr size_t VJ_PROFILE_BUCKET_4 = 256;
inline constexpr size_t VJ_PROFILE_BUCKET_5 = 512;
inline constexpr size_t VJ_PROFILE_BUCKET_6 = 1024;
inline constexpr size_t VJ_PROFILE_BUCKET_7 = 2048;
inline constexpr size_t VJ_PROFILE_BUCKET_8 = 4096;
inline constexpr size_t VJ_PROFILE_BUCKET_9 = 8192;
inline constexpr size_t VJ_PROFILE_BUCKET_10 = 16384;
inline constexpr size_t VJ_PROFILE_BUCKET_11 = 32768;
inline constexpr size_t VJ_PROFILE_BUCKET_12 = 65536;
inline constexpr size_t VJ_PROFILE_BUCKET_13 = 131072;
inline constexpr size_t VJ_PROFILE_BUCKET_14 = 262144;
#else
#define VJ_PROFILE_MAX_SITES 1024

/** Maximum stack depth for allocation tracking */
#define VJ_PROFILE_MAX_STACK 32

/** Maximum size class buckets */
#define VJ_PROFILE_SIZE_BUCKETS 16

/** Histogram bucket thresholds (bytes) */
#define VJ_PROFILE_BUCKET_0     16
#define VJ_PROFILE_BUCKET_1     32
#define VJ_PROFILE_BUCKET_2     64
#define VJ_PROFILE_BUCKET_3     128
#define VJ_PROFILE_BUCKET_4     256
#define VJ_PROFILE_BUCKET_5     512
#define VJ_PROFILE_BUCKET_6     1024
#define VJ_PROFILE_BUCKET_7     2048
#define VJ_PROFILE_BUCKET_8     4096
#define VJ_PROFILE_BUCKET_9     8192
#define VJ_PROFILE_BUCKET_10    16384
#define VJ_PROFILE_BUCKET_11    32768
#define VJ_PROFILE_BUCKET_12    65536
#define VJ_PROFILE_BUCKET_13    131072
#define VJ_PROFILE_BUCKET_14    262144
#endif

// ============================================================================
// Allocation Site
// ============================================================================

/** Unique identifier for an allocation site (file + line) */
struct VjAllocSite {
    const char* file;       /**< Source file name */
    int line;               /**< Line number */
    const char* function;   /**< Function name */
};

/** Statistics for a single allocation site */
struct VjAllocSiteStats {
    VjAllocSite site;           /**< Location of allocation */
    size_t total_allocs;        /**< Total allocations from this site */
    size_t total_frees;         /**< Total frees of allocations from this site */
    size_t total_bytes;         /**< Total bytes allocated from this site */
    size_t freed_bytes;         /**< Total bytes freed from this site */
    size_t current_allocs;      /**< Current live allocations */
    size_t current_bytes;       /**< Current live bytes */
    size_t peak_allocs;         /**< Peak concurrent allocations */
    size_t peak_bytes;          /**< Peak memory usage */
    size_t min_size;            /**< Minimum allocation size */
    size_t max_size;            /**< Maximum allocation size */
    double avg_size;            /**< Average allocation size */
    double avg_lifetime_ms;     /**< Average allocation lifetime */
};

// ============================================================================
// Size Class Distribution
// ============================================================================

/** Size distribution histogram */
struct VjSizeHistogram {
    size_t buckets[VJ_PROFILE_SIZE_BUCKETS];      /**< Allocation count per bucket */
    size_t bytes[VJ_PROFILE_SIZE_BUCKETS];        /**< Total bytes per bucket */
    size_t bucket_thresholds[VJ_PROFILE_SIZE_BUCKETS]; /**< Upper bounds per bucket */
};

// ============================================================================
// Memory Timeline
// ============================================================================

/** Memory event type */
#ifdef __cplusplus
enum class VjMemEventType : int {
    Alloc = 0,
    Free,
    Realloc,
    GcStart,
    GcEnd,
    Peak,
};
inline constexpr VjMemEventType VJ_MEM_EVENT_ALLOC = VjMemEventType::Alloc;
inline constexpr VjMemEventType VJ_MEM_EVENT_FREE = VjMemEventType::Free;
inline constexpr VjMemEventType VJ_MEM_EVENT_REALLOC = VjMemEventType::Realloc;
inline constexpr VjMemEventType VJ_MEM_EVENT_GC_START = VjMemEventType::GcStart;
inline constexpr VjMemEventType VJ_MEM_EVENT_GC_END = VjMemEventType::GcEnd;
inline constexpr VjMemEventType VJ_MEM_EVENT_PEAK = VjMemEventType::Peak;
#else
typedef enum {
    VJ_MEM_EVENT_ALLOC,     /**< Allocation */
    VJ_MEM_EVENT_FREE,      /**< Free */
    VJ_MEM_EVENT_REALLOC,   /**< Reallocation */
    VJ_MEM_EVENT_GC_START,  /**< GC cycle start */
    VJ_MEM_EVENT_GC_END,    /**< GC cycle end */
    VJ_MEM_EVENT_PEAK,      /**< Peak memory reached */
} VjMemEventType;
#endif

/** Memory event for timeline tracking */
struct VjMemEvent {
    VjMemEventType type;    /**< Event type */
    uint64_t timestamp_ns;  /**< Nanosecond timestamp */
    void* address;          /**< Memory address */
    size_t size;            /**< Size involved */
    size_t total_used;      /**< Total memory used after event */
    size_t total_allocs;    /**< Total allocations after event */
    VjAllocSite site;       /**< Allocation site (for alloc events) */
};

/** Timeline buffer for memory events */
struct VjMemTimeline {
    VjMemEvent* events;     /**< Event array */
    size_t capacity;        /**< Capacity */
    size_t count;           /**< Current count */
    size_t write_pos;       /**< Write position (circular) */
    bool wrapped;           /**< Has wrapped around */
};

// ============================================================================
// Allocation Tracker
// ============================================================================

/** Tracked allocation entry */
struct VjTrackedAlloc {
    void* ptr;                  /**< Allocated pointer */
    size_t size;                /**< Allocation size */
    uint64_t alloc_time_ns;     /**< Allocation timestamp */
    VjAllocSite site;           /**< Allocation site */
    struct VjTrackedAlloc* next; /**< Hash chain */
};

/** Allocation tracker hash table */
struct VjAllocTracker {
    VjTrackedAlloc** buckets;   /**< Hash buckets */
    size_t bucket_count;        /**< Number of buckets */
    size_t alloc_count;         /**< Current tracked allocations */
};

// ============================================================================
// Memory Profiler
// ============================================================================

/** Profiler configuration */
struct VjProfileConfig {
    bool track_sites;           /**< Track allocation sites */
    bool track_timeline;        /**< Record memory timeline */
    bool track_sizes;           /**< Track size distribution */
    bool track_leaks;           /**< Enable leak detection */
    size_t timeline_capacity;   /**< Timeline buffer size */
    size_t tracker_buckets;     /**< Allocation tracker buckets */
};

/** Global profiler statistics */
struct VjProfileStats {
    // Allocation counts
    size_t total_allocs;        /**< Total allocations */
    size_t total_frees;         /**< Total frees */
    size_t current_allocs;      /**< Current live allocations */
    
    // Memory bytes
    size_t total_bytes;         /**< Total bytes allocated */
    size_t freed_bytes;         /**< Total bytes freed */
    size_t current_bytes;       /**< Current memory usage */
    size_t peak_bytes;          /**< Peak memory usage */
    
    // GC statistics
    size_t gc_cycles;           /**< GC cycle count */
    size_t gc_freed_bytes;      /**< Bytes freed by GC */
    double gc_avg_pause_ms;     /**< Average GC pause time */
    
    // Fragmentation
    double fragmentation;       /**< Estimated fragmentation ratio */
    
    // Timing
    uint64_t start_time_ns;     /**< Profiling start time */
    uint64_t last_event_ns;     /**< Last event timestamp */
};

/** Memory profiler instance */
struct VjMemProfiler {
    VjProfileConfig config;     /**< Configuration */
    VjProfileStats stats;       /**< Global statistics */
    
    // Per-site tracking
    VjAllocSiteStats* sites;    /**< Allocation site stats */
    size_t site_count;          /**< Number of tracked sites */
    size_t site_capacity;       /**< Site array capacity */
    
    // Size histogram
    VjSizeHistogram histogram;  /**< Size distribution */
    
    // Timeline
    VjMemTimeline timeline;     /**< Event timeline */
    
    // Live allocation tracker
    VjAllocTracker tracker;     /**< Live allocation tracker */
    
    // State
    bool enabled;               /**< Profiling enabled */
    bool paused;                /**< Profiling paused */
};

// ============================================================================
// Profiler Lifecycle
// ============================================================================

/**
 * Create a memory profiler with default configuration.
 * @return New profiler or NULL on failure
 */
VjMemProfiler* vj_mem_profiler_create(void);

/**
 * Create a memory profiler with custom configuration.
 * @param config Configuration settings
 * @return New profiler or NULL on failure
 */
VjMemProfiler* vj_mem_profiler_create_with_config(const VjProfileConfig* config);

/**
 * Destroy a memory profiler.
 * @param profiler Profiler to destroy
 */
void vj_mem_profiler_destroy(VjMemProfiler* profiler);

/**
 * Enable profiling.
 * @param profiler Profiler instance
 */
void vj_mem_profiler_enable(VjMemProfiler* profiler);

/**
 * Disable profiling.
 * @param profiler Profiler instance
 */
void vj_mem_profiler_disable(VjMemProfiler* profiler);

/**
 * Pause profiling temporarily.
 * @param profiler Profiler instance
 */
void vj_mem_profiler_pause(VjMemProfiler* profiler);

/**
 * Resume paused profiling.
 * @param profiler Profiler instance
 */
void vj_mem_profiler_resume(VjMemProfiler* profiler);

/**
 * Reset all profiler statistics.
 * @param profiler Profiler instance
 */
void vj_mem_profiler_reset(VjMemProfiler* profiler);

// ============================================================================
// Event Recording
// ============================================================================

/**
 * Record an allocation event.
 * @param profiler Profiler instance
 * @param ptr Allocated pointer
 * @param size Allocation size
 * @param file Source file (or NULL)
 * @param line Source line (or 0)
 * @param function Function name (or NULL)
 */
void vj_mem_profiler_alloc(VjMemProfiler* profiler, void* ptr, size_t size,
                       const char* file, int line, const char* function);

/**
 * Record a free event.
 * @param profiler Profiler instance
 * @param ptr Freed pointer
 */
void vj_mem_profiler_free(VjMemProfiler* profiler, void* ptr);

/**
 * Record a reallocation event.
 * @param profiler Profiler instance
 * @param old_ptr Old pointer
 * @param new_ptr New pointer
 * @param new_size New size
 * @param file Source file
 * @param line Source line
 * @param function Function name
 */
void vj_mem_profiler_realloc(VjMemProfiler* profiler, void* old_ptr, void* new_ptr,
                         size_t new_size, const char* file, int line,
                         const char* function);

/**
 * Record GC cycle start.
 * @param profiler Profiler instance
 */
void vj_mem_profiler_gc_start(VjMemProfiler* profiler);

/**
 * Record GC cycle end.
 * @param profiler Profiler instance
 * @param freed_bytes Bytes freed by GC
 */
void vj_mem_profiler_gc_end(VjMemProfiler* profiler, size_t freed_bytes);

// ============================================================================
// Statistics Access
// ============================================================================

/**
 * Get global profiler statistics.
 * @param profiler Profiler instance
 * @return Pointer to statistics (valid until next modification)
 */
const VjProfileStats* vj_mem_profiler_stats(const VjMemProfiler* profiler);

/**
 * Get allocation site statistics.
 * @param profiler Profiler instance
 * @param count Output: number of sites
 * @return Array of site statistics (valid until next modification)
 */
const VjAllocSiteStats* vj_mem_profiler_sites(const VjMemProfiler* profiler,
                                          size_t* count);

/**
 * Get top N allocation sites by bytes.
 * @param profiler Profiler instance
 * @param n Number of sites to return
 * @param out Output array (must hold n elements)
 * @return Actual number of sites returned
 */
size_t vj_mem_profiler_top_sites_by_bytes(const VjMemProfiler* profiler, size_t n,
                                      VjAllocSiteStats* out);

/**
 * Get top N allocation sites by count.
 * @param profiler Profiler instance
 * @param n Number of sites to return
 * @param out Output array
 * @return Actual number of sites returned
 */
size_t vj_mem_profiler_top_sites_by_count(const VjMemProfiler* profiler, size_t n,
                                      VjAllocSiteStats* out);

/**
 * Get size histogram.
 * @param profiler Profiler instance
 * @return Pointer to histogram (valid until next modification)
 */
const VjSizeHistogram* vj_mem_profiler_histogram(const VjMemProfiler* profiler);

/**
 * Get memory timeline.
 * @param profiler Profiler instance
 * @return Pointer to timeline (valid until next modification)
 */
const VjMemTimeline* vj_mem_profiler_timeline(const VjMemProfiler* profiler);

// ============================================================================
// Analysis
// ============================================================================

/**
 * Estimate memory fragmentation.
 * @param profiler Profiler instance
 * @return Fragmentation ratio (0.0 = no fragmentation, 1.0 = fully fragmented)
 */
double vj_mem_profiler_fragmentation(const VjMemProfiler* profiler);

/**
 * Find potential memory leaks.
 * @param profiler Profiler instance
 * @param threshold_ms Age threshold in milliseconds
 * @param out Output array
 * @param max_count Maximum results
 * @return Number of potential leaks found
 */
size_t vj_mem_profiler_find_leaks(const VjMemProfiler* profiler,
                              double threshold_ms,
                              VjTrackedAlloc* out, size_t max_count);

/**
 * Get memory used by type category.
 * Categories are identified by allocation site function names containing
 * specific type keywords.
 * @param profiler Profiler instance
 * @param type_keyword Type keyword to search for
 * @return Total bytes used by matching allocations
 */
size_t vj_mem_profiler_bytes_by_type(const VjMemProfiler* profiler,
                                 const char* type_keyword);

// ============================================================================
// Reporting
// ============================================================================

/** Report format */
enum VjReportFormat {
    VJ_REPORT_TEXT,     /**< Plain text */
    VJ_REPORT_JSON,     /**< JSON format */
    VJ_REPORT_CSV,      /**< CSV format */
};

/**
 * Generate a summary report.
 * @param profiler Profiler instance
 * @param format Output format
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @return Characters written (excluding null terminator)
 */
size_t vj_mem_profiler_report(const VjMemProfiler* profiler,
                          VjReportFormat format,
                          char* buffer, size_t buffer_size);

/**
 * Print profiler summary to stdout.
 * @param profiler Profiler instance
 */
void vj_mem_profiler_print_summary(const VjMemProfiler* profiler);

/**
 * Print size histogram to stdout.
 * @param profiler Profiler instance
 */
void vj_mem_profiler_print_histogram(const VjMemProfiler* profiler);

/**
 * Print top allocation sites to stdout.
 * @param profiler Profiler instance
 * @param n Number of sites to print
 */
void vj_mem_profiler_print_top_sites(const VjMemProfiler* profiler, size_t n);

// ============================================================================
// Convenience Macros
// ============================================================================

/** Default profiler instance */
extern VjMemProfiler* vj_default_profiler;

/** Initialize default profiler */
#define VJ_PROFILE_INIT() \
    do { if (!vj_default_profiler) vj_default_profiler = vj_mem_profiler_create(); } while(0)

/** Record allocation with source location */
#define VJ_MEM_PROFILE_ALLOC(ptr, size) \
    vj_mem_profiler_alloc(vj_default_profiler, (ptr), (size), __FILE__, __LINE__, __func__)

/** Record free */
#define VJ_MEM_PROFILE_FREE(ptr) \
    vj_mem_profiler_free(vj_default_profiler, (ptr))

/** Record realloc with source location */
#define VJ_PROFILE_REALLOC(old_ptr, new_ptr, new_size) \
    vj_mem_profiler_realloc(vj_default_profiler, (old_ptr), (new_ptr), (new_size), \
                        __FILE__, __LINE__, __func__)

#endif /* VJ_MEM_PROFILE_H */
