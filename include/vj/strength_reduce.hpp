/**
 * @file strength_reduce.h
 * @brief Strength Reduction Optimization
 *
 * Replaces expensive operations with cheaper equivalents:
 * - Multiplication by power of 2 -> shift left
 * - Division by power of 2 -> shift right (unsigned)
 * - Modulo by power of 2 -> bitwise AND
 * - Multiplication by small constants -> adds/shifts
 * - Loop induction variable strength reduction
 */

#ifndef VJ_STRENGTH_REDUCE_HPP
#define VJ_STRENGTH_REDUCE_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Configuration
// ============================================================================

/**
 * @brief Configuration for strength reduction
 */
struct StrengthReduceConfig {
    bool reduce_multiply;       /**< Reduce multiplications */
    bool reduce_divide;         /**< Reduce divisions (unsigned only) */
    bool reduce_modulo;         /**< Reduce modulo operations */
    bool reduce_induction;      /**< Reduce loop induction variables */
    size_t max_shift_sequence;  /**< Max shifts for multiply expansion (default 3) */
    size_t max_iterations;      /**< Maximum optimization iterations */
};

/**
 * @brief Statistics from strength reduction
 */
struct StrengthReduceStats {
    size_t mul_to_shift;        /**< Multiplications reduced to shifts */
    size_t mul_expanded;        /**< Multiplications expanded to add/shift */
    size_t div_to_shift;        /**< Divisions reduced to shifts */
    size_t mod_to_and;          /**< Modulo reduced to AND */
    size_t induction_reduced;   /**< Loop induction variables reduced */
    size_t total_reduced;       /**< Total reductions */
    size_t iterations_used;     /**< Iterations used */
};

/**
 * @brief Get default configuration
 */
StrengthReduceConfig strength_reduce_default_config(void);

/**
 * @brief Get aggressive configuration (all reductions enabled)
 */
StrengthReduceConfig strength_reduce_aggressive_config(void);

// ============================================================================
// Reduction Result
// ============================================================================

/**
 * @brief Result of attempting a strength reduction
 */
struct ReductionResult {
    bool reduced;                   /**< Whether reduction was applied */
    IRInstruction* replacement;     /**< Replacement instruction(s), NULL if just modified */
    IRInstruction* replacement_end; /**< Last instruction if multiple added */
    IRValue* result_value;          /**< Resulting value to use */
};

// ============================================================================
// Individual Reductions
// ============================================================================

/**
 * @brief Try to reduce multiplication
 *
 * Patterns:
 *   x * 2^n -> x << n
 *   x * (2^n + 1) -> (x << n) + x
 *   x * (2^n - 1) -> (x << n) - x
 *   x * 3 -> (x << 1) + x
 *   x * 5 -> (x << 2) + x
 *   etc.
 */
ReductionResult reduce_multiply(IRInstruction* inst, IRBasicBlock* block,
                                const StrengthReduceConfig* config);

/**
 * @brief Try to reduce unsigned division by power of 2
 *
 * Patterns:
 *   x / 2^n -> x >> n (unsigned only)
 */
ReductionResult reduce_divide(IRInstruction* inst, IRBasicBlock* block,
                              const StrengthReduceConfig* config);

/**
 * @brief Try to reduce modulo by power of 2
 *
 * Patterns:
 *   x % 2^n -> x & (2^n - 1) (unsigned only)
 */
ReductionResult reduce_modulo(IRInstruction* inst, IRBasicBlock* block,
                              const StrengthReduceConfig* config);

// ============================================================================
// Main API
// ============================================================================

/**
 * @brief Try to strength reduce a single instruction
 *
 * @param inst Instruction to reduce
 * @param block Containing block (for inserting new instructions)
 * @param config Configuration options
 * @return ReductionResult with replacement info if reduced
 */
ReductionResult strength_reduce_inst(IRInstruction* inst,
                                     IRBasicBlock* block,
                                     const StrengthReduceConfig* config);

/**
 * @brief Apply strength reduction to a basic block
 *
 * @param block Basic block to optimize
 * @param config Configuration (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made
 */
bool strength_reduce_block(IRBasicBlock* block,
                           const StrengthReduceConfig* config,
                           StrengthReduceStats* stats_out);

/**
 * @brief Apply strength reduction to a function
 *
 * @param func Function to optimize
 * @param config Configuration (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made
 */
bool strength_reduce_function(IRFunction* func,
                              const StrengthReduceConfig* config,
                              StrengthReduceStats* stats_out);

/**
 * @brief Apply strength reduction to a module
 *
 * @param module Module to optimize
 * @param config Configuration (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made
 */
bool strength_reduce_module(IRModule* module,
                            const StrengthReduceConfig* config,
                            StrengthReduceStats* stats_out);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Check if a value is a power of two constant
 * @return log2 of the value if power of 2, -1 otherwise
 */
int sr_is_power_of_two(IRValue* value);

/**
 * @brief Check if multiplication can be reduced to shift sequence
 * @param constant The constant multiplier
 * @param max_ops Maximum operations allowed
 * @return true if reducible within operation limit
 */
bool sr_can_reduce_multiply(int64_t constant, size_t max_ops);

/**
 * @brief Get the shift amount for a power of 2
 * @return shift amount (log2), or -1 if not power of 2
 */
int sr_get_shift_amount(int64_t value);

// ============================================================================
// Debugging
// ============================================================================

/**
 * @brief Print strength reduction statistics
 */
void strength_reduce_print_stats(const StrengthReduceStats* stats);

#endif /* VJ_STRENGTH_REDUCE_H */
