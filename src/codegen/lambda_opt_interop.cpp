/** C ABI facade for the C++20 lambda optimization implementation. */

#include "vj/lambda_opt.hpp"
#include "vj/lambda_opt_impl.hpp"

#define LAMBDA(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
LAMBDA(LambdaOptConfig, lambda_opt_default_config, (void), ())
LAMBDA(LambdaOptConfig, lambda_opt_aggressive_config, (void), ())
LAMBDA(LambdaOptConfig, lambda_opt_size_config, (void), ())
LAMBDA(void, lambda_opt_context_init, (LambdaOptContext* c, IRModule* m, const LambdaOptConfig* o), (c, m, o))
LAMBDA(void, lambda_opt_context_free, (LambdaOptContext* c), (c))
LAMBDA(bool, lambda_opt_analyze, (LambdaOptContext* c), (c))
LAMBDA(bool, lambda_opt_should_inline, (const LambdaOptContext* c, const LambdaInfo* i), (c, i))
LAMBDA(size_t, lambda_opt_inline_lambdas, (LambdaOptContext* c), (c))
LAMBDA(bool, lambda_opt_inline_at_site, (LambdaOptContext* c, IRFunction* l, IRInstruction* i), (c, l, i))
LAMBDA(size_t, lambda_opt_optimize_captures, (LambdaOptContext* c, LambdaInfo* i), (c, i))
LAMBDA(bool, lambda_opt_find_dead_captures, (LambdaOptContext* c, LambdaInfo* i), (c, i))
LAMBDA(bool, lambda_opt_remove_dead_captures, (LambdaOptContext* c, IRFunction* l, const size_t* d, size_t n), (c, l, d, n))
LAMBDA(bool, lambda_opt_captures_to_params, (LambdaOptContext* c, IRFunction* l), (c, l))
LAMBDA(bool, lambda_opt_can_lift, (const LambdaOptContext* c, const LambdaInfo* i), (c, i))
LAMBDA(IRFunction*, lambda_opt_lift_lambda, (LambdaOptContext* c, IRFunction* l), (c, l))
LAMBDA(size_t, lambda_opt_lift_all, (LambdaOptContext* c), (c))
LAMBDA(bool, lambda_optimize_module, (IRModule* m, const LambdaOptConfig* c), (m, c))
LAMBDA(bool, lambda_optimize_function, (IRFunction* f, const LambdaOptConfig* c), (f, c))
LAMBDA(bool, native_closure_bind_lower, (IRModule* m), (m))
#undef LAMBDA
