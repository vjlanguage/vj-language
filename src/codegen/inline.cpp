/**
 * @file inline.cpp
 * @brief Function Inlining Implementation
 *
 * Implements function inlining with cost-based heuristics.
 */

#include <cstdint>
#include <unordered_map>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/inline.hpp"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "vj/inline_impl.hpp"

#define inline_default_config inline_default_config_impl
#define inline_aggressive_config inline_aggressive_config_impl
#define inline_size_config inline_size_config_impl
#define inline_count_call_sites inline_count_call_sites_impl
#define inline_get_function_size inline_get_function_size_impl
#define inline_is_recursive inline_is_recursive_impl
#define inline_is_indirect inline_is_indirect_impl
#define inline_analyze_call inline_analyze_call_impl
#define inline_compute_cost inline_compute_cost_impl
#define inline_should_inline inline_should_inline_impl
#define inline_call inline_call_impl
#define inline_function_calls inline_function_calls_impl
#define inline_optimize_function inline_optimize_function_impl
#define inline_optimize_module inline_optimize_module_impl
#define inline_delete_dead_functions inline_delete_dead_functions_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

InlineConfig inline_default_config(void) {
    InlineConfig cfg{};
    cfg.small_func_threshold = 20;
    cfg.inline_threshold = 100;
    cfg.hot_threshold = 50;
    cfg.max_depth = 5;
    cfg.max_recursion = 2;
    cfg.inline_budget = 500;
    cfg.respect_hints = true;
    cfg.inline_cold = false;
    cfg.inline_recursive = false;
    cfg.inline_indirect = false;
    cfg.partial_inlining = false;
    cfg.call_cost = -10;
    cfg.arg_bonus = 5;
    cfg.single_caller_bonus = 20;
    return cfg;
}

InlineConfig inline_aggressive_config(void) {
    InlineConfig cfg{};
    cfg.small_func_threshold = 50;
    cfg.inline_threshold = 300;
    cfg.hot_threshold = 100;
    cfg.max_depth = 10;
    cfg.max_recursion = 3;
    cfg.inline_budget = 2000;
    cfg.respect_hints = true;
    cfg.inline_cold = true;
    cfg.inline_recursive = true;
    cfg.inline_indirect = true;
    cfg.partial_inlining = true;
    cfg.call_cost = -20;
    cfg.arg_bonus = 10;
    cfg.single_caller_bonus = 50;
    return cfg;
}

InlineConfig inline_size_config(void) {
    InlineConfig cfg{};
    cfg.small_func_threshold = 5;
    cfg.inline_threshold = 20;
    cfg.hot_threshold = 10;
    cfg.max_depth = 2;
    cfg.max_recursion = 0;
    cfg.inline_budget = 50;
    cfg.respect_hints = true;
    cfg.inline_cold = false;
    cfg.inline_recursive = false;
    cfg.inline_indirect = false;
    cfg.partial_inlining = false;
    cfg.call_cost = 5;  // Penalize inlining for size
    cfg.arg_bonus = 2;
    cfg.single_caller_bonus = 30;  // Still inline single-caller funcs
    return cfg;
}

// ============================================================================
// Call Analysis
// ============================================================================

uint32_t inline_count_call_sites(IRModule* module, IRFunction* func) {
    if (!module || !func) {
        return 0;
    }

    uint32_t count = 0;

    // Iterate over all functions in module
    for (vj::IRFunctionView f_view = vj::IRModuleView{module}.first_function(); f_view;
         f_view = f_view.next()) {
        IRFunction const* f = f_view.raw();
        if (f == func) {
            continue;  // Skip self
        }

        // Count calls to func
        for (vj::IRBlockView block = f_view.first_block(); block; block = block.next()) {
            for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
                if (instr.opcode() == vj::IROpcodeEnum::Call) {
                    // Check if this calls our target function
                    vj::IRValueView const function = instr.call_function();
                    if (function && function.kind() == vj::IRValueKindEnum::Function) {
                        // Compare function names
                        if (function.name() == vj::IRFunctionView{func}.name()) {
                            count++;
                        }
                    }
                }
            }
        }
    }

    return count;
}

