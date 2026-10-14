/**
 * @file strength_reduce.c
 * @brief Strength Reduction implementation
 */

#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include <cstdint>
#include "vj/strength_reduce.hpp"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "vj/strength_reduce_impl.hpp"

#define strength_reduce_default_config strength_reduce_default_config_impl
#define strength_reduce_aggressive_config strength_reduce_aggressive_config_impl
#define strength_reduce_inst strength_reduce_inst_impl
#define strength_reduce_block strength_reduce_block_impl
#define strength_reduce_function strength_reduce_function_impl
#define strength_reduce_module strength_reduce_module_impl
#define sr_is_power_of_two sr_is_power_of_two_impl
#define sr_can_reduce_multiply sr_can_reduce_multiply_impl
#define sr_get_shift_amount sr_get_shift_amount_impl
#define strength_reduce_print_stats strength_reduce_print_stats_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

StrengthReduceConfig strength_reduce_default_config(void) {
    StrengthReduceConfig cfg{};
    cfg.reduce_multiply = true;
    cfg.reduce_divide = true;
    cfg.reduce_modulo = true;
    cfg.reduce_induction = false;  // Complex, disabled by default
    cfg.max_shift_sequence = 3;
    cfg.max_iterations = 10;
    return cfg;
}

StrengthReduceConfig strength_reduce_aggressive_config(void) {
    StrengthReduceConfig cfg{};
    cfg.reduce_multiply = true;
    cfg.reduce_divide = true;
    cfg.reduce_modulo = true;
    cfg.reduce_induction = true;
    cfg.max_shift_sequence = 5;
    cfg.max_iterations = 100;
    return cfg;
}

// ============================================================================
// Utility Functions
// ============================================================================

int sr_is_power_of_two(IRValue* value) {
    if (!value) {
        return -1;
    }
    auto const value_view = vj::IRValueView{value};
    if (value_view.kind() != vj::IRValueKindEnum::Constant) {
        return -1;
    }

    int64_t val = value_view.constant_int();
    if (val <= 0) {
        return -1;
    }
    if ((val & (val - 1)) != 0) {
        return -1;
    }

    // Count trailing zeros = log2
    int log2 = 0;
    while ((val & 1) == 0) {
        val >>= 1;
        log2++;
    }
    return log2;
}

int sr_get_shift_amount(int64_t value) {
    if (value <= 0) {
        return -1;
    }
    if ((value & (value - 1)) != 0) {
        return -1;
    }

    int log2 = 0;
    while ((value & 1) == 0) {
        value >>= 1;
        log2++;
    }
    return log2;
}

bool sr_can_reduce_multiply(int64_t constant, size_t max_ops) {
    if (constant <= 0) {
        return false;
    }
    if (constant == 1) {
        return true;  // x * 1 = x (handled by algebraic)
    }

    // Check if power of 2 (1 shift)
    if ((constant & (constant - 1)) == 0) {
        return true;
    }

    // Check if power of 2 +/- 1 (1 shift + 1 add/sub)
    if (max_ops >= 2) {
        if (((constant + 1) & constant) == 0) {
            return true;  // 2^n - 1
        }
        if (((constant - 1) & (constant - 2)) == 0) {
            return true;  // 2^n + 1
        }
    }

    // Check if sum of two powers of 2 (2 shifts + 1 add)
    if (max_ops >= 3) {
        for (int i = 1; i < 32; i++) {
            int64_t const pow = 1LL << i;
            if (pow >= constant) {
                break;
            }
            int64_t const remainder = constant - pow;
            if ((remainder & (remainder - 1)) == 0) {
                return true;
            }
        }
    }

    return false;
}

// ============================================================================
// Individual Reductions
// ============================================================================

