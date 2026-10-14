#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTDecl* ast_func_decl_generic_impl(Arena* arena, const char* name, size_t len, ASTTypeParam* type_params, size_t type_param_count, ASTParam* params, size_t param_count, ASTStmt* body, ASTTypeExpr* return_type, bool is_variadic, ParserTokenLocation loc);
ASTDecl* ast_struct_decl_impl(Arena* arena, const char* name, size_t len, ASTTypeParam* type_params, size_t type_param_count, ASTStructFieldDecl* fields, size_t field_count, ASTDecl** methods, size_t method_count, ASTPropertyAccessor* accessors, size_t accessor_count, ParserTokenLocation loc);

}  // namespace vj::parser
