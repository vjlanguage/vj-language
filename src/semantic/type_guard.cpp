/**
 * @file type_guard.cpp
 * @brief Type Guard System Implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/token.hpp"
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/arena.hpp"
#include "vj/type_guard.hpp"
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;
using enum TypeFlags;
#include "vj/ast.hpp"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

namespace vj::semantic {

// ============================================================================
// Context Management
// ============================================================================

bool type_guard_context_init(TypeGuardContext* ctx, Arena* arena, TypeContext* types) {
    if (!ctx || !arena || !types) {
        return false;
    }

    ctx->arena = arena;
    ctx->types = types;
    ctx->narrowings = nullptr;
    ctx->current_depth = 0;
    ctx->guards_extracted = 0;
    ctx->narrowings_applied = 0;

    return true;
}

void type_guard_context_destroy(TypeGuardContext* ctx) {
    if (!ctx) {
        return;
    }

    // Narrowings are arena-allocated, no need to free individually
    ctx->narrowings = nullptr;
    ctx->current_depth = 0;
}

void type_guard_enter_scope(TypeGuardContext* ctx) {
    if (!ctx) {
        return;
    }
    ctx->current_depth++;
}

void type_guard_exit_scope(TypeGuardContext* ctx) {
    if (!ctx || ctx->current_depth == 0) {
        return;
    }

    // Remove narrowings for current scope
    TypeNarrowing** curr = &ctx->narrowings;
    while (*curr) {
        if ((*curr)->scope_depth == ctx->current_depth) {
            *curr = (*curr)->next;
        } else {
            curr = &(*curr)->next;
        }
    }

    ctx->current_depth--;
}

// ============================================================================
// Guard Kind Names
// ============================================================================

const char* type_guard_kind_name(TypeGuardKind kind) {
    switch (kind) {
        case GUARD_NONE:
            return "none";
        case GUARD_TYPEOF:
            return "typeof";
        case GUARD_IS:
            return "is";
        case GUARD_NULL_CHECK:
            return "null_check";
        case GUARD_TRUTHINESS:
            return "truthiness";
        case GUARD_INSTANCEOF:
            return "instanceof";
        case GUARD_PROPERTY:
            return "property";
        case GUARD_COMPARISON:
            return "comparison";
        case GUARD_USER_DEFINED:
            return "user_defined";
        default:
            return "unknown";
    }
}

// ============================================================================
// Helper Functions
// ============================================================================

/**
 * @brief Check if an expression is a simple identifier
 */
static bool is_identifier(ASTExpr* expr, const char** out_name, size_t* out_len) {
    if (!expr || expr->type != EXPR_IDENTIFIER) {
        return false;
    }
    *out_name = expr->as.identifier.name;
    *out_len = expr->as.identifier.length;
    return true;
}

static bool type_guard_path_candidate(const ASTExpr* expr);

static const char* type_guard_index_operator_text(ASTTokenKind op) {
    switch (op) {
        case ASTTokenKind::PLUS: return "+";
        case ASTTokenKind::MINUS: return "-";
        case ASTTokenKind::STAR: return "*";
        case ASTTokenKind::SLASH: return "/";
        case ASTTokenKind::MODULO: return "%";
        case ASTTokenKind::POWER: return "**";
        case ASTTokenKind::EQUAL: return "==";
        case ASTTokenKind::NOT_EQUAL: return "!=";
        case ASTTokenKind::LESS: return "<";
        case ASTTokenKind::GREATER: return ">";
        case ASTTokenKind::LESS_EQUAL: return "<=";
        case ASTTokenKind::GREATER_EQUAL: return ">=";
        case ASTTokenKind::AND: return "&&";
        case ASTTokenKind::OR: return "||";
        case ASTTokenKind::BIT_AND: return "&";
        case ASTTokenKind::BIT_OR: return "|";
        case ASTTokenKind::BIT_XOR: return "^";
        case ASTTokenKind::LEFT_SHIFT: return "<<";
        case ASTTokenKind::RIGHT_SHIFT: return ">>";
        default: return nullptr;
    }
}

static bool type_guard_index_unary_operator(ASTTokenKind op) {
    return op == ASTTokenKind::PLUS || op == ASTTokenKind::MINUS ||
           op == ASTTokenKind::NOT || op == ASTTokenKind::BIT_NOT;
}

