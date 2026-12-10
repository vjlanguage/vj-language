/**
 * @file ast_clone.c
 * @brief AST Cloning Utilities implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/token.hpp"
#include "vj/ast.hpp"
#include "vj/parser/ast_clone_impl.hpp"
using enum ASTCloneFlags;
#include "vj/parser/token_view.hpp"
#include "vj/module.hpp"

#include <cstring>

using enum ASTPatternKind;
using enum ASTTypeExprKind;

namespace vj::parser {


// ============================================================================
// String Cloning
// ============================================================================

const char* ast_clone_string_impl(Arena* arena, const char* str, size_t length, ASTCloneFlags flags) {
    if (str == nullptr) {
        return nullptr;
    }

    // If sharing strings, just return the original pointer
    if (ast_clone_flag_set(flags, AST_CLONE_SHARE_STRINGS)) {
        return str;
    }

    // Allocate and copy the string
    char* copy = static_cast<char*>(arena_alloc(arena, length + 1));
    if (copy == nullptr) {
        return nullptr;
    }

    memcpy(copy, str, length);
    copy[length] = '\0';
    return copy;
}

// ============================================================================
// Location Helper
// ============================================================================

static ParserTokenLocation clone_location(ParserTokenLocation loc, ASTCloneFlags flags) {
    if (ast_clone_flag_set(flags, AST_CLONE_RESET_LOCATION)) {
        return ParserTokenLocation{};
    }
    return loc;
}

static CommentTrivia clone_comment_trivia(Arena* arena, const CommentTrivia& source,
                                          ASTCloneFlags flags) {
    CommentTrivia target = {};
    target.leading_count = source.leading_count;
    if (source.leading_count > 0 && source.leading) {
        target.leading = static_cast<Comment*>(
            arena_alloc(arena, source.leading_count * sizeof(Comment)));
        if (target.leading) {
            for (size_t i = 0; i < source.leading_count; i++) {
                target.leading[i] = source.leading[i];
                target.leading[i].text = ast_clone_string_impl(
                    arena, source.leading[i].text, source.leading[i].length, flags);
            }
        }
    }
    target.trailing_count = source.trailing_count;
    if (source.trailing_count > 0 && source.trailing) {
        target.trailing = static_cast<Comment*>(
            arena_alloc(arena, source.trailing_count * sizeof(Comment)));
        if (target.trailing) {
            for (size_t i = 0; i < source.trailing_count; i++) {
                target.trailing[i] = source.trailing[i];
                target.trailing[i].text = ast_clone_string_impl(
                    arena, source.trailing[i].text, source.trailing[i].length, flags);
            }
        }
    }
    return target;
}

// ============================================================================
// Type Expression Cloning
// ============================================================================

static ASTTypeExpr* ast_clone_type_expr(Arena* arena, const ASTTypeExpr* type_expr, ASTCloneFlags flags) {
    if (type_expr == nullptr) {
        return nullptr;
    }

    ASTTypeExpr* clone = static_cast<ASTTypeExpr*>(arena_alloc(arena, sizeof(ASTTypeExpr)));
    if (clone == nullptr) {
        return nullptr;
    }

    clone->kind = type_expr->kind;
    clone->location = clone_location(ParserTokenLocation::from_legacy(type_expr->location), flags).to_legacy();

    switch (type_expr->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            clone->as.named.name =
                ast_clone_string_impl(arena, type_expr->as.named.name, type_expr->as.named.length, flags);
            clone->as.named.length = type_expr->as.named.length;
            break;

        case AST_TYPE_APPLIED: {
            clone->as.applied.type_args = nullptr;
            clone->as.applied.base = ast_clone_type_expr(arena, type_expr->as.applied.base, flags);
            clone->as.applied.arg_count = type_expr->as.applied.arg_count;

            if (type_expr->as.applied.arg_count > 0 &&
                type_expr->as.applied.type_args != nullptr) {
                clone->as.applied.type_args = static_cast<ASTTypeExpr**>(
                    arena_alloc(arena, sizeof(ASTTypeExpr*) * type_expr->as.applied.arg_count));
                if (clone->as.applied.type_args != nullptr) {
                    for (size_t i = 0; i < type_expr->as.applied.arg_count; i++) {
                        clone->as.applied.type_args[i] =
                            ast_clone_type_expr(arena, type_expr->as.applied.type_args[i], flags);
                    }
                }
            } else {
                clone->as.applied.type_args = nullptr;
            }

            break;
        }

        case AST_TYPE_ARRAY:
            clone->as.array.element_type =
                ast_clone_type_expr(arena, type_expr->as.array.element_type, flags);
            clone->as.array.size = type_expr->as.array.size;
            break;

        case AST_TYPE_FUNCTION: {
            clone->as.function.param_count = type_expr->as.function.param_count;
            clone->as.function.is_variadic = type_expr->as.function.is_variadic;
            clone->as.function.param_types = nullptr;
            clone->as.function.param_names = nullptr;
            clone->as.function.param_name_lengths = nullptr;
            clone->as.function.return_type =
                ast_clone_type_expr(arena, type_expr->as.function.return_type, flags);

            if (type_expr->as.function.param_count > 0) {
                clone->as.function.param_types = static_cast<ASTTypeExpr**>(
                    arena_alloc(arena, sizeof(ASTTypeExpr*) * type_expr->as.function.param_count));
                clone->as.function.param_names = static_cast<const char**>(
                    arena_alloc(arena, sizeof(const char*) * type_expr->as.function.param_count));
                clone->as.function.param_name_lengths = static_cast<size_t*>(
                    arena_alloc(arena, sizeof(size_t) * type_expr->as.function.param_count));

                if (clone->as.function.param_types != nullptr) {
                    for (size_t i = 0; i < type_expr->as.function.param_count; i++) {
                        clone->as.function.param_types[i] =
                            ast_clone_type_expr(arena, type_expr->as.function.param_types[i], flags);
                    }
                }

                if (type_expr->as.function.param_names != nullptr &&
                    clone->as.function.param_names != nullptr &&
                    clone->as.function.param_name_lengths != nullptr) {
                    for (size_t i = 0; i < type_expr->as.function.param_count; i++) {
                        clone->as.function.param_names[i] = nullptr;
                        clone->as.function.param_name_lengths[i] =
                            type_expr->as.function.param_name_lengths[i];
                        if (type_expr->as.function.param_names[i] != nullptr) {
                            clone->as.function.param_names[i] = ast_clone_string_impl(
                                arena,
                                type_expr->as.function.param_names[i],
                                type_expr->as.function.param_name_lengths[i],
                                flags);
                        }
                    }
                }
            } else {
                clone->as.function.param_types = nullptr;
                clone->as.function.param_names = nullptr;
                clone->as.function.param_name_lengths = nullptr;
            }

            break;
        }

        case AST_TYPE_NULLABLE:
            clone->as.nullable.inner =
                ast_clone_type_expr(arena, type_expr->as.nullable.inner, flags);
            break;

        case AST_TYPE_UNION: {
            clone->as.union_type.member_count = type_expr->as.union_type.member_count;
            clone->as.union_type.members = nullptr;
            if (type_expr->as.union_type.member_count > 0) {
                clone->as.union_type.members = static_cast<ASTTypeExpr**>(
                    arena_alloc(arena, sizeof(ASTTypeExpr*) * type_expr->as.union_type.member_count));
                if (clone->as.union_type.members != nullptr) {
                    for (size_t i = 0; i < type_expr->as.union_type.member_count; i++) {
                        clone->as.union_type.members[i] =
                            ast_clone_type_expr(arena, type_expr->as.union_type.members[i], flags);
                    }
                }
            } else {
                clone->as.union_type.members = nullptr;
            }
            break;
        }

        case AST_TYPE_POINTER:
        case AST_TYPE_REFERENCE:
            clone->as.pointer.pointee =
                ast_clone_type_expr(arena, type_expr->as.pointer.pointee, flags);
            break;

    }

    return clone;
}

// ============================================================================
// Type Parameter Cloning
// ============================================================================

static ASTTypeParam* ast_clone_type_params(Arena* arena, const ASTTypeParam* params, size_t count,
                                          ASTCloneFlags flags) {
    if (params == nullptr || count == 0) {
        return nullptr;
    }

    ASTTypeParam* cloned = static_cast<ASTTypeParam*>(arena_alloc(arena, sizeof(ASTTypeParam) * count));
    if (cloned == nullptr) {
        return nullptr;
    }

    for (size_t i = 0; i < count; i++) {
        cloned[i].name = ast_clone_string_impl(arena, params[i].name, params[i].name_length, flags);
        cloned[i].name_length = params[i].name_length;
        cloned[i].constraint = ast_clone_type_expr(arena, params[i].constraint, flags);
        cloned[i].default_type = ast_clone_type_expr(arena, params[i].default_type, flags);
    }

    return cloned;
}

// ============================================================================
// Pattern Cloning
// ============================================================================

static ASTPattern* ast_clone_pattern(Arena* arena, const ASTPattern* pattern,
                                     ASTCloneFlags flags) {
    if (pattern == nullptr) {
        return nullptr;
    }

    ASTPattern* clone = static_cast<ASTPattern*>(arena_alloc(arena, sizeof(ASTPattern)));
    if (clone == nullptr) {
        return nullptr;
    }

    clone->checked_type = nullptr;
    clone->checked_binding = nullptr;
    clone->checked_variant = nullptr;
    clone->kind = pattern->kind;
    clone->location = clone_location(ParserTokenLocation::from_legacy(pattern->location), flags).to_legacy();

    switch (pattern->kind) {
        case PATTERN_WILDCARD:
            break;
        case PATTERN_LITERAL:
            clone->as.literal.value = ast_clone_expr_impl(arena, pattern->as.literal.value, flags);
            break;
        case PATTERN_IDENTIFIER:
            clone->as.identifier.name = ast_clone_string_impl(
                arena, pattern->as.identifier.name, pattern->as.identifier.name_length, flags);
            clone->as.identifier.name_length = pattern->as.identifier.name_length;
            clone->as.identifier.is_mutable = pattern->as.identifier.is_mutable;
            break;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            clone->as.array.element_count = pattern->as.array.element_count;
            clone->as.array.rest = ast_clone_pattern(arena, pattern->as.array.rest, flags);
            clone->as.array.elements = nullptr;
            if (pattern->as.array.element_count > 0) {
                clone->as.array.elements = static_cast<ASTPattern**>(arena_alloc(
                    arena, sizeof(ASTPattern*) * pattern->as.array.element_count));
                if (clone->as.array.elements == nullptr) {
                    return nullptr;
                }
                for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                    clone->as.array.elements[i] =
                        ast_clone_pattern(arena, pattern->as.array.elements[i], flags);
                }
            }
            break;
        }
        case PATTERN_STRUCT:
            clone->as.struct_pattern.type_name = ast_clone_string_impl(
                arena, pattern->as.struct_pattern.type_name,
                pattern->as.struct_pattern.type_name_length, flags);
            clone->as.struct_pattern.type_name_length =
                pattern->as.struct_pattern.type_name_length;
            clone->as.struct_pattern.field_count = pattern->as.struct_pattern.field_count;
            clone->as.struct_pattern.rest =
                ast_clone_pattern(arena, pattern->as.struct_pattern.rest, flags);
            clone->as.struct_pattern.fields = nullptr;
            if (pattern->as.struct_pattern.field_count > 0) {
                clone->as.struct_pattern.fields = static_cast<ASTPatternField*>(arena_alloc(
                    arena, sizeof(ASTPatternField) * pattern->as.struct_pattern.field_count));
                if (clone->as.struct_pattern.fields == nullptr) {
                    return nullptr;
                }
                for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                    const ASTPatternField* source = &pattern->as.struct_pattern.fields[i];
                    ASTPatternField* target = &clone->as.struct_pattern.fields[i];
                    target->name = ast_clone_string_impl(
                        arena, source->name, source->name_length, flags);
                    target->name_length = source->name_length;
                    target->pattern = ast_clone_pattern(arena, source->pattern, flags);
                }
            }
            break;
        case PATTERN_VARIANT:
            clone->as.variant.name = ast_clone_string_impl(
                arena, pattern->as.variant.name, pattern->as.variant.name_length, flags);
            clone->as.variant.name_length = pattern->as.variant.name_length;
            clone->as.variant.inner = ast_clone_pattern(arena, pattern->as.variant.inner, flags);
            clone->as.variant.is_type_pattern = pattern->as.variant.is_type_pattern;
            break;
        case PATTERN_RANGE:
            clone->as.range.start = ast_clone_expr_impl(arena, pattern->as.range.start, flags);
            clone->as.range.end = ast_clone_expr_impl(arena, pattern->as.range.end, flags);
            clone->as.range.inclusive = pattern->as.range.inclusive;
            break;
        case PATTERN_OR:
            clone->as.or_pattern.pattern_count = pattern->as.or_pattern.pattern_count;
            clone->as.or_pattern.patterns = nullptr;
            if (pattern->as.or_pattern.pattern_count > 0) {
                clone->as.or_pattern.patterns = static_cast<ASTPattern**>(arena_alloc(
                    arena, sizeof(ASTPattern*) * pattern->as.or_pattern.pattern_count));
                if (clone->as.or_pattern.patterns == nullptr) {
                    return nullptr;
                }
                for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                    clone->as.or_pattern.patterns[i] =
                        ast_clone_pattern(arena, pattern->as.or_pattern.patterns[i], flags);
                }
            }
            break;
        case PATTERN_GUARD:
            clone->as.guard.pattern = ast_clone_pattern(arena, pattern->as.guard.pattern, flags);
            clone->as.guard.condition = ast_clone_expr_impl(arena, pattern->as.guard.condition, flags);
            break;
    }

    return clone;
}

// ============================================================================
// Parameter Cloning
// ============================================================================

ASTParam* ast_clone_params_impl(Arena* arena, const ASTParam* params, size_t count,
                           ASTCloneFlags flags) {
    if (params == nullptr || count == 0) {
        return nullptr;
    }

    ASTParam* cloned = static_cast<ASTParam*>(arena_alloc(arena, sizeof(ASTParam) * count));
    if (cloned == nullptr) {
        return nullptr;
    }

    for (size_t i = 0; i < count; i++) {
        cloned[i].name = ast_clone_string_impl(arena, params[i].name, params[i].name_length, flags);
        cloned[i].name_length = params[i].name_length;
        cloned[i].type_name =
            ast_clone_string_impl(arena, params[i].type_name, params[i].type_name_length, flags);
        cloned[i].type_name_length = params[i].type_name_length;
        cloned[i].is_variadic = params[i].is_variadic;
        cloned[i].default_expr = ast_clone_expr_impl(arena, params[i].default_expr, flags);
        cloned[i].type_expr = ast_clone_type_expr(arena, params[i].type_expr, flags);
        cloned[i].checked_binding = nullptr;
    }

    return cloned;
}

// ============================================================================
// Expression Cloning
// ============================================================================

static void clone_expr_call(Arena* arena, ASTExpr* clone, const ASTExpr* expr,
                            ASTCloneFlags flags) {
    clone->as.call.checked_signature = nullptr;
    clone->as.call.checked_generic_arguments = nullptr;
    clone->as.call.checked_generic_argument_count = 0;
    clone->as.call.checked_receiver_substitution = nullptr;
    clone->as.call.checked_target = nullptr;
    clone->as.call.checked_receiver_parameter_count = 0;
    clone->as.call.checked_arguments = nullptr;
    clone->as.call.checked_argument_count = 0;
    clone->as.call.callee = ast_clone_expr_impl(arena, expr->as.call.callee, flags);
    clone->as.call.type_arg_count = expr->as.call.type_arg_count;
    clone->as.call.type_args = nullptr;
    if (expr->as.call.type_arg_count > 0 && expr->as.call.type_args) {
        clone->as.call.type_args = static_cast<ASTTypeExpr**>(
            arena_alloc(arena, sizeof(ASTTypeExpr*) * expr->as.call.type_arg_count));
        if (clone->as.call.type_args) {
            for (size_t i = 0; i < expr->as.call.type_arg_count; i++) {
                clone->as.call.type_args[i] =
                    ast_clone_type_expr(arena, expr->as.call.type_args[i], flags);
            }
        }
    }
    clone->as.call.arg_count = expr->as.call.arg_count;
    if (expr->as.call.arg_count > 0 && expr->as.call.arguments != nullptr) {
        clone->as.call.arguments = static_cast<ASTExpr**>(
            arena_alloc(arena, sizeof(ASTExpr*) * expr->as.call.arg_count));
        if (clone->as.call.arguments != nullptr) {
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                clone->as.call.arguments[i] =
                    ast_clone_expr_impl(arena, expr->as.call.arguments[i], flags);
            }
        }
    } else {
        clone->as.call.arguments = nullptr;
    }
    clone->as.call.workflow_with_expr =
        expr->as.call.workflow_with_expr != nullptr && clone->as.call.arg_count > 0
            ? clone->as.call.arguments[clone->as.call.arg_count - 1]
            : nullptr;
}

static void clone_expr_array(Arena* arena, ASTExpr* clone, const ASTExpr* expr,
                             ASTCloneFlags flags) {
    clone->as.array.count = expr->as.array.count;
    clone->as.array.is_spread = nullptr;
    if (expr->as.array.count > 0 && expr->as.array.elements != nullptr) {
        clone->as.array.elements = static_cast<ASTExpr**>(
            arena_alloc(arena, sizeof(ASTExpr*) * expr->as.array.count));
        if (clone->as.array.elements != nullptr) {
            for (size_t i = 0; i < expr->as.array.count; i++) {
                clone->as.array.elements[i] =
                    ast_clone_expr_impl(arena, expr->as.array.elements[i], flags);
            }
        }
        if (expr->as.array.is_spread != nullptr) {
            clone->as.array.is_spread = static_cast<bool*>(
                arena_alloc(arena, sizeof(bool) * expr->as.array.count));
            if (clone->as.array.is_spread != nullptr) {
                memcpy(clone->as.array.is_spread, expr->as.array.is_spread,
                       sizeof(bool) * expr->as.array.count);
            }
        }
    } else {
        clone->as.array.elements = nullptr;
    }
}

static void clone_expr_fields(Arena* arena, ASTStructField* fields,
                              const ASTStructField* source, size_t count,
                              ASTCloneFlags flags) {
    for (size_t i = 0; i < count; i++) {
        memset(&fields[i], 0, sizeof(ASTStructField));
        fields[i].name = ast_clone_string_impl(arena, source[i].name, source[i].name_length, flags);
        fields[i].name_length = source[i].name_length;
        fields[i].value = ast_clone_expr_impl(arena, source[i].value, flags);
        fields[i].is_spread = source[i].is_spread;
        fields[i].key_is_string = source[i].key_is_string;
    }
}

static void clone_expr_object(Arena* arena, ASTExpr* clone, const ASTExpr* expr,
                              ASTCloneFlags flags) {
    clone->as.object_lit.field_count = expr->as.object_lit.field_count;
    if (expr->as.object_lit.field_count > 0 && expr->as.object_lit.fields != nullptr) {
        clone->as.object_lit.fields = static_cast<ASTStructField*>(
            arena_alloc(arena, sizeof(ASTStructField) * expr->as.object_lit.field_count));
        if (clone->as.object_lit.fields != nullptr) {
            clone_expr_fields(arena, clone->as.object_lit.fields,
                              expr->as.object_lit.fields, expr->as.object_lit.field_count, flags);
        }
    } else {
        clone->as.object_lit.fields = nullptr;
    }
}

static void clone_expr_struct(Arena* arena, ASTExpr* clone, const ASTExpr* expr,
                              ASTCloneFlags flags) {
    clone->as.struct_lit.type_name = ast_clone_string_impl(
        arena, expr->as.struct_lit.type_name, expr->as.struct_lit.type_name_length, flags);
    clone->as.struct_lit.type_name_length = expr->as.struct_lit.type_name_length;
    clone->as.struct_lit.field_count = expr->as.struct_lit.field_count;
    if (expr->as.struct_lit.field_count > 0 && expr->as.struct_lit.fields) {
        clone->as.struct_lit.fields = static_cast<ASTStructField*>(
            arena_alloc(arena, expr->as.struct_lit.field_count * sizeof(ASTStructField)));
        if (clone->as.struct_lit.fields) {
            clone_expr_fields(arena, clone->as.struct_lit.fields,
                              expr->as.struct_lit.fields, expr->as.struct_lit.field_count, flags);
        }
    }
}

static void clone_expr_lambda(Arena* arena, ASTExpr* clone, const ASTExpr* expr,
                              ASTCloneFlags flags) {
    clone->as.lambda.params =
        ast_clone_params_impl(arena, expr->as.lambda.params, expr->as.lambda.param_count, flags);
    clone->as.lambda.checked_scope = nullptr;
    clone->as.lambda.checked_formals = nullptr;
    clone->as.lambda.checked_formal_count = 0;
    clone->as.lambda.checked_formals_published = false;
    clone->as.lambda.param_count = expr->as.lambda.param_count;
    clone->as.lambda.is_expression = expr->as.lambda.is_expression;
    clone->as.lambda.is_async = expr->as.lambda.is_async;
    if (expr->as.lambda.is_expression) {
        clone->as.lambda.body_expr = ast_clone_expr_impl(arena, expr->as.lambda.body_expr, flags);
        clone->as.lambda.body_block = nullptr;
    } else {
        clone->as.lambda.body_expr = nullptr;
        clone->as.lambda.body_block = ast_clone_stmt_impl(arena, expr->as.lambda.body_block, flags);
    }
    clone->as.lambda.capture_count = expr->as.lambda.capture_count;
    if (expr->as.lambda.capture_count > 0 && expr->as.lambda.captures) {
        clone->as.lambda.captures = static_cast<ASTCapture*>(
            arena_alloc(arena, expr->as.lambda.capture_count * sizeof(ASTCapture)));
        if (!clone->as.lambda.captures) return;
        for (size_t i = 0; i < expr->as.lambda.capture_count; i++) {
            clone->as.lambda.captures[i] = expr->as.lambda.captures[i];
            clone->as.lambda.captures[i].checked_binding = nullptr;
            clone->as.lambda.captures[i].name = ast_clone_string_impl(
                arena, expr->as.lambda.captures[i].name,
                expr->as.lambda.captures[i].name_length, flags);
        }
    }
    clone->as.lambda.inferred_type = expr->as.lambda.inferred_type;
}

static void clone_expr_match(Arena* arena, ASTExpr* clone, const ASTExpr* expr,
                             ASTCloneFlags flags) {
    clone->as.match.subject = ast_clone_expr_impl(arena, expr->as.match.subject, flags);
    clone->as.match.arm_count = expr->as.match.arm_count;
    clone->as.match.end_location = expr->as.match.end_location;
    clone->as.match.arms = nullptr;
    if (expr->as.match.arm_count > 0) {
        clone->as.match.arms = static_cast<ASTMatchArm*>(
            arena_alloc(arena, sizeof(ASTMatchArm) * expr->as.match.arm_count));
        if (clone->as.match.arms == nullptr) return;
        for (size_t i = 0; i < expr->as.match.arm_count; i++) {
            const ASTMatchArm* source = &expr->as.match.arms[i];
            ASTMatchArm* target = &clone->as.match.arms[i];
            target->pattern = ast_clone_pattern(arena, source->pattern, flags);
            target->value = ast_clone_expr_impl(arena, source->value, flags);
            target->body = ast_clone_stmt_impl(arena, source->body, flags);
            target->is_block = source->is_block;
        }
    }
}

static bool clone_expr_interpolated(Arena* arena, ASTExpr* clone, const ASTExpr* expr,
                                    ASTCloneFlags flags) {
    clone->as.interpolated.part_count = expr->as.interpolated.part_count;
    clone->as.interpolated.is_template = expr->as.interpolated.is_template;
    if (expr->as.interpolated.part_count == 0 || !expr->as.interpolated.parts) {
        return true;
    }
    clone->as.interpolated.parts = static_cast<ASTInterpPart*>(
        arena_alloc(arena, expr->as.interpolated.part_count * sizeof(ASTInterpPart)));
    if (!clone->as.interpolated.parts) return false;
    for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
        const ASTInterpPart& source = expr->as.interpolated.parts[i];
        ASTInterpPart& target = clone->as.interpolated.parts[i];
        memset(&target, 0, sizeof(ASTInterpPart));
        target.is_literal = source.is_literal;
        if (source.is_literal) {
            target.as.string.value = ast_clone_string_impl(
                arena, source.as.string.value, source.as.string.length, flags);
            target.as.string.length = source.as.string.length;
        } else {
            target.as.expr = ast_clone_expr_impl(arena, source.as.expr, flags);
        }
    }
    return true;
}

ASTExpr* ast_clone_expr_impl(Arena* arena, const ASTExpr* expr, ASTCloneFlags flags) {
    if (expr == nullptr || arena == nullptr) {
        return nullptr;
    }

    ASTExpr* clone = static_cast<ASTExpr*>(arena_alloc(arena, sizeof(ASTExpr)));
    if (clone == nullptr) {
        return nullptr;
    }

    memset(clone, 0, sizeof(ASTExpr));
    clone->type = expr->type;
    clone->location = clone_location(ParserTokenLocation::from_legacy(expr->location), flags).to_legacy();
    clone->is_workflow_activity = expr->is_workflow_activity;

    switch (expr->type) {
        case EXPR_INTEGER:
            clone->as.integer_lit.value = expr->as.integer_lit.value;
            clone->as.integer_lit.requires_unary_minus =
                expr->as.integer_lit.requires_unary_minus;
            break;

        case EXPR_FLOAT:
            clone->as.float_lit.value = expr->as.float_lit.value;
            break;

        case EXPR_STRING:
            clone->as.string_lit.value = ast_clone_string_impl(arena, expr->as.string_lit.value,
                                                          expr->as.string_lit.length, flags);
            clone->as.string_lit.length = expr->as.string_lit.length;
            break;

        case EXPR_INTERPOLATED:
            if (!clone_expr_interpolated(arena, clone, expr, flags)) return nullptr;
            break;

        case EXPR_BOOL:
            clone->as.bool_lit.value = expr->as.bool_lit.value;
            break;

        case EXPR_NULL:
            clone->as.null_literal_is_undefined = expr->as.null_literal_is_undefined;
            break;

        case EXPR_IDENTIFIER:
            clone->as.identifier.name = ast_clone_string_impl(arena, expr->as.identifier.name,
                                                         expr->as.identifier.length, flags);
            clone->as.identifier.length = expr->as.identifier.length;
            break;

        case EXPR_BINARY:
            clone->as.binary.left = ast_clone_expr_impl(arena, expr->as.binary.left, flags);
            clone->as.binary.right = ast_clone_expr_impl(arena, expr->as.binary.right, flags);
            clone->as.binary.op = expr->as.binary.op;
            break;

        case EXPR_UNARY:
            clone->as.unary.operand = ast_clone_expr_impl(arena, expr->as.unary.operand, flags);
            clone->as.unary.op = expr->as.unary.op;
            clone->as.unary.prefix = expr->as.unary.prefix;
            break;

        case EXPR_TERNARY:
            clone->as.ternary.condition = ast_clone_expr_impl(arena, expr->as.ternary.condition, flags);
            clone->as.ternary.then_expr = ast_clone_expr_impl(arena, expr->as.ternary.then_expr, flags);
            clone->as.ternary.else_expr = ast_clone_expr_impl(arena, expr->as.ternary.else_expr, flags);
            break;

        case EXPR_GROUPING:
            clone->as.grouping.expr = ast_clone_expr_impl(arena, expr->as.grouping.expr, flags);
            break;

        case EXPR_CALL:
            clone_expr_call(arena, clone, expr, flags);
            break;

        case EXPR_INDEX:
            clone->as.index.array = ast_clone_expr_impl(arena, expr->as.index.array, flags);
            clone->as.index.index = ast_clone_expr_impl(arena, expr->as.index.index, flags);
            break;

        case EXPR_MEMBER:
            clone->as.member.checked_operation = ASTMemberOperation::None;
            clone->as.member.checked_binding = nullptr;
            clone->as.member.object = ast_clone_expr_impl(arena, expr->as.member.object, flags);
            clone->as.member.member = ast_clone_string_impl(arena, expr->as.member.member,
                                                       expr->as.member.member_length, flags);
            clone->as.member.member_length = expr->as.member.member_length;
            break;

        case EXPR_SCOPE_ACCESS:
            clone->as.scope.checked_binding = nullptr;
            clone->as.scope.object = ast_clone_expr_impl(arena, expr->as.scope.object, flags);
            clone->as.scope.name = ast_clone_string_impl(
                arena, expr->as.scope.name, expr->as.scope.name_length, flags);
            clone->as.scope.name_length = expr->as.scope.name_length;
            break;

        case EXPR_ARRAY:
        case EXPR_TUPLE:
            clone_expr_array(arena, clone, expr, flags);
            break;

        case EXPR_OBJECT:
            clone_expr_object(arena, clone, expr, flags);
            break;

        case EXPR_STRUCT:
            clone_expr_struct(arena, clone, expr, flags);
            break;

        case EXPR_ASSIGNMENT:
            clone->as.assign.target = ast_clone_expr_impl(arena, expr->as.assign.target, flags);
            clone->as.assign.value = ast_clone_expr_impl(arena, expr->as.assign.value, flags);
            clone->as.assign.op = expr->as.assign.op;
            break;

        case EXPR_DESTRUCT_ASSIGN:
            clone->as.destruct_assign.pattern =
                ast_clone_pattern(arena, expr->as.destruct_assign.pattern, flags);
            clone->as.destruct_assign.value =
                ast_clone_expr_impl(arena, expr->as.destruct_assign.value, flags);
            break;

        case EXPR_LAMBDA:
            clone_expr_lambda(arena, clone, expr, flags);
            break;

        case EXPR_COMPTIME:
            clone->as.comptime.expr = ast_clone_expr_impl(arena, expr->as.comptime.expr, flags);
            clone->as.comptime.materialized = nullptr;
            clone->as.comptime.block = ast_clone_stmt_impl(arena, expr->as.comptime.block, flags);
            clone->as.comptime.is_block = expr->as.comptime.is_block;
            break;

        case EXPR_MACRO_CALL:
            clone->as.macro_call.name = ast_clone_string_impl(
                arena, expr->as.macro_call.name, expr->as.macro_call.name_length, flags);
            clone->as.macro_call.name_length = expr->as.macro_call.name_length;
            clone->as.macro_call.arg_count = expr->as.macro_call.arg_count;
            if (expr->as.macro_call.arg_count > 0 && expr->as.macro_call.args) {
                clone->as.macro_call.args = static_cast<ASTExpr**>(arena_alloc(
                    arena, expr->as.macro_call.arg_count * sizeof(ASTExpr*)));
                if (!clone->as.macro_call.args) return nullptr;
                for (size_t i = 0; i < expr->as.macro_call.arg_count; i++) {
                    clone->as.macro_call.args[i] =
                        ast_clone_expr_impl(arena, expr->as.macro_call.args[i], flags);
                }
            }
            break;

        case EXPR_MATCH:
            clone_expr_match(arena, clone, expr, flags);
            break;

        case EXPR_CAST:
            clone->as.cast.operand = ast_clone_expr_impl(arena, expr->as.cast.operand, flags);
            clone->as.cast.target_type =
                ast_clone_type_expr(arena, expr->as.cast.target_type, flags);
            break;

        default:
            break;
    }

    return clone;
}

// ============================================================================
// Statement Cloning
// ============================================================================

ASTStmt* ast_clone_stmt_impl(Arena* arena, const ASTStmt* stmt, ASTCloneFlags flags) {
    if (stmt == nullptr || arena == nullptr) {
        return nullptr;
    }

    ASTStmt* clone = static_cast<ASTStmt*>(arena_alloc(arena, sizeof(ASTStmt)));
    if (clone == nullptr) {
        return nullptr;
    }

    memset(clone, 0, sizeof(ASTStmt));
    clone->type = stmt->type;
    clone->location = clone_location(ParserTokenLocation::from_legacy(stmt->location), flags).to_legacy();
    clone->end_location = clone_location(ParserTokenLocation::from_legacy(stmt->end_location), flags).to_legacy();
    clone->comments = clone_comment_trivia(arena, stmt->comments, flags);

    switch (stmt->type) {
        case STMT_EXPRESSION:
            clone->as.expression.expr = ast_clone_expr_impl(arena, stmt->as.expression.expr, flags);
            break;

        case STMT_BLOCK: {
            clone->as.block.count = stmt->as.block.count;
            clone->as.block.workflow_control = stmt->as.block.workflow_control;
            clone->as.block.workflow_join_mode = stmt->as.block.workflow_join_mode;
            clone->as.block.workflow_retry_max_attempts = stmt->as.block.workflow_retry_max_attempts;
            clone->as.block.workflow_retry_backoff_ms = stmt->as.block.workflow_retry_backoff_ms;
            clone->as.block.workflow_retry_backoff_kind = stmt->as.block.workflow_retry_backoff_kind;
            clone->as.block.workflow_retry_predicate = ast_clone_expr_impl(
                arena, stmt->as.block.workflow_retry_predicate, flags);
            clone->as.block.workflow_idempotency_key = ast_clone_expr_impl(
                arena, stmt->as.block.workflow_idempotency_key, flags);
            clone->as.block.workflow_timeout_ms = stmt->as.block.workflow_timeout_ms;
            clone->as.block.workflow_duration_ms = stmt->as.block.workflow_duration_ms;
            clone->as.block.workflow_event_selector = ast_clone_expr_impl(
                arena, stmt->as.block.workflow_event_selector, flags);
            clone->as.block.workflow_timeout_handler = ast_clone_stmt_impl(
                arena, stmt->as.block.workflow_timeout_handler, flags);
            clone->as.block.workflow_compensation_handler = ast_clone_stmt_impl(
                arena, stmt->as.block.workflow_compensation_handler, flags);
            clone->as.block.workflow_choice_arms = nullptr;
            clone->as.block.workflow_choice_arm_count = stmt->as.block.workflow_choice_arm_count;
            clone->as.block.workflow_item_name = stmt->as.block.workflow_item_name;
            clone->as.block.workflow_item_name_length = stmt->as.block.workflow_item_name_length;
            clone->as.block.workflow_collection = ast_clone_expr_impl(arena, stmt->as.block.workflow_collection, flags);
            clone->as.block.workflow_max_concurrency = stmt->as.block.workflow_max_concurrency;
            clone->as.block.workflow_parallel_for = stmt->as.block.workflow_parallel_for;
            clone->as.block.workflow_result_name = stmt->as.block.workflow_result_name;
            clone->as.block.workflow_result_name_length = stmt->as.block.workflow_result_name_length;
            clone->as.block.workflow_reducer_name = stmt->as.block.workflow_reducer_name;
            clone->as.block.workflow_reducer_name_length = stmt->as.block.workflow_reducer_name_length;
            if (stmt->as.block.workflow_choice_arm_count != 0) {
                clone->as.block.workflow_choice_arms = static_cast<ASTWorkflowChoiceArm*>(
                    arena_alloc(arena, stmt->as.block.workflow_choice_arm_count *
                                      sizeof(ASTWorkflowChoiceArm)));
                if (clone->as.block.workflow_choice_arms == nullptr) return nullptr;
                for (size_t index = 0; index < stmt->as.block.workflow_choice_arm_count; ++index) {
                    const ASTWorkflowChoiceArm& source = stmt->as.block.workflow_choice_arms[index];
                    ASTWorkflowChoiceArm& target = clone->as.block.workflow_choice_arms[index];
                    target.condition = ast_clone_expr_impl(arena, source.condition, flags);
                    target.body = ast_clone_stmt_impl(arena, source.body, flags);
                    target.is_else = source.is_else;
                }
            }
            clone->as.block.end_line = stmt->as.block.end_line;
            clone->as.block.inner_comment_count = stmt->as.block.inner_comment_count;
            clone->as.block.inner_comments = stmt->as.block.inner_comments;

            if (stmt->as.block.count > 0 && stmt->as.block.statements != nullptr) {
                clone->as.block.statements = static_cast<ASTStmt**>(
                    arena_alloc(arena, sizeof(ASTStmt*) * stmt->as.block.count));
                if (clone->as.block.statements != nullptr) {
                    for (size_t i = 0; i < stmt->as.block.count; i++) {
                        clone->as.block.statements[i] =
                            ast_clone_stmt_impl(arena, stmt->as.block.statements[i], flags);
                    }
                }
            } else {
                clone->as.block.statements = nullptr;
            }
            break;
        }

        case STMT_IF:
            clone->as.if_stmt.condition = ast_clone_expr_impl(arena, stmt->as.if_stmt.condition, flags);
            clone->as.if_stmt.then_branch =
                ast_clone_stmt_impl(arena, stmt->as.if_stmt.then_branch, flags);
            clone->as.if_stmt.else_branch =
                ast_clone_stmt_impl(arena, stmt->as.if_stmt.else_branch, flags);
            clone->as.if_stmt.checked_binding = nullptr;
            break;

        case STMT_WHILE:
            clone->as.while_stmt.condition =
                ast_clone_expr_impl(arena, stmt->as.while_stmt.condition, flags);
            clone->as.while_stmt.body = ast_clone_stmt_impl(arena, stmt->as.while_stmt.body, flags);
            break;

        case STMT_FOR:
            clone->as.for_stmt.init = ast_clone_stmt_impl(arena, stmt->as.for_stmt.init, flags);
            clone->as.for_stmt.condition =
                ast_clone_expr_impl(arena, stmt->as.for_stmt.condition, flags);
            clone->as.for_stmt.increment =
                ast_clone_expr_impl(arena, stmt->as.for_stmt.increment, flags);
            clone->as.for_stmt.body = ast_clone_stmt_impl(arena, stmt->as.for_stmt.body, flags);
            break;

        case STMT_FOR_IN:
            clone->as.for_in.pattern =
                ast_clone_pattern(arena, stmt->as.for_in.pattern, flags);
            clone->as.for_in.iterable =
                ast_clone_expr_impl(arena, stmt->as.for_in.iterable, flags);
            clone->as.for_in.range_end =
                ast_clone_expr_impl(arena, stmt->as.for_in.range_end, flags);
            clone->as.for_in.range_inclusive = stmt->as.for_in.range_inclusive;
            clone->as.for_in.body = ast_clone_stmt_impl(arena, stmt->as.for_in.body, flags);
            break;

        case STMT_RETURN:
            clone->as.return_stmt.value = ast_clone_expr_impl(arena, stmt->as.return_stmt.value, flags);
            clone->as.return_stmt.is_workflow_output = stmt->as.return_stmt.is_workflow_output;
            clone->as.return_stmt.workflow_output_name = stmt->as.return_stmt.workflow_output_name;
            clone->as.return_stmt.workflow_output_name_length =
                stmt->as.return_stmt.workflow_output_name_length;
            clone->as.return_stmt.is_workflow_publish = stmt->as.return_stmt.is_workflow_publish;
            clone->as.return_stmt.workflow_publish_name = stmt->as.return_stmt.workflow_publish_name;
            clone->as.return_stmt.workflow_publish_name_length =
                stmt->as.return_stmt.workflow_publish_name_length;
            clone->as.return_stmt.is_workflow_artifact = stmt->as.return_stmt.is_workflow_artifact;
            clone->as.return_stmt.workflow_artifact_name = stmt->as.return_stmt.workflow_artifact_name;
            clone->as.return_stmt.workflow_artifact_name_length =
                stmt->as.return_stmt.workflow_artifact_name_length;
            break;

        case STMT_THROW:
            clone->as.throw_stmt.value = ast_clone_expr_impl(arena, stmt->as.throw_stmt.value, flags);
            break;

        case STMT_DEFER:
            clone->as.defer_stmt.stmt = ast_clone_stmt_impl(arena, stmt->as.defer_stmt.stmt, flags);
            break;

        case STMT_COMPTIME:
            clone->as.comptime.body = ast_clone_stmt_impl(arena, stmt->as.comptime.body, flags);
            break;

        case STMT_DECL:
            clone->as.decl_stmt.decl = ast_clone_decl_impl(arena, stmt->as.decl_stmt.decl, flags);
            break;

        case STMT_TRY:
            clone->as.try_catch.try_body =
                ast_clone_stmt_impl(arena, stmt->as.try_catch.try_body, flags);
            clone->as.try_catch.catch_count = stmt->as.try_catch.catch_count;
            if (stmt->as.try_catch.catch_count > 0 && stmt->as.try_catch.catch_clauses) {
                clone->as.try_catch.catch_clauses = static_cast<ASTCatchClause*>(arena_alloc(
                    arena, stmt->as.try_catch.catch_count * sizeof(ASTCatchClause)));
                if (!clone->as.try_catch.catch_clauses) return nullptr;
                for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                    const ASTCatchClause& source = stmt->as.try_catch.catch_clauses[i];
                    ASTCatchClause& target = clone->as.try_catch.catch_clauses[i];
                    memset(&target, 0, sizeof(ASTCatchClause));
                    target.var_name = ast_clone_string_impl(
                        arena, source.var_name, source.var_name_length, flags);
                    target.var_name_length = source.var_name_length;
                    target.type_name = ast_clone_string_impl(
                        arena, source.type_name, source.type_name_length, flags);
                    target.type_name_length = source.type_name_length;
                    target.type_expr = ast_clone_type_expr(arena, source.type_expr, flags);
                    target.body = ast_clone_stmt_impl(arena, source.body, flags);
                }
            }
            clone->as.try_catch.finally_body =
                ast_clone_stmt_impl(arena, stmt->as.try_catch.finally_body, flags);
            break;

        case STMT_BREAK:
        case STMT_CONTINUE:
        case STMT_EMPTY:
            // No data to clone
            break;
    }

    return clone;
}

// ============================================================================
// Declaration Cloning
// ============================================================================

static VJImportDecl* clone_import_decl(Arena* arena, const VJImportDecl* source,
                                       ASTCloneFlags flags) {
    if (!source) return nullptr;
    VJImportDecl* target = static_cast<VJImportDecl*>(
        arena_alloc(arena, sizeof(VJImportDecl)));
    if (!target) return nullptr;
    memset(target, 0, sizeof(VJImportDecl));
    target->kind = source->kind;
    target->module_path = ast_clone_string_impl(
        arena, source->module_path, source->module_path_length, flags);
    target->module_path_length = source->module_path_length;
    target->namespace_alias = ast_clone_string_impl(
        arena, source->namespace_alias, source->namespace_alias_length, flags);
    target->namespace_alias_length = source->namespace_alias_length;
    target->location = clone_location(ParserTokenLocation::from_legacy(source->location), flags).to_legacy();
    target->specifier_count = source->specifier_count;
    if (source->specifier_count > 0 && source->specifiers) {
        target->specifiers = static_cast<VJImportSpecifier*>(
            arena_alloc(arena, source->specifier_count * sizeof(VJImportSpecifier)));
        if (!target->specifiers) return nullptr;
        for (size_t i = 0; i < source->specifier_count; i++) {
            target->specifiers[i].name = ast_clone_string_impl(
                arena, source->specifiers[i].name, source->specifiers[i].name_length, flags);
            target->specifiers[i].name_length = source->specifiers[i].name_length;
            target->specifiers[i].alias = ast_clone_string_impl(
                arena, source->specifiers[i].alias, source->specifiers[i].alias_length, flags);
            target->specifiers[i].alias_length = source->specifiers[i].alias_length;
        }
    }
    return target;
}

static VJExportDecl* clone_export_decl(Arena* arena, const VJExportDecl* source,
                                       ASTCloneFlags flags) {
    if (!source) return nullptr;
    VJExportDecl* target = static_cast<VJExportDecl*>(
        arena_alloc(arena, sizeof(VJExportDecl)));
    if (!target) return nullptr;
    memset(target, 0, sizeof(VJExportDecl));
    target->kind = source->kind;
    target->location = clone_location(ParserTokenLocation::from_legacy(source->location), flags).to_legacy();
    switch (source->kind) {
        case EXPORT_NAMED:
            target->as.named.specifier_count = source->as.named.specifier_count;
            target->as.named.from_module = ast_clone_string_impl(
                arena, source->as.named.from_module, source->as.named.from_module_length, flags);
            target->as.named.from_module_length = source->as.named.from_module_length;
            if (source->as.named.specifier_count > 0 && source->as.named.specifiers) {
                target->as.named.specifiers = static_cast<VJExportSpecifier*>(arena_alloc(
                    arena, source->as.named.specifier_count * sizeof(VJExportSpecifier)));
                if (!target->as.named.specifiers) return nullptr;
                for (size_t i = 0; i < source->as.named.specifier_count; i++) {
                    target->as.named.specifiers[i].name = ast_clone_string_impl(
                        arena, source->as.named.specifiers[i].name,
                        source->as.named.specifiers[i].name_length, flags);
                    target->as.named.specifiers[i].name_length =
                        source->as.named.specifiers[i].name_length;
                    target->as.named.specifiers[i].alias = ast_clone_string_impl(
                        arena, source->as.named.specifiers[i].alias,
                        source->as.named.specifiers[i].alias_length, flags);
                    target->as.named.specifiers[i].alias_length =
                        source->as.named.specifiers[i].alias_length;
                }
            }
            break;
        case EXPORT_DECLARATION:
            target->as.decl.declaration =
                ast_clone_decl_impl(arena, source->as.decl.declaration, flags);
            break;
        case EXPORT_ALL:
        case EXPORT_ALL_AS:
            target->as.reexport.from_module = ast_clone_string_impl(
                arena, source->as.reexport.from_module,
                source->as.reexport.from_module_length, flags);
            target->as.reexport.from_module_length = source->as.reexport.from_module_length;
            target->as.reexport.alias = ast_clone_string_impl(
                arena, source->as.reexport.alias, source->as.reexport.alias_length, flags);
            target->as.reexport.alias_length = source->as.reexport.alias_length;
            break;
    }
    return target;
}

static void clone_decl_variable(ASTDecl* clone, Arena* arena, const ASTDecl* decl,
                                ASTCloneFlags flags) {
    clone->as.var.name =
        ast_clone_string_impl(arena, decl->as.var.name, decl->as.var.name_length, flags);
    clone->as.var.name_length = decl->as.var.name_length;
    clone->as.var.initializer = ast_clone_expr_impl(arena, decl->as.var.initializer, flags);
    clone->as.var.checked_binding = nullptr;
    clone->as.var.is_workflow_input = decl->as.var.is_workflow_input;
    clone->as.var.is_mutable = decl->as.var.is_mutable;
    clone->as.var.binding_kind = decl->as.var.binding_kind;
    clone->as.var.type_name = ast_clone_string_impl(
        arena, decl->as.var.type_name, decl->as.var.type_name_length, flags);
    clone->as.var.type_name_length = decl->as.var.type_name_length;
    clone->as.var.type_expr = ast_clone_type_expr(arena, decl->as.var.type_expr, flags);
}

static void clone_decl_function(ASTDecl* clone, Arena* arena, const ASTDecl* decl,
                                ASTCloneFlags flags) {
    clone->as.func.checked_formals = nullptr;
    clone->as.func.checked_formal_count = 0;
    clone->as.func.checked_formals_published = false;
    clone->as.func.name =
        ast_clone_string_impl(arena, decl->as.func.name, decl->as.func.name_length, flags);
    clone->as.func.name_length = decl->as.func.name_length;
    clone->as.func.type_params = ast_clone_type_params(
        arena, decl->as.func.type_params, decl->as.func.type_param_count, flags);
    clone->as.func.type_param_count = decl->as.func.type_param_count;
    clone->as.func.params =
        ast_clone_params_impl(arena, decl->as.func.params, decl->as.func.param_count, flags);
    clone->as.func.param_count = decl->as.func.param_count;
    clone->as.func.body = ast_clone_stmt_impl(arena, decl->as.func.body, flags);
    clone->as.func.return_type = ast_clone_string_impl(
        arena, decl->as.func.return_type, decl->as.func.return_type_length, flags);
    clone->as.func.return_type_length = decl->as.func.return_type_length;
    clone->as.func.return_type_expr =
        ast_clone_type_expr(arena, decl->as.func.return_type_expr, flags);
    clone->as.func.is_variadic = decl->as.func.is_variadic;
    clone->as.func.is_operator = decl->as.func.is_operator;
    clone->as.func.is_exported = decl->as.func.is_exported;
    clone->as.func.is_async = decl->as.func.is_async;
    clone->as.func.was_async = decl->as.func.was_async;
    clone->as.func.is_async_wrapper = decl->as.func.is_async_wrapper;
    clone->as.func.is_activity = decl->as.func.is_activity;
    clone->as.func.activity_effect = ast_clone_string_impl(
        arena, decl->as.func.activity_effect, decl->as.func.activity_effect_length, flags);
    clone->as.func.activity_effect_length = decl->as.func.activity_effect_length;
    clone->as.func.operator_token = decl->as.func.operator_token;
    clone->as.func.original_keyword = ast_clone_string_impl(
        arena, decl->as.func.original_keyword, decl->as.func.original_keyword_length, flags);
    clone->as.func.original_keyword_length = decl->as.func.original_keyword_length;
}

static bool clone_decl_simple(ASTDecl* clone, Arena* arena, const ASTDecl* decl,
                              ASTCloneFlags flags) {
    switch (decl->type) {
        case DECL_MACRO:
            clone->as.macro.name = ast_clone_string_impl(
                arena, decl->as.macro.name, decl->as.macro.name_length, flags);
            clone->as.macro.name_length = decl->as.macro.name_length;
            clone->as.macro.params = ast_clone_params_impl(
                arena, decl->as.macro.params, decl->as.macro.param_count, flags);
            clone->as.macro.param_count = decl->as.macro.param_count;
            clone->as.macro.body = ast_clone_stmt_impl(arena, decl->as.macro.body, flags);
            break;
        case DECL_TYPE_ALIAS:
            clone->as.type_alias.name = ast_clone_string_impl(
                arena, decl->as.type_alias.name, decl->as.type_alias.name_length, flags);
            clone->as.type_alias.name_length = decl->as.type_alias.name_length;
            clone->as.type_alias.type_params = ast_clone_type_params(
                arena, decl->as.type_alias.type_params,
                decl->as.type_alias.type_param_count, flags);
            clone->as.type_alias.type_param_count = decl->as.type_alias.type_param_count;
            clone->as.type_alias.aliased_type =
                ast_clone_type_expr(arena, decl->as.type_alias.aliased_type, flags);
            break;
        case DECL_MODULE:
            clone->as.module.name = ast_clone_string_impl(
                arena, decl->as.module.name, decl->as.module.name_length, flags);
            clone->as.module.name_length = decl->as.module.name_length;
            clone->as.module.decl_count = decl->as.module.decl_count;
            if (decl->as.module.decl_count > 0 && decl->as.module.declarations) {
                clone->as.module.declarations = static_cast<ASTDecl**>(arena_alloc(
                    arena, decl->as.module.decl_count * sizeof(ASTDecl*)));
                if (!clone->as.module.declarations) return false;
                for (size_t i = 0; i < decl->as.module.decl_count; i++) {
                    clone->as.module.declarations[i] =
                        ast_clone_decl_impl(arena, decl->as.module.declarations[i], flags);
                }
            }
            break;
        case DECL_DESTRUCTURE:
            clone->as.destruct.pattern =
                ast_clone_pattern(arena, decl->as.destruct.pattern, flags);
            clone->as.destruct.initializer =
                ast_clone_expr_impl(arena, decl->as.destruct.initializer, flags);
            clone->as.destruct.is_mutable = decl->as.destruct.is_mutable;
            clone->as.destruct.binding_kind = decl->as.destruct.binding_kind;
            break;
        default:
            break;
    }
    return true;
}

static bool clone_decl_struct(ASTDecl* clone, Arena* arena, const ASTDecl* decl,
                              ASTCloneFlags flags) {
    const ASTStructDecl& source = decl->as.struct_decl;
    ASTStructDecl& target = clone->as.struct_decl;
    target.name = ast_clone_string_impl(arena, source.name, source.name_length, flags);
    target.name_length = source.name_length;
    target.type_params =
        ast_clone_type_params(arena, source.type_params, source.type_param_count, flags);
    target.type_param_count = source.type_param_count;
    target.field_count = source.field_count;
    if (source.field_count > 0 && source.fields) {
        target.fields = static_cast<ASTStructFieldDecl*>(
            arena_alloc(arena, source.field_count * sizeof(ASTStructFieldDecl)));
        if (!target.fields) return false;
        for (size_t i = 0; i < source.field_count; i++) {
            const ASTStructFieldDecl& source_field = source.fields[i];
            ASTStructFieldDecl& target_field = target.fields[i];
            memset(&target_field, 0, sizeof(ASTStructFieldDecl));
            target_field.name = ast_clone_string_impl(
                arena, source_field.name, source_field.name_length, flags);
            target_field.name_length = source_field.name_length;
            target_field.type_name = ast_clone_string_impl(
                arena, source_field.type_name, source_field.type_name_length, flags);
            target_field.type_name_length = source_field.type_name_length;
            target_field.type_expr = ast_clone_type_expr(arena, source_field.type_expr, flags);
            target_field.default_value = ast_clone_expr_impl(arena, source_field.default_value, flags);
            target_field.is_public = source_field.is_public;
            target_field.is_readonly = source_field.is_readonly;
            target_field.location = source_field.location;
        }
    }
    target.body_end_line = source.body_end_line;
    target.inner_comments = nullptr;
    target.inner_comment_count = 0;
    target.method_count = source.method_count;
    if (source.method_count > 0 && source.methods) {
        target.methods = static_cast<ASTDecl**>(
            arena_alloc(arena, source.method_count * sizeof(ASTDecl*)));
        if (!target.methods) return false;
        for (size_t i = 0; i < source.method_count; i++) {
            target.methods[i] = ast_clone_decl_impl(arena, source.methods[i], flags);
        }
    }
    target.accessor_count = source.accessor_count;
    if (source.accessor_count > 0 && source.accessors) {
        target.accessors = static_cast<ASTPropertyAccessor*>(
            arena_alloc(arena, source.accessor_count * sizeof(ASTPropertyAccessor)));
        if (!target.accessors) return false;
        for (size_t i = 0; i < source.accessor_count; i++) {
            const ASTPropertyAccessor& source_accessor = source.accessors[i];
            ASTPropertyAccessor& target_accessor = target.accessors[i];
            memset(&target_accessor, 0, sizeof(ASTPropertyAccessor));
            target_accessor.name = ast_clone_string_impl(
                arena, source_accessor.name, source_accessor.name_length, flags);
            target_accessor.name_length = source_accessor.name_length;
            target_accessor.is_getter = source_accessor.is_getter;
            target_accessor.param = source_accessor.param
                ? ast_clone_params_impl(arena, source_accessor.param, 1, flags)
                : nullptr;
            target_accessor.return_type =
                ast_clone_type_expr(arena, source_accessor.return_type, flags);
            target_accessor.body = ast_clone_stmt_impl(arena, source_accessor.body, flags);
        }
    }
    return true;
}

static bool clone_decl_enum(ASTDecl* clone, Arena* arena, const ASTDecl* decl,
                            ASTCloneFlags flags) {
    const ASTEnumDecl& source = decl->as.enum_decl;
    ASTEnumDecl& target = clone->as.enum_decl;
    target.name = ast_clone_string_impl(arena, source.name, source.name_length, flags);
    target.name_length = source.name_length;
    target.type_params =
        ast_clone_type_params(arena, source.type_params, source.type_param_count, flags);
    target.type_param_count = source.type_param_count;
    target.variant_count = source.variant_count;
    if (source.variant_count == 0 || !source.variants) return true;
    target.variants = static_cast<ASTEnumVariant*>(
        arena_alloc(arena, source.variant_count * sizeof(ASTEnumVariant)));
    if (!target.variants) return false;
    for (size_t i = 0; i < source.variant_count; i++) {
        const ASTEnumVariant& source_variant = source.variants[i];
        ASTEnumVariant& target_variant = target.variants[i];
        memset(&target_variant, 0, sizeof(ASTEnumVariant));
        target_variant.name = ast_clone_string_impl(
            arena, source_variant.name, source_variant.name_length, flags);
        target_variant.name_length = source_variant.name_length;
        target_variant.has_data = source_variant.has_data;
        target_variant.is_struct_variant = source_variant.is_struct_variant;
        target_variant.tuple_type_count = source_variant.tuple_type_count;
        if (source_variant.tuple_type_count > 0 && source_variant.tuple_types) {
            target_variant.tuple_types = static_cast<ASTTypeExpr**>(arena_alloc(
                arena, source_variant.tuple_type_count * sizeof(ASTTypeExpr*)));
            if (!target_variant.tuple_types) return false;
            for (size_t j = 0; j < source_variant.tuple_type_count; j++) {
                target_variant.tuple_types[j] = ast_clone_type_expr(
                    arena, source_variant.tuple_types[j], flags);
            }
        }
        target_variant.field_count = source_variant.field_count;
        if (source_variant.field_count > 0 && source_variant.fields) {
            target_variant.fields = static_cast<ASTStructFieldDecl*>(arena_alloc(
                arena, source_variant.field_count * sizeof(ASTStructFieldDecl)));
            if (!target_variant.fields) return false;
            for (size_t j = 0; j < source_variant.field_count; j++) {
                const ASTStructFieldDecl& source_field = source_variant.fields[j];
                ASTStructFieldDecl& target_field = target_variant.fields[j];
                memset(&target_field, 0, sizeof(ASTStructFieldDecl));
                target_field.name = ast_clone_string_impl(
                    arena, source_field.name, source_field.name_length, flags);
                target_field.name_length = source_field.name_length;
                target_field.type_name = ast_clone_string_impl(
                    arena, source_field.type_name, source_field.type_name_length, flags);
                target_field.type_name_length = source_field.type_name_length;
                target_field.type_expr = ast_clone_type_expr(arena, source_field.type_expr, flags);
                target_field.default_value =
                    ast_clone_expr_impl(arena, source_field.default_value, flags);
                target_field.is_public = source_field.is_public;
            }
        }
    }
    return true;
}

static bool clone_decl_interface(ASTDecl* clone, Arena* arena, const ASTDecl* decl,
                                 ASTCloneFlags flags) {
    const ASTInterfaceDecl& source = decl->as.interface_decl;
    ASTInterfaceDecl& target = clone->as.interface_decl;
    target.name = ast_clone_string_impl(arena, source.name, source.name_length, flags);
    target.name_length = source.name_length;
    target.type_params =
        ast_clone_type_params(arena, source.type_params, source.type_param_count, flags);
    target.type_param_count = source.type_param_count;
    target.base_count = source.base_count;
    if (source.base_count > 0 && source.base_interfaces) {
        target.base_interfaces = static_cast<ASTTypeExpr**>(
            arena_alloc(arena, source.base_count * sizeof(ASTTypeExpr*)));
        if (!target.base_interfaces) return false;
        for (size_t i = 0; i < source.base_count; i++) {
            target.base_interfaces[i] =
                ast_clone_type_expr(arena, source.base_interfaces[i], flags);
        }
    }
    target.method_count = source.method_count;
    if (source.method_count > 0 && source.methods) {
        target.methods = static_cast<ASTInterfaceMethod*>(
            arena_alloc(arena, source.method_count * sizeof(ASTInterfaceMethod)));
        if (!target.methods) return false;
        for (size_t i = 0; i < source.method_count; i++) {
            const ASTInterfaceMethod& source_method = source.methods[i];
            ASTInterfaceMethod& target_method = target.methods[i];
            memset(&target_method, 0, sizeof(ASTInterfaceMethod));
            target_method.name = ast_clone_string_impl(
                arena, source_method.name, source_method.name_length, flags);
            target_method.name_length = source_method.name_length;
            target_method.params = ast_clone_params_impl(
                arena, source_method.params, source_method.param_count, flags);
            target_method.param_count = source_method.param_count;
            target_method.return_type =
                ast_clone_type_expr(arena, source_method.return_type, flags);
            target_method.is_static = source_method.is_static;
        }
    }
    target.field_count = source.field_count;
    if (source.field_count > 0 && source.fields) {
        target.fields = static_cast<ASTInterfaceField*>(
            arena_alloc(arena, source.field_count * sizeof(ASTInterfaceField)));
        if (!target.fields) return false;
        for (size_t i = 0; i < source.field_count; i++) {
            const ASTInterfaceField& source_field = source.fields[i];
            ASTInterfaceField& target_field = target.fields[i];
            target_field.name = ast_clone_string_impl(
                arena, source_field.name, source_field.name_length, flags);
            target_field.name_length = source_field.name_length;
            target_field.type = ast_clone_type_expr(arena, source_field.type, flags);
            target_field.is_readonly = source_field.is_readonly;
        }
    }
    return true;
}

static bool clone_decl_impl(ASTDecl* clone, Arena* arena, const ASTDecl* decl,
                            ASTCloneFlags flags) {
    const ASTImplDecl& source = decl->as.impl;
    ASTImplDecl& target = clone->as.impl;
    target.type_name = ast_clone_string_impl(arena, source.type_name, source.type_name_length, flags);
    target.type_name_length = source.type_name_length;
    target.type_params =
        ast_clone_type_params(arena, source.type_params, source.type_param_count, flags);
    target.type_param_count = source.type_param_count;
    target.target_type = ast_clone_type_expr(arena, source.target_type, flags);
    target.interface_name = ast_clone_string_impl(
        arena, source.interface_name, source.interface_name_length, flags);
    target.interface_name_length = source.interface_name_length;
    target.interface_type = ast_clone_type_expr(arena, source.interface_type, flags);
    target.method_count = source.method_count;
    if (source.method_count > 0 && source.methods) {
        target.methods = static_cast<ASTDecl**>(
            arena_alloc(arena, source.method_count * sizeof(ASTDecl*)));
        if (!target.methods) return false;
        for (size_t i = 0; i < source.method_count; i++) {
            target.methods[i] = ast_clone_decl_impl(arena, source.methods[i], flags);
        }
    }
    return true;
}

ASTDecl* ast_clone_decl_impl(Arena* arena, const ASTDecl* decl, ASTCloneFlags flags) {
    if (decl == nullptr || arena == nullptr) {
        return nullptr;
    }

    ASTDecl* clone = static_cast<ASTDecl*>(arena_alloc(arena, sizeof(ASTDecl)));
    if (clone == nullptr) {
        return nullptr;
    }

    memset(clone, 0, sizeof(ASTDecl));
    clone->type = decl->type;
    clone->location = clone_location(ParserTokenLocation::from_legacy(decl->location), flags).to_legacy();
    clone->end_location = clone_location(ParserTokenLocation::from_legacy(decl->end_location), flags).to_legacy();
    clone->comments = clone_comment_trivia(arena, decl->comments, flags);
    clone->visibility.level = decl->visibility.level;
    clone->visibility.module_path =
        ast_clone_string_impl(arena, decl->visibility.module_path,
                         decl->visibility.module_path_length, flags);
    clone->visibility.module_path_length = decl->visibility.module_path_length;

    switch (decl->type) {
        case DECL_VARIABLE:
            clone_decl_variable(clone, arena, decl, flags);
            break;

        case DECL_FUNCTION:
            clone_decl_function(clone, arena, decl, flags);
            break;

        case DECL_STRUCT:
            if (!clone_decl_struct(clone, arena, decl, flags)) return nullptr;
            break;

        case DECL_ENUM:
            if (!clone_decl_enum(clone, arena, decl, flags)) return nullptr;
            break;

        case DECL_INTERFACE:
            if (!clone_decl_interface(clone, arena, decl, flags)) return nullptr;
            break;

        case DECL_IMPL:
            if (!clone_decl_impl(clone, arena, decl, flags)) return nullptr;
            break;

        case DECL_MACRO:
        case DECL_TYPE_ALIAS:
        case DECL_MODULE:
        case DECL_DESTRUCTURE:
            if (!clone_decl_simple(clone, arena, decl, flags)) return nullptr;
            break;

        case DECL_IMPORT:
            clone->as.import = clone_import_decl(arena, decl->as.import, flags);
            break;

        case DECL_EXPORT:
            clone->as.export_decl = clone_export_decl(arena, decl->as.export_decl, flags);
            break;

        default:
            break;
    }

    return clone;
}

// ============================================================================
// Program Cloning
// ============================================================================

ASTProgram* ast_clone_program_impl(Arena* arena, const ASTProgram* program, ASTCloneFlags flags) {
    if (program == nullptr || arena == nullptr) {
        return nullptr;
    }

    ASTProgram* clone = ast_program_create(arena);
    if (clone == nullptr) {
        return nullptr;
    }

    clone->module_comments = clone_comment_trivia(arena, program->module_comments, flags);

    // Clone declarations
    if (program->decl_count > 0 && program->declarations != nullptr) {
        clone->declarations =
            static_cast<ASTDecl**>(arena_alloc(arena, sizeof(ASTDecl*) * program->decl_count));
        if (clone->declarations != nullptr) {
            clone->decl_count = program->decl_count;
            for (size_t i = 0; i < program->decl_count; i++) {
                clone->declarations[i] = ast_clone_decl_impl(arena, program->declarations[i], flags);
            }
        }
    }

    // Clone statements
    if (program->stmt_count > 0 && program->statements != nullptr) {
        clone->statements =
            static_cast<ASTStmt**>(arena_alloc(arena, sizeof(ASTStmt*) * program->stmt_count));
        if (clone->statements != nullptr) {
            clone->stmt_count = program->stmt_count;
            for (size_t i = 0; i < program->stmt_count; i++) {
                clone->statements[i] = ast_clone_stmt_impl(arena, program->statements[i], flags);
            }
        }
    }

    return clone;
}

}  // namespace vj::parser