uint32_t inline_get_function_size(IRFunction* func) {
    if (!func) {
        return 0;
    }

    uint32_t size = 0;

    for (vj::IRBlockView block = vj::IRFunctionView{func}.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            size++;
        }
    }

    return size;
}

bool inline_is_recursive(IRFunction* caller, IRFunction* callee) {
    // Direct recursion
    if (caller == callee) {
        return true;
    }

    // Check if callee calls caller (mutual recursion)
    // This is a simple check; full analysis would need a call graph
    if (!callee) {
        return false;
    }

    for (vj::IRBlockView block = vj::IRFunctionView{callee}.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            vj::IRValueView const function = instr.call_function();
            if (instr.opcode() == vj::IROpcodeEnum::Call && function) {
                if (function.name() == vj::IRFunctionView{caller}.name()) {
                    return true;
                }
            }
        }
    }

    return false;
}

bool inline_is_indirect(IRInstruction* call) {
    if (!call || vj::IRInstructionView{call}.opcode() != vj::IROpcodeEnum::Call) {
        return false;
    }

    // Direct call has a function value with a name
    // Indirect call has a value that's not a direct function reference
    vj::IRValueView const function = vj::IRInstructionView{call}.call_function();
    if (!function) {
        return true;
    }
    return function.kind() != vj::IRValueKindEnum::Function;
}

// ============================================================================
// Inlining Decisions
// ============================================================================

void inline_analyze_call(InlineCandidate* candidate, const InlineConfig* config) {
    if (!candidate || !config) {
        return;
    }

    candidate->decision = INLINE_NO;
    candidate->reason = INLINE_REASON_HEURISTIC;

    // Check for show-stoppers first
    if (!candidate->callee) {
        candidate->reason = INLINE_REASON_NO_BODY;
        return;
    }

    if (candidate->is_indirect && !config->inline_indirect) {
        candidate->reason = INLINE_REASON_INDIRECT;
        return;
    }

    if (candidate->is_recursive && !config->inline_recursive) {
        candidate->reason = INLINE_REASON_RECURSIVE;
        return;
    }

    // Check hints
    if (config->respect_hints) {
        if (candidate->has_noinline_hint) {
            candidate->reason = INLINE_REASON_NEVER_HINT;
            return;
        }
        if (candidate->has_inline_hint) {
            candidate->decision = INLINE_ALWAYS;
            candidate->reason = INLINE_REASON_ALWAYS_HINT;
            return;
        }
    }

    // Check depth
    if (candidate->depth >= config->max_depth) {
        candidate->reason = INLINE_REASON_TOO_DEEP;
        return;
    }

    // Compute size
    candidate->callee_size = inline_get_function_size(candidate->callee);

    // Small functions always inline
    if (candidate->callee_size <= config->small_func_threshold) {
        candidate->decision = INLINE_YES;
        candidate->reason = INLINE_REASON_SMALL;
        return;
    }

    // Too large
    if (candidate->callee_size > config->inline_threshold) {
        candidate->reason = INLINE_REASON_TOO_LARGE;
        return;
    }

    // Compute cost
    candidate->cost = inline_compute_cost(candidate, config);

    // Make decision based on cost
    if (candidate->cost <= 0) {
        candidate->decision = INLINE_YES;
        candidate->reason = INLINE_REASON_HEURISTIC;
    } else {
        candidate->reason = INLINE_REASON_HEURISTIC;
    }
}

int32_t inline_compute_cost(InlineCandidate* candidate, const InlineConfig* config) {
    if (!candidate || !config) {
        return INT32_MAX;
    }

    int32_t cost = (int32_t)candidate->callee_size;

    // Bonus for removing a call
    cost += config->call_cost;

    // Bonus for constant arguments
    if (candidate->call_site) {
        for (IRValue* arg : vj::IRInstructionView{candidate->call_site}.call_arguments()) {
            if (vj::IRValueView{arg}.kind() == vj::IRValueKindEnum::Constant) {
                cost -= config->arg_bonus;
            }
        }
    }

    // Bonus for single caller
    if (candidate->call_count == 1) {
        cost -= config->single_caller_bonus;
    }

    // Penalty for cold paths
    if (!candidate->is_hot && !config->inline_cold) {
        cost += 20;
    }

    return cost;
}

