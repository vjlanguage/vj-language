/**
 * @file constant_fold.c
 * @brief Implementation of Comprehensive Constant Folding Optimization
 *
 * This file implements the constant folding optimization pass for the VJ IR.
 * Constant folding evaluates expressions with compile-time known operands
 * and replaces them with their results.
 */

#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "../utils/vj_alloc.hpp"
#include "vj/constant_fold.hpp"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <limits.h>
#include "vj/constant_fold_impl.hpp"
#include <bit>
#include <cstdint>
#include <limits>
#define const_fold_default_config const_fold_default_config_impl
#define const_fold_aggressive_config const_fold_aggressive_config_impl
#define const_fold_conservative_config const_fold_conservative_config_impl
#define const_fold_function const_fold_function_impl
#define const_fold_module const_fold_module_impl
#define const_fold_iterative const_fold_iterative_impl
#define const_fold_instruction const_fold_instruction_impl
#define const_fold_is_foldable const_fold_is_foldable_impl
#define const_fold_int_binop const_fold_int_binop_impl
#define const_fold_float_binop const_fold_float_binop_impl
#define const_fold_comparison const_fold_comparison_impl
#define const_fold_float_comparison const_fold_float_comparison_impl
#define const_fold_int_unop const_fold_int_unop_impl
#define const_fold_float_unop const_fold_float_unop_impl
#define const_fold_type_conversion const_fold_type_conversion_impl
#define const_fold_itof const_fold_itof_impl
#define const_fold_ftoi const_fold_ftoi_impl
#define const_fold_trunc const_fold_trunc_impl
#define const_fold_extend const_fold_extend_impl
#define const_fold_bitwise const_fold_bitwise_impl
#define const_fold_branch const_fold_branch_impl
#define const_fold_phi const_fold_phi_impl
#define const_fold_get_int const_fold_get_int_impl
#define const_fold_get_uint const_fold_get_uint_impl
#define const_fold_get_float const_fold_get_float_impl
#define const_fold_get_bool const_fold_get_bool_impl
#define const_fold_is_constant const_fold_is_constant_impl
#define const_fold_result_to_value const_fold_result_to_value_impl
#define const_fold_make_int const_fold_make_int_impl
#define const_fold_make_float const_fold_make_float_impl
#define const_fold_make_bool const_fold_make_bool_impl
#define const_fold_replace_uses const_fold_replace_uses_impl
#define const_fold_verify const_fold_verify_impl
#define const_fold_print_stats const_fold_print_stats_impl

