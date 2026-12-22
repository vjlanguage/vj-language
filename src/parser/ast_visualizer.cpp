/**
 * @file ast_visualizer.cpp
 * @brief AST visualization implementation for vjlanguage (C++20)
 */

#include "vj/ast_visualizer.hpp"
#include "vj/lexer/token.hpp"
using enum ASTVisFormat;
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/ast_visualizer_cpp.hpp"
#include "vj/parser/ast_visualizer_impl.hpp"
#include "vj/parser/token_view.hpp"
#include "vj/ast.hpp"
#include "vj/token.hpp"
#include "vj/module.hpp"
#include "../utils/vj_alloc.hpp"

using enum ASTPatternKind;
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ostream>
#include <string>
#include <vector>

// ============================================================================
// Internal State for Visualization
// ============================================================================

namespace {

struct VisContext {
    FILE* output;
    const ASTVisOptions* options;
    int depth;
    int node_id;       // For DOT format node IDs
    bool* last_child;  // Track if current node is last child at each depth
    int last_child_cap;
};

} // namespace

static void ctx_init(VisContext* ctx, FILE* output, const ASTVisOptions* options) {
    ctx->output = output;
    ctx->options = options;
    ctx->depth = 0;
    ctx->node_id = 0;
    ctx->last_child_cap = 32;
    ctx->last_child = static_cast<bool*>(vj_heap_calloc(ctx->last_child_cap, sizeof(bool)));
}

static void ctx_free(VisContext* ctx) {
    vj_heap_free(ctx->last_child);
}

static void ctx_push(VisContext* ctx, bool is_last) {
    if (ctx->depth >= ctx->last_child_cap) {
        ctx->last_child_cap *= 2;
        ctx->last_child =
            static_cast<bool*>(vj_heap_realloc(ctx->last_child, ctx->last_child_cap * sizeof(bool)));
    }
    ctx->last_child[ctx->depth] = is_last;
    ctx->depth++;
}

static void ctx_pop(VisContext* ctx) {
    if (ctx->depth > 0) {
        ctx->depth--;
    }
}

// ============================================================================
// ANSI Color Codes
// ============================================================================

#define COLOR_RESET "\033[0m"
#define COLOR_NODE "\033[1;36m"     // Cyan bold
#define COLOR_KEYWORD "\033[1;35m"  // Magenta bold
#define COLOR_LITERAL "\033[0;33m"  // Yellow
#define COLOR_IDENT "\033[0;32m"    // Green
#define COLOR_OP "\033[0;31m"       // Red
#define COLOR_LOC "\033[0;90m"      // Gray

static const char* color(const VisContext* ctx, const char* code) {
    return (ctx->options->colorize) ? code : "";
}

// ============================================================================
// Default Options
// ============================================================================

ASTVisOptions ast_vis_default_options(void) {
    ASTVisOptions opts{};
    opts.format = AST_VIS_TEXT;
    opts.show_locations = false;
    opts.show_types = false;
    opts.colorize = false;
    opts.indent_width = 2;
    opts.max_depth = -1;
    opts.show_empty = false;
    return opts;
}

// ============================================================================
// Forward Declarations
// ============================================================================

static void vis_expr_text(VisContext* ctx, const ASTExpr* expr, bool is_last);
static void vis_stmt_text(VisContext* ctx, const ASTStmt* stmt, bool is_last);
static void vis_decl_text(VisContext* ctx, const ASTDecl* decl, bool is_last);

// Compact format forward declarations
static void vis_expr_compact(VisContext* ctx, const ASTExpr* expr);
static void vis_stmt_compact(VisContext* ctx, const ASTStmt* stmt);
static void vis_decl_compact(VisContext* ctx, const ASTDecl* decl);
static void vis_program_compact(VisContext* ctx, const ASTProgram* program);

// ============================================================================
// Text Tree Helpers
// ============================================================================

static void print_indent(VisContext* ctx) {
    for (int i = 0; i < ctx->depth; i++) {
        if (i == ctx->depth - 1) {
            fprintf(ctx->output, ctx->last_child[i] ? "└── " : "├── ");
        } else {
            fprintf(ctx->output, ctx->last_child[i] ? "    " : "│   ");
        }
    }
}

static void print_location(VisContext* ctx, vj::parser::ParserTokenLocation loc) {
    if (ctx->options->show_locations) {
        fprintf(ctx->output, " %s[%zu:%zu]%s", color(ctx, COLOR_LOC), loc.line, loc.column,
                color(ctx, COLOR_RESET));
    }
}

// ============================================================================
// Text Tree: Expression Visualization
// ============================================================================

static void vis_pattern_text(VisContext* ctx, const ASTPattern* pattern, bool is_last) {
    if (!pattern) return;
    print_indent(ctx);
    const char* name;
    switch (pattern->kind) {
        case PATTERN_WILDCARD: name = "WildcardPattern"; break;
        case PATTERN_LITERAL: name = "LiteralPattern"; break;
        case PATTERN_IDENTIFIER: name = "IdentifierPattern"; break;
        case PATTERN_ARRAY: name = "ArrayPattern"; break;
        case PATTERN_TUPLE: name = "TuplePattern"; break;
        case PATTERN_STRUCT: name = "StructPattern"; break;
        case PATTERN_VARIANT:
            name = pattern->as.variant.is_type_pattern ? "TypePattern" : "VariantPattern";
            break;
        case PATTERN_RANGE: name = "RangePattern"; break;
        case PATTERN_OR: name = "OrPattern"; break;
        case PATTERN_GUARD: name = "GuardPattern"; break;
        default: name = "Pattern"; break;
    }
    fprintf(ctx->output, "%s%s%s\n", color(ctx, COLOR_NODE), name,
            color(ctx, COLOR_RESET));
    ctx_push(ctx, is_last);
    switch (pattern->kind) {
        case PATTERN_LITERAL:
            vis_expr_text(ctx, pattern->as.literal.value, true);
            break;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                vis_pattern_text(ctx, pattern->as.array.elements[i],
                                 i + 1 == pattern->as.array.element_count &&
                                     (pattern->as.array.rest == nullptr));
            }
            if (pattern->as.array.rest) vis_pattern_text(ctx, pattern->as.array.rest, true);
            break;
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                vis_pattern_text(ctx, pattern->as.struct_pattern.fields[i].pattern,
                                 i + 1 == pattern->as.struct_pattern.field_count);
            }
            break;
        case PATTERN_VARIANT:
            vis_pattern_text(ctx, pattern->as.variant.inner, true);
            break;
        case PATTERN_RANGE:
            vis_expr_text(ctx, pattern->as.range.start, false);
            vis_expr_text(ctx, pattern->as.range.end, true);
            break;
        case PATTERN_OR:
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                vis_pattern_text(ctx, pattern->as.or_pattern.patterns[i],
                                 i + 1 == pattern->as.or_pattern.pattern_count);
            }
            break;
        case PATTERN_GUARD:
            vis_pattern_text(ctx, pattern->as.guard.pattern, false);
            vis_expr_text(ctx, pattern->as.guard.condition, true);
            break;
        case PATTERN_WILDCARD:
        case PATTERN_IDENTIFIER:
            break;
    }
    ctx_pop(ctx);
}

