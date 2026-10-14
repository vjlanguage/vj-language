/**
 * @file const_prop.hpp
 * @brief Comprehensive Constant Propagation Optimization
 * 
 * This module implements Sparse Conditional Constant Propagation (SCCP),
 * an advanced constant propagation algorithm that:
 * 
 * - Propagates constants through SSA def-use chains
 * - Handles phi functions with lattice-based meet operation
 * - Uses fixed-point iteration for convergence
 * - Integrates with constant folding for instruction evaluation
 * - Propagates through conditional branches
 * - Marks unreachable code
 * 
 * The algorithm uses a lattice with three values:
 * - TOP (undefined/not yet processed)
 * - CONSTANT (known constant value)
 * - BOTTOM (not constant/varies)
 * 
 * Key benefits over simple constant propagation:
 * - Propagates through phi nodes correctly
 * - Handles loops with fixed-point iteration
 * - Can discover unreachable code
 * - Works on SSA form for efficiency
 */

#ifndef VJ_CONST_PROP_HPP
#define VJ_CONST_PROP_HPP

#include "vj/ir.hpp"
#include "vj/constant_fold.hpp"
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Lattice Values for SCCP
// ============================================================================

/**
 * Lattice value kind for constant propagation.
 */
enum LatticeKind {
    LATTICE_TOP,        // Undefined (not yet processed)
    LATTICE_CONSTANT,   // Known constant value
    LATTICE_BOTTOM,     // Not constant (varies at runtime)
};

/**
 * Lattice value combining kind and constant value.
 */
struct LatticeValue {
    LatticeKind kind;
    ConstFoldResult constant;  // Valid only when kind == LATTICE_CONSTANT
};

// ============================================================================
// Constant Propagation State
// ============================================================================

/**
 * Maximum number of SSA values we can track.
 */
#define CONST_PROP_MAX_VALUES 4096

/**
 * Maximum number of basic blocks we can track.
 */
#define CONST_PROP_MAX_BLOCKS 1024

/**
 * State for constant propagation analysis.
 */
struct ConstPropState {
    // Lattice values for each SSA value (indexed by value id)
    LatticeValue* value_lattice;
    size_t value_count;
    size_t value_capacity;
    
    // Reachability for each basic block
    bool* block_reachable;
    size_t block_count;
    size_t block_capacity;
    
    // Worklists for iterative algorithm
    IRValue** ssa_worklist;
    size_t ssa_worklist_size;
    size_t ssa_worklist_capacity;
    
    IRBasicBlock** cfg_worklist;
    size_t cfg_worklist_size;
    size_t cfg_worklist_capacity;
    
    // Function being analyzed
    IRFunction* func;
};

/**
 * Configuration for constant propagation.
 */
struct ConstPropConfig {
    bool propagate_through_memory;   // Track loads from constants
    bool propagate_function_args;    // Treat function args as constants if possible
    bool aggressive_unreachable;     // Mark more code as unreachable
    bool fold_conditions;            // Fold constant conditions in branches
    size_t max_iterations;           // Maximum fixed-point iterations
};

/**
 * Statistics from constant propagation.
 */
struct ConstPropStats {
    size_t values_made_constant;     // Values determined to be constant
    size_t instructions_replaced;    // Instructions replaced with constants
    size_t branches_simplified;      // Branches with constant conditions
    size_t unreachable_blocks;       // Basic blocks marked unreachable
    size_t phi_nodes_simplified;     // Phi nodes resolved to constants
    size_t iterations_used;          // Fixed-point iterations performed
};

// ============================================================================
// Configuration Defaults
// ============================================================================

/**
 * Get default configuration for constant propagation.
 */
ConstPropConfig const_prop_default_config(void);

/**
 * Get aggressive configuration (more optimizations, may be slower).
 */
ConstPropConfig const_prop_aggressive_config(void);

// ============================================================================
// Main Constant Propagation API
// ============================================================================

/**
 * Run constant propagation on a function.
 * 
 * This is the main entry point. It runs SCCP to find all values that
 * are compile-time constants, then replaces their uses with the constant.
 * 
 * @param func The function to optimize
 * @param config Configuration options (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made
 */
bool const_prop_function(IRFunction* func, const ConstPropConfig* config,
                         ConstPropStats* stats_out);

/**
 * Run constant propagation on an entire module.
 * 
 * @param module The module to optimize
 * @param config Configuration options
 * @param stats_out Optional statistics output
 * @return true if any changes were made
 */
bool const_prop_module(IRModule* module, const ConstPropConfig* config,
                       ConstPropStats* stats_out);

/**
 * Run constant propagation combined with constant folding iteratively.
 * 
 * This runs both passes in a loop until no more changes occur,
 * which can find more opportunities than running each once.
 * 
 * @param func The function to optimize
 * @param max_iterations Maximum iterations
 * @return Number of iterations performed
 */
size_t const_prop_iterative(IRFunction* func, size_t max_iterations);

// ============================================================================
// State Management
// ============================================================================

/**
 * Create and initialize constant propagation state.
 * 
 * @param func The function to analyze
 * @return Initialized state, or NULL on failure
 */
ConstPropState* const_prop_state_create(IRFunction* func);

/**
 * Destroy constant propagation state.
 * 
 * @param state The state to destroy
 */
void const_prop_state_destroy(ConstPropState* state);

/**
 * Reset state for a new analysis.
 * 
 * @param state The state to reset
 * @param func The new function to analyze
 */
void const_prop_state_reset(ConstPropState* state, IRFunction* func);

// ============================================================================
// Lattice Operations
// ============================================================================

/**
 * Create a TOP lattice value.
 */
LatticeValue lattice_top(void);

/**
 * Create a BOTTOM lattice value.
 */
LatticeValue lattice_bottom(void);