static bool type_guard_index_candidate(const ASTExpr* expr) {
    if (!expr) return false;
    switch (expr->type) {
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_IDENTIFIER:
            return true;
        case EXPR_MEMBER:
        case EXPR_INDEX:
            return type_guard_path_candidate(expr);
        case EXPR_GROUPING:
            return type_guard_index_candidate(expr->as.grouping.expr);
        case EXPR_UNARY:
            return type_guard_index_unary_operator(expr->as.unary.op) &&
                   type_guard_index_candidate(expr->as.unary.operand);
        case EXPR_BINARY:
            return (type_guard_index_operator_text(expr->as.binary.op) != nullptr) &&
                   type_guard_index_candidate(expr->as.binary.left) &&
                   type_guard_index_candidate(expr->as.binary.right);
        default:
            return false;
    }
}

static bool type_guard_path_candidate(const ASTExpr* expr) {
    if (!expr) return false;
    if (expr->type == EXPR_IDENTIFIER) return true;
    if (expr->type == EXPR_MEMBER) {
        return type_guard_path_candidate(expr->as.member.object);
    }
    if (expr->type == EXPR_GROUPING) {
        return type_guard_path_candidate(expr->as.grouping.expr);
    }
    return expr->type == EXPR_INDEX && (expr->as.index.index != nullptr) &&
           type_guard_index_candidate(expr->as.index.index) &&
           type_guard_path_candidate(expr->as.index.array);
}

static bool type_guard_copy_path_text(Arena* arena, const char* text, size_t length,
                                      const char** out_path, size_t* out_path_len) {
    if (!arena || !text || !out_path || !out_path_len) return false;
    char* copy = static_cast<char*>(arena_alloc(arena, length + 1));
    if (!copy) return false;
    memcpy(copy, text, length);
    copy[length] = '\0';
    *out_path = copy;
    *out_path_len = length;
    return true;
}

static bool type_guard_build_path_impl(Arena* arena, const ASTExpr* expr,
                                       const char** out_path, size_t* out_path_len);

static bool type_guard_build_index_text(Arena* arena, const ASTExpr* expr,
                                        const char** out_text, size_t* out_text_len) {
    if (!arena || !expr || !out_text || !out_text_len) return false;

    char literal[64];
    int written = 0;
    switch (expr->type) {
        case EXPR_INTEGER:
            written = snprintf(literal, sizeof(literal), "%lld",
                               (long long)expr->as.integer_lit.value);
            if (written <= 0 || (size_t)written >= sizeof(literal)) return false;
            return type_guard_copy_path_text(arena, literal, (size_t)written,
                                             out_text, out_text_len);
        case EXPR_FLOAT:
            written = snprintf(literal, sizeof(literal), "%.17g", expr->as.float_lit.value);
            if (written <= 0 || (size_t)written >= sizeof(literal)) return false;
            return type_guard_copy_path_text(arena, literal, (size_t)written,
                                             out_text, out_text_len);
        case EXPR_STRING: {
            size_t const length = expr->as.string_lit.length;
            char* text = static_cast<char*>(arena_alloc(arena, length + 3));
            if (!text) return false;
            text[0] = '"';
            memcpy(text + 1, expr->as.string_lit.value, length);
            text[length + 1] = '"';
            text[length + 2] = '\0';
            *out_text = text;
            *out_text_len = length + 2;
            return true;
        }
        case EXPR_BOOL:
            return type_guard_copy_path_text(arena, expr->as.bool_lit.value ? "true" : "false",
                                             expr->as.bool_lit.value ? 4 : 5,
                                             out_text, out_text_len);
        case EXPR_IDENTIFIER:
        case EXPR_MEMBER:
        case EXPR_INDEX:
            return type_guard_build_path_impl(arena, expr, out_text, out_text_len);
        case EXPR_GROUPING: {
            const char* inner = nullptr;
            size_t inner_len = 0;
            if (!type_guard_build_index_text(arena, expr->as.grouping.expr, &inner, &inner_len)) {
                return false;
            }
            char* text = static_cast<char*>(arena_alloc(arena, inner_len + 3));
            if (!text) return false;
            text[0] = '(';
            memcpy(text + 1, inner, inner_len);
            text[inner_len + 1] = ')';
            text[inner_len + 2] = '\0';
            *out_text = text;
            *out_text_len = inner_len + 2;
            return true;
        }
        case EXPR_UNARY: {
            const char* operand = nullptr;
            size_t operand_len = 0;
            if (!type_guard_build_index_text(arena, expr->as.unary.operand,
                                             &operand, &operand_len)) {
                return false;
            }
            const char* op = type_guard_index_operator_text(expr->as.unary.op);
            if (!op) return false;
            size_t const op_len = strlen(op);
            char* text = static_cast<char*>(arena_alloc(arena, op_len + operand_len + 4));
            if (!text) return false;
            text[0] = '(';
            memcpy(text + 1, op, op_len);
            memcpy(text + 1 + op_len, operand, operand_len);
            text[op_len + operand_len + 1] = ')';
            text[op_len + operand_len + 2] = '\0';
            *out_text = text;
            *out_text_len = op_len + operand_len + 2;
            return true;
        }
        case EXPR_BINARY: {
            const char* left = nullptr;
            const char* right = nullptr;
            size_t left_len = 0;
            size_t right_len = 0;
            if (!type_guard_build_index_text(arena, expr->as.binary.left, &left, &left_len) ||
                !type_guard_build_index_text(arena, expr->as.binary.right, &right, &right_len)) {
                return false;
            }
            const char* op = type_guard_index_operator_text(expr->as.binary.op);
            if (!op) return false;
            size_t const op_len = strlen(op);
            char* text = static_cast<char*>(arena_alloc(arena, left_len + op_len + right_len + 4));
            if (!text) return false;
            text[0] = '(';
            memcpy(text + 1, left, left_len);
            memcpy(text + 1 + left_len, op, op_len);
            memcpy(text + 1 + left_len + op_len, right, right_len);
            text[left_len + op_len + right_len + 1] = ')';
            text[left_len + op_len + right_len + 2] = '\0';
            *out_text = text;
            *out_text_len = left_len + op_len + right_len + 2;
            return true;
        }
        default:
            return false;
    }
}

