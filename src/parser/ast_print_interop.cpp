#include "vj/ast.hpp"
#include "vj/parser/ast_print_impl.hpp"

void ast_print_expr(const ASTExpr* expr, int indent) { vj::parser::ast_print_expr_impl(expr, indent); }
void ast_print_stmt(const ASTStmt* stmt, int indent) { vj::parser::ast_print_stmt_impl(stmt, indent); }
void ast_print_decl(const ASTDecl* decl, int indent) { vj::parser::ast_print_decl_impl(decl, indent); }
void ast_print(const ASTProgram* program) { vj::parser::ast_print_impl(program); }
