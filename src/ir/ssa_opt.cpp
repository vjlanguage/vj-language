
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/ssa_opt.hpp"

#include "vj/ssa_opt_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include <bit>
#include <cstdint>
#include <limits>

#define ssa_opt_run_pass ssa_opt_run_pass_impl
#define ssa_opt_run_pipeline ssa_opt_run_pipeline_impl
#define ssa_opt_run_pipeline_iterative ssa_opt_run_pipeline_iterative_impl
#define ssa_opt_constant_propagation ssa_opt_constant_propagation_impl
#define ssa_opt_is_constant ssa_opt_is_constant_impl
#define ssa_opt_dead_code_elimination ssa_opt_dead_code_elimination_impl
#define ssa_opt_is_live ssa_opt_is_live_impl
#define ssa_opt_get_value_uses ssa_opt_get_value_uses_impl
#define ssa_opt_copy_propagation ssa_opt_copy_propagation_impl
#define ssa_opt_is_copy ssa_opt_is_copy_impl
#define ssa_opt_merge_values ssa_opt_merge_values_impl
#define ssa_opt_algebraic_simplification ssa_opt_algebraic_simplification_impl
#define ssa_opt_can_simplify_binop ssa_opt_can_simplify_binop_impl
#define ssa_opt_constant_folding ssa_opt_constant_folding_impl
#define ssa_opt_fold_binop ssa_opt_fold_binop_impl
#define ssa_opt_fold_unop ssa_opt_fold_unop_impl
#define ssa_opt_common_subexpression_elimination ssa_opt_common_subexpression_elimination_impl
#define ssa_opt_compute_expr_signature ssa_opt_compute_expr_signature_impl
#define ssa_opt_has_side_effects ssa_opt_has_side_effects_impl
#define ssa_opt_values_equal ssa_opt_values_equal_impl
#define ssa_opt_is_constant_value ssa_opt_is_constant_value_impl
#define ssa_opt_get_const_int ssa_opt_get_const_int_impl
#define ssa_opt_replace_all_uses ssa_opt_replace_all_uses_impl
#define ssa_opt_remove_instruction ssa_opt_remove_instruction_impl
#define ssa_opt_invalidate_instruction ssa_opt_invalidate_instruction_impl
#define ssa_opt_print_stats ssa_opt_print_stats_impl
#define ssa_opt_print_value_info ssa_opt_print_value_info_impl
#define ssa_opt_verify_after_optimization ssa_opt_verify_after_optimization_impl