static bool type_guard_build_path_impl(Arena* arena, const ASTExpr* expr,
                                       const char** out_path, size_t* out_path_len) {
    if (!arena || !expr || !out_path || !out_path_len) return false;
    if (expr->type == EXPR_IDENTIFIER) {
        *out_path = expr->as.identifier.name;
        *out_path_len = expr->as.identifier.length;
        return true;
    }
    if (expr->type == EXPR_MEMBER) {
        const char* base = nullptr;
        size_t base_len = 0;
        if (!type_guard_build_path_impl(arena, expr->as.member.object, &base, &base_len)) {
            return false;
        }
        size_t const member_len = expr->as.member.member_length;
        char* path = static_cast<char*>(arena_alloc(arena, base_len + member_len + 2));
        if (!path) return false;
        memcpy(path, base, base_len);
        path[base_len] = '.';
        memcpy(path + base_len + 1, expr->as.member.member, member_len);
        path[base_len + member_len + 1] = '\0';
        *out_path = path;
        *out_path_len = base_len + member_len + 1;
        return true;
    }
    if (expr->type == EXPR_GROUPING) {
        const char* inner = nullptr;
        size_t inner_len = 0;
        if (!type_guard_build_path_impl(arena, expr->as.grouping.expr, &inner, &inner_len)) {
            return false;
        }
        char* path = static_cast<char*>(arena_alloc(arena, inner_len + 3));
        if (!path) return false;
        path[0] = '(';
        memcpy(path + 1, inner, inner_len);
        path[inner_len + 1] = ')';
        path[inner_len + 2] = '\0';
        *out_path = path;
        *out_path_len = inner_len + 2;
        return true;
    }
    if (expr->type == EXPR_INDEX && expr->as.index.index) {
        const char* base = nullptr;
        size_t base_len = 0;
        if (!type_guard_build_path_impl(arena, expr->as.index.array, &base, &base_len)) {
            return false;
        }
        const char* index_text = nullptr;
        size_t index_len = 0;
        if (!type_guard_build_index_text(arena, expr->as.index.index,
                                         &index_text, &index_len)) {
            return false;
        }
        char* path = static_cast<char*>(arena_alloc(arena, base_len + index_len + 3));
        if (!path) return false;
        memcpy(path, base, base_len);
        path[base_len] = '[';
        memcpy(path + base_len + 1, index_text, index_len);
        path[base_len + index_len + 1] = ']';
        path[base_len + index_len + 2] = '\0';
        *out_path = path;
        *out_path_len = base_len + index_len + 2;
        return true;
    }
    return false;
}

bool type_guard_build_expression_path(Arena* arena, const ASTExpr* expr,
                                      const char** out_path, size_t* out_path_len) {
    return type_guard_build_path_impl(arena, expr, out_path, out_path_len);
}

/**
 * @brief Check if an expression is a string literal
 */
static bool is_string_literal(ASTExpr* expr, const char** out_value) {
    if (!expr || expr->type != EXPR_STRING) {
        return false;
    }
    *out_value = expr->as.string_lit.value;
    return true;
}

/**
 * @brief Check if an expression is the null literal
 */
static bool is_null_literal(ASTExpr* expr) {
    return (expr != nullptr) && expr->type == EXPR_NULL;
}

