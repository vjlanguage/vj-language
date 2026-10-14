#include "vj/comptime_eval.hpp"
#include "vj/comptime_eval_impl.hpp"

ComptimeValue comptime_error(const char* message) {
    return vj::semantic::comptime_error_impl(message);
}
ComptimeValue comptime_int(int64_t value) { return vj::semantic::comptime_int_impl(value); }
ComptimeValue comptime_float(double value) { return vj::semantic::comptime_float_impl(value); }
ComptimeValue comptime_bool(bool value) { return vj::semantic::comptime_bool_impl(value); }
ComptimeValue comptime_string(const char* data, size_t length) {
    return vj::semantic::comptime_string_impl(data, length);
}
ComptimeValue comptime_null(void) { return vj::semantic::comptime_null_impl(); }
ComptimeContext comptime_context_init(Arena* arena) {
    return vj::semantic::comptime_context_init_impl(arena);
}
void comptime_context_set_program(ComptimeContext* ctx, const ASTProgram* program) {
    vj::semantic::comptime_context_set_program_impl(ctx, program);
}
void comptime_context_set_module_loader(ComptimeContext* ctx, VJModuleLoader* module_loader) {
    vj::semantic::comptime_context_set_module_loader_impl(ctx, module_loader);
}
bool comptime_is_constant(ASTExpr* expr) {
    return vj::semantic::comptime_is_constant_impl(expr);
}
ComptimeValue comptime_eval_expr(ComptimeContext* ctx, ASTExpr* expr) {
    return vj::semantic::comptime_eval_expr_impl(ctx, expr);
}
ASTExpr* comptime_value_to_expr(Arena* arena, ComptimeValue value, Location loc) {
    return vj::semantic::comptime_value_to_expr_impl(arena, value, loc);
}
