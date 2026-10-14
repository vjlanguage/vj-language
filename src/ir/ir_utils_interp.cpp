/**
 * VJ Language IR Utilities - Part 2
 *
 * IR Interpreter, Statistics, Diff, Debug
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/ir_utils.hpp"

// NOLINTBEGIN(readability-function-size): interpreter dispatch remains one
// auditable state-transition function.

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include <algorithm>

namespace vj::ir {

// ============================================================================
// IR Interpreter Implementation
// ============================================================================

IRInterpreter* interpreter_create(size_t stack_size) {
    IRInterpreter* interp = static_cast<IRInterpreter*>(vj_heap_calloc(1, sizeof(IRInterpreter)));
    if (!interp) {
        return nullptr;
    }

    interp->stack_size = stack_size > 0 ? stack_size : 65536;
    interp->stack = vj_heap_calloc(interp->stack_size, 1);
    if (!interp->stack) {
        vj_heap_free(interp);
        return nullptr;
    }

    interp->register_capacity = 256;
    interp->registers =
        static_cast<IRRuntimeValue*>(vj_heap_calloc(interp->register_capacity, sizeof(IRRuntimeValue)));
    if (!interp->registers) {
        vj_heap_free(interp->stack);
        vj_heap_free(interp);
        return nullptr;
    }

    interp->native_capacity = 32;
    interp->native_functions =
        static_cast<IRNativeFunction**>(vj_heap_calloc(interp->native_capacity,
                                                       sizeof(IRNativeFunction*)));
    interp->native_names = static_cast<char**>(vj_heap_calloc(interp->native_capacity, sizeof(char*)));

    interp->running = false;
    interp->halted = false;

    return interp;
}

void interpreter_destroy(IRInterpreter* interp) {
    if (!interp) {
        return;
    }

    vj_heap_free(interp->stack);
    vj_heap_free(interp->registers);
    vj_heap_free(interp->native_functions);

    for (size_t i = 0; i < interp->native_count; i++) {
        vj_heap_free(interp->native_names[i]);
    }
    vj_heap_free(interp->native_names);

    vj_heap_free(interp);
}

void interpreter_reset(IRInterpreter* interp) {
    if (!interp) {
        return;
    }

    memset(interp->stack, 0, interp->stack_size);
    interp->sp = 0;
    interp->fp = 0;

    memset(interp->registers, 0, interp->register_count * sizeof(IRRuntimeValue));
    interp->register_count = 0;

    interp->current_block = nullptr;
    interp->current_inst = nullptr;
    interp->inst_count = 0;
    interp->running = false;
    interp->halted = false;
}

void interpreter_register_native(IRInterpreter* interp, const char* name,
                                 IRNativeFunction* func) {
    if (!interp || !name || !func) {
        return;
    }

    // Check if already registered
    for (size_t i = 0; i < interp->native_count; i++) {
        if (strcmp(interp->native_names[i], name) == 0) {
            interp->native_functions[i] = func;
            return;
        }
    }

    // Grow arrays if needed
    if (interp->native_count >= interp->native_capacity) {
        interp->native_capacity *= 2;
        interp->native_functions = static_cast<IRNativeFunction**>(vj_heap_realloc(
            interp->native_functions, interp->native_capacity * sizeof(IRNativeFunction*)));
        interp->native_names =
            vj_heap_realloc(interp->native_names, interp->native_capacity * sizeof(char*));
    }

    // Add new native function
    interp->native_names[interp->native_count] = vj_heap_strdup(name);
    interp->native_functions[interp->native_count] = func;
    interp->native_count++;
}

static IRRuntimeValue get_value(IRInterpreter* interp, const IRValue* value) {
    IRRuntimeValue result = {};

    if (!value) {
        result.kind = IR_RT_VOID;
        return result;
    }

    auto const value_view = vj::IRValueView{value};
    switch (static_cast<IRValueKind>(value_view.kind())) {
        case IR_VALUE_CONSTANT:
            if (value->type) {
                auto const type_view = vj::IRValueView{value}.type();
                switch (static_cast<IRTypeKind>(type_view.kind())) {
                    case IR_TYPE_I1:
                    case IR_TYPE_I8:
                    case IR_TYPE_I16:
                    case IR_TYPE_I32:
                    case IR_TYPE_I64:
                        result.kind = IR_RT_INT;
                        result.i = value_view.constant_int();
                        break;
                    case IR_TYPE_F32:
                    case IR_TYPE_F64:
                        result.kind = IR_RT_FLOAT;
                        result.f = value_view.constant_float();
                        break;
                    case IR_TYPE_PTR:
                        result.kind = IR_RT_PTR;
                        result.ptr = const_cast<void*>(value_view.constant_pointer());
                        break;
                    default:
                        result.kind = IR_RT_INT;
                        result.i = value_view.constant_int();
                        break;
                }
            } else {
                result.kind = IR_RT_INT;
                result.i = value_view.constant_int();
            }
            break;

        case IR_VALUE_REGISTER:
            if (value_view.id() < interp->register_count) {
                return interp->registers[value_view.id()];
            }
            break;

        case IR_VALUE_ARGUMENT:
            // Arguments are stored in registers at function entry
            if (value_view.argument_index() < interp->register_count) {
                return interp->registers[value_view.argument_index()];
            }
            break;

        default:
            result.kind = IR_RT_VOID;
            break;
    }

    return result;
}

static void set_register(IRInterpreter* interp, uint32_t id, IRRuntimeValue value) {
    if (id >= interp->register_capacity) {
        interp->register_capacity = id + 64;
        interp->registers = static_cast<IRRuntimeValue*>(
            vj_heap_realloc(interp->registers, interp->register_capacity * sizeof(IRRuntimeValue)));
    }

    interp->registers[id] = value;
    if (id >= interp->register_count) {
        interp->register_count = id + 1;
    }
}

IRInterpResult interpreter_step(IRInterpreter* interp) {
    if (!interp || !interp->current_inst) {
        return IR_INTERP_HALTED;
    }

    IRInstruction const* inst = interp->current_inst;
    auto const inst_view = vj::IRInstructionView{inst};
    IRRuntimeValue result = {};

    // Get operand values
    IRRuntimeValue const zero_val = {};
    auto const operands = inst_view.operands();
    IRRuntimeValue const op0 = operands.size() > 0 ? get_value(interp, operands[0]) : zero_val;
    IRRuntimeValue const op1 = operands.size() > 1 ? get_value(interp, operands[1]) : zero_val;

    // Execute instruction
    switch (inst->opcode) {
        case IR_NOP:
            break;

        case IR_ADD:
            result.kind = op0.kind;
            if (op0.kind == IR_RT_FLOAT) {
                result.f = op0.f + op1.f;
            } else {
                result.i = op0.i + op1.i;
            }
            break;

        case IR_SUB:
            result.kind = op0.kind;
            if (op0.kind == IR_RT_FLOAT) {
                result.f = op0.f - op1.f;
            } else {
                result.i = op0.i - op1.i;
            }
            break;

        case IR_MUL:
            result.kind = op0.kind;
            if (op0.kind == IR_RT_FLOAT) {
                result.f = op0.f * op1.f;
            } else {
                result.i = op0.i * op1.i;
            }
            break;

        case IR_DIV:
            result.kind = op0.kind;
            if (op0.kind == IR_RT_FLOAT) {
                result.f = op1.f != 0 ? op0.f / op1.f : 0;
            } else {
                result.i = op1.i != 0 ? op0.i / op1.i : 0;
            }
            break;

        case IR_MOD:
            result.kind = IR_RT_INT;
            result.i = op1.i != 0 ? op0.i % op1.i : 0;
            break;

        case IR_NEG:
            result.kind = op0.kind;
            if (op0.kind == IR_RT_FLOAT) {
                result.f = -op0.f;
            } else {
                result.i = -op0.i;
            }
            break;

        case IR_AND:
            result.kind = IR_RT_INT;
            result.i = op0.i & op1.i;
            break;

        case IR_OR:
            result.kind = IR_RT_INT;
            result.i = op0.i | op1.i;
            break;

        case IR_XOR:
            result.kind = IR_RT_INT;
            result.i = op0.i ^ op1.i;
            break;

        case IR_NOT:
            result.kind = IR_RT_INT;
            result.i = ~op0.i;
            break;

        case IR_SHL:
            result.kind = IR_RT_INT;
            result.i = op0.i << op1.i;
            break;

        case IR_SHR:
            result.kind = IR_RT_INT;
            result.i = static_cast<int64_t>(static_cast<uint64_t>(op0.i) >>
                                            static_cast<uint64_t>(op1.i));
            break;

        case IR_SAR:
            result.kind = IR_RT_INT;
            result.i = op0.i >> op1.i;
            break;

        case IR_CMP_EQ:
            result.kind = IR_RT_INT;
            if (op0.kind == IR_RT_FLOAT) {
                result.i = static_cast<int64_t>(op0.f == op1.f);
            } else {
                result.i = static_cast<int64_t>(op0.i == op1.i);
            }
            break;

        case IR_CMP_NE:
            result.kind = IR_RT_INT;
            if (op0.kind == IR_RT_FLOAT) {
                result.i = static_cast<int64_t>(op0.f != op1.f);
            } else {
                result.i = static_cast<int64_t>(op0.i != op1.i);
            }
            break;

        case IR_CMP_LT:
            result.kind = IR_RT_INT;
            if (op0.kind == IR_RT_FLOAT) {
                result.i = static_cast<int64_t>(op0.f < op1.f);
            } else {
                result.i = static_cast<int64_t>(op0.i < op1.i);
            }
            break;

        case IR_CMP_LE:
            result.kind = IR_RT_INT;
            if (op0.kind == IR_RT_FLOAT) {
                result.i = static_cast<int64_t>(op0.f <= op1.f);
            } else {
                result.i = static_cast<int64_t>(op0.i <= op1.i);
            }
            break;

        case IR_CMP_GT:
            result.kind = IR_RT_INT;
            if (op0.kind == IR_RT_FLOAT) {
                result.i = static_cast<int64_t>(op0.f > op1.f);
            } else {
                result.i = static_cast<int64_t>(op0.i > op1.i);
            }
            break;

        case IR_CMP_GE:
            result.kind = IR_RT_INT;
            if (op0.kind == IR_RT_FLOAT) {
                result.i = static_cast<int64_t>(op0.f >= op1.f);
            } else {
                result.i = static_cast<int64_t>(op0.i >= op1.i);
            }
            break;

        case IR_LOG_AND:
            result.kind = IR_RT_INT;
            result.i = static_cast<int64_t>((op0.i != 0) && (op1.i) != 0);
            break;

        case IR_LOG_OR:
            result.kind = IR_RT_INT;
            result.i = static_cast<int64_t>((op0.i != 0) || (op1.i) != 0);
            break;

        case IR_LOG_NOT:
            result.kind = IR_RT_INT;
            result.i = static_cast<int64_t>(static_cast<int64_t>(op0.i) == 0);
            break;

        case IR_LOAD:
            result.kind = IR_RT_INT;
            if (op0.ptr && op0.kind == IR_RT_PTR) {
                result.i = *(int64_t*)op0.ptr;
            }
            break;

        case IR_STORE:
            if (op1.kind == IR_RT_PTR && op1.ptr) {
                *(int64_t*)op1.ptr = op0.i;
            }
            break;

        case IR_ALLOCA:
            result.kind = IR_RT_PTR;
            if (interp->sp + 8 <= interp->stack_size) {
                result.ptr = (uint8_t*)interp->stack + interp->sp;
                interp->sp += 8;
            }
            break;

        case IR_CAST:
            result = op0;
            break;

        case IR_TRUNC: // NOLINT(bugprone-branch-clone): all integer casts preserve the runtime integer slot.
            result.kind = IR_RT_INT;
            result.i = op0.i;  // Actual truncation would check target type
            break;

        case IR_ZEXT:
        case IR_SEXT:
            result.kind = IR_RT_INT;
            result.i = op0.i;  // Extension preserves or sign-extends
            break;

        case IR_ITOF:
            result.kind = IR_RT_FLOAT;
            result.f = (double)op0.i;
            break;

        case IR_FTOI:
            result.kind = IR_RT_INT;
            result.i = (int64_t)op0.f;
            break;

        case IR_FTOF:
            result.kind = IR_RT_FLOAT;
            result.f = op0.f;
            break;

        case IR_PHI:
            // PHI resolution handled at block entry
            break;

        case IR_COPY:
            result = op0;
            break;

        case IR_JUMP: {
            auto const target = inst_view.operand(0);
            if (target && target.kind() == vj::IRValueKindEnum::BasicBlock) {
                interp->current_block = const_cast<IRBasicBlock*>(target.raw()->bb.block);
                interp->current_inst = const_cast<IRInstruction*>(
                    vj::IRBlockView{interp->current_block}.first_instruction().raw());
                interp->inst_count++;
                return IR_INTERP_OK;
            }
            break;
        }

        case IR_BRANCH: {
            IRRuntimeValue const cond = get_value(interp, inst_view.branch_condition().raw());
            if (cond.i) {
                interp->current_block = const_cast<IRBasicBlock*>(inst_view.branch_true_block().raw());
            } else {
                interp->current_block = const_cast<IRBasicBlock*>(inst_view.branch_false_block().raw());
            }
            interp->current_inst = const_cast<IRInstruction*>(
                vj::IRBlockView{interp->current_block}.first_instruction().raw());
            interp->inst_count++;
            return IR_INTERP_OK;
        }

        case IR_RET:
            interp->return_value = op0;
            interp->halted = true;
            return IR_INTERP_HALTED;

        case IR_RET_VOID:
            interp->return_value.kind = IR_RT_VOID;
            interp->halted = true;
            return IR_INTERP_HALTED;

        case IR_CALL: {
            // Check for native function
            auto const function = inst_view.call_function();
            auto const call_args = inst_view.call_arguments();
            if (function && !function.name().empty()) {
                for (size_t i = 0; i < interp->native_count; i++) {
                    if (strcmp(interp->native_names[i], function.name().data()) == 0) {
                        // Gather arguments
                        IRRuntimeValue args_buf[16];
                        IRRuntimeValue* args = args_buf;
                        if (call_args.size() > 16) {
                            args = static_cast<IRRuntimeValue*>(
                                vj_heap_alloc(call_args.size() * sizeof(IRRuntimeValue)));
                        }
                        for (size_t j = 0; j < call_args.size(); j++) {
                            args[j] = get_value(interp, call_args[j]);
                        }
                        result = interp->native_functions[i](interp, args, call_args.size());
                        if (call_args.size() > 16) {
                            vj_heap_free(args);
                        }
                        break;
                    }
                }
            }
            break;
        }

        default:
            break;
    }

    // Store result in destination register
    auto const result_view = inst_view.result();
    if (result_view && result_view.kind() == vj::IRValueKindEnum::Register) {
        set_register(interp, result_view.id(), result);
    }

    // Advance to next instruction
    interp->inst_count++;
    interp->current_inst = const_cast<IRInstruction*>(inst_view.next().raw());

    // Check for end of block
    if (!interp->current_inst) {
        return IR_INTERP_HALTED;
    }

    return IR_INTERP_OK;
}

IRInterpResult interpreter_run(IRInterpreter* interp, size_t max_steps) {
    if (!interp || !interp->current_inst) {
        return IR_INTERP_ERROR;
    }

    interp->running = true;
    size_t steps = 0;

    while (interp->running && !interp->halted) {
        IRInterpResult const res = interpreter_step(interp);
        if (res != IR_INTERP_OK) {
            interp->running = false;
            return res;
        }

        steps++;
        if (max_steps > 0 && steps >= max_steps) {
            return IR_INTERP_STEPPED;
        }
    }

    return IR_INTERP_HALTED;
}

IRRuntimeValue interpreter_call(IRInterpreter* interp, const IRFunction* func,
                                const IRRuntimeValue* args, size_t arg_count) {
    IRRuntimeValue result = {};

    auto const function_view = vj::IRFunctionView{func};
    if (!interp || !function_view || !function_view.entry_block()) {
        return result;
    }

    interpreter_reset(interp);

    // Set up arguments in registers
    for (size_t i = 0; i < arg_count && i < function_view.param_count(); i++) {
        set_register(interp, (uint32_t)i, args[i]);
    }

    // Start execution at entry block
    interp->current_block = const_cast<IRBasicBlock*>(function_view.entry_block().raw());
    interp->current_inst = const_cast<IRInstruction*>(function_view.entry_block().first_instruction().raw());

    interpreter_run(interp, 0);  // Run until halted

    return interp->return_value;
}

IRRuntimeValue interpreter_get_register(const IRInterpreter* interp, uint32_t id) {
    if (interp && id < interp->register_count) {
        return interp->registers[id];
    }
    return IRRuntimeValue{};
}

void interpreter_set_register(IRInterpreter* interp, uint32_t id, IRRuntimeValue value) {
    set_register(interp, id, value);
}

// ============================================================================
// IR Statistics Implementation
// ============================================================================

IRModuleStats stats_collect(const IRModule* module) {
    IRModuleStats stats = {};

    if (!module) {
        return stats;
    }

    stats.string_count = module->string_count;
    stats.global_count = module->global_count;

    // Count functions and gather function-level stats
    auto func_view = vj::IRModuleView{module}.first_function();
    while (func_view) {
        stats.function_count++;

        if (func_view.is_declaration() || func_view.is_external()) {
            func_view = func_view.next();
            continue;
        }

        size_t func_blocks = 0;
        size_t func_insts = 0;
        [[maybe_unused]] size_t func_edges = 0;

        // Count blocks and instructions
        auto block_view = func_view.first_block();
        while (block_view) {
            func_blocks++;
            stats.block_count++;

            func_edges += block_view.successor_count();
            stats.cfg_stats.total_edges += block_view.successor_count();

            auto inst_view = block_view.first_instruction();
            while (inst_view) {
                func_insts++;
                stats.instruction_count++;

                // Count by opcode category
                int const opcode = static_cast<int>(inst_view.opcode());
                if (opcode >= IR_ADD && opcode <= IR_MOD) {
                    stats.inst_stats.arithmetic_count++;
                } else if (opcode >= IR_AND && opcode <= IR_SAR) {
                    stats.inst_stats.bitwise_count++;
                } else if (opcode >= IR_CMP_EQ && opcode <= IR_CMP_GE) {
                    stats.inst_stats.comparison_count++;
                } else if (opcode >= IR_LOAD && opcode <= IR_ALLOCA) {
                    stats.inst_stats.memory_count++;
                } else if (opcode >= IR_JUMP && opcode <= IR_RET_VOID) {
                    stats.inst_stats.control_count++;
                } else if (opcode == IR_CALL) {
                    stats.inst_stats.call_count++;
                } else if (opcode == IR_PHI) {
                    stats.inst_stats.phi_count++;
                } else if (opcode >= IR_CAST && opcode <= IR_FTOF) {
                    stats.inst_stats.conversion_count++;
                } else {
                    stats.inst_stats.other_count++;
                }

                inst_view = inst_view.next();
            }

            block_view = block_view.next();
        }

        // Track function-level stats
        if (func_blocks > 0) {
            double const avg = static_cast<double>(func_insts) /
                               static_cast<double>(func_blocks);
            stats.block_stats.total_instructions += func_insts;
            stats.block_stats.max_avg_inst_per_block =
                std::max(avg, stats.block_stats.max_avg_inst_per_block);
        }

        stats.function_stats.max_instructions =
            std::max(func_insts, stats.function_stats.max_instructions);
        if (stats.function_stats.min_instructions == 0 ||
            func_insts < stats.function_stats.min_instructions) {
            stats.function_stats.min_instructions = func_insts;
        }

        stats.function_stats.max_blocks = std::max(func_blocks, stats.function_stats.max_blocks);

        func_view = func_view.next();
    }

    // Compute averages
    if (stats.function_count > 0) {
        stats.function_stats.avg_instructions =
            static_cast<double>(stats.instruction_count) /
            static_cast<double>(stats.function_count);
        stats.function_stats.avg_blocks = static_cast<double>(stats.block_count) /
                                          static_cast<double>(stats.function_count);
    }

    if (stats.block_count > 0) {
        stats.block_stats.avg_instructions = static_cast<double>(stats.instruction_count) /
                                             static_cast<double>(stats.block_count);
    }

    stats.cfg_stats.total_blocks = stats.block_count;
    if (stats.block_count > 0) {
        stats.cfg_stats.avg_out_degree = static_cast<double>(stats.cfg_stats.total_edges) /
                                         static_cast<double>(stats.block_count);
    }

    return stats;
}

void stats_print(const IRModuleStats* stats, FILE* out) {
    if (!stats) {
        return;
    }

    fprintf(out, "=== IR Module Statistics ===\n\n");

    fprintf(out, "Overview:\n");
    fprintf(out, "  Functions:    %zu\n", stats->function_count);
    fprintf(out, "  Blocks:       %zu\n", stats->block_count);
    fprintf(out, "  Instructions: %zu\n", stats->instruction_count);
    fprintf(out, "  Globals:      %zu\n", stats->global_count);
    fprintf(out, "  Strings:      %zu\n", stats->string_count);
    fprintf(out, "\n");

    fprintf(out, "Instruction Breakdown:\n");
    fprintf(out, "  Arithmetic:   %zu (%.1f%%)\n", stats->inst_stats.arithmetic_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.arithmetic_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "  Bitwise:      %zu (%.1f%%)\n", stats->inst_stats.bitwise_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.bitwise_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "  Comparison:   %zu (%.1f%%)\n", stats->inst_stats.comparison_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.comparison_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "  Memory:       %zu (%.1f%%)\n", stats->inst_stats.memory_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.memory_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "  Control:      %zu (%.1f%%)\n", stats->inst_stats.control_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.control_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "  Calls:        %zu (%.1f%%)\n", stats->inst_stats.call_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.call_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "  PHI nodes:    %zu (%.1f%%)\n", stats->inst_stats.phi_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.phi_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "  Conversions:  %zu (%.1f%%)\n", stats->inst_stats.conversion_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.conversion_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "  Other:        %zu (%.1f%%)\n", stats->inst_stats.other_count,
            stats->instruction_count > 0
                ? 100.0 * static_cast<double>(stats->inst_stats.other_count) /
                      static_cast<double>(stats->instruction_count)
                : 0);
    fprintf(out, "\n");

    fprintf(out, "Function Statistics:\n");
    fprintf(out, "  Avg instructions: %.1f\n", stats->function_stats.avg_instructions);
    fprintf(out, "  Max instructions: %zu\n", stats->function_stats.max_instructions);
    fprintf(out, "  Min instructions: %zu\n", stats->function_stats.min_instructions);
    fprintf(out, "  Avg blocks:       %.1f\n", stats->function_stats.avg_blocks);
    fprintf(out, "  Max blocks:       %zu\n", stats->function_stats.max_blocks);
    fprintf(out, "\n");

    fprintf(out, "Block Statistics:\n");
    fprintf(out, "  Avg instructions: %.1f\n", stats->block_stats.avg_instructions);
    fprintf(out, "  Max avg inst:     %.1f\n", stats->block_stats.max_avg_inst_per_block);
    fprintf(out, "\n");

    fprintf(out, "CFG Statistics:\n");
    fprintf(out, "  Total blocks:   %zu\n", stats->cfg_stats.total_blocks);
    fprintf(out, "  Total edges:    %zu\n", stats->cfg_stats.total_edges);
    fprintf(out, "  Avg out-degree: %.2f\n", stats->cfg_stats.avg_out_degree);
    fprintf(out, "\n");
}

// ============================================================================
// IR Diff Implementation
// ============================================================================

IRDiffResult* diff_modules(const IRModule* a, const IRModule* b, const IRDiffOptions* opts) {
    (void)opts;  // Unused for now
    IRDiffResult* diff = static_cast<IRDiffResult*>(vj_heap_calloc(1, sizeof(IRDiffResult)));
    if (!diff) {
        return nullptr;
    }

    diff->capacity = 64;
    diff->entries = static_cast<IRDiffEntry*>(vj_heap_calloc(diff->capacity, sizeof(IRDiffEntry)));

    if (!a && !b) {
        return diff;
    }

    (void)a;  // For future use
    (void)b;  // For future use

    // Compare functions by name
    // Build name sets for both modules
    if (a) {
        IRFunction const* fa = a->first_function;
        while (fa) {
            bool found = false;
            if (b) {
                IRFunction const* fb = b->first_function;
                while (fb) {
                    if (fa->name && fb->name && strcmp(fa->name, fb->name) == 0) {
                        found = true;
                        // Compare function contents (simplified)
                        // Full implementation would compare block-by-block
                        break;
                    }
                    fb = fb->next;
                }
            }

            if (!found) {
                // Function removed
                if (diff->count >= diff->capacity) {
                    diff->capacity *= 2;
                    diff->entries = static_cast<IRDiffEntry*>(
                        vj_heap_realloc(diff->entries, diff->capacity * sizeof(IRDiffEntry)));
                }
                IRDiffEntry* e = &diff->entries[diff->count++];
                e->type = IR_DIFF_REMOVED;
                e->function_name = fa->name;
                e->old_value = nullptr;
                e->new_value = nullptr;
                diff->removed_count++;
            }
            fa = fa->next;
        }
    }

    if (b) {
        IRFunction const* fb = b->first_function;
        while (fb) {
            bool found = false;
            if (a) {
                IRFunction const* fa = a->first_function;
                while (fa) {
                    if (fa->name && fb->name && strcmp(fa->name, fb->name) == 0) {
                        found = true;
                        break;
                    }
                    fa = fa->next;
                }
            }

            if (!found) {
                // Function added
                if (diff->count >= diff->capacity) {
                    diff->capacity *= 2;
                    diff->entries = static_cast<IRDiffEntry*>(
                        vj_heap_realloc(diff->entries, diff->capacity * sizeof(IRDiffEntry)));
                }
                IRDiffEntry* e = &diff->entries[diff->count++];
                e->type = IR_DIFF_ADDED;
                e->function_name = fb->name;
                e->old_value = nullptr;
                e->new_value = nullptr;
                diff->added_count++;
            }
            fb = fb->next;
        }
    }

    return diff;
}

void diff_destroy(IRDiffResult* diff) {
    if (!diff) {
        return;
    }
    vj_heap_free(diff->entries);
    vj_heap_free(diff);
}

void diff_print(const IRDiffResult* diff, FILE* out, bool use_colors) {
    if (!diff) {
        return;
    }

    fprintf(out, "=== IR Diff ===\n");
    fprintf(out, "Added: %zu, Removed: %zu, Modified: %zu, Moved: %zu\n\n", diff->added_count,
            diff->removed_count, diff->modified_count, diff->moved_count);

    for (size_t i = 0; i < diff->count; i++) {
        const IRDiffEntry* e = &diff->entries[i];

        const char* color = "";
        const char* reset = "";

        if (use_colors) {
            reset = "\033[0m";
            switch (e->type) {
                case IR_DIFF_ADDED:
                    color = "\033[32m";  // Green
                    break;
                case IR_DIFF_REMOVED:
                    color = "\033[31m";  // Red
                    break;
                case IR_DIFF_MODIFIED:
                    color = "\033[33m";  // Yellow
                    break;
                case IR_DIFF_MOVED:
                    color = "\033[36m";  // Cyan
                    break;
                default:
                    break;
            }
        }

        switch (e->type) {
            case IR_DIFF_ADDED:
                fprintf(out, "%s+ function %s%s\n", color, e->function_name, reset);
                break;
            case IR_DIFF_REMOVED:
                fprintf(out, "%s- function %s%s\n", color, e->function_name, reset);
                break;
            case IR_DIFF_MODIFIED:
                fprintf(out, "%s~ function %s%s\n", color, e->function_name, reset);
                break;
            case IR_DIFF_MOVED:
                fprintf(out, "%s> function %s%s\n", color, e->function_name, reset);
                break;
            default:
                break;
        }
    }
}

// ============================================================================
// IR Debug Implementation
// ============================================================================

IRDebugSession* debug_create(IRModule* module) {
    IRDebugSession* session = static_cast<IRDebugSession*>(vj_heap_calloc(1, sizeof(IRDebugSession)));
    if (!session) {
        return nullptr;
    }

    session->module = module;
    session->breakpoint_capacity = 16;
    session->breakpoints =
        static_cast<IRBreakpoint*>(vj_heap_calloc(session->breakpoint_capacity, sizeof(IRBreakpoint)));
    session->next_breakpoint_id = 1;  // Start at 1 so 0 can indicate failure

    session->interp = interpreter_create(65536);

    return session;
}

void debug_destroy(IRDebugSession* session) {
    if (!session) {
        return;
    }

    for (size_t i = 0; i < session->breakpoint_count; i++) {
        vj_heap_free(session->breakpoints[i].file);
        vj_heap_free(session->breakpoints[i].function_name);
    }
    vj_heap_free(session->breakpoints);

    interpreter_destroy(session->interp);
    vj_heap_free(session);
}

uint32_t debug_set_breakpoint(IRDebugSession* session, const char* func_name, uint32_t block_id,
                              uint32_t inst_index) {
    if (!session) {
        return 0;
    }

    // Grow array if needed
    if (session->breakpoint_count >= session->breakpoint_capacity) {
        session->breakpoint_capacity *= 2;
        session->breakpoints = static_cast<IRBreakpoint*>(
            vj_heap_realloc(session->breakpoints, session->breakpoint_capacity * sizeof(IRBreakpoint)));
    }

    IRBreakpoint* bp = &session->breakpoints[session->breakpoint_count];
    bp->id = session->next_breakpoint_id++;
    bp->function_name = func_name ? vj_heap_strdup(func_name) : nullptr;
    bp->block_id = block_id;
    bp->inst_index = inst_index;
    bp->enabled = true;
    bp->hit_count = 0;
    bp->condition = nullptr;
    bp->file = nullptr;
    bp->line = 0;

    session->breakpoint_count++;

    return bp->id;
}

bool debug_remove_breakpoint(IRDebugSession* session, uint32_t bp_id) {
    if (!session) {
        return false;
    }

    for (size_t i = 0; i < session->breakpoint_count; i++) {
        if (session->breakpoints[i].id == bp_id) {
            vj_heap_free(session->breakpoints[i].file);
            vj_heap_free(session->breakpoints[i].function_name);

            // Shift remaining breakpoints
            for (size_t j = i; j < session->breakpoint_count - 1; j++) {
                session->breakpoints[j] = session->breakpoints[j + 1];
            }
            session->breakpoint_count--;
            return true;
        }
    }

    return false;
}

void debug_enable_breakpoint(IRDebugSession* session, uint32_t bp_id, bool enable) {
    if (!session) {
        return;
    }

    for (size_t i = 0; i < session->breakpoint_count; i++) {
        if (session->breakpoints[i].id == bp_id) {
            session->breakpoints[i].enabled = enable;
            return;
        }
    }
}

void debug_start(IRDebugSession* session, const IRFunction* func) {
    if (!session || !func) {
        return;
    }

    interpreter_reset(session->interp);
    auto const function_view = vj::IRFunctionView{func};
    session->current_function = func;
    session->current_block = const_cast<IRBasicBlock*>(function_view.entry_block().raw());
    session->current_inst = const_cast<IRInstruction*>(function_view.entry_block().first_instruction().raw());
    session->step_count = 0;
    session->is_running = true;

    session->interp->current_block = session->current_block;
    session->interp->current_inst = session->current_inst;
}

static bool check_breakpoints(IRDebugSession* session) {
    if (!session || !session->current_inst) {
        return false;
    }

    for (size_t i = 0; i < session->breakpoint_count; i++) {
        IRBreakpoint* bp = &session->breakpoints[i];
        if (!bp->enabled) {
            continue;
        }

        // Check if current instruction matches breakpoint
        if (session->current_block && session->current_inst) {
            // Match by function name
            if (bp->function_name && session->current_function && session->current_function->name) {
                if (strcmp(bp->function_name, session->current_function->name) != 0) {
                    continue;
                }
            }

            // Match by block ID
            if (bp->block_id != 0 && session->current_block->id != bp->block_id) {
                continue;
            }

            // Match by instruction index
            if (bp->inst_index != 0) {
                uint32_t idx = 0;
                IRInstruction const* inst = session->current_block->first_inst;
                while (inst && inst != session->current_inst) {
                    idx++;
                    inst = inst->next;
                }
                if (idx != bp->inst_index) {
                    continue;
                }
            }

            // Match by source line
            if (bp->line != 0 && session->current_inst->debug_loc.line != bp->line) {
                continue;
            }

            bp->hit_count++;
            return true;
        }
    }

    return false;
}

IRDebugEvent debug_step(IRDebugSession* session) {
    if (!session || !session->is_running) {
        return IR_DBG_HALTED;
    }

    if (!session->interp->current_inst) {
        session->is_running = false;
        return IR_DBG_HALTED;
    }

    // Execute one instruction
    IRInterpResult const res = interpreter_step(session->interp);

    // Update session state
    session->current_block = session->interp->current_block;
    session->current_inst = session->interp->current_inst;
    session->step_count++;

    if (res == IR_INTERP_HALTED) {
        session->is_running = false;
        return IR_DBG_HALTED;
    }

    if (res == IR_INTERP_ERROR) {
        return IR_DBG_ERROR;
    }

    // Check breakpoints
    if (check_breakpoints(session)) {
        return IR_DBG_BREAKPOINT;
    }

    return IR_DBG_STEPPED;
}

IRDebugEvent debug_continue(IRDebugSession* session) {
    if (!session || !session->is_running) {
        return IR_DBG_HALTED;
    }

    while (session->is_running) {
        IRDebugEvent const event = debug_step(session);

        if (event == IR_DBG_BREAKPOINT || event == IR_DBG_HALTED || event == IR_DBG_ERROR) {
            return event;
        }
    }

    return IR_DBG_HALTED;
}

IRDebugEvent debug_step_over(IRDebugSession* session) {
    // Simplified: just step
    // Full implementation would track call depth
    return debug_step(session);
}

IRDebugEvent debug_step_out(IRDebugSession* session) {
    // Simplified: run until return
    if (!session || !session->is_running) {
        return IR_DBG_HALTED;
    }

    while (session->is_running && session->interp->current_inst) {
        if (session->interp->current_inst->opcode == IR_RET ||
            session->interp->current_inst->opcode == IR_RET_VOID) {
            debug_step(session);
            return IR_DBG_HALTED;
        }

        IRDebugEvent const event = debug_step(session);
        if (event == IR_DBG_BREAKPOINT || event == IR_DBG_HALTED || event == IR_DBG_ERROR) {
            return event;
        }
    }

    return IR_DBG_HALTED;
}

void debug_stop(IRDebugSession* session) {
    if (!session) {
        return;
    }
    session->is_running = false;
}

IRRuntimeValue debug_get_value(const IRDebugSession* session, const char* name) {
    IRRuntimeValue result = {};

    if (!session || !name || !session->current_function) {
        return result;
    }

    // Search for register by name
    auto block_view = vj::IRFunctionView{session->current_function}.first_block();
    while (block_view) {
        auto inst_view = block_view.first_instruction();
        while (inst_view) {
            auto const value = inst_view.result();
            if (value && value.name() == name) {
                return interpreter_get_register(session->interp, value.id());
            }
            inst_view = inst_view.next();
        }
        block_view = block_view.next();
    }

    return result;
}

void debug_print_stack_trace(const IRDebugSession* session, FILE* out) {
    if (!session) {
        return;
    }

    fprintf(out, "Stack trace:\n");
    fprintf(out, "  #0 ");

    if (session->current_function && session->current_function->name) {
        fprintf(out, "%s", session->current_function->name);
    } else {
        fprintf(out, "<unknown>");
    }

    fprintf(out, " at ");

    if (session->current_block) {
        if (session->current_block->name) {
            fprintf(out, "%%%s", session->current_block->name);
        } else {
            fprintf(out, "%%bb%u", session->current_block->id);
        }
    }

    if (session->current_inst && session->current_inst->debug_loc.file) {
        fprintf(out, " (%s:%u)", session->current_inst->debug_loc.file,
                session->current_inst->debug_loc.line);
    }

    fprintf(out, "\n");
}

void debug_print_registers(const IRDebugSession* session, FILE* out) {
    if (!session || !session->interp) {
        return;
    }

    fprintf(out, "Registers (%zu used):\n", session->interp->register_count);

    for (size_t i = 0; i < session->interp->register_count && i < 16; i++) {
        IRRuntimeValue const v = session->interp->registers[i];
        fprintf(out, "  %%t%zu = ", i);

        switch (v.kind) {
            case IR_RT_INT:
                fprintf(out, "%lld (i64)", (long long)v.i);
                break;
            case IR_RT_FLOAT:
                fprintf(out, "%g (f64)", v.f);
                break;
            case IR_RT_PTR:
                fprintf(out, "%p (ptr)", v.ptr);
                break;
            case IR_RT_VOID:
            default:
                fprintf(out, "void");
                break;
        }
        fprintf(out, "\n");
    }

    if (session->interp->register_count > 16) {
        fprintf(out, "  ... (%zu more)\n", session->interp->register_count - 16);
    }
}

void debug_print_current(const IRDebugSession* session, FILE* out) {
    if (!session || !session->current_inst) {
        fprintf(out, "<no current instruction>\n");
        return;
    }

    fprintf(out, "=> ");
    IRPrintOptions opts = ir_print_options_default();
    opts.output = out;
    ir_print_instruction_ex(session->current_inst, &opts);
    fprintf(out, "\n");
}

}  // namespace vj::ir
// NOLINTEND(readability-function-size)