static void vis_expr_children(VisContext* ctx, const ASTExpr* expr) {
    switch (expr->type) {
        case EXPR_BINARY:
            vis_expr_text(ctx, expr->as.binary.left, false);
            vis_expr_text(ctx, expr->as.binary.right, true);
            break;
        case EXPR_UNARY:
            vis_expr_text(ctx, expr->as.unary.operand, true);
            break;
        case EXPR_GROUPING:
            vis_expr_text(ctx, expr->as.grouping.expr, true);
            break;
        case EXPR_CALL:
            vis_expr_text(ctx, expr->as.call.callee, expr->as.call.arg_count == 0);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                vis_expr_text(ctx, expr->as.call.arguments[i], i == expr->as.call.arg_count - 1);
            }
            break;
        case EXPR_INDEX:
            vis_expr_text(ctx, expr->as.index.array, false);
            vis_expr_text(ctx, expr->as.index.index, true);
            break;
        case EXPR_MEMBER:
            vis_expr_text(ctx, expr->as.member.object, true);
            break;
        case EXPR_SCOPE_ACCESS:
            vis_expr_text(ctx, expr->as.scope.object, true);
            break;
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t i = 0; i < expr->as.array.count; i++) {
                vis_expr_text(ctx, expr->as.array.elements[i], i == expr->as.array.count - 1);
            }
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
                vis_expr_text(ctx, expr->as.struct_lit.fields[i].value,
                              i + 1 == expr->as.struct_lit.field_count);
            }
            break;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
                vis_expr_text(ctx, expr->as.object_lit.fields[i].value,
                              i + 1 == expr->as.object_lit.field_count);
            }
            break;
        case EXPR_INTERPOLATED: {
            size_t remaining = 0;
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                if (!expr->as.interpolated.parts[i].is_literal) {
                    remaining++;
                }
            }
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                if (!expr->as.interpolated.parts[i].is_literal) {
                    remaining--;
                    vis_expr_text(ctx, expr->as.interpolated.parts[i].as.expr, remaining == 0);
                }
            }
            break;
        }
        case EXPR_TERNARY:
            vis_expr_text(ctx, expr->as.ternary.condition, false);
            vis_expr_text(ctx, expr->as.ternary.then_expr, false);
            vis_expr_text(ctx, expr->as.ternary.else_expr, true);
            break;
        case EXPR_ASSIGNMENT:
            vis_expr_text(ctx, expr->as.assign.target, false);
            vis_expr_text(ctx, expr->as.assign.value, true);
            break;
        case EXPR_DESTRUCT_ASSIGN:
            vis_expr_text(ctx, expr->as.destruct_assign.value, true);
            break;
        case EXPR_LAMBDA:
            if (expr->as.lambda.is_expression) {
                vis_expr_text(ctx, expr->as.lambda.body_expr, true);
            } else {
                vis_stmt_text(ctx, expr->as.lambda.body_block, true);
            }
            break;
        case EXPR_COMPTIME:
            if (expr->as.comptime.is_block) {
                vis_stmt_text(ctx, expr->as.comptime.block, true);
            } else {
                vis_expr_text(ctx, expr->as.comptime.expr, true);
            }
            break;
        case EXPR_MACRO_CALL:
            for (size_t i = 0; i < expr->as.macro_call.arg_count; i++) {
                vis_expr_text(ctx, expr->as.macro_call.args[i],
                              i + 1 == expr->as.macro_call.arg_count);
            }
            break;
        case EXPR_MATCH:
            vis_expr_text(ctx, expr->as.match.subject, expr->as.match.arm_count == 0);
            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                vis_pattern_text(ctx, expr->as.match.arms[i].pattern, false);
                if (expr->as.match.arms[i].is_block) {
                    vis_stmt_text(ctx, expr->as.match.arms[i].body,
                                  i + 1 == expr->as.match.arm_count);
                } else {
                    vis_expr_text(ctx, expr->as.match.arms[i].value,
                                  i + 1 == expr->as.match.arm_count);
                }
            }
            break;
        case EXPR_CAST:
            vis_expr_text(ctx, expr->as.cast.operand, true);
            break;
        default:
            break;
    }
}

