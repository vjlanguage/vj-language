/** C ABI facade for the C++20 strength reduction implementation. */

#include "vj/strength_reduce.hpp"
#include "vj/strength_reduce_impl.hpp"

StrengthReduceConfig strength_reduce_default_config(void) { return vj::codegen::strength_reduce_default_config_impl(); }
StrengthReduceConfig strength_reduce_aggressive_config(void) { return vj::codegen::strength_reduce_aggressive_config_impl(); }
ReductionResult reduce_multiply(IRInstruction* i, IRBasicBlock* b, const StrengthReduceConfig* c) { return vj::codegen::reduce_multiply_impl(i, b, c); }
ReductionResult reduce_divide(IRInstruction* i, IRBasicBlock* b, const StrengthReduceConfig* c) { return vj::codegen::reduce_divide_impl(i, b, c); }
ReductionResult reduce_modulo(IRInstruction* i, IRBasicBlock* b, const StrengthReduceConfig* c) { return vj::codegen::reduce_modulo_impl(i, b, c); }
ReductionResult strength_reduce_inst(IRInstruction* i, IRBasicBlock* b, const StrengthReduceConfig* c) { return vj::codegen::strength_reduce_inst_impl(i, b, c); }
bool strength_reduce_block(IRBasicBlock* b, const StrengthReduceConfig* c, StrengthReduceStats* s) { return vj::codegen::strength_reduce_block_impl(b, c, s); }
bool strength_reduce_function(IRFunction* f, const StrengthReduceConfig* c, StrengthReduceStats* s) { return vj::codegen::strength_reduce_function_impl(f, c, s); }
bool strength_reduce_module(IRModule* m, const StrengthReduceConfig* c, StrengthReduceStats* s) { return vj::codegen::strength_reduce_module_impl(m, c, s); }
int sr_is_power_of_two(IRValue* value) { return vj::codegen::sr_is_power_of_two_impl(value); }
bool sr_can_reduce_multiply(int64_t constant, size_t max_ops) { return vj::codegen::sr_can_reduce_multiply_impl(constant, max_ops); }
int sr_get_shift_amount(int64_t value) { return vj::codegen::sr_get_shift_amount_impl(value); }
void strength_reduce_print_stats(const StrengthReduceStats* stats) { vj::codegen::strength_reduce_print_stats_impl(stats); }
