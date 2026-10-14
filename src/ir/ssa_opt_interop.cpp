#include "vj/ssa_opt.hpp"
#include "vj/ssa_opt_impl.hpp"

bool ssa_opt_run_pass(IRFunction* func, OptimizationPass* pass) {
    return vj::ir::ssa_opt_run_pass_impl(func, pass);
}
bool ssa_opt_run_pipeline(IRFunction* func, OptimizationConfig config, OptPassStats* stats_out) {
    return vj::ir::ssa_opt_run_pipeline_impl(func, config, stats_out);
}
size_t ssa_opt_run_pipeline_iterative(IRFunction* func, OptimizationConfig config,
                                      size_t max_iterations) {
    return vj::ir::ssa_opt_run_pipeline_iterative_impl(func, config, max_iterations);
}
bool ssa_opt_constant_propagation(IRFunction* func) {
    return vj::ir::ssa_opt_constant_propagation_impl(func);
}
bool ssa_opt_is_constant(IRValue* value, ConstantInfo* info_out) {
    return vj::ir::ssa_opt_is_constant_impl(value, info_out);
}
bool ssa_opt_dead_code_elimination(IRFunction* func) {
    return vj::ir::ssa_opt_dead_code_elimination_impl(func);
}
bool ssa_opt_is_live(IRInstruction* inst) { return vj::ir::ssa_opt_is_live_impl(inst); }
size_t ssa_opt_get_value_uses(IRValue* value, IRFunction* func, IRInstruction** uses_out,
                              size_t max_uses) {
    return vj::ir::ssa_opt_get_value_uses_impl(value, func, uses_out, max_uses);
}
bool ssa_opt_copy_propagation(IRFunction* func) {
    return vj::ir::ssa_opt_copy_propagation_impl(func);
}
bool ssa_opt_is_copy(IRInstruction* inst) { return vj::ir::ssa_opt_is_copy_impl(inst); }
size_t ssa_opt_merge_values(IRValue* from, IRValue* to, IRFunction* func) {
    return vj::ir::ssa_opt_merge_values_impl(from, to, func);
}
bool ssa_opt_algebraic_simplification(IRFunction* func) {
    return vj::ir::ssa_opt_algebraic_simplification_impl(func);
}
bool ssa_opt_can_simplify_binop(IROpcode opcode, IRValue* op1, IRValue* op2,
                                IRValue** result_out) {
    return vj::ir::ssa_opt_can_simplify_binop_impl(opcode, op1, op2, result_out);
}
bool ssa_opt_constant_folding(IRFunction* func) {
    return vj::ir::ssa_opt_constant_folding_impl(func);
}
bool ssa_opt_fold_binop(IROpcode opcode, IRValue* op1, IRValue* op2, IRType* result_type,
                        IRValue** result_out) {
    return vj::ir::ssa_opt_fold_binop_impl(opcode, op1, op2, result_type, result_out);
}
bool ssa_opt_fold_unop(IROpcode opcode, IRValue* op, IRType* result_type, IRValue** result_out) {
    return vj::ir::ssa_opt_fold_unop_impl(opcode, op, result_type, result_out);
}
bool ssa_opt_common_subexpression_elimination(IRFunction* func) {
    return vj::ir::ssa_opt_common_subexpression_elimination_impl(func);
}
bool ssa_opt_compute_expr_signature(IRInstruction* inst, ExprSignature* sig_out) {
    return vj::ir::ssa_opt_compute_expr_signature_impl(inst, sig_out);
}
bool ssa_opt_has_side_effects(IRInstruction* inst) {
    return vj::ir::ssa_opt_has_side_effects_impl(inst);
}
bool ssa_opt_values_equal(IRValue* v1, IRValue* v2) {
    return vj::ir::ssa_opt_values_equal_impl(v1, v2);
}
bool ssa_opt_is_constant_value(IRValue* value) {
    return vj::ir::ssa_opt_is_constant_value_impl(value);
}
bool ssa_opt_get_const_int(IRValue* value, int64_t* int_out) {
    return vj::ir::ssa_opt_get_const_int_impl(value, int_out);
}
size_t ssa_opt_replace_all_uses(IRValue* old_value, IRValue* new_value, IRFunction* func) {
    return vj::ir::ssa_opt_replace_all_uses_impl(old_value, new_value, func);
}
bool ssa_opt_remove_instruction(IRInstruction* inst) {
    return vj::ir::ssa_opt_remove_instruction_impl(inst);
}
void ssa_opt_invalidate_instruction(IRInstruction* inst) {
    vj::ir::ssa_opt_invalidate_instruction_impl(inst);
}
void ssa_opt_print_stats(OptPassStats stats) { vj::ir::ssa_opt_print_stats_impl(stats); }
void ssa_opt_print_value_info(IRValue* value) {
    vj::ir::ssa_opt_print_value_info_impl(value);
}
bool ssa_opt_verify_after_optimization(IRFunction* func) {
    return vj::ir::ssa_opt_verify_after_optimization_impl(func);
}