static void vis_expr_text(VisContext* ctx, const ASTExpr* expr, bool is_last) {
    if (!expr) {
        if (ctx->options->show_empty) {
            print_indent(ctx);
            fprintf(ctx->output, "(null)\n");
        }
        return;
    }

    if (ctx->options->max_depth >= 0 && ctx->depth > ctx->options->max_depth) {
        print_indent(ctx);
        fprintf(ctx->output, "...\n");
        return;
    }

    print_indent(ctx);

    switch (expr->type) {
        case EXPR_INTEGER:
            fprintf(ctx->output, "%sIntegerLit%s: %s%lld%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_LITERAL), expr->as.integer_lit.value,
                    color(ctx, COLOR_RESET));
            break;

        case EXPR_FLOAT:
            fprintf(ctx->output, "%sFloatLit%s: %s%g%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_LITERAL), expr->as.float_lit.value,
                    color(ctx, COLOR_RESET));
            break;

        case EXPR_STRING:
            fprintf(ctx->output, "%sStringLit%s: %s\"%.*s\"%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_LITERAL),
                    (int)expr->as.string_lit.length, expr->as.string_lit.value,
                    color(ctx, COLOR_RESET));
            break;

        case EXPR_INTERPOLATED:
            fprintf(ctx->output, "%sInterpolatedString%s (parts: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), expr->as.interpolated.part_count);
            break;

        case EXPR_BOOL:
            fprintf(ctx->output, "%sBoolLit%s: %s%s%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_LITERAL),
                    expr->as.bool_lit.value ? "true" : "false", color(ctx, COLOR_RESET));
            break;

        case EXPR_NULL:
            fprintf(ctx->output, "%sNullLit%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;

        case EXPR_IDENTIFIER:
            fprintf(ctx->output, "%sIdentifier%s: %s%.*s%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_IDENT),
                    (int)expr->as.identifier.length, expr->as.identifier.name,
                    color(ctx, COLOR_RESET));
            break;

        case EXPR_BINARY:
            fprintf(ctx->output, "%sBinaryExpr%s: %s%s%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_OP),
                    vj::lexer::token_type_name_impl(expr->as.binary.op).data(), color(ctx, COLOR_RESET));
            break;

        case EXPR_UNARY:
            fprintf(ctx->output, "%sUnaryExpr%s: %s%s%s (%s)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_OP),
                    vj::lexer::token_type_name_impl(expr->as.unary.op).data(), color(ctx, COLOR_RESET),
                    expr->as.unary.prefix ? "prefix" : "postfix");
            break;

        case EXPR_GROUPING:
            fprintf(ctx->output, "%sGrouping%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;

        case EXPR_CALL:
            fprintf(ctx->output, "%sCallExpr%s (args: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), expr->as.call.arg_count);
            break;

        case EXPR_INDEX:
            fprintf(ctx->output, "%sIndexExpr%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;

        case EXPR_MEMBER:
            fprintf(ctx->output, "%sMemberExpr%s: .%s%.*s%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_IDENT),
                    (int)expr->as.member.member_length, expr->as.member.member,
                    color(ctx, COLOR_RESET));
            break;

        case EXPR_SCOPE_ACCESS:
            fprintf(ctx->output, "%sScopeAccess%s: ::%.*s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), (int)expr->as.scope.name_length,
                    expr->as.scope.name);
            break;

        case EXPR_ARRAY:
            fprintf(ctx->output, "%sArrayLit%s (elements: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), expr->as.array.count);
            break;

        case EXPR_TUPLE:
            fprintf(ctx->output, "%sTupleLit%s (elements: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), expr->as.array.count);
            break;

        case EXPR_STRUCT:
            fprintf(ctx->output, "%sStructLit%s: %.*s (fields: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), (int)expr->as.struct_lit.type_name_length,
                    expr->as.struct_lit.type_name, expr->as.struct_lit.field_count);
            break;

        case EXPR_OBJECT:
            fprintf(ctx->output, "%sObjectLit%s (fields: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), expr->as.object_lit.field_count);
            break;

        case EXPR_TERNARY:
            fprintf(ctx->output, "%sTernaryExpr%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET));
            break;

        case EXPR_ASSIGNMENT:
            fprintf(ctx->output, "%sAssignment%s: %s%s%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_OP),
                    vj::lexer::token_type_name_impl(expr->as.assign.op).data(), color(ctx, COLOR_RESET));
            break;

        case EXPR_DESTRUCT_ASSIGN:
            fprintf(ctx->output, "%sDestructAssignment%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET));
            break;

        case EXPR_LAMBDA:
            fprintf(ctx->output, "%sLambdaExpr%s (params: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), expr->as.lambda.param_count);
            break;

        case EXPR_COMPTIME:
            fprintf(ctx->output, "%sComptimeExpr%s (%s)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), expr->as.comptime.is_block ? "block" : "expr");
            break;

        case EXPR_MACRO_CALL:
            fprintf(ctx->output, "%sMacroCall%s: @%.*s (args: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), (int)expr->as.macro_call.name_length,
                    expr->as.macro_call.name, expr->as.macro_call.arg_count);
            break;

        case EXPR_MATCH:
            fprintf(ctx->output, "%sMatchExpr%s (arms: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), expr->as.match.arm_count);
            break;

        case EXPR_CAST:
            fprintf(ctx->output, "%sCastExpr%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;

        default:
            fprintf(ctx->output, "%sUnknownExpr%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET));
            break;
    }

    print_location(ctx, vj::parser::ParserTokenLocation::from_legacy(expr->location));
    fprintf(ctx->output, "\n");

    // Print children
    ctx_push(ctx, is_last);
    vis_expr_children(ctx, expr);

    ctx_pop(ctx);
}

// ============================================================================
// Text Tree: Statement Visualization
// ============================================================================

static void vis_stmt_label(VisContext* ctx, const ASTStmt* stmt) {
    switch (stmt->type) {
        case STMT_EXPRESSION:
            fprintf(ctx->output, "%sExprStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_BLOCK:
            fprintf(ctx->output, "%sBlockStmt%s (statements: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), stmt->as.block.count);
            break;
        case STMT_IF:
            fprintf(ctx->output, "%sIfStmt%s%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET),
                    stmt->as.if_stmt.else_branch ? " (has else)" : "");
            break;
        case STMT_WHILE:
            fprintf(ctx->output, "%sWhileStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_FOR:
            fprintf(ctx->output, "%sForStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_FOR_IN:
            fprintf(ctx->output, "%sForInStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_RETURN:
            fprintf(ctx->output, "%sReturnStmt%s%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), stmt->as.return_stmt.value ? "" : " (void)");
            break;
        case STMT_THROW:
            fprintf(ctx->output, "%sThrowStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_DEFER:
            fprintf(ctx->output, "%sDeferStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_BREAK:
            fprintf(ctx->output, "%sBreakStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_CONTINUE:
            fprintf(ctx->output, "%sContinueStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_EMPTY:
            fprintf(ctx->output, "%sEmptyStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_COMPTIME:
            fprintf(ctx->output, "%sComptimeStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_DECL:
            fprintf(ctx->output, "%sDeclStmt%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case STMT_TRY:
            fprintf(ctx->output, "%sTryStmt%s (catches: %zu)%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), stmt->as.try_catch.catch_count,
                    stmt->as.try_catch.finally_body ? " (finally)" : "");
            break;
        default:
            fprintf(ctx->output, "%sUnknownStmt%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET));
            break;
    }
}

static void vis_stmt_text(VisContext* ctx, const ASTStmt* stmt, bool is_last) {
    if (!stmt) {
        if (ctx->options->show_empty) {
            print_indent(ctx);
            fprintf(ctx->output, "(null)\n");
        }
        return;
    }

    if (ctx->options->max_depth >= 0 && ctx->depth > ctx->options->max_depth) {
        print_indent(ctx);
        fprintf(ctx->output, "...\n");
        return;
    }

    print_indent(ctx);

    vis_stmt_label(ctx, stmt);

    print_location(ctx, vj::parser::ParserTokenLocation::from_legacy(stmt->location));
    fprintf(ctx->output, "\n");

    // Print children
    ctx_push(ctx, is_last);

    switch (stmt->type) {
        case STMT_EXPRESSION:
            vis_expr_text(ctx, stmt->as.expression.expr, true);
            break;

        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                vis_stmt_text(ctx, stmt->as.block.statements[i], i == stmt->as.block.count - 1);
            }
            break;

        case STMT_IF:
            vis_expr_text(ctx, stmt->as.if_stmt.condition, false);
            vis_stmt_text(ctx, stmt->as.if_stmt.then_branch,
                          stmt->as.if_stmt.else_branch == nullptr);
            if (stmt->as.if_stmt.else_branch) {
                vis_stmt_text(ctx, stmt->as.if_stmt.else_branch, true);
            }
            break;

        case STMT_WHILE:
            vis_expr_text(ctx, stmt->as.while_stmt.condition, false);
            vis_stmt_text(ctx, stmt->as.while_stmt.body, true);
            break;

        case STMT_FOR:
            if (stmt->as.for_stmt.init) {
                vis_stmt_text(ctx, stmt->as.for_stmt.init, false);
            }
            if (stmt->as.for_stmt.condition) {
                vis_expr_text(ctx, stmt->as.for_stmt.condition, false);
            }
            if (stmt->as.for_stmt.increment) {
                vis_expr_text(ctx, stmt->as.for_stmt.increment, false);
            }
            vis_stmt_text(ctx, stmt->as.for_stmt.body, true);
            break;

        case STMT_FOR_IN:
            vis_expr_text(ctx, stmt->as.for_in.iterable, stmt->as.for_in.range_end == nullptr);
            if (stmt->as.for_in.range_end) vis_expr_text(ctx, stmt->as.for_in.range_end, false);
            vis_stmt_text(ctx, stmt->as.for_in.body, true);
            break;

        case STMT_RETURN:
            if (stmt->as.return_stmt.value) {
                vis_expr_text(ctx, stmt->as.return_stmt.value, true);
            }
            break;

        case STMT_THROW:
            vis_expr_text(ctx, stmt->as.throw_stmt.value, true);
            break;

        case STMT_DEFER:
            if (stmt->as.defer_stmt.stmt) {
                vis_stmt_text(ctx, stmt->as.defer_stmt.stmt, true);
            }
            break;

        case STMT_COMPTIME:
            vis_stmt_text(ctx, stmt->as.comptime.body, true);
            break;

        case STMT_DECL:
            vis_decl_text(ctx, stmt->as.decl_stmt.decl, true);
            break;

        case STMT_TRY:
            vis_stmt_text(ctx, stmt->as.try_catch.try_body,
                          stmt->as.try_catch.catch_count == 0 &&
                              stmt->as.try_catch.finally_body == nullptr);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                vis_stmt_text(ctx, stmt->as.try_catch.catch_clauses[i].body,
                              i + 1 == stmt->as.try_catch.catch_count &&
                                  stmt->as.try_catch.finally_body == nullptr);
            }
            if (stmt->as.try_catch.finally_body) {
                vis_stmt_text(ctx, stmt->as.try_catch.finally_body, true);
            }
            break;

        default:
            break;
    }

    ctx_pop(ctx);
}

// ============================================================================
// Text Tree: Declaration Visualization
// ============================================================================

static void vis_decl_label(VisContext* ctx, const ASTDecl* decl) {
    switch (decl->type) {
        case DECL_VARIABLE:
            fprintf(ctx->output, "%sVarDecl%s: %s%.*s%s%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_IDENT), (int)decl->as.var.name_length,
                    decl->as.var.name, color(ctx, COLOR_RESET), decl->as.var.is_mutable ? " (mut)" : "");
            break;
        case DECL_FUNCTION:
            fprintf(ctx->output, "%sFuncDecl%s: %s%.*s%s (params: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_IDENT), (int)decl->as.func.name_length,
                    decl->as.func.name, color(ctx, COLOR_RESET), decl->as.func.param_count);
            if (decl->as.func.return_type) {
                fprintf(ctx->output, " -> %.*s", (int)decl->as.func.return_type_length,
                        decl->as.func.return_type);
            }
            break;
        case DECL_STRUCT:
            fprintf(ctx->output, "%sStructDecl%s: %s%.*s%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), color(ctx, COLOR_IDENT),
                    (int)decl->as.struct_decl.name_length, decl->as.struct_decl.name,
                    color(ctx, COLOR_RESET));
            if (decl->as.struct_decl.type_param_count > 0) {
                fprintf(ctx->output, "<");
                for (size_t i = 0; i < decl->as.struct_decl.type_param_count; i++) {
                    fprintf(ctx->output, "%s%s", decl->as.struct_decl.type_params[i].name,
                            i < decl->as.struct_decl.type_param_count - 1 ? ", " : "");
                }
                fprintf(ctx->output, ">");
            }
            fprintf(ctx->output, " (%zu fields, %zu methods)", decl->as.struct_decl.field_count,
                    decl->as.struct_decl.method_count);
            break;
        case DECL_ENUM:
            fprintf(ctx->output, "%sEnumDecl%s: %.*s (variants: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), (int)decl->as.enum_decl.name_length,
                    decl->as.enum_decl.name, decl->as.enum_decl.variant_count);
            break;
        case DECL_INTERFACE:
            fprintf(ctx->output, "%sInterfaceDecl%s: %s%.*s%s (%zu methods, %zu fields)",
                    color(ctx, COLOR_NODE), color(ctx, COLOR_RESET), color(ctx, COLOR_IDENT),
                    (int)decl->as.interface_decl.name_length, decl->as.interface_decl.name,
                    color(ctx, COLOR_RESET), decl->as.interface_decl.method_count,
                    decl->as.interface_decl.field_count);
            break;
        case DECL_IMPL:
            fprintf(ctx->output, "%sImplDecl%s: %s%.*s%s (%zu methods)",
                    color(ctx, COLOR_NODE), color(ctx, COLOR_RESET), color(ctx, COLOR_IDENT),
                    (int)decl->as.impl.type_name_length, decl->as.impl.type_name,
                    color(ctx, COLOR_RESET), decl->as.impl.method_count);
            if (decl->as.impl.interface_name && decl->as.impl.interface_name_length > 0) {
                fprintf(ctx->output, " for %.*s", (int)decl->as.impl.interface_name_length,
                        decl->as.impl.interface_name);
            }
            break;
        case DECL_DESTRUCTURE:
            fprintf(ctx->output, "%sDestructureDecl%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case DECL_MACRO:
            fprintf(ctx->output, "%sMacroDecl%s: %.*s (params: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), (int)decl->as.macro.name_length,
                    decl->as.macro.name, decl->as.macro.param_count);
            break;
        case DECL_IMPORT:
            fprintf(ctx->output, "%sImportDecl%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case DECL_EXPORT:
            fprintf(ctx->output, "%sExportDecl%s", color(ctx, COLOR_NODE), color(ctx, COLOR_RESET));
            break;
        case DECL_MODULE:
            fprintf(ctx->output, "%sModuleDecl%s: %.*s (decls: %zu)", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), (int)decl->as.module.name_length,
                    decl->as.module.name, decl->as.module.decl_count);
            break;
        case DECL_TYPE_ALIAS:
            fprintf(ctx->output, "%sTypeAliasDecl%s: %.*s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET), (int)decl->as.type_alias.name_length,
                    decl->as.type_alias.name);
            break;
        default:
            fprintf(ctx->output, "%sUnknownDecl%s", color(ctx, COLOR_NODE),
                    color(ctx, COLOR_RESET));
            break;
    }
}

static void vis_decl_text(VisContext* ctx, const ASTDecl* decl, bool is_last) {
    if (!decl) {
        if (ctx->options->show_empty) {
            print_indent(ctx);
            fprintf(ctx->output, "(null)\n");
        }
        return;
    }

    print_indent(ctx);

    vis_decl_label(ctx, decl);

    print_location(ctx, vj::parser::ParserTokenLocation::from_legacy(decl->location));
    fprintf(ctx->output, "\n");

    // Print children
    ctx_push(ctx, is_last);

    switch (decl->type) {
        case DECL_VARIABLE:
            if (decl->as.var.initializer) {
                vis_expr_text(ctx, decl->as.var.initializer, true);
            }
            break;

        case DECL_FUNCTION:
            // Print parameters
            for (size_t i = 0; i < decl->as.func.param_count; i++) {
                print_indent(ctx);
                fprintf(ctx->output, "Param: %s%.*s%s", color(ctx, COLOR_IDENT),
                        (int)decl->as.func.params[i].name_length, decl->as.func.params[i].name,
                        color(ctx, COLOR_RESET));
                if (decl->as.func.params[i].type_name) {
                    fprintf(ctx->output, ": %.*s", (int)decl->as.func.params[i].type_name_length,
                            decl->as.func.params[i].type_name);
                }
                fprintf(ctx->output, "\n");
            }
            // Print body
            if (decl->as.func.body) {
                vis_stmt_text(ctx, decl->as.func.body, true);
            }
            break;

        case DECL_STRUCT:
            for (size_t i = 0; i < decl->as.struct_decl.field_count; i++) {
                if (decl->as.struct_decl.fields[i].default_value) {
                    vis_expr_text(ctx, decl->as.struct_decl.fields[i].default_value, false);
                }
            }
            for (size_t i = 0; i < decl->as.struct_decl.method_count; i++) {
                vis_decl_text(ctx, decl->as.struct_decl.methods[i],
                              i + 1 == decl->as.struct_decl.method_count &&
                                  decl->as.struct_decl.accessor_count == 0);
            }
            for (size_t i = 0; i < decl->as.struct_decl.accessor_count; i++) {
                vis_stmt_text(ctx, decl->as.struct_decl.accessors[i].body,
                              i + 1 == decl->as.struct_decl.accessor_count);
            }
            break;

        case DECL_ENUM:
            for (size_t i = 0; i < decl->as.enum_decl.variant_count; i++) {
                ASTEnumVariant const* variant = &decl->as.enum_decl.variants[i];
                for (size_t j = 0; j < variant->field_count; j++) {
                    if (variant->fields[j].default_value) {
                        vis_expr_text(ctx, variant->fields[j].default_value,
                                      i + 1 == decl->as.enum_decl.variant_count &&
                                          j + 1 == variant->field_count);
                    }
                }
            }
            break;

        case DECL_IMPL:
            for (size_t i = 0; i < decl->as.impl.method_count; i++) {
                vis_decl_text(ctx, decl->as.impl.methods[i],
                              i + 1 == decl->as.impl.method_count);
            }
            break;

        case DECL_DESTRUCTURE:
            vis_expr_text(ctx, decl->as.destruct.initializer, true);
            break;

        case DECL_MACRO:
            vis_stmt_text(ctx, decl->as.macro.body, true);
            break;

        case DECL_EXPORT:
            if (decl->as.export_decl && decl->as.export_decl->kind == EXPORT_DECLARATION) {
                vis_decl_text(ctx, decl->as.export_decl->as.decl.declaration, true);
            }
            break;

        case DECL_MODULE:
            for (size_t i = 0; i < decl->as.module.decl_count; i++) {
                vis_decl_text(ctx, decl->as.module.declarations[i],
                              i + 1 == decl->as.module.decl_count);
            }
            break;

        default:
            break;
    }

    ctx_pop(ctx);
}

// ============================================================================
// Text Tree: Program Visualization
// ============================================================================

static void vis_program_text(VisContext* ctx, const ASTProgram* program) {
    fprintf(ctx->output, "%sProgram%s (decls: %zu, stmts: %zu)\n", color(ctx, COLOR_NODE),
            color(ctx, COLOR_RESET), program->decl_count, program->stmt_count);

    size_t const total = program->decl_count + program->stmt_count;
    size_t index = 0;

    for (size_t i = 0; i < program->decl_count; i++) {
        index++;
        vis_decl_text(ctx, program->declarations[i], index == total);
    }

    for (size_t i = 0; i < program->stmt_count; i++) {
        index++;
        vis_stmt_text(ctx, program->statements[i], index == total);
    }
}

// ============================================================================
// DOT Format Implementation
// ============================================================================

static int vis_expr_dot(VisContext* ctx, const ASTExpr* expr);
static int vis_stmt_dot(VisContext* ctx, const ASTStmt* stmt);
static int vis_decl_dot(VisContext* ctx, const ASTDecl* decl);

static int vis_expr_dot(VisContext* ctx, const ASTExpr* expr) {
    if (!expr) {
        return -1;
    }

    int const id = ctx->node_id++;

    switch (expr->type) {
        case EXPR_INTEGER:
            fprintf(ctx->output, "  n%d [label=\"Integer\\n%lld\"];\n", id,
                    expr->as.integer_lit.value);
            break;
        case EXPR_FLOAT:
            fprintf(ctx->output, "  n%d [label=\"Float\\n%g\"];\n", id, expr->as.float_lit.value);
            break;
        case EXPR_STRING:
            fprintf(ctx->output, "  n%d [label=\"String\\n\\\"%.*s\\\"\"];\n", id,
                    (int)expr->as.string_lit.length, expr->as.string_lit.value);
            break;
        case EXPR_BOOL:
            fprintf(ctx->output, "  n%d [label=\"Bool\\n%s\"];\n", id,
                    expr->as.bool_lit.value ? "true" : "false");
            break;
        case EXPR_NULL:
            fprintf(ctx->output, "  n%d [label=\"null\"];\n", id);
            break;
        case EXPR_IDENTIFIER:
            fprintf(ctx->output, "  n%d [label=\"Ident\\n%.*s\"];\n", id,
                    (int)expr->as.identifier.length, expr->as.identifier.name);
            break;
        case EXPR_BINARY: {
            fprintf(ctx->output, "  n%d [label=\"Binary\\n%s\"];\n", id,
                    vj::lexer::token_type_name_impl(expr->as.binary.op).data());
            int const left = vis_expr_dot(ctx, expr->as.binary.left);
            int const right = vis_expr_dot(ctx, expr->as.binary.right);
            if (left >= 0) {
                fprintf(ctx->output, "  n%d -> n%d [label=\"L\"];\n", id, left);
            }
            if (right >= 0) {
                fprintf(ctx->output, "  n%d -> n%d [label=\"R\"];\n", id, right);
            }
            break;
        }
        case EXPR_UNARY: {
            fprintf(ctx->output, "  n%d [label=\"Unary\\n%s\"];\n", id,
                    vj::lexer::token_type_name_impl(expr->as.unary.op).data());
            int const op = vis_expr_dot(ctx, expr->as.unary.operand);
            if (op >= 0) {
                fprintf(ctx->output, "  n%d -> n%d;\n", id, op);
            }
            break;
        }
        case EXPR_CALL: {
            fprintf(ctx->output, "  n%d [label=\"Call\"];\n", id);
            int const callee = vis_expr_dot(ctx, expr->as.call.callee);
            if (callee >= 0) {
                fprintf(ctx->output, "  n%d -> n%d [label=\"fn\"];\n", id, callee);
            }
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                int const arg = vis_expr_dot(ctx, expr->as.call.arguments[i]);
                if (arg >= 0) {
                    fprintf(ctx->output, "  n%d -> n%d [label=\"arg%zu\"];\n", id, arg, i);
                }
            }
            break;
        }
        default:
            fprintf(ctx->output, "  n%d [label=\"Expr\\n%s\"];\n", id,
                    ast_expr_type_name(expr->type));
            break;
    }

    return id;
}

static int vis_stmt_dot(VisContext* ctx, const ASTStmt* stmt) {
    if (!stmt) {
        return -1;
    }

    int const id = ctx->node_id++;

    switch (stmt->type) {
        case STMT_EXPRESSION: {
            fprintf(ctx->output, "  n%d [label=\"ExprStmt\" shape=box];\n", id);
            int const expr = vis_expr_dot(ctx, stmt->as.expression.expr);
            if (expr >= 0) {
                fprintf(ctx->output, "  n%d -> n%d;\n", id, expr);
            }
            break;
        }
        case STMT_BLOCK: {
            fprintf(ctx->output, "  n%d [label=\"Block\" shape=box];\n", id);
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                int const s = vis_stmt_dot(ctx, stmt->as.block.statements[i]);
                if (s >= 0) {
                    fprintf(ctx->output, "  n%d -> n%d;\n", id, s);
                }
            }
            break;
        }
        case STMT_IF: {
            fprintf(ctx->output, "  n%d [label=\"If\" shape=diamond];\n", id);
            int const cond = vis_expr_dot(ctx, stmt->as.if_stmt.condition);
            int const then = vis_stmt_dot(ctx, stmt->as.if_stmt.then_branch);
            int const els = vis_stmt_dot(ctx, stmt->as.if_stmt.else_branch);
            if (cond >= 0) {
                fprintf(ctx->output, "  n%d -> n%d [label=\"cond\"];\n", id, cond);
            }
            if (then >= 0) {
                fprintf(ctx->output, "  n%d -> n%d [label=\"then\"];\n", id, then);
            }
            if (els >= 0) {
                fprintf(ctx->output, "  n%d -> n%d [label=\"else\"];\n", id, els);
            }
            break;
        }
        case STMT_WHILE: {
            fprintf(ctx->output, "  n%d [label=\"While\" shape=box];\n", id);
            int const cond = vis_expr_dot(ctx, stmt->as.while_stmt.condition);
            int const body = vis_stmt_dot(ctx, stmt->as.while_stmt.body);
            if (cond >= 0) {
                fprintf(ctx->output, "  n%d -> n%d [label=\"cond\"];\n", id, cond);
            }
            if (body >= 0) {
                fprintf(ctx->output, "  n%d -> n%d [label=\"body\"];\n", id, body);
            }
            break;
        }
        case STMT_RETURN: {
            fprintf(ctx->output, "  n%d [label=\"Return\" shape=box];\n", id);
            if (stmt->as.return_stmt.value) {
                int const val = vis_expr_dot(ctx, stmt->as.return_stmt.value);
                if (val >= 0) {
                    fprintf(ctx->output, "  n%d -> n%d;\n", id, val);
                }
            }
            break;
        }
        default:
            fprintf(ctx->output, "  n%d [label=\"%s\" shape=box];\n", id,
                    ast_stmt_type_name(stmt->type));
            break;
    }

    return id;
}

static int vis_decl_dot(VisContext* ctx, const ASTDecl* decl) {
    if (!decl) {
        return -1;
    }

    int const id = ctx->node_id++;

    switch (decl->type) {
        case DECL_VARIABLE: {
            fprintf(
                ctx->output,
                "  n%d [label=\"VarDecl\\n%.*s\" shape=box style=filled fillcolor=lightblue];\n",
                id, (int)decl->as.var.name_length, decl->as.var.name);
            if (decl->as.var.initializer) {
                int const init = vis_expr_dot(ctx, decl->as.var.initializer);
                if (init >= 0) {
                    fprintf(ctx->output, "  n%d -> n%d [label=\"init\"];\n", id, init);
                }
            }
            break;
        }
        case DECL_FUNCTION: {
            fprintf(
                ctx->output,
                "  n%d [label=\"FuncDecl\\n%.*s\" shape=box style=filled fillcolor=lightgreen];\n",
                id, (int)decl->as.func.name_length, decl->as.func.name);
            if (decl->as.func.body) {
                int const body = vis_stmt_dot(ctx, decl->as.func.body);
                if (body >= 0) {
                    fprintf(ctx->output, "  n%d -> n%d [label=\"body\"];\n", id, body);
                }
            }
            break;
        }
        default:
            fprintf(ctx->output, "  n%d [label=\"%s\" shape=box];\n", id,
                    ast_decl_type_name(decl->type));
            break;
    }

    return id;
}

static void vis_program_dot(VisContext* ctx, const ASTProgram* program) {
    fprintf(ctx->output, "digraph AST {\n");
    fprintf(ctx->output, "  rankdir=TB;\n");
    fprintf(ctx->output, "  node [fontname=\"Helvetica\"];\n");
    fprintf(ctx->output, "  edge [fontname=\"Helvetica\" fontsize=10];\n\n");

    int const root = ctx->node_id++;
    fprintf(ctx->output,
            "  n%d [label=\"Program\" shape=doubleoctagon style=filled fillcolor=lightyellow];\n",
            root);

    for (size_t i = 0; i < program->decl_count; i++) {
        int const d = vis_decl_dot(ctx, program->declarations[i]);
        if (d >= 0) {
            fprintf(ctx->output, "  n%d -> n%d;\n", root, d);
        }
    }

    for (size_t i = 0; i < program->stmt_count; i++) {
        int const s = vis_stmt_dot(ctx, program->statements[i]);
        if (s >= 0) {
            fprintf(ctx->output, "  n%d -> n%d;\n", root, s);
        }
    }

    fprintf(ctx->output, "}\n");
}

// ============================================================================
// JSON Format Implementation
// ============================================================================

static void print_json_indent(VisContext* ctx) {
    for (int i = 0; i < ctx->depth; i++) {
        fprintf(ctx->output, "  ");
    }
}

static void vis_expr_json(VisContext* ctx, const ASTExpr* expr);
static void vis_stmt_json(VisContext* ctx, const ASTStmt* stmt);
static void vis_decl_json(VisContext* ctx, const ASTDecl* decl);

static void vis_expr_json(VisContext* ctx, const ASTExpr* expr) {
    if (!expr) {
        fprintf(ctx->output, "null");
        return;
    }

    fprintf(ctx->output, "{\n");
    ctx->depth++;

    print_json_indent(ctx);
    fprintf(ctx->output, "\"type\": \"%s\"", ast_expr_type_name(expr->type));

    if (ctx->options->show_locations) {
        fprintf(ctx->output, ",\n");
        print_json_indent(ctx);
        fprintf(ctx->output, "\"location\": {\"line\": %zu, \"column\": %zu}", expr->location.line,
                expr->location.column);
    }

    switch (expr->type) {
        case EXPR_INTEGER:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"value\": %lld", expr->as.integer_lit.value);
            break;
        case EXPR_FLOAT:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"value\": %g", expr->as.float_lit.value);
            break;
        case EXPR_STRING:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"value\": \"%.*s\"", (int)expr->as.string_lit.length,
                    expr->as.string_lit.value);
            break;
        case EXPR_BOOL:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"value\": %s", expr->as.bool_lit.value ? "true" : "false");
            break;
        case EXPR_IDENTIFIER:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"name\": \"%.*s\"", (int)expr->as.identifier.length,
                    expr->as.identifier.name);
            break;
        case EXPR_BINARY:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"operator\": \"%s\",\n",
                    vj::lexer::token_type_name_impl(expr->as.binary.op).data());
            print_json_indent(ctx);
            fprintf(ctx->output, "\"left\": ");
            vis_expr_json(ctx, expr->as.binary.left);
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"right\": ");
            vis_expr_json(ctx, expr->as.binary.right);
            break;
        case EXPR_UNARY:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"operator\": \"%s\",\n",
                    vj::lexer::token_type_name_impl(expr->as.unary.op).data());
            print_json_indent(ctx);
            fprintf(ctx->output, "\"prefix\": %s,\n", expr->as.unary.prefix ? "true" : "false");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"operand\": ");
            vis_expr_json(ctx, expr->as.unary.operand);
            break;
        case EXPR_CALL:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"callee\": ");
            vis_expr_json(ctx, expr->as.call.callee);
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"typeArgumentCount\": %zu,\n", expr->as.call.type_arg_count);
            print_json_indent(ctx);
            fprintf(ctx->output, "\"arguments\": [");
            if (expr->as.call.arg_count > 0) {
                fprintf(ctx->output, "\n");
                ctx->depth++;
                for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                    print_json_indent(ctx);
                    vis_expr_json(ctx, expr->as.call.arguments[i]);
                    if (i < expr->as.call.arg_count - 1) {
                        fprintf(ctx->output, ",");
                    }
                    fprintf(ctx->output, "\n");
                }
                ctx->depth--;
                print_json_indent(ctx);
            }
            fprintf(ctx->output, "]");
            break;
        default:
            break;
    }

    fprintf(ctx->output, "\n");
    ctx->depth--;
    print_json_indent(ctx);
    fprintf(ctx->output, "}");
}

static void vis_stmt_json(VisContext* ctx, const ASTStmt* stmt) {
    if (!stmt) {
        fprintf(ctx->output, "null");
        return;
    }

    fprintf(ctx->output, "{\n");
    ctx->depth++;

    print_json_indent(ctx);
    fprintf(ctx->output, "\"type\": \"%s\"", ast_stmt_type_name(stmt->type));

    switch (stmt->type) {
        case STMT_EXPRESSION:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"expression\": ");
            vis_expr_json(ctx, stmt->as.expression.expr);
            break;
        case STMT_BLOCK:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"statements\": [\n");
            ctx->depth++;
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                print_json_indent(ctx);
                vis_stmt_json(ctx, stmt->as.block.statements[i]);
                if (i < stmt->as.block.count - 1) {
                    fprintf(ctx->output, ",");
                }
                fprintf(ctx->output, "\n");
            }
            ctx->depth--;
            print_json_indent(ctx);
            fprintf(ctx->output, "]");
            break;
        case STMT_IF:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"condition\": ");
            vis_expr_json(ctx, stmt->as.if_stmt.condition);
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"then\": ");
            vis_stmt_json(ctx, stmt->as.if_stmt.then_branch);
            if (stmt->as.if_stmt.else_branch) {
                fprintf(ctx->output, ",\n");
                print_json_indent(ctx);
                fprintf(ctx->output, "\"else\": ");
                vis_stmt_json(ctx, stmt->as.if_stmt.else_branch);
            }
            break;
        case STMT_DECL:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"declaration\": ");
            vis_decl_json(ctx, stmt->as.decl_stmt.decl);
            break;
        case STMT_RETURN:
            if (stmt->as.return_stmt.value) {
                fprintf(ctx->output, ",\n");
                print_json_indent(ctx);
                fprintf(ctx->output, "\"value\": ");
                vis_expr_json(ctx, stmt->as.return_stmt.value);
            }
            break;
        default:
            break;
    }

    fprintf(ctx->output, "\n");
    ctx->depth--;
    print_json_indent(ctx);
    fprintf(ctx->output, "}");
}

static void vis_decl_json(VisContext* ctx, const ASTDecl* decl) {
    if (!decl) {
        fprintf(ctx->output, "null");
        return;
    }

    fprintf(ctx->output, "{\n");
    ctx->depth++;

    print_json_indent(ctx);
    fprintf(ctx->output, "\"type\": \"%s\"", ast_decl_type_name(decl->type));

    switch (decl->type) {
        case DECL_VARIABLE:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"name\": \"%.*s\",\n", (int)decl->as.var.name_length,
                    decl->as.var.name);
            print_json_indent(ctx);
            fprintf(ctx->output, "\"mutable\": %s", decl->as.var.is_mutable ? "true" : "false");
            if (decl->as.var.initializer) {
                fprintf(ctx->output, ",\n");
                print_json_indent(ctx);
                fprintf(ctx->output, "\"initializer\": ");
                vis_expr_json(ctx, decl->as.var.initializer);
            }
            break;
        case DECL_FUNCTION:
            fprintf(ctx->output, ",\n");
            print_json_indent(ctx);
            fprintf(ctx->output, "\"name\": \"%.*s\",\n", (int)decl->as.func.name_length,
                    decl->as.func.name);
            print_json_indent(ctx);
            fprintf(ctx->output, "\"params\": [");
            for (size_t i = 0; i < decl->as.func.param_count; i++) {
                fprintf(ctx->output, "\"%.*s\"", (int)decl->as.func.params[i].name_length,
                        decl->as.func.params[i].name);
                if (i < decl->as.func.param_count - 1) {
                    fprintf(ctx->output, ", ");
                }
            }
            fprintf(ctx->output, "]");
            if (decl->as.func.body) {
                fprintf(ctx->output, ",\n");
                print_json_indent(ctx);
                fprintf(ctx->output, "\"body\": ");
                vis_stmt_json(ctx, decl->as.func.body);
            }
            break;
        default:
            break;
    }

    fprintf(ctx->output, "\n");
    ctx->depth--;
    print_json_indent(ctx);
    fprintf(ctx->output, "}");
}

static void vis_program_json(VisContext* ctx, const ASTProgram* program) {
    fprintf(ctx->output, "{\n");
    ctx->depth++;

    print_json_indent(ctx);
    fprintf(ctx->output, "\"type\": \"Program\",\n");

    print_json_indent(ctx);
    fprintf(ctx->output, "\"declarations\": [\n");
    ctx->depth++;
    for (size_t i = 0; i < program->decl_count; i++) {
        print_json_indent(ctx);
        vis_decl_json(ctx, program->declarations[i]);
        if (i < program->decl_count - 1) {
            fprintf(ctx->output, ",");
        }
        fprintf(ctx->output, "\n");
    }
    ctx->depth--;
    print_json_indent(ctx);
    fprintf(ctx->output, "],\n");

    print_json_indent(ctx);
    fprintf(ctx->output, "\"statements\": [\n");
    ctx->depth++;
    for (size_t i = 0; i < program->stmt_count; i++) {
        print_json_indent(ctx);
        vis_stmt_json(ctx, program->statements[i]);
        if (i < program->stmt_count - 1) {
            fprintf(ctx->output, ",");
        }
        fprintf(ctx->output, "\n");
    }
    ctx->depth--;
    print_json_indent(ctx);
    fprintf(ctx->output, "]\n");

    ctx->depth--;
    fprintf(ctx->output, "}\n");
}

// ============================================================================
// Compact Format (S-expression style)
// ============================================================================

static void vis_expr_compact(VisContext* ctx, const ASTExpr* expr) {
    if (!expr) {
        fprintf(ctx->output, "nil");
        return;
    }

    switch (expr->type) {
        case EXPR_INTEGER:
            fprintf(ctx->output, "%lld", expr->as.integer_lit.value);
            break;
        case EXPR_FLOAT:
            fprintf(ctx->output, "%g", expr->as.float_lit.value);
            break;
        case EXPR_STRING:
            fprintf(ctx->output, "\"%.*s\"", (int)expr->as.string_lit.length,
                    expr->as.string_lit.value);
            break;
        case EXPR_BOOL:
            fprintf(ctx->output, "%s", expr->as.bool_lit.value ? "true" : "false");
            break;
        case EXPR_NULL:
            fprintf(ctx->output, "nil");
            break;
        case EXPR_IDENTIFIER:
            fprintf(ctx->output, "%.*s", (int)expr->as.identifier.length, expr->as.identifier.name);
            break;
        case EXPR_BINARY:
            fprintf(ctx->output, "(%s ", vj::lexer::token_type_name_impl(expr->as.binary.op).data());
            vis_expr_compact(ctx, expr->as.binary.left);
            fprintf(ctx->output, " ");
            vis_expr_compact(ctx, expr->as.binary.right);
            fprintf(ctx->output, ")");
            break;
        case EXPR_UNARY:
            fprintf(ctx->output, "(%s ", vj::lexer::token_type_name_impl(expr->as.unary.op).data());
            vis_expr_compact(ctx, expr->as.unary.operand);
            fprintf(ctx->output, ")");
            break;
        case EXPR_CALL:
            fprintf(ctx->output, "(call ");
            vis_expr_compact(ctx, expr->as.call.callee);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                fprintf(ctx->output, " ");
                vis_expr_compact(ctx, expr->as.call.arguments[i]);
            }
            fprintf(ctx->output, ")");
            break;
        case EXPR_MEMBER:
            fprintf(ctx->output, "(. ");
            vis_expr_compact(ctx, expr->as.member.object);
            fprintf(ctx->output, " %.*s)", (int)expr->as.member.member_length,
                    expr->as.member.member);
            break;
        case EXPR_INDEX:
            fprintf(ctx->output, "([] ");
            vis_expr_compact(ctx, expr->as.index.array);
            fprintf(ctx->output, " ");
            vis_expr_compact(ctx, expr->as.index.index);
            fprintf(ctx->output, ")");
            break;
        case EXPR_ARRAY:
            fprintf(ctx->output, "[");
            for (size_t i = 0; i < expr->as.array.count; i++) {
                if (i > 0) {
                    fprintf(ctx->output, " ");
                }
                vis_expr_compact(ctx, expr->as.array.elements[i]);
            }
            fprintf(ctx->output, "]");
            break;
        case EXPR_LAMBDA:
            fprintf(ctx->output, "(fn (");
            for (size_t i = 0; i < expr->as.lambda.param_count; i++) {
                if (i > 0) {
                    fprintf(ctx->output, " ");
                }
                fprintf(ctx->output, "%.*s", (int)expr->as.lambda.params[i].name_length,
                        expr->as.lambda.params[i].name);
            }
            fprintf(ctx->output, ") ");
            if (expr->as.lambda.body_expr) {
                vis_expr_compact(ctx, expr->as.lambda.body_expr);
            } else {
                fprintf(ctx->output, "{...}");
            }
            fprintf(ctx->output, ")");
            break;
        case EXPR_GROUPING:
            vis_expr_compact(ctx, expr->as.grouping.expr);
            break;
        case EXPR_TERNARY:
            fprintf(ctx->output, "(?: ");
            vis_expr_compact(ctx, expr->as.ternary.condition);
            fprintf(ctx->output, " ");
            vis_expr_compact(ctx, expr->as.ternary.then_expr);
            fprintf(ctx->output, " ");
            vis_expr_compact(ctx, expr->as.ternary.else_expr);
            fprintf(ctx->output, ")");
            break;
        case EXPR_ASSIGNMENT:
            fprintf(ctx->output, "(= ");
            vis_expr_compact(ctx, expr->as.assign.target);
            fprintf(ctx->output, " ");
            vis_expr_compact(ctx, expr->as.assign.value);
            fprintf(ctx->output, ")");
            break;
        default:
            fprintf(ctx->output, "(expr:%d)", static_cast<int>(expr->type));
            break;
    }
}

static void vis_stmt_compact(VisContext* ctx, const ASTStmt* stmt) {
    if (!stmt) {
        fprintf(ctx->output, "(nil)");
        return;
    }

    switch (stmt->type) {
        case STMT_EXPRESSION:
            vis_expr_compact(ctx, stmt->as.expression.expr);
            break;
        case STMT_BLOCK:
            fprintf(ctx->output, "(block");
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                fprintf(ctx->output, " ");
                vis_stmt_compact(ctx, stmt->as.block.statements[i]);
            }
            fprintf(ctx->output, ")");
            break;
        case STMT_IF:
            fprintf(ctx->output, "(if ");
            vis_expr_compact(ctx, stmt->as.if_stmt.condition);
            fprintf(ctx->output, " ");
            vis_stmt_compact(ctx, stmt->as.if_stmt.then_branch);
            if (stmt->as.if_stmt.else_branch) {
                fprintf(ctx->output, " ");
                vis_stmt_compact(ctx, stmt->as.if_stmt.else_branch);
            }
            fprintf(ctx->output, ")");
            break;
        case STMT_WHILE:
            fprintf(ctx->output, "(while ");
            vis_expr_compact(ctx, stmt->as.while_stmt.condition);
            fprintf(ctx->output, " ");
            vis_stmt_compact(ctx, stmt->as.while_stmt.body);
            fprintf(ctx->output, ")");
            break;
        case STMT_FOR:
            fprintf(ctx->output, "(for ");
            if (stmt->as.for_stmt.init) {
                vis_stmt_compact(ctx, stmt->as.for_stmt.init);
                fprintf(ctx->output, " ");
            }
            if (stmt->as.for_stmt.condition) {
                vis_expr_compact(ctx, stmt->as.for_stmt.condition);
            }
            fprintf(ctx->output, " ");
            vis_stmt_compact(ctx, stmt->as.for_stmt.body);
            fprintf(ctx->output, ")");
            break;
        case STMT_RETURN:
            fprintf(ctx->output, "(return");
            if (stmt->as.return_stmt.value) {
                fprintf(ctx->output, " ");
                vis_expr_compact(ctx, stmt->as.return_stmt.value);
            }
            fprintf(ctx->output, ")");
            break;
        case STMT_BREAK:
            fprintf(ctx->output, "(break)");
            break;
        case STMT_CONTINUE:
            fprintf(ctx->output, "(continue)");
            break;
        case STMT_DECL:
            fprintf(ctx->output, "(decl ");
            vis_decl_compact(ctx, stmt->as.decl_stmt.decl);
            fprintf(ctx->output, ")");
            break;
        default:
            fprintf(ctx->output, "(stmt:%d)", static_cast<int>(stmt->type));
            break;
    }
}

static void vis_decl_compact(VisContext* ctx, const ASTDecl* decl) {
    if (!decl) {
        fprintf(ctx->output, "(nil)");
        return;
    }

    switch (decl->type) {
        case DECL_VARIABLE:
            fprintf(ctx->output, "(%s %.*s", decl->as.var.is_mutable ? "mut" : "let",
                    (int)decl->as.var.name_length, decl->as.var.name);
            if (decl->as.var.initializer) {
                fprintf(ctx->output, " ");
                vis_expr_compact(ctx, decl->as.var.initializer);
            }
            fprintf(ctx->output, ")");
            break;
        case DECL_FUNCTION:
            fprintf(ctx->output, "(fn %.*s (", (int)decl->as.func.name_length, decl->as.func.name);
            for (size_t i = 0; i < decl->as.func.param_count; i++) {
                if (i > 0) {
                    fprintf(ctx->output, " ");
                }
                fprintf(ctx->output, "%.*s", (int)decl->as.func.params[i].name_length,
                        decl->as.func.params[i].name);
            }
            fprintf(ctx->output, ")");
            if (decl->as.func.body) {
                fprintf(ctx->output, " ");
                vis_stmt_compact(ctx, decl->as.func.body);
            }
            fprintf(ctx->output, ")");
            break;
        case DECL_STRUCT:
            fprintf(ctx->output, "(struct %.*s", (int)decl->as.struct_decl.name_length,
                    decl->as.struct_decl.name);
            if (decl->as.struct_decl.type_param_count > 0) {
                fprintf(ctx->output, "<");
                for (size_t i = 0; i < decl->as.struct_decl.type_param_count; i++) {
                    if (i > 0) {
                        fprintf(ctx->output, " ");
                    }
                    fprintf(ctx->output, "%s", decl->as.struct_decl.type_params[i].name);
                }
                fprintf(ctx->output, ">");
            }
            for (size_t i = 0; i < decl->as.struct_decl.field_count; i++) {
                fprintf(ctx->output, " %.*s", (int)decl->as.struct_decl.fields[i].name_length,
                        decl->as.struct_decl.fields[i].name);
            }
            fprintf(ctx->output, ")");
            break;
        default:
            fprintf(ctx->output, "(decl:%d)", static_cast<int>(decl->type));
            break;
    }
}

static void vis_program_compact(VisContext* ctx, const ASTProgram* program) {
    fprintf(ctx->output, "(program\n");

    for (size_t i = 0; i < program->decl_count; i++) {
        fprintf(ctx->output, "  ");
        vis_decl_compact(ctx, program->declarations[i]);
        fprintf(ctx->output, "\n");
    }

    for (size_t i = 0; i < program->stmt_count; i++) {
        fprintf(ctx->output, "  ");
        vis_stmt_compact(ctx, program->statements[i]);
        fprintf(ctx->output, "\n");
    }

    fprintf(ctx->output, ")\n");
}

// ============================================================================
// Public API Implementation
// ============================================================================

void ast_visualize_program(const ASTProgram* program, FILE* output, const ASTVisOptions* options) {
    if (!program || !output) {
        return;
    }

    ASTVisOptions const opts = options ? *options : ast_vis_default_options();

    VisContext ctx;
    ctx_init(&ctx, output, &opts);

    switch (opts.format) {
        case AST_VIS_TEXT:
            vis_program_text(&ctx, program);
            break;
        case AST_VIS_DOT:
            vis_program_dot(&ctx, program);
            break;
        case AST_VIS_JSON:
            vis_program_json(&ctx, program);
            break;
        case AST_VIS_COMPACT:
            // Compact format: S-expression style, single line per node
            vis_program_compact(&ctx, program);
            break;
    }

    ctx_free(&ctx);
}

void ast_visualize_expr(const ASTExpr* expr, FILE* output, const ASTVisOptions* options) {
    if (!expr || !output) {
        return;
    }

    ASTVisOptions const opts = options ? *options : ast_vis_default_options();

    VisContext ctx;
    ctx_init(&ctx, output, &opts);

    switch (opts.format) {
        case AST_VIS_TEXT:
            vis_expr_text(&ctx, expr, true);
            break;
        case AST_VIS_JSON:
            vis_expr_json(&ctx, expr);
            fprintf(output, "\n");
            break;
        default:
            vis_expr_text(&ctx, expr, true);
            break;
    }

    ctx_free(&ctx);
}

void ast_visualize_stmt(const ASTStmt* stmt, FILE* output, const ASTVisOptions* options) {
    if (!stmt || !output) {
        return;
    }

    ASTVisOptions const opts = options ? *options : ast_vis_default_options();

    VisContext ctx;
    ctx_init(&ctx, output, &opts);

    switch (opts.format) {
        case AST_VIS_TEXT:
            vis_stmt_text(&ctx, stmt, true);
            break;
        case AST_VIS_JSON:
            vis_stmt_json(&ctx, stmt);
            fprintf(output, "\n");
            break;
        default:
            vis_stmt_text(&ctx, stmt, true);
            break;
    }

    ctx_free(&ctx);
}

void ast_visualize_decl(const ASTDecl* decl, FILE* output, const ASTVisOptions* options) {
    if (!decl || !output) {
        return;
    }

    ASTVisOptions const opts = options ? *options : ast_vis_default_options();

    VisContext ctx;
    ctx_init(&ctx, output, &opts);

    switch (opts.format) {
        case AST_VIS_TEXT:
            vis_decl_text(&ctx, decl, true);
            break;
        case AST_VIS_JSON:
            vis_decl_json(&ctx, decl);
            fprintf(output, "\n");
            break;
        default:
            vis_decl_text(&ctx, decl, true);
            break;
    }

    ctx_free(&ctx);
}

// ============================================================================
// Convenience Functions
// ============================================================================

void ast_print_tree(const ASTProgram* program) {
    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    opts.colorize = true;
    ast_visualize_program(program, stdout, &opts);
}

void ast_print_dot(const ASTProgram* program) {
    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_DOT;
    ast_visualize_program(program, stdout, &opts);
}

void ast_print_json(const ASTProgram* program) {
    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_JSON;
    ast_visualize_program(program, stdout, &opts);
}

bool ast_write_dot_file(const ASTProgram* program, const char* filename) {
    FILE* f = fopen(filename, "w");
    if (!f) {
        return false;
    }

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_DOT;
    ast_visualize_program(program, f, &opts);

    fclose(f);
    return true;
}

bool ast_write_json_file(const ASTProgram* program, const char* filename) {
    FILE* f = fopen(filename, "w");
    if (!f) {
        return false;
    }

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_JSON;
    ast_visualize_program(program, f, &opts);

    fclose(f);
    return true;
}

// ============================================================================
// C++20 String-Based Visualization API
// ============================================================================

#include "../utils/vj_alloc.hpp"

static std::string visualize_program_to_string(const ASTProgram* program,
                                               const ASTVisOptions& options) {
    FILE* f = tmpfile();
    if (!f) {
        return "";
    }

    ast_visualize_program(program, f, &options);
    fflush(f);

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return "";
    }

    long const len = ftell(f);
    if (len < 0) {
        fclose(f);
        return "";
    }

    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return "";
    }

    std::string result(static_cast<size_t>(len), '\0');
    size_t const read = fread(result.data(), 1, static_cast<size_t>(len), f);
    fclose(f);
    result.resize(read);
    return result;
}

namespace vj::parser {

/**
 * Internal string buffer context for building AST visualization as std::string.
 */
namespace {

class StringVisContext {
   private:
    std::string buffer;
    int depth = 0;
    std::vector<bool> last_child_stack;

   public:
    StringVisContext() : last_child_stack(32, false) {}

    void push_depth(bool is_last) {
        if (depth >= static_cast<int>(last_child_stack.size())) {
            last_child_stack.resize(depth + 32, false);
        }
        last_child_stack[depth] = is_last;
        depth++;
    }

    void pop_depth() {
        if (depth > 0) {
            depth--;
        }
    }

    void append_indent() {
        for (int i = 0; i < depth - 1; i++) {
            buffer += last_child_stack[i] ? "    " : "│   ";
        }
        if (depth > 0) {
            buffer += last_child_stack[depth - 1] ? "└── " : "├── ";
        }
    }

    void append_text(const std::string& text) {
        buffer += text;
    }

    void append_char(char c) {
        buffer += c;
    }

    std::string get_result() const {
        return buffer;
    }
};

} // namespace

// Forward declarations for string builders
static void vis_expr_string(StringVisContext& ctx, const ASTExpr* expr, bool is_last);
static void vis_stmt_string(StringVisContext& ctx, const ASTStmt* stmt, bool is_last);
static void vis_decl_string(StringVisContext& ctx, const ASTDecl* decl, bool is_last);

// Simplified implementations for string building (text format only for now)
static void vis_expr_string(StringVisContext& ctx, const ASTExpr* expr, bool is_last) {
    (void)is_last;
    if (!expr) {
        return;
    }

    ctx.append_indent();

    switch (expr->type) {
        case EXPR_INTEGER:
            ctx.append_text("IntegerLit: ");
            {
                char buf[64];
                snprintf(buf, sizeof(buf), "%lld\n", expr->as.integer_lit.value);
                ctx.append_text(buf);
            }
            break;
        case EXPR_FLOAT:
            ctx.append_text("FloatLit: ");
            {
                char buf[64];
                snprintf(buf, sizeof(buf), "%g\n", expr->as.float_lit.value);
                ctx.append_text(buf);
            }
            break;
        case EXPR_STRING:
            ctx.append_text("StringLit: \"");
            if (expr->as.string_lit.value && expr->as.string_lit.length > 0) {
                for (size_t i = 0; i < expr->as.string_lit.length; i++) {
                    ctx.append_char(expr->as.string_lit.value[i]);
                }
            }
            ctx.append_text("\"\n");
            break;
        case EXPR_BOOL:
            ctx.append_text("BoolLit: ");
            ctx.append_text(expr->as.bool_lit.value ? "true\n" : "false\n");
            break;
        case EXPR_NULL:
            ctx.append_text("NullLit\n");
            break;
        case EXPR_IDENTIFIER:
            ctx.append_text("Identifier: ");
            if (expr->as.identifier.name && expr->as.identifier.length > 0) {
                for (size_t i = 0; i < expr->as.identifier.length; i++) {
                    ctx.append_char(expr->as.identifier.name[i]);
                }
            }
            ctx.append_text("\n");
            break;
        case EXPR_BINARY:
            ctx.append_text("BinaryExpr: ");
            ctx.append_text(std::string(vj::lexer::token_type_name_impl(expr->as.binary.op)));
            ctx.append_text("\n");
            if (expr->as.binary.left) {
                ctx.push_depth(expr->as.binary.right == nullptr);
                vis_expr_string(ctx, expr->as.binary.left, expr->as.binary.right == nullptr);
                ctx.pop_depth();
            }
            if (expr->as.binary.right) {
                ctx.push_depth(true);
                vis_expr_string(ctx, expr->as.binary.right, true);
                ctx.pop_depth();
            }
            break;
        case EXPR_UNARY:
            ctx.append_text("UnaryExpr: ");
            ctx.append_text(std::string(vj::lexer::token_type_name_impl(expr->as.unary.op)));
            ctx.append_text("\n");
            if (expr->as.unary.operand) {
                ctx.push_depth(true);
                vis_expr_string(ctx, expr->as.unary.operand, true);
                ctx.pop_depth();
            }
            break;
        default:
            ctx.append_text("UnknownExpr\n");
    }
}

static void vis_stmt_string(StringVisContext& ctx, const ASTStmt* stmt, bool is_last) {
    (void)is_last;
    if (!stmt) {
        return;
    }

    ctx.append_indent();
    ctx.append_text("Statement\n");
}

static void vis_decl_string(StringVisContext& ctx, const ASTDecl* decl, bool is_last) {
    (void)is_last;
    if (!decl) {
        return;
    }

    ctx.append_indent();
    ctx.append_text("Declaration\n");
}

std::string ast_to_string(const ASTProgram* program, const ASTVisOptions& options) {
    if (!program) {
        return "";
    }

    return visualize_program_to_string(program, options);
}

std::string ast_expr_to_string(const ASTExpr* expr, const ASTVisOptions& options) {
    (void)options;
    if (!expr) {
        return "";
    }

    StringVisContext ctx;
    ctx.append_text("Expression\n");
    ctx.push_depth(true);
    vis_expr_string(ctx, expr, true);
    ctx.pop_depth();

    return ctx.get_result();
}

std::string ast_stmt_to_string(const ASTStmt* stmt, const ASTVisOptions& options) {
    (void)options;
    if (!stmt) {
        return "";
    }

    StringVisContext ctx;
    ctx.append_text("Statement\n");
    ctx.push_depth(true);
    vis_stmt_string(ctx, stmt, true);
    ctx.pop_depth();

    return ctx.get_result();
}

std::string ast_decl_to_string(const ASTDecl* decl, const ASTVisOptions& options) {
    (void)options;
    if (!decl) {
        return "";
    }

    StringVisContext ctx;
    ctx.append_text("Declaration\n");
    ctx.push_depth(true);
    vis_decl_string(ctx, decl, true);
    ctx.pop_depth();

    return ctx.get_result();
}

// Output stream operators
std::ostream& operator<<(std::ostream& os, const ASTProgram& program) {
    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    os << ast_to_string(&program, opts);
    return os;
}

std::ostream& operator<<(std::ostream& os, const ASTExpr& expr) {
    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    os << ast_expr_to_string(&expr, opts);
    return os;
}

std::ostream& operator<<(std::ostream& os, const ASTStmt& stmt) {
    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    os << ast_stmt_to_string(&stmt, opts);
    return os;
}

std::ostream& operator<<(std::ostream& os, const ASTDecl& decl) {
    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    os << ast_decl_to_string(&decl, opts);
    return os;
}

char* ast_visualize_to_string_impl(const ASTProgram* program,
                                   const ASTVisOptions* options) {
    if (!program) {
        return nullptr;
    }

    ASTVisOptions const opts = options ? *options : ast_vis_default_options();
    std::string rendered = visualize_program_to_string(program, opts);
    char* out = static_cast<char*>(vj_heap_alloc(rendered.size() + 1));
    if (!out) {
        return nullptr;
    }

    memcpy(out, rendered.data(), rendered.size());
    out[rendered.size()] = '\0';
    return out;
}

}  // namespace vj::parser
