#pragma once

#include "vj/ir_utils.hpp"

namespace vj::ir {

IRInterpreter* interpreter_create(size_t stack_size);
void interpreter_destroy(IRInterpreter* interp);
void interpreter_reset(IRInterpreter* interp);
void interpreter_register_native(IRInterpreter* interp, const char* name, IRNativeFunction* func);
IRRuntimeValue interpreter_call(IRInterpreter* interp, const IRFunction* func,
                                const IRRuntimeValue* args, size_t arg_count);
IRInterpResult interpreter_step(IRInterpreter* interp);
IRInterpResult interpreter_run(IRInterpreter* interp, size_t max_steps);
IRRuntimeValue interpreter_get_register(const IRInterpreter* interp, uint32_t id);
void interpreter_set_register(IRInterpreter* interp, uint32_t id, IRRuntimeValue value);

IRModuleStats stats_collect(const IRModule* module);
void stats_print(const IRModuleStats* stats, FILE* out);

IRDiffResult* diff_modules(const IRModule* a, const IRModule* b, const IRDiffOptions* opts);
void diff_destroy(IRDiffResult* diff);
void diff_print(const IRDiffResult* diff, FILE* out, bool use_colors);

IRDebugSession* debug_create(IRModule* module);
void debug_destroy(IRDebugSession* session);
uint32_t debug_set_breakpoint(IRDebugSession* session, const char* func_name,
                              uint32_t block_id, uint32_t inst_index);
bool debug_remove_breakpoint(IRDebugSession* session, uint32_t bp_id);
void debug_enable_breakpoint(IRDebugSession* session, uint32_t bp_id, bool enable);
void debug_start(IRDebugSession* session, const IRFunction* func);
IRDebugEvent debug_step(IRDebugSession* session);
IRDebugEvent debug_continue(IRDebugSession* session);
IRDebugEvent debug_step_over(IRDebugSession* session);
IRDebugEvent debug_step_out(IRDebugSession* session);
void debug_stop(IRDebugSession* session);
IRRuntimeValue debug_get_value(const IRDebugSession* session, const char* name);
void debug_print_stack_trace(const IRDebugSession* session, FILE* out);
void debug_print_registers(const IRDebugSession* session, FILE* out);
void debug_print_current(const IRDebugSession* session, FILE* out);

}  // namespace vj::ir