namespace vj::ir {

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

static int64_t shift_left(int64_t value, int64_t count) {
    const uint32_t shift = static_cast<uint32_t>(std::bit_cast<uint64_t>(count) & 63U);
    return wrap_int64(std::bit_cast<uint64_t>(value) << shift);
}

static int64_t shift_right_arithmetic(int64_t value, int64_t count) {
    const uint32_t shift = static_cast<uint32_t>(std::bit_cast<uint64_t>(count) & 63U);
    if (shift == 0) {
        return value;
    }
    uint64_t result = std::bit_cast<uint64_t>(value) >> shift;
    if (value < 0) {
        result |= (~uint64_t{0}) << (64U - shift);
    }
    return wrap_int64(result);
}


// ============================================================================
// Pass Manager Implementation
// ============================================================================

bool ssa_opt_run_pass(IRFunction* func, OptimizationPass* pass) {
    if (!func || !pass) {
        return false;
    }
    return pass(func);
}

bool ssa_opt_run_pipeline(IRFunction* func, OptimizationConfig config, OptPassStats* stats_out) {
    if (!func) {
        return false;
    }

    size_t total_transformations = 0;

    if (config.run_constant_propagation) {
        if (ssa_opt_constant_propagation(func)) {
            total_transformations++;
        }
    }

    if (config.run_dead_code_elimination) {
        if (ssa_opt_dead_code_elimination(func)) {
            total_transformations++;
        }
    }

    if (config.run_copy_propagation) {
        if (ssa_opt_copy_propagation(func)) {
            total_transformations++;
        }
    }

    if (config.run_algebraic_simplification) {
        if (ssa_opt_algebraic_simplification(func)) {
            total_transformations++;
        }
    }

    if (config.run_constant_folding) {
        if (ssa_opt_constant_folding(func)) {
            total_transformations++;
        }
    }

    if (stats_out && config.collect_stats) {
        stats_out->transformations_applied = total_transformations;
    }

    return true;
}

size_t ssa_opt_run_pipeline_iterative(IRFunction* func, OptimizationConfig config,
                                      size_t max_iterations) {
    if (!func) {
        return 0;
    }

    size_t iteration = 0;
    bool changed = true;

    while (changed && iteration < max_iterations) {
        changed = false;

        if (config.run_constant_propagation) {
            if (ssa_opt_constant_propagation(func)) {
                changed = true;
            }
        }

        if (config.run_dead_code_elimination) {
            if (ssa_opt_dead_code_elimination(func)) {
                changed = true;
            }
        }

        if (config.run_copy_propagation) {
            if (ssa_opt_copy_propagation(func)) {
                changed = true;
            }
        }

        if (config.run_algebraic_simplification) {
            if (ssa_opt_algebraic_simplification(func)) {
                changed = true;
            }
        }

        if (config.run_constant_folding) {
            if (ssa_opt_constant_folding(func)) {
                changed = true;
            }
        }

        iteration++;
    }

    return iteration;
}

// ============================================================================
// Constant Propagation
// ============================================================================

bool ssa_opt_is_constant(IRValue* value, ConstantInfo* info_out) {
    if (!value || !info_out) {
        return false;
    }

    auto const value_view = vj::IRValueView{value};
    if (value_view.is_constant()) {
        auto const type_view = value_view.type();
        if (!type_view) {
            return false;
        }
        info_out->value = value;
        info_out->is_constant = true;

        // Extract constant value based on type
        switch (type_view.kind()) {
            case vj::IRTypeKindEnum::I1:
            case vj::IRTypeKindEnum::I8:
            case vj::IRTypeKindEnum::I16:
            case vj::IRTypeKindEnum::I32:
            case vj::IRTypeKindEnum::I64:
                info_out->constant_value.i = value_view.constant_int();
                break;
            case vj::IRTypeKindEnum::F32:
            case vj::IRTypeKindEnum::F64:
                info_out->constant_value.f = value_view.constant_float();
                break;
            default:
                return false;
        }

        return true;
    }

    return false;
}

bool ssa_opt_constant_propagation(IRFunction* func) {
    if (!func) {
        return false;
    }

    bool const changed = false;

    // Scan all instructions and replace uses with constants where possible
    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            // Check operands and replace with constants if possible
            auto const inst_view = vj::IRInstructionView{inst};
            for (IRValue* operand : inst_view.operands()) {
                if (operand) {
                    ConstantInfo info;
                    if (ssa_opt_is_constant(operand, &info)) {
                        // Value is already a constant, nothing to do
                        // (in SSA form, constants are already propagated)
                    }
                }
            }

            inst = inst->next;
        }
        block = block->next;
    }

    return changed;
}

// ============================================================================
// Dead Code Elimination
// ============================================================================

bool ssa_opt_has_side_effects(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    switch (inst->opcode) {
        // Memory operations have side effects
        case IR_LOAD:
        case IR_STORE:
        case IR_ALLOCA:
        case IR_GEP:

        // Control flow has side effects
        case IR_JUMP:
        case IR_BRANCH:
        case IR_RET:
        case IR_RET_VOID:

        // Function calls have side effects
        case IR_CALL:
        case IR_CALL_INTERFACE:
        case IR_INTERFACE_WRAP:

        // Debug/meta have side effects
        case IR_DEBUG_LOC:
        case IR_COMMENT:

        // Array/string/struct operations may have side effects
        case IR_ARRAY_SET:
        case IR_STRING_NEW:
        case IR_STRING_CONCAT:
        case IR_STRUCT_SET:
            return true;

        default:
            return false;
    }
}

