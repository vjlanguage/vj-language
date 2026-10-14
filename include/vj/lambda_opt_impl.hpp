#pragma once

#include "vj/lambda_opt.hpp"

namespace vj::codegen {

LambdaOptConfig lambda_opt_default_config_impl(void);
LambdaOptConfig lambda_opt_aggressive_config_impl(void);
LambdaOptConfig lambda_opt_size_config_impl(void);
void lambda_opt_context_init_impl(LambdaOptContext* ctx, IRModule* module, const LambdaOptConfig* config);
void lambda_opt_context_free_impl(LambdaOptContext* ctx);
bool lambda_opt_analyze_impl(LambdaOptContext* ctx);
bool lambda_opt_should_inline_impl(const LambdaOptContext* ctx, const LambdaInfo* info);
size_t lambda_opt_inline_lambdas_impl(LambdaOptContext* ctx);
bool lambda_opt_inline_at_site_impl(LambdaOptContext* ctx, IRFunction* lambda, IRInstruction* call_instr);
size_t lambda_opt_optimize_captures_impl(LambdaOptContext* ctx, LambdaInfo* info);
bool lambda_opt_find_dead_captures_impl(LambdaOptContext* ctx, LambdaInfo* info);
bool lambda_opt_remove_dead_captures_impl(LambdaOptContext* ctx, IRFunction* lambda, const size_t* dead_captures, size_t count);
bool lambda_opt_captures_to_params_impl(LambdaOptContext* ctx, IRFunction* lambda);
bool lambda_opt_can_lift_impl(const LambdaOptContext* ctx, const LambdaInfo* info);
IRFunction* lambda_opt_lift_lambda_impl(LambdaOptContext* ctx, IRFunction* lambda);
size_t lambda_opt_lift_all_impl(LambdaOptContext* ctx);
bool lambda_optimize_module_impl(IRModule* module, const LambdaOptConfig* config);
bool lambda_optimize_function_impl(IRFunction* func, const LambdaOptConfig* config);
bool native_closure_bind_lower_impl(IRModule* module);

} // namespace vj::codegen