InlineDecision inline_should_inline(InlineCandidate* candidate, const InlineConfig* config) {
    if (!candidate) {
        return INLINE_NO;
    }

    inline_analyze_call(candidate, config);
    return candidate->decision;
}

// ============================================================================
// Inlining Transformation
// ============================================================================

/**
 * Clone an IR instruction (helper for inlining)
 */
using InlineValueMap = std::unordered_map<IRValue*, IRValue*>;

static IRValue* map_inline_value(IRValue* value, const InlineValueMap& value_map) {
    if (!value) return nullptr;
    auto const it = value_map.find(value);
    return it == value_map.end() ? value : it->second;
}

static IRInstruction* clone_instruction(IRInstruction* orig, InlineValueMap& value_map) {
    if (!orig) {
        return nullptr;
    }

    vj::IRInstructionView const orig_view{orig};
    IRInstruction* clone = ir_inst_create(static_cast<IROpcode>(orig_view.opcode()),
                                           const_cast<IRType*>(orig_view.type().raw()));
    if (!clone) {
        return nullptr;
    }

    // Clone operands, mapping to new values
    auto const orig_operands = orig_view.operands();
    clone->operand_count = std::min<size_t>(orig_operands.size(), 4);
    for (size_t i = 0; i < clone->operand_count; i++) {
        clone->operands[i] = map_inline_value(orig_operands[i], value_map);
    }
    for (size_t i = 4; i < orig_operands.size(); i++) {
        ir_inst_add_operand(clone, map_inline_value(orig_operands[i], value_map));
    }

    // Clone result if any
    vj::IRValueView const orig_result = orig_view.result();
    if (orig_result) {
        clone->result = ir_value_create_register(const_cast<IRType*>(orig_result.type().raw()), nullptr);
        if (clone->result) {
            clone->result->reg.def = clone;
            // Add to value map
            value_map[const_cast<IRValue*>(orig_result.raw())] = clone->result;
        }
    }

    if (orig_view.secondary_result()) {
        clone->secondary_result = ir_value_create_register(
            const_cast<IRType*>(orig_view.secondary_result().type().raw()), nullptr);
        if (clone->secondary_result) {
            clone->secondary_result->reg.def = clone;
            value_map[const_cast<IRValue*>(orig_view.secondary_result().raw())] =
                clone->secondary_result;
        }
    }

    // Handle special instruction types
    if (orig_view.opcode() == vj::IROpcodeEnum::Call) {
        clone->call.function = map_inline_value(
            const_cast<IRValue*>(orig_view.call_function().raw()), value_map);
        auto const call_args = orig_view.call_arguments();
        clone->call.arg_count = call_args.size();
        if (!call_args.empty()) {
            clone->call.args =
                static_cast<IRValue**>(vj_heap_alloc(call_args.size() * sizeof(IRValue*)));
            if (clone->call.args) {
                for (size_t i = 0; i < call_args.size(); i++) {
                    IRValue* arg = call_args[i];
                    clone->call.args[i] = map_inline_value(arg, value_map);
                }
            }
        }
    }

    if (orig_view.opcode() == vj::IROpcodeEnum::Phi) {
        auto const phi_values = orig_view.phi_values();
        auto const phi_blocks = orig_view.phi_blocks();
        clone->phi.incoming_count = phi_values.size();
        if (!phi_values.empty()) {
            clone->phi.values =
                static_cast<IRValue**>(vj_heap_alloc(phi_values.size() * sizeof(IRValue*)));
            clone->phi.blocks = static_cast<IRBasicBlock**>(
                vj_heap_alloc(phi_blocks.size() * sizeof(IRBasicBlock*)));
            if (clone->phi.values && clone->phi.blocks) {
                for (size_t i = 0; i < phi_values.size(); i++) {
                    IRValue* val = phi_values[i];
                    clone->phi.values[i] = map_inline_value(val, value_map);
                    clone->phi.blocks[i] = phi_blocks[i];  // Will remap blocks later
                }
            }
        }
    }

    if (orig_view.opcode() == vj::IROpcodeEnum::CallInterface) {
        clone->interface_call.receiver = map_inline_value(
            const_cast<IRValue*>(orig_view.interface_call_receiver().raw()), value_map);
        clone->interface_call.interface_id = map_inline_value(
            const_cast<IRValue*>(orig_view.interface_call_interface_id().raw()), value_map);
        clone->interface_call.method_index = map_inline_value(
            const_cast<IRValue*>(orig_view.interface_call_method_index().raw()), value_map);
        auto const args = orig_view.interface_call_arguments();
        clone->interface_call.arg_count = args.size();
        clone->interface_call.result_is_dynamic_abi =
            orig_view.interface_call_result_is_dynamic_abi();
        if (!args.empty()) {
            clone->interface_call.args = static_cast<IRValue**>(
                vj_heap_alloc(args.size() * sizeof(IRValue*)));
            if (clone->interface_call.args) {
                for (size_t i = 0; i < args.size(); i++) {
                    clone->interface_call.args[i] = map_inline_value(args[i], value_map);
                }
            }
        }
    }

    if (orig_view.opcode() == vj::IROpcodeEnum::InterfaceWrap) {
        clone->interface_wrap.interface_id = map_inline_value(
            const_cast<IRValue*>(orig_view.interface_wrap_interface_id().raw()), value_map);
        clone->interface_wrap.concrete = map_inline_value(
            const_cast<IRValue*>(orig_view.interface_wrap_concrete().raw()), value_map);
        auto const methods = orig_view.interface_wrap_methods();
        clone->interface_wrap.method_count = methods.size();
        if (!methods.empty()) {
            clone->interface_wrap.methods = static_cast<IRValue**>(
                vj_heap_alloc(methods.size() * sizeof(IRValue*)));
            if (clone->interface_wrap.methods) {
                for (size_t i = 0; i < methods.size(); i++) {
                    clone->interface_wrap.methods[i] = map_inline_value(methods[i], value_map);
                }
            }
        }
    }

    return clone;
}