bool ssa_opt_is_live(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    // Instructions with side effects are always live
    if (ssa_opt_has_side_effects(inst)) {
        return true;
    }

    // Instructions with no result are live
    if (!inst->result) {
        return true;
    }

    // Check if result is used
    if (inst->parent) {
        IRBasicBlock const* block = inst->parent;
        IRFunction* func = block->parent;

        IRInstruction* uses[256];
        size_t const use_count = ssa_opt_get_value_uses(inst->result, func, uses, 256);

        return use_count > 0;
    }

    return false;
}

size_t ssa_opt_get_value_uses(IRValue* value, IRFunction* func, IRInstruction** uses_out,
                              size_t max_uses) {
    if (!value || !func || !uses_out) {
        return 0;
    }

    size_t count = 0;

    IRBasicBlock const* block = func->first_block;
    while (block && count < max_uses) {
        IRInstruction* inst = block->first_inst;
        while (inst && count < max_uses) {
            // Check all operands
            auto const inst_view = vj::IRInstructionView{inst};
            for (IRValue* operand : inst_view.operands()) {
                if (operand == value) {
                    uses_out[count++] = inst;
                    break;  // Count each instruction only once
                }
            }

            // Check phi function operands
            if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
                for (IRValue* incoming : inst_view.phi_values()) {
                    if (incoming == value) {
                        uses_out[count++] = inst;
                        break;
                    }
                }
            }

            inst = inst->next;
        }
        block = block->next;
    }

    return count;
}

bool ssa_opt_dead_code_elimination(IRFunction* func) {
    if (!func) {
        return false;
    }

    bool changed = false;

    // Scan all blocks and remove dead instructions
    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction* inst = block->first_inst;
        IRInstruction* next = nullptr;

        while (inst) {
            next = inst->next;

            if (!ssa_opt_is_live(inst)) {
                // Remove dead instruction
                if (ssa_opt_remove_instruction(inst)) {
                    changed = true;
                }
            }

            inst = next;
        }

        block = block->next;
    }

    return changed;
}

// ============================================================================
// Copy Propagation
// ============================================================================

bool ssa_opt_is_copy(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    if (inst->opcode != IR_COPY) {
        return false;
    }

    // IR_COPY with one operand is a copy
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    return operands.size() == 1 && operands[0] != nullptr;
}

bool ssa_opt_copy_propagation(IRFunction* func) {
    if (!func) {
        return false;
    }

    bool changed = false;

    // Find all copy instructions and replace uses
    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction* inst = block->first_inst;
        IRInstruction* next = nullptr;

        while (inst) {
            next = inst->next;

            if (ssa_opt_is_copy(inst)) {
                // Replace all uses of result with source operand
                auto const inst_view = vj::IRInstructionView{inst};
                IRValue* source = inst_view.operand(0).raw()
                                      ? const_cast<IRValue*>(inst_view.operand(0).raw())
                                      : nullptr;
                IRValue* dest = const_cast<IRValue*>(inst_view.result().raw());

                if (source && dest) {
                    size_t const replacements = ssa_opt_merge_values(dest, source, func);
                    if (replacements > 0) {
                        changed = true;
                        // Remove the copy instruction
                        ssa_opt_remove_instruction(inst);
                    }
                }
            }

            inst = next;
        }

        block = block->next;
    }

    return changed;
}

size_t ssa_opt_merge_values(IRValue* from, IRValue* to, IRFunction* func) {
    if (!from || !to || !func) {
        return 0;
    }

    return ssa_opt_replace_all_uses(from, to, func);
}

// ============================================================================
// Algebraic Simplification
// ============================================================================

