#pragma once

#include "vj/tail_call.hpp"

namespace vj::codegen {

TailCallConfig tail_call_default_config_impl(void);
TailCallConfig tail_call_aggressive_config_impl(void);
bool tail_call_is_tail_position_impl(IRFunction* func, IRInstruction* call_instr);
bool tail_call_is_self_recursive_impl(IRFunction* func, IRInstruction* call_instr);
size_t tail_call_find_all_impl(IRFunction* func, IRInstruction** out_calls, size_t max_calls);
bool tail_call_optimize_impl(IRFunction* func, const TailCallConfig* config, TailCallStats* stats);
bool tail_call_optimize_single_impl(IRFunction* func, IRInstruction* call_instr);
bool tail_call_function_impl(IRFunction* func, const TailCallConfig* config, TailCallStats* stats);

} // namespace vj::codegen