/**
 * @brief Check if a token type is an equality operator
 */
static bool is_equality_op(ASTTokenKind op) {
    return op == ASTTokenKind::EQUAL || op == ASTTokenKind::NOT_EQUAL;
}

/**
 * @brief Compare strings with length
 */
static bool str_equals(const char* a, size_t a_len, const char* b) {
    size_t const b_len = strlen(b);
    return a_len == b_len && memcmp(a, b, a_len) == 0;
}

// ============================================================================
// Type Guard Extraction
// ============================================================================

bool type_guard_is_typeof_check(ASTExpr* expr, const char** out_var_name,
                                const char** out_type_name) {
    if (!expr || expr->type != EXPR_BINARY) {
        return false;
    }

    ASTBinaryExpr const* bin = &expr->as.binary;

    // Must be == or !=
    if (!is_equality_op(bin->op)) {
        return false;
    }

    // Check for: typeof x == "type"
    // typeof is represented as a unary expression with a special operator
    // For now, we'll look for a call to "typeof" function
    ASTExpr* typeof_expr = nullptr;
    ASTExpr* type_str = nullptr;

    // Try left side as typeof call
    if (bin->left && bin->left->type == EXPR_CALL) {
        ASTCallExpr const* call = &bin->left->as.call;
        if (call->callee && call->callee->type == EXPR_IDENTIFIER) {
            const char* name = call->callee->as.identifier.name;
            size_t const len = call->callee->as.identifier.length;
            if (str_equals(name, len, "typeof") && call->arg_count == 1) {
                typeof_expr = call->arguments[0];
                type_str = bin->right;
            }
        }
    }

    // Try right side as typeof call
    if (!typeof_expr && bin->right && bin->right->type == EXPR_CALL) {
        ASTCallExpr const* call = &bin->right->as.call;
        if (call->callee && call->callee->type == EXPR_IDENTIFIER) {
            const char* name = call->callee->as.identifier.name;
            size_t const len = call->callee->as.identifier.length;
            if (str_equals(name, len, "typeof") && call->arg_count == 1) {
                typeof_expr = call->arguments[0];
                type_str = bin->left;
            }
        }
    }

    if (!typeof_expr || !type_str) {
        return false;
    }

    // typeof argument must be an identifier
    const char* var_name;
    size_t var_len;
    if (!is_identifier(typeof_expr, &var_name, &var_len)) {
        return false;
    }

    // Type string must be a string literal
    const char* type_name;
    if (!is_string_literal(type_str, &type_name)) {
        return false;
    }

    *out_var_name = var_name;
    *out_type_name = type_name;
    return true;
}

bool type_guard_is_null_check(ASTExpr* expr, const char** out_var_name, bool* out_is_not_null) {
    if (!expr || expr->type != EXPR_BINARY) {
        return false;
    }

    ASTBinaryExpr const* bin = &expr->as.binary;

    // Must be == or !=
    if (!is_equality_op(bin->op)) {
        return false;
    }

    // Check for: x == null or x != null
    const char* var_name = nullptr;
    size_t var_len = 0;
    bool has_null = false;

    // Left is identifier, right is null
    if (is_identifier(bin->left, &var_name, &var_len) && is_null_literal(bin->right)) {
        has_null = true;
    }
    // Right is identifier, left is null
    if (is_null_literal(bin->left) && is_identifier(bin->right, &var_name, &var_len)) {
        has_null = true;
    }

    if (!has_null) {
        return false;
    }

    *out_var_name = var_name;
    *out_is_not_null = (bin->op == ASTTokenKind::NOT_EQUAL);
    return true;
}

bool type_guard_is_is_check(ASTExpr* expr, const char** out_var_name, const char** out_type_name) {
    // The active lexer has no `is` token. This helper only recognizes the
    // legacy internal representation used by future type-guard work, where
    // the reserved `instanceof` token may already have been lowered into an
    // AST by a non-product caller.
    if (!expr || expr->type != EXPR_BINARY) {
        return false;
    }

    ASTBinaryExpr const* bin = &expr->as.binary;

    if (bin->op != ASTTokenKind::KW_INSTANCEOF) {
        return false;
    }

    const char* var_name = nullptr;
    size_t var_len = 0;
    if (!is_identifier(bin->left, &var_name, &var_len)) {
        return false;
    }

    const char* type_name = nullptr;
    size_t type_len = 0;
    if (!is_identifier(bin->right, &type_name, &type_len)) {
        return false;
    }

    *out_var_name = var_name;
    *out_type_name = type_name;
    return true;
}

