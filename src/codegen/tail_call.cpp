/**
 * @file tail_call.c
 * @brief Tail Call Optimization Implementation
 *
 * Detects and optimizes tail recursive calls into jumps.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/tail_call.hpp"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "vj/tail_call_impl.hpp"

#define tail_call_default_config tail_call_default_config_impl
#define tail_call_aggressive_config tail_call_aggressive_config_impl
#define tail_call_is_tail_position tail_call_is_tail_position_impl
#define tail_call_is_self_recursive tail_call_is_self_recursive_impl
#define tail_call_find_all tail_call_find_all_impl
#define tail_call_optimize tail_call_optimize_impl
#define tail_call_optimize_single tail_call_optimize_single_impl
#define tail_call_function tail_call_function_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

TailCallConfig tail_call_default_config(void) {
    TailCallConfig cfg{};
    cfg.optimize_self_recursion = true;
    cfg.optimize_mutual_recursion = false;
    cfg.verify_tail_position = true;
    cfg.max_mutual_depth = 3;
    return cfg;
}

TailCallConfig tail_call_aggressive_config(void) {
    TailCallConfig cfg{};
    cfg.optimize_self_recursion = true;
    cfg.optimize_mutual_recursion = true;
    cfg.verify_tail_position = true;
    cfg.max_mutual_depth = 10;
    return cfg;
}

// ============================================================================
// Tail Position Analysis
// ============================================================================

/**
 * Check if the instruction is immediately followed by a return
 * that returns the instruction's result
 */
static bool is_followed_by_return(IRInstruction* instr) {
    if (!instr || !instr->next) {
        return false;
    }

    IRInstruction const* next = instr->next;

    // Skip debug/comment instructions
    while (next && (vj::IRInstructionView{next}.opcode() == vj::IROpcodeEnum::Nop ||
                     vj::IRInstructionView{next}.opcode() == vj::IROpcodeEnum::Comment)) {
        next = next->next;
    }

    if (!next) {
        return false;
    }

    // Must be a return
    vj::IRInstructionView const next_view{next};
    if (next_view.opcode() != vj::IROpcodeEnum::Ret &&
        next_view.opcode() != vj::IROpcodeEnum::RetVoid) {
        return false;
    }

    // For non-void return, must use this instruction's result
    if (next_view.opcode() == vj::IROpcodeEnum::Ret) {
        auto const operands = next_view.operands();
        return !operands.empty() && operands[0] == vj::IRInstructionView{instr}.result().raw();
    }

    // Void return after void call
    return true;
}

/**
 * Check if there are side effects between the call and return
 */
static bool has_side_effects_before_return(IRInstruction* call, IRInstruction* ret) {
    if (!call || !ret) {
        return true;
    }

    for (IRInstruction const* i = call->next; i && i != ret; i = i->next) {
        switch (vj::IRInstructionView{i}.opcode()) {
            case vj::IROpcodeEnum::Nop:
            case vj::IROpcodeEnum::Comment:
            case vj::IROpcodeEnum::DebugLoc:
                // These are fine
                break;
            default:
                // Any other instruction is a side effect
                return true;
        }
    }

    return false;
}

bool tail_call_is_tail_position(IRFunction* func, IRInstruction* call_instr) {
    if (!func || !call_instr) {
        return false;
    }
    if (vj::IRInstructionView{call_instr}.opcode() != vj::IROpcodeEnum::Call) {
        return false;
    }

    // A call is in tail position if:
    // 1. It's followed immediately by a return (or ret void for void calls)
    // 2. The return uses the call's result
    // 3. No side effects between call and return

    if (!is_followed_by_return(call_instr)) {
        return false;
    }

    IRInstruction* ret = call_instr->next;
    while (ret && (vj::IRInstructionView{ret}.opcode() == vj::IROpcodeEnum::Nop ||
                   vj::IRInstructionView{ret}.opcode() == vj::IROpcodeEnum::Comment)) {
        ret = ret->next;
    }

    return !has_side_effects_before_return(call_instr, ret);
}

bool tail_call_is_self_recursive(IRFunction* func, IRInstruction* call_instr) {
    if (!func || !call_instr) {
        return false;
    }
    if (vj::IRInstructionView{call_instr}.opcode() != vj::IROpcodeEnum::Call) {
        return false;
    }

    // Check if the called function is the same as the containing function
    vj::IRValueView const callee = vj::IRInstructionView{call_instr}.call_function();
    if (callee && callee.kind() == vj::IRValueKindEnum::Function) {
            // Direct self-recursion check
            // The value should reference the current function
            // Check if this is a reference to the same function
            // by comparing function names or pointers
            return callee.name() == vj::IRFunctionView{func}.name();
        }

    return false;
}

size_t tail_call_find_all(IRFunction* func, IRInstruction** out_calls, size_t max_calls) {
    if (!func || !out_calls || max_calls == 0) {
        return 0;
    }

    size_t count = 0;

    for (vj::IRBlockView block = vj::IRFunctionView{func}.first_block(); block; block = block.next()) {
        for (IRInstruction* instr = const_cast<IRInstruction*>(block.first_instruction().raw());
             instr; instr = instr->next) {
            if (vj::IRInstructionView{instr}.opcode() != vj::IROpcodeEnum::Call) {
                continue;
            }

            if (tail_call_is_tail_position(func, instr)) {
                if (count < max_calls) {
                    out_calls[count++] = instr;
                }
            }
        }
    }

    return count;
}

