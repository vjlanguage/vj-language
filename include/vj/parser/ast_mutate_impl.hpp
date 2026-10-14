#pragma once

#include "vj/ast_mutate.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

#define VJ_AST_MUTATE_IMPL_DECL(name, ...) \
    ASTMutateResult name##_impl(__VA_ARGS__)

const char* ast_mutate_result_str_impl(ASTMutateResult result);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_binary_left, ASTExpr* expr, ASTExpr* new_left);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_binary_right, ASTExpr* expr, ASTExpr* new_right);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_binary_op, ASTExpr* expr, ASTTokenKind new_op);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_unary_operand, ASTExpr* expr, ASTExpr* new_operand);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_unary_op, ASTExpr* expr, ASTTokenKind new_op);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_grouping_inner, ASTExpr* expr, ASTExpr* new_inner);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_call_arg, ASTExpr* expr, size_t index, ASTExpr* new_arg);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_call_callee, ASTExpr* expr, ASTExpr* new_callee);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_array_element, ASTExpr* expr, size_t index, ASTExpr* new_element);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_integer_value, ASTExpr* expr, long long new_value);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_float_value, ASTExpr* expr, double new_value);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_bool_value, ASTExpr* expr, bool new_value);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_expr_stmt, ASTStmt* stmt, ASTExpr* new_expr);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_block_stmt, ASTStmt* stmt, size_t index, ASTStmt* new_stmt);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_block_insert, Arena* arena, ASTStmt* stmt, size_t index, ASTStmt* new_stmt);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_block_remove, ASTStmt* stmt, size_t index);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_block_append, Arena* arena, ASTStmt* stmt, ASTStmt* new_stmt);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_if_condition, ASTStmt* stmt, ASTExpr* new_condition);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_if_then, ASTStmt* stmt, ASTStmt* new_then);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_if_else, ASTStmt* stmt, ASTStmt* new_else);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_while_condition, ASTStmt* stmt, ASTExpr* new_condition);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_while_body, ASTStmt* stmt, ASTStmt* new_body);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_return_value, ASTStmt* stmt, ASTExpr* new_value);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_var_init, ASTDecl* decl, ASTExpr* new_init);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_func_body, ASTDecl* decl, ASTStmt* new_body);
VJ_AST_MUTATE_IMPL_DECL(ast_wrap_in_grouping, Arena* arena, ASTExpr** expr);
VJ_AST_MUTATE_IMPL_DECL(ast_unwrap_grouping, ASTExpr** expr);
VJ_AST_MUTATE_IMPL_DECL(ast_negate_expr, Arena* arena, ASTExpr** expr);
VJ_AST_MUTATE_IMPL_DECL(ast_negate_binary_op, ASTExpr* expr);
VJ_AST_MUTATE_IMPL_DECL(ast_swap_binary_operands, ASTExpr* expr);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_expr_location, ASTExpr* expr, ParserTokenLocation new_loc);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_stmt_location, ASTStmt* stmt, ParserTokenLocation new_loc);
VJ_AST_MUTATE_IMPL_DECL(ast_mutate_decl_location, ASTDecl* decl, ParserTokenLocation new_loc);

#undef VJ_AST_MUTATE_IMPL_DECL

}  // namespace vj::parser