ReductionResult reduce_multiply_impl(IRInstruction* inst, IRBasicBlock* block,
                                const StrengthReduceConfig* config) {
    ReductionResult result{false, nullptr, nullptr, nullptr};

    if (!inst || !block) {
        return result;
    }
    auto const inst_view = vj::IRInstructionView{inst};
    if (inst_view.opcode() != vj::IROpcodeEnum::Mul) {
        return result;
    }
    auto const operands = inst_view.operands();
    if (operands.size() < 2) {
        return result;
    }

    StrengthReduceConfig const cfg = config ? *config : strength_reduce_default_config();
    if (!cfg.reduce_multiply) {
        return result;
    }

    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    IRValue* variable = nullptr;
    IRValue const* constant_val = nullptr;

    // Find variable and constant operand
    if (vj::IRValueView{lhs}.kind() == vj::IRValueKindEnum::Constant) {
        constant_val = lhs;
        variable = rhs;
    } else if (vj::IRValueView{rhs}.kind() == vj::IRValueKindEnum::Constant) {
        constant_val = rhs;
        variable = lhs;
    } else {
        return result;  // No constant operand
    }

    int64_t const constant = vj::IRValueView{constant_val}.constant_int();

    // x * 2^n -> x << n
    int const shift = sr_get_shift_amount(constant);
    if (shift >= 0) {
        // Create shift instruction
        IRInstruction* shl = ir_inst_create(IR_SHL, const_cast<IRType*>(inst_view.type().raw()));
        shl->result = const_cast<IRValue*>(inst_view.result().raw());  // Reuse result value
        ir_inst_add_operand(shl, variable);
        ir_inst_add_operand(shl, ir_value_create_const_int(shift, IR_TYPE_I32));

        result.reduced = true;
        result.replacement = shl;
        result.result_value = const_cast<IRValue*>(vj::IRInstructionView{shl}.result().raw());
        return result;
    }

    // x * (2^n + 1) -> (x << n) + x  (e.g., x * 3, x * 5, x * 9)
    if (cfg.max_shift_sequence >= 2) {
        int64_t const minus_one = constant - 1;
        int const shift_plus = sr_get_shift_amount(minus_one);
        if (shift_plus >= 0) {
            // Create shift
            IRInstruction* shl = ir_inst_create(IR_SHL, const_cast<IRType*>(inst_view.type().raw()));
            shl->result = ir_value_create_register(const_cast<IRType*>(inst_view.type().raw()), "sr_shl");
            ir_inst_add_operand(shl, variable);
            ir_inst_add_operand(shl, ir_value_create_const_int(shift_plus, IR_TYPE_I32));

            // Create add
            IRInstruction* add = ir_inst_create(IR_ADD, const_cast<IRType*>(inst_view.type().raw()));
            add->result = const_cast<IRValue*>(inst_view.result().raw());
            ir_inst_add_operand(add, shl->result);
            ir_inst_add_operand(add, variable);

            shl->next = add;
            add->prev = shl;

            result.reduced = true;
            result.replacement = shl;
            result.replacement_end = add;
            result.result_value = const_cast<IRValue*>(vj::IRInstructionView{add}.result().raw());
            return result;
        }

        // x * (2^n - 1) -> (x << n) - x  (e.g., x * 7, x * 15, x * 31)
        int64_t const plus_one = constant + 1;
        int const shift_minus = sr_get_shift_amount(plus_one);
        if (shift_minus >= 0) {
            // Create shift
            IRInstruction* shl = ir_inst_create(IR_SHL, const_cast<IRType*>(inst_view.type().raw()));
            shl->result = ir_value_create_register(const_cast<IRType*>(inst_view.type().raw()), "sr_shl");
            ir_inst_add_operand(shl, variable);
            ir_inst_add_operand(shl, ir_value_create_const_int(shift_minus, IR_TYPE_I32));

            // Create sub
            IRInstruction* sub = ir_inst_create(IR_SUB, const_cast<IRType*>(inst_view.type().raw()));
            sub->result = const_cast<IRValue*>(inst_view.result().raw());
            ir_inst_add_operand(sub, shl->result);
            ir_inst_add_operand(sub, variable);

            shl->next = sub;
            sub->prev = shl;

            result.reduced = true;
            result.replacement = shl;
            result.replacement_end = sub;
            result.result_value = const_cast<IRValue*>(vj::IRInstructionView{sub}.result().raw());
            return result;
        }
    }

    return result;
}

