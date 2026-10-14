/**
 * @file copy_prop.h
 * @brief Copy Propagation for VJ Language IR
 * 
 * Copy propagation replaces uses of a copied variable with the original
 * source value, enabling further optimizations like dead code elimination.
 * 
 * Example:
 *   Before:
 *     %x = 42
 *     %y = copy %x
 *     %z = add %y, 1
 *   
 *   After:
 *     %x = 42
 *     %y = copy %x    ; may become dead
 *     %z = add %x, 1  ; uses %x directly
 */

#ifndef VJ_COPY_PROP_HPP
#define VJ_COPY_PROP_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Configuration
// ============================================================================

/**
 * Copy propagation configuration
 */
struct CopyPropConfig {
    bool propagate_through_phi;    ///< Propagate through phi nodes
    bool propagate_constants;      ///< Also propagate constants
    size_t max_iterations;         ///< Maximum number of iterations
};

/**
 * Copy propagation statistics
 */
struct CopyPropStats {
    size_t copies_propagated;      ///< Number of copy uses replaced
    size_t phi_copies_propagated;  ///< Phi values replaced
    size_t iterations_used;        ///< Number of iterations taken
};

/**
 * @brief Get default copy propagation configuration
 * @return Default configuration
 */
CopyPropConfig copy_prop_default_config(void);

/**
 * @brief Get aggressive copy propagation configuration
 * @return Aggressive configuration
 */
CopyPropConfig copy_prop_aggressive_config(void);

// ============================================================================
// Copy Chain Tracking
// ============================================================================

/**
 * Entry in the copy chain
 */
struct CopyEntry {
    IRValue* dest;              ///< Destination of copy
    IRValue* source;            ///< Source of copy (or final source)
    struct CopyEntry* next;     ///< Next in hash chain
};

/**
 * Copy chain table for tracking copy relationships
 */
struct CopyTable {
    CopyEntry** buckets;        ///< Hash buckets
    size_t bucket_count;        ///< Number of buckets
    size_t entry_count;         ///< Number of entries
};

/**
 * @brief Create a copy table
 * @param size Number of hash buckets
 * @return New table or NULL on failure
 */
CopyTable* copy_table_create(size_t size);

/**
 * @brief Destroy a copy table
 * @param table The table to destroy
 */
void copy_table_destroy(CopyTable* table);

/**
 * @brief Clear all entries from the table
 * @param table The table to clear
 */
void copy_table_clear(CopyTable* table);

/**
 * @brief Add a copy relationship
 * @param table The table
 * @param dest The copy destination
 * @param source The copy source
 * @return true on success
 */
bool copy_table_add(CopyTable* table, IRValue* dest, IRValue* source);

/**
 * @brief Look up the source of a copy
 * @param table The table
 * @param dest The copy destination
 * @return The source value, or NULL if not found
 */
IRValue* copy_table_lookup(CopyTable* table, IRValue* dest);

/**
 * @brief Get the ultimate source (following copy chains)
 * @param table The table
 * @param value The value to trace
 * @return The ultimate source value
 */
IRValue* copy_table_get_root(CopyTable* table, IRValue* value);

// ============================================================================
// Copy Analysis
// ============================================================================

/**
 * @brief Check if an instruction is a copy
 * @param inst The instruction to check
 * @return true if the instruction is a copy
 */
bool copy_prop_is_copy(IRInstruction* inst);

/**
 * @brief Get the source of a copy instruction
 * @param inst The copy instruction
 * @return The source value, or NULL if not a copy
 */
IRValue* copy_prop_get_source(IRInstruction* inst);

/**
 * @brief Build copy table from function
 * @param func The function to analyze
 * @return New copy table, or NULL on failure
 */
CopyTable* copy_prop_build_table(IRFunction* func);

// ============================================================================
// Copy Propagation
// ============================================================================

/**
 * @brief Replace uses of copies with sources
 * @param func The function to transform
 * @param table The copy table
 * @param stats_out Optional output statistics
 * @return Number of uses replaced
 */
size_t copy_prop_replace_uses(IRFunction* func, CopyTable* table,
                               CopyPropStats* stats_out);

/**
 * @brief Run copy propagation on a function
 * @param func The function to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool copy_prop_function(IRFunction* func, const CopyPropConfig* config,
                        CopyPropStats* stats_out);

/**
 * @brief Run copy propagation on a module
 * @param module The module to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool copy_prop_module(IRModule* module, const CopyPropConfig* config,
                      CopyPropStats* stats_out);

// ============================================================================
// Debugging
// ============================================================================

/**
 * @brief Print copy propagation statistics
 * @param stats The statistics to print
 */
void copy_prop_print_stats(const CopyPropStats* stats);

/**
 * @brief Print copy table
 * @param table The table to print
 */
void copy_prop_print_table(const CopyTable* table);

#endif // VJ_COPY_PROP_H