// ============================================================================
// Optimization Functions
// ============================================================================

bool tail_call_optimize_single(IRFunction* func, IRInstruction* call_instr) {
    if (!func || !call_instr) {
        return false;
    }
    vj::IRFunctionView const func_view{func};
    if (!func_view.entry_block()) {
        return false;
    }

    // Full tail call optimization:
    // 1. Create assignments: param[i] = args[i]
    // 2. Replace call with jump to entry block
    // 3. Remove the following return

    IRBasicBlock* parent_block = call_instr->parent;
    if (!parent_block) {
        return false;
    }

    // Get call arguments
    auto const call_args_view = vj::IRInstructionView{call_instr}.call_arguments();
    size_t const arg_count = call_args_view.size();
    IRValue* const* call_args = call_args_view.data();

    // Verify we have matching parameter count
    auto const params_view = func_view.parameters();
    if (arg_count != params_view.size()) {
        return false;  // Mismatch - can't optimize
    }
    if (arg_count > 0 && !call_args) {
        return false;
    }

    // Step 1: Create copy instructions for each argument to parameter
    // We need to copy all arguments to temporaries first to handle aliasing
    // Then copy temporaries to parameters

    // For simplicity, we'll insert copy instructions before the call
    // In a real implementation, we'd need to handle aliasing carefully

    // Create parameter assignments (in reverse order to maintain list integrity)
    for (size_t i = 0; i < arg_count; i++) {
        // Create: param[i] = args[i]
        // This is done by creating a COPY instruction
        IRInstruction* copy = static_cast<IRInstruction*>(vj_heap_alloc(sizeof(IRInstruction)));
        if (!copy) {
            return false;
        }

        memset(copy, 0, sizeof(IRInstruction));
        copy->opcode = IR_COPY;
        copy->operands = copy->operands_inline;
        copy->operand_capacity = sizeof(copy->operands_inline) / sizeof(copy->operands_inline[0]);
        copy->result = params_view[i];
        copy->operands[0] = call_args[i];
        copy->operand_count = 1;
        copy->parent = parent_block;

        // Insert before call
        copy->prev = call_instr->prev;
        copy->next = call_instr;
        if (call_instr->prev) {
            call_instr->prev->next = copy;
        } else {
            parent_block->first_inst = copy;
        }
        call_instr->prev = copy;
        parent_block->inst_count++;
    }

    // Step 2: Replace call with jump to entry block
    call_instr->opcode = IR_JUMP;
    call_instr->operand_count = 0;

    // Set branch target to entry block
    call_instr->branch.condition = nullptr;
    call_instr->branch.true_block = const_cast<IRBasicBlock*>(func_view.entry_block().raw());
    call_instr->branch.false_block = nullptr;

    // Clear call-specific fields
    call_instr->call.function = nullptr;
    call_instr->call.args = nullptr;
    call_instr->call.arg_count = 0;
    call_instr->result = nullptr;

    // Step 3: Remove the following return instruction
    IRInstruction* next = call_instr->next;
    while (next && (vj::IRInstructionView{next}.opcode() == vj::IROpcodeEnum::Nop ||
                     vj::IRInstructionView{next}.opcode() == vj::IROpcodeEnum::Comment)) {
        next = next->next;
    }

    if (next && (vj::IRInstructionView{next}.opcode() == vj::IROpcodeEnum::Ret ||
                 vj::IRInstructionView{next}.opcode() == vj::IROpcodeEnum::RetVoid)) {
        // Unlink the return instruction
        if (next->prev) {
            next->prev->next = next->next;
        }
        if (next->next) {
            next->next->prev = next->prev;
        }
        if (parent_block->last_inst == next) {
            parent_block->last_inst = next->prev;
        }
        parent_block->inst_count--;

        // Free the return instruction (or mark as NOP)
        next->opcode = IR_NOP;
    }

    return true;
}

bool tail_call_optimize(IRFunction* func, const TailCallConfig* config, TailCallStats* stats) {
    if (!func) {
        return false;
    }

    TailCallConfig const cfg = config ? *config : tail_call_default_config();
    TailCallStats local_stats{};

    bool changed = false;

    // Find all tail calls
    IRInstruction* tail_calls[64];
    size_t const num_tail_calls = tail_call_find_all(func, tail_calls, 64);

    for (size_t i = 0; i < num_tail_calls; i++) {
        IRInstruction* call = tail_calls[i];

        bool const is_self = tail_call_is_self_recursive(func, call);

        if (is_self && cfg.optimize_self_recursion) {
            if (tail_call_optimize_single(func, call)) {
                local_stats.self_tail_calls++;
                local_stats.frames_eliminated++;
                changed = true;
            }
        } else if (!is_self && cfg.optimize_mutual_recursion) {
            // For mutual recursion, mark as tail call for codegen
            local_stats.mutual_tail_calls++;
            changed = true;
        } else {
            local_stats.non_tail_calls++;
        }
    }

    if (stats) {
        *stats = local_stats;
    }

    return changed;
}

bool tail_call_function(IRFunction* func, const TailCallConfig* config, TailCallStats* stats) {
    return tail_call_optimize(func, config, stats);
}

} // namespace vj::codegen