TypeGuard* type_guard_extract(TypeGuardContext* ctx, ASTExpr* condition, Arena* arena) { // NOLINT(readability-function-size): type-guard extraction is one recursive condition analysis.
    if (!ctx || !condition || !arena) {
        return nullptr;
    }

    TypeGuard* guard = static_cast<TypeGuard*>(arena_alloc(arena, sizeof(TypeGuard)));
    if (!guard) {
        return nullptr;
    }

    memset(guard, 0, sizeof(TypeGuard));
    guard->kind = GUARD_NONE;
    guard->dir = GUARD_POSITIVE;
    guard->location = condition->location;

    // Try to extract different guard patterns
    const char* var_name = nullptr;
    const char* type_name = nullptr;
    bool is_not_null = false;

    // Check for typeof pattern
    if (vj::semantic::type_guard_is_typeof_check(condition, &var_name, &type_name)) {
        guard->kind = GUARD_TYPEOF;
        guard->var_name = var_name;
        guard->var_name_len = strlen(var_name);
        guard->narrowed_type = type_from_typeof_name(ctx->types, type_name);

        // Determine direction from operator
        if (condition->as.binary.op == ASTTokenKind::NOT_EQUAL) {
            guard->dir = GUARD_NEGATIVE;
        }

        ctx->guards_extracted++;
        return guard;
    }

    // Check for null check pattern, including member and integer-index paths.
    ASTExpr const* guarded_path = nullptr;
    if (condition->type == EXPR_BINARY &&
        is_equality_op(condition->as.binary.op)) {
        if (is_null_literal(condition->as.binary.left) &&
            type_guard_path_candidate(condition->as.binary.right)) {
            guarded_path = condition->as.binary.right;
        is_not_null = condition->as.binary.op == ASTTokenKind::NOT_EQUAL;
        } else if (is_null_literal(condition->as.binary.right) &&
                   type_guard_path_candidate(condition->as.binary.left)) {
            guarded_path = condition->as.binary.left;
        is_not_null = condition->as.binary.op == ASTTokenKind::NOT_EQUAL;
        }
    }
    if (guarded_path && vj::semantic::type_guard_build_expression_path(
                            arena, guarded_path, &var_name, &guard->var_name_len)) {
        guard->kind = GUARD_NULL_CHECK;
        guard->var_name = var_name;
        guard->dir = is_not_null ? GUARD_POSITIVE : GUARD_NEGATIVE;
        ctx->guards_extracted++;
        return guard;
    }
    if (vj::semantic::type_guard_is_null_check(condition, &var_name, &is_not_null)) {
        guard->kind = GUARD_NULL_CHECK;
        guard->var_name = var_name;
        if (condition->as.binary.left &&
            condition->as.binary.left->type == EXPR_IDENTIFIER) {
            guard->var_name_len = condition->as.binary.left->as.identifier.length;
        } else if (condition->as.binary.right &&
                   condition->as.binary.right->type == EXPR_IDENTIFIER) {
            guard->var_name_len = condition->as.binary.right->as.identifier.length;
        } else {
            guard->var_name_len = strlen(var_name);
        }
        guard->dir = is_not_null ? GUARD_POSITIVE : GUARD_NEGATIVE;

        ctx->guards_extracted++;
        return guard;
    }

    // Discriminated-union tag comparison: `subject.field == <int>`.
    // Variant selection by integer index is resolved in type_check_if.
    if (condition->type == EXPR_BINARY &&
        condition->as.binary.op == ASTTokenKind::EQUAL) {
        ASTExpr* member_expr = nullptr;
        ASTExpr* literal_expr = nullptr;
        if (condition->as.binary.left && condition->as.binary.left->type == EXPR_MEMBER &&
            condition->as.binary.right && condition->as.binary.right->type == EXPR_INTEGER) {
            member_expr = condition->as.binary.left;
            literal_expr = condition->as.binary.right;
        } else if (condition->as.binary.right && condition->as.binary.right->type == EXPR_MEMBER &&
                   condition->as.binary.left && condition->as.binary.left->type == EXPR_INTEGER) {
            member_expr = condition->as.binary.right;
            literal_expr = condition->as.binary.left;
        }
        if (member_expr && literal_expr && member_expr->as.member.object &&
            member_expr->as.member.object->type == EXPR_IDENTIFIER &&
            member_expr->as.member.member && member_expr->as.member.member_length > 0 &&
            !literal_expr->as.integer_lit.requires_unary_minus &&
            literal_expr->as.integer_lit.value >= 0) {
            ASTIdentifier const* subject = &member_expr->as.member.object->as.identifier;
            if (subject->name && subject->length > 0) {
                guard->kind = GUARD_COMPARISON;
                guard->var_name = subject->name;
                guard->var_name_len = subject->length;
                guard->field_name = member_expr->as.member.member;
                guard->field_name_len = member_expr->as.member.member_length;
                guard->comparison_value = literal_expr->as.integer_lit.value;
                guard->dir = GUARD_POSITIVE;
                ctx->guards_extracted++;
                return guard;
            }
        }
    }

    // Check for is pattern
    if (vj::semantic::type_guard_is_is_check(condition, &var_name, &type_name)) {
        guard->kind = GUARD_IS;
        guard->var_name = var_name;
        guard->var_name_len = strlen(var_name);
        // Would need type lookup to resolve type_name to Type*

        ctx->guards_extracted++;
        return guard;
    }

    // Check for simple/path truthiness in condition.
    ASTExpr const* truthy_expr = condition;
    bool truthy_positive = true;
    size_t var_len = 0;
    if (condition->type == EXPR_UNARY &&
        condition->as.unary.op == ASTTokenKind::NOT) {
        truthy_expr = condition->as.unary.operand;
        truthy_positive = false;
    }
    if (type_guard_path_candidate(truthy_expr) &&
        vj::semantic::type_guard_build_expression_path(arena, truthy_expr, &var_name, &var_len)) {
        guard->kind = GUARD_TRUTHINESS;
        guard->var_name = var_name;
        guard->var_name_len = var_len;
        guard->dir = truthy_positive ? GUARD_POSITIVE : GUARD_NEGATIVE;
        ctx->guards_extracted++;
        return guard;
    }

    // Check for simple truthiness (identifier in condition)
    if (is_identifier(condition, &var_name, &var_len)) {
        guard->kind = GUARD_TRUTHINESS;
        guard->var_name = var_name;
        guard->var_name_len = var_len;
        guard->dir = GUARD_POSITIVE;

        ctx->guards_extracted++;
        return guard;
    }

    // Check for logical NOT of identifier (negated truthiness)
    if (condition->type == EXPR_UNARY &&
        condition->as.unary.op == ASTTokenKind::NOT) {
        if (is_identifier(condition->as.unary.operand, &var_name, &var_len)) {
            guard->kind = GUARD_TRUTHINESS;
            guard->var_name = var_name;
            guard->var_name_len = var_len;
            guard->dir = GUARD_NEGATIVE;

            ctx->guards_extracted++;
            return guard;
        }
    }

    // Check for AND combinations (x != null && typeof x == "int")
    if (condition->type == EXPR_BINARY &&
        condition->as.binary.op == ASTTokenKind::AND) {
        TypeGuard* left = vj::semantic::type_guard_extract(ctx, condition->as.binary.left, arena);
        TypeGuard* right = vj::semantic::type_guard_extract(ctx, condition->as.binary.right, arena);

        if (left && right) {
            guard->kind = left->kind;  // Use primary guard kind
            guard->left = left;
            guard->right = right;
            guard->is_and = true;
            return guard;
        }
        if (left) {
            return left;
        }
        if (right) {
            return right;
        }
    }

    // Check for OR combinations
    if (condition->type == EXPR_BINARY &&
        condition->as.binary.op == ASTTokenKind::OR) {
        TypeGuard* left = vj::semantic::type_guard_extract(ctx, condition->as.binary.left, arena);
        TypeGuard* right = vj::semantic::type_guard_extract(ctx, condition->as.binary.right, arena);

        if (left && right) {
            guard->kind = left->kind;
            guard->left = left;
            guard->right = right;
            guard->is_and = false;
            return guard;
        }
    }

    // No guard found
    return nullptr;
}

