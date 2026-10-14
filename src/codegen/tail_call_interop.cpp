/** C ABI facade for the C++20 tail-call optimization implementation. */

#include "vj/tail_call.hpp"
#include "vj/tail_call_impl.hpp"

#define TAIL(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
TAIL(TailCallConfig, tail_call_default_config, (void), ())
TAIL(TailCallConfig, tail_call_aggressive_config, (void), ())
TAIL(bool, tail_call_is_tail_position, (IRFunction* f, IRInstruction* i), (f, i))
TAIL(bool, tail_call_is_self_recursive, (IRFunction* f, IRInstruction* i), (f, i))
TAIL(size_t, tail_call_find_all, (IRFunction* f, IRInstruction** out, size_t n), (f, out, n))
TAIL(bool, tail_call_optimize, (IRFunction* f, const TailCallConfig* c, TailCallStats* s), (f, c, s))
TAIL(bool, tail_call_optimize_single, (IRFunction* f, IRInstruction* i), (f, i))
TAIL(bool, tail_call_function, (IRFunction* f, const TailCallConfig* c, TailCallStats* s), (f, c, s))
#undef TAIL
