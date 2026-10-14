/**
 * @file ast_visitor.cpp
 * @brief AST Visitor Pattern implementation for vjlanguage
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
#include "vj/ast_visitor.hpp"
using enum ASTVisitorResult;
using enum ASTVisitorOrder;
#include "vj/module.hpp"
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include "vj/parser/ast_visitor_impl.hpp"

using enum ASTPatternKind;
using enum ASTTypeExprKind;

namespace vj::parser {

// ============================================================================
// Internal Helper Macros
// ============================================================================

#define CHECK_RESULT(result) \
    do { \
        ASTVisitorResult _r = (result); \
        if (_r == AST_VISIT_STOP || _r == AST_VISIT_ERROR) return _r; \
        if (_r == AST_VISIT_SKIP_CHILDREN) return AST_VISIT_CONTINUE; \
    } while (0)

#define CALL_VISITOR(fn, node, ctx) \
    ((fn) ? (fn)((node), (ctx)) : AST_VISIT_CONTINUE)

// ============================================================================
// Visitor Initialization
// ============================================================================

void ast_visitor_init_impl(ASTVisitor* visitor) {
    if (!visitor) return;
    *visitor = ASTVisitor{};
    visitor->order = AST_VISIT_PRE_ORDER;
    visitor->visit_implicit_nodes = false;
}

void ast_visitor_reset_impl(ASTVisitor* visitor) {
    ast_visitor_init_impl(visitor);
}

// ============================================================================
// Expression Visitor Implementation
// ============================================================================

ASTVisitorResult ast_visitor_visit_pattern_impl(const ASTVisitor* visitor, ASTPattern* pattern,
                                           void* ctx) {
    if (!visitor || !pattern) return AST_VISIT_CONTINUE;

    ASTVisitorResult result;
    if (visitor->order == AST_VISIT_PRE_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_pattern, pattern, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
    }

    switch (pattern->kind) {
        case PATTERN_LITERAL:
            result = ast_visitor_visit_expr_impl(visitor, pattern->as.literal.value, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                result = ast_visitor_visit_pattern_impl(visitor, pattern->as.array.elements[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            result = ast_visitor_visit_pattern_impl(visitor, pattern->as.array.rest, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                result = ast_visitor_visit_pattern_impl(
                    visitor, pattern->as.struct_pattern.fields[i].pattern, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            result = ast_visitor_visit_pattern_impl(visitor, pattern->as.struct_pattern.rest, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case PATTERN_VARIANT:
            result = ast_visitor_visit_pattern_impl(visitor, pattern->as.variant.inner, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case PATTERN_RANGE:
            result = ast_visitor_visit_expr_impl(visitor, pattern->as.range.start, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, pattern->as.range.end, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case PATTERN_OR:
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                result = ast_visitor_visit_pattern_impl(
                    visitor, pattern->as.or_pattern.patterns[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case PATTERN_GUARD:
            result = ast_visitor_visit_pattern_impl(visitor, pattern->as.guard.pattern, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, pattern->as.guard.condition, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case PATTERN_WILDCARD:
        case PATTERN_IDENTIFIER:
            break;
    }

post_visit:
    if (visitor->order == AST_VISIT_POST_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_pattern_post, pattern, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult visit_params(const ASTVisitor* visitor, ASTParam* params,
                                     size_t count, void* ctx);

ASTVisitorResult ast_visitor_visit_type_impl(const ASTVisitor* visitor, ASTTypeExpr* type, void* ctx) {
    if (!visitor || !type) return AST_VISIT_CONTINUE;

    ASTVisitorResult result;
    if (visitor->order == AST_VISIT_PRE_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_type, type, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
    }

    switch (type->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            break;
        case AST_TYPE_APPLIED:
            result = ast_visitor_visit_type_impl(visitor, type->as.applied.base, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            for (size_t i = 0; i < type->as.applied.arg_count; i++) {
                result = ast_visitor_visit_type_impl(visitor, type->as.applied.type_args[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case AST_TYPE_ARRAY:
            result = ast_visitor_visit_type_impl(visitor, type->as.array.element_type, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case AST_TYPE_FUNCTION:
            for (size_t i = 0; i < type->as.function.param_count; i++) {
                result = ast_visitor_visit_type_impl(visitor, type->as.function.param_types[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            result = ast_visitor_visit_type_impl(visitor, type->as.function.return_type, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case AST_TYPE_NULLABLE:
            result = ast_visitor_visit_type_impl(visitor, type->as.nullable.inner, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case AST_TYPE_UNION:
            for (size_t i = 0; i < type->as.union_type.member_count; i++) {
                result = ast_visitor_visit_type_impl(visitor, type->as.union_type.members[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case AST_TYPE_POINTER:
        case AST_TYPE_REFERENCE:
            result = ast_visitor_visit_type_impl(visitor, type->as.pointer.pointee, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
    }

post_visit:
    if (visitor->order == AST_VISIT_POST_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_type_post, type, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    return AST_VISIT_CONTINUE;
}

/**
 * @brief Get the type-specific visitor callback for an expression
 */