bool ssa_opt_can_simplify_binop(IROpcode opcode, IRValue* op1, IRValue* op2, IRValue** result_out) {
    if (!op1 || !op2 || !result_out) {
        return false;
    }

    int64_t c1 = 0;
    int64_t c2 = 0;
    bool const op1_const = ssa_opt_get_const_int(op1, &c1);
    bool const op2_const = ssa_opt_get_const_int(op2, &c2);

    switch (opcode) {
        // Additive identities
        case IR_ADD:
            if (op1_const && c1 == 0) {
                *result_out = op2;
                return true;
            }
            if (op2_const && c2 == 0) {
                *result_out = op1;
                return true;
            }
            break;

        case IR_SUB:
            if (op2_const && c2 == 0) {
                *result_out = op1;
                return true;
            }
            break;

        // Multiplicative identities
        case IR_MUL:
            if (op1_const && c1 == 1) {
                *result_out = op2;
                return true;
            }
            if (op2_const && c2 == 1) {
                *result_out = op1;
                return true;
            }
            if ((op1_const && c1 == 0) || (op2_const && c2 == 0)) {
                *result_out = ir_value_create_const_int(0, IR_TYPE_I32);
                return true;
            }
            break;

        case IR_DIV:
            if (op2_const && c2 == 1) {
                *result_out = op1;
                return true;
            }
            break;

        // Bitwise identities
        case IR_AND:
            if (op1_const && c1 == 0) {
                *result_out = ir_value_create_const_int(0, IR_TYPE_I32);
                return true;
            }
            if (op2_const && c2 == 0) {
                *result_out = ir_value_create_const_int(0, IR_TYPE_I32);
                return true;
            }
            if (ssa_opt_values_equal(op1, op2)) {
                *result_out = op1;
                return true;
            }
            break;

        case IR_OR:
            if (op1_const && c1 == 0) {
                *result_out = op2;
                return true;
            }
            if (op2_const && c2 == 0) {
                *result_out = op1;
                return true;
            }
            if (ssa_opt_values_equal(op1, op2)) {
                *result_out = op1;
                return true;
            }
            break;

        case IR_XOR:
            if (op2_const && c2 == 0) {
                *result_out = op1;
                return true;
            }
            if (ssa_opt_values_equal(op1, op2)) {
                *result_out = ir_value_create_const_int(0, IR_TYPE_I32);
                return true;
            }
            break;

        default:
            break;
    }

    return false;
}

bool ssa_opt_algebraic_simplification(IRFunction* func) {
    if (!func) {
        return false;
    }

    bool changed = false;

    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            // Check binary operations for simplification
            auto const inst_view = vj::IRInstructionView{inst};
            auto const operands = inst_view.operands();
            if (operands.size() >= 2) {
                IRValue* simplified = nullptr;

                if (ssa_opt_can_simplify_binop(static_cast<IROpcode>(inst_view.opcode()),
                                               operands[0], operands[1],
                                               &simplified)) {
                    if (inst->result && simplified) {
                        ssa_opt_replace_all_uses(inst->result, simplified, func);
                        changed = true;
                    }
                }
            }

            inst = inst->next;
        }
        block = block->next;
    }

    return changed;
}

// ============================================================================
// Constant Folding
// ============================================================================

bool ssa_opt_fold_binop(IROpcode opcode, IRValue* op1, IRValue* op2, IRType* result_type,
                        IRValue** result_out) {
    if (!op1 || !op2 || !result_type || !result_out) {
        return false;
    }

    int64_t c1;
    int64_t c2;
    if (!ssa_opt_get_const_int(op1, &c1) || !ssa_opt_get_const_int(op2, &c2)) {
        return false;
    }

    int64_t result = 0;

    switch (opcode) {
        case IR_ADD:
            result = wrap_add(c1, c2);
            break;
        case IR_SUB:
            result = wrap_sub(c1, c2);
            break;
        case IR_MUL:
            result = wrap_mul(c1, c2);
            break;
        case IR_DIV:
            if (c2 == 0) {
                return false;  // Divide by zero
            }
            result = c1 == std::numeric_limits<int64_t>::min() && c2 == -1
                         ? std::numeric_limits<int64_t>::min()
                         : c1 / c2;
            break;
        case IR_MOD:
            if (c2 == 0) {
                return false;
            }
            result = c1 == std::numeric_limits<int64_t>::min() && c2 == -1 ? 0 : c1 % c2;
            break;

        case IR_AND:
            result = c1 & c2;
            break;
        case IR_OR:
            result = c1 | c2;
            break;
        case IR_XOR:
            result = c1 ^ c2;
            break;
        case IR_SHL:
            result = shift_left(c1, c2);
            break;
        case IR_SHR:
            result = wrap_int64(std::bit_cast<uint64_t>(c1) >> (std::bit_cast<uint64_t>(c2) & 63U));
            break;
        case IR_SAR:
            result = shift_right_arithmetic(c1, c2);
            break;

        case IR_CMP_EQ:
            result = (c1 == c2) ? 1 : 0;
            break;
        case IR_CMP_NE:
            result = (c1 != c2) ? 1 : 0;
            break;
        case IR_CMP_LT:
            result = (c1 < c2) ? 1 : 0;
            break;
        case IR_CMP_LE:
            result = (c1 <= c2) ? 1 : 0;
            break;
        case IR_CMP_GT:
            result = (c1 > c2) ? 1 : 0;
            break;
        case IR_CMP_GE:
            result = (c1 >= c2) ? 1 : 0;
            break;

        default:
            return false;
    }

    *result_out = ir_value_create_const_int(
        result, static_cast<IRTypeKind>(vj::IRTypeView{result_type}.kind()));
    return true;
}

