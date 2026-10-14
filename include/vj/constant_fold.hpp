/**
 * @file constant_fold.h
 * @brief Comprehensive Constant Folding Optimization
 *
 * This module provides a standalone constant folding optimization pass that
 * evaluates compile-time computable expressions and replaces them with their
 * results. It supports:
 *
 * - Integer arithmetic (all sizes: i8, i16, i32, i64)
 * - Floating-point arithmetic (f32, f64)
 * - Bitwise operations
 * - Comparison operations
 * - Logical operations
 * - Type conversions
 * - Conditional branch simplification
 * - Array/struct constant element access
 *
 * The pass integrates with the existing IR infrastructure and can be used
 * as part of an optimization pipeline or standalone.
 */

#ifndef VJ_CONSTANT_FOLD_HPP
#define VJ_CONSTANT_FOLD_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Constant Folding Configuration
// ============================================================================

/**
 * Configuration options for constant folding behavior.
 */
struct ConstFoldConfig {
    bool fold_integer_arithmetic;     // Fold integer add, sub, mul, div, mod
    bool fold_float_arithmetic;       // Fold floating-point operations
    bool fold_bitwise_ops;            // Fold and, or, xor, shifts
    bool fold_comparisons;            // Fold comparison operations
    bool fold_logical_ops;            // Fold logical and, or, not
    bool fold_type_conversions;       // Fold type casts and conversions
    bool fold_branches;               // Simplify constant conditional branches
    bool fold_phi_single_value;       // Fold phi with single incoming value
    bool strict_overflow;             // Treat integer overflow as undefined
    bool strict_div_by_zero;          // Halt on divide by zero
    bool propagate_through_phi;       // Propagate constants through phi nodes
};

/**
 * Statistics collected during constant folding.
 */
struct ConstFoldStats {
    size_t instructions_folded;       // Number of instructions replaced
    size_t branches_simplified;       // Branches converted to jumps
    size_t phis_eliminated;           // Phi nodes with constant result
    size_t dead_blocks_found;         // Blocks that became unreachable
    size_t constants_propagated;      // Values replaced with constants
    size_t type_conversions_folded;   // Type casts evaluated at compile time
};

/**
 * Result of evaluating a constant expression.
 */
struct ConstFoldResult {
    bool is_valid;                    // Whether the result is valid
    IRTypeKind type;                  // Type of the result
    union {
        int64_t i64;                  // Integer value (any size)
        uint64_t u64;                 // Unsigned integer value
        float f32;                    // 32-bit float
        double f64;                   // 64-bit float
        bool boolean;                 // Boolean result
    } value;
};

// ============================================================================
// Default Configuration
// ============================================================================

/**
 * Get default configuration with all folding enabled.
 */
ConstFoldConfig const_fold_default_config(void);

/**
 * Get aggressive configuration for maximum folding.
 */
ConstFoldConfig const_fold_aggressive_config(void);

/**
 * Get conservative configuration for safe folding only.
 */
ConstFoldConfig const_fold_conservative_config(void);

// ============================================================================
// Main Constant Folding API
// ============================================================================

/**
 * Run constant folding on a function.
 *
 * This is the main entry point for constant folding. It iterates through
 * all instructions in the function, evaluating constant expressions and
 * replacing them with their results.
 *
 * @param func The function to optimize
 * @param config Configuration options (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made, false otherwise
 */
bool const_fold_function(IRFunction* func, const ConstFoldConfig* config,
                         ConstFoldStats* stats_out);

/**
 * Run constant folding on an entire module.
 *
 * @param module The module to optimize
 * @param config Configuration options (NULL for defaults)
 * @param stats_out Optional statistics output
 * @return true if any changes were made, false otherwise
 */
bool const_fold_module(IRModule* module, const ConstFoldConfig* config,
                       ConstFoldStats* stats_out);

/**
 * Run constant folding iteratively until no more changes.
 *
 * Some constant folding opportunities are exposed by previous folds,
 * so running multiple iterations can find more optimizations.
 *
 * @param func The function to optimize
 * @param config Configuration options
 * @param max_iterations Maximum number of iterations
 * @return Number of iterations performed
 */
size_t const_fold_iterative(IRFunction* func, const ConstFoldConfig* config,
                            size_t max_iterations);

// ============================================================================
// Instruction-Level Folding
// ============================================================================

