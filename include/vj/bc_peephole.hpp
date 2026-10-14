/**
 * VJ Language Bytecode Peephole Optimizer
 *
 * Performs local bytecode optimizations:
 * - Remove redundant operations (push/pop pairs)
 * - Simplify instruction sequences
 * - Strength reduction for bytecode
 */

#ifndef VJ_BC_PEEPHOLE_HPP
#define VJ_BC_PEEPHOLE_HPP

#include "vj/bytecode.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// ============================================================================
// Peephole Optimizer Configuration
// ============================================================================

struct BCPeepholeConfig {
    bool eliminate_push_pop;      // Remove push X; pop X patterns
    bool eliminate_dup_pop;       // Remove dup; pop patterns
    bool fold_constants;          // Fold constant arithmetic
    bool simplify_jumps;          // Optimize jump chains
    bool eliminate_nops;          // Remove NOP instructions
    bool use_short_locals;        // Use LOAD_LOCAL_0 etc
    bool use_short_constants;     // Use INT_0, INT_1 etc
    bool collect_stats;           // Track optimization counts
};

/**
 * Get default peephole configuration
 */
BCPeepholeConfig bc_peephole_config_default(void);

/**
 * Aggressive peephole configuration
 */
BCPeepholeConfig bc_peephole_config_aggressive(void);

// ============================================================================
// Peephole Statistics
// ============================================================================

struct BCPeepholeStats {
    size_t push_pop_eliminated;
    size_t dup_pop_eliminated;
    size_t constants_folded;
    size_t jumps_simplified;
    size_t nops_eliminated;
    size_t locals_shortened;
    size_t constants_shortened;
    size_t total_instructions_removed;
    size_t passes_run;
};

// ============================================================================
// Peephole Optimizer
// ============================================================================

/**
 * Apply peephole optimizations to bytecode
 *
 * @param code Bytecode array (modified in place)
 * @param code_size Size of bytecode (updated)
 * @param config Optimization configuration
 * @param stats Optional statistics output
 * @return true if any optimizations were applied
 */
bool bc_peephole_optimize(uint8_t* code, size_t* code_size,
                          const BCPeepholeConfig* config,
                          BCPeepholeStats* stats);

/**
 * Apply peephole optimizations to a module
 *
 * @param module The module to optimize
 * @param config Optimization configuration
 * @param stats Optional statistics output
 * @return Number of optimizations applied
 */
size_t bc_peephole_optimize_module(BCModule* module,
                                   const BCPeepholeConfig* config,
                                   BCPeepholeStats* stats);

/**
 * Print peephole statistics
 */
void bc_peephole_stats_print(const BCPeepholeStats* stats, FILE* out);

#endif // VJ_BC_PEEPHOLE_H
