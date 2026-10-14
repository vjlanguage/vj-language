#pragma once

/** @file ast_mutate_view.hpp @brief C++20 typed AST mutation overloads. */

#include "vj/ast_mutate.hpp"
#include "vj/parser/token_view.hpp"

ASTMutateResult ast_mutate_binary_op(ASTExpr* expr, ASTTokenKind new_op);
ASTMutateResult ast_mutate_unary_op(ASTExpr* expr, ASTTokenKind new_op);
ASTMutateResult ast_mutate_expr_location(
    ASTExpr* expr, vj::parser::ParserTokenLocation new_location);
ASTMutateResult ast_mutate_stmt_location(
    ASTStmt* stmt, vj::parser::ParserTokenLocation new_location);
ASTMutateResult ast_mutate_decl_location(
    ASTDecl* decl, vj::parser::ParserTokenLocation new_location);
