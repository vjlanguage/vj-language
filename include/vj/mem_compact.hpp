/**
 * @file mem_compact.h
 * @brief Memory Compaction for VJ Language Runtime
 * 
 * Provides memory compaction and defragmentation capabilities:
 * - Heap compaction to reduce fragmentation
 * - Object relocation with pointer updating
 * - Incremental and full compaction modes
 * - Compaction statistics and monitoring
 */

#ifndef VJ_MEM_COMPACT_HPP
#define VJ_MEM_COMPACT_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjCompactor;
struct VjHeap;

// ============================================================================
// Compaction Configuration
// ============================================================================

/**
 * Compaction mode.
 */
enum class VjCompactMode : int {
    VJ_COMPACT_NONE = 0,          // No compaction
    VJ_COMPACT_INCREMENTAL,       // Compact incrementally over multiple GC cycles
    VJ_COMPACT_FULL,              // Full heap compaction
    VJ_COMPACT_EMERGENCY          // Emergency compaction when OOM imminent
};

/**
 * Compaction strategy.
 */
enum class VjCompactStrategy : int {
    VJ_COMPACT_STRATEGY_SLIDING,  // Sliding compaction (preserves order)
    VJ_COMPACT_STRATEGY_COPYING,  // Two-space copying (faster but uses 2x memory)
    VJ_COMPACT_STRATEGY_LISP2     // Lisp-2 algorithm (three-pass)
};

/**
 * Compaction configuration.
 */
struct VjCompactConfig {
    VjCompactMode mode;            // Compaction mode
    VjCompactStrategy strategy;    // Compaction strategy
    float fragmentation_threshold; // Trigger compaction at this fragmentation %
    size_t min_free_space;         // Minimum free space to maintain
    size_t incremental_batch;      // Objects to move per incremental cycle
    bool enable_parallel;          // Use parallel compaction
    bool update_remembered_set;    // Update remembered set during compaction
};

// Default values
#ifdef __cplusplus
inline constexpr float VJ_COMPACT_DEFAULT_THRESHOLD = 0.25f;  // 25% fragmentation triggers compaction
inline constexpr size_t VJ_COMPACT_DEFAULT_MIN_FREE = static_cast<size_t>(1024) * 1024;  // 1MB minimum free
inline constexpr size_t VJ_COMPACT_DEFAULT_BATCH = 1000;  // 1000 objects per incremental cycle
#else
#define VJ_COMPACT_DEFAULT_THRESHOLD  0.25f  // 25% fragmentation triggers compaction
#define VJ_COMPACT_DEFAULT_MIN_FREE   ((size_t)1024 * 1024)  // 1MB minimum free
#define VJ_COMPACT_DEFAULT_BATCH      1000   // 1000 objects per incremental cycle
#endif

// ============================================================================
// Compaction Statistics
// ============================================================================

/**
 * Compaction statistics.
 */
struct VjCompactStats {
    uint64_t total_compactions;       // Total compaction runs
    uint64_t incremental_compactions; // Incremental compaction runs
    uint64_t full_compactions;        // Full compaction runs
    uint64_t emergency_compactions;   // Emergency compaction runs
    
    uint64_t bytes_moved;             // Total bytes relocated
    uint64_t objects_moved;           // Total objects relocated
    uint64_t pointers_updated;        // Total pointers updated
    
    uint64_t total_time_us;           // Total time spent compacting (microseconds)
    uint64_t max_pause_us;            // Maximum pause time (microseconds)
    uint64_t last_pause_us;           // Last compaction pause time
    
    float fragmentation_before;       // Fragmentation before last compaction
    float fragmentation_after;        // Fragmentation after last compaction
    size_t free_space_before;         // Free space before last compaction
    size_t free_space_after;          // Free space after last compaction
};

// ============================================================================
// Forwarding Pointer
// ============================================================================

/**
 * Forwarding pointer structure.
 * Used to track object relocations during compaction.
 */
struct VjForwardingPtr {
    void* old_address;    // Original object location
    void* new_address;    // New object location after compaction
};

/**
 * Forwarding table for tracking relocated objects.
 */
struct VjForwardingTable {
    VjForwardingPtr* entries;  // Array of forwarding pointers
    size_t count;              // Number of entries
    size_t capacity;           // Allocated capacity
};

// ============================================================================
// Memory Region
// ============================================================================

/**
 * Memory region descriptor for compaction.
 */
struct VjMemRegion {
    void* start;              // Start address
    void* end;                // End address
    void* free_ptr;           // Current allocation pointer
    size_t used;              // Bytes used
    size_t capacity;          // Total capacity
    bool is_compacting;       // Currently being compacted
    struct VjMemRegion* next; // Next region in list
};

// ============================================================================
// Compactor API
// ============================================================================

/**
 * Create a memory compactor.
 * @return Compactor instance or NULL on failure
 */
VjCompactor* vj_compactor_create(void);

/**
 * Create a compactor with custom configuration.
 * @param config Configuration settings
 * @return Compactor instance or NULL on failure
 */
VjCompactor* vj_compactor_create_with_config(const VjCompactConfig* config);

/**
 * Destroy a compactor.
 * @param compactor Compactor to destroy
 */
void vj_compactor_destroy(VjCompactor* compactor);

/**
 * Get default compaction configuration.
 * @return Default configuration
 */
VjCompactConfig vj_compactor_default_config(void);

/**
 * Get current configuration.
 * @param compactor The compactor
 * @return Current configuration
 */
VjCompactConfig vj_compactor_get_config(const VjCompactor* compactor);

/**
 * Set configuration.
 * @param compactor The compactor
 * @param config New configuration
 */