namespace vj::codegen {


// ============================================================================
// Configuration Defaults
// ============================================================================

ConstFoldConfig const_fold_default_config(void) {
    ConstFoldConfig cfg{};
    cfg.fold_integer_arithmetic = true;
    cfg.fold_float_arithmetic = true;
    cfg.fold_bitwise_ops = true;
    cfg.fold_comparisons = true;
    cfg.fold_logical_ops = true;
    cfg.fold_type_conversions = true;
    cfg.fold_branches = true;
    cfg.fold_phi_single_value = true;
    cfg.strict_overflow = false;
    cfg.strict_div_by_zero = true;
    cfg.propagate_through_phi = false;
    return cfg;
}

ConstFoldConfig const_fold_aggressive_config(void) {
    ConstFoldConfig cfg{};
    cfg.fold_integer_arithmetic = true;
    cfg.fold_float_arithmetic = true;
    cfg.fold_bitwise_ops = true;
    cfg.fold_comparisons = true;
    cfg.fold_logical_ops = true;
    cfg.fold_type_conversions = true;
    cfg.fold_branches = true;
    cfg.fold_phi_single_value = true;
    cfg.strict_overflow = false;
    cfg.strict_div_by_zero = false;  // Allow folding even with potential div by zero
    cfg.propagate_through_phi = true;
    return cfg;
}

ConstFoldConfig const_fold_conservative_config(void) {
    ConstFoldConfig cfg{};
    cfg.fold_integer_arithmetic = true;
    cfg.fold_float_arithmetic = false;  // Float folding can have precision issues
    cfg.fold_bitwise_ops = true;
    cfg.fold_comparisons = true;
    cfg.fold_logical_ops = true;
    cfg.fold_type_conversions = false;  // Conversions can be tricky
    cfg.fold_branches = false;          // Don't modify control flow
    cfg.fold_phi_single_value = false;
    cfg.strict_overflow = true;
    cfg.strict_div_by_zero = true;
    cfg.propagate_through_phi = false;
    return cfg;
}

// ============================================================================
// Value Extraction Utilities
// ============================================================================

bool const_fold_is_constant(IRValue* value) {
    if (!value) {
        return false;
    }
    return vj::IRValueView{value}.is_constant();
}

bool const_fold_get_int(IRValue* value, int64_t* out) {
    if (!value || !out) {
        return false;
    }
    auto const value_view = vj::IRValueView{value};
    auto const type_view = value_view.type();
    if (!value_view.is_constant()) {
        return false;
    }
    if (!type_view) {
        return false;
    }

    switch (static_cast<IRTypeKind>(type_view.kind())) {
        case IR_TYPE_I1:
        case IR_TYPE_I8:
        case IR_TYPE_I16:
        case IR_TYPE_I32:
        case IR_TYPE_I64:
            *out = value_view.constant_int();
            return true;
        default:
            return false;
    }
}

bool const_fold_get_uint(IRValue* value, uint64_t* out) {
    if (!value || !out) {
        return false;
    }
    auto const value_view = vj::IRValueView{value};
    auto const type_view = value_view.type();
    if (!value_view.is_constant()) {
        return false;
    }
    if (!type_view) {
        return false;
    }

    switch (static_cast<IRTypeKind>(type_view.kind())) {
        case IR_TYPE_I1:
        case IR_TYPE_I8:
        case IR_TYPE_I16:
        case IR_TYPE_I32:
        case IR_TYPE_I64:
            *out = static_cast<uint64_t>(value_view.constant_int());
            return true;
        default:
            return false;
    }
}

bool const_fold_get_float(IRValue* value, double* out) {
    if (!value || !out) {
        return false;
    }
    auto const value_view = vj::IRValueView{value};
    auto const type_view = value_view.type();
    if (!value_view.is_constant()) {
        return false;
    }
    if (!type_view) {
        return false;
    }

    switch (static_cast<IRTypeKind>(type_view.kind())) {
        case IR_TYPE_F32:
        case IR_TYPE_F64:
            *out = value_view.constant_float();
            return true;
        default:
            return false;
    }
}

bool const_fold_get_bool(IRValue* value, bool* out) {
    if (!value || !out) {
        return false;
    }
    auto const value_view = vj::IRValueView{value};
    auto const type_view = value_view.type();
    if (!value_view.is_constant()) {
        return false;
    }
    if (!type_view) {
        return false;
    }

    if (type_view.kind() == vj::IRTypeKindEnum::I1) {
        *out = (value_view.constant_int() != 0);
        return true;
    }

    return false;
}

// ============================================================================
// Value Creation Utilities
// ============================================================================

IRValue* const_fold_result_to_value(const ConstFoldResult* result) {
    if (!result || !result->is_valid) {
        return nullptr;
    }

    switch (result->type) {
        case IR_TYPE_I1:
            return ir_value_create_const_int(result->value.boolean ? 1 : 0, IR_TYPE_I1);
        case IR_TYPE_I8:
        case IR_TYPE_I16:
        case IR_TYPE_I32:
        case IR_TYPE_I64:
            return ir_value_create_const_int(result->value.i64, result->type);
        case IR_TYPE_F32:
            return ir_value_create_const_float(result->value.f32, IR_TYPE_F32);
        case IR_TYPE_F64:
            return ir_value_create_const_float(result->value.f64, IR_TYPE_F64);
        default:
            return nullptr;
    }
}

IRValue* const_fold_make_int(int64_t value, IRTypeKind type) {
    return ir_value_create_const_int(value, type);
}

IRValue* const_fold_make_float(double value, IRTypeKind type) {
    return ir_value_create_const_float(value, type);
}

IRValue* const_fold_make_bool(bool value) {
    return ir_value_create_const_int(value ? 1 : 0, IR_TYPE_I1);
}

// ============================================================================
// Integer Type Helpers
// ============================================================================

static int get_bit_width(IRTypeKind type) {
    switch (type) {
        case IR_TYPE_I1:
            return 1;
        case IR_TYPE_I8:
            return 8;
        case IR_TYPE_I16:
            return 16;
        case IR_TYPE_I32:
            return 32;
        case IR_TYPE_I64:
            return 64;
        default:
            return 0;
    }
}

static int64_t mask_to_width(int64_t value, int bits) {
    if (bits >= 64) {
        return value;
    }
    uint64_t const mask = ((uint64_t)1 << bits) - 1;
    return (int64_t)(((uint64_t)value) & mask);
}

static int64_t wrap_int64(uint64_t value) {
    return std::bit_cast<int64_t>(value);
}

static int64_t wrap_add(int64_t lhs, int64_t rhs) {
    return wrap_int64(std::bit_cast<uint64_t>(lhs) + std::bit_cast<uint64_t>(rhs));
}

static int64_t wrap_sub(int64_t lhs, int64_t rhs) {
    return wrap_int64(std::bit_cast<uint64_t>(lhs) - std::bit_cast<uint64_t>(rhs));
}

static int64_t wrap_mul(int64_t lhs, int64_t rhs) {
    return wrap_int64(std::bit_cast<uint64_t>(lhs) * std::bit_cast<uint64_t>(rhs));
}

static int64_t wrap_neg(int64_t value) {
    return wrap_int64(uint64_t{0} - std::bit_cast<uint64_t>(value));
}

static int64_t sign_extend_from_width(int64_t value, int bits) {
    if (bits <= 0 || bits >= 64) {
        return value;
    }
    uint64_t uval = (uint64_t)value;
    uint64_t const sign_bit = (uint64_t)1 << (bits - 1);
    uint64_t const mask = ((uint64_t)1 << bits) - 1;
    uval &= mask;
    if (uval & sign_bit) {
        // Sign extend by setting all higher bits to 1
        uint64_t const high_mask = ~mask;
        return (int64_t)(uval | high_mask);
    }
    return (int64_t)uval;
}

// ============================================================================
// Integer Binary Operation Folding
// ============================================================================

bool const_fold_int_binop(IROpcode opcode, int64_t lhs, int64_t rhs, IRTypeKind type,
                          ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = type;

    int const bits = get_bit_width(type);
    if (bits == 0) {
        result->is_valid = false;
        return false;
    }

    int64_t r = 0;

    switch (opcode) {
        case IR_ADD:
            r = wrap_add(lhs, rhs);
            break;
        case IR_SUB:
            r = wrap_sub(lhs, rhs);
            break;
        case IR_MUL:
            r = wrap_mul(lhs, rhs);
            break;
        case IR_DIV:
            if (rhs == 0) {
                result->is_valid = false;
                return false;
            }
            r = lhs == std::numeric_limits<int64_t>::min() && rhs == -1
                    ? std::numeric_limits<int64_t>::min()
                    : lhs / rhs;
            break;
        case IR_MOD:
            if (rhs == 0) {
                result->is_valid = false;
                return false;
            }
            r = lhs == std::numeric_limits<int64_t>::min() && rhs == -1 ? 0 : lhs % rhs;
            break;
        default:
            result->is_valid = false;
            return false;
    }

    result->value.i64 = mask_to_width(r, bits);
    return true;
}

// ============================================================================
// Floating-Point Binary Operation Folding
// ============================================================================

bool const_fold_float_binop(IROpcode opcode, double lhs, double rhs, bool is_double,
                            ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = is_double ? IR_TYPE_F64 : IR_TYPE_F32;

    double r = 0.0;

    switch (opcode) {
        case IR_ADD:
            r = lhs + rhs;
            break;
        case IR_SUB:
            r = lhs - rhs;
            break;
        case IR_MUL:
            r = lhs * rhs;
            break;
        case IR_DIV:
            // Note: Floating-point division by zero produces infinity, not an error
            r = lhs / rhs;
            break;
        case IR_MOD:
            r = fmod(lhs, rhs);
            break;
        default:
            result->is_valid = false;
            return false;
    }

    if (is_double) {
        result->value.f64 = r;
    } else {
        result->value.f32 = (float)r;
    }

    return true;
}

// ============================================================================
// Comparison Folding
// ============================================================================

bool const_fold_comparison(IROpcode opcode, int64_t lhs, int64_t rhs, bool is_signed,
                           ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = IR_TYPE_I1;

    bool r = false;

    if (is_signed) {
        switch (opcode) {
            case IR_CMP_EQ:
                r = (lhs == rhs);
                break;
            case IR_CMP_NE:
                r = (lhs != rhs);
                break;
            case IR_CMP_LT:
                r = (lhs < rhs);
                break;
            case IR_CMP_LE:
                r = (lhs <= rhs);
                break;
            case IR_CMP_GT:
                r = (lhs > rhs);
                break;
            case IR_CMP_GE:
                r = (lhs >= rhs);
                break;
            default:
                result->is_valid = false;
                return false;
        }
    } else {
        uint64_t const ulhs = (uint64_t)lhs;
        uint64_t const urhs = (uint64_t)rhs;
        switch (opcode) {
            case IR_CMP_EQ:
                r = (ulhs == urhs);
                break;
            case IR_CMP_NE:
                r = (ulhs != urhs);
                break;
            case IR_CMP_LT:
                r = (ulhs < urhs);
                break;
            case IR_CMP_LE:
                r = (ulhs <= urhs);
                break;
            case IR_CMP_GT:
                r = (ulhs > urhs);
                break;
            case IR_CMP_GE:
                r = (ulhs >= urhs);
                break;
            default:
                result->is_valid = false;
                return false;
        }
    }

    result->value.boolean = r;
    result->value.i64 = r ? 1 : 0;
    return true;
}

bool const_fold_float_comparison(IROpcode opcode, double lhs, double rhs, ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = IR_TYPE_I1;

    bool r = false;

    switch (opcode) {
        case IR_CMP_EQ:
            r = (lhs == rhs);
            break;
        case IR_CMP_NE:
            r = (lhs != rhs);
            break;
        case IR_CMP_LT:
            r = (lhs < rhs);
            break;
        case IR_CMP_LE:
            r = (lhs <= rhs);
            break;
        case IR_CMP_GT:
            r = (lhs > rhs);
            break;
        case IR_CMP_GE:
            r = (lhs >= rhs);
            break;
        default:
            result->is_valid = false;
            return false;
    }

    result->value.boolean = r;
    result->value.i64 = r ? 1 : 0;
    return true;
}

// ============================================================================
// Unary Operation Folding
// ============================================================================

bool const_fold_int_unop(IROpcode opcode, int64_t operand, IRTypeKind type,
                         ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = type;

    int const bits = get_bit_width(type);
    int64_t r = 0;

    switch (opcode) {
        case IR_NEG:
            r = wrap_neg(operand);
            break;
        case IR_NOT:
            r = ~operand;
            break;
        case IR_LOG_NOT:
            result->type = IR_TYPE_I1;
            result->value.boolean = (operand == 0);
            result->value.i64 = (operand == 0) ? 1 : 0;
            return true;
        default:
            result->is_valid = false;
            return false;
    }

    result->value.i64 = mask_to_width(r, bits);
    return true;
}

bool const_fold_float_unop(IROpcode opcode, double operand, bool is_double,
                           ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = is_double ? IR_TYPE_F64 : IR_TYPE_F32;

    double r = 0.0;

    switch (opcode) {
        case IR_NEG:
            r = -operand;
            break;
        default:
            result->is_valid = false;
            return false;
    }

    if (is_double) {
        result->value.f64 = r;
    } else {
        result->value.f32 = (float)r;
    }

    return true;
}

// ============================================================================
// Bitwise Operation Folding
// ============================================================================

bool const_fold_bitwise(IROpcode opcode, uint64_t lhs, uint64_t rhs, int bit_width,
                        ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;

    // Determine result type based on bit width
    switch (bit_width) {
        case 1:
            result->type = IR_TYPE_I1;
            break;
        case 8:
            result->type = IR_TYPE_I8;
            break;
        case 16:
            result->type = IR_TYPE_I16;
            break;
        case 32:
            result->type = IR_TYPE_I32;
            break;
        case 64:
            result->type = IR_TYPE_I64;
            break;
        default:
            result->is_valid = false;
            return false;
    }

    uint64_t r = 0;

    switch (opcode) {
        case IR_AND:
            r = lhs & rhs;
            break;
        case IR_OR:
            r = lhs | rhs;
            break;
        case IR_XOR:
            r = lhs ^ rhs;
            break;
        case IR_SHL:
            if (rhs >= (uint64_t)bit_width) {
                r = 0;  // Shift amount >= bit width results in 0
            } else {
                r = lhs << rhs;
            }
            break;
        case IR_SHR:  // Logical shift right
            if (rhs >= (uint64_t)bit_width) {
                r = 0;
            } else {
                r = lhs >> rhs;
            }
            break;
        case IR_SAR:  // Arithmetic shift right
            if (rhs >= (uint64_t)bit_width) {
                // Sign extend
                int64_t const slhs = sign_extend_from_width((int64_t)lhs, bit_width);
                r = (slhs < 0) ? (uint64_t)-1 : 0;
            } else {
                int64_t const slhs = sign_extend_from_width((int64_t)lhs, bit_width);
                r = (uint64_t)(slhs >> rhs);
            }
            break;
        default:
            result->is_valid = false;
            return false;
    }

    result->value.u64 = r & (bit_width < 64 ? ((1ULL << bit_width) - 1) : ~0ULL);
    result->value.i64 = (int64_t)result->value.u64;
    return true;
}

// ============================================================================
// Type Conversion Folding
// ============================================================================

bool const_fold_itof(int64_t value, bool is_signed, IRTypeKind to_type, ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = to_type;

    double d;
    if (is_signed) {
        d = (double)value;
    } else {
        d = (double)(uint64_t)value;
    }

    if (to_type == IR_TYPE_F32) {
        result->value.f32 = (float)d;
    } else {
        result->value.f64 = d;
    }

    return true;
}

bool const_fold_ftoi(double value, IRTypeKind to_type, ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = to_type;

    // Truncate towards zero
    int64_t const i = (int64_t)value;
    int const bits = get_bit_width(to_type);

    result->value.i64 = mask_to_width(i, bits);
    return true;
}

bool const_fold_trunc(int64_t value, IRTypeKind to_type, ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = to_type;

    int const bits = get_bit_width(to_type);
    result->value.i64 = mask_to_width(value, bits);
    return true;
}

bool const_fold_extend(int64_t value, IRTypeKind from_type, IRTypeKind to_type, bool sign_extend,
                       ConstFoldResult* result) {
    if (!result) {
        return false;
    }

    result->is_valid = true;
    result->type = to_type;

    int const from_bits = get_bit_width(from_type);

    if (sign_extend) {
        result->value.i64 = sign_extend_from_width(value, from_bits);
    } else {
        result->value.i64 = mask_to_width(value, from_bits);
    }

    return true;
}

bool const_fold_type_conversion(IROpcode opcode, const ConstFoldResult* value, IRTypeKind from_type,
                                IRTypeKind to_type, ConstFoldResult* result) {
    if (!value || !result || !value->is_valid) {
        return false;
    }

    switch (opcode) {
        case IR_TRUNC:
            return const_fold_trunc(value->value.i64, to_type, result);

        case IR_ZEXT:
            return const_fold_extend(value->value.i64, from_type, to_type, false, result);

        case IR_SEXT:
            return const_fold_extend(value->value.i64, from_type, to_type, true, result);

        case IR_ITOF:
            return const_fold_itof(value->value.i64, true, to_type, result);

        case IR_FTOI:
            return const_fold_ftoi(value->value.f64, to_type, result);

        case IR_FTOF:
            result->is_valid = true;
            result->type = to_type;
            if (to_type == IR_TYPE_F32) {
                result->value.f32 = (float)value->value.f64;
            } else {
                result->value.f64 = value->value.f64;
            }
            return true;

        case IR_CAST:
            // Generic cast - handle based on types
            if ((from_type >= IR_TYPE_I1 && from_type <= IR_TYPE_I64) &&
                (to_type >= IR_TYPE_I1 && to_type <= IR_TYPE_I64)) {
                // Int to int
                int const from_bits = get_bit_width(from_type);
                int const to_bits = get_bit_width(to_type);

                if (to_bits < from_bits) {
                    return const_fold_trunc(value->value.i64, to_type, result);
                }
                return const_fold_extend(value->value.i64, from_type, to_type, true, result);

            } else if ((from_type >= IR_TYPE_I1 && from_type <= IR_TYPE_I64) &&
                       (to_type == IR_TYPE_F32 || to_type == IR_TYPE_F64)) {
                return const_fold_itof(value->value.i64, true, to_type, result);
            } else if ((from_type == IR_TYPE_F32 || from_type == IR_TYPE_F64) &&
                       (to_type >= IR_TYPE_I1 && to_type <= IR_TYPE_I64)) {
                return const_fold_ftoi(value->value.f64, to_type, result);
            }
            break;

        default:
            break;
    }

    result->is_valid = false;
    return false;
}

// ============================================================================
// Instruction Foldability Check
// ============================================================================

bool const_fold_is_foldable(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    // Check all operands are constants
    auto const inst_view = vj::IRInstructionView{inst};
    for (IRValue* operand : inst_view.operands()) {
        if (!const_fold_is_constant(operand)) {
            return false;
        }
    }

    // Check if this is a foldable opcode
    switch (static_cast<IROpcode>(inst_view.opcode())) {
        // Arithmetic
        case IR_ADD:
        case IR_SUB:
        case IR_MUL:
        case IR_DIV:
        case IR_MOD:
        case IR_NEG:
        // Bitwise
        case IR_AND:
        case IR_OR:
        case IR_XOR:
        case IR_SHL:
        case IR_SHR:
        case IR_SAR:
        case IR_NOT:
        // Comparison
        case IR_CMP_EQ:
        case IR_CMP_NE:
        case IR_CMP_LT:
        case IR_CMP_LE:
        case IR_CMP_GT:
        case IR_CMP_GE:
        // Logical
        case IR_LOG_AND:
        case IR_LOG_OR:
        case IR_LOG_NOT:
        // Conversions
        case IR_CAST:
        case IR_TRUNC:
        case IR_ZEXT:
        case IR_SEXT:
        case IR_ITOF:
        case IR_FTOI:
        case IR_FTOF:
            return true;

        default:
            return false;
    }
}

// ============================================================================
// Single Instruction Folding
// ============================================================================

static bool is_integer_type(IRTypeKind kind) {
    return kind >= IR_TYPE_I1 && kind <= IR_TYPE_I64;
}

static bool is_float_type(IRTypeKind kind) {
    return kind == IR_TYPE_F32 || kind == IR_TYPE_F64;
}

static IRTypeKind value_type_kind(IRValue* value) {
    auto const type = vj::IRValueView{value}.type();
    return type ? static_cast<IRTypeKind>(type.kind()) : IR_TYPE_VOID;
}

bool const_fold_instruction(IRInstruction* inst, const ConstFoldConfig* config, // NOLINT(readability-function-size): opcode dispatch and constant-folding rules form one exhaustive semantic switch.
                            IRValue** result_out) {
    if (!inst || !result_out) {
        return false;
    }

    ConstFoldConfig const cfg = config ? *config : const_fold_default_config();
    *result_out = nullptr;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    IROpcode const opcode = static_cast<IROpcode>(inst_view.opcode());

    // Handle binary operations
    if (operands.size() >= 2 && operands[0] && operands[1]) {
        IRValue* op1 = operands[0];
        IRValue* op2 = operands[1];

        if (!const_fold_is_constant(op1) || !const_fold_is_constant(op2)) {
            return false;
        }

        IRTypeKind const result_type = inst_view.type()
                                           ? static_cast<IRTypeKind>(inst_view.type().kind())
                                           : IR_TYPE_I32;
        ConstFoldResult result{};

        // Integer arithmetic
        if (cfg.fold_integer_arithmetic && is_integer_type(value_type_kind(op1))) {
            int64_t c1;
            int64_t c2;
            if (const_fold_get_int(op1, &c1) && const_fold_get_int(op2, &c2)) {
                switch (opcode) {
                    case IR_ADD:
                    case IR_SUB:
                    case IR_MUL:
                    case IR_DIV:
                    case IR_MOD:
                        if (const_fold_int_binop(opcode, c1, c2, result_type, &result)) {
                            *result_out = const_fold_result_to_value(&result);
                            return *result_out != nullptr;
                        }
                        break;
                    default:
                        break;
                }
            }
        }

        // Float arithmetic
        if (cfg.fold_float_arithmetic && is_float_type(value_type_kind(op1))) {
            double f1;
            double f2;
            if (const_fold_get_float(op1, &f1) && const_fold_get_float(op2, &f2)) {
                bool const is_double = (value_type_kind(op1) == IR_TYPE_F64);
                switch (opcode) {
                    case IR_ADD:
                    case IR_SUB:
                    case IR_MUL:
                    case IR_DIV:
                    case IR_MOD:
                        if (const_fold_float_binop(opcode, f1, f2, is_double, &result)) {
                            *result_out = const_fold_result_to_value(&result);
                            return *result_out != nullptr;
                        }
                        break;
                    default:
                        break;
                }
            }
        }

        // Bitwise operations
        if (cfg.fold_bitwise_ops && is_integer_type(value_type_kind(op1))) {
            uint64_t u1;
            uint64_t u2;
            if (const_fold_get_uint(op1, &u1) && const_fold_get_uint(op2, &u2)) {
                int const bits = get_bit_width(value_type_kind(op1));
                switch (opcode) {
                    case IR_AND:
                    case IR_OR:
                    case IR_XOR:
                    case IR_SHL:
                    case IR_SHR:
                    case IR_SAR:
                        if (const_fold_bitwise(opcode, u1, u2, bits, &result)) {
                            *result_out = const_fold_result_to_value(&result);
                            return *result_out != nullptr;
                        }
                        break;
                    default:
                        break;
                }
            }
        }

        // Comparisons (integer)
        if (cfg.fold_comparisons && is_integer_type(value_type_kind(op1))) {
            int64_t c1;
            int64_t c2;
            if (const_fold_get_int(op1, &c1) && const_fold_get_int(op2, &c2)) {
                switch (opcode) {
                    case IR_CMP_EQ:
                    case IR_CMP_NE:
                    case IR_CMP_LT:
                    case IR_CMP_LE:
                    case IR_CMP_GT:
                    case IR_CMP_GE:
                        if (const_fold_comparison(opcode, c1, c2, true, &result)) {
                            *result_out = const_fold_result_to_value(&result);
                            return *result_out != nullptr;
                        }
                        break;
                    default:
                        break;
                }
            }
        }

        // Comparisons (float)
        if (cfg.fold_comparisons && is_float_type(value_type_kind(op1))) {
            double f1;
            double f2;
            if (const_fold_get_float(op1, &f1) && const_fold_get_float(op2, &f2)) {
                switch (opcode) {
                    case IR_CMP_EQ:
                    case IR_CMP_NE:
                    case IR_CMP_LT:
                    case IR_CMP_LE:
                    case IR_CMP_GT:
                    case IR_CMP_GE:
                        if (const_fold_float_comparison(opcode, f1, f2, &result)) {
                            *result_out = const_fold_result_to_value(&result);
                            return *result_out != nullptr;
                        }
                        break;
                    default:
                        break;
                }
            }
        }

        // Logical operations
        if (cfg.fold_logical_ops) {
            int64_t c1;
            int64_t c2;
            if (const_fold_get_int(op1, &c1) && const_fold_get_int(op2, &c2)) {
                bool const b1 = (c1 != 0);
                bool const b2 = (c2 != 0);
                bool r = false;
                bool handled = false;

                switch (opcode) {
                    case IR_LOG_AND:
                        r = b1 && b2;
                        handled = true;
                        break;
                    case IR_LOG_OR:
                        r = b1 || b2;
                        handled = true;
                        break;
                    default:
                        break;
                }

                if (handled) {
                    *result_out = const_fold_make_bool(r);
                    return true;
                }
            }
        }
    }

    // Handle unary operations
    if (operands.size() == 1 && operands[0]) {
        IRValue* op = operands[0];

        if (!const_fold_is_constant(op)) {
            return false;
        }

        IRTypeKind const result_type = inst_view.type()
                                           ? static_cast<IRTypeKind>(inst_view.type().kind())
                                           : value_type_kind(op);
        ConstFoldResult result{};

        // Integer unary ops
        if (cfg.fold_integer_arithmetic && is_integer_type(value_type_kind(op))) {
            int64_t c;
            if (const_fold_get_int(op, &c)) {
                switch (opcode) {
                    case IR_NEG:
                    case IR_NOT:
                    case IR_LOG_NOT:
                        if (const_fold_int_unop(opcode, c, result_type, &result)) {
                            *result_out = const_fold_result_to_value(&result);
                            return *result_out != nullptr;
                        }
                        break;
                    default:
                        break;
                }
            }
        }

        // Float unary ops
        if (cfg.fold_float_arithmetic && is_float_type(value_type_kind(op))) {
            double f;
            if (const_fold_get_float(op, &f)) {
                bool const is_double = (value_type_kind(op) == IR_TYPE_F64);
                switch (opcode) {
                    case IR_NEG:
                        if (const_fold_float_unop(opcode, f, is_double, &result)) {
                            *result_out = const_fold_result_to_value(&result);
                            return *result_out != nullptr;
                        }
                        break;
                    default:
                        break;
                }
            }
        }

        // Type conversions
        if (cfg.fold_type_conversions) {
            ConstFoldResult input{};
            input.is_valid = true;
            input.type = value_type_kind(op);

            if (is_integer_type(value_type_kind(op))) {
                const_fold_get_int(op, &input.value.i64);
            } else if (is_float_type(value_type_kind(op))) {
                const_fold_get_float(op, &input.value.f64);
            } else {
                input.is_valid = false;
            }

            if (input.is_valid) {
                switch (opcode) {
                    case IR_CAST:
                    case IR_TRUNC:
                    case IR_ZEXT:
                    case IR_SEXT:
                    case IR_ITOF:
                    case IR_FTOI:
                    case IR_FTOF:
                        if (const_fold_type_conversion(opcode, &input, value_type_kind(op),
                                                       result_type, &result)) {
                            *result_out = const_fold_result_to_value(&result);
                            return *result_out != nullptr;
                        }
                        break;
                    default:
                        break;
                }
            }
        }
    }

    return false;
}

// ============================================================================
// Control Flow Folding
// ============================================================================

bool const_fold_branch(IRInstruction* inst, const ConstFoldConfig* config) {
    if (!inst || vj::IRInstructionView{inst}.opcode() != vj::IROpcodeEnum::Branch) {
        return false;
    }
    if (!config || !config->fold_branches) {
        return false;
    }

    // Get the condition
    auto const inst_view = vj::IRInstructionView{inst};
    IRValue* cond = const_cast<IRValue*>(inst_view.branch_condition().raw());
    if (!cond || !const_fold_is_constant(cond)) {
        return false;
    }

    int64_t c;
    if (!const_fold_get_int(cond, &c)) {
        return false;
    }

    // Convert branch to jump.  The bytecode/native emitters consume an IR_JUMP
    // target from operand[0]; retaining only branch.true_block/false_block
    // leaves a target-less jump after constant folding.
    IRBasicBlock* target = const_cast<IRBasicBlock*>(
        (c != 0 ? inst_view.branch_true_block() : inst_view.branch_false_block()).raw());
    if (!target) {
        return false;
    }
    IRValue* target_value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!target_value) {
        return false;
    }
    target_value->kind = IR_VALUE_BASIC_BLOCK;
    target_value->bb.block = target;
    inst->operands[0] = target_value;
    inst->operand_count = 1;
    inst->branch.true_block = target;
    inst->branch.false_block = nullptr;
    inst->branch.condition = nullptr;
    inst->opcode = IR_JUMP;

