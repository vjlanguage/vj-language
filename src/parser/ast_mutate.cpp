/**
 * @file ast_mutate.c
 * @brief AST Mutation Utilities implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/token.hpp"
#include "vj/arena.hpp"
#include "vj/parser/ast_expr_impl.hpp"
#include "vj/parser/ast_mutate_impl.hpp"
using enum ASTMutateResult;

#include <cstring>
#include <cstddef>

namespace vj::parser {


// ============================================================================
// Mutation Result String
// ============================================================================

const char* ast_mutate_result_str_impl(ASTMutateResult result) {
    switch (result) {
        case AST_MUTATE_OK:
            return "OK";
        case AST_MUTATE_NULL_NODE:
            return "NULL node";
        case AST_MUTATE_INVALID_TYPE:
            return "Invalid node type";
        case AST_MUTATE_OUT_OF_BOUNDS:
            return "Index out of bounds";
        case AST_MUTATE_ALLOC_FAILED:
            return "Allocation failed";
    }
    return "Unknown";
}

// ============================================================================
// Expression Mutations
// ============================================================================

ASTMutateResult ast_mutate_binary_left_impl(ASTExpr* expr, ASTExpr* new_left) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_BINARY) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.binary.left = new_left;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_binary_right_impl(ASTExpr* expr, ASTExpr* new_right) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_BINARY) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.binary.right = new_right;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_binary_op_impl(ASTExpr* expr, ASTTokenKind new_op) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_BINARY) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.binary.op = new_op;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_unary_operand_impl(ASTExpr* expr, ASTExpr* new_operand) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_UNARY) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.unary.operand = new_operand;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_unary_op_impl(ASTExpr* expr, ASTTokenKind new_op) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_UNARY) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.unary.op = new_op;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_grouping_inner_impl(ASTExpr* expr, ASTExpr* new_inner) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_GROUPING) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.grouping.expr = new_inner;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_call_arg_impl(ASTExpr* expr, size_t index, ASTExpr* new_arg) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_CALL) {
        return AST_MUTATE_INVALID_TYPE;
    }
    if (index >= expr->as.call.arg_count) {
        return AST_MUTATE_OUT_OF_BOUNDS;
    }

    expr->as.call.arguments[index] = new_arg;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_call_callee_impl(ASTExpr* expr, ASTExpr* new_callee) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_CALL) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.call.callee = new_callee;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_array_element_impl(ASTExpr* expr, size_t index, ASTExpr* new_element) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_ARRAY) {
        return AST_MUTATE_INVALID_TYPE;
    }
    if (index >= expr->as.array.count) {
        return AST_MUTATE_OUT_OF_BOUNDS;
    }

    expr->as.array.elements[index] = new_element;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_integer_value_impl(ASTExpr* expr, long long new_value) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_INTEGER) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.integer_lit.value = new_value;
    expr->as.integer_lit.requires_unary_minus = false;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_float_value_impl(ASTExpr* expr, double new_value) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_FLOAT) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.float_lit.value = new_value;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_bool_value_impl(ASTExpr* expr, bool new_value) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_BOOL) {
        return AST_MUTATE_INVALID_TYPE;
    }

    expr->as.bool_lit.value = new_value;
    return AST_MUTATE_OK;
}

// ============================================================================
// Statement Mutations
// ============================================================================

ASTMutateResult ast_mutate_expr_stmt_impl(ASTStmt* stmt, ASTExpr* new_expr) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_EXPRESSION) {
        return AST_MUTATE_INVALID_TYPE;
    }

    stmt->as.expression.expr = new_expr;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_block_stmt_impl(ASTStmt* stmt, size_t index, ASTStmt* new_stmt) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_BLOCK) {
        return AST_MUTATE_INVALID_TYPE;
    }
    if (index >= stmt->as.block.count) {
        return AST_MUTATE_OUT_OF_BOUNDS;
    }

    stmt->as.block.statements[index] = new_stmt;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_block_insert_impl(Arena* arena, ASTStmt* stmt, size_t index,
                                        ASTStmt* new_stmt) {
    if (!arena || !stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_BLOCK) {
        return AST_MUTATE_INVALID_TYPE;
    }
    if (index > stmt->as.block.count) {
        return AST_MUTATE_OUT_OF_BOUNDS;
    }

    size_t const old_count = stmt->as.block.count;
    size_t const new_count = old_count + 1;

    // Allocate new array
    ASTStmt** new_stmts = static_cast<ASTStmt**>(arena_alloc(arena, new_count * sizeof(ASTStmt*)));
    if (!new_stmts) {
        return AST_MUTATE_ALLOC_FAILED;
    }

    // Copy elements before insert point
    for (size_t i = 0; i < index; i++) {
        new_stmts[i] = stmt->as.block.statements[i];
    }

    // Insert new statement
    new_stmts[index] = new_stmt;

    // Copy elements after insert point
    for (size_t i = index; i < old_count; i++) {
        new_stmts[i + 1] = stmt->as.block.statements[i];
    }

    stmt->as.block.statements = new_stmts;
    stmt->as.block.count = new_count;

    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_block_remove_impl(ASTStmt* stmt, size_t index) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_BLOCK) {
        return AST_MUTATE_INVALID_TYPE;
    }
    if (index >= stmt->as.block.count) {
        return AST_MUTATE_OUT_OF_BOUNDS;
    }

    // Shift elements down
    for (size_t i = index; i < stmt->as.block.count - 1; i++) {
        stmt->as.block.statements[i] = stmt->as.block.statements[i + 1];
    }

    stmt->as.block.count--;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_block_append_impl(Arena* arena, ASTStmt* stmt, ASTStmt* new_stmt) {
    if (!arena || !stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_BLOCK) {
        return AST_MUTATE_INVALID_TYPE;
    }

    return ast_mutate_block_insert_impl(arena, stmt, stmt->as.block.count, new_stmt);
}

ASTMutateResult ast_mutate_if_condition_impl(ASTStmt* stmt, ASTExpr* new_condition) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_IF) {
        return AST_MUTATE_INVALID_TYPE;
    }

    stmt->as.if_stmt.condition = new_condition;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_if_then_impl(ASTStmt* stmt, ASTStmt* new_then) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_IF) {
        return AST_MUTATE_INVALID_TYPE;
    }

    stmt->as.if_stmt.then_branch = new_then;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_if_else_impl(ASTStmt* stmt, ASTStmt* new_else) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_IF) {
        return AST_MUTATE_INVALID_TYPE;
    }

    stmt->as.if_stmt.else_branch = new_else;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_while_condition_impl(ASTStmt* stmt, ASTExpr* new_condition) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_WHILE) {
        return AST_MUTATE_INVALID_TYPE;
    }

    stmt->as.while_stmt.condition = new_condition;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_while_body_impl(ASTStmt* stmt, ASTStmt* new_body) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_WHILE) {
        return AST_MUTATE_INVALID_TYPE;
    }

    stmt->as.while_stmt.body = new_body;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_return_value_impl(ASTStmt* stmt, ASTExpr* new_value) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }
    if (stmt->type != STMT_RETURN) {
        return AST_MUTATE_INVALID_TYPE;
    }

    stmt->as.return_stmt.value = new_value;
    return AST_MUTATE_OK;
}

// ============================================================================
// Declaration Mutations
// ============================================================================

ASTMutateResult ast_mutate_var_init_impl(ASTDecl* decl, ASTExpr* new_init) {
    if (!decl) {
        return AST_MUTATE_NULL_NODE;
    }
    if (decl->type != DECL_VARIABLE) {
        return AST_MUTATE_INVALID_TYPE;
    }

    decl->as.var.initializer = new_init;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_func_body_impl(ASTDecl* decl, ASTStmt* new_body) {
    if (!decl) {
        return AST_MUTATE_NULL_NODE;
    }
    if (decl->type != DECL_FUNCTION) {
        return AST_MUTATE_INVALID_TYPE;
    }

    decl->as.func.body = new_body;
    return AST_MUTATE_OK;
}

// ============================================================================
// Expression Transformations
// ============================================================================

ASTMutateResult ast_wrap_in_grouping_impl(Arena* arena, ASTExpr** expr) {
    if (!arena || !expr || !*expr) {
        return AST_MUTATE_NULL_NODE;
    }

    ASTExpr* inner = *expr;
    ASTExpr* grouping = ast_grouping_expr(arena, inner, inner->location);
    if (!grouping) {
        return AST_MUTATE_ALLOC_FAILED;
    }

    *expr = grouping;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_unwrap_grouping_impl(ASTExpr** expr) {
    if (!expr || !*expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if ((*expr)->type != EXPR_GROUPING) {
        return AST_MUTATE_INVALID_TYPE;
    }

    *expr = (*expr)->as.grouping.expr;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_negate_expr_impl(Arena* arena, ASTExpr** expr) {
    if (!arena || !expr || !*expr) {
        return AST_MUTATE_NULL_NODE;
    }

    ASTExpr* inner = *expr;
    ASTExpr* negated = ast_unary_expr_impl(
        arena, ASTTokenKind::NOT, inner, true,
        ParserTokenLocation::from_legacy(inner->location));
    if (!negated) {
        return AST_MUTATE_ALLOC_FAILED;
    }

    *expr = negated;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_negate_binary_op_impl(ASTExpr* expr) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_BINARY) {
        return AST_MUTATE_INVALID_TYPE;
    }

    ASTTokenKind const op = expr->as.binary.op;
    ASTTokenKind negated;

    switch (op) {
        case ASTTokenKind::EQUAL:
            negated = ASTTokenKind::NOT_EQUAL;
            break;
        case ASTTokenKind::NOT_EQUAL:
            negated = ASTTokenKind::EQUAL;
            break;
        case ASTTokenKind::LESS:
            negated = ASTTokenKind::GREATER_EQUAL;
            break;
        case ASTTokenKind::LESS_EQUAL:
            negated = ASTTokenKind::GREATER;
            break;
        case ASTTokenKind::GREATER:
            negated = ASTTokenKind::LESS_EQUAL;
            break;
        case ASTTokenKind::GREATER_EQUAL:
            negated = ASTTokenKind::LESS;
            break;
        default:
            return AST_MUTATE_INVALID_TYPE;  // Operator cannot be negated
    }

    expr->as.binary.op = negated;
    return AST_MUTATE_OK;
}

ASTMutateResult ast_swap_binary_operands_impl(ASTExpr* expr) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }
    if (expr->type != EXPR_BINARY) {
        return AST_MUTATE_INVALID_TYPE;
    }

    ASTExpr* temp = expr->as.binary.left;
    expr->as.binary.left = expr->as.binary.right;
    expr->as.binary.right = temp;

    return AST_MUTATE_OK;
}

// ============================================================================
// Location Mutations
// ============================================================================

ASTMutateResult ast_mutate_expr_location_impl(ASTExpr* expr, ParserTokenLocation new_loc) {
    if (!expr) {
        return AST_MUTATE_NULL_NODE;
    }

    expr->location = new_loc.to_legacy();
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_stmt_location_impl(ASTStmt* stmt, ParserTokenLocation new_loc) {
    if (!stmt) {
        return AST_MUTATE_NULL_NODE;
    }

    stmt->location = new_loc.to_legacy();
    return AST_MUTATE_OK;
}

ASTMutateResult ast_mutate_decl_location_impl(ASTDecl* decl, ParserTokenLocation new_loc) {
    if (!decl) {
        return AST_MUTATE_NULL_NODE;
    }

    decl->location = new_loc.to_legacy();
    return AST_MUTATE_OK;
}

}  // namespace vj::parser