// ============================================================================
// Type Narrowing Operations
// ============================================================================

void type_guard_apply(TypeGuardContext* ctx, TypeGuard* guard) {
    if (!ctx || !guard || guard->kind == GUARD_NONE) {
        return;
    }

    // Handle composite guards
    if (guard->left && guard->right && guard->is_and) {
        vj::semantic::type_guard_apply(ctx, guard->left);
        vj::semantic::type_guard_apply(ctx, guard->right);
        return;
    }

    // Create narrowing entry
    TypeNarrowing* narrowing =
        static_cast<TypeNarrowing*>(arena_alloc(ctx->arena, sizeof(TypeNarrowing)));
    if (!narrowing) {
        return;
    }

    narrowing->var_name = guard->var_name;
    narrowing->var_name_len = guard->var_name_len;
    narrowing->narrowed_type = guard->narrowed_type;
    narrowing->original_type = guard->original_type;
    narrowing->scope_depth = ctx->current_depth;
    narrowing->next = ctx->narrowings;
    ctx->narrowings = narrowing;

    ctx->narrowings_applied++;
}

void type_guard_apply_negation(TypeGuardContext* ctx, TypeGuard* guard) {
    if (!ctx || !guard || guard->kind == GUARD_NONE) {
        return;
    }

    // For negated guards, we narrow to the else_type
    TypeNarrowing* narrowing =
        static_cast<TypeNarrowing*>(arena_alloc(ctx->arena, sizeof(TypeNarrowing)));
    if (!narrowing) {
        return;
    }

    narrowing->var_name = guard->var_name;
    narrowing->var_name_len = guard->var_name_len;
    narrowing->narrowed_type = guard->else_type;  // Use else type
    narrowing->original_type = guard->original_type;
    narrowing->scope_depth = ctx->current_depth;
    narrowing->next = ctx->narrowings;
    ctx->narrowings = narrowing;

    ctx->narrowings_applied++;
}

