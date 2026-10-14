#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTDecl* ast_var_decl_impl(Arena* arena, const char* name, size_t len, ASTExpr* init, bool is_mutable, ParserTokenLocation loc);
void ast_decl_set_binding_kind_impl(ASTDecl* decl, ASTBindingKind kind);
ASTDecl* ast_func_decl_impl(Arena* arena, const char* name, size_t len, ASTParam* params, size_t param_count, ASTStmt* body, const char* ret_type, size_t ret_type_len, bool is_variadic, bool is_operator, ASTTokenKind operator_token, const char* original_keyword, size_t original_keyword_len, ParserTokenLocation loc);
ASTDecl* ast_destruct_decl_impl(Arena* arena, ASTPattern* pattern, ASTExpr* init, bool is_mutable, ParserTokenLocation loc);
bool ast_pattern_allowed_in_context_impl(const ASTPattern* pattern, ASTPatternContext context, const ASTPattern** invalid_pattern);
bool ast_pattern_has_duplicate_bindings_impl(const ASTPattern* pattern, const ASTPattern** duplicate_pattern);

}  // namespace vj::parser
