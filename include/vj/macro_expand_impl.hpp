#pragma once

#include "vj/macro_expand.hpp"

namespace vj::semantic {

MacroEnv* macro_env_create_impl(Arena* arena);
bool macro_env_define_impl(MacroEnv* env, ASTMacroDecl* macro);
MacroDef* macro_env_lookup_impl(MacroEnv* env, const char* name, size_t name_len);
MacroExpandContext macro_expand_context_init_impl(MacroEnv* env, Arena* arena);
ASTExpr* macro_expand_call_impl(MacroExpandContext* ctx, ASTMacroCallExpr* call, Location loc);
ASTExpr* macro_expand_expr_impl(MacroExpandContext* ctx, ASTExpr* expr);
ASTStmt* macro_expand_stmt_impl(MacroExpandContext* ctx, ASTStmt* stmt);
void macro_collect_definitions_impl(MacroEnv* env, ASTProgram* program);
bool macro_expand_program_impl(MacroEnv* env, ASTProgram* program, Arena* arena);
bool macro_expand_program_with_context_impl(MacroExpandContext* ctx, ASTProgram* program);

}  // namespace vj::semantic