bool inline_call(IRInstruction* call, IRFunction* callee) { // NOLINT(readability-function-size): call-site cloning and SSA repair are one coupled inline transformation.
    if (!call || !callee || vj::IRInstructionView{call}.opcode() != vj::IROpcodeEnum::Call) {
        return false;
    }
    vj::IRFunctionView const callee_view{callee};
    // Keep this transformation restricted to one straight-line body.  Both
    // void and value-returning bodies are safe once the returned SSA value is
    // explicitly substituted at the call site; arbitrary CFGs still require
    // block/PHI and exceptional-edge repair that this pass does not own.
    if (!callee_view.first_block() || callee_view.first_block().next()) {
        return false;
    }

    IRBasicBlock* callee_block = const_cast<IRBasicBlock*>(callee_view.first_block().raw());
    IRInstruction* callee_terminator = callee_block->last_inst;
    if (!callee_terminator ||
        (callee_terminator->opcode != IR_RET_VOID && callee_terminator->opcode != IR_RET)) {
        return false;
    }
    bool const returns_value = callee_terminator->opcode == IR_RET;
    bool const call_has_result = static_cast<bool>(vj::IRInstructionView{call}.result());
    if (returns_value != call_has_result ||
        (returns_value && callee_terminator->operand_count != 1)) {
        return false;
    }

    IRBasicBlock* caller_block = call->parent;
    if (!caller_block) {
        return false;
    }

    IRInstruction* tail_after_call = call->next;
    IRBasicBlock* continuation = nullptr;
    if (tail_after_call) {
        continuation = ir_block_create(caller_block->parent, "inline.continuation");
        if (!continuation) return false;

        continuation->first_inst = tail_after_call;
        continuation->last_inst = caller_block->last_inst;
        for (IRInstruction* inst = tail_after_call; inst; inst = inst->next) {
            inst->parent = continuation;
            continuation->inst_count++;
        }
        tail_after_call->prev = nullptr;
        caller_block->last_inst = call;
        call->next = nullptr;
        caller_block->inst_count -= continuation->inst_count;
    }

    // Step 1: Create a value mapping for parameters -> arguments and cloned
    // results. IR value IDs are only diagnostic/serialization identifiers;
    // they are not unique across the separately-built functions being merged.
    InlineValueMap value_map;

    // Map callee parameters to call arguments
    auto const call_args = vj::IRInstructionView{call}.call_arguments();
    auto const callee_params = callee_view.parameters();
    for (size_t i = 0; i < call_args.size() && i < callee_params.size(); i++) {
        if (callee_params[i]) value_map[callee_params[i]] = call_args[i];
    }

    // Step 2: Create a real block owned by the caller function and clone the
    // straight-line body into it.  Using ir_block_create is important: CFG
    // and module destruction must see the block instead of an unattached heap
    // object.
    IRBasicBlock* first_cloned_block = ir_block_create(
        caller_block->parent, "inline.continuation.body");
    if (!first_cloned_block) {
        return false;
    }
    // ir_block_create appends blocks.  The continuation was created first so
    // that the original tail could be detached safely; move the newly created
    // body before it so block traversal sees definitions before their users.
    // This is required by native lowering, which translates blocks in list
    // order while resolving SSA values.
    if (continuation) {
        IRBasicBlock* before_continuation = continuation->prev;
        IRBasicBlock* after_body = first_cloned_block->next;
        if (before_continuation) {
            before_continuation->next = first_cloned_block;
        } else {
            caller_block->parent->first_block = first_cloned_block;
        }
        first_cloned_block->prev = before_continuation;
        first_cloned_block->next = continuation;
        continuation->prev = first_cloned_block;
        continuation->next = after_body;
        if (after_body) {
            after_body->prev = continuation;
        } else {
            caller_block->parent->last_block = continuation;
        }
    }
    for (IRInstruction* orig = callee_block->first_inst; orig; orig = orig->next) {
        if (orig == callee_terminator) continue;
        IRInstruction* cloned = clone_instruction(orig, value_map);
        if (!cloned) {
            return false;
        }
        ir_block_append_inst(first_cloned_block, cloned);
    }

    // Step 3: The only return in this restricted shape is the terminator we omitted.
    // A value-returning terminator contributes the replacement SSA value for
    // the original call result.  The mapping also handles a parameter or a
    // constant returned without manufacturing an unnecessary register.
    IRValue* replacement_value = nullptr;
    if (returns_value) {
        IRValue* returned = callee_terminator->operands[0];
        replacement_value = map_inline_value(returned, value_map);
        if (!replacement_value) {
            return false;
        }
    }

    // Replace uses before turning the call into a jump.  This is deliberately
    // limited to the value-bearing fields of instructions represented by the
    // current IR; it covers ordinary operands, call/interface arguments,
    // branch conditions, and PHI inputs without relying on a stale use-list.
    if (returns_value) {
        IRValue* old_result = call->result;
        for (IRBasicBlock* block = caller_block->parent->first_block; block;
             block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                for (size_t i = 0; i < inst->operand_count; ++i) {
                    if (inst->operands[i] == old_result) inst->operands[i] = replacement_value;
                }
                for (size_t i = 0; i < inst->call.arg_count; ++i) {
                    if (inst->call.args && inst->call.args[i] == old_result) {
                        inst->call.args[i] = replacement_value;
                    }
                }
                for (size_t i = 0; i < inst->interface_call.arg_count; ++i) {
                    if (inst->interface_call.args && inst->interface_call.args[i] == old_result) {
                        inst->interface_call.args[i] = replacement_value;
                    }
                }
                if (inst->branch.condition == old_result) {
                    inst->branch.condition = replacement_value;
                }
                for (size_t i = 0; i < inst->phi.incoming_count; ++i) {
                    if (inst->phi.values && inst->phi.values[i] == old_result) {
                        inst->phi.values[i] = replacement_value;
                    }
                }
            }
        }
    }

    // Step 4: The only return in this restricted shape is now represented by
    // the continuation jump.  The cloned body is already linked into the
    // caller, and the original call's result has no remaining uses.
    // A cloned body must jump to the original continuation when the call was
    // not the last instruction in its block; otherwise it returns normally.
    if (continuation) {
        IRInstruction* jump = ir_inst_create(IR_JUMP, nullptr);
        if (!jump) {
            return false;
        }
        jump->branch.true_block = continuation;
        ir_block_append_inst(first_cloned_block, jump);
        ir_block_add_successor(first_cloned_block, continuation);
    }

    // Step 5: Replace call with jump to first inlined block
    call->opcode = IR_JUMP;
    call->branch.true_block = first_cloned_block;
    call->branch.false_block = nullptr;
    call->branch.condition = nullptr;
    ir_block_add_successor(caller_block, first_cloned_block);

    return first_cloned_block != nullptr;
}

