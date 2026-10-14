#ifndef VJ_SSA_OPT_HPP
#define VJ_SSA_OPT_HPP

#include "vj/ir.hpp"
#include "vj/ssa.hpp"
#include <stdbool.h>

// ============================================================================
// SSA Optimizations Framework
// ============================================================================

// SSA-based optimizations that operate on functions in SSA form.
// These transformations exploit the properties of SSA to perform
// efficient and correct optimizations.

// ============================================================================
// Optimization Pass Manager
// ============================================================================

/**
 * An optimization pass that transforms IR code.
 */
using OptimizationPass = bool(IRFunction* func);

/**
 * Optimization pass statistics.
 */
struct OptPassStats {
    const char* pass_name;
    size_t transformations_applied;
    size_t instructions_removed;
    size_t instructions_modified;
};

/**
 * Configuration for optimization pipeline.
 */
struct OptimizationConfig {
    bool run_constant_propagation;
    bool run_dead_code_elimination;
    bool run_copy_propagation;
    bool run_algebraic_simplification;
    bool run_constant_folding;
    bool collect_stats;
};

/**
 * Run a single optimization pass on a function.
 *
 * @param func The function to optimize
 * @param pass The optimization pass to run
 * @return true on success, false on error
 */
bool ssa_opt_run_pass(IRFunction* func, OptimizationPass* pass);

/**
 * Run multiple optimization passes in sequence.
 *
 * @param func The function to optimize
 * @param config Configuration specifying which passes to run
 * @param stats_out Optional output for statistics
 * @return true on success, false on error
 */
bool ssa_opt_run_pipeline(IRFunction* func, OptimizationConfig config, OptPassStats* stats_out);

/**
 * Run optimization passes iteratively until fixpoint.
 * Some passes (like constant propagation) may benefit from multiple iterations.
 *
 * @param func The function to optimize
 * @param config Configuration for passes
 * @param max_iterations Maximum iterations before stopping
 * @return Number of iterations performed
 */
size_t ssa_opt_run_pipeline_iterative(IRFunction* func, OptimizationConfig config, size_t max_iterations);

// ============================================================================
// Constant Propagation
// ============================================================================

/**
 * Constant propagation for SSA form.
 *
 * Propagates constant values through the program, replacing uses of variables
 * with their known constant values. This is one of the most effective SSA
 * optimizations.
 *
 * Algorithm:
 * 1. Build reaching constants map using fixed-point iteration
 * 2. Replace operands with constant values where possible
 * 3. Mark uses as unreachable if conditions are always false
 *
 * @param func The function to optimize
 * @return true if any optimizations were applied, false if no changes
 */
bool ssa_opt_constant_propagation(IRFunction* func);

/**
 * Value information for constant propagation.
 */
struct ConstantInfo {
    IRValue* value;
    bool is_constant;
    union {
        int64_t i;
        uint64_t u;
        double f;
    } constant_value;
};

/**
 * Get constant value of a variable if known.
 *
 * @param value The value to check
 * @param info_out Output for constant information
 * @return true if value is constant, false otherwise
 */
bool ssa_opt_is_constant(IRValue* value, ConstantInfo* info_out);

// ============================================================================
// Dead Code Elimination
// ============================================================================

/**
 * Dead code elimination for SSA form.
 *
 * Removes instructions whose results are never used. SSA form makes this
 * particularly efficient since we can track uses precisely.
 *
 * Algorithm:
 * 1. Mark all instructions as potentially dead
 * 2. Work backward from instructions with side effects
 * 3. Mark instructions that define used values as live
 * 4. Remove unmarked instructions
 *
 * @param func The function to optimize
 * @return true if any dead code was removed, false if no changes
 */
bool ssa_opt_dead_code_elimination(IRFunction* func);

/**
 * Check if an instruction is live (has uses or side effects).
 *
 * @param inst The instruction to check
 * @return true if instruction is live, false if dead
 */
bool ssa_opt_is_live(IRInstruction* inst);

/**
 * Collect all instructions that use a given value.
 *
 * @param value The value to find uses of
 * @param func The function to search
 * @param uses_out Array to store instructions that use the value
 * @param max_uses Maximum uses to return
 * @return Number of uses found
 */
size_t ssa_opt_get_value_uses(IRValue* value, IRFunction* func,
                              IRInstruction** uses_out, size_t max_uses);

// ============================================================================
// Copy Propagation
// ============================================================================

/**
 * Copy propagation for SSA form.
 *
 * Removes copy assignments and replaces uses with original values.
 * Also called coalescing in some literature.
 *
 * In SSA form, copy assignments are IR_COPY or trivial assignments like:
 * - x = y (where x and y have same type)
 *
 * Algorithm:
 * 1. Find all copy assignments
 * 2. For each copy, replace all uses of result with source
 * 3. Remove copy instructions if no longer needed
 *
 * @param func The function to optimize
 * @return true if any copies were removed, false if no changes
 */
bool ssa_opt_copy_propagation(IRFunction* func);

/**
 * Check if an instruction is a trivial copy.
 *
 * @param inst The instruction to check
 * @return true if instruction is a copy operation
 */
bool ssa_opt_is_copy(IRInstruction* inst);

/**
 * Merge SSA values representing the same logical value.
 *
 * @param from The value to replace
 * @param to The value to replace with
 * @param func The function to update
 * @return Number of replacements made
 */
size_t ssa_opt_merge_values(IRValue* from, IRValue* to, IRFunction* func);

// ============================================================================
// Algebraic Simplification
// ============================================================================

