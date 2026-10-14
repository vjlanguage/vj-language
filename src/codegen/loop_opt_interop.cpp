/** C ABI facade for the C++20 loop optimization implementation. */

#include "vj/loop_opt.hpp"
#include "vj/loop_opt_impl.hpp"

#define LOOP(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
LOOP(LoopOptConfig, loop_opt_default_config, (void), ())
LOOP(LoopOptConfig, loop_opt_aggressive_config, (void), ())
LOOP(LoopOptConfig, loop_opt_size_config, (void), ())
LOOP(void, loop_info_free, (LoopInfo* l), (l))
LOOP(size_t, loop_find_all, (IRFunction* f, LoopInfo** out, size_t n), (f, out, n))
LOOP(bool, loop_contains_block, (LoopInfo* l, IRBasicBlock* b), (l, b))
LOOP(bool, loop_is_invariant, (LoopInfo* l, IRInstruction* i), (l, i))
LOOP(bool, loop_get_induction_var, (LoopInfo* l, IRValue** v, IRValue** init, IRValue** step), (l, v, init, step))
LOOP(bool, loop_compute_trip_count, (LoopInfo* l, uint32_t* count), (l, count))
LOOP(bool, loop_hoist_invariants, (IRFunction* f, LoopInfo* l, const LoopOptConfig* c, LoopOptStats* s), (f, l, c, s))
LOOP(bool, loop_unroll, (IRFunction* f, LoopInfo* l, uint32_t factor, const LoopOptConfig* c), (f, l, factor, c))
LOOP(bool, loop_unroll_fully, (IRFunction* f, LoopInfo* l), (f, l))
LOOP(uint32_t, loop_decide_unroll_factor, (LoopInfo* l, const LoopOptConfig* c), (l, c))
LOOP(bool, loop_optimize_ivs, (IRFunction* f, LoopInfo* l, const LoopOptConfig* c, LoopOptStats* s), (f, l, c, s))
LOOP(bool, loop_optimize, (IRFunction* f, const LoopOptConfig* c, LoopOptStats* s), (f, c, s))
LOOP(bool, loop_opt_function, (IRFunction* f, const LoopOptConfig* c, LoopOptStats* s), (f, c, s))
LOOP(bool, loop_invariant_motion, (IRFunction* f, const LoopOptConfig* c, LoopOptStats* s), (f, c, s))
LOOP(bool, loop_unroll_pass, (IRFunction* f, const LoopOptConfig* c, LoopOptStats* s), (f, c, s))
#undef LOOP