static ASTExprVisitorFn get_expr_visitor(const ASTVisitor* visitor, ASTExprType type) {
    switch (type) {
        case EXPR_INTEGER:    return visitor->visit_integer;
        case EXPR_FLOAT:      return visitor->visit_float;
        case EXPR_STRING:     return visitor->visit_string;
        case EXPR_BOOL:       return visitor->visit_bool;
        case EXPR_NULL:       return visitor->visit_null;
        case EXPR_IDENTIFIER: return visitor->visit_identifier;
        case EXPR_BINARY:     return visitor->visit_binary;
        case EXPR_UNARY:      return visitor->visit_unary;
        case EXPR_TERNARY:    return visitor->visit_ternary;
        case EXPR_GROUPING:   return visitor->visit_grouping;
        case EXPR_CALL:       return visitor->visit_call;
        case EXPR_INDEX:      return visitor->visit_index;
        case EXPR_MEMBER:
        case EXPR_SCOPE_ACCESS:
            return visitor->visit_member;
        case EXPR_ARRAY:
        case EXPR_TUPLE:      return visitor->visit_array;
        case EXPR_ASSIGNMENT: return visitor->visit_assignment;
        default:              return nullptr;
    }
}

static ASTVisitorResult visit_expr_aggregate_children(const ASTVisitor* visitor, ASTExpr* expr,
                                                       void* ctx) {
    ASTVisitorResult result;
    switch (expr->type) {
        case EXPR_CALL:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.call.callee, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            for (size_t i = 0; i < expr->as.call.type_arg_count; i++) {
                result = ast_visitor_visit_type_impl(visitor, expr->as.call.type_args[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                result = ast_visitor_visit_expr_impl(visitor, expr->as.call.arguments[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case EXPR_INDEX:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.index.array, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, expr->as.index.index, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case EXPR_MEMBER:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.member.object, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case EXPR_SCOPE_ACCESS:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.scope.object, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t i = 0; i < expr->as.array.count; i++) {
                result = ast_visitor_visit_expr_impl(visitor, expr->as.array.elements[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
                result = ast_visitor_visit_expr_impl(visitor, expr->as.object_lit.fields[i].value, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case EXPR_ASSIGNMENT:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.assign.target, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, expr->as.assign.value, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
                if (expr->as.struct_lit.fields[i].value) {
                    result = ast_visitor_visit_expr_impl(visitor,
                                                    expr->as.struct_lit.fields[i].value, ctx);
                    if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
                }
            }
            break;
        case EXPR_MACRO_CALL:
            for (size_t i = 0; i < expr->as.macro_call.arg_count; i++) {
                result = ast_visitor_visit_expr_impl(visitor, expr->as.macro_call.args[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        default:
            return AST_VISIT_CONTINUE;
    }
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult visit_expr_control_children(const ASTVisitor* visitor, ASTExpr* expr,
                                                     void* ctx) {
    ASTVisitorResult result;
    switch (expr->type) {
        case EXPR_LAMBDA:
            result = visit_params(visitor, expr->as.lambda.params, expr->as.lambda.param_count, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            if (expr->as.lambda.is_expression && expr->as.lambda.body_expr) {
                result = ast_visitor_visit_expr_impl(visitor, expr->as.lambda.body_expr, ctx);
            } else if (expr->as.lambda.body_block) {
                result = ast_visitor_visit_stmt_impl(visitor, expr->as.lambda.body_block, ctx);
            } else {
                return AST_VISIT_CONTINUE;
            }
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case EXPR_DESTRUCT_ASSIGN:
            result = ast_visitor_visit_pattern_impl(visitor, expr->as.destruct_assign.pattern, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            if (expr->as.destruct_assign.value) {
                result = ast_visitor_visit_expr_impl(visitor, expr->as.destruct_assign.value, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case EXPR_COMPTIME:
            result = expr->as.comptime.is_block
                ? ast_visitor_visit_stmt_impl(visitor, expr->as.comptime.block, ctx)
                : ast_visitor_visit_expr_impl(visitor, expr->as.comptime.expr, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case EXPR_MATCH:
            if (expr->as.match.subject) {
                result = ast_visitor_visit_expr_impl(visitor, expr->as.match.subject, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                ASTMatchArm const* arm = &expr->as.match.arms[i];
                result = ast_visitor_visit_pattern_impl(visitor, arm->pattern, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
                if (arm->is_block && arm->body) {
                    result = ast_visitor_visit_stmt_impl(visitor, arm->body, ctx);
                } else if (arm->value) {
                    result = ast_visitor_visit_expr_impl(visitor, arm->value, ctx);
                } else {
                    continue;
                }
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case EXPR_CAST:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.cast.operand, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        default:
            return AST_VISIT_CONTINUE;
    }
    return AST_VISIT_CONTINUE;
}

/**
 * @brief Visit children of an expression node
 */
static ASTVisitorResult visit_expr_children(
    const ASTVisitor* visitor,
    ASTExpr* expr,
    void* ctx
) {
    if (!expr) return AST_VISIT_CONTINUE;

    ASTVisitorResult result;
    if (expr->type == EXPR_CALL || expr->type == EXPR_INDEX || expr->type == EXPR_MEMBER ||
        expr->type == EXPR_SCOPE_ACCESS || expr->type == EXPR_ARRAY || expr->type == EXPR_TUPLE ||
        expr->type == EXPR_OBJECT || expr->type == EXPR_ASSIGNMENT || expr->type == EXPR_STRUCT ||
        expr->type == EXPR_MACRO_CALL) {
        return visit_expr_aggregate_children(visitor, expr, ctx);
    }
    if (expr->type == EXPR_LAMBDA || expr->type == EXPR_DESTRUCT_ASSIGN ||
        expr->type == EXPR_COMPTIME || expr->type == EXPR_MATCH || expr->type == EXPR_CAST) {
        return visit_expr_control_children(visitor, expr, ctx);
    }

    switch (expr->type) {
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
        case EXPR_IDENTIFIER:
            // Leaf nodes - no children to visit
            break;

        case EXPR_INTERPOLATED:
            // Visit interpolation parts that are expressions
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                ASTInterpPart const* part = &expr->as.interpolated.parts[i];
                if (!part->is_literal && part->as.expr) {
                    result = ast_visitor_visit_expr_impl(visitor, part->as.expr, ctx);
                    if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
                }
            }
            break;

        case EXPR_BINARY:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.binary.left, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, expr->as.binary.right, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;

        case EXPR_UNARY:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.unary.operand, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;

        case EXPR_TERNARY:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.ternary.condition, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, expr->as.ternary.then_expr, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, expr->as.ternary.else_expr, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;

        case EXPR_GROUPING:
            result = ast_visitor_visit_expr_impl(visitor, expr->as.grouping.expr, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;

        default:
            break;

    }

    return AST_VISIT_CONTINUE;
}

ASTVisitorResult ast_visitor_visit_expr_impl(
    const ASTVisitor* visitor,
    ASTExpr* expr,
    void* ctx
) {
    if (!visitor || !expr) return AST_VISIT_CONTINUE;
    
    ASTVisitorResult result;
    ASTExprVisitorFn type_visitor = get_expr_visitor(visitor, expr->type);
    
    // Pre-order: visit node before children
    if (visitor->order == AST_VISIT_PRE_ORDER || visitor->order == AST_VISIT_BOTH) {
        // Call generic expression visitor first
        result = CALL_VISITOR(visitor->visit_expr, expr, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
        
        // Call type-specific visitor
        result = CALL_VISITOR(type_visitor, expr, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
    }
    
    // Visit children
    result = visit_expr_children(visitor, expr, ctx);
    if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    
post_visit:
    // Post-order: visit node after children
    if (visitor->order == AST_VISIT_POST_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_expr_post, expr, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    
    return AST_VISIT_CONTINUE;
}

// ============================================================================
// Statement Visitor Implementation
// ============================================================================

/**
 * @brief Get the type-specific visitor callback for a statement
 */
static ASTStmtVisitorFn get_stmt_visitor(const ASTVisitor* visitor, ASTStmtType type) {
    switch (type) {
        case STMT_EXPRESSION: return visitor->visit_expr_stmt;
        case STMT_BLOCK:      return visitor->visit_block;
        case STMT_IF:         return visitor->visit_if;
        case STMT_WHILE:      return visitor->visit_while;
        case STMT_FOR:        return visitor->visit_for;
        case STMT_RETURN:     return visitor->visit_return;
        case STMT_BREAK:      return visitor->visit_break;
        case STMT_CONTINUE:   return visitor->visit_continue;
        case STMT_EMPTY:      return visitor->visit_empty;
        default:              return nullptr;
    }
}

static ASTVisitorResult visit_stmt_control_children(const ASTVisitor* visitor, ASTStmt* stmt,
                                                     void* ctx) {
    ASTVisitorResult result;
    switch (stmt->type) {
        case STMT_IF:
            result = ast_visitor_visit_expr_impl(visitor, stmt->as.if_stmt.condition, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_stmt_impl(visitor, stmt->as.if_stmt.then_branch, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            if (stmt->as.if_stmt.else_branch) {
                result = ast_visitor_visit_stmt_impl(visitor, stmt->as.if_stmt.else_branch, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case STMT_WHILE:
            result = ast_visitor_visit_expr_impl(visitor, stmt->as.while_stmt.condition, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_stmt_impl(visitor, stmt->as.while_stmt.body, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case STMT_FOR:
            if (stmt->as.for_stmt.init) {
                result = ast_visitor_visit_stmt_impl(visitor, stmt->as.for_stmt.init, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            if (stmt->as.for_stmt.condition) {
                result = ast_visitor_visit_expr_impl(visitor, stmt->as.for_stmt.condition, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            if (stmt->as.for_stmt.increment) {
                result = ast_visitor_visit_expr_impl(visitor, stmt->as.for_stmt.increment, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            result = ast_visitor_visit_stmt_impl(visitor, stmt->as.for_stmt.body, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case STMT_FOR_IN:
            result = ast_visitor_visit_pattern_impl(visitor, stmt->as.for_in.pattern, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, stmt->as.for_in.iterable, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_expr_impl(visitor, stmt->as.for_in.range_end, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_stmt_impl(visitor, stmt->as.for_in.body, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        case STMT_TRY:
            result = ast_visitor_visit_stmt_impl(visitor, stmt->as.try_catch.try_body, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                result = ast_visitor_visit_stmt_impl(visitor, stmt->as.try_catch.catch_clauses[i].body, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            result = ast_visitor_visit_stmt_impl(visitor, stmt->as.try_catch.finally_body, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
        default:
            return AST_VISIT_CONTINUE;
    }
    return AST_VISIT_CONTINUE;
}

/**
 * @brief Visit children of a statement node
 */
static ASTVisitorResult visit_stmt_children(
    const ASTVisitor* visitor,
    ASTStmt* stmt,
    void* ctx
) {
    if (!stmt) return AST_VISIT_CONTINUE;

    ASTVisitorResult result;
    if (stmt->type == STMT_IF || stmt->type == STMT_WHILE || stmt->type == STMT_FOR ||
        stmt->type == STMT_FOR_IN || stmt->type == STMT_TRY) {
        return visit_stmt_control_children(visitor, stmt, ctx);
    }
    switch (stmt->type) {
        case STMT_EXPRESSION:
            result = ast_visitor_visit_expr_impl(visitor, stmt->as.expression.expr, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;

        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                result = ast_visitor_visit_stmt_impl(visitor, stmt->as.block.statements[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
            
        case STMT_RETURN:
            if (stmt->as.return_stmt.value) {
                result = ast_visitor_visit_expr_impl(visitor, stmt->as.return_stmt.value, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;

        case STMT_THROW:
            result = ast_visitor_visit_expr_impl(visitor, stmt->as.throw_stmt.value, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;
            
        case STMT_DEFER:
            // Defer statement has a body statement
            if (stmt->as.defer_stmt.stmt) {
                result = ast_visitor_visit_stmt_impl(visitor, stmt->as.defer_stmt.stmt, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
            
        case STMT_BREAK:
        case STMT_CONTINUE:
        case STMT_EMPTY:
            // Leaf nodes - no children
            break;
            
        case STMT_COMPTIME:
            // Comptime statement has a body block
            if (stmt->as.comptime.body) {
                result = ast_visitor_visit_stmt_impl(visitor, stmt->as.comptime.body, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
            
        case STMT_DECL:
            // Declaration statement wraps a declaration - traverse into it
            if (stmt->as.decl_stmt.decl) {
                result = ast_visitor_visit_decl_impl(visitor, stmt->as.decl_stmt.decl, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;

        default:
            break;

    }
    return AST_VISIT_CONTINUE;
            }

ASTVisitorResult ast_visitor_visit_stmt_impl(
    const ASTVisitor* visitor,
    ASTStmt* stmt,
    void* ctx
) {
    if (!visitor || !stmt) return AST_VISIT_CONTINUE;
    
    ASTVisitorResult result;
    ASTStmtVisitorFn type_visitor = get_stmt_visitor(visitor, stmt->type);
    
    // Pre-order: visit node before children
    if (visitor->order == AST_VISIT_PRE_ORDER || visitor->order == AST_VISIT_BOTH) {
        // Call generic statement visitor first
        result = CALL_VISITOR(visitor->visit_stmt, stmt, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
        
        // Call type-specific visitor
        result = CALL_VISITOR(type_visitor, stmt, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
    }
    
    // Visit children
    result = visit_stmt_children(visitor, stmt, ctx);
    if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    
post_visit:
    // Post-order: visit node after children
    if (visitor->order == AST_VISIT_POST_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_stmt_post, stmt, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    
    return AST_VISIT_CONTINUE;
}

// ============================================================================
// Declaration Visitor Implementation
// ============================================================================

/**
 * @brief Get the type-specific visitor callback for a declaration
 */
static ASTDeclVisitorFn get_decl_visitor(const ASTVisitor* visitor, ASTDeclType type) {
    switch (type) {
        case DECL_VARIABLE: return visitor->visit_var_decl;
        case DECL_FUNCTION: return visitor->visit_func_decl;
        case DECL_STRUCT:   return visitor->visit_struct_decl;
        default:            return nullptr;
    }
}

static ASTVisitorResult visit_type_params(const ASTVisitor* visitor, ASTTypeParam* params,
                                          size_t count, void* ctx) {
    for (size_t i = 0; i < count; i++) {
        ASTVisitorResult result = ast_visitor_visit_type_impl(visitor, params[i].constraint, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        result = ast_visitor_visit_type_impl(visitor, params[i].default_type, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult visit_params(const ASTVisitor* visitor, ASTParam* params,
                                     size_t count, void* ctx) {
    for (size_t i = 0; i < count; i++) {
        ASTVisitorResult result = ast_visitor_visit_type_impl(visitor, params[i].type_expr, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        result = ast_visitor_visit_expr_impl(visitor, params[i].default_expr, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult visit_struct_fields(const ASTVisitor* visitor,
                                            ASTStructFieldDecl* fields, size_t count, void* ctx) {
    for (size_t i = 0; i < count; i++) {
        ASTVisitorResult result = ast_visitor_visit_type_impl(visitor, fields[i].type_expr, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        result = ast_visitor_visit_expr_impl(visitor, fields[i].default_value, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult visit_struct_decl_children(const ASTVisitor* visitor, ASTDecl* decl,
                                                    void* ctx) {
    ASTVisitorResult result = visit_type_params(visitor, decl->as.struct_decl.type_params,
                                                decl->as.struct_decl.type_param_count, ctx);
    if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    result = visit_struct_fields(visitor, decl->as.struct_decl.fields,
                                 decl->as.struct_decl.field_count, ctx);
    if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    for (size_t i = 0; i < decl->as.struct_decl.method_count; i++) {
        result = ast_visitor_visit_decl_impl(visitor, decl->as.struct_decl.methods[i], ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    for (size_t i = 0; i < decl->as.struct_decl.accessor_count; i++) {
        ASTPropertyAccessor const& accessor = decl->as.struct_decl.accessors[i];
        result = visit_params(visitor, accessor.param, accessor.param ? 1 : 0, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        result = ast_visitor_visit_type_impl(visitor, accessor.return_type, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        result = ast_visitor_visit_stmt_impl(visitor, accessor.body, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult visit_decl_type_container_children(const ASTVisitor* visitor,
                                                            ASTDecl* decl, void* ctx) {
    ASTVisitorResult result;
    switch (decl->type) {
        case DECL_STRUCT:
            return visit_struct_decl_children(visitor, decl, ctx);
        case DECL_ENUM:
            result = visit_type_params(visitor, decl->as.enum_decl.type_params,
                                       decl->as.enum_decl.type_param_count, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            for (size_t i = 0; i < decl->as.enum_decl.variant_count; i++) {
                ASTEnumVariant const& variant = decl->as.enum_decl.variants[i];
                for (size_t j = 0; j < variant.tuple_type_count; j++) {
                    result = ast_visitor_visit_type_impl(visitor, variant.tuple_types[j], ctx);
                    if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
                }
                result = visit_struct_fields(visitor, variant.fields, variant.field_count, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case DECL_INTERFACE:
            result = visit_type_params(visitor, decl->as.interface_decl.type_params,
                                       decl->as.interface_decl.type_param_count, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            for (size_t i = 0; i < decl->as.interface_decl.base_count; i++) {
                result = ast_visitor_visit_type_impl(visitor,
                                                decl->as.interface_decl.base_interfaces[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            for (size_t i = 0; i < decl->as.interface_decl.method_count; i++) {
                ASTInterfaceMethod const& method = decl->as.interface_decl.methods[i];
                result = visit_params(visitor, method.params, method.param_count, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
                result = ast_visitor_visit_type_impl(visitor, method.return_type, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            for (size_t i = 0; i < decl->as.interface_decl.field_count; i++) {
                result = ast_visitor_visit_type_impl(visitor, decl->as.interface_decl.fields[i].type, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case DECL_IMPL:
            result = visit_type_params(visitor, decl->as.impl.type_params,
                                       decl->as.impl.type_param_count, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_type_impl(visitor, decl->as.impl.target_type, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_type_impl(visitor, decl->as.impl.interface_type, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            for (size_t i = 0; i < decl->as.impl.method_count; i++) {
                result = ast_visitor_visit_decl_impl(visitor, decl->as.impl.methods[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        default:
            return AST_VISIT_CONTINUE;
    }
    return AST_VISIT_CONTINUE;
}

/**
 * @brief Visit children of a declaration node
 */
static ASTVisitorResult visit_decl_children(
    const ASTVisitor* visitor,
    ASTDecl* decl,
    void* ctx
) {
    if (!decl) return AST_VISIT_CONTINUE;

    ASTVisitorResult result;

    switch (decl->type) {
        case DECL_VARIABLE:
            result = ast_visitor_visit_type_impl(visitor, decl->as.var.type_expr, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            if (decl->as.var.initializer) {
                result = ast_visitor_visit_expr_impl(visitor, decl->as.var.initializer, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
        case DECL_FUNCTION:
            result = visit_type_params(visitor, decl->as.func.type_params,
                                       decl->as.func.type_param_count, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = visit_params(visitor, decl->as.func.params, decl->as.func.param_count, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_type_impl(visitor, decl->as.func.return_type_expr, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            if (decl->as.func.body) {
                result = ast_visitor_visit_stmt_impl(visitor, decl->as.func.body, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;

        case DECL_STRUCT:
        case DECL_ENUM:
        case DECL_INTERFACE:
        case DECL_IMPL:
            return visit_decl_type_container_children(visitor, decl, ctx);
            
        case DECL_DESTRUCTURE:
            result = ast_visitor_visit_pattern_impl(visitor, decl->as.destruct.pattern, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            if (decl->as.destruct.initializer) {
                result = ast_visitor_visit_expr_impl(visitor, decl->as.destruct.initializer, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;
            
        case DECL_MACRO:
            result = visit_params(visitor, decl->as.macro.params,
                                  decl->as.macro.param_count, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            if (decl->as.macro.body) {
                result = ast_visitor_visit_stmt_impl(visitor, decl->as.macro.body, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;

        case DECL_EXPORT:
            if (decl->as.export_decl && decl->as.export_decl->kind == EXPORT_DECLARATION) {
                result = ast_visitor_visit_decl_impl(
                    visitor, decl->as.export_decl->as.decl.declaration, ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;

        case DECL_MODULE:
            for (size_t i = 0; i < decl->as.module.decl_count; i++) {
                result = ast_visitor_visit_decl_impl(visitor, decl->as.module.declarations[i], ctx);
                if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            }
            break;

        case DECL_TYPE_ALIAS:
            result = visit_type_params(visitor, decl->as.type_alias.type_params,
                                       decl->as.type_alias.type_param_count, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            result = ast_visitor_visit_type_impl(visitor, decl->as.type_alias.aliased_type, ctx);
            if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
            break;

        case DECL_IMPORT:
            break;
            }

    return AST_VISIT_CONTINUE;
}

ASTVisitorResult ast_visitor_visit_decl_impl(
    const ASTVisitor* visitor,
    ASTDecl* decl,
    void* ctx
) {
    if (!visitor || !decl) return AST_VISIT_CONTINUE;
    
    ASTVisitorResult result;
    ASTDeclVisitorFn type_visitor = get_decl_visitor(visitor, decl->type);
    
    // Pre-order: visit node before children
    if (visitor->order == AST_VISIT_PRE_ORDER || visitor->order == AST_VISIT_BOTH) {
        // Call generic declaration visitor first
        result = CALL_VISITOR(visitor->visit_decl, decl, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
        
        // Call type-specific visitor
        result = CALL_VISITOR(type_visitor, decl, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
    }
    
    // Visit children
    result = visit_decl_children(visitor, decl, ctx);
    if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    
post_visit:
    // Post-order: visit node after children
    if (visitor->order == AST_VISIT_POST_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_decl_post, decl, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    
    return AST_VISIT_CONTINUE;
}

// ============================================================================
// Program Visitor Implementation
// ============================================================================

ASTVisitorResult ast_visitor_visit_program_impl(
    const ASTVisitor* visitor,
    ASTProgram* program,
    void* ctx
) {
    if (!visitor || !program) return AST_VISIT_CONTINUE;
    
    ASTVisitorResult result;
    
    // Pre-order: visit program before children
    if (visitor->order == AST_VISIT_PRE_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_program, program, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
        if (result == AST_VISIT_SKIP_CHILDREN) goto post_visit;
    }
    
    // Visit all declarations
    for (size_t i = 0; i < program->decl_count; i++) {
        result = ast_visitor_visit_decl_impl(visitor, program->declarations[i], ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    
    // Visit all statements
    for (size_t i = 0; i < program->stmt_count; i++) {
        result = ast_visitor_visit_stmt_impl(visitor, program->statements[i], ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    
post_visit:
    // Post-order: visit program after children
    if (visitor->order == AST_VISIT_POST_ORDER || visitor->order == AST_VISIT_BOTH) {
        result = CALL_VISITOR(visitor->visit_program_post, program, ctx);
        if (result == AST_VISIT_STOP || result == AST_VISIT_ERROR) return result;
    }
    
    return AST_VISIT_CONTINUE;
}

// ============================================================================
// Collector Helper Implementation
// ============================================================================

void ast_visitor_collector_init_impl(
    ASTVisitorCollector* collector,
    void** buffer,
    size_t capacity
) {
    if (!collector) return;
    collector->nodes = buffer;
    collector->count = 0;
    collector->capacity = capacity;
}

bool ast_visitor_collector_add_impl(ASTVisitorCollector* collector, void* node) {
    if (!collector || !node) return false;
    if (collector->count >= collector->capacity) return false;
    collector->nodes[collector->count++] = node;
    return true;
}

// ============================================================================
// Convenience Visitor Creators
// ============================================================================

// Counter visitor callback
static ASTVisitorResult counter_visit_expr(ASTExpr* expr, void* ctx) {
    (void)expr;
    size_t* count = (size_t*)ctx;
    (*count)++;
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult counter_visit_stmt(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    size_t* count = (size_t*)ctx;
    (*count)++;
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult counter_visit_decl(ASTDecl* decl, void* ctx) {
    (void)decl;
    size_t* count = (size_t*)ctx;
    (*count)++;
    return AST_VISIT_CONTINUE;
}

void ast_visitor_make_counter_impl(ASTVisitor* visitor, size_t* count_ptr) {
    if (!visitor) return;
    ast_visitor_init_impl(visitor);
    visitor->visit_expr = counter_visit_expr;
    visitor->visit_stmt = counter_visit_stmt;
    visitor->visit_decl = counter_visit_decl;
    visitor->user_data = count_ptr;
}

// Identifier collector context
struct IdentifierCollectorCtx {
    const char** names;
    size_t max_names;
    size_t* count_ptr;
};

static ASTVisitorResult identifier_collector_visit(ASTExpr* expr, void* ctx) {
    IdentifierCollectorCtx const* collector = (IdentifierCollectorCtx*)ctx;
    if (*collector->count_ptr < collector->max_names) {
        collector->names[(*collector->count_ptr)++] = expr->as.identifier.name;
    }
    return AST_VISIT_CONTINUE;
}

void ast_visitor_make_identifier_collector_impl(
    ASTVisitor* visitor,
    const char** names,
    size_t max_names,
    size_t* count_ptr
) {
    if (!visitor) return;
    ast_visitor_init_impl(visitor);
    
    // Store context in user_data (caller must keep it alive)
    static IdentifierCollectorCtx ctx;
    ctx.names = names;
    ctx.max_names = max_names;
    ctx.count_ptr = count_ptr;
    *count_ptr = 0;
    
    visitor->visit_identifier = identifier_collector_visit;
    visitor->user_data = &ctx;
}

// ============================================================================
// AST Counting Utilities
// ============================================================================

// Context for counting
struct ASTCountContext {
    size_t expr_count;
    size_t stmt_count;
    size_t decl_count;
    size_t max_depth;
    size_t current_depth;
};

static ASTVisitorResult count_expr_visitor(ASTExpr* expr, void* ctx) {
    (void)expr;
    ASTCountContext* cc = (ASTCountContext*)ctx;
    cc->expr_count++;
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult count_stmt_visitor(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    ASTCountContext* cc = (ASTCountContext*)ctx;
    cc->stmt_count++;
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult count_decl_visitor(ASTDecl* decl, void* ctx) {
    (void)decl;
    ASTCountContext* cc = (ASTCountContext*)ctx;
    cc->decl_count++;
    return AST_VISIT_CONTINUE;
}

size_t ast_count_nodes(const ASTProgram* program) {
    if (!program) return 0;
    
    ASTCountContext ctx = {};
    ASTVisitor visitor;
    ast_visitor_init_impl(&visitor);
    visitor.visit_expr = count_expr_visitor;
    visitor.visit_stmt = count_stmt_visitor;
    visitor.visit_decl = count_decl_visitor;
    
    ast_visitor_visit_program_impl(&visitor, (ASTProgram*)program, &ctx);
    
    return ctx.expr_count + ctx.stmt_count + ctx.decl_count;
}

size_t ast_count_exprs(const ASTProgram* program) {
    if (!program) return 0;
    
    ASTCountContext ctx = {};
    ASTVisitor visitor;
    ast_visitor_init_impl(&visitor);
    visitor.visit_expr = count_expr_visitor;
    
    ast_visitor_visit_program_impl(&visitor, (ASTProgram*)program, &ctx);
    
    return ctx.expr_count;
}

size_t ast_count_stmts(const ASTProgram* program) {
    if (!program) return 0;
    
    ASTCountContext ctx = {};
    ASTVisitor visitor;
    ast_visitor_init_impl(&visitor);
    visitor.visit_stmt = count_stmt_visitor;
    
    ast_visitor_visit_program_impl(&visitor, (ASTProgram*)program, &ctx);
    
    return ctx.stmt_count;
}

size_t ast_count_decls(const ASTProgram* program) {
    if (!program) return 0;
    
    ASTCountContext ctx = {};
    ASTVisitor visitor;
    ast_visitor_init_impl(&visitor);
    visitor.visit_decl = count_decl_visitor;
    
    ast_visitor_visit_program_impl(&visitor, (ASTProgram*)program, &ctx);
    
    return ctx.decl_count;
}

// ============================================================================
// Depth Calculation
// ============================================================================

// Depth tracking context
struct DepthContext {
    size_t current_depth;
    size_t max_depth;
};

static ASTVisitorResult depth_pre_visit(ASTExpr* expr, void* ctx) {
    (void)expr;
    DepthContext* dc = (DepthContext*)ctx;
    dc->current_depth++;
    dc->max_depth = std::max(dc->current_depth, dc->max_depth);
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult depth_post_visit(ASTExpr* expr, void* ctx) {
    (void)expr;
    DepthContext* dc = (DepthContext*)ctx;
    dc->current_depth--;
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult depth_stmt_pre_visit(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    DepthContext* dc = (DepthContext*)ctx;
    dc->current_depth++;
    dc->max_depth = std::max(dc->current_depth, dc->max_depth);
    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult depth_stmt_post_visit(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    DepthContext* dc = (DepthContext*)ctx;
    dc->current_depth--;
    return AST_VISIT_CONTINUE;
}

size_t ast_max_depth(const ASTProgram* program) {
    if (!program) return 0;
    
    DepthContext ctx = {0, 0};
    ASTVisitor visitor;
    ast_visitor_init_impl(&visitor);
    visitor.order = AST_VISIT_BOTH;
    visitor.visit_expr = depth_pre_visit;
    visitor.visit_expr_post = depth_post_visit;
    visitor.visit_stmt = depth_stmt_pre_visit;
    visitor.visit_stmt_post = depth_stmt_post_visit;
    
    ast_visitor_visit_program_impl(&visitor, (ASTProgram*)program, &ctx);
    
    return ctx.max_depth;
}

// ============================================================================
// Search Utilities
// ============================================================================

// Identifier search context
struct IdentifierSearchCtx {
    const char* name;
    bool found;
};

static ASTVisitorResult search_identifier_visitor(ASTExpr* expr, void* ctx) {
    IdentifierSearchCtx* sc = (IdentifierSearchCtx*)ctx;
    if (strcmp(expr->as.identifier.name, sc->name) == 0) {
        sc->found = true;
        return AST_VISIT_STOP;
    }
    return AST_VISIT_CONTINUE;
}

bool ast_expr_contains_identifier(const ASTExpr* expr, const char* name) {
    if (!expr || !name) return false;
    
    IdentifierSearchCtx ctx = {name, false};
    ASTVisitor visitor;
    ast_visitor_init_impl(&visitor);
    visitor.visit_identifier = search_identifier_visitor;
    
    ast_visitor_visit_expr_impl(&visitor, (ASTExpr*)expr, &ctx);
    
    return ctx.found;
}

// Call collector context
struct CallCollectorCtx {
    ASTExpr** calls;
    size_t max_calls;
    size_t count;
};

static ASTVisitorResult collect_calls_visitor(ASTExpr* expr, void* ctx) {
    CallCollectorCtx* cc = (CallCollectorCtx*)ctx;
    if (cc->count < cc->max_calls) {
        cc->calls[cc->count++] = expr;
    }
    return AST_VISIT_CONTINUE;
}

size_t ast_find_calls(
    const ASTProgram* program,
    ASTExpr** calls,
    size_t max_calls
) {
    if (!program || !calls || max_calls == 0) return 0;
    
    CallCollectorCtx ctx = {calls, max_calls, 0};
    ASTVisitor visitor;
    ast_visitor_init_impl(&visitor);
    visitor.visit_call = collect_calls_visitor;
    
    ast_visitor_visit_program_impl(&visitor, (ASTProgram*)program, &ctx);
    
    return ctx.count;
}

// Variable declaration collector context
struct VarDeclCollectorCtx {
    ASTDecl** decls;
    size_t max_decls;
    size_t count;
};

static ASTVisitorResult collect_var_decls_visitor(ASTDecl* decl, void* ctx) {
    VarDeclCollectorCtx* vc = (VarDeclCollectorCtx*)ctx;
    if (vc->count < vc->max_decls) {
        vc->decls[vc->count++] = decl;
    }
    return AST_VISIT_CONTINUE;
}

size_t ast_find_var_decls(
    const ASTProgram* program,
    ASTDecl** decls,
    size_t max_decls
) {
    if (!program || !decls || max_decls == 0) return 0;
    
    VarDeclCollectorCtx ctx = {decls, max_decls, 0};
    ASTVisitor visitor;
    ast_visitor_init_impl(&visitor);
    visitor.visit_var_decl = collect_var_decls_visitor;
    
    ast_visitor_visit_program_impl(&visitor, (ASTProgram*)program, &ctx);
    
    return ctx.count;
}

// ============================================================================
// Specialized Traversal Functions
// ============================================================================

ASTVisitorResult ast_visitor_visit_all_exprs_impl(
    const ASTVisitor* visitor,
    ASTProgram* program,
    void* ctx
) {
    // Create a wrapper visitor that only visits expressions
    ASTVisitor expr_only;
    ast_visitor_init_impl(&expr_only);
    expr_only.visit_expr = visitor->visit_expr;
    expr_only.visit_expr_post = visitor->visit_expr_post;
    expr_only.order = visitor->order;
    
    // Copy all expression type visitors
    expr_only.visit_integer = visitor->visit_integer;
    expr_only.visit_float = visitor->visit_float;
    expr_only.visit_string = visitor->visit_string;
    expr_only.visit_bool = visitor->visit_bool;
    expr_only.visit_null = visitor->visit_null;
    expr_only.visit_identifier = visitor->visit_identifier;
    expr_only.visit_binary = visitor->visit_binary;
    expr_only.visit_unary = visitor->visit_unary;
    expr_only.visit_ternary = visitor->visit_ternary;
    expr_only.visit_grouping = visitor->visit_grouping;
    expr_only.visit_call = visitor->visit_call;
    expr_only.visit_index = visitor->visit_index;
    expr_only.visit_member = visitor->visit_member;
    expr_only.visit_array = visitor->visit_array;
    expr_only.visit_assignment = visitor->visit_assignment;
    
    return ast_visitor_visit_program_impl(&expr_only, program, ctx);
}

// ============================================================================
// Predicate-Based Visitor Context
// ============================================================================

/**
 * @brief Internal context for predicate-based visiting
 */
struct MatchingVisitorContext {
    const ASTVisitor* original_visitor;  // The user's visitor
    ASTNodePredicate predicate;          // The filter predicate
    void* predicate_ctx;                 // Context for predicate
    void* visitor_ctx;                   // Context for visitor callbacks
};

/**
 * @brief Generic expression visitor that checks predicate before visiting
 */
static ASTVisitorResult matching_expr_visitor(ASTExpr* expr, void* ctx) {
    MatchingVisitorContext const* match_ctx = (MatchingVisitorContext*)ctx;

    // Check if this node matches the predicate
    if (match_ctx->predicate && !match_ctx->predicate(expr, match_ctx->predicate_ctx)) {
        return AST_VISIT_CONTINUE;  // Skip this node but continue traversal
    }
    
    // Node matches - call the original visitor's expression callback
    if (match_ctx->original_visitor->visit_expr) {
        return match_ctx->original_visitor->visit_expr(expr, match_ctx->visitor_ctx);
    }
    
    return AST_VISIT_CONTINUE;
}

/**
 * @brief Generic statement visitor that checks predicate before visiting
 */
static ASTVisitorResult matching_stmt_visitor(ASTStmt* stmt, void* ctx) {
    MatchingVisitorContext const* match_ctx = (MatchingVisitorContext*)ctx;

    // Check if this node matches the predicate
    if (match_ctx->predicate && !match_ctx->predicate(stmt, match_ctx->predicate_ctx)) {
        return AST_VISIT_CONTINUE;  // Skip this node but continue traversal
    }
    
    // Node matches - call the original visitor's statement callback
    if (match_ctx->original_visitor->visit_stmt) {
        return match_ctx->original_visitor->visit_stmt(stmt, match_ctx->visitor_ctx);
    }
    
    return AST_VISIT_CONTINUE;
}

/**
 * @brief Generic declaration visitor that checks predicate before visiting
 */
static ASTVisitorResult matching_decl_visitor(ASTDecl* decl, void* ctx) {
    MatchingVisitorContext const* match_ctx = (MatchingVisitorContext*)ctx;

    // Check if this node matches the predicate
    if (match_ctx->predicate && !match_ctx->predicate(decl, match_ctx->predicate_ctx)) {
        return AST_VISIT_CONTINUE;  // Skip this node but continue traversal
    }
    
    // Node matches - call the original visitor's declaration callback
    if (match_ctx->original_visitor->visit_decl) {
        return match_ctx->original_visitor->visit_decl(decl, match_ctx->visitor_ctx);
    }
    
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult ast_visitor_visit_matching_impl(
    const ASTVisitor* visitor,
    ASTProgram* program,
    ASTNodePredicate predicate,
    void* predicate_ctx,
    void* visitor_ctx
) {
    if (!visitor || !program) return AST_VISIT_CONTINUE;
    
    // Set up the matching context
    MatchingVisitorContext match_ctx = {
        .original_visitor = visitor,
        .predicate = predicate,
        .predicate_ctx = predicate_ctx,
        .visitor_ctx = visitor_ctx
    };
    
    // Create a wrapper visitor that filters through the predicate
    ASTVisitor matching_visitor;
    ast_visitor_init_impl(&matching_visitor);
    matching_visitor.order = visitor->order;
    matching_visitor.visit_implicit_nodes = visitor->visit_implicit_nodes;
    
    // Set up generic visitors that check the predicate
    matching_visitor.visit_expr = matching_expr_visitor;
    matching_visitor.visit_stmt = matching_stmt_visitor;
    matching_visitor.visit_decl = matching_decl_visitor;
    
    // Visit the program with the wrapper visitor
    return ast_visitor_visit_program_impl(&matching_visitor, program, &match_ctx);
}

}  // namespace vj::parser