/**
 * Algebraic simplification for SSA form.
 *
 * Simplifies arithmetic and logical expressions using algebraic identities:
 * - x + 0 = x
 * - x * 1 = x
 * - x * 0 = 0
 * - x & x = x
 * - x | x = x
 * - x ^ 0 = x
 * - etc.
 *
 * @param func The function to optimize
 * @return true if any simplifications were applied, false if no changes
 */
bool ssa_opt_algebraic_simplification(IRFunction* func);

/**
 * Check if a binary operation can be simplified.
 *
 * @param opcode The instruction opcode
 * @param op1 The first operand
 * @param op2 The second operand
 * @param result_out If simplifiable, the simplified result
 * @return true if simplification is possible
 */
bool ssa_opt_can_simplify_binop(IROpcode opcode, IRValue* op1, IRValue* op2,
                                IRValue** result_out);

// ============================================================================
// Constant Folding
// ============================================================================

/**
 * Constant folding for SSA form.
 *
 * Evaluates expressions with constant operands at compile time.
 * Combined with constant propagation, provides very effective optimization.
 *
 * Examples:
 * - 2 + 3 becomes 5
 * - true && x becomes x
 * - 10 / 2 becomes 5
 *
 * @param func The function to optimize
 * @return true if any folds were applied, false if no changes
 */
bool ssa_opt_constant_folding(IRFunction* func);

/**
 * Evaluate a binary operation on constants.
 *
 * @param opcode The operation to perform
 * @param op1 First operand (must be constant)
 * @param op2 Second operand (must be constant)
 * @param result_type Type of result
 * @param result_out The folded result value
 * @return true if folding succeeded
 */
bool ssa_opt_fold_binop(IROpcode opcode, IRValue* op1, IRValue* op2,
                        IRType* result_type, IRValue** result_out);

/**
 * Evaluate a unary operation on a constant.
 *
 * @param opcode The operation to perform
 * @param op The operand (must be constant)
 * @param result_type Type of result
 * @param result_out The folded result value
 * @return true if folding succeeded
 */
bool ssa_opt_fold_unop(IROpcode opcode, IRValue* op, IRType* result_type,
                       IRValue** result_out);

// ============================================================================
// Common Subexpression Elimination
// ============================================================================

/**
 * Common subexpression elimination (CSE) for SSA form.
 *
 * Identifies and eliminates redundant computations.
 * In SSA form, expressions with identical operands in the same block are equivalent.
 *
 * Algorithm:
 * 1. For each block, track seen expressions (opcode + operands)
 * 2. When same expression seen again, use previous result
 * 3. Replace new instruction with reference to first occurrence
 *
 * Note: This is simpler in SSA form than non-SSA because:
 * - Operands have unique definitions
 * - No need for sophisticated data flow analysis
 *
 * @param func The function to optimize
 * @return true if any CSE was applied, false if no changes
 */
bool ssa_opt_common_subexpression_elimination(IRFunction* func);

/**
 * Expression signature for CSE (opcode + operand IDs).
 */
struct ExprSignature {
    IROpcode opcode;
    uint32_t operand_ids[4];
    size_t operand_count;
};

/**
 * Compute signature for an instruction.
 *
 * @param inst The instruction
 * @param sig_out Output signature
 * @return true if signature computed successfully
 */
bool ssa_opt_compute_expr_signature(IRInstruction* inst, ExprSignature* sig_out);

// ============================================================================
// Optimization Utilities
// ============================================================================

/**
 * Check if an instruction has side effects.
 * Instructions with side effects must never be removed.
 *
 * Side effects include:
 * - Memory operations (load, store)
 * - Function calls
 * - Exceptions
 * - Volatile operations
 *
 * @param inst The instruction to check
 * @return true if instruction has side effects
 */
bool ssa_opt_has_side_effects(IRInstruction* inst);

/**
 * Check if two values are equal (same SSA value or equal constants).
 *
 * @param v1 First value
 * @param v2 Second value
 * @return true if values are equivalent
 */
bool ssa_opt_values_equal(IRValue* v1, IRValue* v2);

/**
 * Check if a value is a constant.
 *
 * @param value The value to check
 * @return true if value is a constant
 */
bool ssa_opt_is_constant_value(IRValue* value);

/**
 * Extract constant value from a value (if it's constant).
 *
 * @param value The constant value
 * @param int_out Output for integer value
 * @return true if extraction succeeded
 */
bool ssa_opt_get_const_int(IRValue* value, int64_t* int_out);

/**
 * Replace all uses of one value with another.
 *
 * @param old_value The value to replace
 * @param new_value The replacement value
 * @param func The function to update
 * @return Number of replacements made
 */
size_t ssa_opt_replace_all_uses(IRValue* old_value, IRValue* new_value, IRFunction* func);

/**
 * Remove an instruction from its block.
 *
 * @param inst The instruction to remove
 * @return true on success
 */
bool ssa_opt_remove_instruction(IRInstruction* inst);

/**
 * Invalidate an instruction (mark as unreachable/dead).
 *
 * @param inst The instruction to invalidate
 */
void ssa_opt_invalidate_instruction(IRInstruction* inst);

// ============================================================================
// Debugging and Visualization
// ============================================================================

/**
 * Print optimization statistics.
 *
 * @param stats The statistics to print
 */
void ssa_opt_print_stats(OptPassStats stats);

/**
 * Print information about a value for debugging.
 *
 * @param value The value to print
 */
void ssa_opt_print_value_info(IRValue* value);

/**
 * Verify optimization preserves program semantics.
 *
 * After optimization, verify that:
 * - All values used are defined
 * - No undefined behavior
 * - SSA property still holds
 *
 * @param func The function to verify
 * @return true if valid, false if optimization broke something
 */
bool ssa_opt_verify_after_optimization(IRFunction* func);

#endif // VJ_SSA_OPT_H