    if (c != 0) {
        // Take true branch
        return true;
    } else {
        // Take false branch
        return true;
    }
}

bool const_fold_phi(IRInstruction* inst, IRValue** result_out) {
    if (!inst || !result_out || vj::IRInstructionView{inst}.opcode() != vj::IROpcodeEnum::Phi) {
        return false;
    }

    *result_out = nullptr;

    // Check for single incoming value
    auto const phi_values = vj::IRInstructionView{inst}.phi_values();
    if (phi_values.size() == 1 && phi_values[0]) {
        *result_out = phi_values[0];
        return true;
    }

    // Check if all incoming values are the same constant
    if (!phi_values.empty()) {
        IRValue* first = phi_values[0];
        if (!first || !const_fold_is_constant(first)) {
            return false;
        }

        int64_t first_val;
        bool const is_int = const_fold_get_int(first, &first_val);
        double first_float;
        bool const is_float = !is_int && const_fold_get_float(first, &first_float);

        if (!is_int && !is_float) {
            return false;
        }

        for (size_t i = 1; i < phi_values.size(); i++) {
            IRValue* v = phi_values[i];
            if (!v || !const_fold_is_constant(v)) {
                return false;
            }

            if (is_int) {
                int64_t val;
                if (!const_fold_get_int(v, &val)) {
                    return false;
                }
                if (val != first_val) {
                    return false;
                }
            } else {
                double val;
                if (!const_fold_get_float(v, &val)) {
                    return false;
                }
                if (val != first_float) {
                    return false;
                }
            }
        }

        *result_out = first;
        return true;
    }

    return false;
}

