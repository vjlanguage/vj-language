/**
 * @file memo_table.hpp
 * @brief Memoization table for LL(*) parsing
 * @author VJ Language Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides memoization (packrat parsing) for LL(*) parsing.
 * It caches parse results indexed by (rule_id, start_index) to avoid
 * exponential backtracking and redundant parsing.
 * 
 * Key features:
 * - Cache parse results per rule and position
 * - Store alternative chosen and end position
 * - Track parse failures
 * - Efficient hash table implementation
 */

#ifndef VJ_MEMO_TABLE_HPP
#define VJ_MEMO_TABLE_HPP

#include "vj/arena.hpp"
#include "vj/hashtable.hpp"
#include <stddef.h>
#include <stdbool.h>

// ============================================================================
// Memoization Configuration
// ============================================================================

/**
 * @brief Minimum token count to enable memoization statistics tracking
 * 
 * Statistics tracking (hit/miss counts) adds overhead on every memo operation.
 * For small inputs, the stat tracking overhead can exceed its debugging value.
 * 
 * Note: Memoization itself remains ENABLED regardless of input size,
 * as profiling showed even 16% hit rates provide significant benefit.
 * Only statistics collection is disabled below this threshold.
 * 
 * Threshold rationale:
 * - Statistics are mainly useful for profiling/debugging
 * - Production parsing doesn't need hit/miss counts
 * - Small inputs: Skip stat tracking overhead
 * - Large inputs: Stats help identify optimization opportunities
 * 
 * Expected improvement: 2-5x speedup for stats overhead elimination
 */
#define MEMO_STATS_MIN_TOKENS 1000

// ============================================================================
// Memoization Entry Types
// ============================================================================

/**
 * @brief Memoization entry for a parse attempt
 * 
 * Stores the result of parsing a specific rule at a specific position.
 * This allows the parser to skip re-parsing the same rule at the same
 * location.
 */
struct MemoEntry {
    int rule_id;          /**< Rule that was parsed */
    size_t start_index;   /**< Starting token position */
    
    // Parse result
    int alt_taken;        /**< Alternative number chosen (-1 if failed) */
    size_t end_index;     /**< Ending token position (if successful) */
    bool failed;          /**< True if parse failed */
    
    // Optional: Store parsed AST node for reuse
    void* result;         /**< Cached parse result (AST node, etc.) */
};

/**
 * @brief Memoization table
 * 
 * Hash table mapping (rule_id, start_index) -> MemoEntry
 */
struct MemoTableContext;

struct MemoTable {
    HashTable* entries;   /**< Hash table of memoization entries */
    Arena* arena;         /**< Memory arena for allocations */
    MemoTableContext* context; /**< Parser-private C++ statistics state */
};

// ============================================================================
// Memoization Table API
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Create a new memoization table
 * 
 * @param arena Memory arena for allocations
 * @return Newly created memoization table, or NULL on failure
 * 
 * @code
 * Arena arena;
 * arena_init(&arena, 1024 * 1024);
 * MemoTable* memo = memo_table_create(&arena);
 * MemoEntry* entry = memo_lookup(memo, 5, 10);
 * if (!entry) {
 *     // Parse and store result
 *     memo_store(memo, 5, 10, 2, 15, false);
 * }
 * @endcode
 */
MemoTable* memo_table_create(Arena* arena);

/**
 * @brief Initialize a pre-allocated memoization table
 * 
 * @param table Memoization table to initialize
 * @param arena Memory arena for allocations
 * @return true on success, false on failure
 */
bool memo_table_init(MemoTable* table, Arena* arena);

/**
 * @brief Destroy a memoization table
 * 
 * @param table Memoization table to destroy
 */
void memo_table_destroy(MemoTable* table);

/**
 * @brief Look up a memoization entry
 * 
 * @param table Memoization table
 * @param rule_id Rule identifier
 * @param start_idx Starting token index
 * @return Cached entry if found, NULL otherwise
 * 
 * @note Updates hit_count if found, miss_count if not found
 */