void vj_compactor_set_config(VjCompactor* compactor, const VjCompactConfig* config);

// ============================================================================
// Compaction Operations
// ============================================================================

/**
 * Check if compaction is needed.
 * @param compactor The compactor
 * @param heap The heap to check
 * @return true if compaction should be triggered
 */
bool vj_compactor_should_compact(VjCompactor* compactor, VjHeap* heap);

/**
 * Calculate current fragmentation level.
 * @param compactor The compactor
 * @param heap The heap
 * @return Fragmentation ratio (0.0 = no fragmentation, 1.0 = fully fragmented)
 */
float vj_compactor_fragmentation(VjCompactor* compactor, VjHeap* heap);

/**
 * Perform incremental compaction.
 * Moves a batch of objects and returns.
 * @param compactor The compactor
 * @param heap The heap
 * @return true if more work remains, false if complete
 */
bool vj_compactor_compact_incremental(VjCompactor* compactor, VjHeap* heap);

/**
 * Perform full heap compaction.
 * @param compactor The compactor
 * @param heap The heap
 * @return true on success
 */
bool vj_compactor_compact_full(VjCompactor* compactor, VjHeap* heap);

/**
 * Perform emergency compaction.
 * Aggressive compaction when out of memory.
 * @param compactor The compactor
 * @param heap The heap
 * @param needed_bytes Bytes needed to allocate
 * @return true if enough memory was freed
 */
bool vj_compactor_compact_emergency(VjCompactor* compactor, VjHeap* heap, 
                                     size_t needed_bytes);

/**
 * Abort in-progress compaction.
 * @param compactor The compactor
 */
void vj_compactor_abort(VjCompactor* compactor);

/**
 * Check if compaction is in progress.
 * @param compactor The compactor
 * @return true if compacting
 */
bool vj_compactor_is_compacting(const VjCompactor* compactor);

// ============================================================================
// Object Relocation
// ============================================================================

/**
 * Calculate compaction destination for an object.
 * @param compactor The compactor
 * @param object The object
 * @param size Object size
 * @return New address or NULL if object won't be moved
 */
void* vj_compactor_get_destination(VjCompactor* compactor, void* object, size_t size);

/**
 * Relocate a single object.
 * @param compactor The compactor
 * @param object The object to relocate
 * @param size Object size
 * @return New address or NULL on failure
 */
void* vj_compactor_relocate(VjCompactor* compactor, void* object, size_t size);

/**
 * Install a forwarding pointer.
 * @param compactor The compactor
 * @param old_addr Old object address
 * @param new_addr New object address
 */
void vj_compactor_forward(VjCompactor* compactor, void* old_addr, void* new_addr);

/**
 * Resolve a forwarding pointer.
 * @param compactor The compactor
 * @param addr Address to resolve
 * @return Forwarded address or original if not forwarded
 */
void* vj_compactor_resolve(VjCompactor* compactor, void* addr);

/**
 * Update a pointer to a possibly-relocated object.
 * @param compactor The compactor
 * @param ptr_loc Location of the pointer to update
 */
void vj_compactor_update_pointer(VjCompactor* compactor, void** ptr_loc);

// ============================================================================
// Region Management
// ============================================================================

/**
 * Register a memory region for compaction.
 * @param compactor The compactor
 * @param region The region
 */
void vj_compactor_add_region(VjCompactor* compactor, VjMemRegion* region);

/**
 * Remove a memory region from compaction.
 * @param compactor The compactor
 * @param region The region
 */
void vj_compactor_remove_region(VjCompactor* compactor, VjMemRegion* region);

/**
 * Compact a specific region.
 * @param compactor The compactor
 * @param region The region to compact
 * @return Bytes freed
 */
size_t vj_compactor_compact_region(VjCompactor* compactor, VjMemRegion* region);

// ============================================================================
// Forwarding Table API
// ============================================================================

/**
 * Create a forwarding table.
 * @param initial_capacity Initial number of entries
 * @return Forwarding table or NULL on failure
 */
VjForwardingTable* vj_forwarding_create(size_t initial_capacity);

/**
 * Destroy a forwarding table.
 * @param table The table
 */
void vj_forwarding_destroy(VjForwardingTable* table);

/**
 * Add a forwarding entry.
 * @param table The table
 * @param old_addr Old address
 * @param new_addr New address
 * @return true on success
 */
bool vj_forwarding_add(VjForwardingTable* table, void* old_addr, void* new_addr);

/**
 * Look up a forwarding entry.
 * @param table The table
 * @param old_addr Old address to find
 * @return New address or NULL if not found
 */
void* vj_forwarding_lookup(const VjForwardingTable* table, void* old_addr);

/**
 * Clear all entries.
 * @param table The table
 */
void vj_forwarding_clear(VjForwardingTable* table);

// ============================================================================
// Statistics
// ============================================================================

/**
 * Get compaction statistics.
 * @param compactor The compactor
 * @return Statistics pointer (owned by compactor)
 */
const VjCompactStats* vj_compactor_get_stats(const VjCompactor* compactor);

/**
 * Reset statistics.
 * @param compactor The compactor
 */
void vj_compactor_reset_stats(VjCompactor* compactor);

/**
 * Print compaction statistics.
 * @param compactor The compactor
 */
void vj_compactor_print_stats(const VjCompactor* compactor);

// ============================================================================
// Debugging
// ============================================================================

/**
 * Verify compactor state.
 * @param compactor The compactor
 * @return true if valid
 */
bool vj_compactor_verify(const VjCompactor* compactor);

/**
 * Dump compactor state for debugging.
 * @param compactor The compactor
 */
void vj_compactor_dump(const VjCompactor* compactor);

#endif // VJ_MEM_COMPACT_H
