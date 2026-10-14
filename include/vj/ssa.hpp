#ifndef VJ_SSA_HPP
#define VJ_SSA_HPP

#include "vj/ir.hpp"
#include <stdbool.h>

// ============================================================================
// SSA (Static Single Assignment) Form Construction
// ============================================================================

// SSA construction converts IR into static single assignment form where each
// variable is assigned exactly once. This is crucial for many optimizations.

// ============================================================================
// Dominance Frontier
// ============================================================================

/**
 * Dominance frontier information for SSA construction.
 * DF(X) is the set of all nodes Y such that:
 * - X dominates a predecessor of Y
 * - X does not strictly dominate Y
 */
struct SSADominanceFrontier {
    IRBasicBlock** blocks;
    size_t count;
};

/**
 * Compute dominance frontier for a basic block.
 *
 * @param block The block to compute DF for
 * @return Dominance frontier (must be freed by caller)
 */
SSADominanceFrontier* ssa_compute_dominance_frontier(IRBasicBlock* block);

/**
 * Compute dominance frontier for all blocks in a function.
 *
 * @param func The function to compute DF for
 * @param df_out Array to store dominance frontier for each block
 *               Must be allocated with size func->block_count
 */
void ssa_compute_dominance_frontiers(IRFunction* func, SSADominanceFrontier* df_out);

// ============================================================================
// Variable Definition Analysis
// ============================================================================

/**
 * Information about where variables are defined.
 */
struct SSAVariableInfo {
    IRValue* variable;
    IRBasicBlock** def_blocks;  // Blocks where this variable is defined
    size_t def_count;
};

/**
 * Collect all blocks where a variable is defined.
 *
 * @param func The function containing the variable
 * @param var The variable to analyze
 * @return Variable info (must be freed by caller)
 */
SSAVariableInfo* ssa_get_variable_defs(IRFunction* func, IRValue* var);

/**
 * Get all variables defined in a basic block.
 *
 * @param block The block to analyze
 * @param vars_out Array to store variables (must be pre-allocated)
 * @param max_vars Maximum variables to return
 * @return Number of variables defined
 */
size_t ssa_get_block_definitions(IRBasicBlock* block, IRValue** vars_out, size_t max_vars);

// ============================================================================
// Phi Function Insertion
// ============================================================================

/**
 * Insert phi functions at appropriate locations.
 * Uses dominance frontier to determine where phi functions are needed.
 *
 * This is the second phase of SSA construction (after dominance frontier
 * computation and variable definition analysis).
 *
 * @param func The function to insert phi functions into
 * @param df Array of dominance frontier for each block
 * @return true on success, false on error
 */
bool ssa_insert_phi_functions(IRFunction* func, SSADominanceFrontier* df);

/**
 * Create a phi instruction for a given variable in a block.
 *
 * @param block The block where phi is inserted
 * @param var The variable
 * @param incoming_vals Array of incoming values from predecessors
 * @param incoming_blocks Corresponding predecessor blocks
 * @param incoming_count Number of incoming edges
 * @return The created phi instruction
 */
IRInstruction* ssa_create_phi(IRBasicBlock* block, IRValue* var,
                              IRValue** incoming_vals, IRBasicBlock** incoming_blocks,
                              size_t incoming_count);

// ============================================================================
// Variable Renaming (Placing SSA Names)
// ============================================================================

/**
 * Rename variables to ensure single assignment property.
 * This is the third phase of SSA construction.
 *
 * Performs a depth-first traversal of the dominator tree and assigns
 * new SSA names to variable definitions and uses.
 *
 * @param func The function to rename variables in
 * @return true on success, false on error
 */
bool ssa_rename_variables(IRFunction* func);

/**
 * State used during variable renaming.
 * Tracks the current SSA version of each variable.
 */
struct SSARenameState {
    IRValue** variables;
    IRValue** current_values;  // Current SSA value for each variable
    size_t var_count;
    size_t stack_depth;        // For managing value stacks
};

// ============================================================================
// Complete SSA Construction
// ============================================================================

/**
 * Convert a function to SSA form.
 *
 * This is the main entry point for SSA construction. It performs all phases:
 * 1. Compute dominance frontier
 * 2. Insert phi functions
 * 3. Rename variables
 *
 * Preconditions:
 * - Function must have valid CFG (cfg_build must be called)
 * - Dominators must be computed (cfg_compute_dominators must be called)
 * - Dominator tree must be built (cfg_build_dominator_tree must be called)
 *
 * @param func The function to convert to SSA form
 * @return true on success, false on error
 */
bool ssa_construct(IRFunction* func);

/**
 * Check if a function is in valid SSA form.
 *
 * Verifies that:
 * - Each value is defined exactly once (or is a phi function)
 * - All uses come after definitions
 * - Phi functions are only at block entry
 *
 * @param func The function to check
 * @return true if valid SSA form, false otherwise
 */
bool ssa_verify(IRFunction* func);

// ============================================================================
// SSA Destruction (Converting back to non-SSA form)
// ============================================================================

/**
 * Convert a function from SSA form back to non-SSA form.
 *
 * This removes phi functions and inserts appropriate copy instructions
 * on edges, restoring the function to a form where variables can have
 * multiple definitions.
 *
 * @param func The function to convert from SSA form
 * @return true on success, false on error
 */
bool ssa_destruct(IRFunction* func);

/**
 * Replace phi functions with copy instructions.
 *
 * Converts each phi node to multiple copy instructions, one on each
 * incoming edge.
 *
 * @param block The block containing phi functions
 * @return true on success, false on error
 */
bool ssa_replace_phi_with_copies(IRBasicBlock* block);

// ============================================================================
// SSA Utilities
// ============================================================================

/**
 * Get all uses of a value.
 *
 * @param value The value to analyze
 * @param uses_out Array to store instructions using this value
 * @param max_uses Maximum uses to return
 * @return Number of uses found
 */
size_t ssa_get_value_uses(IRValue* value, IRInstruction** uses_out, size_t max_uses);

/**
 * Get all phi functions in a basic block.
 *
 * @param block The block to analyze
 * @param phis_out Array to store phi instructions
 * @param max_phis Maximum phis to return
 * @return Number of phi functions found
 */
size_t ssa_get_block_phis(IRBasicBlock* block, IRInstruction** phis_out, size_t max_phis);

/**
 * Check if an instruction is a phi function.
 */
bool ssa_is_phi(IRInstruction* inst);

/**
 * Create a unique SSA value name.
 *
 * @param base The base variable name
 * @param version The SSA version number
 * @return Newly allocated name string (must be freed by caller)
 */
char* ssa_create_value_name(const char* base, uint32_t version);

// ============================================================================
// Debugging and Visualization
// ============================================================================

/**
 * Print SSA information for a function.
 *
 * @param func The function to print
 */
void ssa_print_function(IRFunction* func);

/**
 * Print dominance frontier for a function.
 *
 * @param func The function
 * @param df Array of dominance frontier for each block
 */
void ssa_print_dominance_frontier(IRFunction* func, SSADominanceFrontier* df);

/**
 * Print phi functions in a block.
 *
 * @param block The block to print
 */
void ssa_print_block_phis(IRBasicBlock* block);

#endif // VJ_SSA_H
