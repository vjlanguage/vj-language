/** C ABI facade for the C++20 algebraic simplification implementation. */

#include "vj/algebraic.hpp"
#include "vj/algebraic_impl.hpp"

AlgebraicConfig algebraic_default_config(void) { return vj::codegen::algebraic_default_config_impl(); }
AlgebraicConfig algebraic_aggressive_config(void) { return vj::codegen::algebraic_aggressive_config_impl(); }
bool is_constant_zero(IRValue* value) { return vj::codegen::is_constant_zero_impl(value); }
bool is_constant_one(IRValue* value) { return vj::codegen::is_constant_one_impl(value); }
bool is_constant_all_ones(IRValue* value) { return vj::codegen::is_constant_all_ones_impl(value); }
int is_power_of_two(IRValue* value) { return vj::codegen::is_power_of_two_impl(value); }
IRValue* create_zero(IRType* type) { return vj::codegen::create_zero_impl(type); }
IRValue* create_one(IRType* type) { return vj::codegen::create_one_impl(type); }
SimplifyResult simplify_add(IRInstruction* inst) { return vj::codegen::simplify_add_impl(inst); }
SimplifyResult simplify_sub(IRInstruction* inst) { return vj::codegen::simplify_sub_impl(inst); }
SimplifyResult simplify_mul(IRInstruction* inst) { return vj::codegen::simplify_mul_impl(inst); }
SimplifyResult simplify_div(IRInstruction* inst) { return vj::codegen::simplify_div_impl(inst); }
SimplifyResult simplify_mod(IRInstruction* inst) { return vj::codegen::simplify_mod_impl(inst); }
SimplifyResult simplify_and(IRInstruction* inst) { return vj::codegen::simplify_and_impl(inst); }
SimplifyResult simplify_or(IRInstruction* inst) { return vj::codegen::simplify_or_impl(inst); }
SimplifyResult simplify_xor(IRInstruction* inst) { return vj::codegen::simplify_xor_impl(inst); }
SimplifyResult simplify_shl(IRInstruction* inst) { return vj::codegen::simplify_shl_impl(inst); }
SimplifyResult simplify_shr(IRInstruction* inst) { return vj::codegen::simplify_shr_impl(inst); }
SimplifyResult simplify_neg(IRInstruction* inst) { return vj::codegen::simplify_neg_impl(inst); }
SimplifyResult simplify_not(IRInstruction* inst) { return vj::codegen::simplify_not_impl(inst); }
SimplifyResult simplify_cmp(IRInstruction* inst) { return vj::codegen::simplify_cmp_impl(inst); }
SimplifyResult algebraic_simplify_inst(IRInstruction* inst, const AlgebraicConfig* config) { return vj::codegen::algebraic_simplify_inst_impl(inst, config); }
bool algebraic_simplify_block(IRBasicBlock* block, const AlgebraicConfig* config, AlgebraicStats* stats_out) { return vj::codegen::algebraic_simplify_block_impl(block, config, stats_out); }
bool algebraic_simplify_function(IRFunction* func, const AlgebraicConfig* config, AlgebraicStats* stats_out) { return vj::codegen::algebraic_simplify_function_impl(func, config, stats_out); }
bool algebraic_simplify_module(IRModule* module, const AlgebraicConfig* config, AlgebraicStats* stats_out) { return vj::codegen::algebraic_simplify_module_impl(module, config, stats_out); }
void algebraic_print_stats(const AlgebraicStats* stats) { vj::codegen::algebraic_print_stats_impl(stats); }
