#pragma once

#include "vj/ssa_opt.hpp"

namespace vj::ir {

bool ssa_opt_run_pass_impl(IRFunction* func, OptimizationPass* pass);
bool ssa_opt_run_pipeline_impl(IRFunction* func, OptimizationConfig config,
                               OptPassStats* stats_out);
size_t ssa_opt_run_pipeline_iterative_impl(IRFunction* func, OptimizationConfig config,
                                           size_t max_iterations);
bool ssa_opt_constant_propagation_impl(IRFunction* func);
bool ssa_opt_is_constant_impl(IRValue* value, ConstantInfo* info_out);
bool ssa_opt_dead_code_elimination_impl(IRFunction* func);
bool ssa_opt_is_live_impl(IRInstruction* inst);
size_t ssa_opt_get_value_uses_impl(IRValue* value, IRFunction* func, IRInstruction** uses_out,
                                   size_t max_uses);
bool ssa_opt_copy_propagation_impl(IRFunction* func);
bool ssa_opt_is_copy_impl(IRInstruction* inst);
size_t ssa_opt_merge_values_impl(IRValue* from, IRValue* to, IRFunction* func);
bool ssa_opt_algebraic_simplification_impl(IRFunction* func);
bool ssa_opt_can_simplify_binop_impl(IROpcode opcode, IRValue* op1, IRValue* op2,
                                     IRValue** result_out);
bool ssa_opt_constant_folding_impl(IRFunction* func);
bool ssa_opt_fold_binop_impl(IROpcode opcode, IRValue* op1, IRValue* op2, IRType* result_type,
                             IRValue** result_out);
bool ssa_opt_fold_unop_impl(IROpcode opcode, IRValue* op, IRType* result_type,
                            IRValue** result_out);
bool ssa_opt_common_subexpression_elimination_impl(IRFunction* func);
bool ssa_opt_compute_expr_signature_impl(IRInstruction* inst, ExprSignature* sig_out);
bool ssa_opt_has_side_effects_impl(IRInstruction* inst);
bool ssa_opt_values_equal_impl(IRValue* v1, IRValue* v2);
bool ssa_opt_is_constant_value_impl(IRValue* value);
bool ssa_opt_get_const_int_impl(IRValue* value, int64_t* int_out);
size_t ssa_opt_replace_all_uses_impl(IRValue* old_value, IRValue* new_value, IRFunction* func);
bool ssa_opt_remove_instruction_impl(IRInstruction* inst);
void ssa_opt_invalidate_instruction_impl(IRInstruction* inst);
void ssa_opt_print_stats_impl(OptPassStats stats);
void ssa_opt_print_value_info_impl(IRValue* value);
bool ssa_opt_verify_after_optimization_impl(IRFunction* func);

}  // namespace vj::ir
