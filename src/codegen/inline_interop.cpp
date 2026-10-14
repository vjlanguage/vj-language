/** C ABI facade for the C++20 function-inlining implementation. */

#include "vj/inline.hpp"
#include "vj/inline_impl.hpp"

#define INLINE(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
INLINE(InlineConfig, inline_default_config, (void), ())
INLINE(InlineConfig, inline_aggressive_config, (void), ())
INLINE(InlineConfig, inline_size_config, (void), ())
INLINE(uint32_t, inline_count_call_sites, (IRModule* m, IRFunction* f), (m, f))
INLINE(uint32_t, inline_get_function_size, (IRFunction* f), (f))
INLINE(bool, inline_is_recursive, (IRFunction* c, IRFunction* f), (c, f))
INLINE(bool, inline_is_indirect, (IRInstruction* i), (i))
INLINE(void, inline_analyze_call, (InlineCandidate* c, const InlineConfig* o), (c, o))
INLINE(int32_t, inline_compute_cost, (InlineCandidate* c, const InlineConfig* o), (c, o))
INLINE(InlineDecision, inline_should_inline, (InlineCandidate* c, const InlineConfig* o), (c, o))
INLINE(bool, inline_call, (IRInstruction* i, IRFunction* f), (i, f))
INLINE(bool, inline_function_calls, (IRModule* m, IRFunction* f, const InlineConfig* c, InlineStats* s), (m, f, c, s))
INLINE(bool, inline_optimize_function, (IRFunction* f, IRModule* m, const InlineConfig* c, InlineStats* s), (f, m, c, s))
INLINE(bool, inline_optimize_module, (IRModule* m, const InlineConfig* c, InlineStats* s), (m, c, s))
INLINE(uint32_t, inline_delete_dead_functions, (IRModule* m), (m))
#undef INLINE