bool ssa_opt_fold_unop(IROpcode opcode, IRValue* op, IRType* result_type, IRValue** result_out) {
    if (!op || !result_type || !result_out) {
        return false;
    }

    int64_t c;
    if (!ssa_opt_get_const_int(op, &c)) {
        return false;
    }

    int64_t result = 0;

    switch (opcode) {
        case IR_NEG:
            result = wrap_neg(c);
            break;
        case IR_NOT:
            result = ~c;
            break;
        case IR_LOG_NOT:
            result = (!c) ? 1 : 0;
            break;
        default:
            return false;
    }

    *result_out = ir_value_create_const_int(
        result, static_cast<IRTypeKind>(vj::IRTypeView{result_type}.kind()));
    return true;
}

bool ssa_opt_constant_folding(IRFunction* func) {
    if (!func) {
        return false;
    }

    bool changed = false;

    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            auto const operands = inst_view.operands();
            // Try to fold binary operations
            if (operands.size() >= 2) {
                IRValue* folded = nullptr;

                if (ssa_opt_fold_binop(static_cast<IROpcode>(inst_view.opcode()), operands[0],
                                       operands[1], const_cast<IRType*>(inst_view.type().raw()),
                                       &folded)) {
                    if (inst->result) {
                        ssa_opt_replace_all_uses(inst->result, folded, func);
                        changed = true;
                    }
                }
            }
            // Try to fold unary operations
            else if (operands.size() == 1) {
                IRValue* folded = nullptr;

                if (ssa_opt_fold_unop(static_cast<IROpcode>(inst_view.opcode()), operands[0],
                                      const_cast<IRType*>(inst_view.type().raw()), &folded)) {
                    if (inst->result) {
                        ssa_opt_replace_all_uses(inst->result, folded, func);
                        changed = true;
                    }
                }
            }

            inst = inst->next;
        }
        block = block->next;
    }

    return changed;
}

// ============================================================================
// Common Subexpression Elimination
// ============================================================================

bool ssa_opt_compute_expr_signature(IRInstruction* inst, ExprSignature* sig_out) {
    if (!inst || !sig_out) {
        return false;
    }

    // ExprSignature only records 4 operand ids; skip multi-capture closures.
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() == vj::IROpcodeEnum::Closure || operands.size() > 4) {
        return false;
    }

    sig_out->opcode = static_cast<IROpcode>(inst_view.opcode());
    sig_out->operand_count = operands.size();

    for (size_t i = 0; i < operands.size() && i < 4; i++) {
        if (operands[i]) {
            sig_out->operand_ids[i] = vj::IRValueView{operands[i]}.id();
        } else {
            sig_out->operand_ids[i] = 0;
        }
    }

    return true;
}

