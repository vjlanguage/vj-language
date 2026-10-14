/**
 * @file algebraic.h
 * @brief Algebraic Simplifications for IR
 * 
 * Implements algebraic identity simplifications to reduce instruction count:
 * - Identity operations (x + 0, x * 1, x | 0, x & -1, etc.)
 * - Zero operations (x * 0, x & 0, x - x, etc.)
 * - Strength reductions (x * 2 -> x << 1, x / 2 -> x >> 1, etc.)
 * - Boolean simplifications (x | x, x & x, !(!x), etc.)
 * - Constant folding for simple cases
 */

#ifndef VJ_ALGEBRAIC_HPP
#define VJ_ALGEBRAIC_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Configuration
// ============================================================================

/**
 * @brief Configuration for algebraic simplifications
 */
struct AlgebraicConfig {
    bool enable_identity;        /**< Enable identity simplifications (x+0, x*1) */
    bool enable_zero;            /**< Enable zero simplifications (x*0, x&0) */
    bool enable_strength;        /**< Enable strength reductions (x*2 -> x<<1) */
    bool enable_boolean;         /**< Enable boolean simplifications */
    bool enable_comparison;      /**< Enable comparison simplifications */
    size_t max_iterations;       /**< Maximum simplification iterations */
};

/**
 * @brief Statistics from algebraic simplifications
 */
struct AlgebraicStats {
    size_t identity_simplified;   /**< Identity operations simplified */
    size_t zero_simplified;       /**< Zero operations simplified */
    size_t strength_reduced;      /**< Strength reductions applied */
    size_t boolean_simplified;    /**< Boolean operations simplified */
    size_t comparison_simplified; /**< Comparison operations simplified */
    size_t total_simplified;      /**< Total simplifications */
    size_t iterations_used;       /**< Iterations used */
};

/**
 * @brief Get default configuration
 */
AlgebraicConfig algebraic_default_config(void);

/**
 * @brief Get aggressive configuration (all simplifications enabled)
 */
AlgebraicConfig algebraic_aggressive_config(void);

// ============================================================================
// Simplification Categories
// ============================================================================

/**
 * @brief Simplification result
 */
struct SimplifyResult {
    bool simplified;        /**< Whether simplification was applied */
    IRValue* replacement;   /**< Replacement value (may be NULL for removal) */
};

/**
 * @brief Try to simplify an addition
 * 
 * Patterns:
 *   x + 0 -> x
 *   0 + x -> x
 *   x + (-x) -> 0
 */
SimplifyResult simplify_add(IRInstruction* inst);

/**
 * @brief Try to simplify a subtraction
 * 
 * Patterns:
 *   x - 0 -> x
 *   x - x -> 0
 *   0 - x -> -x
 */
SimplifyResult simplify_sub(IRInstruction* inst);

/**
 * @brief Try to simplify a multiplication
 * 
 * Patterns:
 *   x * 0 -> 0
 *   x * 1 -> x
 *   x * 2 -> x + x or x << 1
 *   x * power_of_2 -> x << log2(n)
 *   x * -1 -> -x
 */
SimplifyResult simplify_mul(IRInstruction* inst);

/**
 * @brief Try to simplify a division
 * 
 * Patterns:
 *   x / 1 -> x
 *   0 / x -> 0
 *   x / x -> 1 (if x != 0)
 *   x / power_of_2 -> x >> log2(n) (unsigned)
 */
SimplifyResult simplify_div(IRInstruction* inst);

/**
 * @brief Try to simplify a modulo
 * 
 * Patterns:
 *   x % 1 -> 0
 *   0 % x -> 0
 *   x % power_of_2 -> x & (n-1) (unsigned)
 */
SimplifyResult simplify_mod(IRInstruction* inst);

/**
 * @brief Try to simplify a bitwise AND
 * 
 * Patterns:
 *   x & 0 -> 0
 *   x & -1 -> x
 *   x & x -> x
 */
SimplifyResult simplify_and(IRInstruction* inst);

/**
 * @brief Try to simplify a bitwise OR
 * 
 * Patterns:
 *   x | 0 -> x
 *   x | -1 -> -1
 *   x | x -> x
 */
SimplifyResult simplify_or(IRInstruction* inst);

/**
 * @brief Try to simplify a bitwise XOR
 * 
 * Patterns:
 *   x ^ 0 -> x
 *   x ^ x -> 0
 */
SimplifyResult simplify_xor(IRInstruction* inst);

/**
 * @brief Try to simplify a shift left
 * 
 * Patterns:
 *   x << 0 -> x
 *   0 << n -> 0
 */
SimplifyResult simplify_shl(IRInstruction* inst);

/**
 * @brief Try to simplify a shift right
 * 
 * Patterns:
 *   x >> 0 -> x
 *   0 >> n -> 0
 */
SimplifyResult simplify_shr(IRInstruction* inst);

/**
 * @brief Try to simplify a negation
 * 
 * Patterns:
 *   -0 -> 0
 *   -(-x) -> x
 */
SimplifyResult simplify_neg(IRInstruction* inst);

/**
 * @brief Try to simplify a logical NOT
 * 
 * Patterns:
 *   !(!x) -> x (for boolean)
 *   !true -> false
 *   !false -> true
 */
SimplifyResult simplify_not(IRInstruction* inst);

/**
 * @brief Try to simplify a comparison
 * 
 * Patterns:
 *   x == x -> true
 *   x != x -> false
 *   x < x -> false
 *   x <= x -> true
 *   x > x -> false
 *   x >= x -> true
 */
SimplifyResult simplify_cmp(IRInstruction* inst);

// ============================================================================
// Main API
// ============================================================================

/**
 * @brief Try to simplify a single instruction
 * 
 * @param inst Instruction to simplify
 * @param config Configuration options
 * @return SimplifyResult with replacement if simplified
 */
SimplifyResult algebraic_simplify_inst(IRInstruction* inst,
                                       const AlgebraicConfig* config);

/**
 * @brief Apply algebraic simplifications to a basic block
 * 
 * @param block Basic block to simplify
 * @param config Configuration (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made
 */
bool algebraic_simplify_block(IRBasicBlock* block,
                              const AlgebraicConfig* config,
                              AlgebraicStats* stats_out);

/**
 * @brief Apply algebraic simplifications to a function
 * 
 * @param func Function to simplify
 * @param config Configuration (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made
 */
bool algebraic_simplify_function(IRFunction* func,
                                 const AlgebraicConfig* config,
                                 AlgebraicStats* stats_out);

/**
 * @brief Apply algebraic simplifications to a module
 * 
 * @param module Module to simplify
 * @param config Configuration (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made
 */
bool algebraic_simplify_module(IRModule* module,
                               const AlgebraicConfig* config,
                               AlgebraicStats* stats_out);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Check if a value is a constant zero
 */
bool is_constant_zero(IRValue* value);

/**
 * @brief Check if a value is a constant one
 */
bool is_constant_one(IRValue* value);

/**
 * @brief Check if a value is a constant all-ones (-1 for signed)
 */
bool is_constant_all_ones(IRValue* value);

/**
 * @brief Check if a value is a power of two constant
 * @return log2 of the value if power of 2, -1 otherwise
 */
int is_power_of_two(IRValue* value);

/**
 * @brief Create a constant zero value for a given type
 */
IRValue* create_zero(IRType* type);

/**
 * @brief Create a constant one value for a given type
 */
IRValue* create_one(IRType* type);

// ============================================================================
// Debugging
// ============================================================================

/**
 * @brief Print simplification statistics
 */
void algebraic_print_stats(const AlgebraicStats* stats);


#endif /* VJ_ALGEBRAIC_H */