/**
 * Create a CONSTANT lattice value from an integer.
 */
LatticeValue lattice_const_int(int64_t value, IRTypeKind type);

/**
 * Create a CONSTANT lattice value from a float.
 */
LatticeValue lattice_const_float(double value, IRTypeKind type);

/**
 * Create a CONSTANT lattice value from an IR value.
 */
LatticeValue lattice_from_ir_value(IRValue* value);

/**
 * Meet operation on lattice values (greatest lower bound).
 * 
 * Rules:
 * - meet(TOP, x) = x
 * - meet(x, TOP) = x
 * - meet(BOTTOM, x) = BOTTOM
 * - meet(x, BOTTOM) = BOTTOM
 * - meet(c1, c2) = c1 if c1 == c2, else BOTTOM
 * 
 * @param a First lattice value
 * @param b Second lattice value
 * @return Result of meet operation
 */
LatticeValue lattice_meet(const LatticeValue* a, const LatticeValue* b);

/**
 * Check if two lattice values are equal.
 */
bool lattice_equal(const LatticeValue* a, const LatticeValue* b);

/**
 * Check if a lattice value is constant.
 */
bool lattice_is_constant(const LatticeValue* value);

/**
 * Convert lattice value to IR constant value.
 * 
 * @param lattice The lattice value (must be LATTICE_CONSTANT)
 * @return New IR constant value, or NULL if not constant
 */
IRValue* lattice_to_ir_value(const LatticeValue* lattice);

// ============================================================================
// Analysis Operations
// ============================================================================

/**
 * Get the lattice value for an IR value.
 * 
 * @param state The analysis state
 * @param value The IR value to look up
 * @return Lattice value for the value
 */
LatticeValue const_prop_get_value(ConstPropState* state, IRValue* value);

/**
 * Set the lattice value for an IR value.
 * 
 * @param state The analysis state
 * @param value The IR value to update
 * @param lattice The new lattice value
 * @return true if the value changed (lowered in lattice)
 */
bool const_prop_set_value(ConstPropState* state, IRValue* value,
                          const LatticeValue* lattice);

/**
 * Check if a basic block is reachable.
 * 
 * @param state The analysis state
 * @param block The block to check
 * @return true if block is reachable
 */
bool const_prop_is_reachable(ConstPropState* state, IRBasicBlock* block);

/**
 * Mark a basic block as reachable.
 * 
 * @param state The analysis state
 * @param block The block to mark
 * @return true if reachability changed
 */
bool const_prop_mark_reachable(ConstPropState* state, IRBasicBlock* block);

// ============================================================================
// Instruction Evaluation
// ============================================================================

/**
 * Evaluate an instruction with constant operands.
 * 
 * Given the lattice values of the operands, compute the lattice value
 * of the result. This integrates with constant folding.
 * 
 * @param inst The instruction to evaluate
 * @param state The analysis state
 * @return Lattice value for the instruction's result
 */
LatticeValue const_prop_eval_instruction(IRInstruction* inst,
                                         ConstPropState* state);

/**
 * Evaluate a phi node.
 * 
 * Computes the meet of all incoming values from reachable predecessors.
 * 
 * @param inst The phi instruction
 * @param state The analysis state
 * @return Lattice value for the phi result
 */
LatticeValue const_prop_eval_phi(IRInstruction* inst, ConstPropState* state);

/**
 * Evaluate a branch condition.
 * 
 * Returns which edges are executable based on the condition's lattice value.
 * 
 * @param inst The branch instruction
 * @param state The analysis state
 * @param true_executable Output: is true edge executable
 * @param false_executable Output: is false edge executable
 */
void const_prop_eval_branch(IRInstruction* inst, ConstPropState* state,
                            bool* true_executable, bool* false_executable);

// ============================================================================
// Worklist Operations
// ============================================================================

/**
 * Add an SSA value to the worklist.
 */
void const_prop_add_to_ssa_worklist(ConstPropState* state, IRValue* value);

/**
 * Add a basic block to the CFG worklist.
 */
void const_prop_add_to_cfg_worklist(ConstPropState* state, IRBasicBlock* block);

/**
 * Process one item from the SSA worklist.
 * 
 * @param state The analysis state
 * @return true if worklist is now empty
 */
bool const_prop_process_ssa_worklist(ConstPropState* state);

/**
 * Process one item from the CFG worklist.
 * 
 * @param state The analysis state
 * @return true if worklist is now empty
 */
bool const_prop_process_cfg_worklist(ConstPropState* state);

// ============================================================================
// Transformation
// ============================================================================

/**
 * Apply constant propagation results to transform the IR.
 * 
 * After analysis, this replaces uses of constant SSA values with
 * their constant values.
 * 
 * @param state The analysis state with results
 * @param stats_out Optional statistics output
 * @return Number of replacements made
 */
size_t const_prop_apply_results(ConstPropState* state, ConstPropStats* stats_out);

/**
 * Replace all uses of a value with a constant.
 * 
 * @param old_value The value to replace
 * @param constant The constant replacement
 * @param func The function scope
 * @return Number of uses replaced
 */
size_t const_prop_replace_uses(IRValue* old_value, IRValue* constant,
                               IRFunction* func);

// ============================================================================
// Debug and Verification
// ============================================================================

/**
 * Print the lattice state for debugging.
 * 
 * @param state The analysis state
 */
void const_prop_print_state(const ConstPropState* state);

/**
 * Print statistics.
 * 
 * @param stats The statistics to print
 */
void const_prop_print_stats(const ConstPropStats* stats);

/**
 * Verify the analysis results are consistent.
 * 
 * @param state The analysis state
 * @return true if results are consistent
 */
bool const_prop_verify(const ConstPropState* state);


#endif // VJ_CONST_PROP_H
