#include "vj/ast_mutate.hpp"
#include "vj/ast_mutate_view.hpp"
#include "vj/parser/ast_mutate_impl.hpp"

#define VJ_AST_MUTATE_WRAP(name, params, args) \
    ASTMutateResult name params { return vj::parser::name##_impl args; }

const char* ast_mutate_result_str(ASTMutateResult result) {
    return vj::parser::ast_mutate_result_str_impl(result);
}
VJ_AST_MUTATE_WRAP(ast_mutate_binary_left, (ASTExpr* expr, ASTExpr* new_left), (expr, new_left))
VJ_AST_MUTATE_WRAP(ast_mutate_binary_right, (ASTExpr* expr, ASTExpr* new_right), (expr, new_right))
ASTMutateResult ast_mutate_binary_op(ASTExpr* expr, VJTokenType new_op) {
    return vj::parser::ast_mutate_binary_op_impl(expr, ast_token_kind(new_op));
}
ASTMutateResult ast_mutate_binary_op(ASTExpr* expr, ASTTokenKind new_op) {
    return vj::parser::ast_mutate_binary_op_impl(expr, new_op);
}
VJ_AST_MUTATE_WRAP(ast_mutate_unary_operand, (ASTExpr* expr, ASTExpr* new_operand), (expr, new_operand))
ASTMutateResult ast_mutate_unary_op(ASTExpr* expr, VJTokenType new_op) {
    return vj::parser::ast_mutate_unary_op_impl(expr, ast_token_kind(new_op));
}
ASTMutateResult ast_mutate_unary_op(ASTExpr* expr, ASTTokenKind new_op) {
    return vj::parser::ast_mutate_unary_op_impl(expr, new_op);
}
VJ_AST_MUTATE_WRAP(ast_mutate_grouping_inner, (ASTExpr* expr, ASTExpr* new_inner), (expr, new_inner))
VJ_AST_MUTATE_WRAP(ast_mutate_call_arg, (ASTExpr* expr, size_t index, ASTExpr* new_arg), (expr, index, new_arg))
VJ_AST_MUTATE_WRAP(ast_mutate_call_callee, (ASTExpr* expr, ASTExpr* new_callee), (expr, new_callee))
VJ_AST_MUTATE_WRAP(ast_mutate_array_element, (ASTExpr* expr, size_t index, ASTExpr* new_element), (expr, index, new_element))
VJ_AST_MUTATE_WRAP(ast_mutate_integer_value, (ASTExpr* expr, long long new_value), (expr, new_value))
VJ_AST_MUTATE_WRAP(ast_mutate_float_value, (ASTExpr* expr, double new_value), (expr, new_value))
VJ_AST_MUTATE_WRAP(ast_mutate_bool_value, (ASTExpr* expr, bool new_value), (expr, new_value))
VJ_AST_MUTATE_WRAP(ast_mutate_expr_stmt, (ASTStmt* stmt, ASTExpr* new_expr), (stmt, new_expr))
VJ_AST_MUTATE_WRAP(ast_mutate_block_stmt, (ASTStmt* stmt, size_t index, ASTStmt* new_stmt), (stmt, index, new_stmt))
VJ_AST_MUTATE_WRAP(ast_mutate_block_insert, (Arena* arena, ASTStmt* stmt, size_t index, ASTStmt* new_stmt), (arena, stmt, index, new_stmt))
VJ_AST_MUTATE_WRAP(ast_mutate_block_remove, (ASTStmt* stmt, size_t index), (stmt, index))
VJ_AST_MUTATE_WRAP(ast_mutate_block_append, (Arena* arena, ASTStmt* stmt, ASTStmt* new_stmt), (arena, stmt, new_stmt))
VJ_AST_MUTATE_WRAP(ast_mutate_if_condition, (ASTStmt* stmt, ASTExpr* new_condition), (stmt, new_condition))
VJ_AST_MUTATE_WRAP(ast_mutate_if_then, (ASTStmt* stmt, ASTStmt* new_then), (stmt, new_then))
VJ_AST_MUTATE_WRAP(ast_mutate_if_else, (ASTStmt* stmt, ASTStmt* new_else), (stmt, new_else))
VJ_AST_MUTATE_WRAP(ast_mutate_while_condition, (ASTStmt* stmt, ASTExpr* new_condition), (stmt, new_condition))
VJ_AST_MUTATE_WRAP(ast_mutate_while_body, (ASTStmt* stmt, ASTStmt* new_body), (stmt, new_body))
VJ_AST_MUTATE_WRAP(ast_mutate_return_value, (ASTStmt* stmt, ASTExpr* new_value), (stmt, new_value))
VJ_AST_MUTATE_WRAP(ast_mutate_var_init, (ASTDecl* decl, ASTExpr* new_init), (decl, new_init))
VJ_AST_MUTATE_WRAP(ast_mutate_func_body, (ASTDecl* decl, ASTStmt* new_body), (decl, new_body))
VJ_AST_MUTATE_WRAP(ast_wrap_in_grouping, (Arena* arena, ASTExpr** expr), (arena, expr))
VJ_AST_MUTATE_WRAP(ast_unwrap_grouping, (ASTExpr** expr), (expr))
VJ_AST_MUTATE_WRAP(ast_negate_expr, (Arena* arena, ASTExpr** expr), (arena, expr))
VJ_AST_MUTATE_WRAP(ast_negate_binary_op, (ASTExpr* expr), (expr))
VJ_AST_MUTATE_WRAP(ast_swap_binary_operands, (ASTExpr* expr), (expr))
ASTMutateResult ast_mutate_expr_location(ASTExpr* expr, Location new_loc) {
    return vj::parser::ast_mutate_expr_location_impl(
        expr, vj::parser::ParserTokenLocation::from_legacy(new_loc));
}
ASTMutateResult ast_mutate_stmt_location(ASTStmt* stmt, Location new_loc) {
    return vj::parser::ast_mutate_stmt_location_impl(
        stmt, vj::parser::ParserTokenLocation::from_legacy(new_loc));
}
ASTMutateResult ast_mutate_decl_location(ASTDecl* decl, Location new_loc) {
    return vj::parser::ast_mutate_decl_location_impl(
        decl, vj::parser::ParserTokenLocation::from_legacy(new_loc));
}
ASTMutateResult ast_mutate_expr_location(ASTExpr* expr,
                                         vj::parser::ParserTokenLocation new_loc) {
    return vj::parser::ast_mutate_expr_location_impl(expr, new_loc);
}
ASTMutateResult ast_mutate_stmt_location(ASTStmt* stmt,
                                         vj::parser::ParserTokenLocation new_loc) {
    return vj::parser::ast_mutate_stmt_location_impl(stmt, new_loc);
}
ASTMutateResult ast_mutate_decl_location(ASTDecl* decl,
                                         vj::parser::ParserTokenLocation new_loc) {
    return vj::parser::ast_mutate_decl_location_impl(decl, new_loc);
}

#undef VJ_AST_MUTATE_WRAP
