/**
 * @file ast_mutate.hpp
 * @brief AST Mutation Utilities for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header provides utilities for in-place mutation of AST nodes.
 * Useful for optimization passes, code transformations, and refactoring.
 */

#ifndef VJ_AST_MUTATE_HPP
#define VJ_AST_MUTATE_HPP

#include "ast.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>

// ============================================================================
// Mutation Result
// ============================================================================

/**
 * @brief Result of a mutation operation
 */
enum class ASTMutateResult : unsigned char {
    AST_MUTATE_OK,              // Mutation succeeded
    AST_MUTATE_NULL_NODE,       // Target node was NULL
    AST_MUTATE_INVALID_TYPE,    // Node type doesn't support this mutation
    AST_MUTATE_OUT_OF_BOUNDS,   // Index out of bounds
    AST_MUTATE_ALLOC_FAILED,    // Arena allocation failed
};

/**
 * @brief Get string description of mutation result
 */
const char* ast_mutate_result_str(ASTMutateResult result);

// ============================================================================
// Expression Mutations
// ============================================================================

/**
 * @brief Replace the left operand of a binary expression
 * @param expr The binary expression to mutate
 * @param new_left The new left operand
 * @return Mutation result
 */
ASTMutateResult ast_mutate_binary_left(ASTExpr* expr, ASTExpr* new_left);

/**
 * @brief Replace the right operand of a binary expression
 * @param expr The binary expression to mutate
 * @param new_right The new right operand
 * @return Mutation result
 */
ASTMutateResult ast_mutate_binary_right(ASTExpr* expr, ASTExpr* new_right);

/**
 * @brief Replace the operator of a binary expression
 * @param expr The binary expression to mutate
 * @param new_op The new operator
 * @return Mutation result
 */
ASTMutateResult ast_mutate_binary_op(ASTExpr* expr, VJTokenType new_op);

/**
 * @brief Replace the operand of a unary expression
 * @param expr The unary expression to mutate
 * @param new_operand The new operand
 * @return Mutation result
 */
ASTMutateResult ast_mutate_unary_operand(ASTExpr* expr, ASTExpr* new_operand);

/**
 * @brief Replace the operator of a unary expression
 * @param expr The unary expression to mutate
 * @param new_op The new operator
 * @return Mutation result
 */
ASTMutateResult ast_mutate_unary_op(ASTExpr* expr, VJTokenType new_op);

/**
 * @brief Replace the inner expression of a grouping
 * @param expr The grouping expression to mutate
 * @param new_inner The new inner expression
 * @return Mutation result
 */
ASTMutateResult ast_mutate_grouping_inner(ASTExpr* expr, ASTExpr* new_inner);

/**
 * @brief Replace an argument in a call expression
 * @param expr The call expression to mutate
 * @param index The argument index to replace
 * @param new_arg The new argument expression
 * @return Mutation result
 */
ASTMutateResult ast_mutate_call_arg(ASTExpr* expr, size_t index, ASTExpr* new_arg);

/**
 * @brief Replace the callee in a call expression
 * @param expr The call expression to mutate
 * @param new_callee The new callee expression
 * @return Mutation result
 */
ASTMutateResult ast_mutate_call_callee(ASTExpr* expr, ASTExpr* new_callee);

/**
 * @brief Replace an element in an array literal
 * @param expr The array expression to mutate
 * @param index The element index to replace
 * @param new_element The new element expression
 * @return Mutation result
 */
ASTMutateResult ast_mutate_array_element(ASTExpr* expr, size_t index, ASTExpr* new_element);

/**
 * @brief Replace the value of an integer literal
 * @param expr The integer expression to mutate
 * @param new_value The new value
 * @return Mutation result
 */
ASTMutateResult ast_mutate_integer_value(ASTExpr* expr, long long new_value);

/**
 * @brief Replace the value of a float literal
 * @param expr The float expression to mutate
 * @param new_value The new value
 * @return Mutation result
 */
ASTMutateResult ast_mutate_float_value(ASTExpr* expr, double new_value);

/**
 * @brief Replace the value of a boolean literal
 * @param expr The boolean expression to mutate
 * @param new_value The new value
 * @return Mutation result
 */
ASTMutateResult ast_mutate_bool_value(ASTExpr* expr, bool new_value);

// ============================================================================
// Statement Mutations
// ============================================================================

/**
 * @brief Replace the expression in an expression statement
 * @param stmt The expression statement to mutate
 * @param new_expr The new expression
 * @return Mutation result
 */
ASTMutateResult ast_mutate_expr_stmt(ASTStmt* stmt, ASTExpr* new_expr);

/**
 * @brief Replace a statement in a block at a given index
 * @param stmt The block statement to mutate
 * @param index The statement index to replace
 * @param new_stmt The new statement
 * @return Mutation result
 */
ASTMutateResult ast_mutate_block_stmt(ASTStmt* stmt, size_t index, ASTStmt* new_stmt);

/**
 * @brief Insert a statement into a block at a given index
 * @param arena Arena for allocation
 * @param stmt The block statement to mutate
 * @param index The index to insert at
 * @param new_stmt The statement to insert
 * @return Mutation result
 */