MemoEntry* memo_lookup(MemoTable* table, int rule_id, size_t start_idx);

/**
 * @brief Store a parse result in the memo table
 * 
 * @param table Memoization table
 * @param rule_id Rule identifier
 * @param start_idx Starting token index
 * @param alt Alternative number chosen (-1 for failure)
 * @param end_idx Ending token index (valid if !failed)
 * @param failed True if parse failed
 * @return true on success, false on failure
 * 
 * @code
 * // Successful parse
 * memo_store(memo, RULE_EXPR, 10, 2, 25, false);
 * 
 * // Failed parse
 * memo_store(memo, RULE_STMT, 15, -1, 15, true);
 * @endcode
 */
bool memo_store(MemoTable* table, int rule_id, size_t start_idx,
                int alt, size_t end_idx, bool failed);

/**
 * @brief Store a parse result with associated data
 * 
 * @param table Memoization table
 * @param rule_id Rule identifier
 * @param start_idx Starting token index
 * @param alt Alternative number chosen
 * @param end_idx Ending token index
 * @param failed True if parse failed
 * @param result Parse result data (e.g., AST node pointer)
 * @return true on success, false on failure
 */
bool memo_store_with_result(MemoTable* table, int rule_id, size_t start_idx,
                             int alt, size_t end_idx, bool failed, void* result);

/**
 * @brief Clear all memoization entries
 * 
 * @param table Memoization table
 * 
 * @note This does not free memory (arena-based allocation)
 */
void memo_clear(MemoTable* table);

/**
 * @brief Set total token count and enable memoization if above threshold
 * 
 * @param table Memoization table
 * @param token_count Total number of tokens in input
 * 
 * Enables memoization if token_count >= MEMO_MIN_TOKENS.
 * For smaller inputs, memoization overhead exceeds benefits.
 * 
 * @code
 * MemoTable* memo = memo_table_create(arena);
 * memo_set_token_count(memo, 50);    // Disabled (< 1000)
 * memo_set_token_count(memo, 5000);  // Enabled (>= 1000)
 * @endcode
 */
void memo_set_token_count(MemoTable* table, size_t token_count);

/**
 * @brief Get cache hit rate
 * 
 * @param table Memoization table
 * @return Hit rate as a percentage (0.0 to 1.0)
 */
double memo_hit_rate(const MemoTable* table);

/**
 * @brief Get number of cached entries
 * 
 * @param table Memoization table
 * @return Number of entries in table
 */
size_t memo_entry_count(const MemoTable* table);

/**
 * @brief Get cache statistics
 * 
 * @param table Memoization table
 * @param hits Output: number of cache hits
 * @param misses Output: number of cache misses
 * @param stores Output: number of entries stored
 */
void memo_get_stats(const MemoTable* table, size_t* hits, size_t* misses, 
                    size_t* stores);

/**
 * @brief Print memoization statistics
 * 
 * @param table Memoization table
 */
void memo_print_stats(const MemoTable* table);

// ============================================================================
// Memoization Key Utilities
// ============================================================================

/**
 * @brief Compute hash key for (rule_id, start_idx) pair
 * 
 * @param rule_id Rule identifier
 * @param start_idx Starting token index
 * @return Hash value for the key
 * 
 * @note This is used internally by the memo table
 */
unsigned long memo_compute_key(int rule_id, size_t start_idx);

/**
 * @brief Check if two memo keys are equal
 * 
 * @param rule_id1 First rule ID
 * @param start_idx1 First start index
 * @param rule_id2 Second rule ID
 * @param start_idx2 Second start index
 * @return true if keys are equal
 */
bool memo_keys_equal(int rule_id1, size_t start_idx1,
                     int rule_id2, size_t start_idx2);

#ifdef __cplusplus
}
#endif

#endif // VJ_MEMO_TABLE_H