ReductionResult reduce_divide_impl(IRInstruction* inst, IRBasicBlock* block,
                              const StrengthReduceConfig* config) {
    ReductionResult result{false, nullptr, nullptr, nullptr};

    if (!inst || !block) {
        return result;
    }
    auto const inst_view = vj::IRInstructionView{inst};
    if (inst_view.opcode() != vj::IROpcodeEnum::Div) {
        return result;
    }
    auto const operands = inst_view.operands();
    if (operands.size() < 2) {
        return result;
    }

    StrengthReduceConfig const cfg = config ? *config : strength_reduce_default_config();
    if (!cfg.reduce_divide) {
        return result;
    }

    IRValue* dividend = operands[0];
    IRValue* divisor = operands[1];

    // Only reduce if divisor is constant power of 2
    int const shift = sr_is_power_of_two(divisor);
    if (shift < 0) {
        return result;
    }

    // x / 2^n -> x >> n (unsigned only - signed needs rounding fix)
    // For now, assume unsigned
    IRInstruction* shr = ir_inst_create(IR_SHR, const_cast<IRType*>(inst_view.type().raw()));
    shr->result = const_cast<IRValue*>(inst_view.result().raw());
    ir_inst_add_operand(shr, dividend);
    ir_inst_add_operand(shr, ir_value_create_const_int(shift, IR_TYPE_I32));

    result.reduced = true;
    result.replacement = shr;
    result.result_value = const_cast<IRValue*>(vj::IRInstructionView{shr}.result().raw());
    return result;
}

ReductionResult reduce_modulo_impl(IRInstruction* inst, IRBasicBlock* block,
                              const StrengthReduceConfig* config) {
    ReductionResult result{false, nullptr, nullptr, nullptr};

    if (!inst || !block) {
        return result;
    }
    auto const inst_view = vj::IRInstructionView{inst};
    if (inst_view.opcode() != vj::IROpcodeEnum::Mod) {
        return result;
    }
    auto const operands = inst_view.operands();
    if (operands.size() < 2) {
        return result;
    }

    StrengthReduceConfig const cfg = config ? *config : strength_reduce_default_config();
    if (!cfg.reduce_modulo) {
        return result;
    }

    IRValue* dividend = operands[0];
    IRValue* divisor = operands[1];

    // Only reduce if divisor is constant power of 2
    int const shift = sr_is_power_of_two(divisor);
    if (shift < 0) {
        return result;
    }

    // x % 2^n -> x & (2^n - 1) (unsigned only)
    int64_t const mask = (1LL << shift) - 1;

    IRInstruction* and_inst = ir_inst_create(IR_AND, const_cast<IRType*>(inst_view.type().raw()));
    and_inst->result = const_cast<IRValue*>(inst_view.result().raw());
    ir_inst_add_operand(and_inst, dividend);
    ir_inst_add_operand(and_inst, ir_value_create_const_int(mask, IR_TYPE_I32));

    result.reduced = true;
    result.replacement = and_inst;
    result.result_value = const_cast<IRValue*>(vj::IRInstructionView{and_inst}.result().raw());
    return result;
}

// ============================================================================
// Main API
// ============================================================================

ReductionResult strength_reduce_inst(IRInstruction* inst, IRBasicBlock* block,
                                     const StrengthReduceConfig* config) {
    ReductionResult result{false, nullptr, nullptr, nullptr};

    if (!inst || !block) {
        return result;
    }

    switch (static_cast<IROpcode>(vj::IRInstructionView{inst}.opcode())) {
        case IR_MUL:
            return reduce_multiply_impl(inst, block, config);
        case IR_DIV:
            return reduce_divide_impl(inst, block, config);
        case IR_MOD:
            return reduce_modulo_impl(inst, block, config);
        default:
            return result;
    }
}

/**
 * @brief Replace all uses of old_val with new_val in a block
 */
static void replace_uses_in_block(IRBasicBlock* block, IRValue* old_val, IRValue* new_val) {
    if (!block || !old_val || !new_val) {
        return;
    }

    IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
    while (inst) {
        auto const inst_view = vj::IRInstructionView{inst};
        auto const operands = inst_view.operands();
        for (size_t i = 0; i < operands.size(); i++) {
            if (operands[i] == old_val) {
                inst->operands[i] = new_val;
            }
        }

        if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
            auto const phi_values = inst_view.phi_values();
            for (size_t i = 0; i < phi_values.size(); i++) {
                if (phi_values[i] == old_val) {
                    inst->phi.values[i] = new_val;
                }
            }
        }

        if (inst_view.opcode() == vj::IROpcodeEnum::Call) {
            auto const call_arguments = inst_view.call_arguments();
            for (size_t i = 0; i < call_arguments.size(); i++) {
                if (call_arguments[i] == old_val) {
                    inst->call.args[i] = new_val;
                }
            }
        }

        if (inst_view.opcode() == vj::IROpcodeEnum::Branch &&
            inst_view.branch_condition().raw() == old_val) {
            inst->branch.condition = new_val;
        }

        inst = inst->next;
    }
}

