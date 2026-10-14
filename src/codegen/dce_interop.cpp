/** C ABI facade for the C++20 dead-code elimination implementation. */

#include "vj/dce.hpp"
#include "vj/dce_impl.hpp"

#define DCE(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
DCE(DCEConfig, dce_default_config, (void), ())
DCE(DCEConfig, dce_aggressive_config, (void), ())
DCE(LivenessInfo*, liveness_create, (IRFunction* f), (f))
DCE(void, liveness_destroy, (LivenessInfo* i), (i))
DCE(bool, liveness_is_live, (LivenessInfo* i, IRValue* v), (i, v))
DCE(void, liveness_mark_live, (LivenessInfo* i, IRValue* v), (i, v))
DCE(bool, liveness_is_reachable, (LivenessInfo* i, IRBasicBlock* b), (i, b))
DCE(void, liveness_mark_reachable, (LivenessInfo* i, IRBasicBlock* b), (i, b))
DCE(bool, dce_has_side_effects, (IRInstruction* i), (i))
DCE(bool, dce_is_terminator, (IRInstruction* i), (i))
DCE(bool, dce_is_critical, (IRInstruction* i), (i))
DCE(bool, dce_result_is_used, (IRInstruction* i, IRFunction* f), (i, f))
DCE(bool, dce_simple, (IRFunction* f, const DCEConfig* c, DCEStats* s), (f, c, s))
DCE(bool, dce_simple_module, (IRModule* m, const DCEConfig* c, DCEStats* s), (m, c, s))
DCE(bool, dce_aggressive, (IRFunction* f, const DCEConfig* c, DCEStats* s), (f, c, s))
DCE(bool, dce_aggressive_module, (IRModule* m, const DCEConfig* c, DCEStats* s), (m, c, s))
DCE(void, dce_compute_reachable, (IRFunction* f, LivenessInfo* i), (f, i))
DCE(size_t, dce_remove_unreachable_blocks, (IRFunction* f, DCEStats* s), (f, s))
DCE(size_t, dce_simplify_unreachable_branches, (IRFunction* f, LivenessInfo* i, DCEStats* s), (f, i, s))
DCE(bool, dce_function, (IRFunction* f, const DCEConfig* c, DCEStats* s), (f, c, s))
DCE(bool, dce_module, (IRModule* m, const DCEConfig* c, DCEStats* s), (m, c, s))
DCE(void, dce_print_stats, (const DCEStats* s), (s))
DCE(void, dce_print_liveness, (const LivenessInfo* i), (i))
#undef DCE
