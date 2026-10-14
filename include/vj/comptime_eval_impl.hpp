#pragma once

#include "vj/comptime_eval.hpp"
#include "vj/module.hpp"

namespace vj::semantic {

ComptimeValue comptime_error_impl(const char* message);
ComptimeValue comptime_int_impl(int64_t value);
ComptimeValue comptime_float_impl(double value);
ComptimeValue comptime_bool_impl(bool value);
ComptimeValue comptime_string_impl(const char* data, size_t length);
ComptimeValue comptime_null_impl(void);
ComptimeContext comptime_context_init_impl(Arena* arena);
void comptime_context_set_program_impl(ComptimeContext* ctx, const ASTProgram* program);
void comptime_context_set_module_loader_impl(ComptimeContext* ctx, VJModuleLoader* module_loader);
bool comptime_is_constant_impl(ASTExpr* expr);
ComptimeValue comptime_eval_expr_impl(ComptimeContext* ctx, ASTExpr* expr);
ASTExpr* comptime_value_to_expr_impl(Arena* arena, ComptimeValue value, Location loc);

}  // namespace vj::semantic
