#include "vj/ir_utils.hpp"
#include "vj/ir_utils_interp_impl.hpp"

IRInterpreter* ir_interpreter_create(size_t stack_size) { return vj::ir::interpreter_create(stack_size); }
void ir_interpreter_destroy(IRInterpreter* interp) { vj::ir::interpreter_destroy(interp); }
void ir_interpreter_reset(IRInterpreter* interp) { vj::ir::interpreter_reset(interp); }
void ir_interpreter_register_native(IRInterpreter* interp, const char* name, IRNativeFunction* func) {
    vj::ir::interpreter_register_native(interp, name, func);
}
IRRuntimeValue ir_interpreter_call(IRInterpreter* interp, const IRFunction* func,
                                   const IRRuntimeValue* args, size_t arg_count) {
    return vj::ir::interpreter_call(interp, func, args, arg_count);
}
IRInterpResult ir_interpreter_step(IRInterpreter* interp) { return vj::ir::interpreter_step(interp); }
IRInterpResult ir_interpreter_run(IRInterpreter* interp, size_t max_steps) {
    return vj::ir::interpreter_run(interp, max_steps);
}
IRRuntimeValue ir_interpreter_get_register(const IRInterpreter* interp, uint32_t id) {
    return vj::ir::interpreter_get_register(interp, id);
}
void ir_interpreter_set_register(IRInterpreter* interp, uint32_t id, IRRuntimeValue value) {
    vj::ir::interpreter_set_register(interp, id, value);
}
IRModuleStats ir_stats_collect(const IRModule* module) { return vj::ir::stats_collect(module); }
void ir_stats_print(const IRModuleStats* stats, FILE* out) { vj::ir::stats_print(stats, out); }
IRDiffResult* ir_diff_modules(const IRModule* a, const IRModule* b, const IRDiffOptions* opts) {
    return vj::ir::diff_modules(a, b, opts);
}
void ir_diff_destroy(IRDiffResult* diff) { vj::ir::diff_destroy(diff); }
void ir_diff_print(const IRDiffResult* diff, FILE* out, bool use_colors) {
    vj::ir::diff_print(diff, out, use_colors);
}
IRDebugSession* ir_debug_create(IRModule* module) { return vj::ir::debug_create(module); }
void ir_debug_destroy(IRDebugSession* session) { vj::ir::debug_destroy(session); }
uint32_t ir_debug_set_breakpoint(IRDebugSession* session, const char* func_name,
                                 uint32_t block_id, uint32_t inst_index) {
    return vj::ir::debug_set_breakpoint(session, func_name, block_id, inst_index);
}
bool ir_debug_remove_breakpoint(IRDebugSession* session, uint32_t bp_id) {
    return vj::ir::debug_remove_breakpoint(session, bp_id);
}
void ir_debug_enable_breakpoint(IRDebugSession* session, uint32_t bp_id, bool enable) {
    vj::ir::debug_enable_breakpoint(session, bp_id, enable);
}
void ir_debug_start(IRDebugSession* session, const IRFunction* func) {
    vj::ir::debug_start(session, func);
}
IRDebugEvent ir_debug_step(IRDebugSession* session) { return vj::ir::debug_step(session); }
IRDebugEvent ir_debug_continue(IRDebugSession* session) { return vj::ir::debug_continue(session); }
IRDebugEvent ir_debug_step_over(IRDebugSession* session) { return vj::ir::debug_step_over(session); }
IRDebugEvent ir_debug_step_out(IRDebugSession* session) { return vj::ir::debug_step_out(session); }
void ir_debug_stop(IRDebugSession* session) { vj::ir::debug_stop(session); }
IRRuntimeValue ir_debug_get_value(const IRDebugSession* session, const char* name) {
    return vj::ir::debug_get_value(session, name);
}
void ir_debug_print_stack_trace(const IRDebugSession* session, FILE* out) {
    vj::ir::debug_print_stack_trace(session, out);
}
void ir_debug_print_registers(const IRDebugSession* session, FILE* out) {
    vj::ir::debug_print_registers(session, out);
}
void ir_debug_print_current(const IRDebugSession* session, FILE* out) {
    vj::ir::debug_print_current(session, out);
}
