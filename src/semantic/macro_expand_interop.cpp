#include "vj/macro_expand.hpp"
#include "vj/macro_expand_impl.hpp"

MacroEnv* macro_env_create(Arena* arena) { return vj::semantic::macro_env_create_impl(arena); }
bool macro_env_define(MacroEnv* env, ASTMacroDecl* macro) {
    return vj::semantic::macro_env_define_impl(env, macro);
}
MacroDef* macro_env_lookup(MacroEnv* env, const char* name, size_t name_len) {
    return vj::semantic::macro_env_lookup_impl(env, name, name_len);
}
MacroExpandContext macro_expand_context_init(MacroEnv* env, Arena* arena) {
    return vj::semantic::macro_expand_context_init_impl(env, arena);
}
ASTExpr* macro_expand_call(MacroExpandContext* ctx, ASTMacroCallExpr* call, Location loc) {
    return vj::semantic::macro_expand_call_impl(ctx, call, loc);
}
ASTExpr* macro_expand_expr(MacroExpandContext* ctx, ASTExpr* expr) {
    return vj::semantic::macro_expand_expr_impl(ctx, expr);
}
ASTStmt* macro_expand_stmt(MacroExpandContext* ctx, ASTStmt* stmt) {
    return vj::semantic::macro_expand_stmt_impl(ctx, stmt);
}
void macro_collect_definitions(MacroEnv* env, ASTProgram* program) {
    vj::semantic::macro_collect_definitions_impl(env, program);
}
bool macro_expand_program(MacroEnv* env, ASTProgram* program, Arena* arena) {
    return vj::semantic::macro_expand_program_impl(env, program, arena);
}
bool macro_expand_program_with_context(MacroExpandContext* ctx, ASTProgram* program) {
    return vj::semantic::macro_expand_program_with_context_impl(ctx, program);
}
