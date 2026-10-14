/**
 * @file cache_opt.h
 * @brief Cache Optimization Utilities for VJ Runtime
 * 
 * Provides cache-aware data structures, prefetching hints,
 * and cache-line aligned memory management.
 */

#ifndef VJ_CACHE_OPT_HPP
#define VJ_CACHE_OPT_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Configuration
// ============================================================================

/** Cache line size (typical for modern CPUs) */
#define VJ_CACHE_LINE_SIZE 64

/** L1 cache size estimate (32KB typical) */
#define VJ_L1_CACHE_SIZE ((size_t)32 * 1024)

/** L2 cache size estimate (256KB typical) */
#define VJ_L2_CACHE_SIZE ((size_t)256 * 1024)

/** L3 cache size estimate (8MB typical) */
#define VJ_L3_CACHE_SIZE ((size_t)8 * 1024 * 1024)

/** Prefetch distance (cache lines ahead) */
#define VJ_PREFETCH_DISTANCE 8

// ============================================================================
// Compiler Hints
// ============================================================================

/** Align to cache line */
#define VJ_CACHE_ALIGNED __attribute__((aligned(VJ_CACHE_LINE_SIZE)))

/** Likely branch hint */
#define VJ_LIKELY(x) __builtin_expect(!!(x), 1)

/** Unlikely branch hint */
#define VJ_UNLIKELY(x) __builtin_expect(!!(x), 0)

/** Prefetch for read */
#define VJ_PREFETCH_READ(addr) __builtin_prefetch((addr), 0, 3)

/** Prefetch for write */
#define VJ_PREFETCH_WRITE(addr) __builtin_prefetch((addr), 1, 3)

/** Prefetch with temporal hint (keep in cache) */
#define VJ_PREFETCH_TEMPORAL(addr) __builtin_prefetch((addr), 0, 3)

/** Prefetch with non-temporal hint (don't keep in cache) */
#define VJ_PREFETCH_NTA(addr) __builtin_prefetch((addr), 0, 0)

/** Prevent false sharing by padding */
#define VJ_PAD_TO_CACHE_LINE(size) \
    char _padding[VJ_CACHE_LINE_SIZE - ((size) % VJ_CACHE_LINE_SIZE)]

// ============================================================================
// Cache-Aligned Allocation
// ============================================================================

/**
 * Allocate cache-aligned memory.
 * @param size Size in bytes
 * @return Aligned pointer or NULL
 */
void* vj_cache_alloc(size_t size);

/**
 * Allocate cache-aligned zeroed memory.
 * @param size Size in bytes
 * @return Aligned pointer or NULL
 */
void* vj_cache_calloc(size_t size);

/**
 * Free cache-aligned memory.
 * @param ptr Pointer to free
 */
void vj_cache_free(void* ptr);

/**
 * Reallocate cache-aligned memory.
 * @param ptr Original pointer
 * @param new_size New size
 * @return Reallocated pointer or NULL
 */
void* vj_cache_realloc(void* ptr, size_t new_size);

// ============================================================================
// Cache-Friendly Array
// ============================================================================

/** Cache-optimized dynamic array */
struct VjCacheArray {
    void* data VJ_CACHE_ALIGNED;    /**< Array data */
    size_t count;                   /**< Element count */
    size_t capacity;                /**< Capacity */
    size_t elem_size;               /**< Element size */
    size_t elems_per_line;          /**< Elements per cache line */
};

/**
 * Initialize a cache-friendly array.
 * @param array Array to initialize
 * @param elem_size Size of each element
 * @param initial_capacity Initial capacity
 * @return true on success
 */
bool vj_cache_array_init(VjCacheArray* array, size_t elem_size,
                         size_t initial_capacity);

/**
 * Destroy a cache-friendly array.
 * @param array Array to destroy
 */
void vj_cache_array_destroy(VjCacheArray* array);

/**
 * Push an element to the array.
 * @param array Target array
 * @param elem Element to push
 * @return true on success
 */
bool vj_cache_array_push(VjCacheArray* array, const void* elem);

/**
 * Get element at index.
 * @param array Source array
 * @param index Element index
 * @return Pointer to element or NULL
 */
void* vj_cache_array_get(VjCacheArray* array, size_t index);

/**
 * Prefetch elements ahead.
 * @param array Array to prefetch
 * @param start_index Starting index
 * @param count Number of elements to prefetch
 */
void vj_cache_array_prefetch(VjCacheArray* array, size_t start_index,
                             size_t count);

/**
 * Clear array without deallocating.
 * @param array Array to clear
 */
void vj_cache_array_clear(VjCacheArray* array);

// ============================================================================
// Cache-Friendly Hash Table
// ============================================================================

/** Hash table entry (cache-line sized) */
struct VjCacheHashEntry {
    uint64_t hash;                  /**< Full hash value */
    void* key;                      /**< Key pointer */
    void* value;                    /**< Value pointer */
    uint8_t occupied;               /**< Entry occupied flag */
    uint8_t distance;               /**< Probe distance (Robin Hood) */
    uint8_t _pad[6];                /**< Padding */
};

/** Cache-optimized hash table using Robin Hood hashing */
using VjCacheHashFn = uint64_t(const void* key);
using VjCacheEqualityFn = bool(const void* left, const void* right);

struct VjCacheHashTable {
    VjCacheHashEntry* entries VJ_CACHE_ALIGNED; /**< Entry array */
    size_t capacity;                            /**< Table capacity */
    size_t count;                               /**< Entry count */
    size_t mask;                                /**< Capacity - 1 */
    size_t max_distance;                        /**< Maximum probe distance */
    VjCacheHashFn* hash_fn;                     /**< Hash function */
    VjCacheEqualityFn* eq_fn;                   /**< Equality function */
};