/**
 * Try to fold a single instruction.
 *
 * If the instruction can be folded to a constant, this returns the
 * constant value. The caller is responsible for replacing uses.
 *
 * @param inst The instruction to try to fold
 * @param config Configuration options
 * @param result_out Output for the constant result
 * @return true if folding succeeded, false otherwise
 */
bool const_fold_instruction(IRInstruction* inst, const ConstFoldConfig* config,
                            IRValue** result_out);

/**
 * Check if an instruction can be folded (all operands are constant).
 *
 * @param inst The instruction to check
 * @return true if all operands are constants
 */
bool const_fold_is_foldable(IRInstruction* inst);

// ============================================================================
// Binary Operation Folding
// ============================================================================

/**
 * Fold a binary arithmetic operation with integer operands.
 *
 * @param opcode The operation (IR_ADD, IR_SUB, etc.)
 * @param lhs Left operand value
 * @param rhs Right operand value
 * @param type The result type
 * @param result Output for the folded result
 * @return true if folding succeeded
 */
bool const_fold_int_binop(IROpcode opcode, int64_t lhs, int64_t rhs,
                          IRTypeKind type, ConstFoldResult* result);

/**
 * Fold a binary arithmetic operation with floating-point operands.
 *
 * @param opcode The operation
 * @param lhs Left operand value
 * @param rhs Right operand value
 * @param is_double true for f64, false for f32
 * @param result Output for the folded result
 * @return true if folding succeeded
 */
bool const_fold_float_binop(IROpcode opcode, double lhs, double rhs,
                            bool is_double, ConstFoldResult* result);

/**
 * Fold a comparison operation.
 *
 * @param opcode The comparison (IR_CMP_EQ, IR_CMP_LT, etc.)
 * @param lhs Left operand
 * @param rhs Right operand
 * @param is_signed Whether to use signed comparison
 * @param result Output for the boolean result
 * @return true if folding succeeded
 */
bool const_fold_comparison(IROpcode opcode, int64_t lhs, int64_t rhs,
                           bool is_signed, ConstFoldResult* result);

/**
 * Fold a floating-point comparison operation.
 *
 * @param opcode The comparison
 * @param lhs Left operand
 * @param rhs Right operand
 * @param result Output for the boolean result
 * @return true if folding succeeded
 */
bool const_fold_float_comparison(IROpcode opcode, double lhs, double rhs,
                                 ConstFoldResult* result);

// ============================================================================
// Unary Operation Folding
// ============================================================================

/**
 * Fold a unary operation on an integer.
 *
 * @param opcode The operation (IR_NEG, IR_NOT, etc.)
 * @param operand The operand value
 * @param type The result type
 * @param result Output for the folded result
 * @return true if folding succeeded
 */
bool const_fold_int_unop(IROpcode opcode, int64_t operand, IRTypeKind type,
                         ConstFoldResult* result);

/**
 * Fold a unary operation on a float.
 *
 * @param opcode The operation
 * @param operand The operand value
 * @param is_double true for f64, false for f32
 * @param result Output for the folded result
 * @return true if folding succeeded
 */
bool const_fold_float_unop(IROpcode opcode, double operand, bool is_double,
                           ConstFoldResult* result);

// ============================================================================
// Type Conversion Folding
// ============================================================================

/**
 * Fold a type conversion at compile time.
 *
 * @param opcode The conversion opcode (IR_CAST, IR_TRUNC, etc.)
 * @param value The constant value to convert
 * @param from_type Source type
 * @param to_type Destination type
 * @param result Output for the converted value
 * @return true if conversion succeeded
 */
bool const_fold_type_conversion(IROpcode opcode, const ConstFoldResult* value,
                                IRTypeKind from_type, IRTypeKind to_type,
                                ConstFoldResult* result);

/**
 * Fold integer to float conversion.
 */
bool const_fold_itof(int64_t value, bool is_signed, IRTypeKind to_type,
                     ConstFoldResult* result);

/**
 * Fold float to integer conversion.
 */
bool const_fold_ftoi(double value, IRTypeKind to_type, ConstFoldResult* result);

/**
 * Fold integer truncation.
 */
bool const_fold_trunc(int64_t value, IRTypeKind to_type, ConstFoldResult* result);

/**
 * Fold integer extension (zero or sign).
 */