Type* type_guard_lookup_narrowed(TypeGuardContext* ctx, const char* var_name, size_t var_name_len) {
    if (!ctx || !var_name) {
        return nullptr;
    }

    // Search from most recent narrowing (closest scope) to oldest
    for (TypeNarrowing const* n = ctx->narrowings; n; n = n->next) {
        if (n->var_name_len == var_name_len && memcmp(n->var_name, var_name, var_name_len) == 0) {
            return n->narrowed_type;
        }
    }

    return nullptr;
}

void type_guard_remove_narrowing(TypeGuardContext* ctx, const char* var_name, size_t var_name_len) {
    if (!ctx || !var_name) {
        return;
    }

    TypeNarrowing** curr = &ctx->narrowings;
    while (*curr) {
        if ((*curr)->var_name_len == var_name_len &&
            memcmp((*curr)->var_name, var_name, var_name_len) == 0) {
            *curr = (*curr)->next;
            return;
        }
        curr = &(*curr)->next;
    }
}

// ============================================================================
// Type Operations
// ============================================================================

Type* type_narrow_exclude(TypeContext* ctx, Type* union_type, Type* excluded, Arena* arena) {
    if (!ctx || !union_type || !excluded || !arena) {
        return nullptr;
    }

    auto const union_view = vj::TypeView(union_type);
    if (union_view.kind() != vj::TypeKindEnum::Union) {
        // Can't exclude from non-union
        return union_type;
    }

    auto const variants = union_view.union_variants();

    // Count remaining variants
    size_t remaining = 0;
    for (const Type* variant : variants) {
        if (!type_equal(variant, excluded)) {
            remaining++;
        }
    }

    if (remaining == 0) {
        // All variants excluded - return never type
        return type_never(ctx);
    }

    if (remaining == 1) {
        // Only one variant left - return it directly
        for (const Type* variant : variants) {
            if (!type_equal(variant, excluded)) {
                return const_cast<Type*>(variant);
            }
        }
    }

    // Create new union with remaining variants
    Type** new_variants =
        static_cast<decltype(new_variants)>(arena_alloc(arena, remaining * sizeof(Type*)));
    if (!new_variants) {
        return nullptr;
    }

    size_t j = 0;
    for (const Type* variant : variants) {
        if (!type_equal(variant, excluded)) {
            new_variants[j++] = const_cast<Type*>(variant);
        }
    }

    return type_union(ctx, new_variants, remaining, nullptr, 0);
}

Type* type_narrow_include(Type* union_type, Type* included) {
    if (!union_type || !included) {
        return nullptr;
    }

    auto const union_view = vj::TypeView(union_type);
    if (union_view.kind() != vj::TypeKindEnum::Union) {
        // Check if types match
        return type_equal(union_type, included) ? included : nullptr;
    }

    // Find matching variant
    for (const Type* variant : union_view.union_variants()) {
        if (type_equal(variant, included)) {
            return const_cast<Type*>(variant);
        }
    }

    return nullptr;
}

Type* type_remove_null(TypeContext* ctx, Type* type, Arena* arena) {
    if (!ctx || !type || !arena) {
        return nullptr;
    }

    // If it's a nullable type (has FLAG_NULLABLE), create non-nullable version
    if (vj::TypeView(type).is_nullable()) {
        // Create a copy without the nullable flag
        Type* non_null = static_cast<Type*>(arena_alloc(arena, sizeof(Type)));
        if (!non_null) {
            return nullptr;
        }

        memcpy(non_null, type, sizeof(Type));
        non_null->flags &= ~TYPE_FLAG_NULLABLE;
        return non_null;
    }

    // If it's a union containing null, remove null
    if (vj::TypeView(type).kind() == vj::TypeKindEnum::Union) {
        return vj::semantic::type_narrow_exclude(ctx, type, type_null(ctx), arena);
    }

    return type;
}

