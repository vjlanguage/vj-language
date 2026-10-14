/**
 * @file algebraic.cpp
 * @brief Algebraic Simplifications implementation
 */

#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include <cstdint>
#include "vj/algebraic.hpp"
#include "vj/algebraic_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#define algebraic_default_config algebraic_default_config_impl
#define algebraic_aggressive_config algebraic_aggressive_config_impl
#define is_constant_zero is_constant_zero_impl
#define is_constant_one is_constant_one_impl
#define is_constant_all_ones is_constant_all_ones_impl
#define is_power_of_two is_power_of_two_impl
#define create_zero create_zero_impl
#define create_one create_one_impl
#define simplify_add simplify_add_impl
#define simplify_sub simplify_sub_impl
#define simplify_mul simplify_mul_impl
#define simplify_div simplify_div_impl
#define simplify_mod simplify_mod_impl
#define simplify_and simplify_and_impl
#define simplify_or simplify_or_impl
#define simplify_xor simplify_xor_impl
#define simplify_shl simplify_shl_impl
#define simplify_shr simplify_shr_impl
#define simplify_neg simplify_neg_impl
#define simplify_not simplify_not_impl
#define simplify_cmp simplify_cmp_impl
#define algebraic_simplify_inst algebraic_simplify_inst_impl
#define algebraic_simplify_block algebraic_simplify_block_impl
#define algebraic_simplify_function algebraic_simplify_function_impl
#define algebraic_simplify_module algebraic_simplify_module_impl
#define algebraic_print_stats algebraic_print_stats_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

AlgebraicConfig algebraic_default_config(void) {
    return AlgebraicConfig{
        .enable_identity = true,
        .enable_zero = true,
        .enable_strength = true,
        .enable_boolean = true,
        .enable_comparison = true,
        .max_iterations = 10
    };
}

AlgebraicConfig algebraic_aggressive_config(void) {
    return AlgebraicConfig{
        .enable_identity = true,
        .enable_zero = true,
        .enable_strength = true,
        .enable_boolean = true,
        .enable_comparison = true,
        .max_iterations = 100
    };
}

// ============================================================================
// Utility Functions
// ============================================================================

bool is_constant_zero(IRValue* value) {
    if (!value) return false;
    auto const view = vj::IRValueView{value};
    return view.is_constant() && view.constant_int() == 0;
}

bool is_constant_one(IRValue* value) {
    if (!value) return false;
    auto const view = vj::IRValueView{value};
    return view.is_constant() && view.constant_int() == 1;
}

bool is_constant_all_ones(IRValue* value) {
    if (!value) return false;
    auto const view = vj::IRValueView{value};
    // -1 in two's complement is all ones
    return view.is_constant() && view.constant_int() == -1;
}

int is_power_of_two(IRValue* value) {
    if (!value) return -1;
    auto const view = vj::IRValueView{value};
    if (!view.is_constant()) return -1;
    
    int64_t val = view.constant_int();
    if (val <= 0) return -1;
    if ((val & (val - 1)) != 0) return -1;
    
    // Count trailing zeros = log2
    int log2 = 0;
    while ((val & 1) == 0) {
        val >>= 1;
        log2++;
    }
    return log2;
}

IRValue* create_zero(IRType* type) {
    (void)type;
    return ir_value_create_const_int(0, IR_TYPE_I32);
}

IRValue* create_one(IRType* type) {
    (void)type;
    return ir_value_create_const_int(1, IR_TYPE_I32);
}

// ============================================================================
// Simplification Categories
// ============================================================================

SimplifyResult simplify_add(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Add) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x + 0 -> x
    if (is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // 0 + x -> x
    if (is_constant_zero(lhs)) {
        result.simplified = true;
        result.replacement = rhs;
        return result;
    }
    
    return result;
}

SimplifyResult simplify_sub(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Sub) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x - 0 -> x
    if (is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // x - x -> 0
    if (lhs == rhs) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    return result;
}

