/**
 * @file arena.hpp
 * @brief Arena/Memory pool allocator for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides an arena-based memory allocator for efficient
 * allocation of temporary data structures during compilation phases.
 * 
 * Arena allocation is ideal for compiler phases where many allocations
 * are made and then freed all at once (e.g., AST nodes during parsing).
 * 
 * @par Benefits:
 * - Fast allocation (just pointer bump)
 * - No individual frees needed
 * - Minimal fragmentation
 * - Cache-friendly memory layout
 * 
 * @see gc.hpp for garbage collection of runtime objects
 */

#ifndef VJ_ARENA_HPP
#define VJ_ARENA_HPP

#include <stddef.h>
#include <stdbool.h>

/**
 * @brief A single block of memory in the arena
 * 
 * Arena blocks are linked together to form a growing memory pool.
 */
struct ArenaBlock {
    void* memory;           /**< Pointer to the allocated memory */
    size_t size;            /**< Total size of this block */
    size_t used;            /**< Number of bytes used in this block */
    struct ArenaBlock* next; /**< Pointer to next block in chain */
};

/**
 * @brief Arena allocator structure
 * 
 * The arena manages a chain of memory blocks and provides
 * fast allocation by bumping a pointer within the current block.
 */
struct Arena {
    ArenaBlock* current;    /**< Current block being allocated from */
    size_t block_size;      /**< Default size for new blocks */
};

/*
 * Ownership (B2-MEM-01):
 * - `arena_create` returns a caller-owned handle; `arena_destroy` is required.
 * - `arena_alloc*` pointers are bump allocations borrowed until `arena_reset` or destroy.
 * - Individual arena slices must not be freed with `free`, `vj_heap_free`, or GC APIs.
 *
 * Lifetime boundary (B2-MEM-03):
 * - Arena backing blocks use the utility heap (`vj_heap_*` in `src/utils/vj_alloc.hpp`).
 * - Bump slices must not be stored inside GC-managed objects without an explicit copy.
 * - Promoting arena memory into runtime/GC ownership requires the B3 runtime bridge.
 */

/**
 * @defgroup ArenaAPI Arena Allocator API
 * @brief Public interface for arena memory allocation
 * @{
 */

/**
 * @brief Initialize a stack-allocated arena
 * 
 * This is more efficient than arena_create for temporary arenas
 * as it avoids allocating the Arena struct itself.
 * 
 * @param arena Pointer to an Arena struct (stack or pre-allocated)
 * @param block_size Size in bytes for each memory block
 * @return true on success, false on allocation failure
 * 
 * @code
 * Arena arena;
 * if (arena_init(&arena, 64 * 1024)) {
 *     // Use arena
 *     arena_destroy_contents(&arena);
 * }
 * @endcode
 */
bool arena_init(Arena* arena, size_t block_size);

/**
 * @brief Destroy arena contents without freeing the Arena struct
 * 
 * Use this with arena_init to clean up stack-allocated arenas.
 * 
 * @param arena Pointer to the initialized arena
 */
void arena_destroy_contents(Arena* arena);

/**
 * @brief Create a new arena with the specified block size
 * 
 * @param block_size Size in bytes for each memory block
 * @return Pointer to new Arena, or NULL on allocation failure
 * 
 * @code
 * Arena* arena = arena_create(1024 * 1024);  // 1MB blocks
 * if (arena == NULL) {
 *     // Handle allocation failure
 * }
 * @endcode
 */
Arena* arena_create(size_t block_size);

/**
 * @brief Destroy an arena and free all its memory
 * 
 * @param arena Pointer to the arena to destroy
 * 
 * @warning All pointers obtained from this arena become invalid
 */
void arena_destroy(Arena* arena);

/**
 * @brief Allocate memory from the arena
 * 
 * @param arena Pointer to the arena
 * @param size Number of bytes to allocate
 * @return Pointer to allocated memory, or NULL on failure
 * 
 * @note Memory is not zeroed; use memset if needed
 */
void* arena_alloc(Arena* arena, size_t size);

/**
 * @brief Allocate aligned memory from the arena
 * 
 * @param arena Pointer to the arena
 * @param size Number of bytes to allocate
 * @param alignment Required alignment (must be power of 2)
 * @return Pointer to aligned allocated memory, or NULL on failure
 */
void* arena_alloc_aligned(Arena* arena, size_t size, size_t alignment);

/**
 * @brief Reset the arena, keeping allocated blocks for reuse
 * 
 * @param arena Pointer to the arena to reset
 * 
 * This allows reusing the arena's memory without deallocating blocks.
 * Useful for repeated compilation phases.
 */
void arena_reset(Arena* arena);

/**
 * @brief Get total bytes allocated across all blocks
 * 
 * @param arena Pointer to the arena
 * @return Total allocated bytes
 */
size_t arena_total_allocated(const Arena* arena);

/**
 * @brief Get total bytes used in the arena
 * 
 * @param arena Pointer to the arena
 * @return Total used bytes
 */
size_t arena_total_used(const Arena* arena);

/** @} */ // end of ArenaAPI group

#endif // VJ_ARENA_HPP
