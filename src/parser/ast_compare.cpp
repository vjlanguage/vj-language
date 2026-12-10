/**
 * @file ast_compare.cpp
 * @brief AST Comparison Utilities implementation for vjlanguage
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
#include "vj/parser/ast_compare_impl.hpp"
using enum ASTCompareFlags;
#include "vj/module.hpp"

#include <cstring>

using enum ASTPatternKind;
using enum ASTTypeExprKind;

namespace vj::parser {


// ============================================================================
// Internal Helper Macros
// ============================================================================

#define RETURN_DIFF(reason, a, b, d) \
    return ast_compare_result_diff_impl((reason), (a), (b), (d))

#define CHECK_EXPR(a, b, flags, depth) \
    do { \
        ASTCompareResult _r = ast_expr_compare_internal((a), (b), (flags), (depth)); \
        if (!_r.equal) return _r; \
    } while (0)

#define CHECK_STMT(a, b, flags, depth) \
    do { \
        ASTCompareResult _r = ast_stmt_compare_internal((a), (b), (flags), (depth)); \
        if (!_r.equal) return _r; \
    } while (0)

#define CHECK_DECL(a, b, flags, depth) \
    do { \
        ASTCompareResult _r = ast_decl_compare_internal((a), (b), (flags), (depth)); \
        if (!_r.equal) return _r; \
    } while (0)

#define CHECK_TYPE(a, b, flags, depth) \
    do { \
        ASTCompareResult _r = ast_type_compare_internal((a), (b), (flags), (depth)); \
        if (!_r.equal) return _r; \
    } while (0)

#define CHECK_PATTERN(a, b, flags, depth) \
    do { \
        ASTCompareResult _r = ast_pattern_compare_internal((a), (b), (flags), (depth)); \
        if (!_r.equal) return _r; \
    } while (0)

// ============================================================================
// Forward Declarations
// ============================================================================

static ASTCompareResult ast_expr_compare_internal(
    const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags, size_t depth);
static ASTCompareResult ast_stmt_compare_internal(
    const ASTStmt* a, const ASTStmt* b, ASTCompareFlags flags, size_t depth);
static ASTCompareResult ast_decl_compare_internal(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth);
static ASTCompareResult ast_type_compare_internal(
    const ASTTypeExpr* a, const ASTTypeExpr* b, ASTCompareFlags flags, size_t depth);
static ASTCompareResult ast_pattern_compare_internal(
    const ASTPattern* a, const ASTPattern* b, ASTCompareFlags flags, size_t depth);

// ============================================================================
// Result Constructors
// ============================================================================

ASTCompareResult ast_compare_result_equal_impl(void) {
    return ASTCompareResult{
        .equal = true,
        .reason = nullptr,
        .node_a = nullptr,
        .node_b = nullptr,
        .depth = 0
    };
}

ASTCompareResult ast_compare_result_diff_impl(
    const char* reason,
    const void* node_a,
    const void* node_b,
    size_t depth
) {
    return ASTCompareResult{
        .equal = false,
        .reason = reason,
        .node_a = node_a,
        .node_b = node_b,
        .depth = depth
    };
}

// ============================================================================
// Location Comparison
// ============================================================================

bool ast_location_equal_impl(ParserTokenLocation a, ParserTokenLocation b) {
    return a.line == b.line &&
           a.column == b.column &&
           a.offset == b.offset;
}

// ============================================================================
// String Comparison Helper
// ============================================================================

static bool str_equal(const char* a, size_t len_a, const char* b, size_t len_b) {
    if (a == nullptr && b == nullptr) return true;
    if (a == nullptr || b == nullptr) return false;
    if (len_a != len_b) return false;
    return memcmp(a, b, len_a) == 0;
}

static bool comments_equal(const CommentTrivia& a, const CommentTrivia& b) {
    if (a.leading_count != b.leading_count || a.trailing_count != b.trailing_count) return false;
    for (size_t i = 0; i < a.leading_count; i++) {
        if (!str_equal(a.leading[i].text, a.leading[i].length,
                       b.leading[i].text, b.leading[i].length) ||
            a.leading[i].is_line_comment != b.leading[i].is_line_comment ||
            a.leading[i].line != b.leading[i].line) return false;
    }
    for (size_t i = 0; i < a.trailing_count; i++) {
        if (!str_equal(a.trailing[i].text, a.trailing[i].length,
                       b.trailing[i].text, b.trailing[i].length) ||
            a.trailing[i].is_line_comment != b.trailing[i].is_line_comment ||
            a.trailing[i].line != b.trailing[i].line) return false;
    }
    return true;
}

static ASTCompareResult ast_function_type_compare(const ASTTypeExpr* a, const ASTTypeExpr* b,
                                                  ASTCompareFlags flags, size_t depth) {
    if (a->as.function.param_count != b->as.function.param_count ||
        a->as.function.is_variadic != b->as.function.is_variadic) {
        RETURN_DIFF("function type signature mismatch", a, b, depth);
    }
    for (size_t i = 0; i < a->as.function.param_count; i++) {
        if (!str_equal(a->as.function.param_names ? a->as.function.param_names[i] : nullptr,
                       a->as.function.param_names ? a->as.function.param_name_lengths[i] : 0,
                       b->as.function.param_names ? b->as.function.param_names[i] : nullptr,
                       b->as.function.param_names ? b->as.function.param_name_lengths[i] : 0)) {
            RETURN_DIFF("function type parameter name mismatch", a, b, depth);
        }
        CHECK_TYPE(a->as.function.param_types[i], b->as.function.param_types[i], flags, depth + 1);
    }
    CHECK_TYPE(a->as.function.return_type, b->as.function.return_type, flags, depth + 1);
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_type_compare_internal(
    const ASTTypeExpr* a, const ASTTypeExpr* b, ASTCompareFlags flags, size_t depth) {
    if (a == nullptr && b == nullptr) return ast_compare_result_equal_impl();
    if (a == nullptr) RETURN_DIFF("first type expression is nullptr", a, b, depth);
    if (b == nullptr) RETURN_DIFF("second type expression is nullptr", a, b, depth);
    if (a->kind != b->kind) RETURN_DIFF("type expression kind mismatch", a, b, depth);

    switch (a->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            if (!str_equal(a->as.named.name, a->as.named.length,
                           b->as.named.name, b->as.named.length)) {
                RETURN_DIFF("type name mismatch", a, b, depth);
            }
            break;
        case AST_TYPE_APPLIED:
            CHECK_TYPE(a->as.applied.base, b->as.applied.base, flags, depth + 1);
            if (a->as.applied.arg_count != b->as.applied.arg_count) {
                RETURN_DIFF("generic type argument count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.applied.arg_count; i++) {
                CHECK_TYPE(a->as.applied.type_args[i], b->as.applied.type_args[i], flags,
                           depth + 1);
            }
            break;
        case AST_TYPE_ARRAY:
            if (a->as.array.size != b->as.array.size) {
                RETURN_DIFF("array type size mismatch", a, b, depth);
            }
            CHECK_TYPE(a->as.array.element_type, b->as.array.element_type, flags, depth + 1);
            break;
        case AST_TYPE_FUNCTION:
            return ast_function_type_compare(a, b, flags, depth);
        case AST_TYPE_NULLABLE:
            CHECK_TYPE(a->as.nullable.inner, b->as.nullable.inner, flags, depth + 1);
            break;
        case AST_TYPE_UNION:
            if (a->as.union_type.member_count != b->as.union_type.member_count) {
                RETURN_DIFF("union type member count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.union_type.member_count; i++) {
                CHECK_TYPE(a->as.union_type.members[i], b->as.union_type.members[i], flags,
                           depth + 1);
            }
            break;
        case AST_TYPE_POINTER:
        case AST_TYPE_REFERENCE:
            CHECK_TYPE(a->as.pointer.pointee, b->as.pointer.pointee, flags, depth + 1);
            break;
        default:
            RETURN_DIFF("unknown type expression kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static bool type_params_equal(const ASTTypeParam* a, size_t a_count,
                              const ASTTypeParam* b, size_t b_count,
                              ASTCompareFlags flags) {
    if (a_count != b_count) return false;
    if (a_count == 0) return true;
    if (!a || !b) return false;
    for (size_t i = 0; i < a_count; i++) {
        if (!str_equal(a[i].name, a[i].name_length, b[i].name, b[i].name_length) ||
            !ast_type_compare_internal(a[i].constraint, b[i].constraint, flags, 0).equal ||
            !ast_type_compare_internal(a[i].default_type, b[i].default_type, flags, 0).equal) {
            return false;
        }
    }
    return true;
}

static bool struct_fields_equal(const ASTStructFieldDecl* a, size_t a_count,
                                const ASTStructFieldDecl* b, size_t b_count,
                                ASTCompareFlags flags) {
    if (a_count != b_count) return false;
    if (a_count == 0) return true;
    if (!a || !b) return false;
    for (size_t i = 0; i < a_count; i++) {
        if (!str_equal(a[i].name, a[i].name_length, b[i].name, b[i].name_length) ||
            a[i].is_public != b[i].is_public || a[i].is_readonly != b[i].is_readonly ||
            ((!ast_compare_flag_set(flags, AST_CMP_IGNORE_TYPES)) &&
             (!str_equal(a[i].type_name, a[i].type_name_length, b[i].type_name,
                         b[i].type_name_length) ||
              !ast_type_compare_internal(a[i].type_expr, b[i].type_expr, flags, 0).equal)) ||
            !ast_expr_compare_internal(a[i].default_value, b[i].default_value, flags, 0).equal) {
            return false;
        }
    }
    return true;
}

static ASTCompareResult ast_pattern_compare_struct(const ASTPattern* a, const ASTPattern* b,
                                                    ASTCompareFlags flags, size_t depth) {
    if (!str_equal(a->as.struct_pattern.type_name, a->as.struct_pattern.type_name_length,
                   b->as.struct_pattern.type_name, b->as.struct_pattern.type_name_length)) {
        RETURN_DIFF("struct pattern type mismatch", a, b, depth);
    }
    if (a->as.struct_pattern.field_count != b->as.struct_pattern.field_count) {
        RETURN_DIFF("struct pattern field count mismatch", a, b, depth);
    }
    for (size_t i = 0; i < a->as.struct_pattern.field_count; i++) {
        const ASTPatternField* af = &a->as.struct_pattern.fields[i];
        const ASTPatternField* bf = &b->as.struct_pattern.fields[i];
        if (!str_equal(af->name, af->name_length, bf->name, bf->name_length)) {
            RETURN_DIFF("struct pattern field name mismatch", a, b, depth);
        }
        CHECK_PATTERN(af->pattern, bf->pattern, flags, depth + 1);
    }
    CHECK_PATTERN(a->as.struct_pattern.rest, b->as.struct_pattern.rest, flags, depth + 1);
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_pattern_compare_kind(const ASTPattern* a, const ASTPattern* b,
                                                  ASTCompareFlags flags, size_t depth) {
    switch (a->kind) {
        case PATTERN_WILDCARD:
            break;
        case PATTERN_LITERAL:
            CHECK_EXPR(a->as.literal.value, b->as.literal.value, flags, depth + 1);
            break;
        case PATTERN_IDENTIFIER:
            if (!str_equal(a->as.identifier.name, a->as.identifier.name_length,
                           b->as.identifier.name, b->as.identifier.name_length)) {
                RETURN_DIFF("pattern binding name mismatch", a, b, depth);
            }
            if (a->as.identifier.is_mutable != b->as.identifier.is_mutable) {
                RETURN_DIFF("pattern binding mutability mismatch", a, b, depth);
            }
            break;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            if (a->as.array.element_count != b->as.array.element_count) {
                RETURN_DIFF("pattern element count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.array.element_count; i++) {
                CHECK_PATTERN(a->as.array.elements[i], b->as.array.elements[i], flags, depth + 1);
            }
            CHECK_PATTERN(a->as.array.rest, b->as.array.rest, flags, depth + 1);
            break;
        case PATTERN_STRUCT:
            return ast_pattern_compare_struct(a, b, flags, depth);
        case PATTERN_VARIANT:
            if (a->as.variant.is_type_pattern != b->as.variant.is_type_pattern) {
                RETURN_DIFF("pattern variant/type-pattern kind mismatch", a, b, depth);
            }
            if (!str_equal(a->as.variant.name, a->as.variant.name_length,
                           b->as.variant.name, b->as.variant.name_length)) {
                RETURN_DIFF("variant pattern name mismatch", a, b, depth);
            }
            CHECK_PATTERN(a->as.variant.inner, b->as.variant.inner, flags, depth + 1);
            break;
        case PATTERN_RANGE:
            if (a->as.range.inclusive != b->as.range.inclusive) {
                RETURN_DIFF("range pattern inclusivity mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.range.start, b->as.range.start, flags, depth + 1);
            CHECK_EXPR(a->as.range.end, b->as.range.end, flags, depth + 1);
            break;
        case PATTERN_OR:
            if (a->as.or_pattern.pattern_count != b->as.or_pattern.pattern_count) {
                RETURN_DIFF("or-pattern alternative count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.or_pattern.pattern_count; i++) {
                CHECK_PATTERN(a->as.or_pattern.patterns[i], b->as.or_pattern.patterns[i], flags,
                              depth + 1);
            }
            break;
        case PATTERN_GUARD:
            CHECK_PATTERN(a->as.guard.pattern, b->as.guard.pattern, flags, depth + 1);
            CHECK_EXPR(a->as.guard.condition, b->as.guard.condition, flags, depth + 1);
            break;
        default:
            RETURN_DIFF("unknown pattern kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_pattern_compare_internal(
    const ASTPattern* a, const ASTPattern* b, ASTCompareFlags flags, size_t depth) {
    if (a == nullptr && b == nullptr) return ast_compare_result_equal_impl();
    if (a == nullptr) RETURN_DIFF("first pattern is nullptr", a, b, depth);
    if (b == nullptr) RETURN_DIFF("second pattern is nullptr", a, b, depth);
    if (a->kind != b->kind) RETURN_DIFF("pattern kind mismatch", a, b, depth);
    if (!ast_compare_flag_set(flags, AST_CMP_IGNORE_LOCATION) &&
        !ast_location_equal_impl(ParserTokenLocation::from_legacy(a->location),
                                 ParserTokenLocation::from_legacy(b->location))) {
        RETURN_DIFF("pattern location mismatch", a, b, depth);
    }

    return ast_pattern_compare_kind(a, b, flags, depth);
}

// ============================================================================
// Parameter Comparison
// ============================================================================

bool ast_params_equal_impl(const ASTParam* a, size_t count_a,
                      const ASTParam* b, size_t count_b,
                      ASTCompareFlags flags) {
    if (count_a != count_b) return false;
    if (count_a == 0) return true;
    if (a == nullptr && b == nullptr) return true;
    if (a == nullptr || b == nullptr) return false;

    for (size_t i = 0; i < count_a; i++) {
        // Compare parameter names
        if (!str_equal(a[i].name, a[i].name_length, b[i].name, b[i].name_length)) {
            return false;
        }
        
        // Compare variadic flag
        if (a[i].is_variadic != b[i].is_variadic) {
            return false;
        }
        
        // Compare type annotations (unless ignored)
        if (!ast_compare_flag_set(flags, AST_CMP_IGNORE_TYPES)) {
            if (!str_equal(a[i].type_name, a[i].type_name_length,
                          b[i].type_name, b[i].type_name_length)) {
                return false;
            }
            ASTCompareResult const type_result =
                ast_type_compare_internal(a[i].type_expr, b[i].type_expr, flags, 0);
            if (!type_result.equal) {
                return false;
            }
        }
        ASTCompareResult const default_result =
            ast_expr_compare_internal(a[i].default_expr, b[i].default_expr, flags, 0);
        if (!default_result.equal) return false;
    }

    return true;
}

// ============================================================================
// Expression Comparison (Internal)
// ============================================================================

/**
 * @brief Unwrap grouping expressions if IGNORE_PARENS flag is set
 */