// ============================================================================
// Use Replacement
// ============================================================================

size_t const_fold_replace_uses(IRValue* old_value, IRValue* new_value, IRFunction* func) {
    if (!old_value || !new_value || !func) {
        return 0;
    }

    size_t replaced = 0;

    IRBasicBlock const* block = vj::IRFunctionView{func}.first_block().raw();
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            // Replace in operands
            auto const operands = inst_view.operands();
            for (size_t i = 0; i < operands.size(); i++) {
                if (operands[i] == old_value) {
                    inst->operands[i] = new_value;
                    replaced++;
                }
            }

            // Replace in phi values
            if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
                auto const phi_values = inst_view.phi_values();
                for (size_t i = 0; i < phi_values.size(); i++) {
                    if (phi_values[i] == old_value) {
                        inst->phi.values[i] = new_value;
                        replaced++;
                    }
                }
            }

            // Replace in call args
            if (inst_view.opcode() == vj::IROpcodeEnum::Call) {
                auto const call_arguments = inst_view.call_arguments();
                for (size_t i = 0; i < call_arguments.size(); i++) {
                    if (call_arguments[i] == old_value) {
                        inst->call.args[i] = new_value;
                        replaced++;
                    }
                }
            }

            // Replace branch condition
            if (inst_view.opcode() == vj::IROpcodeEnum::Branch) {
                if (inst_view.branch_condition().raw() == old_value) {
                    inst->branch.condition = new_value;
                    replaced++;
                }
            }

            inst = const_cast<IRInstruction*>(inst_view.next().raw());
        }
        block = vj::IRBlockView{block}.next().raw();
    }

    return replaced;
}

