#pragma once

#include "vj/inline.hpp"

namespace vj::codegen {

InlineConfig inline_default_config_impl(void);
InlineConfig inline_aggressive_config_impl(void);
InlineConfig inline_size_config_impl(void);
uint32_t inline_count_call_sites_impl(IRModule* module, IRFunction* func);
uint32_t inline_get_function_size_impl(IRFunction* func);
bool inline_is_recursive_impl(IRFunction* caller, IRFunction* callee);
bool inline_is_indirect_impl(IRInstruction* call);
void inline_analyze_call_impl(InlineCandidate* candidate, const InlineConfig* config);
int32_t inline_compute_cost_impl(InlineCandidate* candidate, const InlineConfig* config);
InlineDecision inline_should_inline_impl(InlineCandidate* candidate, const InlineConfig* config);
bool inline_call_impl(IRInstruction* call, IRFunction* callee);
bool inline_function_calls_impl(IRModule* module, IRFunction* func, const InlineConfig* config, InlineStats* stats);
bool inline_optimize_function_impl(IRFunction* func, IRModule* module, const InlineConfig* config, InlineStats* stats);
bool inline_optimize_module_impl(IRModule* module, const InlineConfig* config, InlineStats* stats);
uint32_t inline_delete_dead_functions_impl(IRModule* module);

} // namespace vj::codegen
