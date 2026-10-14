/**
 * @file const_prop.cpp
 * @brief Implementation of Sparse Conditional Constant Propagation (SCCP)
 * 
 * This implements the SCCP algorithm for constant propagation in SSA form.
 * The algorithm uses two worklists:
 * 1. SSA worklist: SSA edges to process (def-use chains)
 * 2. CFG worklist: CFG edges to process (control flow)
 * 
 * The algorithm converges to a fixed point where all lattice values
 * have stabilized.
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/const_prop.hpp"
#include "vj/constant_fold.hpp"
#include "vj/const_prop_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#define const_prop_default_config const_prop_default_config_impl
#define const_prop_aggressive_config const_prop_aggressive_config_impl
#define const_prop_function const_prop_function_impl
#define const_prop_module const_prop_module_impl
#define const_prop_iterative const_prop_iterative_impl
#define const_prop_state_create const_prop_state_create_impl
#define const_prop_state_destroy const_prop_state_destroy_impl
#define const_prop_state_reset const_prop_state_reset_impl
#define lattice_top lattice_top_impl
#define lattice_bottom lattice_bottom_impl
#define lattice_const_int lattice_const_int_impl
#define lattice_const_float lattice_const_float_impl
#define lattice_from_ir_value lattice_from_ir_value_impl
#define lattice_meet lattice_meet_impl
#define lattice_equal lattice_equal_impl
#define lattice_is_constant lattice_is_constant_impl
#define lattice_to_ir_value lattice_to_ir_value_impl
#define const_prop_get_value const_prop_get_value_impl
#define const_prop_set_value const_prop_set_value_impl
#define const_prop_is_reachable const_prop_is_reachable_impl
#define const_prop_mark_reachable const_prop_mark_reachable_impl
#define const_prop_eval_instruction const_prop_eval_instruction_impl
#define const_prop_eval_phi const_prop_eval_phi_impl
#define const_prop_eval_branch const_prop_eval_branch_impl
#define const_prop_add_to_ssa_worklist const_prop_add_to_ssa_worklist_impl
#define const_prop_add_to_cfg_worklist const_prop_add_to_cfg_worklist_impl
#define const_prop_process_ssa_worklist const_prop_process_ssa_worklist_impl
#define const_prop_process_cfg_worklist const_prop_process_cfg_worklist_impl
#define const_prop_apply_results const_prop_apply_results_impl
#define const_prop_replace_uses const_prop_replace_uses_impl
#define const_prop_print_state const_prop_print_state_impl
#define const_prop_print_stats const_prop_print_stats_impl
#define const_prop_verify const_prop_verify_impl

namespace vj::codegen {


// ============================================================================
// Configuration Defaults
// ============================================================================

ConstPropConfig const_prop_default_config(void) {
    return ConstPropConfig{
        .propagate_through_memory = false,
        .propagate_function_args = false,
        .aggressive_unreachable = false,
        .fold_conditions = true,
        .max_iterations = 1000,
    };
}

ConstPropConfig const_prop_aggressive_config(void) {
    return ConstPropConfig{
        .propagate_through_memory = true,
        .propagate_function_args = true,
        .aggressive_unreachable = true,
        .fold_conditions = true,
        .max_iterations = 10000,
    };
}

// ============================================================================
// Lattice Operations
// ============================================================================

LatticeValue lattice_top(void) {
    return LatticeValue{
        .kind = LATTICE_TOP,
        .constant = { .is_valid = false, .type = IR_TYPE_VOID, .value = {} }
    };
}

LatticeValue lattice_bottom(void) {
    return LatticeValue{
        .kind = LATTICE_BOTTOM,
        .constant = { .is_valid = false, .type = IR_TYPE_VOID, .value = {} }
    };
}

LatticeValue lattice_const_int(int64_t value, IRTypeKind type) {
    return LatticeValue{
        .kind = LATTICE_CONSTANT,
        .constant = {
            .is_valid = true,
            .type = type,
            .value = { .i64 = value }
        }
    };
}

LatticeValue lattice_const_float(double value, IRTypeKind type) {
    LatticeValue result = {
        .kind = LATTICE_CONSTANT,
        .constant = {
            .is_valid = true,
            .type = type,
            .value = {},
        }
    };
    if (type == IR_TYPE_F32) {
        result.constant.value.f32 = (float)value;
    } else {
        result.constant.value.f64 = value;
    }
    return result;
}

LatticeValue lattice_from_ir_value(IRValue* value) {
    if (!value) return lattice_bottom();
    
    auto const value_view = vj::IRValueView{value};
    auto const type_view = value_view.type();
    if (value_view.is_constant() && type_view) {
        switch (static_cast<IRTypeKind>(type_view.kind())) {
            case IR_TYPE_I1:
            case IR_TYPE_I8:
            case IR_TYPE_I16:
            case IR_TYPE_I32:
            case IR_TYPE_I64:
                return lattice_const_int(value_view.constant_int(), static_cast<IRTypeKind>(type_view.kind()));
            case IR_TYPE_F32:
            case IR_TYPE_F64:
                return lattice_const_float(value_view.constant_float(), static_cast<IRTypeKind>(type_view.kind()));
            default:
                break;
        }
    }
    
    // Non-constant values start as TOP (unknown)
    if (value_view.kind() == vj::IRValueKindEnum::Register ||
        value_view.kind() == vj::IRValueKindEnum::Argument) {
        return lattice_top();
    }
    
    return lattice_bottom();
}

static bool constants_equal(const ConstFoldResult* a, const ConstFoldResult* b) {
    if (!a->is_valid || !b->is_valid) return false;
    if (a->type != b->type) return false;
    
    switch (a->type) {
        case IR_TYPE_I1:
        case IR_TYPE_I8:
        case IR_TYPE_I16:
        case IR_TYPE_I32:
        case IR_TYPE_I64:
            return a->value.i64 == b->value.i64;
        case IR_TYPE_F32:
            return a->value.f32 == b->value.f32;
        case IR_TYPE_F64:
            return a->value.f64 == b->value.f64;
        default:
            return false;
    }
}

LatticeValue lattice_meet(const LatticeValue* a, const LatticeValue* b) {
    // TOP is the identity element
    if (a->kind == LATTICE_TOP) return *b;
    if (b->kind == LATTICE_TOP) return *a;
    
    // BOTTOM absorbs everything
    if (a->kind == LATTICE_BOTTOM) return lattice_bottom();
    if (b->kind == LATTICE_BOTTOM) return lattice_bottom();
    
    // Both are constants - check if equal
    if (constants_equal(&a->constant, &b->constant)) {
        return *a;
    }
    
    // Different constants -> BOTTOM
    return lattice_bottom();
}

bool lattice_equal(const LatticeValue* a, const LatticeValue* b) {
    if (a->kind != b->kind) return false;
    
    if (a->kind == LATTICE_CONSTANT) {
        return constants_equal(&a->constant, &b->constant);
    }
    
    return true;  // Both TOP or both BOTTOM
}

bool lattice_is_constant(const LatticeValue* value) {
    return (value != nullptr) && value->kind == LATTICE_CONSTANT && value->constant.is_valid;
}

IRValue* lattice_to_ir_value(const LatticeValue* lattice) {
    if (!lattice || lattice->kind != LATTICE_CONSTANT) return nullptr;
    return const_fold_result_to_value(&lattice->constant);
}

// Values materialized from the lattice are scratch values owned by this pass,
// not IR operands owned by a function/module.  Constant folding creates both
// the value and a fresh primitive type, so release both after each use.
static void destroy_temporary_const_value(IRValue* value) {
    if (!value) return;
    vj_heap_free(value->name);
    vj_heap_free(value->type);
    vj_heap_free(value);
}

// ============================================================================
// State Management
// ============================================================================

ConstPropState* const_prop_state_create(IRFunction* func) {
    if (!func) return nullptr;
    
    ConstPropState* state = static_cast<ConstPropState*>(vj_heap_calloc(1, sizeof(ConstPropState)));
    if (!state) return nullptr;
    
    state->func = func;
    
    // Allocate lattice values
    state->value_capacity = CONST_PROP_MAX_VALUES;
    state->value_lattice = static_cast<decltype(state->value_lattice)>(vj_heap_calloc(state->value_capacity, sizeof(LatticeValue)));
    if (!state->value_lattice) {
        vj_heap_free(state);
        return nullptr;
    }
    
    // Initialize all values to TOP
    for (size_t i = 0; i < state->value_capacity; i++) {
        state->value_lattice[i] = lattice_top();
    }
    
    // Allocate block reachability
    state->block_capacity = CONST_PROP_MAX_BLOCKS;
    state->block_reachable = static_cast<decltype(state->block_reachable)>(vj_heap_calloc(state->block_capacity, sizeof(bool)));
    if (!state->block_reachable) {
        vj_heap_free(state->value_lattice);
        vj_heap_free(state);
        return nullptr;
    }
    
    // Allocate SSA worklist
    state->ssa_worklist_capacity = CONST_PROP_MAX_VALUES;
    state->ssa_worklist = static_cast<decltype(state->ssa_worklist)>(vj_heap_calloc(state->ssa_worklist_capacity, sizeof(IRValue*)));
    if (!state->ssa_worklist) {
        vj_heap_free(state->block_reachable);
        vj_heap_free(state->value_lattice);
        vj_heap_free(state);
        return nullptr;
    }
    
    // Allocate CFG worklist
    state->cfg_worklist_capacity = CONST_PROP_MAX_BLOCKS;
    state->cfg_worklist = static_cast<decltype(state->cfg_worklist)>(vj_heap_calloc(state->cfg_worklist_capacity, sizeof(IRBasicBlock*)));
    if (!state->cfg_worklist) {
        vj_heap_free(state->ssa_worklist);
        vj_heap_free(state->block_reachable);
        vj_heap_free(state->value_lattice);
        vj_heap_free(state);
        return nullptr;
    }
    
    return state;
}

void const_prop_state_destroy(ConstPropState* state) {
    if (!state) return;
    
    vj_heap_free(state->value_lattice);
    vj_heap_free(state->block_reachable);
    vj_heap_free(state->ssa_worklist);
    vj_heap_free(state->cfg_worklist);
    vj_heap_free(state);
}

void const_prop_state_reset(ConstPropState* state, IRFunction* func) {
    if (!state) return;
    
    state->func = func;
    state->value_count = 0;
    state->block_count = 0;
    state->ssa_worklist_size = 0;
    state->cfg_worklist_size = 0;
    
    // Reset lattice to TOP
    for (size_t i = 0; i < state->value_capacity; i++) {
        state->value_lattice[i] = lattice_top();
    }
    
    // Reset reachability
    memset(state->block_reachable, 0, state->block_capacity * sizeof(bool));
}

// ============================================================================
// Value and Block Access
// ============================================================================

LatticeValue const_prop_get_value(ConstPropState* state, IRValue* value) {
    if (!state || !value) return lattice_bottom();
    
    // Constants always have constant lattice values
    auto const value_view = vj::IRValueView{value};
    if (value_view.is_constant()) {
        return lattice_from_ir_value(value);
    }
    
    // Look up by value ID
    uint32_t const value_id = value_view.id();
    if (value_id < state->value_capacity) {
        return state->value_lattice[value_id];
    }
    
    return lattice_top();
}

bool const_prop_set_value(ConstPropState* state, IRValue* value,
                          const LatticeValue* lattice) {
    if (!state || !value || !lattice) return false;
    uint32_t const value_id = vj::IRValueView{value}.id();
    if (value_id >= state->value_capacity) return false;
    
    // Check if value changed (only lowering in lattice is allowed)
    LatticeValue const old = state->value_lattice[value_id];

    if (lattice_equal(&old, lattice)) {
        return false;  // No change
    }
    
    // Lattice can only go down: TOP -> CONSTANT -> BOTTOM
    if (old.kind == LATTICE_BOTTOM) {
        return false;  // Already at bottom, can't change
    }
    
    if (old.kind == LATTICE_CONSTANT && lattice->kind == LATTICE_TOP) {
        return false;  // Can't go up
    }
    
    state->value_lattice[value_id] = *lattice;
    
    if (value_id >= state->value_count) {
        state->value_count = value_id + 1;
    }
    
    return true;
}

bool const_prop_is_reachable(ConstPropState* state, IRBasicBlock* block) {
    if (!state || !block) return false;
    if (block->id >= state->block_capacity) return false;
    return state->block_reachable[block->id];
}

bool const_prop_mark_reachable(ConstPropState* state, IRBasicBlock* block) {
    if (!state || !block) return false;
    if (block->id >= state->block_capacity) return false;
    
    if (state->block_reachable[block->id]) {
        return false;  // Already reachable
    }
    
    state->block_reachable[block->id] = true;
    
    if (block->id >= state->block_count) {
        state->block_count = block->id + 1;
    }
    
    return true;
}

// ============================================================================
// Worklist Operations
// ============================================================================

void const_prop_add_to_ssa_worklist(ConstPropState* state, IRValue* value) {
    if (!state || !value) return;
    if (state->ssa_worklist_size >= state->ssa_worklist_capacity) return;
    
    // Check if already in worklist (simple linear search)
    for (size_t i = 0; i < state->ssa_worklist_size; i++) {
        if (state->ssa_worklist[i] == value) return;
    }
    
    state->ssa_worklist[state->ssa_worklist_size++] = value;
}

void const_prop_add_to_cfg_worklist(ConstPropState* state, IRBasicBlock* block) {
    if (!state || !block) return;
    if (state->cfg_worklist_size >= state->cfg_worklist_capacity) return;
    
    // Check if already in worklist
    for (size_t i = 0; i < state->cfg_worklist_size; i++) {
        if (state->cfg_worklist[i] == block) return;
    }
    
    state->cfg_worklist[state->cfg_worklist_size++] = block;
}

// ============================================================================
// Instruction Evaluation
// ============================================================================

LatticeValue const_prop_eval_phi(IRInstruction* inst, ConstPropState* state) {
    if (!inst || !state || vj::IRInstructionView{inst}.opcode() != vj::IROpcodeEnum::Phi) {
        return lattice_bottom();
    }
    
    LatticeValue result = lattice_top();
    
    auto const inst_view = vj::IRInstructionView{inst};
    auto const phi_blocks = inst_view.phi_blocks();
    auto const phi_values = inst_view.phi_values();
    for (size_t i = 0; i < phi_values.size(); i++) {
        IRBasicBlock* pred = phi_blocks[i];
        IRValue* val = phi_values[i];
        
        // Only consider reachable predecessors
        if (!const_prop_is_reachable(state, pred)) {
            continue;
        }

        LatticeValue const incoming = const_prop_get_value(state, val);
        result = lattice_meet(&result, &incoming);
        
        // Early exit if we hit BOTTOM
        if (result.kind == LATTICE_BOTTOM) {
            break;
        }
    }
    
    return result;
}

LatticeValue const_prop_eval_instruction(IRInstruction* inst,
                                         ConstPropState* state) {
    if (!inst || !state) return lattice_bottom();
    
    // Handle phi specially
    auto const inst_view = vj::IRInstructionView{inst};
    if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
        return const_prop_eval_phi(inst, state);
    }
    
    // For other instructions, try to fold if all operands are constant
    bool all_constant = true;
    
    auto const operands = inst_view.operands();
    for (size_t i = 0; i < operands.size(); i++) {
        if (!operands[i]) continue;

        LatticeValue const op_lat = const_prop_get_value(state, operands[i]);
        if (op_lat.kind == LATTICE_BOTTOM) {
            return lattice_bottom();  // Any BOTTOM operand -> BOTTOM result
        }
        if (op_lat.kind == LATTICE_TOP) {
            all_constant = false;  // Not yet known
        }
    }
    
    if (!all_constant) {
        return lattice_top();  // Wait until all operands are known
    }
    
    // All operands are constant - try to fold
    // First, create temporary IR values with the constant values
    IRValue* const_operands[4] = {nullptr};

    for (size_t i = 0; i < operands.size() && i < 4; i++) {
        if (!operands[i]) continue;

        LatticeValue const op_lat = const_prop_get_value(state, operands[i]);
        if (op_lat.kind == LATTICE_CONSTANT) {
            const_operands[i] = lattice_to_ir_value(&op_lat);
        } else {
            const_operands[i] = operands[i];
        }
    }
    
    // Try to fold the instruction
    IRValue* folded = nullptr;
    
    // Create a temporary instruction with constant operands
    IRInstruction temp_inst = *inst;
    for (size_t i = 0; i < operands.size() && i < 4; i++) {
        if (const_operands[i]) {
            temp_inst.operands[i] = const_operands[i];
        }
    }

    ConstFoldConfig const fold_cfg = const_fold_default_config();
    if (const_fold_instruction(&temp_inst, &fold_cfg, &folded) && folded) {
        LatticeValue const folded_lattice = lattice_from_ir_value(folded);
        destroy_temporary_const_value(folded);
        for (size_t i = 0; i < operands.size() && i < 4; i++) {
            if (const_operands[i] && const_operands[i] != operands[i]) {
                destroy_temporary_const_value(const_operands[i]);
            }
        }
        return folded_lattice;
    }

    for (size_t i = 0; i < operands.size() && i < 4; i++) {
        if (const_operands[i] && const_operands[i] != operands[i]) {
            destroy_temporary_const_value(const_operands[i]);
        }
    }
    
    // Couldn't fold - check specific opcodes
    switch (static_cast<IROpcode>(inst_view.opcode())) {
        case IR_COPY:
            // Copy just propagates the value
            if (!operands.empty() && operands[0]) {
                return const_prop_get_value(state, operands[0]);
            }
            break;
        
        case IR_LOAD:
        case IR_CALL:
        case IR_ALLOCA:
            // These produce unknown values
            return lattice_bottom();
        
        default:
            break;
    }
    
    // If we have constant operands but couldn't fold, result is BOTTOM
    return lattice_bottom();
}

void const_prop_eval_branch(IRInstruction* inst, ConstPropState* state,
                            bool* true_executable, bool* false_executable) {
    if (!inst || !state || !true_executable || !false_executable) return;
    
    // Default: both edges executable
    *true_executable = true;
    *false_executable = true;
    
    auto const inst_view = vj::IRInstructionView{inst};
    if (inst_view.opcode() != vj::IROpcodeEnum::Branch) return;

    IRValue* cond = const_cast<IRValue*>(inst_view.branch_condition().raw());
    if (!cond) return;

    LatticeValue const cond_lat = const_prop_get_value(state, cond);

    if (cond_lat.kind == LATTICE_CONSTANT) {
        int64_t const val = cond_lat.constant.value.i64;
        if (val != 0) {
            *true_executable = true;
            *false_executable = false;
        } else {
            *true_executable = false;
            *false_executable = true;
        }
    }
    // If TOP or BOTTOM, both edges are executable
}

// ============================================================================
// Main Analysis Algorithm
// ============================================================================

static void initialize_analysis(ConstPropState* state) {
    if (!state || !state->func) return;

    auto const func_view = vj::IRFunctionView{state->func};

    // Initialize function parameters to BOTTOM (unknown)
    for (IRValue* parameter : func_view.parameters()) {
        if (parameter) {
            LatticeValue const bottom = {.kind = LATTICE_BOTTOM,
                                         .constant = {.is_valid = false, .type = IR_TYPE_VOID, .value = {}}};
            const_prop_set_value(state, parameter, &bottom);
        }
    }
    
    // Mark entry block as reachable
    auto const entry_block = func_view.entry_block();
    if (entry_block) {
        auto const entry = const_cast<IRBasicBlock*>(entry_block.raw());
        const_prop_mark_reachable(state, entry);
        const_prop_add_to_cfg_worklist(state, entry);
    }
}

static void process_block(IRBasicBlock* block, ConstPropState* state) {
    if (!block || !state) return;
    
    // Process all instructions in the block
    IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
    while (inst) {
        auto const inst_view = vj::IRInstructionView{inst};
        IRValue* const result_value = const_cast<IRValue*>(inst_view.result().raw());
        // Evaluate instruction
        if (result_value) {
            LatticeValue const result = const_prop_eval_instruction(inst, state);

            if (const_prop_set_value(state, result_value, &result)) {
                // Value changed - add users to worklist
                const_prop_add_to_ssa_worklist(state, result_value);
            }
        }
        
        // Handle terminator
        if (inst_view.opcode() == vj::IROpcodeEnum::Jump) {
            // Unconditional jump
            auto const true_block = inst_view.branch_true_block();
            if (true_block) {
                auto const target = const_cast<IRBasicBlock*>(true_block.raw());
                if (const_prop_mark_reachable(state, target)) {
                    const_prop_add_to_cfg_worklist(state, target);
                }
            }
        } else if (inst_view.opcode() == vj::IROpcodeEnum::Branch) {
            // Conditional branch
            bool true_exec;
            bool false_exec;
            const_prop_eval_branch(inst, state, &true_exec, &false_exec);
            
            auto const true_block = inst_view.branch_true_block();
            if (true_exec && true_block) {
                auto const target = const_cast<IRBasicBlock*>(true_block.raw());
                if (const_prop_mark_reachable(state, target)) {
                    const_prop_add_to_cfg_worklist(state, target);
                }
            }
            auto const false_block = inst_view.branch_false_block();
            if (false_exec && false_block) {
                auto const target = const_cast<IRBasicBlock*>(false_block.raw());
                if (const_prop_mark_reachable(state, target)) {
                    const_prop_add_to_cfg_worklist(state, target);
                }
            }
        }
        
        inst = const_cast<IRInstruction*>(inst_view.next().raw());
    }
}

static void propagate_to_users(IRValue* value, ConstPropState* state) {
    if (!value || !state || !state->func) return;
    
    // Find all uses of this value and re-evaluate them
    IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{state->func}.first_block().raw());
    while (block) {
        if (!const_prop_is_reachable(state, block)) {
            block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
            continue;
        }
        
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            bool uses_value = false;
            
            // Check operands
            auto const operands = inst_view.operands();
            for (IRValue* operand : operands) {
                if (operand == value) {
                    uses_value = true;
                    break;
                }
            }
            
            // Check phi values
            if (!uses_value && inst_view.opcode() == vj::IROpcodeEnum::Phi) {
                for (IRValue* phi_value : inst_view.phi_values()) {
                    if (phi_value == value) {
                        uses_value = true;
                        break;
                    }
                }
            }
            
            IRValue* const result_value = const_cast<IRValue*>(inst_view.result().raw());
            if (uses_value && result_value) {
                LatticeValue const result = const_prop_eval_instruction(inst, state);
                if (const_prop_set_value(state, result_value, &result)) {
                    const_prop_add_to_ssa_worklist(state, result_value);
                }
            }
            
            // Check if this affects branch target reachability
            if (uses_value && inst_view.opcode() == vj::IROpcodeEnum::Branch) {
                bool true_exec;
                bool false_exec;
                const_prop_eval_branch(inst, state, &true_exec, &false_exec);
                
                auto const true_block = inst_view.branch_true_block();
                if (true_exec && true_block) {
                    auto const target = const_cast<IRBasicBlock*>(true_block.raw());
                    if (const_prop_mark_reachable(state, target)) {
                        const_prop_add_to_cfg_worklist(state, target);
                    }
                }
                auto const false_block = inst_view.branch_false_block();
                if (false_exec && false_block) {
                    auto const target = const_cast<IRBasicBlock*>(false_block.raw());
                    if (const_prop_mark_reachable(state, target)) {
                        const_prop_add_to_cfg_worklist(state, target);
                    }
                }
            }
            
            inst = const_cast<IRInstruction*>(inst_view.next().raw());
        }
        block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
    }
}

static void run_analysis(ConstPropState* state, size_t max_iterations) {
    if (!state) return;
    
    size_t iteration = 0;
    
    while (iteration < max_iterations) {
        bool progress = false;
        
        // Process CFG worklist
        while (state->cfg_worklist_size > 0) {
            IRBasicBlock* block = state->cfg_worklist[--state->cfg_worklist_size];
            process_block(block, state);
            progress = true;
        }
        
        // Process SSA worklist
        while (state->ssa_worklist_size > 0) {
            IRValue* value = state->ssa_worklist[--state->ssa_worklist_size];
            propagate_to_users(value, state);
            progress = true;
        }
        
        if (!progress) {
            break;  // Fixed point reached
        }
        
        iteration++;
    }
}

// ============================================================================
// Transformation
// ============================================================================

size_t const_prop_replace_uses(IRValue* old_value, IRValue* constant,
                               IRFunction* func) {
    if (!old_value || !constant || !func) return 0;
    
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
                    inst->operands[i] = constant;
                    replaced++;
                }
            }
            
            // Replace in phi values
            if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
                auto const phi_values = inst_view.phi_values();
                for (size_t i = 0; i < phi_values.size(); i++) {
                    if (phi_values[i] == old_value) {
                        inst->phi.values[i] = constant;
                        replaced++;
                    }
                }
            }
            
            // Replace in call args
            if (inst_view.opcode() == vj::IROpcodeEnum::Call) {
                auto const call_arguments = inst_view.call_arguments();
                for (size_t i = 0; i < call_arguments.size(); i++) {
                    if (call_arguments[i] == old_value) {
                        inst->call.args[i] = constant;
                        replaced++;
                    }
                }
            }
            
            // Replace branch condition
            if (inst_view.opcode() == vj::IROpcodeEnum::Branch) {
                if (inst_view.branch_condition().raw() == old_value) {
                    inst->branch.condition = constant;
                    replaced++;
                }
            }
            
            inst = const_cast<IRInstruction*>(inst_view.next().raw());
        }
        block = vj::IRBlockView{block}.next().raw();
    }
    
    return replaced;
}

size_t const_prop_apply_results(ConstPropState* state, ConstPropStats* stats_out) {
    if (!state || !state->func) return 0;
    
    ConstPropStats stats = {};
    size_t total_replaced = 0;
    
    // Find all SSA values that are constant and replace their uses
    IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{state->func}.first_block().raw());
    while (block) {
        if (!const_prop_is_reachable(state, block)) {
            stats.unreachable_blocks++;
            block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
            continue;
        }
        
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            IRValue* const result_value = const_cast<IRValue*>(inst_view.result().raw());
            if (result_value) {
                LatticeValue const lat = const_prop_get_value(state, result_value);

                if (lattice_is_constant(&lat)) {
                    IRValue* constant = lattice_to_ir_value(&lat);
                    if (constant) {
                        size_t const replaced =
                            const_prop_replace_uses(result_value, constant, state->func);

                        if (replaced > 0) {
                            stats.values_made_constant++;
                            stats.instructions_replaced += replaced;
                            total_replaced += replaced;
                        } else {
                            destroy_temporary_const_value(constant);
                        }
                    }
                }
            }
            
            // Count phi simplifications
            if (inst_view.opcode() == vj::IROpcodeEnum::Phi && result_value) {
                LatticeValue const lat = const_prop_get_value(state, result_value);
                if (lattice_is_constant(&lat)) {
                    stats.phi_nodes_simplified++;
                }
            }
            
            // Count branch simplifications
            if (inst_view.opcode() == vj::IROpcodeEnum::Branch) {
                bool true_exec;
                bool false_exec;
                const_prop_eval_branch(inst, state, &true_exec, &false_exec);
                if (!true_exec || !false_exec) {
                    stats.branches_simplified++;
                }
            }
            
            inst = const_cast<IRInstruction*>(inst_view.next().raw());
        }
        block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
    }
    
    if (stats_out) {
        *stats_out = stats;
    }
    
    return total_replaced;
}

// ============================================================================
// Main API
// ============================================================================

bool const_prop_function(IRFunction* func, const ConstPropConfig* config,
                         ConstPropStats* stats_out) {
    if (!func) return false;

    ConstPropConfig const cfg = config ? *config : const_prop_default_config();

    // Create analysis state
    ConstPropState* state = const_prop_state_create(func);
    if (!state) return false;
    
    // Initialize and run analysis
    initialize_analysis(state);
    run_analysis(state, cfg.max_iterations);
    
    // Apply results
    ConstPropStats stats = {};
    size_t const replaced = const_prop_apply_results(state, &stats);

    if (stats_out) {
        *stats_out = stats;
    }
    
    const_prop_state_destroy(state);
    
    return replaced > 0;
}

bool const_prop_module(IRModule* module, const ConstPropConfig* config,
                       ConstPropStats* stats_out) {
    if (!module) return false;
    
    ConstPropStats total_stats = {};
    bool changed = false;
    
    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        ConstPropStats func_stats = {};
        if (const_prop_function(func, config, &func_stats)) {
            changed = true;
            total_stats.values_made_constant += func_stats.values_made_constant;
            total_stats.instructions_replaced += func_stats.instructions_replaced;
            total_stats.branches_simplified += func_stats.branches_simplified;
            total_stats.unreachable_blocks += func_stats.unreachable_blocks;
            total_stats.phi_nodes_simplified += func_stats.phi_nodes_simplified;
        }
        func = const_cast<IRFunction*>(vj::IRFunctionView{func}.next().raw());
    }
    
    if (stats_out) {
        *stats_out = total_stats;
    }
    
    return changed;
}

size_t const_prop_iterative(IRFunction* func, size_t max_iterations) {
    if (!func) return 0;
    
    size_t iteration = 0;
    bool changed = true;

    ConstFoldConfig const fold_cfg = const_fold_default_config();
    ConstPropConfig const prop_cfg = const_prop_default_config();

    while (changed && iteration < max_iterations) {
        changed = false;
        
        // Run constant propagation
        if (const_prop_function(func, &prop_cfg, nullptr)) {
            changed = true;
        }
        
        // Run constant folding
        if (const_fold_function(func, &fold_cfg, nullptr)) {
            changed = true;
        }
        
        iteration++;
    }
    
    return iteration;
}

// ============================================================================
// Worklist Processing (for external use)
// ============================================================================

bool const_prop_process_ssa_worklist(ConstPropState* state) {
    if (!state || state->ssa_worklist_size == 0) return true;
    
    IRValue* value = state->ssa_worklist[--state->ssa_worklist_size];
    propagate_to_users(value, state);
    
    return state->ssa_worklist_size == 0;
}

bool const_prop_process_cfg_worklist(ConstPropState* state) {
    if (!state || state->cfg_worklist_size == 0) return true;
    
    IRBasicBlock* block = state->cfg_worklist[--state->cfg_worklist_size];
    process_block(block, state);
    
    return state->cfg_worklist_size == 0;
}

// ============================================================================
// Debug and Verification
// ============================================================================

void const_prop_print_state(const ConstPropState* state) {
    if (!state) {
        printf("Constant Propagation State: nullptr\n");
        return;
    }
    
    printf("Constant Propagation State:\n");
    printf("  Function: %s\n", state->func ? state->func->name : "nullptr");
    printf("  Values tracked: %zu\n", state->value_count);
    printf("  Blocks tracked: %zu\n", state->block_count);
    printf("  SSA worklist size: %zu\n", state->ssa_worklist_size);
    printf("  CFG worklist size: %zu\n", state->cfg_worklist_size);
    
    printf("\n  Lattice values:\n");
    for (size_t i = 0; i < state->value_count; i++) {
        LatticeValue const lat = state->value_lattice[i];
        printf("    v%zu: ", i);
        switch (lat.kind) {
            case LATTICE_TOP:
                printf("TOP\n");
                break;
            case LATTICE_BOTTOM:
                printf("BOTTOM\n");
                break;
            case LATTICE_CONSTANT:
                if (lat.constant.type >= IR_TYPE_I1 && lat.constant.type <= IR_TYPE_I64) {
                    printf("CONST(%lld)\n", (long long)lat.constant.value.i64);
                } else {
                    printf("CONST(%f)\n", lat.constant.value.f64);
                }
                break;
        }
    }
}

void const_prop_print_stats(const ConstPropStats* stats) {
    if (!stats) return;
    
    printf("Constant Propagation Statistics:\n");
    printf("  Values made constant:    %zu\n", stats->values_made_constant);
    printf("  Instructions replaced:   %zu\n", stats->instructions_replaced);
    printf("  Branches simplified:     %zu\n", stats->branches_simplified);
    printf("  Unreachable blocks:      %zu\n", stats->unreachable_blocks);
    printf("  Phi nodes simplified:    %zu\n", stats->phi_nodes_simplified);
    printf("  Iterations used:         %zu\n", stats->iterations_used);
}

bool const_prop_verify(const ConstPropState* state) {
    if (!state) return false;
    if (!state->func) return false;
    if (!state->value_lattice) return false;
    if (!state->block_reachable) return false;
    
    // Verify lattice values are consistent
    for (size_t i = 0; i < state->value_count; i++) {
        LatticeValue const lat = state->value_lattice[i];
        if (lat.kind == LATTICE_CONSTANT && !lat.constant.is_valid) {
            return false;  // Constant but no valid value
        }
    }
    
    return true;
}

} // namespace vj::codegen
