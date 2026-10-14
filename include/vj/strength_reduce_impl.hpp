#pragma once

#include "vj/strength_reduce.hpp"

namespace vj::codegen {

StrengthReduceConfig strength_reduce_default_config_impl(void);
StrengthReduceConfig strength_reduce_aggressive_config_impl(void);
ReductionResult reduce_multiply_impl(IRInstruction* inst, IRBasicBlock* block, const StrengthReduceConfig* config);
ReductionResult reduce_divide_impl(IRInstruction* inst, IRBasicBlock* block, const StrengthReduceConfig* config);
ReductionResult reduce_modulo_impl(IRInstruction* inst, IRBasicBlock* block, const StrengthReduceConfig* config);
ReductionResult strength_reduce_inst_impl(IRInstruction* inst, IRBasicBlock* block, const StrengthReduceConfig* config);
bool strength_reduce_block_impl(IRBasicBlock* block, const StrengthReduceConfig* config, StrengthReduceStats* stats_out);
bool strength_reduce_function_impl(IRFunction* func, const StrengthReduceConfig* config, StrengthReduceStats* stats_out);
bool strength_reduce_module_impl(IRModule* module, const StrengthReduceConfig* config, StrengthReduceStats* stats_out);
int sr_is_power_of_two_impl(IRValue* value);
bool sr_can_reduce_multiply_impl(int64_t constant, size_t max_ops);
int sr_get_shift_amount_impl(int64_t value);
void strength_reduce_print_stats_impl(const StrengthReduceStats* stats);

} // namespace vj::codegen