// ============================================================================
// Main Entry Points
// ============================================================================

bool inline_function_calls(IRModule* module, IRFunction* func, const InlineConfig* config,
                           InlineStats* stats) {
    if (!module || !func || !config) {
        return false;
    }

    bool changed = false;
    InlineStats local{};
    local.budget_remaining = config->inline_budget;
    InlineStats* out = stats ? stats : &local;
    if (out->budget_remaining <= 0) out->budget_remaining = config->inline_budget;

    for (IRBasicBlock* block = func->first_block; block; block = block->next) {
        for (IRInstruction* inst = block->first_inst; inst;) {
            IRInstruction* next = inst->next;
            if (inst->opcode != IR_CALL || !inst->call.function ||
                inst->call.function->kind != IR_VALUE_FUNCTION ||
                !inst->call.function->name) {
                inst = next;
                continue;
            }

            IRFunction* callee = nullptr;
            for (IRFunction* candidate = module->first_function; candidate;
                 candidate = candidate->next) {
                if (candidate != func && candidate->name &&
                    strcmp(candidate->name, inst->call.function->name) == 0 &&
                    !candidate->is_declaration && !candidate->is_external) {
                    callee = candidate;
                    break;
                }
            }
            if (!callee) {
                inst = next;
                continue;
            }

            InlineCandidate candidate{};
            candidate.call_site = inst;
            candidate.callee = callee;
            candidate.caller = func;
            candidate.call_count = inline_count_call_sites(module, callee);
            candidate.is_recursive = inline_is_recursive(func, callee);
            candidate.is_indirect = false;
            candidate.is_hot = true;
            // An exported function is a stable language/runtime boundary.
            // Keep the call visible so reflection, stack attribution, and
            // tier/deoptimization state do not silently lose the public
            // activation. This is the IR equivalent of V8 retaining a
            // callable boundary when its optimized code must remain
            // independently invalidatable.
            candidate.has_noinline_hint = callee->is_exported;
            out->calls_analyzed++;
            if (inline_should_inline(&candidate, config) == INLINE_NO ||
                out->budget_remaining < static_cast<int32_t>(candidate.callee_size) ||
                !inline_call(inst, callee)) {
                out->calls_skipped++;
                out->last_skip_reason = candidate.reason;
                inst = next;
                continue;
            }
            out->calls_inlined++;
            out->instructions_added += candidate.callee_size;
            out->budget_remaining -= static_cast<int32_t>(candidate.callee_size);
            changed = true;
            inst = next;
        }
    }
    return changed;
}

