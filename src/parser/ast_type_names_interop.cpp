#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/parser/ast_type_names_impl.hpp"

const char* ast_expr_type_name(ASTExprType t) { return vj::parser::ast_expr_type_name_impl(t); }
const char* ast_stmt_type_name(ASTStmtType t) { return vj::parser::ast_stmt_type_name_impl(t); }
const char* ast_decl_type_name(ASTDeclType t) { return vj::parser::ast_decl_type_name_impl(t); }