// ============================================================================
// Main Folding Pass
// ============================================================================

bool const_fold_function(IRFunction* func, const ConstFoldConfig* config,
                         ConstFoldStats* stats_out) {
    if (!func) {
        return false;
    }

    ConstFoldConfig const cfg = config ? *config : const_fold_default_config();
    ConstFoldStats stats{};
    bool changed = false;

    IRBasicBlock const* block = vj::IRFunctionView{func}.first_block().raw();
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            IRInstruction* next = const_cast<IRInstruction*>(inst_view.next().raw());  // Save next in case we modify

            // Try to fold phi nodes
            if (cfg.fold_phi_single_value && inst_view.opcode() == vj::IROpcodeEnum::Phi) {
                IRValue* folded = nullptr;
                if (const_fold_phi(inst, &folded) && folded) {
                    if (inst_view.result()) {
                        const_fold_replace_uses(const_cast<IRValue*>(inst_view.result().raw()), folded, func);
                        stats.phis_eliminated++;
                        changed = true;
                    }
                }
            }
            // Try to fold branches
            else if (cfg.fold_branches && inst_view.opcode() == vj::IROpcodeEnum::Branch) {
                if (const_fold_branch(inst, &cfg)) {
                    stats.branches_simplified++;
                    changed = true;
                }
            }
            // Try to fold regular instructions
            else {
                IRValue* folded = nullptr;
                if (const_fold_instruction(inst, &cfg, &folded) && folded) {
                    if (inst_view.result()) {
                        size_t const replaced =
                            const_fold_replace_uses(const_cast<IRValue*>(inst_view.result().raw()), folded, func);
                        if (replaced > 0) {
                            ir_module_register_owned_value(func->parent, folded);
                            stats.instructions_folded++;
                            changed = true;
                        } else {
                            vj_heap_free(folded->name);
                            vj_heap_free(folded->type);
                            vj_heap_free(folded);
                        }
                    } else {
                        vj_heap_free(folded->name);
                        vj_heap_free(folded->type);
                        vj_heap_free(folded);
                    }
                }
            }

            inst = next;
        }
        block = vj::IRBlockView{block}.next().raw();
    }

    if (stats_out) {
        *stats_out = stats;
    }

    return changed;
}

