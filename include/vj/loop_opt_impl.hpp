#pragma once

#include "vj/loop_opt.hpp"

namespace vj::codegen {

LoopOptConfig loop_opt_default_config_impl(void);
LoopOptConfig loop_opt_aggressive_config_impl(void);
LoopOptConfig loop_opt_size_config_impl(void);
void loop_info_free_impl(LoopInfo* loop);
size_t loop_find_all_impl(IRFunction* func, LoopInfo** out_loops, size_t max_loops);
bool loop_contains_block_impl(LoopInfo* loop, IRBasicBlock* block);
bool loop_is_invariant_impl(LoopInfo* loop, IRInstruction* instr);
bool loop_get_induction_var_impl(LoopInfo* loop, IRValue** var, IRValue** init, IRValue** step);
bool loop_compute_trip_count_impl(LoopInfo* loop, uint32_t* count);
bool loop_hoist_invariants_impl(IRFunction* func, LoopInfo* loop, const LoopOptConfig* config, LoopOptStats* stats);
bool loop_unroll_impl(IRFunction* func, LoopInfo* loop, uint32_t factor, const LoopOptConfig* config);
bool loop_unroll_fully_impl(IRFunction* func, LoopInfo* loop);
uint32_t loop_decide_unroll_factor_impl(LoopInfo* loop, const LoopOptConfig* config);
bool loop_optimize_ivs_impl(IRFunction* func, LoopInfo* loop, const LoopOptConfig* config, LoopOptStats* stats);
bool loop_optimize_impl(IRFunction* func, const LoopOptConfig* config, LoopOptStats* stats);
bool loop_opt_function_impl(IRFunction* func, const LoopOptConfig* config, LoopOptStats* stats);
bool loop_invariant_motion_impl(IRFunction* func, const LoopOptConfig* config, LoopOptStats* stats);
bool loop_unroll_pass_impl(IRFunction* func, const LoopOptConfig* config, LoopOptStats* stats);

} // namespace vj::codegen