bool ssa_opt_common_subexpression_elimination(IRFunction* func) {
    if (!func) {
        return false;
    }

    bool changed = false;

    // For each block, track seen expressions
    IRBasicBlock const* block = func->first_block;
    while (block) {
        ExprSignature seen_exprs[256];
        IRInstruction* seen_insts[256];
        size_t seen_count = 0;

        IRInstruction* inst = block->first_inst;
        while (inst && seen_count < 256) {
            // Skip non-deterministic operations
            if (ssa_opt_has_side_effects(inst)) {
                inst = inst->next;
                continue;
            }

            // Compute signature
            ExprSignature sig;
            if (ssa_opt_compute_expr_signature(inst, &sig)) {
                // Look for matching expression
                bool found = false;
                for (size_t i = 0; i < seen_count; i++) {
                    if (seen_exprs[i].opcode == sig.opcode &&
                        seen_exprs[i].operand_count == sig.operand_count) {
                        bool all_match = true;
                        for (size_t j = 0; j < sig.operand_count; j++) {
                            if (seen_exprs[i].operand_ids[j] != sig.operand_ids[j]) {
                                all_match = false;
                                break;
                            }
                        }

                        if (all_match && inst->result && seen_insts[i]->result) {
                            // Replace this instruction's result with previous one
                            ssa_opt_replace_all_uses(inst->result, seen_insts[i]->result, func);
                            changed = true;
                            found = true;
                            break;
                        }
                    }
                }

                if (!found) {
                    // Remember this expression
                    seen_exprs[seen_count] = sig;
                    seen_insts[seen_count] = inst;
                    seen_count++;
                }
            }

            inst = inst->next;
        }

        block = block->next;
    }

    return changed;
}

// ============================================================================
// Optimization Utilities
// ============================================================================

bool ssa_opt_values_equal(IRValue* v1, IRValue* v2) {
    if (!v1 || !v2) {
        return false;
    }

    // Same object
    if (v1 == v2) {
        return true;
    }

    // Both constants with same value
    auto const v1_view = vj::IRValueView{v1};
    auto const v2_view = vj::IRValueView{v2};
    if (v1_view.is_constant() && v2_view.is_constant()) {
        auto const v1_type_view = v1_view.type();
        auto const v2_type_view = v2_view.type();
        if (!v1_type_view || !v2_type_view || v1_type_view.kind() != v2_type_view.kind()) {
            return false;
        }

        switch (v1_type_view.kind()) {
            case vj::IRTypeKindEnum::I1:
            case vj::IRTypeKindEnum::I8:
            case vj::IRTypeKindEnum::I16:
            case vj::IRTypeKindEnum::I32:
            case vj::IRTypeKindEnum::I64:
                return v1_view.constant_int() == v2_view.constant_int();
            case vj::IRTypeKindEnum::F32:
            case vj::IRTypeKindEnum::F64:
                return v1_view.constant_float() == v2_view.constant_float();
            default:
                return false;
        }
    }

    return false;
}

bool ssa_opt_is_constant_value(IRValue* value) {
    return value && vj::IRValueView{value}.is_constant();
}

bool ssa_opt_get_const_int(IRValue* value, int64_t* int_out) {
    if (!value || !int_out) {
        return false;
    }

    auto const value_view = vj::IRValueView{value};
    if (value_view.is_constant()) {
        auto const type_view = value_view.type();
        if (!type_view) {
            return false;
        }
        switch (type_view.kind()) {
            case vj::IRTypeKindEnum::I1:
            case vj::IRTypeKindEnum::I8:
            case vj::IRTypeKindEnum::I16:
            case vj::IRTypeKindEnum::I32:
            case vj::IRTypeKindEnum::I64:
                *int_out = value_view.constant_int();
                return true;
            default:
                return false;
        }
    }

    return false;
}

