#pragma once

#include "vj/ast.hpp"

namespace vj::parser {

void ast_print_expr_impl(const ASTExpr* expr, int indent);
void ast_print_stmt_impl(const ASTStmt* stmt, int indent);
void ast_print_decl_impl(const ASTDecl* decl, int indent);
void ast_print_impl(const ASTProgram* program);

}  // namespace vj::parser