static const ASTExpr* unwrap_grouping(const ASTExpr* expr, ASTCompareFlags flags) {
    if (!ast_compare_flag_set(flags, AST_CMP_IGNORE_PARENS)) return expr;
    
    while (expr && expr->type == EXPR_GROUPING) {
        expr = expr->as.grouping.expr;
    }
    return expr;
}

static ASTCompareResult ast_expr_compare_literal_kind(
    const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case EXPR_INTEGER:
            if (a->as.integer_lit.value != b->as.integer_lit.value ||
                a->as.integer_lit.requires_unary_minus !=
                    b->as.integer_lit.requires_unary_minus) {
                RETURN_DIFF("integer value mismatch", a, b, depth);
            }
            break;
        case EXPR_FLOAT:
            if (a->as.float_lit.value != b->as.float_lit.value) {
                RETURN_DIFF("float value mismatch", a, b, depth);
            }
            break;
        case EXPR_STRING:
            if (!str_equal(a->as.string_lit.value, a->as.string_lit.length,
                           b->as.string_lit.value, b->as.string_lit.length)) {
                RETURN_DIFF("string value mismatch", a, b, depth);
            }
            break;
        case EXPR_INTERPOLATED:
            if (a->as.interpolated.is_template != b->as.interpolated.is_template) {
                RETURN_DIFF("interpolated string quote kind mismatch", a, b, depth);
            }
            if (a->as.interpolated.part_count != b->as.interpolated.part_count) {
                RETURN_DIFF("interpolated string part count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.interpolated.part_count; i++) {
                const ASTInterpPart* ap = &a->as.interpolated.parts[i];
                const ASTInterpPart* bp = &b->as.interpolated.parts[i];
                if (ap->is_literal != bp->is_literal) {
                    RETURN_DIFF("interpolated string part kind mismatch", a, b, depth);
                }
                if (ap->is_literal) {
                    if (!str_equal(ap->as.string.value, ap->as.string.length,
                                   bp->as.string.value, bp->as.string.length)) {
                        RETURN_DIFF("interpolated string literal mismatch", a, b, depth);
                    }
                } else {
                    CHECK_EXPR(ap->as.expr, bp->as.expr, flags, depth + 1);
                }
            }
            break;
        case EXPR_BOOL:
            if (a->as.bool_lit.value != b->as.bool_lit.value) {
                RETURN_DIFF("boolean value mismatch", a, b, depth);
            }
            break;
        case EXPR_NULL:
            if (a->as.null_literal_is_undefined != b->as.null_literal_is_undefined) {
                RETURN_DIFF("null literal spelling mismatch", a, b, depth);
            }
            break;
        case EXPR_IDENTIFIER:
            if (!str_equal(a->as.identifier.name, a->as.identifier.length,
                           b->as.identifier.name, b->as.identifier.length)) {
                RETURN_DIFF("identifier name mismatch", a, b, depth);
            }
            break;
        default:
            RETURN_DIFF("unexpected non-literal expression kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_expr_compare_operator_kind(
    const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case EXPR_BINARY:
            if (a->as.binary.op != b->as.binary.op) {
                RETURN_DIFF("binary operator mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.binary.left, b->as.binary.left, flags, depth + 1);
            CHECK_EXPR(a->as.binary.right, b->as.binary.right, flags, depth + 1);
            break;
        case EXPR_UNARY:
            if (a->as.unary.op != b->as.unary.op) {
                RETURN_DIFF("unary operator mismatch", a, b, depth);
            }
            if (a->as.unary.prefix != b->as.unary.prefix) {
                RETURN_DIFF("unary prefix mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.unary.operand, b->as.unary.operand, flags, depth + 1);
            break;
        case EXPR_TERNARY:
            CHECK_EXPR(a->as.ternary.condition, b->as.ternary.condition, flags, depth + 1);
            CHECK_EXPR(a->as.ternary.then_expr, b->as.ternary.then_expr, flags, depth + 1);
            CHECK_EXPR(a->as.ternary.else_expr, b->as.ternary.else_expr, flags, depth + 1);
            break;
        case EXPR_GROUPING:
            CHECK_EXPR(a->as.grouping.expr, b->as.grouping.expr, flags, depth + 1);
            break;
        case EXPR_INDEX:
            CHECK_EXPR(a->as.index.array, b->as.index.array, flags, depth + 1);
            CHECK_EXPR(a->as.index.index, b->as.index.index, flags, depth + 1);
            break;
        case EXPR_MEMBER:
            if (!str_equal(a->as.member.member, a->as.member.member_length,
                           b->as.member.member, b->as.member.member_length)) {
                RETURN_DIFF("member name mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.member.object, b->as.member.object, flags, depth + 1);
            break;
        case EXPR_SCOPE_ACCESS:
            if (!str_equal(a->as.scope.name, a->as.scope.name_length,
                           b->as.scope.name, b->as.scope.name_length)) {
                RETURN_DIFF("scope access name mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.scope.object, b->as.scope.object, flags, depth + 1);
            break;
        default:
            RETURN_DIFF("unexpected non-operator expression kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_expr_compare_call_kind(
    const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags, size_t depth) {
    if (a->as.call.arg_count != b->as.call.arg_count) {
        RETURN_DIFF("call argument count mismatch", a, b, depth);
    }
    if (a->as.call.type_arg_count != b->as.call.type_arg_count) {
        RETURN_DIFF("call type argument count mismatch", a, b, depth);
    }
    if ((a->as.call.workflow_with_expr == nullptr) !=
        (b->as.call.workflow_with_expr == nullptr)) {
        RETURN_DIFF("workflow data clause presence mismatch", a, b, depth);
    }
    CHECK_EXPR(a->as.call.callee, b->as.call.callee, flags, depth + 1);
    for (size_t i = 0; i < a->as.call.type_arg_count; i++) {
        CHECK_TYPE(a->as.call.type_args[i], b->as.call.type_args[i], flags, depth + 1);
    }
    for (size_t i = 0; i < a->as.call.arg_count; i++) {
        CHECK_EXPR(a->as.call.arguments[i], b->as.call.arguments[i], flags, depth + 1);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_expr_compare_collection_kind(
    const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            if (a->as.array.count != b->as.array.count) {
                RETURN_DIFF("array element count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.array.count; i++) {
                bool const a_spread =
                    (a->as.array.is_spread != nullptr) && a->as.array.is_spread[i];
                bool const b_spread =
                    (b->as.array.is_spread != nullptr) && b->as.array.is_spread[i];
                if (a_spread != b_spread) {
                    RETURN_DIFF("array element spread flag mismatch", a, b, depth);
                }
                CHECK_EXPR(a->as.array.elements[i], b->as.array.elements[i], flags, depth + 1);
            }
            break;
        case EXPR_OBJECT:
            if (a->as.object_lit.field_count != b->as.object_lit.field_count) {
                RETURN_DIFF("object field count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.object_lit.field_count; i++) {
                const ASTStructField* af = &a->as.object_lit.fields[i];
                const ASTStructField* bf = &b->as.object_lit.fields[i];
                if (af->is_spread != bf->is_spread) {
                    RETURN_DIFF("object field spread flag mismatch", a, b, depth);
                }
                if (af->key_is_string != bf->key_is_string) {
                    RETURN_DIFF("object field key spelling mismatch", a, b, depth);
                }
                if (!af->is_spread &&
                    !str_equal(af->name, af->name_length, bf->name, bf->name_length)) {
                    RETURN_DIFF("object field name mismatch", a, b, depth);
                }
                CHECK_EXPR(af->value, bf->value, flags, depth + 1);
            }
            break;
        case EXPR_STRUCT:
            if (!str_equal(a->as.struct_lit.type_name, a->as.struct_lit.type_name_length,
                           b->as.struct_lit.type_name, b->as.struct_lit.type_name_length) ||
                a->as.struct_lit.field_count != b->as.struct_lit.field_count) {
                RETURN_DIFF("struct literal shape mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.struct_lit.field_count; i++) {
                const ASTStructField* af = &a->as.struct_lit.fields[i];
                const ASTStructField* bf = &b->as.struct_lit.fields[i];
                if (af->is_spread != bf->is_spread) {
                    RETURN_DIFF("struct literal field spread flag mismatch", a, b, depth);
                }
                if (af->key_is_string != bf->key_is_string) {
                    RETURN_DIFF("struct literal field key spelling mismatch", a, b, depth);
                }
                if (!af->is_spread &&
                    !str_equal(af->name, af->name_length, bf->name, bf->name_length)) {
                    RETURN_DIFF("struct literal field name mismatch", a, b, depth);
                }
                CHECK_EXPR(af->value, bf->value, flags, depth + 1);
            }
            break;
        default:
            RETURN_DIFF("unexpected non-collection expression kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_expr_compare_binding_kind(
    const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case EXPR_ASSIGNMENT:
            if (a->as.assign.op != b->as.assign.op) {
                RETURN_DIFF("assignment operator mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.assign.target, b->as.assign.target, flags, depth + 1);
            CHECK_EXPR(a->as.assign.value, b->as.assign.value, flags, depth + 1);
            break;
        case EXPR_DESTRUCT_ASSIGN:
            CHECK_PATTERN(a->as.destruct_assign.pattern, b->as.destruct_assign.pattern,
                          flags, depth + 1);
            CHECK_EXPR(a->as.destruct_assign.value, b->as.destruct_assign.value,
                       flags, depth + 1);
            break;
        case EXPR_LAMBDA:
            if (a->as.lambda.is_async != b->as.lambda.is_async) {
                RETURN_DIFF("lambda async effect mismatch", a, b, depth);
            }
            if (a->as.lambda.is_expression != b->as.lambda.is_expression) {
                RETURN_DIFF("lambda body type mismatch", a, b, depth);
            }
            if (!ast_params_equal_impl(a->as.lambda.params, a->as.lambda.param_count,
                                  b->as.lambda.params, b->as.lambda.param_count, flags)) {
                RETURN_DIFF("lambda parameter mismatch", a, b, depth);
            }
            if (a->as.lambda.capture_count != b->as.lambda.capture_count) {
                RETURN_DIFF("lambda capture count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.lambda.capture_count; i++) {
                const ASTCapture* ac = &a->as.lambda.captures[i];
                const ASTCapture* bc = &b->as.lambda.captures[i];
                if (!str_equal(ac->name, ac->name_length, bc->name, bc->name_length) ||
                    ac->is_mutable != bc->is_mutable || ac->is_local != bc->is_local ||
                    ac->scope_depth != bc->scope_depth || ac->index != bc->index) {
                    RETURN_DIFF("lambda capture mismatch", a, b, depth);
                }
            }
            if (a->as.lambda.is_expression) {
                CHECK_EXPR(a->as.lambda.body_expr, b->as.lambda.body_expr, flags, depth + 1);
            } else {
                CHECK_STMT(a->as.lambda.body_block, b->as.lambda.body_block, flags, depth + 1);
            }
            break;
        case EXPR_COMPTIME:
            if (a->as.comptime.is_block != b->as.comptime.is_block) {
                RETURN_DIFF("comptime expression form mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.comptime.expr, b->as.comptime.expr, flags, depth + 1);
            CHECK_STMT(a->as.comptime.block, b->as.comptime.block, flags, depth + 1);
            break;
        default:
            RETURN_DIFF("unexpected non-binding expression kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_expr_compare_control_kind(
    const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case EXPR_MACRO_CALL:
            if (!str_equal(a->as.macro_call.name, a->as.macro_call.name_length,
                           b->as.macro_call.name, b->as.macro_call.name_length) ||
                a->as.macro_call.arg_count != b->as.macro_call.arg_count) {
                RETURN_DIFF("macro call shape mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.macro_call.arg_count; i++) {
                CHECK_EXPR(a->as.macro_call.args[i], b->as.macro_call.args[i], flags,
                           depth + 1);
            }
            break;
        case EXPR_MATCH:
            CHECK_EXPR(a->as.match.subject, b->as.match.subject, flags, depth + 1);
            if (a->as.match.arm_count != b->as.match.arm_count) {
                RETURN_DIFF("match arm count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.match.arm_count; i++) {
                const ASTMatchArm* aa = &a->as.match.arms[i];
                const ASTMatchArm* ba = &b->as.match.arms[i];
                if (aa->is_block != ba->is_block) {
                    RETURN_DIFF("match arm body kind mismatch", a, b, depth);
                }
                CHECK_PATTERN(aa->pattern, ba->pattern, flags, depth + 1);
                CHECK_EXPR(aa->value, ba->value, flags, depth + 1);
                CHECK_STMT(aa->body, ba->body, flags, depth + 1);
            }
            break;
        case EXPR_CAST:
            CHECK_EXPR(a->as.cast.operand, b->as.cast.operand, flags, depth + 1);
            CHECK_TYPE(a->as.cast.target_type, b->as.cast.target_type, flags, depth + 1);
            break;
        default:
            RETURN_DIFF("unexpected non-control expression kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_expr_compare_internal(
    const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags, size_t depth
) {
    // Handle nullptr cases
    if (a == nullptr && b == nullptr) return ast_compare_result_equal_impl();
    if (a == nullptr) RETURN_DIFF("first expression is nullptr", a, b, depth);
    if (b == nullptr) RETURN_DIFF("second expression is nullptr", a, b, depth);

    // Unwrap groupings if flag is set
    a = unwrap_grouping(a, flags);
    b = unwrap_grouping(b, flags);

    // Handle nullptr after unwrapping
    if (a == nullptr && b == nullptr) return ast_compare_result_equal_impl();
    if (a == nullptr) RETURN_DIFF("first expression is nullptr after unwrap", a, b, depth);
    if (b == nullptr) RETURN_DIFF("second expression is nullptr after unwrap", a, b, depth);
    // Check type
    if (a->type != b->type) {
        RETURN_DIFF("expression type mismatch", a, b, depth);
    }
    // Check location (unless ignored)
        if (!ast_compare_flag_set(flags, AST_CMP_IGNORE_LOCATION)) {
        if (!ast_location_equal_impl(ParserTokenLocation::from_legacy(a->location),
                                     ParserTokenLocation::from_legacy(b->location))) {
            RETURN_DIFF("expression location mismatch", a, b, depth);
        }
    }
    // Compare based on expression type
    switch (a->type) {
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_INTERPOLATED:
        case EXPR_BOOL:
        case EXPR_NULL:
        case EXPR_IDENTIFIER:
            return ast_expr_compare_literal_kind(a, b, flags, depth);

        case EXPR_BINARY:
        case EXPR_UNARY:
        case EXPR_TERNARY:
        case EXPR_GROUPING:
        case EXPR_INDEX:
        case EXPR_MEMBER:
        case EXPR_SCOPE_ACCESS:
            return ast_expr_compare_operator_kind(a, b, flags, depth);
        case EXPR_CALL:
            return ast_expr_compare_call_kind(a, b, flags, depth);

        case EXPR_ARRAY:
        case EXPR_TUPLE:
        case EXPR_OBJECT:
        case EXPR_STRUCT:
            return ast_expr_compare_collection_kind(a, b, flags, depth);

        case EXPR_ASSIGNMENT:
        case EXPR_DESTRUCT_ASSIGN:
        case EXPR_LAMBDA:
        case EXPR_COMPTIME:
            return ast_expr_compare_binding_kind(a, b, flags, depth);
        case EXPR_MACRO_CALL:
        case EXPR_MATCH:
        case EXPR_CAST:
            return ast_expr_compare_control_kind(a, b, flags, depth);

        default:
            RETURN_DIFF("unknown expression node kind", a, b, depth);
    }
    
    return ast_compare_result_equal_impl();
}

// ============================================================================
// Statement Comparison (Internal)
// ============================================================================

static ASTCompareResult ast_stmt_compare_complex_kind(const ASTStmt* a, const ASTStmt* b,
                                                       ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case STMT_BLOCK:
            if (a->as.block.workflow_control != b->as.block.workflow_control ||
                a->as.block.workflow_join_mode != b->as.block.workflow_join_mode ||
                a->as.block.workflow_retry_max_attempts !=
                    b->as.block.workflow_retry_max_attempts ||
                a->as.block.workflow_retry_backoff_ms !=
                    b->as.block.workflow_retry_backoff_ms ||
                a->as.block.workflow_retry_backoff_kind !=
                    b->as.block.workflow_retry_backoff_kind ||
                !ast_expr_compare_internal(a->as.block.workflow_retry_predicate,
                                           b->as.block.workflow_retry_predicate,
                                           flags, depth).equal ||
                !ast_expr_compare_internal(a->as.block.workflow_idempotency_key,
                                           b->as.block.workflow_idempotency_key,
                                           flags, depth).equal ||
                a->as.block.workflow_timeout_ms != b->as.block.workflow_timeout_ms ||
                a->as.block.workflow_duration_ms != b->as.block.workflow_duration_ms ||
                !ast_expr_compare_internal(a->as.block.workflow_event_selector,
                                           b->as.block.workflow_event_selector,
                                           flags, depth).equal) {
                RETURN_DIFF("workflow block metadata mismatch", a, b, depth);
            }
            if (a->as.block.workflow_item_name_length != b->as.block.workflow_item_name_length ||
                a->as.block.workflow_max_concurrency != b->as.block.workflow_max_concurrency ||
                a->as.block.workflow_parallel_for != b->as.block.workflow_parallel_for ||
                a->as.block.workflow_result_name_length != b->as.block.workflow_result_name_length ||
                a->as.block.workflow_reducer_name_length != b->as.block.workflow_reducer_name_length ||
                (a->as.block.workflow_item_name_length != 0 &&
                 (a->as.block.workflow_item_name == nullptr || b->as.block.workflow_item_name == nullptr ||
                  std::memcmp(a->as.block.workflow_item_name, b->as.block.workflow_item_name,
                              a->as.block.workflow_item_name_length) != 0))) {
                RETURN_DIFF("workflow fan-out metadata mismatch", a, b, depth);
            }
            if (a->as.block.workflow_result_name_length != 0 &&
                (a->as.block.workflow_result_name == nullptr || b->as.block.workflow_result_name == nullptr ||
                 std::memcmp(a->as.block.workflow_result_name, b->as.block.workflow_result_name,
                             a->as.block.workflow_result_name_length) != 0)) {
                RETURN_DIFF("workflow result binding mismatch", a, b, depth);
            }
            if (a->as.block.workflow_reducer_name_length != 0 &&
                (a->as.block.workflow_reducer_name == nullptr || b->as.block.workflow_reducer_name == nullptr ||
                 std::memcmp(a->as.block.workflow_reducer_name, b->as.block.workflow_reducer_name,
                             a->as.block.workflow_reducer_name_length) != 0)) {
                RETURN_DIFF("workflow reducer binding mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.block.workflow_collection, b->as.block.workflow_collection, flags, depth + 1);
            if (a->as.block.count != b->as.block.count) {
                RETURN_DIFF("block statement count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.block.count; i++) {
                CHECK_STMT(a->as.block.statements[i], b->as.block.statements[i], flags, depth + 1);
            }
            CHECK_STMT(a->as.block.workflow_timeout_handler,
                       b->as.block.workflow_timeout_handler, flags, depth + 1);
            CHECK_STMT(a->as.block.workflow_compensation_handler,
                       b->as.block.workflow_compensation_handler, flags, depth + 1);
            if (a->as.block.workflow_choice_arm_count != b->as.block.workflow_choice_arm_count) {
                RETURN_DIFF("workflow choice arm count mismatch", a, b, depth);
            }
            for (size_t index = 0; index < a->as.block.workflow_choice_arm_count; ++index) {
                const ASTWorkflowChoiceArm& left = a->as.block.workflow_choice_arms[index];
                const ASTWorkflowChoiceArm& right = b->as.block.workflow_choice_arms[index];
                if (left.is_else != right.is_else) {
                    RETURN_DIFF("workflow choice arm kind mismatch", a, b, depth);
                }
                CHECK_EXPR(left.condition, right.condition, flags, depth + 1);
                CHECK_STMT(left.body, right.body, flags, depth + 1);
            }
            break;
        case STMT_FOR_IN:
            if (a->as.for_in.range_inclusive != b->as.for_in.range_inclusive) {
                RETURN_DIFF("for-in binding or form mismatch", a, b, depth);
            }
            CHECK_PATTERN(a->as.for_in.pattern, b->as.for_in.pattern, flags, depth + 1);
            CHECK_EXPR(a->as.for_in.iterable, b->as.for_in.iterable, flags, depth + 1);
            CHECK_EXPR(a->as.for_in.range_end, b->as.for_in.range_end, flags, depth + 1);
            CHECK_STMT(a->as.for_in.body, b->as.for_in.body, flags, depth + 1);
            break;
        case STMT_TRY:
            CHECK_STMT(a->as.try_catch.try_body, b->as.try_catch.try_body, flags, depth + 1);
            if (a->as.try_catch.catch_count != b->as.try_catch.catch_count) {
                RETURN_DIFF("try statement catch count mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.try_catch.catch_count; i++) {
                const ASTCatchClause* ac = &a->as.try_catch.catch_clauses[i];
                const ASTCatchClause* bc = &b->as.try_catch.catch_clauses[i];
                if (!str_equal(ac->var_name, ac->var_name_length, bc->var_name,
                               bc->var_name_length) ||
                    !str_equal(ac->type_name, ac->type_name_length, bc->type_name,
                               bc->type_name_length)) {
                    RETURN_DIFF("try statement catch binding mismatch", a, b, depth);
                }
                CHECK_TYPE(ac->type_expr, bc->type_expr, flags, depth + 1);
                CHECK_STMT(ac->body, bc->body, flags, depth + 1);
            }
            CHECK_STMT(a->as.try_catch.finally_body, b->as.try_catch.finally_body,
                       flags, depth + 1);
            break;
        default:
            RETURN_DIFF("unknown complex statement node kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_stmt_compare_control_kind(const ASTStmt* a, const ASTStmt* b,
                                                       ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case STMT_IF:
            CHECK_EXPR(a->as.if_stmt.condition, b->as.if_stmt.condition, flags, depth + 1);
            CHECK_STMT(a->as.if_stmt.then_branch, b->as.if_stmt.then_branch, flags, depth + 1);
            CHECK_STMT(a->as.if_stmt.else_branch, b->as.if_stmt.else_branch, flags, depth + 1);
            break;
        case STMT_WHILE:
            CHECK_EXPR(a->as.while_stmt.condition, b->as.while_stmt.condition, flags, depth + 1);
            CHECK_STMT(a->as.while_stmt.body, b->as.while_stmt.body, flags, depth + 1);
            break;
        case STMT_FOR:
            CHECK_STMT(a->as.for_stmt.init, b->as.for_stmt.init, flags, depth + 1);
            CHECK_EXPR(a->as.for_stmt.condition, b->as.for_stmt.condition, flags, depth + 1);
            CHECK_EXPR(a->as.for_stmt.increment, b->as.for_stmt.increment, flags, depth + 1);
            CHECK_STMT(a->as.for_stmt.body, b->as.for_stmt.body, flags, depth + 1);
            break;
        default:
            RETURN_DIFF("unknown control statement node kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_stmt_compare_basic_kind(const ASTStmt* a, const ASTStmt* b,
                                                     ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case STMT_EXPRESSION:
            CHECK_EXPR(a->as.expression.expr, b->as.expression.expr, flags, depth + 1);
            break;
        case STMT_RETURN:
            if (a->as.return_stmt.is_workflow_output != b->as.return_stmt.is_workflow_output ||
                a->as.return_stmt.workflow_output_name_length !=
                    b->as.return_stmt.workflow_output_name_length ||
                (a->as.return_stmt.workflow_output_name_length != 0 &&
                 (a->as.return_stmt.workflow_output_name == nullptr ||
                  b->as.return_stmt.workflow_output_name == nullptr ||
                  std::memcmp(a->as.return_stmt.workflow_output_name,
                              b->as.return_stmt.workflow_output_name,
                              a->as.return_stmt.workflow_output_name_length) != 0))) {
                RETURN_DIFF("workflow output metadata mismatch", a, b, depth);
            }
            if (a->as.return_stmt.is_workflow_publish != b->as.return_stmt.is_workflow_publish ||
                a->as.return_stmt.workflow_publish_name_length !=
                    b->as.return_stmt.workflow_publish_name_length ||
                (a->as.return_stmt.workflow_publish_name_length != 0 &&
                 (a->as.return_stmt.workflow_publish_name == nullptr ||
                  b->as.return_stmt.workflow_publish_name == nullptr ||
                  std::memcmp(a->as.return_stmt.workflow_publish_name,
                              b->as.return_stmt.workflow_publish_name,
                              a->as.return_stmt.workflow_publish_name_length) != 0))) {
                RETURN_DIFF("workflow publish metadata mismatch", a, b, depth);
            }
            if (a->as.return_stmt.is_workflow_artifact != b->as.return_stmt.is_workflow_artifact ||
                a->as.return_stmt.workflow_artifact_name_length !=
                    b->as.return_stmt.workflow_artifact_name_length ||
                (a->as.return_stmt.workflow_artifact_name_length != 0 &&
                 (a->as.return_stmt.workflow_artifact_name == nullptr ||
                  b->as.return_stmt.workflow_artifact_name == nullptr ||
                  std::memcmp(a->as.return_stmt.workflow_artifact_name,
                              b->as.return_stmt.workflow_artifact_name,
                              a->as.return_stmt.workflow_artifact_name_length) != 0))) {
                RETURN_DIFF("workflow artifact metadata mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.return_stmt.value, b->as.return_stmt.value, flags, depth + 1);
            break;
        case STMT_THROW:
            CHECK_EXPR(a->as.throw_stmt.value, b->as.throw_stmt.value, flags, depth + 1);
            break;
        case STMT_DEFER:
            CHECK_STMT(a->as.defer_stmt.stmt, b->as.defer_stmt.stmt, flags, depth + 1);
            break;
        case STMT_COMPTIME:
            CHECK_STMT(a->as.comptime.body, b->as.comptime.body, flags, depth + 1);
            break;
        case STMT_DECL:
            CHECK_DECL(a->as.decl_stmt.decl, b->as.decl_stmt.decl, flags, depth + 1);
            break;
        case STMT_BREAK:
        case STMT_CONTINUE:
        case STMT_EMPTY:
            break;
        default:
            RETURN_DIFF("unknown basic statement node kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_stmt_compare_internal(
    const ASTStmt* a, const ASTStmt* b, ASTCompareFlags flags, size_t depth
) {
    // Handle nullptr cases
    if (a == nullptr && b == nullptr) return ast_compare_result_equal_impl();
    if (a == nullptr) RETURN_DIFF("first statement is nullptr", a, b, depth);
    if (b == nullptr) RETURN_DIFF("second statement is nullptr", a, b, depth);
    // Check type
    if (a->type != b->type) {
        RETURN_DIFF("statement type mismatch", a, b, depth);
    }
    // Check location (unless ignored)
    if (!ast_compare_flag_set(flags, AST_CMP_IGNORE_LOCATION)) {
        if (!ast_location_equal_impl(ParserTokenLocation::from_legacy(a->location),
                                     ParserTokenLocation::from_legacy(b->location))) {
            RETURN_DIFF("statement location mismatch", a, b, depth);
        }
    }
    if (!comments_equal(a->comments, b->comments)) {
        RETURN_DIFF("statement comments mismatch", a, b, depth);
    }
    if (a->type == STMT_BLOCK || a->type == STMT_FOR_IN || a->type == STMT_TRY) {
        return ast_stmt_compare_complex_kind(a, b, flags, depth);
    }
    if (a->type == STMT_IF || a->type == STMT_WHILE || a->type == STMT_FOR) {
        return ast_stmt_compare_control_kind(a, b, flags, depth);
    }
    return ast_stmt_compare_basic_kind(a, b, flags, depth);
}

// ============================================================================
// Declaration Comparison (Internal)
// ============================================================================

static ASTCompareResult ast_decl_compare_variable_kind(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth) {
    if (!str_equal(a->as.var.name, a->as.var.name_length,
                   b->as.var.name, b->as.var.name_length)) {
        RETURN_DIFF("variable name mismatch", a, b, depth);
    }
    if (a->as.var.is_mutable != b->as.var.is_mutable) {
        RETURN_DIFF("variable mutability mismatch", a, b, depth);
    }
    if (a->as.var.is_workflow_input != b->as.var.is_workflow_input) {
        RETURN_DIFF("workflow input declaration mismatch", a, b, depth);
    }
    if (a->as.var.binding_kind != b->as.var.binding_kind) {
        RETURN_DIFF("variable binding kind mismatch", a, b, depth);
    }
    if (!ast_compare_flag_set(flags, AST_CMP_IGNORE_TYPES)) {
        if (!str_equal(a->as.var.type_name, a->as.var.type_name_length,
                       b->as.var.type_name, b->as.var.type_name_length)) {
            RETURN_DIFF("variable type annotation mismatch", a, b, depth);
        }
        CHECK_TYPE(a->as.var.type_expr, b->as.var.type_expr, flags, depth + 1);
    }
    CHECK_EXPR(a->as.var.initializer, b->as.var.initializer, flags, depth + 1);
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_function_kind(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth) {
    if (!str_equal(a->as.func.name, a->as.func.name_length,
                   b->as.func.name, b->as.func.name_length)) {
        RETURN_DIFF("function name mismatch", a, b, depth);
    }
    if (a->as.func.is_variadic != b->as.func.is_variadic) {
        RETURN_DIFF("function variadic mismatch", a, b, depth);
    }
    if (a->as.func.is_operator != b->as.func.is_operator) {
        RETURN_DIFF("function operator flag mismatch", a, b, depth);
    }
    if (a->as.func.is_operator && a->as.func.operator_token != b->as.func.operator_token) {
        RETURN_DIFF("function operator token mismatch", a, b, depth);
    }
    if (a->as.func.is_exported != b->as.func.is_exported ||
        a->as.func.was_async != b->as.func.was_async ||
        a->as.func.is_async_wrapper != b->as.func.is_async_wrapper ||
        a->as.func.is_activity != b->as.func.is_activity ||
        !str_equal(a->as.func.original_keyword, a->as.func.original_keyword_length,
                   b->as.func.original_keyword, b->as.func.original_keyword_length)) {
        RETURN_DIFF("function declaration flags mismatch", a, b, depth);
    }
    if (!str_equal(a->as.func.activity_effect, a->as.func.activity_effect_length,
                   b->as.func.activity_effect, b->as.func.activity_effect_length)) {
        RETURN_DIFF("activity effect mismatch", a, b, depth);
    }
    if (a->as.func.type_param_count != b->as.func.type_param_count) {
        RETURN_DIFF("function generic parameter count mismatch", a, b, depth);
    }
    for (size_t i = 0; i < a->as.func.type_param_count; i++) {
        const ASTTypeParam* ap = &a->as.func.type_params[i];
        const ASTTypeParam* bp = &b->as.func.type_params[i];
        if (!str_equal(ap->name, ap->name_length, bp->name, bp->name_length)) {
            RETURN_DIFF("function generic parameter name mismatch", a, b, depth);
        }
        CHECK_TYPE(ap->constraint, bp->constraint, flags, depth + 1);
        CHECK_TYPE(ap->default_type, bp->default_type, flags, depth + 1);
    }
    if (!ast_params_equal_impl(a->as.func.params, a->as.func.param_count,
                          b->as.func.params, b->as.func.param_count, flags)) {
        RETURN_DIFF("function parameter mismatch", a, b, depth);
    }
    if (!ast_compare_flag_set(flags, AST_CMP_IGNORE_TYPES)) {
        if (!str_equal(a->as.func.return_type, a->as.func.return_type_length,
                       b->as.func.return_type, b->as.func.return_type_length)) {
            RETURN_DIFF("function return type mismatch", a, b, depth);
        }
        CHECK_TYPE(a->as.func.return_type_expr, b->as.func.return_type_expr, flags,
                   depth + 1);
    }
    CHECK_STMT(a->as.func.body, b->as.func.body, flags, depth + 1);
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_struct_kind(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth) {
    if (!str_equal(a->as.struct_decl.name, a->as.struct_decl.name_length,
                   b->as.struct_decl.name, b->as.struct_decl.name_length) ||
        !type_params_equal(a->as.struct_decl.type_params, a->as.struct_decl.type_param_count,
                           b->as.struct_decl.type_params, b->as.struct_decl.type_param_count,
                           flags) ||
        !struct_fields_equal(a->as.struct_decl.fields, a->as.struct_decl.field_count,
                             b->as.struct_decl.fields, b->as.struct_decl.field_count, flags) ||
        a->as.struct_decl.method_count != b->as.struct_decl.method_count ||
        a->as.struct_decl.accessor_count != b->as.struct_decl.accessor_count) {
        RETURN_DIFF("struct declaration shape mismatch", a, b, depth);
    }
    for (size_t i = 0; i < a->as.struct_decl.method_count; i++) {
        CHECK_DECL(a->as.struct_decl.methods[i], b->as.struct_decl.methods[i], flags,
                   depth + 1);
    }
    for (size_t i = 0; i < a->as.struct_decl.accessor_count; i++) {
        const ASTPropertyAccessor* aa = &a->as.struct_decl.accessors[i];
        const ASTPropertyAccessor* ba = &b->as.struct_decl.accessors[i];
        if (!str_equal(aa->name, aa->name_length, ba->name, ba->name_length) ||
            aa->is_getter != ba->is_getter ||
            !ast_params_equal_impl(aa->param, aa->param ? 1 : 0,
                              ba->param, ba->param ? 1 : 0, flags)) {
            RETURN_DIFF("struct accessor mismatch", a, b, depth);
        }
        CHECK_TYPE(aa->return_type, ba->return_type, flags, depth + 1);
        CHECK_STMT(aa->body, ba->body, flags, depth + 1);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_enum_kind(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth) {
    if (!str_equal(a->as.enum_decl.name, a->as.enum_decl.name_length,
                   b->as.enum_decl.name, b->as.enum_decl.name_length) ||
        !type_params_equal(a->as.enum_decl.type_params, a->as.enum_decl.type_param_count,
                           b->as.enum_decl.type_params, b->as.enum_decl.type_param_count,
                           flags) ||
        a->as.enum_decl.variant_count != b->as.enum_decl.variant_count) {
        RETURN_DIFF("enum declaration shape mismatch", a, b, depth);
    }
    for (size_t i = 0; i < a->as.enum_decl.variant_count; i++) {
        const ASTEnumVariant* av = &a->as.enum_decl.variants[i];
        const ASTEnumVariant* bv = &b->as.enum_decl.variants[i];
        if (!str_equal(av->name, av->name_length, bv->name, bv->name_length) ||
            av->has_data != bv->has_data || av->is_struct_variant != bv->is_struct_variant ||
            av->tuple_type_count != bv->tuple_type_count ||
            !struct_fields_equal(av->fields, av->field_count,
                                 bv->fields, bv->field_count, flags)) {
            RETURN_DIFF("enum variant mismatch", a, b, depth);
        }
        for (size_t j = 0; j < av->tuple_type_count; j++) {
            CHECK_TYPE(av->tuple_types[j], bv->tuple_types[j], flags, depth + 1);
        }
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_simple_kind(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth) {
    switch (a->type) {
        case DECL_DESTRUCTURE:
            CHECK_PATTERN(a->as.destruct.pattern, b->as.destruct.pattern, flags, depth + 1);
            if (a->as.destruct.is_mutable != b->as.destruct.is_mutable) {
                RETURN_DIFF("destructuring mutability mismatch", a, b, depth);
            }
            if (a->as.destruct.binding_kind != b->as.destruct.binding_kind) {
                RETURN_DIFF("destructuring binding kind mismatch", a, b, depth);
            }
            CHECK_EXPR(a->as.destruct.initializer, b->as.destruct.initializer, flags, depth + 1);
            break;
        case DECL_TYPE_ALIAS:
            if (!str_equal(a->as.type_alias.name, a->as.type_alias.name_length,
                           b->as.type_alias.name, b->as.type_alias.name_length)) {
                RETURN_DIFF("type alias name mismatch", a, b, depth);
            }
            if (!type_params_equal(a->as.type_alias.type_params,
                                   a->as.type_alias.type_param_count,
                                   b->as.type_alias.type_params,
                                   b->as.type_alias.type_param_count, flags)) {
                RETURN_DIFF("type alias generic parameter mismatch", a, b, depth);
            }
            CHECK_TYPE(a->as.type_alias.aliased_type, b->as.type_alias.aliased_type,
                       flags, depth + 1);
            break;
        case DECL_MACRO:
            if (!str_equal(a->as.macro.name, a->as.macro.name_length,
                           b->as.macro.name, b->as.macro.name_length) ||
                !ast_params_equal_impl(a->as.macro.params, a->as.macro.param_count,
                                  b->as.macro.params, b->as.macro.param_count, flags)) {
                RETURN_DIFF("macro declaration signature mismatch", a, b, depth);
            }
            CHECK_STMT(a->as.macro.body, b->as.macro.body, flags, depth + 1);
            break;
        case DECL_MODULE:
            if (!str_equal(a->as.module.name, a->as.module.name_length,
                           b->as.module.name, b->as.module.name_length) ||
                a->as.module.decl_count != b->as.module.decl_count) {
                RETURN_DIFF("module declaration shape mismatch", a, b, depth);
            }
            for (size_t i = 0; i < a->as.module.decl_count; i++) {
                CHECK_DECL(a->as.module.declarations[i], b->as.module.declarations[i], flags,
                           depth + 1);
            }
            break;
        default:
            RETURN_DIFF("unexpected simple declaration kind", a, b, depth);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_interface_kind(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth) {
    if (!str_equal(a->as.interface_decl.name, a->as.interface_decl.name_length,
                   b->as.interface_decl.name, b->as.interface_decl.name_length) ||
        a->as.interface_decl.type_param_count != b->as.interface_decl.type_param_count ||
        a->as.interface_decl.method_count != b->as.interface_decl.method_count ||
        a->as.interface_decl.field_count != b->as.interface_decl.field_count ||
        a->as.interface_decl.base_count != b->as.interface_decl.base_count) {
        RETURN_DIFF("interface declaration shape mismatch", a, b, depth);
    }
    for (size_t i = 0; i < a->as.interface_decl.type_param_count; i++) {
        const ASTTypeParam* ap = &a->as.interface_decl.type_params[i];
        const ASTTypeParam* bp = &b->as.interface_decl.type_params[i];
        if (!str_equal(ap->name, ap->name_length, bp->name, bp->name_length)) {
            RETURN_DIFF("interface generic parameter mismatch", a, b, depth);
        }
        CHECK_TYPE(ap->constraint, bp->constraint, flags, depth + 1);
        CHECK_TYPE(ap->default_type, bp->default_type, flags, depth + 1);
    }
    for (size_t i = 0; i < a->as.interface_decl.base_count; i++) {
        CHECK_TYPE(a->as.interface_decl.base_interfaces[i],
                   b->as.interface_decl.base_interfaces[i], flags, depth + 1);
    }
    for (size_t i = 0; i < a->as.interface_decl.method_count; i++) {
        const ASTInterfaceMethod* am = &a->as.interface_decl.methods[i];
        const ASTInterfaceMethod* bm = &b->as.interface_decl.methods[i];
        if (!str_equal(am->name, am->name_length, bm->name, bm->name_length) ||
            am->is_static != bm->is_static ||
            !ast_params_equal_impl(am->params, am->param_count, bm->params, bm->param_count,
                              flags)) {
            RETURN_DIFF("interface method mismatch", a, b, depth);
        }
        CHECK_TYPE(am->return_type, bm->return_type, flags, depth + 1);
    }
    for (size_t i = 0; i < a->as.interface_decl.field_count; i++) {
        const ASTInterfaceField* af = &a->as.interface_decl.fields[i];
        const ASTInterfaceField* bf = &b->as.interface_decl.fields[i];
        if (!str_equal(af->name, af->name_length, bf->name, bf->name_length) ||
            af->is_readonly != bf->is_readonly) {
            RETURN_DIFF("interface field mismatch", a, b, depth);
        }
        CHECK_TYPE(af->type, bf->type, flags, depth + 1);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_impl_kind(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth) {
    if (!str_equal(a->as.impl.type_name, a->as.impl.type_name_length,
                   b->as.impl.type_name, b->as.impl.type_name_length) ||
        !str_equal(a->as.impl.interface_name, a->as.impl.interface_name_length,
                   b->as.impl.interface_name, b->as.impl.interface_name_length) ||
        a->as.impl.type_param_count != b->as.impl.type_param_count ||
        a->as.impl.method_count != b->as.impl.method_count) {
        RETURN_DIFF("impl declaration shape mismatch", a, b, depth);
    }
    if (!type_params_equal(a->as.impl.type_params, a->as.impl.type_param_count,
                           b->as.impl.type_params, b->as.impl.type_param_count, flags)) {
        RETURN_DIFF("impl generic parameter mismatch", a, b, depth);
    }
    CHECK_TYPE(a->as.impl.target_type, b->as.impl.target_type, flags, depth + 1);
    CHECK_TYPE(a->as.impl.interface_type, b->as.impl.interface_type, flags, depth + 1);
    for (size_t i = 0; i < a->as.impl.method_count; i++) {
        CHECK_DECL(a->as.impl.methods[i], b->as.impl.methods[i], flags, depth + 1);
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_import_kind(
    const ASTDecl* a, const ASTDecl* b, size_t depth) {
    const VJImportDecl* ai = a->as.import;
    const VJImportDecl* bi = b->as.import;
    if (!ai || !bi) {
        if (ai != bi) RETURN_DIFF("import declaration presence mismatch", a, b, depth);
        return ast_compare_result_equal_impl();
    }
    if (ai->kind != bi->kind) RETURN_DIFF("import kind mismatch", a, b, depth);
    if (!str_equal(ai->module_path, ai->module_path_length,
                   bi->module_path, bi->module_path_length)) {
        RETURN_DIFF("import module path mismatch", a, b, depth);
    }
    if (!str_equal(ai->namespace_alias, ai->namespace_alias_length,
                   bi->namespace_alias, bi->namespace_alias_length)) {
        RETURN_DIFF("import namespace alias mismatch", a, b, depth);
    }
    if (ai->specifier_count != bi->specifier_count) {
        RETURN_DIFF("import specifier count mismatch", a, b, depth);
    }
    for (size_t i = 0; i < ai->specifier_count; i++) {
        if (!str_equal(ai->specifiers[i].name, ai->specifiers[i].name_length,
                       bi->specifiers[i].name, bi->specifiers[i].name_length) ||
            !str_equal(ai->specifiers[i].alias, ai->specifiers[i].alias_length,
                       bi->specifiers[i].alias, bi->specifiers[i].alias_length)) {
            RETURN_DIFF("import specifier mismatch", a, b, depth);
        }
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_export_kind(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth) {
    const VJExportDecl* ae = a->as.export_decl;
    const VJExportDecl* be = b->as.export_decl;
    if (!ae || !be) {
        if (ae != be) RETURN_DIFF("export declaration presence mismatch", a, b, depth);
        return ast_compare_result_equal_impl();
    }
    if (ae->kind != be->kind) RETURN_DIFF("export kind mismatch", a, b, depth);
    switch (ae->kind) {
        case EXPORT_NAMED:
            if (ae->as.named.specifier_count != be->as.named.specifier_count) {
                RETURN_DIFF("export specifier count mismatch", a, b, depth);
            }
            if (!str_equal(ae->as.named.from_module, ae->as.named.from_module_length,
                           be->as.named.from_module, be->as.named.from_module_length)) {
                RETURN_DIFF("named re-export module path mismatch", a, b, depth);
            }
            for (size_t i = 0; i < ae->as.named.specifier_count; i++) {
                if (!str_equal(ae->as.named.specifiers[i].name,
                               ae->as.named.specifiers[i].name_length,
                               be->as.named.specifiers[i].name,
                               be->as.named.specifiers[i].name_length) ||
                    !str_equal(ae->as.named.specifiers[i].alias,
                               ae->as.named.specifiers[i].alias_length,
                               be->as.named.specifiers[i].alias,
                               be->as.named.specifiers[i].alias_length)) {
                    RETURN_DIFF("export specifier mismatch", a, b, depth);
                }
            }
            break;
        case EXPORT_DECLARATION:
            CHECK_DECL(ae->as.decl.declaration, be->as.decl.declaration, flags, depth + 1);
            break;
        case EXPORT_ALL:
        case EXPORT_ALL_AS:
            if (!str_equal(ae->as.reexport.from_module,
                           ae->as.reexport.from_module_length,
                           be->as.reexport.from_module,
                           be->as.reexport.from_module_length) ||
                !str_equal(ae->as.reexport.alias, ae->as.reexport.alias_length,
                           be->as.reexport.alias, be->as.reexport.alias_length)) {
                RETURN_DIFF("re-export source or alias mismatch", a, b, depth);
            }
            break;
    }
    return ast_compare_result_equal_impl();
}

static ASTCompareResult ast_decl_compare_internal(
    const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags, size_t depth
) {
    // Handle nullptr cases
    if (a == nullptr && b == nullptr) return ast_compare_result_equal_impl();
    if (a == nullptr) RETURN_DIFF("first declaration is nullptr", a, b, depth);
    if (b == nullptr) RETURN_DIFF("second declaration is nullptr", a, b, depth);

    // Check type
    if (a->type != b->type) {
        RETURN_DIFF("declaration type mismatch", a, b, depth);
    }

    // Check location (unless ignored)
    if (!ast_compare_flag_set(flags, AST_CMP_IGNORE_LOCATION)) {
        if (!ast_location_equal_impl(ParserTokenLocation::from_legacy(a->location),
                                     ParserTokenLocation::from_legacy(b->location))) {
            RETURN_DIFF("declaration location mismatch", a, b, depth);
        }
    }
    if (!comments_equal(a->comments, b->comments)) {
        RETURN_DIFF("declaration comments mismatch", a, b, depth);
    }

    if (a->visibility.level != b->visibility.level ||
        !str_equal(a->visibility.module_path, a->visibility.module_path_length,
                   b->visibility.module_path, b->visibility.module_path_length)) {
        RETURN_DIFF("declaration metadata mismatch", a, b, depth);
    }

    // Compare based on declaration type
    switch (a->type) {
        case DECL_VARIABLE:
            return ast_decl_compare_variable_kind(a, b, flags, depth);

        case DECL_FUNCTION:
            return ast_decl_compare_function_kind(a, b, flags, depth);

        case DECL_STRUCT:
            return ast_decl_compare_struct_kind(a, b, flags, depth);

        case DECL_ENUM:
            return ast_decl_compare_enum_kind(a, b, flags, depth);

        case DECL_DESTRUCTURE:
        case DECL_TYPE_ALIAS:
        case DECL_MACRO:
        case DECL_MODULE:
            return ast_decl_compare_simple_kind(a, b, flags, depth);

        case DECL_INTERFACE:
            return ast_decl_compare_interface_kind(a, b, flags, depth);

        case DECL_IMPL:
            return ast_decl_compare_impl_kind(a, b, flags, depth);

        case DECL_IMPORT:
            return ast_decl_compare_import_kind(a, b, depth);

        case DECL_EXPORT:
            return ast_decl_compare_export_kind(a, b, flags, depth);

        default:
            RETURN_DIFF("unknown declaration node kind", a, b, depth);
    }
    
    return ast_compare_result_equal_impl();
}

// ============================================================================
// Public API - Expression
// ============================================================================

bool ast_expr_equal_impl(const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags) {
    return ast_expr_compare_internal(a, b, flags, 0).equal;
}

ASTCompareResult ast_expr_compare_impl(const ASTExpr* a, const ASTExpr* b, ASTCompareFlags flags) {
    return ast_expr_compare_internal(a, b, flags, 0);
}

// ============================================================================
// Public API - Statement
// ============================================================================

bool ast_stmt_equal_impl(const ASTStmt* a, const ASTStmt* b, ASTCompareFlags flags) {
    return ast_stmt_compare_internal(a, b, flags, 0).equal;
}

ASTCompareResult ast_stmt_compare_impl(const ASTStmt* a, const ASTStmt* b, ASTCompareFlags flags) {
    return ast_stmt_compare_internal(a, b, flags, 0);
}

// ============================================================================
// Public API - Declaration
// ============================================================================

bool ast_decl_equal_impl(const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags) {
    return ast_decl_compare_internal(a, b, flags, 0).equal;
}

ASTCompareResult ast_decl_compare_impl(const ASTDecl* a, const ASTDecl* b, ASTCompareFlags flags) {
    return ast_decl_compare_internal(a, b, flags, 0);
}

// ============================================================================
// Public API - Program
// ============================================================================

bool ast_program_equal_impl(const ASTProgram* a, const ASTProgram* b, ASTCompareFlags flags) {
    return ast_program_compare_impl(a, b, flags).equal;
}

ASTCompareResult ast_program_compare_impl(const ASTProgram* a, const ASTProgram* b, ASTCompareFlags flags) {
    // Handle nullptr cases
    if (a == nullptr && b == nullptr) return ast_compare_result_equal_impl();
    if (a == nullptr) return ast_compare_result_diff_impl("first program is nullptr", a, b, 0);
    if (b == nullptr) return ast_compare_result_diff_impl("second program is nullptr", a, b, 0);
    
    // Compare declaration counts
    if (a->decl_count != b->decl_count) {
        return ast_compare_result_diff_impl("program declaration count mismatch", a, b, 0);
    }
    
    // Compare statement counts
    if (a->stmt_count != b->stmt_count) {
        return ast_compare_result_diff_impl("program statement count mismatch", a, b, 0);
    }
    
    // Compare declarations
    for (size_t i = 0; i < a->decl_count; i++) {
        ASTCompareResult result = ast_decl_compare_internal(
            a->declarations[i], b->declarations[i], flags, 1);
        if (!result.equal) return result;
    }
    
    // Compare statements
    for (size_t i = 0; i < a->stmt_count; i++) {
        ASTCompareResult result = ast_stmt_compare_internal(
            a->statements[i], b->statements[i], flags, 1);
        if (!result.equal) return result;
    }
    
    return ast_compare_result_equal_impl();
}

}  // namespace vj::parser