/**
 * Initialize a cache-friendly hash table.
 * @param table Table to initialize
 * @param initial_capacity Initial capacity (power of 2)
 * @param hash_fn Hash function
 * @param eq_fn Equality function
 * @return true on success
 */
bool vj_cache_hash_init(VjCacheHashTable* table, size_t initial_capacity,
                        VjCacheHashFn* hash_fn,
                        VjCacheEqualityFn* eq_fn);

/**
 * Destroy a cache-friendly hash table.
 * @param table Table to destroy
 */
void vj_cache_hash_destroy(VjCacheHashTable* table);

/**
 * Insert or update a key-value pair.
 * @param table Target table
 * @param key Key
 * @param value Value
 * @return true on success
 */
bool vj_cache_hash_put(VjCacheHashTable* table, void* key, void* value);

/**
 * Get value for key.
 * @param table Source table
 * @param key Key to find
 * @return Value or NULL if not found
 */
void* vj_cache_hash_get(VjCacheHashTable* table, const void* key);

/**
 * Remove a key from the table.
 * @param table Target table
 * @param key Key to remove
 * @return true if removed
 */
bool vj_cache_hash_remove(VjCacheHashTable* table, const void* key);

/**
 * Check if key exists.
 * @param table Table to check
 * @param key Key to find
 * @return true if exists
 */
bool vj_cache_hash_contains(VjCacheHashTable* table, const void* key);

/**
 * Clear all entries.
 * @param table Table to clear
 */
void vj_cache_hash_clear(VjCacheHashTable* table);

// ============================================================================
// Hot/Cold Data Separation
// ============================================================================

/** Hot data (frequently accessed, cache-optimized) */
struct VjHotData {
    void* data VJ_CACHE_ALIGNED;
    size_t size;
};

/** Cold data (infrequently accessed, memory-optimized) */
struct VjColdData {
    void* data;
    size_t size;
};

/** Combined hot/cold structure */
struct VjHotColdPair {
    VjHotData hot;          /**< Hot data (inline) */
    VjColdData* cold;       /**< Cold data (pointer to separate allocation) */
};

/**
 * Create hot/cold pair.
 * @param hot_size Size of hot data
 * @param cold_size Size of cold data
 * @return Initialized pair or NULL on failure
 */
VjHotColdPair* vj_hotcold_create(size_t hot_size, size_t cold_size);

/**
 * Destroy hot/cold pair.
 * @param pair Pair to destroy
 */
void vj_hotcold_destroy(VjHotColdPair* pair);

// ============================================================================
// Structure of Arrays (SoA) Helper
// ============================================================================

/** SoA storage for cache-efficient iteration */
struct VjSoAStorage {
    void** arrays;          /**< Array of column pointers */
    size_t* elem_sizes;     /**< Size of each column element */
    size_t column_count;    /**< Number of columns */
    size_t row_count;       /**< Number of rows */
    size_t row_capacity;    /**< Row capacity */
};

/**
 * Initialize SoA storage.
 * @param soa Storage to initialize
 * @param column_count Number of columns
 * @param elem_sizes Array of element sizes for each column
 * @param initial_rows Initial row capacity
 * @return true on success
 */
bool vj_soa_init(VjSoAStorage* soa, size_t column_count,
                 const size_t* elem_sizes, size_t initial_rows);

/**
 * Destroy SoA storage.
 * @param soa Storage to destroy
 */
void vj_soa_destroy(VjSoAStorage* soa);

/**
 * Add a row to SoA.
 * @param soa Target storage
 * @param columns Array of column values
 * @return Row index or -1 on failure
 */
size_t vj_soa_add_row(VjSoAStorage* soa, const void** columns);

/**
 * Get column pointer for a row.
 * @param soa Source storage
 * @param column Column index
 * @param row Row index
 * @return Pointer to element or NULL
 */
void* vj_soa_get(VjSoAStorage* soa, size_t column, size_t row);

/**
 * Prefetch a column for iteration.
 * @param soa Storage
 * @param column Column index
 * @param start_row Starting row
 * @param count Number of rows to prefetch
 */
void vj_soa_prefetch_column(VjSoAStorage* soa, size_t column,
                            size_t start_row, size_t count);

// ============================================================================
// Cache Analysis
// ============================================================================

/** Cache statistics */
struct VjCacheStats {
    size_t accesses;        /**< Total accesses */
    size_t cache_lines;     /**< Cache lines touched */
    size_t estimated_misses; /**< Estimated cache misses */
    double hit_ratio;       /**< Estimated hit ratio */
};

/**
 * Estimate cache behavior for sequential access.
 * @param data_size Total data size
 * @param elem_size Element size
 * @param access_count Number of accesses
 * @param stats Output statistics
 */
void vj_cache_analyze_sequential(size_t data_size, size_t elem_size,
                                 size_t access_count, VjCacheStats* stats);

/**
 * Estimate cache behavior for random access.
 * @param data_size Total data size
 * @param elem_size Element size
 * @param access_count Number of accesses
 * @param stats Output statistics
 */
void vj_cache_analyze_random(size_t data_size, size_t elem_size,
                            size_t access_count, VjCacheStats* stats);

/**
 * Calculate optimal blocking factor for cache.
 * @param elem_size Element size
 * @param cache_level Cache level (1, 2, or 3)
 * @return Optimal block size in elements
 */
size_t vj_cache_block_size(size_t elem_size, int cache_level);

/**
 * Print cache statistics.
 * @param stats Statistics to print
 */
void vj_cache_print_stats(const VjCacheStats* stats);

#endif /* VJ_CACHE_OPT_H */