bool inline_optimize_function(IRFunction* func, IRModule* module, const InlineConfig* config,
                              InlineStats* stats) {
    if (!func || !module || !config) {
        return false;
    }
    return inline_function_calls(module, func, config, stats);
}

bool inline_optimize_module(IRModule* module, const InlineConfig* config, InlineStats* stats) {
    if (!module || !config) {
        return false;
    }
    bool changed = false;
    // Function order is not a call-graph order: imported bodies can be
    // appended after their callers.  A single pass therefore leaves valid
    // straight-line calls uninlined when the callee appears later in the
    // module.  Converge with a bounded number of rounds so newly exposed
    // caller/callee pairs are revisited without allowing recursive growth.
    uint32_t const max_rounds = config->max_depth == 0 ? 1U : config->max_depth;
    for (uint32_t round = 0; round < max_rounds; ++round) {
        bool round_changed = false;
        for (IRFunction* func = module->first_function; func; func = func->next) {
            if (func->is_declaration || func->is_external) continue;
            round_changed |= inline_optimize_function(func, module, config, stats);
        }
        changed |= round_changed;
        if (!round_changed) break;
    }
    return changed;
}

uint32_t inline_delete_dead_functions(IRModule* module) {
    if (!module) {
        return 0;
    }

    // Not fully implemented
    return 0;
}

} // namespace vj::codegen