bool strength_reduce_block(IRBasicBlock* block, const StrengthReduceConfig* config,
                           StrengthReduceStats* stats_out) {
    if (!block) {
        return false;
    }

    StrengthReduceConfig const cfg = config ? *config : strength_reduce_default_config();
    StrengthReduceStats stats{};
    bool changed = false;

    IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
    while (inst) {
        IRInstruction* next = const_cast<IRInstruction*>(vj::IRInstructionView{inst}.next().raw());

        ReductionResult const result = strength_reduce_inst(inst, block, &cfg);

        if (result.reduced && result.replacement) {
            // Track statistics
            switch (static_cast<IROpcode>(vj::IRInstructionView{inst}.opcode())) {
                case IR_MUL:
                    if (result.replacement_end) {
                        stats.mul_expanded++;
                    } else {
                        stats.mul_to_shift++;
                    }
                    break;
                case IR_DIV:
                    stats.div_to_shift++;
                    break;
                case IR_MOD:
                    stats.mod_to_and++;
                    break;
                default:
                    break;
            }

            // Replace uses
            IRValue* const instruction_result = const_cast<IRValue*>(vj::IRInstructionView{inst}.result().raw());
            if (instruction_result && result.result_value) {
                replace_uses_in_block(block, instruction_result, result.result_value);
            }

            stats.total_reduced++;
            changed = true;
        }

        inst = next;
    }

    if (stats_out) {
        stats_out->mul_to_shift += stats.mul_to_shift;
        stats_out->mul_expanded += stats.mul_expanded;
        stats_out->div_to_shift += stats.div_to_shift;
        stats_out->mod_to_and += stats.mod_to_and;
        stats_out->induction_reduced += stats.induction_reduced;
        stats_out->total_reduced += stats.total_reduced;
    }

    return changed;
}

bool strength_reduce_function(IRFunction* func, const StrengthReduceConfig* config,
                              StrengthReduceStats* stats_out) {
    if (!func) {
        return false;
    }

    StrengthReduceConfig const cfg = config ? *config : strength_reduce_default_config();
    StrengthReduceStats stats{};
    bool changed = false;
    size_t iteration = 0;

    while (iteration < cfg.max_iterations) {
        bool iter_changed = false;

        IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
        while (block) {
            if (strength_reduce_block(block, &cfg, &stats)) {
                iter_changed = true;
            }
            block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
        }

        if (!iter_changed) {
            break;
        }

        changed = true;
        iteration++;
    }

    stats.iterations_used = iteration;

    if (stats_out) {
        *stats_out = stats;
    }

    return changed;
}

bool strength_reduce_module(IRModule* module, const StrengthReduceConfig* config,
                            StrengthReduceStats* stats_out) {
    if (!module) {
        return false;
    }

    StrengthReduceStats total{};
    bool changed = false;

    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        StrengthReduceStats func_stats{};
        if (strength_reduce_function(func, config, &func_stats)) {
            changed = true;
            total.mul_to_shift += func_stats.mul_to_shift;
            total.mul_expanded += func_stats.mul_expanded;
            total.div_to_shift += func_stats.div_to_shift;
            total.mod_to_and += func_stats.mod_to_and;
            total.induction_reduced += func_stats.induction_reduced;
            total.total_reduced += func_stats.total_reduced;
        }
        func = const_cast<IRFunction*>(vj::IRFunctionView{func}.next().raw());
    }

    if (stats_out) {
        *stats_out = total;
    }

    return changed;
}

// ============================================================================
// Debugging
// ============================================================================

void strength_reduce_print_stats(const StrengthReduceStats* stats) {
    if (!stats) {
        printf("Strength Reduction Stats: NULL\n");
        return;
    }

    printf("Strength Reduction Statistics:\n");
    printf("  Multiply to shift:      %zu\n", stats->mul_to_shift);
    printf("  Multiply expanded:      %zu\n", stats->mul_expanded);
    printf("  Divide to shift:        %zu\n", stats->div_to_shift);
    printf("  Modulo to AND:          %zu\n", stats->mod_to_and);
    printf("  Induction reduced:      %zu\n", stats->induction_reduced);
    printf("  Total reduced:          %zu\n", stats->total_reduced);
    printf("  Iterations used:        %zu\n", stats->iterations_used);
}

} // namespace vj::codegen
