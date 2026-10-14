#pragma once

#include "vj/ast.hpp"

namespace vj::parser {

const char* ast_expr_type_name_impl(ASTExprType type);
const char* ast_stmt_type_name_impl(ASTStmtType type);
const char* ast_decl_type_name_impl(ASTDeclType type);

}  // namespace vj::parser