bool const_fold_extend(int64_t value, IRTypeKind from_type, IRTypeKind to_type,
                       bool sign_extend, ConstFoldResult* result);

// ============================================================================
// Bitwise Operation Folding
// ============================================================================

/**
 * Fold a bitwise operation.
 *
 * @param opcode The operation (IR_AND, IR_OR, IR_XOR, IR_SHL, IR_SHR, IR_SAR)
 * @param lhs Left operand
 * @param rhs Right operand
 * @param bit_width Bit width for masking (8, 16, 32, 64)
 * @param result Output for the result
 * @return true if folding succeeded
 */
bool const_fold_bitwise(IROpcode opcode, uint64_t lhs, uint64_t rhs,
                        int bit_width, ConstFoldResult* result);

// ============================================================================
// Control Flow Folding
// ============================================================================

/**
 * Try to simplify a conditional branch with constant condition.
 *
 * If the branch condition is a known constant, this converts the branch
 * to an unconditional jump to the appropriate target.
 *
 * @param inst The branch instruction
 * @param config Configuration options
 * @return true if the branch was simplified
 */
bool const_fold_branch(IRInstruction* inst, const ConstFoldConfig* config);

/**
 * Try to fold a phi node to a constant.
 *
 * If all incoming values to a phi are the same constant, or if there's
 * only one incoming value, the phi can be replaced with that value.
 *
 * @param inst The phi instruction
 * @param result_out Output for the constant value
 * @return true if the phi can be folded
 */
bool const_fold_phi(IRInstruction* inst, IRValue** result_out);

// ============================================================================
// Value Extraction Utilities
// ============================================================================

/**
 * Extract an integer constant from an IR value.
 *
 * @param value The IR value
 * @param out Output for the integer value
 * @return true if the value is an integer constant
 */
bool const_fold_get_int(IRValue* value, int64_t* out);

/**
 * Extract an unsigned integer constant from an IR value.
 *
 * @param value The IR value
 * @param out Output for the unsigned value
 * @return true if the value is an integer constant
 */
bool const_fold_get_uint(IRValue* value, uint64_t* out);

/**
 * Extract a floating-point constant from an IR value.
 *
 * @param value The IR value
 * @param out Output for the float value
 * @return true if the value is a float constant
 */
bool const_fold_get_float(IRValue* value, double* out);

/**
 * Extract a boolean constant from an IR value.
 *
 * @param value The IR value
 * @param out Output for the boolean value
 * @return true if the value is a boolean constant
 */
bool const_fold_get_bool(IRValue* value, bool* out);

/**
 * Check if a value is a known constant.
 *
 * @param value The IR value to check
 * @return true if the value is a compile-time constant
 */
bool const_fold_is_constant(IRValue* value);

// ============================================================================
// Value Creation Utilities
// ============================================================================

/**
 * Create an IR value from a fold result.
 *
 * @param result The folded constant result
 * @return A new IRValue representing the constant
 */
IRValue* const_fold_result_to_value(const ConstFoldResult* result);

/**
 * Create a constant integer IR value.
 */
IRValue* const_fold_make_int(int64_t value, IRTypeKind type);

/**
 * Create a constant float IR value.
 */
IRValue* const_fold_make_float(double value, IRTypeKind type);

/**
 * Create a constant boolean IR value.
 */
IRValue* const_fold_make_bool(bool value);

// ============================================================================
// Use Replacement Utilities
// ============================================================================

/**
 * Replace all uses of a value with a constant.
 *
 * @param old_value The value to replace
 * @param new_value The constant replacement
 * @param func The function scope
 * @return Number of uses replaced
 */
size_t const_fold_replace_uses(IRValue* old_value, IRValue* new_value,
                               IRFunction* func);

// ============================================================================
// Debug and Verification
// ============================================================================

/**
 * Verify that constant folding produces correct results.
 * Used for testing the implementation.
 *
 * @param opcode Operation to verify
 * @param operands Array of constant operands
 * @param operand_count Number of operands
 * @param expected Expected result
 * @return true if folding produces expected result
 */
bool const_fold_verify(IROpcode opcode, const ConstFoldResult* operands,
                       size_t operand_count, const ConstFoldResult* expected);

/**
 * Print statistics about constant folding.
 */
void const_fold_print_stats(const ConstFoldStats* stats);

#endif // VJ_CONSTANT_FOLD_H
