#pragma once

#include "vj/dce.hpp"

namespace vj::codegen {

DCEConfig dce_default_config_impl(void);
DCEConfig dce_aggressive_config_impl(void);
LivenessInfo* liveness_create_impl(IRFunction* func);
void liveness_destroy_impl(LivenessInfo* info);
bool liveness_is_live_impl(LivenessInfo* info, IRValue* value);
void liveness_mark_live_impl(LivenessInfo* info, IRValue* value);
bool liveness_is_reachable_impl(LivenessInfo* info, IRBasicBlock* block);
void liveness_mark_reachable_impl(LivenessInfo* info, IRBasicBlock* block);
bool dce_has_side_effects_impl(IRInstruction* inst);
bool dce_is_terminator_impl(IRInstruction* inst);
bool dce_is_critical_impl(IRInstruction* inst);
bool dce_result_is_used_impl(IRInstruction* inst, IRFunction* func);
bool dce_simple_impl(IRFunction* func, const DCEConfig* config, DCEStats* stats_out);
bool dce_simple_module_impl(IRModule* module, const DCEConfig* config, DCEStats* stats_out);
bool dce_aggressive_impl(IRFunction* func, const DCEConfig* config, DCEStats* stats_out);
bool dce_aggressive_module_impl(IRModule* module, const DCEConfig* config, DCEStats* stats_out);
void dce_compute_reachable_impl(IRFunction* func, LivenessInfo* info);
size_t dce_remove_unreachable_blocks_impl(IRFunction* func, DCEStats* stats_out);
size_t dce_simplify_unreachable_branches_impl(IRFunction* func, LivenessInfo* info, DCEStats* stats_out);
bool dce_function_impl(IRFunction* func, const DCEConfig* config, DCEStats* stats_out);
bool dce_module_impl(IRModule* module, const DCEConfig* config, DCEStats* stats_out);
void dce_print_stats_impl(const DCEStats* stats);
void dce_print_liveness_impl(const LivenessInfo* info);

} // namespace vj::codegen