size_t ssa_opt_replace_all_uses(IRValue* old_value, IRValue* new_value, IRFunction* func) {
    if (!old_value || !new_value || !func) {
        return 0;
    }

    size_t count = 0;

    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction* inst = block->first_inst;
        while (inst) {
            // Replace in operands
            for (size_t i = 0; i < inst->operand_count; i++) {
                if (inst->operands[i] == old_value) {
                    inst->operands[i] = new_value;
                    count++;
                }
            }

            // Replace in phi operands
            if (inst->opcode == IR_PHI) {
                for (size_t i = 0; i < inst->phi.incoming_count; i++) {
                    if (inst->phi.values[i] == old_value) {
                        inst->phi.values[i] = new_value;
                        count++;
                    }
                }
            }

            // Replace in branch condition
            if (inst->opcode == IR_BRANCH) {
                if (inst->branch.condition == old_value) {
                    inst->branch.condition = new_value;
                    count++;
                }
            }

            inst = inst->next;
        }
        block = block->next;
    }

    return count;
}

bool ssa_opt_remove_instruction(IRInstruction* inst) {
    if (!inst || !inst->parent) {
        return false;
    }

    IRBasicBlock* block = inst->parent;

    if (inst->prev) {
        inst->prev->next = inst->next;
    } else {
        block->first_inst = inst->next;
    }

    if (inst->next) {
        inst->next->prev = inst->prev;
    } else {
        block->last_inst = inst->prev;
    }

    block->inst_count--;
    if (inst->result) {
        vj_heap_free(inst->result->name);
        vj_heap_free(inst->result);
    }
    if (inst->secondary_result) {
        vj_heap_free(inst->secondary_result->name);
        vj_heap_free(inst->secondary_result);
    }
    if (inst->opcode == IR_PHI) {
        vj_heap_free(inst->phi.values);
        vj_heap_free(inst->phi.blocks);
    }
    if (inst->opcode == IR_CALL && inst->call.args) {
        vj_heap_free(inst->call.args);
    }
    if (inst->opcode == IR_CALL_INTERFACE && inst->interface_call.args) {
        vj_heap_free(inst->interface_call.args);
    }
    if (inst->opcode == IR_INTERFACE_WRAP && inst->interface_wrap.methods) {
        vj_heap_free(inst->interface_wrap.methods);
    }
    if (inst->operands && inst->operands != inst->operands_inline) {
        vj_heap_free(inst->operands);
    }
    vj_heap_free(inst);

    return true;
}

void ssa_opt_invalidate_instruction(IRInstruction* inst) {
    if (!inst) {
        return;
    }
    inst->opcode = IR_NOP;
}

// ============================================================================
// Debugging and Visualization
// ============================================================================

void ssa_opt_print_stats(OptPassStats stats) {
    printf("Optimization Pass: %s\n", stats.pass_name);
    printf("  Transformations: %zu\n", stats.transformations_applied);
    printf("  Instructions removed: %zu\n", stats.instructions_removed);
    printf("  Instructions modified: %zu\n", stats.instructions_modified);
}

void ssa_opt_print_value_info(IRValue* value) {
    if (!value) {
        return;
    }

    const auto value_view = vj::IRValueView{value};
    printf("Value: %s (id=%u, kind=%d)\n",
           value_view.name().empty() ? "<unnamed>" : value_view.name().data(), value_view.id(),
           static_cast<int>(value_view.kind()));

    if (value_view.is_constant()) {
        auto const type_view = value_view.type();
        if (!type_view) {
            return;
        }
        switch (type_view.kind()) {
            case vj::IRTypeKindEnum::I1:
            case vj::IRTypeKindEnum::I8:
            case vj::IRTypeKindEnum::I16:
            case vj::IRTypeKindEnum::I32:
            case vj::IRTypeKindEnum::I64:
                printf("  Constant: %lld\n", static_cast<long long>(value->constant.i));
                break;
            case vj::IRTypeKindEnum::F32:
            case vj::IRTypeKindEnum::F64:
                printf("  Constant: %f\n", value->constant.f);
                break;
            default:
                break;
        }
    }
}

bool ssa_opt_verify_after_optimization(IRFunction* func) {
    if (!func) {
        return false;
    }

    // Verify all used values are defined (simplified check)
    // In a real compiler, this would be more thorough
    // For now, just check that function still exists and has blocks

    if (func->first_block == nullptr) {
        return false;
    }

    return true;
}

}  // namespace vj::ir
