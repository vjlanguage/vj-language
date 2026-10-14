#pragma once

#include "vj/algebraic.hpp"

namespace vj::codegen {

AlgebraicConfig algebraic_default_config_impl(void);
AlgebraicConfig algebraic_aggressive_config_impl(void);
bool is_constant_zero_impl(IRValue* value);
bool is_constant_one_impl(IRValue* value);
bool is_constant_all_ones_impl(IRValue* value);
int is_power_of_two_impl(IRValue* value);
IRValue* create_zero_impl(IRType* type);
IRValue* create_one_impl(IRType* type);
SimplifyResult simplify_add_impl(IRInstruction* inst);
SimplifyResult simplify_sub_impl(IRInstruction* inst);
SimplifyResult simplify_mul_impl(IRInstruction* inst);
SimplifyResult simplify_div_impl(IRInstruction* inst);
SimplifyResult simplify_mod_impl(IRInstruction* inst);
SimplifyResult simplify_and_impl(IRInstruction* inst);
SimplifyResult simplify_or_impl(IRInstruction* inst);
SimplifyResult simplify_xor_impl(IRInstruction* inst);
SimplifyResult simplify_shl_impl(IRInstruction* inst);
SimplifyResult simplify_shr_impl(IRInstruction* inst);
SimplifyResult simplify_neg_impl(IRInstruction* inst);
SimplifyResult simplify_not_impl(IRInstruction* inst);
SimplifyResult simplify_cmp_impl(IRInstruction* inst);
SimplifyResult algebraic_simplify_inst_impl(IRInstruction* inst, const AlgebraicConfig* config);
bool algebraic_simplify_block_impl(IRBasicBlock* block, const AlgebraicConfig* config, AlgebraicStats* stats_out);
bool algebraic_simplify_function_impl(IRFunction* func, const AlgebraicConfig* config, AlgebraicStats* stats_out);
bool algebraic_simplify_module_impl(IRModule* module, const AlgebraicConfig* config, AlgebraicStats* stats_out);
void algebraic_print_stats_impl(const AlgebraicStats* stats);

} // namespace vj::codegen