ASTMutateResult ast_mutate_block_insert(Arena* arena, ASTStmt* stmt, size_t index, ASTStmt* new_stmt);

/**
 * @brief Remove a statement from a block at a given index
 * @param stmt The block statement to mutate
 * @param index The index to remove
 * @return Mutation result
 */
ASTMutateResult ast_mutate_block_remove(ASTStmt* stmt, size_t index);

/**
 * @brief Append a statement to the end of a block
 * @param arena Arena for allocation
 * @param stmt The block statement to mutate
 * @param new_stmt The statement to append
 * @return Mutation result
 */
ASTMutateResult ast_mutate_block_append(Arena* arena, ASTStmt* stmt, ASTStmt* new_stmt);

/**
 * @brief Replace the condition of an if statement
 * @param stmt The if statement to mutate
 * @param new_condition The new condition expression
 * @return Mutation result
 */
ASTMutateResult ast_mutate_if_condition(ASTStmt* stmt, ASTExpr* new_condition);

/**
 * @brief Replace the then branch of an if statement
 * @param stmt The if statement to mutate
 * @param new_then The new then branch
 * @return Mutation result
 */
ASTMutateResult ast_mutate_if_then(ASTStmt* stmt, ASTStmt* new_then);

/**
 * @brief Replace the else branch of an if statement
 * @param stmt The if statement to mutate
 * @param new_else The new else branch (can be NULL)
 * @return Mutation result
 */
ASTMutateResult ast_mutate_if_else(ASTStmt* stmt, ASTStmt* new_else);

/**
 * @brief Replace the condition of a while statement
 * @param stmt The while statement to mutate
 * @param new_condition The new condition expression
 * @return Mutation result
 */
ASTMutateResult ast_mutate_while_condition(ASTStmt* stmt, ASTExpr* new_condition);

/**
 * @brief Replace the body of a while statement
 * @param stmt The while statement to mutate
 * @param new_body The new body statement
 * @return Mutation result
 */
ASTMutateResult ast_mutate_while_body(ASTStmt* stmt, ASTStmt* new_body);

/**
 * @brief Replace the return value of a return statement
 * @param stmt The return statement to mutate
 * @param new_value The new return value (can be NULL)
 * @return Mutation result
 */
ASTMutateResult ast_mutate_return_value(ASTStmt* stmt, ASTExpr* new_value);

// ============================================================================
// Declaration Mutations
// ============================================================================

/**
 * @brief Replace the initializer of a variable declaration
 * @param decl The variable declaration to mutate
 * @param new_init The new initializer (can be NULL)
 * @return Mutation result
 */
ASTMutateResult ast_mutate_var_init(ASTDecl* decl, ASTExpr* new_init);

/**
 * @brief Replace the body of a function declaration
 * @param decl The function declaration to mutate
 * @param new_body The new body statement
 * @return Mutation result
 */
ASTMutateResult ast_mutate_func_body(ASTDecl* decl, ASTStmt* new_body);

// ============================================================================
// Expression Transformations
// ============================================================================

/**
 * @brief Wrap an expression in a grouping
 * @param arena Arena for allocation
 * @param expr Pointer to expression pointer to wrap
 * @return Mutation result
 */
ASTMutateResult ast_wrap_in_grouping(Arena* arena, ASTExpr** expr);

/**
 * @brief Unwrap a grouping expression (replace grouping with its inner)
 * @param expr Pointer to expression pointer to unwrap
 * @return Mutation result
 */
ASTMutateResult ast_unwrap_grouping(ASTExpr** expr);

/**
 * @brief Negate a boolean expression (wrap with !)
 * @param arena Arena for allocation
 * @param expr Pointer to expression pointer to negate
 * @return Mutation result
 */
ASTMutateResult ast_negate_expr(Arena* arena, ASTExpr** expr);

/**
 * @brief Convert a binary operation to its negation
 * For example: == becomes !=, < becomes >=
 * @param expr The binary expression to negate
 * @return Mutation result
 */
ASTMutateResult ast_negate_binary_op(ASTExpr* expr);

/**
 * @brief Swap the left and right operands of a commutative binary expression
 * @param expr The binary expression to swap
 * @return Mutation result
 */
ASTMutateResult ast_swap_binary_operands(ASTExpr* expr);

// ============================================================================
// Location Mutations
// ============================================================================

/**
 * @brief Update the location of an expression
 * @param expr The expression to update
 * @param new_loc The new location
 * @return Mutation result
 */
ASTMutateResult ast_mutate_expr_location(ASTExpr* expr, Location new_loc);

/**
 * @brief Update the location of a statement
 * @param stmt The statement to update
 * @param new_loc The new location
 * @return Mutation result
 */
ASTMutateResult ast_mutate_stmt_location(ASTStmt* stmt, Location new_loc);

/**
 * @brief Update the location of a declaration
 * @param decl The declaration to update
 * @param new_loc The new location
 * @return Mutation result
 */
ASTMutateResult ast_mutate_decl_location(ASTDecl* decl, Location new_loc);

#endif // VJ_AST_MUTATE_H