SimplifyResult simplify_mul(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Mul) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x * 0 -> 0
    if (is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    // 0 * x -> 0
    if (is_constant_zero(lhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    // x * 1 -> x
    if (is_constant_one(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // 1 * x -> x
    if (is_constant_one(lhs)) {
        result.simplified = true;
        result.replacement = rhs;
        return result;
    }
    
    return result;
}

SimplifyResult simplify_div(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Div) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x / 1 -> x
    if (is_constant_one(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // 0 / x -> 0 (where x != 0)
    if (is_constant_zero(lhs) && !is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    return result;
}

SimplifyResult simplify_mod(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Mod) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x % 1 -> 0
    if (is_constant_one(rhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    // 0 % x -> 0
    if (is_constant_zero(lhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    return result;
}

SimplifyResult simplify_and(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::And) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x & 0 -> 0
    if (is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    // 0 & x -> 0
    if (is_constant_zero(lhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    // x & -1 -> x
    if (is_constant_all_ones(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // -1 & x -> x
    if (is_constant_all_ones(lhs)) {
        result.simplified = true;
        result.replacement = rhs;
        return result;
    }
    
    // x & x -> x
    if (lhs == rhs) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    return result;
}

SimplifyResult simplify_or(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Or) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x | 0 -> x
    if (is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // 0 | x -> x
    if (is_constant_zero(lhs)) {
        result.simplified = true;
        result.replacement = rhs;
        return result;
    }
    
    // x | -1 -> -1
    if (is_constant_all_ones(rhs)) {
        result.simplified = true;
        result.replacement = rhs;
        return result;
    }
    
    // x | x -> x
    if (lhs == rhs) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    return result;
}

SimplifyResult simplify_xor(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Xor) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x ^ 0 -> x
    if (is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // 0 ^ x -> x
    if (is_constant_zero(lhs)) {
        result.simplified = true;
        result.replacement = rhs;
        return result;
    }
    
    // x ^ x -> 0
    if (lhs == rhs) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    return result;
}

SimplifyResult simplify_shl(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Shl) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x << 0 -> x
    if (is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // 0 << n -> 0
    if (is_constant_zero(lhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    return result;
}

SimplifyResult simplify_shr(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Shr &&
        inst_view.opcode() != vj::IROpcodeEnum::Sar) return result;
    if (operands.size() < 2) return result;
    
    IRValue* lhs = operands[0];
    IRValue* rhs = operands[1];
    
    // x >> 0 -> x
    if (is_constant_zero(rhs)) {
        result.simplified = true;
        result.replacement = lhs;
        return result;
    }
    
    // 0 >> n -> 0
    if (is_constant_zero(lhs)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    return result;
}

SimplifyResult simplify_neg(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() != vj::IROpcodeEnum::Neg) return result;
    if (operands.empty()) return result;
    
    IRValue* operand = operands[0];
    
    // -0 -> 0
    if (is_constant_zero(operand)) {
        result.simplified = true;
        result.replacement = create_zero(const_cast<IRType*>(vj::IRInstructionView{inst}.type().raw()));
        return result;
    }
    
    return result;
}

SimplifyResult simplify_not(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    auto const inst_view = vj::IRInstructionView{inst};
    if (inst_view.opcode() != vj::IROpcodeEnum::Not) return result;
    if (inst_view.operands().empty()) return result;
    
    // Can't simplify much without more context
    return result;
}

SimplifyResult simplify_cmp(IRInstruction* inst) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;
    
    // Check for comparison opcodes
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    auto const opcode = static_cast<IROpcode>(inst_view.opcode());
    bool const is_cmp =
        (opcode == IR_CMP_EQ || opcode == IR_CMP_NE || opcode == IR_CMP_LT ||
         opcode == IR_CMP_LE || opcode == IR_CMP_GT || opcode == IR_CMP_GE);

    if (!is_cmp) return result;
    if (operands.size() < 2) return result;

    IRValue const* lhs = operands[0];
    IRValue const* rhs = operands[1];

    // x cmp x simplifications
    if (lhs == rhs) {
        switch (opcode) {
            case IR_CMP_EQ:  // x == x -> true
            case IR_CMP_LE:  // x <= x -> true
            case IR_CMP_GE:  // x >= x -> true
                result.simplified = true;
                result.replacement = ir_value_create_const_int(1, IR_TYPE_I1);
                break;
                
            case IR_CMP_NE:  // x != x -> false
            case IR_CMP_LT:  // x < x -> false
            case IR_CMP_GT:  // x > x -> false
                result.simplified = true;
                result.replacement = ir_value_create_const_int(0, IR_TYPE_I1);
                break;
                
            default:
                break;
        }
    }
    
    return result;
}

// ============================================================================
// Main API
// ============================================================================

SimplifyResult algebraic_simplify_inst(IRInstruction* inst,
                                       const AlgebraicConfig* config) {
    SimplifyResult result = {false, nullptr};
    
    if (!inst) return result;

    AlgebraicConfig const cfg = config ? *config : algebraic_default_config();

    switch (static_cast<IROpcode>(vj::IRInstructionView{inst}.opcode())) {
        case IR_ADD:
            if (cfg.enable_identity) return simplify_add(inst);
            break;
        case IR_SUB:
            if (cfg.enable_identity || cfg.enable_zero) return simplify_sub(inst);
            break;
        case IR_MUL:
            if (cfg.enable_identity || cfg.enable_zero) return simplify_mul(inst);
            break;
        case IR_DIV:
            if (cfg.enable_identity || cfg.enable_zero) return simplify_div(inst);
            break;
        case IR_MOD:
            if (cfg.enable_identity || cfg.enable_zero) return simplify_mod(inst);
            break;
        case IR_AND:
            if (cfg.enable_identity || cfg.enable_zero || cfg.enable_boolean) {
                return simplify_and(inst);
            }
            break;
        case IR_OR:
            if (cfg.enable_identity || cfg.enable_boolean) {
                return simplify_or(inst);
            }
            break;
        case IR_XOR:
            if (cfg.enable_identity || cfg.enable_zero) {
                return simplify_xor(inst);
            }
            break;
        case IR_SHL:
            if (cfg.enable_identity || cfg.enable_zero) {
                return simplify_shl(inst);
            }
            break;
        case IR_SHR:
        case IR_SAR:
            if (cfg.enable_identity || cfg.enable_zero) {
                return simplify_shr(inst);
            }
            break;
        case IR_NEG:
            if (cfg.enable_identity) return simplify_neg(inst);
            break;
        case IR_NOT:
            if (cfg.enable_boolean) return simplify_not(inst);
            break;
        case IR_CMP_EQ:
        case IR_CMP_NE:
        case IR_CMP_LT:
        case IR_CMP_LE:
        case IR_CMP_GT:
        case IR_CMP_GE:
            if (cfg.enable_comparison) return simplify_cmp(inst);
            break;
        default:
            break;
    }
    
    return result;
}

/**
 * @brief Replace all uses of old_val with new_val in an instruction
 */
static void replace_uses_in_inst(IRInstruction* inst, IRValue* old_val, IRValue* new_val) {
    if (!inst || !old_val || !new_val) return;
    auto const inst_view = vj::IRInstructionView{inst};
    
    // Replace in operands
    auto const operands = inst_view.operands();
    for (size_t i = 0; i < operands.size(); i++) {
        if (operands[i] == old_val) {
            inst->operands[i] = new_val;
        }
    }
    
    // Replace in phi values
    if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
        auto const phi_values = inst_view.phi_values();
        for (size_t i = 0; i < phi_values.size(); i++) {
            if (phi_values[i] == old_val) {
                inst->phi.values[i] = new_val;
            }
        }
    }
    
    // Replace in call args
    if (inst_view.opcode() == vj::IROpcodeEnum::Call) {
        auto const call_arguments = inst_view.call_arguments();
        for (size_t i = 0; i < call_arguments.size(); i++) {
            if (call_arguments[i] == old_val) {
                inst->call.args[i] = new_val;
            }
        }
    }
    
    // Replace branch condition
    if (inst_view.opcode() == vj::IROpcodeEnum::Branch) {
        if (inst_view.branch_condition().raw() == old_val) {
            inst->branch.condition = new_val;
        }
    }
}

bool algebraic_simplify_block(IRBasicBlock* block,
                              const AlgebraicConfig* config,
                              AlgebraicStats* stats_out) {
    if (!block) return false;

    AlgebraicConfig const cfg = config ? *config : algebraic_default_config();
    AlgebraicStats stats = {};
    bool changed = false;
    
    IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
    while (inst) {
        auto const inst_view = vj::IRInstructionView{inst};
        IRInstruction* next = const_cast<IRInstruction*>(inst_view.next().raw());  // Save next before potential removal

        SimplifyResult const result = algebraic_simplify_inst(inst, &cfg);

        if (result.simplified && result.replacement) {
            // Replace all uses of this instruction's result
            if (inst_view.result()) {
                // Replace uses in remaining instructions
                IRInstruction* scan = next;
                while (scan) {
                    replace_uses_in_inst(scan, const_cast<IRValue*>(inst_view.result().raw()), result.replacement);
                    scan = const_cast<IRInstruction*>(vj::IRInstructionView{scan}.next().raw());
                }
            }
            
            // Track statistics based on opcode
            switch (static_cast<IROpcode>(inst_view.opcode())) {
                case IR_ADD:
                case IR_SUB:
                    if (is_constant_zero(inst_view.operands()[0]) ||
                        is_constant_zero(inst_view.operands()[1])) {
                        stats.identity_simplified++;
                    } else {
                        stats.zero_simplified++;
                    }
                    break;
                case IR_MUL:
                    if (is_constant_zero(inst_view.operands()[0]) ||
                        is_constant_zero(inst_view.operands()[1])) {
                        stats.zero_simplified++;
                    } else {
                        stats.identity_simplified++;
                    }
                    break;
                case IR_AND:
                case IR_OR:
                case IR_XOR:
                    stats.boolean_simplified++;
                    break;
                case IR_CMP_EQ:
                case IR_CMP_NE:
                case IR_CMP_LT:
                case IR_CMP_LE:
                case IR_CMP_GT:
                case IR_CMP_GE:
                    stats.comparison_simplified++;
                    break;
                default:
                    stats.identity_simplified++;
                    break;
            }
            
            stats.total_simplified++;
            changed = true;
        }
        
        inst = next;
    }
    
    if (stats_out) {
        stats_out->identity_simplified += stats.identity_simplified;
        stats_out->zero_simplified += stats.zero_simplified;
        stats_out->strength_reduced += stats.strength_reduced;
        stats_out->boolean_simplified += stats.boolean_simplified;
        stats_out->comparison_simplified += stats.comparison_simplified;
        stats_out->total_simplified += stats.total_simplified;
    }
    
    return changed;
}

bool algebraic_simplify_function(IRFunction* func,
                                 const AlgebraicConfig* config,
                                 AlgebraicStats* stats_out) {
    if (!func) return false;

    AlgebraicConfig const cfg = config ? *config : algebraic_default_config();
    AlgebraicStats stats = {};
    bool changed = false;
    size_t iteration = 0;
    
    while (iteration < cfg.max_iterations) {
        bool iter_changed = false;
        
        IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
        while (block) {
            if (algebraic_simplify_block(block, &cfg, &stats)) {
                iter_changed = true;
            }
            block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
        }
        
        if (!iter_changed) break;
        
        changed = true;
        iteration++;
    }
    
    stats.iterations_used = iteration;
    
    if (stats_out) {
        *stats_out = stats;
    }
    
    return changed;
}

bool algebraic_simplify_module(IRModule* module,
                               const AlgebraicConfig* config,
                               AlgebraicStats* stats_out) {
    if (!module) return false;
    
    AlgebraicStats total = {};
    bool changed = false;
    
    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        AlgebraicStats func_stats = {};
        if (algebraic_simplify_function(func, config, &func_stats)) {
            changed = true;
            total.identity_simplified += func_stats.identity_simplified;
            total.zero_simplified += func_stats.zero_simplified;
            total.strength_reduced += func_stats.strength_reduced;
            total.boolean_simplified += func_stats.boolean_simplified;
            total.comparison_simplified += func_stats.comparison_simplified;
            total.total_simplified += func_stats.total_simplified;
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

void algebraic_print_stats(const AlgebraicStats* stats) {
    if (!stats) {
        printf("Algebraic Simplification Stats: nullptr\n");
        return;
    }
    
    printf("Algebraic Simplification Statistics:\n");
    printf("  Identity simplified:      %zu\n", stats->identity_simplified);
    printf("  Zero simplified:          %zu\n", stats->zero_simplified);
    printf("  Strength reduced:         %zu\n", stats->strength_reduced);
    printf("  Boolean simplified:       %zu\n", stats->boolean_simplified);
    printf("  Comparison simplified:    %zu\n", stats->comparison_simplified);
    printf("  Total simplified:         %zu\n", stats->total_simplified);
    printf("  Iterations used:          %zu\n", stats->iterations_used);
}

} // namespace vj::codegen
