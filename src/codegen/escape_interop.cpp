/** C ABI facade for the C++20 escape-analysis implementation. */

#include "vj/escape.hpp"
#include "vj/escape_impl.hpp"

#define ESC(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
ESC(EscapeConfig, escape_default_config, (void), ())
ESC(EscapeConfig, escape_aggressive_config, (void), ())
ESC(void, escape_context_init, (EscapeContext* c, IRFunction* f, const EscapeConfig* o), (c, f, o))
ESC(void, escape_context_free, (EscapeContext* c), (c))
ESC(EscapeState, escape_analyze_value, (EscapeContext* c, IRValue* v), (c, v))
ESC(void, escape_analyze_function, (EscapeContext* c), (c))
ESC(bool, escape_does_escape, (EscapeContext* c, IRValue* v), (c, v))
ESC(EscapeState, escape_get_state, (EscapeContext* c, IRInstruction* a), (c, a))
ESC(bool, escape_promote_to_stack, (IRFunction* f, EscapeContext* c, EscapeStats* s), (f, c, s))
ESC(bool, escape_scalar_replacement, (IRFunction* f, EscapeContext* c, EscapeStats* s), (f, c, s))
ESC(bool, escape_optimize, (IRFunction* f, const EscapeConfig* c, EscapeStats* s), (f, c, s))
ESC(bool, escape_optimize_module, (IRModule* m, const EscapeConfig* c, EscapeStats* s), (m, c, s))
ESC(void, escape_analyze_only, (IRFunction* f, const EscapeConfig* c, EscapeStats* s), (f, c, s))
ESC(void, escape_print_results, (EscapeContext* c, FILE* out), (c, out))
#undef ESC