bool type_is_narrowable(Type* type) {
    if (!type) {
        return false;
    }

    // Union types can be narrowed
    if (vj::TypeView(type).kind() == vj::TypeKindEnum::Union) {
        return true;
    }

    // Nullable types can be narrowed
    if (vj::TypeView(type).is_nullable()) {
        return true;
    }

    // Any type can be narrowed
    if (vj::TypeView(type).kind() == vj::TypeKindEnum::Any) {
        return true;
    }

    return false;
}

const char* type_get_typeof_name(Type* type) {
    if (!type) {
        return "undefined";
    }

    auto const type_view = vj::TypeView(type);
    switch (static_cast<TypeKind>(type_view.kind())) {
        case TYPE_VOID:
            return "void";
        case TYPE_NULL:
            return "null";
        case TYPE_BOOL:
            return "bool";
        case TYPE_INT:
            return "int";
        case TYPE_FLOAT:
            return "float";
        case TYPE_STRING:
            return "string";
        case TYPE_ARRAY:
            return "array";
        case TYPE_FUNCTION:
            return "function";
        case TYPE_STRUCT:
            return type_view.name().empty() ? "struct" : type_view.name().data();
        case TYPE_UNION:
            return "union";
        case TYPE_POINTER:
            return "pointer";
        case TYPE_REFERENCE:
            return "reference";
        case TYPE_ANY:
            return "any";
        case TYPE_OBJECT:
            return "object";
        case TYPE_NEVER:
            return "never";
        case TYPE_UNKNOWN:
            return "unknown";
        case TYPE_ERROR:
            return "error";
        case TYPE_VAR:
        default:
            return "unknown";
    }
}

Type* type_from_typeof_name(TypeContext* ctx, const char* type_name) {
    if (!ctx || !type_name) {
        return nullptr;
    }

    if (strcmp(type_name, "void") == 0) {
        return type_void(ctx);
    }
    if (strcmp(type_name, "null") == 0) {
        return type_null(ctx);
    }
    if (strcmp(type_name, "bool") == 0) {
        return type_bool(ctx);
    }
    if (strcmp(type_name, "int") == 0) {
        return type_int(ctx);
    }
    if (strcmp(type_name, "float") == 0) {
        return type_float(ctx);
    }
    if (strcmp(type_name, "string") == 0) {
        return type_string(ctx);
    }
    if (strcmp(type_name, "any") == 0) {
        return type_any(ctx);
    }
    if (strcmp(type_name, "object") == 0) {
        return type_object(ctx);
    }
    if (strcmp(type_name, "never") == 0) {
        return type_never(ctx);
    }

    // For compound types, would need to look up in type registry
    return nullptr;
}

// ============================================================================
// Debug Output
// ============================================================================

void type_guard_print(TypeGuard* guard) {
    if (!guard) {
        printf("(null guard)\n");
        return;
    }

    printf("TypeGuard {\n");
    printf("  kind: %s\n", vj::semantic::type_guard_kind_name(guard->kind));
    printf("  direction: %s\n", guard->dir == GUARD_POSITIVE ? "positive" : "negative");

    if (guard->var_name) {
        printf("  variable: %.*s\n", (int)guard->var_name_len, guard->var_name);
    }

    if (guard->narrowed_type) {
        printf("  narrowed_type: %s\n", vj::semantic::type_get_typeof_name(guard->narrowed_type));
    }

    if (guard->left && guard->right) {
        printf("  composite: %s\n", guard->is_and ? "AND" : "OR");
        printf("  left:\n");
        vj::semantic::type_guard_print(guard->left);
        printf("  right:\n");
        vj::semantic::type_guard_print(guard->right);
    }

    printf("}\n");
}

void type_guard_print_narrowings(TypeGuardContext* ctx) {
    if (!ctx) {
        printf("(null context)\n");
        return;
    }

    printf("Active Type Narrowings (depth=%u):\n", ctx->current_depth);

    int count = 0;
    for (TypeNarrowing const* n = ctx->narrowings; n; n = n->next) {
        printf("  [%d] %.*s -> %s (depth=%u)\n", count++, (int)n->var_name_len, n->var_name,
               n->narrowed_type ? vj::semantic::type_get_typeof_name(n->narrowed_type) : "(null)",
               n->scope_depth);
    }

    if (count == 0) {
        printf("  (none)\n");
    }

    printf("Stats: extracted=%zu, applied=%zu\n", ctx->guards_extracted, ctx->narrowings_applied);
}

} // namespace vj::semantic
