/**
 * @file memory.h
 * @brief Memory allocation and management
 * 
 * Provides memory allocation, deallocation, and management
 * functions for the VJ runtime.
 */

#ifndef VJ_MEMORY_HPP
#define VJ_MEMORY_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Memory Allocator Types
// ============================================================================

/**
 * Memory allocator interface.
 */
struct VjAllocator {
    void* (*alloc)(struct VjAllocator* self, size_t size);
    void* (*realloc)(struct VjAllocator* self, void* ptr, size_t old_size, size_t new_size);
    void (*free)(struct VjAllocator* self, void* ptr, size_t size);
    void* user_data;
};

/**
 * Memory pool for efficient small allocations.
 */
struct VjMemoryPool;

/**
 * Arena allocator for batch allocations.
 */
struct VjArena;

// ============================================================================
// Default Allocator
// ============================================================================

/**
 * Get the default system allocator.
 * @return Default allocator
 */
VjAllocator* vj_allocator_default(void);

/**
 * Set the global allocator.
 * @param allocator New allocator (NULL to reset to default)
 */
void vj_allocator_set_global(VjAllocator* allocator);

/**
 * Get the global allocator.
 * @return Current global allocator
 */
VjAllocator* vj_allocator_get_global(void);

// ============================================================================
// Memory Allocation Functions
// ============================================================================

/**
 * Allocate memory.
 * @param size Size in bytes
 * @return Pointer to allocated memory or NULL
 */
void* vj_alloc(size_t size);

/**
 * Allocate zeroed memory.
 * @param count Number of elements
 * @param size Size of each element
 * @return Pointer to zeroed memory or NULL
 */
void* vj_calloc(size_t count, size_t size);

/**
 * Reallocate memory.
 * @param ptr Pointer to reallocate (NULL to allocate new)
 * @param old_size Old size (for tracking)
 * @param new_size New size
 * @return Pointer to reallocated memory or NULL
 */
void* vj_realloc(void* ptr, size_t old_size, size_t new_size);

/**
 * Free memory.
 * @param ptr Pointer to free
 * @param size Size of allocation (for tracking)
 */
void vj_free(void* ptr, size_t size);

// ============================================================================
// Memory Pool
// ============================================================================

/**
 * Create a memory pool.
 * @param block_size Size of each block
 * @param initial_blocks Initial number of blocks
 * @return Memory pool or NULL
 */
VjMemoryPool* vj_pool_create(size_t block_size, size_t initial_blocks);

/**
 * Destroy a memory pool.
 * @param pool Pool to destroy
 */
void vj_pool_destroy(VjMemoryPool* pool);

/**
 * Allocate from pool.
 * @param pool The pool
 * @return Pointer to block or NULL
 */
void* vj_pool_alloc(VjMemoryPool* pool);

/**
 * Free block back to pool.
 * @param pool The pool
 * @param ptr Block to free
 */
void vj_pool_free(VjMemoryPool* pool, void* ptr);

// ============================================================================
// Arena Allocator
// ============================================================================

/**
 * Create an arena allocator.
 * @param initial_size Initial arena size
 * @return Arena or NULL
 */
VjArena* vj_arena_create(size_t initial_size);

/**
 * Destroy an arena.
 * @param arena Arena to destroy
 */
void vj_arena_destroy(VjArena* arena);

/**
 * Allocate from arena.
 * @param arena The arena
 * @param size Size to allocate
 * @return Pointer or NULL
 */
void* vj_arena_alloc(VjArena* arena, size_t size);

/**
 * Reset arena (free all allocations).
 * @param arena The arena
 */
void vj_arena_reset(VjArena* arena);

// ============================================================================
// String Interning
// ============================================================================

/**
 * Intern a string.
 * @param str String to intern
 * @param len String length
 * @return Interned string pointer
 */
const char* vj_intern_string(const char* str, size_t len);

/**
 * Check if string is interned.
 * @param str String to check
 * @return true if interned
 */
bool vj_is_interned(const char* str);

/**
 * Get interned string count.
 * @return Number of interned strings
 */
size_t vj_intern_count(void);

/**
 * Clear all interned strings.
 */
void vj_intern_clear(void);

// ============================================================================
// Memory Statistics
// ============================================================================

struct VjMemoryStats {
    size_t total_allocated;
    size_t total_freed;
    size_t current_usage;
    size_t peak_usage;
    size_t allocation_count;
    size_t deallocation_count;
};

/**
 * Get memory statistics.
 * @param stats Output parameter
 */
void vj_memory_get_stats(VjMemoryStats* stats);

/**
 * Reset memory statistics.
 */
void vj_memory_reset_stats(void);

// ============================================================================
// Memory Limit Enforcement
// ============================================================================

/**
 * Set process memory limit. If exceeded, the process will be terminated.
 * @param limit_bytes Memory limit in bytes (0 = unlimited)
 */
void vj_memory_set_limit(size_t limit_bytes);

/**
 * Get current process memory limit.
 * @return Memory limit in bytes (0 = unlimited)
 */
size_t vj_memory_get_limit(void);

/**
 * Get current process memory usage (RSS).
 * @return Current RSS memory usage in bytes
 */
size_t vj_memory_get_rss(void);

/**
 * Check if memory limit is exceeded and terminate if so.
 * Called automatically by allocator, but can be called manually.
 */
void vj_memory_check_limit(void);

#endif /* VJ_MEMORY_H */