bool const_fold_module(IRModule* module, const ConstFoldConfig* config, ConstFoldStats* stats_out) {
    if (!module) {
        return false;
    }

    ConstFoldStats total_stats{};
    bool changed = false;

    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        ConstFoldStats func_stats{};
        if (const_fold_function(func, config, &func_stats)) {
            changed = true;
            total_stats.instructions_folded += func_stats.instructions_folded;
            total_stats.branches_simplified += func_stats.branches_simplified;
            total_stats.phis_eliminated += func_stats.phis_eliminated;
            total_stats.dead_blocks_found += func_stats.dead_blocks_found;
            total_stats.constants_propagated += func_stats.constants_propagated;
            total_stats.type_conversions_folded += func_stats.type_conversions_folded;
        }
        func = const_cast<IRFunction*>(vj::IRFunctionView{func}.next().raw());
    }

    if (stats_out) {
        *stats_out = total_stats;
    }

    return changed;
}

size_t const_fold_iterative(IRFunction* func, const ConstFoldConfig* config,
                            size_t max_iterations) {
    if (!func) {
        return 0;
    }

    size_t iteration = 0;
    bool changed = true;

    while (changed && iteration < max_iterations) {
        changed = const_fold_function(func, config, nullptr);
        iteration++;
    }

    return iteration;
}

