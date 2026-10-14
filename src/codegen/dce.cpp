/**
 * @file dce.c
 * @brief Dead Code Elimination implementation
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/dce.hpp"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "vj/dce_impl.hpp"

#define dce_default_config dce_default_config_impl
#define dce_aggressive_config dce_aggressive_config_impl
#define liveness_create liveness_create_impl
#define liveness_destroy liveness_destroy_impl
#define liveness_is_live liveness_is_live_impl
#define liveness_mark_live liveness_mark_live_impl
#define liveness_is_reachable liveness_is_reachable_impl
#define liveness_mark_reachable liveness_mark_reachable_impl
#define dce_has_side_effects dce_has_side_effects_impl
#define dce_is_terminator dce_is_terminator_impl
#define dce_is_critical dce_is_critical_impl
#define dce_result_is_used dce_result_is_used_impl
#define dce_simple dce_simple_impl
#define dce_simple_module dce_simple_module_impl
#define dce_aggressive dce_aggressive_impl
#define dce_aggressive_module dce_aggressive_module_impl
#define dce_compute_reachable dce_compute_reachable_impl
#define dce_remove_unreachable_blocks dce_remove_unreachable_blocks_impl
#define dce_simplify_unreachable_branches dce_simplify_unreachable_branches_impl
#define dce_function dce_function_impl
#define dce_module dce_module_impl
#define dce_print_stats dce_print_stats_impl
#define dce_print_liveness dce_print_liveness_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

DCEConfig dce_default_config(void) {
    return DCEConfig{.remove_unreachable_blocks = true,
                       .remove_dead_stores = false,
                       .remove_dead_branches = true,
                       .preserve_side_effects = true,
                       .aggressive_mode = false};
}

DCEConfig dce_aggressive_config(void) {
    return DCEConfig{.remove_unreachable_blocks = true,
                       .remove_dead_stores = true,
                       .remove_dead_branches = true,
                       .preserve_side_effects = true,
                       .aggressive_mode = true};
}

// ============================================================================
// Liveness Analysis
// ============================================================================

LivenessInfo* liveness_create(IRFunction* func) {
    if (!func) {
        return nullptr;
    }

    LivenessInfo* info = static_cast<LivenessInfo*>(vj_heap_calloc(1, sizeof(LivenessInfo)));
    if (!info) {
        return nullptr;
    }

    // Count blocks
    size_t block_count = 0;
    IRBasicBlock const* block = vj::IRFunctionView{func}.first_block().raw();
    while (block) {
        uint32_t const block_id = vj::IRBlockView{block}.id();
        if (block_id >= block_count) {
            block_count = block_id + 1;
        }
        block = vj::IRBlockView{block}.next().raw();
    }

    info->block_count = block_count > 0 ? block_count : 16;
    info->block_reachable = static_cast<bool*>(vj_heap_calloc(info->block_count, sizeof(bool)));

    // Initial capacity for live values
    info->capacity = 64;
    info->live_values = static_cast<IRValue**>(vj_heap_calloc(info->capacity, sizeof(IRValue*)));
    info->live_count = 0;

    return info;
}

void liveness_destroy(LivenessInfo* info) {
    if (!info) {
        return;
    }
    vj_heap_free(info->live_values);
    vj_heap_free(info->block_reachable);
    vj_heap_free(info);
}

bool liveness_is_live(LivenessInfo* info, IRValue* value) {
    if (!info || !value) {
        return false;
    }

    for (size_t i = 0; i < info->live_count; i++) {
        if (info->live_values[i] == value) {
            return true;
        }
    }
    return false;
}

void liveness_mark_live(LivenessInfo* info, IRValue* value) {
    if (!info || !value) {
        return;
    }

    // Already marked?
    if (liveness_is_live(info, value)) {
        return;
    }

    // Grow if needed
    if (info->live_count >= info->capacity) {
        size_t const new_cap = info->capacity * 2;
        IRValue** new_arr =
            static_cast<IRValue**>(vj_heap_realloc(info->live_values, new_cap * sizeof(IRValue*)));
        if (!new_arr) {
            return;
        }
        info->live_values = new_arr;
        info->capacity = new_cap;
    }

    info->live_values[info->live_count++] = value;
}

bool liveness_is_reachable(LivenessInfo* info, IRBasicBlock* block) {
    if (!info || !block) {
        return false;
    }
    uint32_t const block_id = vj::IRBlockView{block}.id();
    if (block_id >= info->block_count) {
        return false;
    }
    return info->block_reachable[block_id];
}

void liveness_mark_reachable(LivenessInfo* info, IRBasicBlock* block) {
    if (!info || !block) {
        return;
    }

    // Grow if needed
    uint32_t const block_id = vj::IRBlockView{block}.id();
    if (block_id >= info->block_count) {
        size_t const new_count = block_id + 16;
        bool* new_arr =
            static_cast<bool*>(vj_heap_realloc(info->block_reachable, new_count * sizeof(bool)));
        if (!new_arr) {
            return;
        }
        memset(new_arr + info->block_count, 0, (new_count - info->block_count) * sizeof(bool));
        info->block_reachable = new_arr;
        info->block_count = new_count;
    }

    info->block_reachable[block_id] = true;
}

// ============================================================================
// Instruction Properties
// ============================================================================

bool dce_has_side_effects(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    switch (static_cast<IROpcode>(vj::IRInstructionView{inst}.opcode())) {
        case IR_STORE:
        case IR_CALL:
        case IR_RET:
        case IR_JUMP:
        case IR_BRANCH:
            return true;

            // I/O operations (if any)
            // case IR_PRINT: return true;

        default:
            return false;
    }
}

bool dce_is_terminator(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    switch (static_cast<IROpcode>(vj::IRInstructionView{inst}.opcode())) {
        case IR_RET:
        case IR_JUMP:
        case IR_BRANCH:
            return true;
        default:
            return false;
    }
}

bool dce_is_critical(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    // Terminators are always critical
    if (dce_is_terminator(inst)) {
        return true;
    }

    // Side effects are critical (unless we're doing aggressive DCE)
    if (dce_has_side_effects(inst)) {
        return true;
    }

    return false;
}

bool dce_result_is_used(IRInstruction* inst, IRFunction* func) {
    if (!inst || !func) {
        return false;
    }
    auto const inst_view = vj::IRInstructionView{inst};
    if (!inst_view.result()) {
        return true;  // No result means always "used"
    }

    IRValue const* result = inst_view.result().raw();

    // Search all instructions for uses of this result
    IRBasicBlock const* block = vj::IRFunctionView{func}.first_block().raw();
    while (block) {
        IRInstruction const* check = vj::IRBlockView{block}.first_instruction().raw();
        while (check) {
            auto const check_view = vj::IRInstructionView{check};
            if (check == inst) {
                check = check_view.next().raw();
                continue;
            }

            // Check operands
            for (IRValue* operand : check_view.operands()) {
                if (operand == result) {
                    return true;
                }
            }

            // Check phi values
            if (check_view.opcode() == vj::IROpcodeEnum::Phi) {
                for (IRValue* phi_value : check_view.phi_values()) {
                    if (phi_value == result) {
                        return true;
                    }
                }
            }

            // Check call args
            if (check_view.opcode() == vj::IROpcodeEnum::Call) {
                for (IRValue* argument : check_view.call_arguments()) {
                    if (argument == result) {
                        return true;
                    }
                }
            }

            // Check branch condition
            if (check_view.opcode() == vj::IROpcodeEnum::Branch) {
                if (check_view.branch_condition().raw() == result) {
                    return true;
                }
            }

            check = check_view.next().raw();
        }
        block = vj::IRBlockView{block}.next().raw();
    }

    return false;
}

// ============================================================================
// Simple DCE
// ============================================================================

static bool remove_dead_instruction(IRFunction* func, IRInstruction* inst, IRBasicBlock* block) {
    if (!func || !inst || !block) {
        return false;
    }

    // Unlink from block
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

    if (func->parent) {
        IRModule* module = func->parent;
        if (module->detached_instruction_count == module->detached_instruction_capacity) {
            size_t const next_capacity = module->detached_instruction_capacity == 0
                ? 16
                : module->detached_instruction_capacity * 2;
            IRInstruction** next = static_cast<IRInstruction**>(vj_heap_realloc(
                module->detached_instructions, next_capacity * sizeof(IRInstruction*)));
            if (next) {
                module->detached_instructions = next;
                module->detached_instruction_capacity = next_capacity;
            }
        }
        if (module->detached_instruction_count < module->detached_instruction_capacity) {
            module->detached_instructions[module->detached_instruction_count++] = inst;
        }
    }

    // The instruction is kept for module-level cleanup because other IR
    // structures may still retain its values until the pass completes.

    return true;
}

bool dce_simple(IRFunction* func, const DCEConfig* config, DCEStats* stats_out) {
    if (!func) {
        return false;
    }

    DCEConfig const cfg = config ? *config : dce_default_config();
    DCEStats stats{};
    bool changed = true;
    bool any_changed = false;

    // Iterate until no more dead code
    while (changed) {
        changed = false;

        IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
        while (block) {
            IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
            while (inst) {
                IRInstruction* next = const_cast<IRInstruction*>(vj::IRInstructionView{inst}.next().raw());

                // Skip critical instructions
                if (dce_is_critical(inst)) {
                    inst = next;
                    continue;
                }

                // Skip if preserving side effects
                if (cfg.preserve_side_effects && dce_has_side_effects(inst)) {
                    inst = next;
                    continue;
                }

                // Check if result is used
                if (!dce_result_is_used(inst, func)) {
                    remove_dead_instruction(func, inst, block);
                    stats.instructions_removed++;
                    changed = true;
                    any_changed = true;
                }

                inst = next;
            }
            block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
        }
    }

    if (stats_out) {
        *stats_out = stats;
    }

    return any_changed;
}

bool dce_simple_module(IRModule* module, const DCEConfig* config, DCEStats* stats_out) {
    if (!module) {
        return false;
    }

    DCEStats total{};
    bool changed = false;

    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        DCEStats func_stats{};
        if (dce_simple(func, config, &func_stats)) {
            changed = true;
            total.instructions_removed += func_stats.instructions_removed;
            total.blocks_removed += func_stats.blocks_removed;
            total.branches_simplified += func_stats.branches_simplified;
            total.phi_operands_removed += func_stats.phi_operands_removed;
        }
        func = const_cast<IRFunction*>(vj::IRFunctionView{func}.next().raw());
    }

    if (stats_out) {
        *stats_out = total;
    }

    return changed;
}

// ============================================================================
// Aggressive DCE (Mark-Sweep)
// ============================================================================

static void mark_operands_live(IRInstruction* inst, LivenessInfo* info) {
    if (!inst || !info) {
        return;
    }

    auto const inst_view = vj::IRInstructionView{inst};
    // Mark operands
    for (IRValue* operand : inst_view.operands()) {
        if (operand) {
            liveness_mark_live(info, operand);
        }
    }

    // Mark phi values
    if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
        for (IRValue* phi_value : inst_view.phi_values()) {
            if (phi_value) {
                liveness_mark_live(info, phi_value);
            }
        }
    }

    // Mark call args
    if (inst_view.opcode() == vj::IROpcodeEnum::Call) {
        for (IRValue* argument : inst_view.call_arguments()) {
            if (argument) {
                liveness_mark_live(info, argument);
            }
        }
    }

    // Mark branch condition
    if (inst_view.opcode() == vj::IROpcodeEnum::Branch && inst_view.branch_condition()) {
        liveness_mark_live(info, const_cast<IRValue*>(inst_view.branch_condition().raw()));
    }
}

static IRInstruction* find_defining_instruction(IRValue* value, IRFunction* func) {
    if (!value || !func) {
        return nullptr;
    }

    IRBasicBlock const* block = vj::IRFunctionView{func}.first_block().raw();
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            if (vj::IRInstructionView{inst}.result().raw() == value) {
                return inst;
            }
            inst = const_cast<IRInstruction*>(vj::IRInstructionView{inst}.next().raw());
        }
        block = vj::IRBlockView{block}.next().raw();
    }

    return nullptr;
}

bool dce_aggressive(IRFunction* func, const DCEConfig* config, DCEStats* stats_out) {
    if (!func) {
        return false;
    }

    DCEConfig const cfg = config ? *config : dce_aggressive_config();
    (void)cfg;  // May be used for additional options

    DCEStats stats{};

    // Create liveness info
    LivenessInfo* info = liveness_create(func);
    if (!info) {
        return false;
    }

    // Mark critical instructions and their operands
    IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            if (dce_is_critical(inst)) {
                if (inst_view.result()) {
                    liveness_mark_live(info, const_cast<IRValue*>(inst_view.result().raw()));
                }
                mark_operands_live(inst, info);
            }
            inst = const_cast<IRInstruction*>(inst_view.next().raw());
        }
        block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
    }

    // Propagate liveness through operands
    bool changed = true;
    while (changed) {
        changed = false;

        // For each live value, find its defining instruction and mark its operands
        for (size_t i = 0; i < info->live_count; i++) {
            IRValue* live_val = info->live_values[i];
            IRInstruction* def = find_defining_instruction(live_val, func);

            if (def) {
                size_t const old_count = info->live_count;
                mark_operands_live(def, info);
                if (info->live_count > old_count) {
                    changed = true;
                }
            }
        }
    }

    // Remove dead instructions
    bool any_removed = false;
    block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            IRInstruction* next = const_cast<IRInstruction*>(inst_view.next().raw());

            // Skip terminators
            if (dce_is_terminator(inst)) {
                inst = next;
                continue;
            }

            // Skip instructions with side effects
            if (dce_has_side_effects(inst)) {
                inst = next;
                continue;
            }

            // Check if result is live
            if (inst_view.result() &&
                !liveness_is_live(info, const_cast<IRValue*>(inst_view.result().raw()))) {
                remove_dead_instruction(func, inst, block);
                stats.instructions_removed++;
                any_removed = true;
            }

            inst = next;
        }
        block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
    }

    liveness_destroy(info);

    if (stats_out) {
        *stats_out = stats;
    }

    return any_removed;
}

bool dce_aggressive_module(IRModule* module, const DCEConfig* config, DCEStats* stats_out) {
    if (!module) {
        return false;
    }

    DCEStats total{};
    bool changed = false;

    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        DCEStats func_stats{};
        if (dce_aggressive(func, config, &func_stats)) {
            changed = true;
            total.instructions_removed += func_stats.instructions_removed;
            total.blocks_removed += func_stats.blocks_removed;
        }
        func = const_cast<IRFunction*>(vj::IRFunctionView{func}.next().raw());
    }

    if (stats_out) {
        *stats_out = total;
    }

    return changed;
}

// ============================================================================
// Unreachable Code Elimination
// ============================================================================

void dce_compute_reachable(IRFunction* func, LivenessInfo* info) {
    if (!func || !info) {
        return;
    }
    auto const func_view = vj::IRFunctionView{func};
    auto const entry_block = func_view.entry_block();
    if (!entry_block) {
        return;
    }

    // BFS from entry block
    IRBasicBlock** worklist = static_cast<IRBasicBlock**>(vj_heap_calloc(256, sizeof(IRBasicBlock*)));
    size_t worklist_size = 0;
    size_t worklist_cap = 256;

    IRBasicBlock* const entry = const_cast<IRBasicBlock*>(entry_block.raw());
    worklist[worklist_size++] = entry;
    liveness_mark_reachable(info, entry);

    while (worklist_size > 0) {
        IRBasicBlock const* block = worklist[--worklist_size];

        // Find terminator and add successors
        IRInstruction const* term = vj::IRBlockView{block}.last_instruction().raw();
        if (!term) {
            continue;
        }

        auto const term_view = vj::IRInstructionView{term};
        if (term_view.opcode() == vj::IROpcodeEnum::Jump) {
            // Jump target is stored as first operand with kind IR_VALUE_BASIC_BLOCK
            IRBasicBlock* jump_target = nullptr;
            auto const operands = term_view.operands();
            if (!operands.empty() && operands[0] &&
                vj::IRValueView{operands[0]}.basic_block()) {
                jump_target = const_cast<IRBasicBlock*>(vj::IRValueView{operands[0]}.basic_block().raw());
            }
            if (jump_target && !liveness_is_reachable(info, jump_target)) {
                liveness_mark_reachable(info, jump_target);
                if (worklist_size >= worklist_cap) {
                    worklist_cap *= 2;
                    worklist = static_cast<IRBasicBlock**>(
                        vj_heap_realloc(worklist, worklist_cap * sizeof(IRBasicBlock*)));
                }
                worklist[worklist_size++] = jump_target;
            }
        } else if (term_view.opcode() == vj::IROpcodeEnum::Branch) {
            auto const true_block = term_view.branch_true_block();
            if (true_block && !liveness_is_reachable(info, const_cast<IRBasicBlock*>(true_block.raw()))) {
                IRBasicBlock* const target = const_cast<IRBasicBlock*>(true_block.raw());
                liveness_mark_reachable(info, target);
                if (worklist_size >= worklist_cap) {
                    worklist_cap *= 2;
                    worklist = static_cast<IRBasicBlock**>(
                        vj_heap_realloc(worklist, worklist_cap * sizeof(IRBasicBlock*)));
                }
                worklist[worklist_size++] = target;
            }
            auto const false_block = term_view.branch_false_block();
            if (false_block &&
                !liveness_is_reachable(info, const_cast<IRBasicBlock*>(false_block.raw()))) {
                IRBasicBlock* const target = const_cast<IRBasicBlock*>(false_block.raw());
                liveness_mark_reachable(info, target);
                if (worklist_size >= worklist_cap) {
                    worklist_cap *= 2;
                    worklist = static_cast<IRBasicBlock**>(
                        vj_heap_realloc(worklist, worklist_cap * sizeof(IRBasicBlock*)));
                }
                worklist[worklist_size++] = target;
            }
        }
    }

    vj_heap_free(worklist);
}

size_t dce_remove_unreachable_blocks(IRFunction* func, DCEStats* stats_out) {
    if (!func) {
        return 0;
    }

    LivenessInfo* info = liveness_create(func);
    if (!info) {
        return 0;
    }

    dce_compute_reachable(func, info);

    size_t removed = 0;
    IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
    IRBasicBlock* prev = nullptr;

    while (block) {
        IRBasicBlock* next = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());

        if (!liveness_is_reachable(info, block) &&
            block != vj::IRFunctionView{func}.entry_block().raw()) {
            if (func->parent) {
                for (IRInstruction* detached = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
                     detached; detached = const_cast<IRInstruction*>(vj::IRInstructionView{detached}.next().raw())) {
                    IRModule* module = func->parent;
                    if (module->detached_instruction_count == module->detached_instruction_capacity) {
                        size_t const next_capacity = module->detached_instruction_capacity == 0
                            ? 16
                            : module->detached_instruction_capacity * 2;
                        IRInstruction** next = static_cast<IRInstruction**>(vj_heap_realloc(
                            module->detached_instructions,
                            next_capacity * sizeof(IRInstruction*)));
                        if (next) {
                            module->detached_instructions = next;
                            module->detached_instruction_capacity = next_capacity;
                        }
                    }
                    if (module->detached_instruction_count < module->detached_instruction_capacity) {
                        module->detached_instructions[module->detached_instruction_count++] = detached;
                    }
                }
            }
            // Unlink block
            if (prev) {
                prev->next = next;
            } else {
                func->first_block = next;
            }

            if (block == func->last_block) {
                func->last_block = prev;
            }

            func->block_count--;
            removed++;
        } else {
            prev = block;
        }

        block = next;
    }

    liveness_destroy(info);

    if (stats_out) {
        stats_out->blocks_removed += removed;
    }

    return removed;
}

size_t dce_simplify_unreachable_branches(IRFunction* func, LivenessInfo* info,
                                         DCEStats* stats_out) {
    if (!func || !info) {
        return 0;
    }

    size_t simplified = 0;

    IRBasicBlock const* block = vj::IRFunctionView{func}.first_block().raw();
    while (block) {
        IRInstruction* term = const_cast<IRInstruction*>(vj::IRBlockView{block}.last_instruction().raw());

        auto const term_view = vj::IRInstructionView{term};
        if (term && term_view.opcode() == vj::IROpcodeEnum::Branch) {
            auto const true_block = term_view.branch_true_block();
            auto const false_block = term_view.branch_false_block();
            bool const true_reachable = true_block &&
                                        liveness_is_reachable(info, const_cast<IRBasicBlock*>(true_block.raw()));
            bool const false_reachable = false_block &&
                                         liveness_is_reachable(info, const_cast<IRBasicBlock*>(false_block.raw()));

            // If only one branch is reachable, convert to jump
            if (true_reachable && !false_reachable && true_block) {
                // Create jump target operand
                IRValue* target_val = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
                target_val->kind = IR_VALUE_BASIC_BLOCK;
                target_val->bb.block = const_cast<IRBasicBlock*>(true_block.raw());
                term->opcode = IR_JUMP;
                term->operands[0] = target_val;
                term->operand_count = 1;
                simplified++;
            } else if (!true_reachable && false_reachable && false_block) {
                // Create jump target operand
                IRValue* target_val = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
                target_val->kind = IR_VALUE_BASIC_BLOCK;
                target_val->bb.block = const_cast<IRBasicBlock*>(false_block.raw());
                term->opcode = IR_JUMP;
                term->operands[0] = target_val;
                term->operand_count = 1;
                simplified++;
            }
        }

        block = vj::IRBlockView{block}.next().raw();
    }

    if (stats_out) {
        stats_out->branches_simplified += simplified;
    }

    return simplified;
}

// ============================================================================
// Main API
// ============================================================================

bool dce_function(IRFunction* func, const DCEConfig* config, DCEStats* stats_out) {
    if (!func) {
        return false;
    }

    DCEConfig const cfg = config ? *config : dce_default_config();
    DCEStats stats{};
    bool changed = false;

    // Remove unreachable blocks first
    if (cfg.remove_unreachable_blocks) {
        if (dce_remove_unreachable_blocks(func, &stats) > 0) {
            changed = true;
        }
    }

    // Run appropriate DCE algorithm
    DCEStats dce_stats{};
    if (cfg.aggressive_mode) {
        if (dce_aggressive(func, config, &dce_stats)) {
            changed = true;
        }
    } else {
        if (dce_simple(func, config, &dce_stats)) {
            changed = true;
        }
    }

    stats.instructions_removed += dce_stats.instructions_removed;
    stats.blocks_removed += dce_stats.blocks_removed;
    stats.branches_simplified += dce_stats.branches_simplified;
    stats.phi_operands_removed += dce_stats.phi_operands_removed;

    if (stats_out) {
        *stats_out = stats;
    }

    return changed;
}

bool dce_module(IRModule* module, const DCEConfig* config, DCEStats* stats_out) {
    if (!module) {
        return false;
    }

    DCEStats total{};
    bool changed = false;

    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        DCEStats func_stats{};
        if (dce_function(func, config, &func_stats)) {
            changed = true;
            total.instructions_removed += func_stats.instructions_removed;
            total.blocks_removed += func_stats.blocks_removed;
            total.branches_simplified += func_stats.branches_simplified;
            total.phi_operands_removed += func_stats.phi_operands_removed;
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

void dce_print_stats(const DCEStats* stats) {
    if (!stats) {
        printf("DCE Stats: NULL\n");
        return;
    }

    printf("DCE Statistics:\n");
    printf("  Instructions removed:    %zu\n", stats->instructions_removed);
    printf("  Blocks removed:          %zu\n", stats->blocks_removed);
    printf("  Branches simplified:     %zu\n", stats->branches_simplified);
    printf("  Phi operands removed:    %zu\n", stats->phi_operands_removed);
}

void dce_print_liveness(const LivenessInfo* info) {
    if (!info) {
        printf("Liveness Info: NULL\n");
        return;
    }

    printf("Liveness Information:\n");
    printf("  Live values: %zu\n", info->live_count);
    printf("  Blocks tracked: %zu\n", info->block_count);

    printf("  Reachable blocks:");
    for (size_t i = 0; i < info->block_count; i++) {
        if (info->block_reachable[i]) {
            printf(" %zu", i);
        }
    }
    printf("\n");
}

} // namespace vj::codegen