// ============================================================================
// Verification
// ============================================================================

bool const_fold_verify(IROpcode opcode, const ConstFoldResult* operands, size_t operand_count,
                       const ConstFoldResult* expected) {
    if (!operands || !expected) {
        return false;
    }

    ConstFoldResult result{};
    bool success = false;

    if (operand_count == 2) {
        // Binary operation
        if (is_integer_type(operands[0].type)) {
            success = const_fold_int_binop(opcode, operands[0].value.i64, operands[1].value.i64,
                                           expected->type, &result);
        } else if (is_float_type(operands[0].type)) {
            success = const_fold_float_binop(opcode, operands[0].value.f64, operands[1].value.f64,
                                             operands[0].type == IR_TYPE_F64, &result);
        }
    } else if (operand_count == 1) {
        // Unary operation
        if (is_integer_type(operands[0].type)) {
            success = const_fold_int_unop(opcode, operands[0].value.i64, expected->type, &result);
        } else if (is_float_type(operands[0].type)) {
            success = const_fold_float_unop(opcode, operands[0].value.f64,
                                            operands[0].type == IR_TYPE_F64, &result);
        }
    }

    if (!success || !result.is_valid) {
        return false;
    }

    // Compare results
    if (result.type != expected->type) {
        return false;
    }

    if (is_integer_type(result.type)) {
        return result.value.i64 == expected->value.i64;
    }
    if (is_float_type(result.type)) {
        // Allow small epsilon for float comparison
        double const diff = fabs(result.value.f64 - expected->value.f64);
        return diff < 1e-10;
    }

    return false;
}

// ============================================================================
// Debug Output
// ============================================================================

void const_fold_print_stats(const ConstFoldStats* stats) {
    if (!stats) {
        return;
    }

    printf("Constant Folding Statistics:\n");
    printf("  Instructions folded:      %zu\n", stats->instructions_folded);
    printf("  Branches simplified:      %zu\n", stats->branches_simplified);
    printf("  Phi nodes eliminated:     %zu\n", stats->phis_eliminated);
    printf("  Dead blocks found:        %zu\n", stats->dead_blocks_found);
    printf("  Constants propagated:     %zu\n", stats->constants_propagated);
    printf("  Type conversions folded:  %zu\n", stats->type_conversions_folded);
}

} // namespace vj::codegen
