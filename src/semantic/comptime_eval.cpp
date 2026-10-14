/**
 * @file comptime_eval.c
 * @brief Compile-time expression evaluator implementation
 */

#include <cstdint>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include "vj/arena.hpp"
#include "vj/ast_clone.hpp"
using enum ASTCloneFlags;
#include "vj/comptime_eval.hpp"
#include "vj/token.hpp"
#include "vj/module.hpp"
#include "vj/comptime_eval_impl.hpp"

using enum ASTPatternKind;

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <algorithm>
#include <string>
#include <vector>

#define comptime_error comptime_error_impl
#define comptime_int comptime_int_impl
#define comptime_float comptime_float_impl
#define comptime_bool comptime_bool_impl
#define comptime_string comptime_string_impl
#define comptime_null comptime_null_impl
#define comptime_context_init comptime_context_init_impl
#define comptime_context_set_program comptime_context_set_program_impl
#define comptime_context_set_module_loader comptime_context_set_module_loader_impl
#define comptime_is_constant comptime_is_constant_impl
#define comptime_eval_expr comptime_eval_expr_impl
#define comptime_value_to_expr comptime_value_to_expr_impl

namespace vj::semantic {


// ============================================================================
// Value Constructors
// ============================================================================

ComptimeValue comptime_error(const char* message) {
    return (ComptimeValue){.kind = COMPTIME_ERROR, .as.error.message = message};
}

ComptimeValue comptime_int(int64_t value) {
    return (ComptimeValue){.kind = COMPTIME_INT, .as.int_val = value};
}

ComptimeValue comptime_float(double value) {
    return (ComptimeValue){.kind = COMPTIME_FLOAT, .as.float_val = value};
}

ComptimeValue comptime_bool(bool value) {
    return (ComptimeValue){.kind = COMPTIME_BOOL, .as.bool_val = value};
}

ComptimeValue comptime_string(const char* data, size_t length) {
    return (ComptimeValue){
        .kind = COMPTIME_STRING, .as.string_val.data = data, .as.string_val.length = length};
}

ComptimeValue comptime_null(void) {
    return (ComptimeValue){.kind = COMPTIME_NULL, .as = {}};
}

// ============================================================================
// Context Initialization
// ============================================================================

ComptimeContext comptime_context_init(Arena* arena) {
    return (ComptimeContext){.arena = arena,
                             .had_error = false,
                             .error_msg = nullptr,
                             .program = nullptr,
                             .module_loader = nullptr,
                             .bindings = nullptr,
                             .binding_count = 0,
                             .binding_capacity = 0,
                             .call_depth = 0};
}

void comptime_context_set_program(ComptimeContext* ctx, const ASTProgram* program) {
    if (ctx) ctx->program = program;
}

void comptime_context_set_module_loader(ComptimeContext* ctx, VJModuleLoader* module_loader) {
    if (ctx) ctx->module_loader = module_loader;
}

// ============================================================================
// Constant Check
// ============================================================================

bool comptime_is_constant(ASTExpr* expr) {
    if (!expr) {
        return false;
    }

    switch (expr->type) {
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
            return true;

        case EXPR_UNARY:
            return comptime_is_constant(expr->as.unary.operand);

        case EXPR_BINARY:
            return comptime_is_constant(expr->as.binary.left) &&
                   comptime_is_constant(expr->as.binary.right);

        case EXPR_GROUPING:
            return comptime_is_constant(expr->as.grouping.expr);

        case EXPR_ARRAY: {
            for (size_t i = 0; i < expr->as.array.count; i++) {
                if (!comptime_is_constant(expr->as.array.elements[i])) {
                    return false;
                }
            }
            return true;
        }

        case EXPR_TUPLE: {
            for (size_t i = 0; i < expr->as.array.count; i++) {
                if (!comptime_is_constant(expr->as.array.elements[i])) {
                    return false;
                }
            }
            return true;
        }

        case EXPR_STRUCT:
        case EXPR_OBJECT: {
            const ASTStructField* fields = expr->type == EXPR_STRUCT
                                                ? expr->as.struct_lit.fields
                                                : expr->as.object_lit.fields;
            size_t const field_count = expr->type == EXPR_STRUCT ? expr->as.struct_lit.field_count
                                                                 : expr->as.object_lit.field_count;
            for (size_t i = 0; i < field_count; i++) {
                if (!comptime_is_constant(fields[i].value)) {
                    return false;
                }
            }
            return true;
        }

        case EXPR_INTERPOLATED: {
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                const ASTInterpPart* part = &expr->as.interpolated.parts[i];
                if (!part->is_literal && !comptime_is_constant(part->as.expr)) {
                    return false;
                }
            }
            return true;
        }

        case EXPR_COMPTIME:
            // comptime expressions should be evaluated
            return expr->as.comptime.is_block ? false
                                              : comptime_is_constant(expr->as.comptime.expr);

        default:
            return false;
    }
}

// ============================================================================
// Expression Evaluation
// ============================================================================

// Forward declaration
static ComptimeValue eval_binary(ComptimeContext* ctx, ASTExpr* expr);
static ComptimeValue eval_unary(ComptimeContext* ctx, ASTExpr* expr);
static ComptimeValue eval_call(ComptimeContext* ctx, ASTExpr* expr);
static ComptimeValue eval_assignment(ComptimeContext* ctx, ASTExpr* expr);
static bool comptime_resolve_mutable_lvalue(ComptimeContext* ctx, ASTExpr* target,
                                            ComptimeValue** value_out);
static ComptimeValue eval_index(ComptimeContext* ctx, ASTExpr* expr);
static ComptimeValue eval_member(ComptimeContext* ctx, ASTExpr* expr);

static ASTDecl* comptime_unwrap_export_decl(ASTDecl* decl) {
    if (!decl || decl->type != DECL_EXPORT || !decl->as.export_decl ||
        decl->as.export_decl->kind != EXPORT_DECLARATION) {
        return decl;
    }
    return decl->as.export_decl->as.decl.declaration
               ? decl->as.export_decl->as.decl.declaration
               : decl;
}

static ASTFuncDecl* comptime_find_function(const ComptimeContext* ctx,
                                           const char* name, size_t name_length) {
    if (!ctx || !ctx->program || !name) return nullptr;
    for (size_t i = 0; i < ctx->program->decl_count; ++i) {
        ASTDecl* decl = comptime_unwrap_export_decl(ctx->program->declarations[i]);
        if (!decl || decl->type != DECL_FUNCTION) continue;
        if (decl->as.func.name_length == name_length &&
            memcmp(decl->as.func.name, name, name_length) == 0) {
            return &decl->as.func;
        }
    }

    VJModuleLoader const* loader = static_cast<VJModuleLoader*>(ctx->module_loader);
    if (!loader || !loader->cache || !loader->cache->module_list) return nullptr;
    for (size_t module_index = 0; module_index < loader->cache->module_count; ++module_index) {
        VJModule const* module = loader->cache->module_list[module_index];
        if (!module || !module->symbols) continue;
        for (size_t symbol_index = 0; symbol_index < module->symbol_count; ++symbol_index) {
            const VJModuleSymbol* symbol = &module->symbols[symbol_index];
            if (!symbol->is_function || !symbol->declaration ||
                symbol->name_length != name_length ||
                memcmp(symbol->name, name, name_length) != 0) {
                continue;
            }
            ASTDecl* declaration = comptime_unwrap_export_decl(symbol->declaration);
            if (declaration && declaration->type == DECL_FUNCTION) {
                return &declaration->as.func;
            }
        }
    }
    return nullptr;
}

static ASTFuncDecl* comptime_find_method_in_program(const ASTProgram* program,
                                                    const char* name, size_t name_length) {
    if (!program || !name) return nullptr;
    for (size_t i = 0; i < program->decl_count; ++i) {
        ASTDecl const* decl = comptime_unwrap_export_decl(program->declarations[i]);
        if (!decl) continue;
        ASTDecl* const* methods = nullptr;
        size_t method_count = 0;
        if (decl->type == DECL_STRUCT) {
            methods = decl->as.struct_decl.methods;
            method_count = decl->as.struct_decl.method_count;
        } else if (decl->type == DECL_IMPL) {
            methods = decl->as.impl.methods;
            method_count = decl->as.impl.method_count;
        }
        for (size_t method_index = 0; method_index < method_count; ++method_index) {
            ASTDecl* method_decl = comptime_unwrap_export_decl(methods[method_index]);
            if (!method_decl || method_decl->type != DECL_FUNCTION) continue;
            if (method_decl->as.func.name_length == name_length &&
                memcmp(method_decl->as.func.name, name, name_length) == 0) {
                return &method_decl->as.func;
            }
        }
    }
    return nullptr;
}

static ASTFuncDecl* comptime_find_method(const ComptimeContext* ctx,
                                         const char* name, size_t name_length) {
    if (!ctx || !name) return nullptr;
    ASTFuncDecl* method = comptime_find_method_in_program(ctx->program, name, name_length);
    if (method) return method;

    VJModuleLoader const* loader = static_cast<VJModuleLoader*>(ctx->module_loader);
    if (!loader || !loader->cache || !loader->cache->module_list) return nullptr;
    for (size_t module_index = 0; module_index < loader->cache->module_count; ++module_index) {
        VJModule const* module = loader->cache->module_list[module_index];
        method = module ? comptime_find_method_in_program(module->ast, name, name_length) : nullptr;
        if (method) return method;
    }
    return nullptr;
}

static bool comptime_try_lookup_name(ComptimeContext* ctx, const char* name,
                                     size_t name_length, ComptimeValue* value_out) {
    if (!ctx || !name || !value_out) return false;
    for (size_t i = ctx->binding_count; i > 0; --i) {
        const ComptimeBinding* binding = &ctx->bindings[i - 1];
        if (binding->name_length == name_length &&
            memcmp(binding->name, name, binding->name_length) == 0) {
            *value_out = binding->value;
            return true;
        }
    }
    return false;
}

static ComptimeValue comptime_lookup_binding(ComptimeContext* ctx, ASTExpr* expr) {
    ComptimeValue value;
    if (expr && comptime_try_lookup_name(ctx, expr->as.identifier.name,
                                         expr->as.identifier.length, &value)) {
        return value;
    }
    return comptime_error("identifier is not available at compile time");
}

static bool comptime_push_named_binding(ComptimeContext* ctx, const char* name,
                                         size_t name_length, bool is_mutable,
                                         ComptimeValue value) {
    if (ctx->binding_count == ctx->binding_capacity) {
        size_t const next_capacity = ctx->binding_capacity == 0 ? 8 : ctx->binding_capacity * 2;
        ComptimeBinding* next = static_cast<ComptimeBinding*>(
            arena_alloc(ctx->arena, next_capacity * sizeof(ComptimeBinding)));
        if (!next) return false;
        if (ctx->bindings && ctx->binding_count > 0) {
            memcpy(next, ctx->bindings, ctx->binding_count * sizeof(ComptimeBinding));
        }
        ctx->bindings = next;
        ctx->binding_capacity = next_capacity;
    }
    ctx->bindings[ctx->binding_count++] = (ComptimeBinding){
        .name = name, .name_length = name_length, .is_mutable = is_mutable, .value = value};
    return true;
}

static bool comptime_push_binding(ComptimeContext* ctx, const ASTParam* param,
                                  ComptimeValue value) {
    return comptime_push_named_binding(ctx, param->name, param->name_length, false, value);
}

struct ComptimeCaptureBinding {
    const char* name;
    size_t name_length;
    ComptimeValue value;
};

static bool comptime_capture_binding_exists(const std::vector<ComptimeCaptureBinding>& bindings,
                                            const char* name, size_t name_length) {
    return std::any_of(bindings.begin(), bindings.end(),
                       [name, name_length](const ComptimeCaptureBinding& binding) {
                           return binding.name_length == name_length &&
                                  memcmp(binding.name, name, name_length) == 0;
                       });
}

static void comptime_collect_nested_lambda_captures(
    ComptimeContext* ctx, const ASTExpr* expr, const ASTLambdaExpr* root,
    std::vector<ComptimeCaptureBinding>& bindings);

static void comptime_collect_nested_lambda_captures_from_stmt(
    ComptimeContext* ctx, const ASTStmt* stmt, const ASTLambdaExpr* root,
    std::vector<ComptimeCaptureBinding>& bindings) {
    if (!stmt) return;
    switch (stmt->type) {
        case STMT_EXPRESSION:
            comptime_collect_nested_lambda_captures(ctx, stmt->as.expression.expr, root, bindings);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; ++i) {
                comptime_collect_nested_lambda_captures_from_stmt(
                    ctx, stmt->as.block.statements[i], root, bindings);
            }
            break;
        case STMT_IF:
            comptime_collect_nested_lambda_captures(ctx, stmt->as.if_stmt.condition, root, bindings);
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.if_stmt.then_branch,
                                                              root, bindings);
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.if_stmt.else_branch,
                                                              root, bindings);
            comptime_collect_nested_lambda_captures(ctx, stmt->as.if_stmt.binding_value, root,
                                                    bindings);
            break;
        case STMT_WHILE:
            comptime_collect_nested_lambda_captures(ctx, stmt->as.while_stmt.condition, root,
                                                    bindings);
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.while_stmt.body,
                                                              root, bindings);
            break;
        case STMT_FOR:
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.for_stmt.init, root,
                                                              bindings);
            comptime_collect_nested_lambda_captures(ctx, stmt->as.for_stmt.condition, root,
                                                    bindings);
            comptime_collect_nested_lambda_captures(ctx, stmt->as.for_stmt.increment, root,
                                                    bindings);
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.for_stmt.body, root,
                                                              bindings);
            break;
        case STMT_FOR_IN:
            comptime_collect_nested_lambda_captures(ctx, stmt->as.for_in.iterable, root, bindings);
            comptime_collect_nested_lambda_captures(ctx, stmt->as.for_in.range_end, root, bindings);
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.for_in.body, root,
                                                              bindings);
            break;
        case STMT_RETURN:
            comptime_collect_nested_lambda_captures(ctx, stmt->as.return_stmt.value, root, bindings);
            break;
        case STMT_THROW:
            comptime_collect_nested_lambda_captures(ctx, stmt->as.throw_stmt.value, root, bindings);
            break;
        case STMT_DEFER:
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.defer_stmt.stmt, root,
                                                              bindings);
            break;
        case STMT_COMPTIME:
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.comptime.body, root,
                                                              bindings);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl &&
                stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                comptime_collect_nested_lambda_captures(
                    ctx, stmt->as.decl_stmt.decl->as.var.initializer, root, bindings);
            }
            break;
        case STMT_TRY:
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.try_catch.try_body,
                                                              root, bindings);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; ++i) {
                comptime_collect_nested_lambda_captures_from_stmt(
                    ctx, stmt->as.try_catch.catch_clauses[i].body, root, bindings);
            }
            comptime_collect_nested_lambda_captures_from_stmt(ctx, stmt->as.try_catch.finally_body,
                                                              root, bindings);
            break;
        case STMT_BREAK:
        case STMT_CONTINUE:
        case STMT_EMPTY:
            break;
    }
}

static void comptime_collect_nested_lambda_captures(
    ComptimeContext* ctx, const ASTExpr* expr, const ASTLambdaExpr* root,
    std::vector<ComptimeCaptureBinding>& bindings) {
    if (!ctx || !expr) return;
    switch (expr->type) {
        case EXPR_LAMBDA: {
            const ASTLambdaExpr* lambda = &expr->as.lambda;
            if (lambda != root) {
                for (size_t i = 0; i < lambda->capture_count; ++i) {
                    const ASTCapture* capture = &lambda->captures[i];
                    ComptimeValue value;
                    if (!comptime_try_lookup_name(ctx, capture->name, capture->name_length,
                                                   &value) ||
                        comptime_capture_binding_exists(bindings, capture->name,
                                                        capture->name_length)) {
                        continue;
                    }
                    bindings.push_back({capture->name, capture->name_length, value});
                }
                if (lambda->is_expression) {
                    comptime_collect_nested_lambda_captures(ctx, lambda->body_expr, root, bindings);
                } else {
                    comptime_collect_nested_lambda_captures_from_stmt(ctx, lambda->body_block,
                                                                      root, bindings);
                }
            }
            break;
        }
        case EXPR_BINARY:
            comptime_collect_nested_lambda_captures(ctx, expr->as.binary.left, root, bindings);
            comptime_collect_nested_lambda_captures(ctx, expr->as.binary.right, root, bindings);
            break;
        case EXPR_UNARY:
            comptime_collect_nested_lambda_captures(ctx, expr->as.unary.operand, root, bindings);
            break;
        case EXPR_TERNARY:
            comptime_collect_nested_lambda_captures(ctx, expr->as.ternary.condition, root, bindings);
            comptime_collect_nested_lambda_captures(ctx, expr->as.ternary.then_expr, root, bindings);
            comptime_collect_nested_lambda_captures(ctx, expr->as.ternary.else_expr, root, bindings);
            break;
        case EXPR_GROUPING:
            comptime_collect_nested_lambda_captures(ctx, expr->as.grouping.expr, root, bindings);
            break;
        case EXPR_CALL:
            comptime_collect_nested_lambda_captures(ctx, expr->as.call.callee, root, bindings);
            for (size_t i = 0; i < expr->as.call.arg_count; ++i) {
                comptime_collect_nested_lambda_captures(ctx, expr->as.call.arguments[i], root,
                                                        bindings);
            }
            break;
        case EXPR_INDEX:
            comptime_collect_nested_lambda_captures(ctx, expr->as.index.array, root, bindings);
            comptime_collect_nested_lambda_captures(ctx, expr->as.index.index, root, bindings);
            break;
        case EXPR_MEMBER:
            comptime_collect_nested_lambda_captures(ctx, expr->as.member.object, root, bindings);
            break;
        case EXPR_SCOPE_ACCESS:
            comptime_collect_nested_lambda_captures(ctx, expr->as.scope.object, root, bindings);
            break;
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t i = 0; i < expr->as.array.count; ++i) {
                comptime_collect_nested_lambda_captures(ctx, expr->as.array.elements[i], root,
                                                        bindings);
            }
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; ++i) {
                comptime_collect_nested_lambda_captures(ctx, expr->as.struct_lit.fields[i].value,
                                                        root, bindings);
            }
            break;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; ++i) {
                comptime_collect_nested_lambda_captures(ctx, expr->as.object_lit.fields[i].value,
                                                        root, bindings);
            }
            break;
        case EXPR_ASSIGNMENT:
            comptime_collect_nested_lambda_captures(ctx, expr->as.assign.target, root, bindings);
            comptime_collect_nested_lambda_captures(ctx, expr->as.assign.value, root, bindings);
            break;
        case EXPR_COMPTIME:
            comptime_collect_nested_lambda_captures(ctx, expr->as.comptime.expr, root, bindings);
            break;
        case EXPR_MATCH:
            comptime_collect_nested_lambda_captures(ctx, expr->as.match.subject, root, bindings);
            for (size_t i = 0; i < expr->as.match.arm_count; ++i) {
                comptime_collect_nested_lambda_captures(ctx, expr->as.match.arms[i].value, root,
                                                        bindings);
                comptime_collect_nested_lambda_captures_from_stmt(ctx,
                                                                  expr->as.match.arms[i].body,
                                                                  root, bindings);
            }
            break;
        case EXPR_CAST:
            comptime_collect_nested_lambda_captures(ctx, expr->as.cast.operand, root, bindings);
            break;
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
        case EXPR_IDENTIFIER:
        case EXPR_DESTRUCT_ASSIGN:
        case EXPR_INTERPOLATED:
        case EXPR_MACRO_CALL:
            break;
    }
}

static ComptimeValue comptime_make_lambda_value(ComptimeContext* ctx,
                                                const ASTLambdaExpr* lambda) {
    if (!ctx || !lambda) return comptime_error("comptime lambda value is missing");
    std::vector<ComptimeCaptureBinding> bindings;
    bindings.reserve(lambda->capture_count);
    for (size_t i = 0; i < lambda->capture_count; ++i) {
        if (!lambda->captures) {
            return comptime_error("comptime lambda captures are missing");
        }
        const ASTCapture* capture = &lambda->captures[i];
        ComptimeValue value;
        if (!comptime_try_lookup_name(ctx, capture->name, capture->name_length, &value)) {
            return comptime_error("comptime lambda capture is not available");
        }
        bindings.push_back({capture->name, capture->name_length, value});
    }
    if (lambda->is_expression) {
        comptime_collect_nested_lambda_captures(ctx, lambda->body_expr, lambda, bindings);
    } else {
        comptime_collect_nested_lambda_captures_from_stmt(ctx, lambda->body_block, lambda,
                                                          bindings);
    }
    const size_t capture_count = bindings.size();
    const char** capture_names = nullptr;
    size_t* capture_name_lengths = nullptr;
    ComptimeValue* capture_values = nullptr;
    if (capture_count > 0) {
        if (lambda->capture_count > 0 && !lambda->captures) {
            return comptime_error("comptime lambda captures are missing");
        }
        capture_names = static_cast<const char**>(
            arena_alloc(ctx->arena, capture_count * sizeof(const char*)));
        capture_name_lengths = static_cast<size_t*>(
            arena_alloc(ctx->arena, capture_count * sizeof(size_t)));
        capture_values = static_cast<ComptimeValue*>(
            arena_alloc(ctx->arena, capture_count * sizeof(ComptimeValue)));
        if (!capture_names || !capture_name_lengths || !capture_values) {
            return comptime_error("out of memory while capturing comptime lambda");
        }
        for (size_t i = 0; i < capture_count; ++i) {
            capture_names[i] = bindings[i].name;
            capture_name_lengths[i] = bindings[i].name_length;
            capture_values[i] = bindings[i].value;
        }
    }
    return (ComptimeValue){
        .kind = COMPTIME_FUNCTION,
        .as.function_val = {.lambda = lambda,
                             .capture_names = capture_names,
                             .capture_name_lengths = capture_name_lengths,
                             .capture_values = capture_values,
                             .capture_count = capture_count}};
}

static ComptimeValue eval_assignment(ComptimeContext* ctx, ASTExpr* expr) {
    ASTAssignExpr const* assignment = &expr->as.assign;
    if (!assignment->target) return comptime_error("comptime assignment target is missing");
    ComptimeValue* target_value = nullptr;
    if (!comptime_resolve_mutable_lvalue(ctx, assignment->target, &target_value)) {
        return comptime_error("comptime assignment target is not mutable or addressable");
    }
    ComptimeValue value;
    if (assignment->op == ASTTokenKind::ASSIGN) {
        value = comptime_eval_expr(ctx, assignment->value);
    } else {
            ASTTokenKind binary_op = ASTTokenKind::PLUS;
            switch (assignment->op) {
                case ASTTokenKind::PLUS_ASSIGN: binary_op = ASTTokenKind::PLUS; break;
                case ASTTokenKind::MINUS_ASSIGN: binary_op = ASTTokenKind::MINUS; break;
                case ASTTokenKind::STAR_ASSIGN: binary_op = ASTTokenKind::STAR; break;
                case ASTTokenKind::SLASH_ASSIGN: binary_op = ASTTokenKind::SLASH; break;
                case ASTTokenKind::MODULO_ASSIGN: binary_op = ASTTokenKind::MODULO; break;
                default:
                    return comptime_error("unsupported compound comptime assignment operator");
            }
            ASTExpr* left_expr = comptime_value_to_expr(ctx->arena, *target_value,
                                                        expr->location);
            if (!left_expr) return comptime_error("cannot materialize compound assignment value");
            ASTExpr binary_expr{};
            binary_expr.type = EXPR_BINARY;
            binary_expr.location = expr->location;
            binary_expr.as.binary.left = left_expr;
            binary_expr.as.binary.op = binary_op;
            binary_expr.as.binary.right = assignment->value;
            value = comptime_eval_expr(ctx, &binary_expr);
    }
    if (value.kind == COMPTIME_ERROR) return value;
    *target_value = value;
    return value;
}

static bool comptime_resolve_mutable_lvalue(ComptimeContext* ctx, ASTExpr* target,
                                            ComptimeValue** value_out) {
    if (value_out) *value_out = nullptr;
    if (!ctx || !target || !value_out) return false;
    if (target->type == EXPR_IDENTIFIER) {
        for (size_t i = ctx->binding_count; i > 0; --i) {
            ComptimeBinding* binding = &ctx->bindings[i - 1];
            if (binding->name_length == target->as.identifier.length &&
                memcmp(binding->name, target->as.identifier.name, binding->name_length) == 0) {
                if (!binding->is_mutable) return false;
                *value_out = &binding->value;
                return true;
            }
        }
        return false;
    }
    if (target->type == EXPR_INDEX) {
        ComptimeValue* container = nullptr;
        if (!comptime_resolve_mutable_lvalue(ctx, target->as.index.array, &container)) {
            return false;
        }
        ComptimeValue const index = comptime_eval_expr(ctx, target->as.index.index);
        if (index.kind != COMPTIME_INT ||
            (container->kind != COMPTIME_ARRAY && container->kind != COMPTIME_TUPLE) ||
            index.as.int_val < 0 || (size_t)index.as.int_val >= container->as.array_val.count) {
            return false;
        }
        *value_out = &container->as.array_val.elements[index.as.int_val];
        return true;
    }
    if (target->type == EXPR_MEMBER) {
        ComptimeValue* object = nullptr;
        if (!comptime_resolve_mutable_lvalue(ctx, target->as.member.object, &object) ||
            object->kind != COMPTIME_OBJECT) {
            return false;
        }
        for (size_t i = 0; i < object->as.object_val.count; ++i) {
            if (object->as.object_val.name_lengths[i] == target->as.member.member_length &&
                memcmp(object->as.object_val.names[i], target->as.member.member,
                       target->as.member.member_length) == 0) {
                *value_out = &object->as.object_val.values[i];
                return true;
            }
        }
    }
    return false;
}

static ComptimeValue eval_index(ComptimeContext* ctx, ASTExpr* expr) {
    ComptimeValue container = comptime_eval_expr(ctx, expr->as.index.array);
    if (container.kind == COMPTIME_ERROR) return container;
    ComptimeValue index = comptime_eval_expr(ctx, expr->as.index.index);
    if (index.kind == COMPTIME_ERROR) return index;
    if (index.kind != COMPTIME_INT ||
        (container.kind != COMPTIME_ARRAY && container.kind != COMPTIME_TUPLE) ||
        index.as.int_val < 0 || (size_t)index.as.int_val >= container.as.array_val.count) {
        return comptime_error("comptime index is out of bounds or not an array index");
    }
    return container.as.array_val.elements[index.as.int_val];
}

static ComptimeValue eval_member(ComptimeContext* ctx, ASTExpr* expr) {
    ComptimeValue object = comptime_eval_expr(ctx, expr->as.member.object);
    if (object.kind == COMPTIME_ERROR) return object;
    if (object.kind != COMPTIME_OBJECT) {
        return comptime_error("comptime member target is not an object");
    }
    for (size_t i = 0; i < object.as.object_val.count; ++i) {
        if (object.as.object_val.name_lengths[i] == expr->as.member.member_length &&
            memcmp(object.as.object_val.names[i], expr->as.member.member,
                   expr->as.member.member_length) == 0) {
            return object.as.object_val.values[i];
        }
    }
    return comptime_error("comptime object member does not exist");
}

enum class ComptimeControlKind : uint8_t {
    None,
    Return,
    Break,
    Continue,
};

struct ComptimeControl {
    ComptimeControlKind kind;
};

static ComptimeValue eval_comptime_statement(ComptimeContext* ctx, ASTStmt* statement,
                                              ComptimeControl* control);

static ComptimeValue eval_comptime_block(ComptimeContext* ctx, ASTStmt* statement,
                                         ComptimeControl* control, bool scoped) {
    if (!statement || statement->type != STMT_BLOCK) {
        return comptime_error("comptime branch must be a block");
    }
    size_t const saved_binding_count = ctx->binding_count;
    ASTBlockStmt const* block = &statement->as.block;
    for (size_t i = 0; i < block->count; ++i) {
        ComptimeControl child = {.kind = ComptimeControlKind::None};
        ComptimeValue value = eval_comptime_statement(ctx, block->statements[i], &child);
        if (value.kind == COMPTIME_ERROR || child.kind != ComptimeControlKind::None) {
            if (control) *control = child;
            if (scoped) ctx->binding_count = saved_binding_count;
            return value;
        }
    }
    if (scoped) ctx->binding_count = saved_binding_count;
    return comptime_null();
}

static bool comptime_bind_pattern(ComptimeContext* ctx, ASTPattern* pattern,
                                  ComptimeValue value, const char** error_message) {
    if (!pattern) {
        if (error_message) *error_message = "comptime for-in pattern is missing";
        return false;
    }
    switch (pattern->kind) {
        case PATTERN_WILDCARD:
            return true;
        case PATTERN_IDENTIFIER:
            if (!comptime_push_named_binding(ctx, pattern->as.identifier.name,
                                             pattern->as.identifier.name_length,
                                             pattern->as.identifier.is_mutable, value)) {
                if (error_message) *error_message = "out of memory while binding comptime pattern";
                return false;
            }
            return true;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            if ((value.kind != COMPTIME_ARRAY && value.kind != COMPTIME_TUPLE) ||
                value.as.array_val.count < pattern->as.array.element_count) {
                if (error_message) {
                    *error_message =
                        "comptime collection for-in pattern shape does not match the element";
                }
                return false;
            }
            for (size_t i = 0; i < pattern->as.array.element_count; ++i) {
                if (!comptime_bind_pattern(ctx, pattern->as.array.elements[i],
                                           value.as.array_val.elements[i], error_message)) {
                    return false;
                }
            }
            if (pattern->as.array.rest) {
                size_t const rest_count =
                    value.as.array_val.count - pattern->as.array.element_count;
                ComptimeValue* rest_elements = nullptr;
                if (rest_count > 0) {
                    rest_elements = static_cast<ComptimeValue*>(
                        arena_alloc(ctx->arena, rest_count * sizeof(ComptimeValue)));
                    if (!rest_elements) {
                        if (error_message) {
                            *error_message =
                                "out of memory while materializing comptime rest pattern";
                        }
                        return false;
                    }
                }
                for (size_t i = 0; i < rest_count; ++i) {
                    rest_elements[i] = value.as.array_val.elements[pattern->as.array.element_count + i];
                }
                ComptimeValue const rest_value =
                    (ComptimeValue){.kind = COMPTIME_ARRAY,
                                    .as.array_val.elements = rest_elements,
                                    .as.array_val.count = rest_count};
                if (!comptime_bind_pattern(ctx, pattern->as.array.rest, rest_value,
                                           error_message)) {
                    return false;
                }
            }
            return true;
        case PATTERN_STRUCT:
            if (value.kind != COMPTIME_OBJECT) {
                if (error_message) {
                    *error_message = "comptime struct pattern requires an object element";
                }
                return false;
            }
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; ++i) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                const ComptimeValue* field_value = nullptr;
                for (size_t j = 0; j < value.as.object_val.count; ++j) {
                    if (value.as.object_val.name_lengths[j] == field->name_length &&
                        memcmp(value.as.object_val.names[j], field->name,
                               field->name_length) == 0) {
                        field_value = &value.as.object_val.values[j];
                        break;
                    }
                }
                if (!field_value) {
                    if (error_message) {
                        *error_message = "comptime struct pattern field does not exist";
                    }
                    return false;
                }
                if (field->pattern) {
                    if (!comptime_bind_pattern(ctx, field->pattern, *field_value,
                                               error_message)) {
                        return false;
                    }
                } else if (!comptime_push_named_binding(
                               ctx, field->name, field->name_length, false, *field_value)) {
                    if (error_message) {
                        *error_message = "out of memory while binding comptime struct field";
                    }
                    return false;
                }
            }
            if (pattern->as.struct_pattern.rest &&
                pattern->as.struct_pattern.rest->kind != PATTERN_WILDCARD) {
                if (error_message) {
                    *error_message = "comptime struct collection rest binding is not supported yet";
                }
                return false;
            }
            return true;
        default:
            if (error_message) {
                *error_message =
                    "comptime collection for-in supports identifier, wildcard, array, and tuple "
                    "patterns";
            }
            return false;
    }
}

static ComptimeValue eval_comptime_statement(ComptimeContext* ctx, ASTStmt* statement, // NOLINT(readability-function-size): compile-time statement evaluation is one exhaustive AST state machine.
                                              ComptimeControl* control) {
    if (control) control->kind = ComptimeControlKind::None;
    if (!statement) return comptime_error("null comptime statement");

    if (statement->type == STMT_DECL) {
        ASTDecl const* decl = statement->as.decl_stmt.decl;
        if (!decl || decl->type != DECL_VARIABLE || !decl->as.var.initializer) {
            return comptime_error(
                "comptime function declarations must be initialized values");
        }
        ComptimeValue value = comptime_eval_expr(ctx, decl->as.var.initializer);
        if (value.kind == COMPTIME_ERROR) return value;
        if (!comptime_push_named_binding(ctx, decl->as.var.name,
                                         decl->as.var.name_length, decl->as.var.is_mutable,
                                         value)) {
            return comptime_error("out of memory while binding comptime local");
        }
        return comptime_null();
    }

    if (statement->type == STMT_RETURN) {
        if (control) control->kind = ComptimeControlKind::Return;
        return statement->as.return_stmt.value
                   ? comptime_eval_expr(ctx, statement->as.return_stmt.value)
                   : comptime_null();
    }

    if (statement->type == STMT_EXPRESSION && statement->as.expression.expr &&
        statement->as.expression.expr->type == EXPR_ASSIGNMENT) {
        return comptime_eval_expr(ctx, statement->as.expression.expr);
    }

    if (statement->type == STMT_BLOCK) {
        return eval_comptime_block(ctx, statement, control, true);
    }

    if (statement->type == STMT_IF) {
        ComptimeValue condition = comptime_eval_expr(ctx, statement->as.if_stmt.condition);
        if (condition.kind == COMPTIME_ERROR) return condition;
        if (condition.kind != COMPTIME_BOOL) {
            return comptime_error("comptime if condition must be boolean");
        }
        ASTStmt* selected = condition.as.bool_val ? statement->as.if_stmt.then_branch
                                                   : statement->as.if_stmt.else_branch;
        if (!selected) return comptime_null();
        return eval_comptime_statement(ctx, selected, control);
    }

    if (statement->type == STMT_BREAK) {
        if (control) control->kind = ComptimeControlKind::Break;
        return comptime_null();
    }

    if (statement->type == STMT_CONTINUE) {
        if (control) control->kind = ComptimeControlKind::Continue;
        return comptime_null();
    }

    if (statement->type == STMT_WHILE) {
        if (!statement->as.while_stmt.body) {
            return comptime_error("comptime while loop must have a body");
        }
        for (size_t iteration = 0; iteration < 100000; ++iteration) {
            ComptimeValue condition =
                comptime_eval_expr(ctx, statement->as.while_stmt.condition);
            if (condition.kind == COMPTIME_ERROR) return condition;
            if (condition.kind != COMPTIME_BOOL) {
                return comptime_error("comptime while condition must be boolean");
            }
            if (!condition.as.bool_val) return comptime_null();

            ComptimeControl body_control = {.kind = ComptimeControlKind::None};
            ComptimeValue body_value = eval_comptime_statement(
                ctx, statement->as.while_stmt.body, &body_control);
            if (body_value.kind == COMPTIME_ERROR) return body_value;
            if (body_control.kind == ComptimeControlKind::Return) {
                if (control) *control = body_control;
                return body_value;
            }
            if (body_control.kind == ComptimeControlKind::Break) return comptime_null();
            if (body_control.kind == ComptimeControlKind::Continue) continue;
        }
        return comptime_error("comptime while loop iteration limit exceeded");
    }

    if (statement->type == STMT_FOR_IN) {
        ASTForInStmt const* for_in = &statement->as.for_in;
        if (!for_in->pattern || !for_in->iterable) {
            return comptime_error("comptime for-in requires a pattern and iterable");
        }
        ComptimeValue iterable = comptime_eval_expr(ctx, for_in->iterable);
        if (iterable.kind == COMPTIME_ERROR) return iterable;
        if (!for_in->range_end) {
            if (iterable.kind != COMPTIME_ARRAY && iterable.kind != COMPTIME_TUPLE) {
                return comptime_error("comptime collection for-in requires an array or tuple");
            }
            for (size_t index = 0; index < iterable.as.array_val.count; ++index) {
                if (index >= 100000) return comptime_error("comptime for-in iteration limit exceeded");
                size_t const saved_binding_count = ctx->binding_count;
                const char* bind_error = nullptr;
                if (!comptime_bind_pattern(ctx, for_in->pattern,
                                           iterable.as.array_val.elements[index], &bind_error)) {
                    ctx->binding_count = saved_binding_count;
                    return comptime_error(bind_error ? bind_error : "comptime pattern binding failed");
                }
                ComptimeControl body_control = {.kind = ComptimeControlKind::None};
                ComptimeValue body_value =
                    eval_comptime_statement(ctx, for_in->body, &body_control);
                ctx->binding_count = saved_binding_count;
                if (body_value.kind == COMPTIME_ERROR) return body_value;
                if (body_control.kind == ComptimeControlKind::Return) {
                    if (control) *control = body_control;
                    return body_value;
                }
                if (body_control.kind == ComptimeControlKind::Break) return comptime_null();
            }
            return comptime_null();
        }
        if (for_in->pattern->kind != PATTERN_IDENTIFIER || iterable.kind != COMPTIME_INT) {
            return comptime_error("comptime for-in range requires an integer identifier pattern");
        }
        ComptimeValue end = comptime_eval_expr(ctx, for_in->range_end);
        if (end.kind == COMPTIME_ERROR) return end;
        if (end.kind != COMPTIME_INT) return comptime_error("comptime for-in range bounds must be integers");

        int64_t current = iterable.as.int_val;
        int64_t const limit = end.as.int_val;
        size_t iterations = 0;
        while (for_in->range_inclusive ? current <= limit : current < limit) {
            if (++iterations > 100000) {
                return comptime_error("comptime for-in iteration limit exceeded");
            }
            size_t const saved_binding_count = ctx->binding_count;
            if (!comptime_push_named_binding(
                    ctx, for_in->pattern->as.identifier.name,
                    for_in->pattern->as.identifier.name_length, false,
                    comptime_int(current))) {
                return comptime_error("out of memory while binding comptime for variable");
            }
            ComptimeControl body_control = {.kind = ComptimeControlKind::None};
            ComptimeValue body_value =
                eval_comptime_statement(ctx, for_in->body, &body_control);
            ctx->binding_count = saved_binding_count;
            if (body_value.kind == COMPTIME_ERROR) return body_value;
            if (body_control.kind == ComptimeControlKind::Return) {
                if (control) *control = body_control;
                return body_value;
            }
            if (body_control.kind == ComptimeControlKind::Break) return comptime_null();
            current += 1;
        }
        return comptime_null();
    }

    return comptime_error("comptime function body contains unsupported statement");
}

static ComptimeValue eval_function_body(ComptimeContext* ctx, const ASTFuncDecl* function) {
    if (!function || !function->body || function->body->type != STMT_BLOCK) {
        return comptime_error("comptime function must have a block body");
    }
    ASTBlockStmt const* block = &function->body->as.block;
    for (size_t i = 0; i < block->count; ++i) {
        ComptimeControl control = {.kind = ComptimeControlKind::None};
        ComptimeValue value = eval_comptime_statement(ctx, block->statements[i], &control);
        if (value.kind == COMPTIME_ERROR || control.kind == ComptimeControlKind::Return) {
            return value;
        }
        if (control.kind == ComptimeControlKind::Break ||
            control.kind == ComptimeControlKind::Continue) {
            return comptime_error("comptime break/continue must be inside a loop");
        }
    }
    return comptime_error("comptime function must return a value");
}

static ComptimeValue eval_lambda_call(ComptimeContext* ctx, const ASTLambdaExpr* lambda,
                                      const ASTCallExpr* call,
                                      ComptimeValue* closure_value) {
    if (!lambda || !call) return comptime_error("comptime lambda call target is missing");
    if (call->arg_count > lambda->param_count) {
        return comptime_error("comptime lambda argument count mismatch");
    }
    if (ctx->call_depth >= 64) {
        return comptime_error("comptime function call depth exceeded");
    }

    ComptimeValue* explicit_arguments = nullptr;
    if (call->arg_count > 0) {
        explicit_arguments = static_cast<ComptimeValue*>(
            arena_alloc(ctx->arena, call->arg_count * sizeof(ComptimeValue)));
        if (!explicit_arguments) {
            return comptime_error("out of memory while evaluating comptime lambda arguments");
        }
        for (size_t i = 0; i < call->arg_count; ++i) {
            explicit_arguments[i] = comptime_eval_expr(ctx, call->arguments[i]);
            if (explicit_arguments[i].kind == COMPTIME_ERROR) {
                return explicit_arguments[i];
            }
        }
    }

    size_t const saved_binding_count = ctx->binding_count;
    ctx->call_depth++;
    const size_t capture_binding_start = ctx->binding_count;
    if (closure_value) {
        if (closure_value->kind != COMPTIME_FUNCTION ||
            closure_value->as.function_val.lambda != lambda ||
            closure_value->as.function_val.capture_count < lambda->capture_count) {
            ctx->binding_count = saved_binding_count;
            ctx->call_depth--;
            return comptime_error("comptime closure value does not match its lambda");
        }
        for (size_t i = 0; i < closure_value->as.function_val.capture_count; ++i) {
            bool is_mutable = false;
            for (size_t capture_index = 0; capture_index < lambda->capture_count;
                 ++capture_index) {
                const ASTCapture* capture = &lambda->captures[capture_index];
                if (capture->name_length == closure_value->as.function_val.capture_name_lengths[i] &&
                    memcmp(capture->name, closure_value->as.function_val.capture_names[i],
                           capture->name_length) == 0) {
                    is_mutable = capture->is_mutable;
                    break;
                }
            }
            if (!comptime_push_named_binding(
                    ctx, closure_value->as.function_val.capture_names[i],
                    closure_value->as.function_val.capture_name_lengths[i], is_mutable,
                    closure_value->as.function_val.capture_values[i])) {
                ctx->binding_count = saved_binding_count;
                ctx->call_depth--;
                return comptime_error("out of memory while binding comptime closure captures");
            }
        }
    }
    for (size_t i = 0; i < lambda->param_count; ++i) {
        ASTParam const* param = &lambda->params[i];
        ComptimeValue value;
        if (i < call->arg_count) {
            value = explicit_arguments[i];
        } else if (param->default_expr) {
            value = comptime_eval_expr(ctx, param->default_expr);
        } else {
            ctx->binding_count = saved_binding_count;
            ctx->call_depth--;
            return comptime_error("comptime lambda argument count mismatch");
        }
        if (value.kind == COMPTIME_ERROR) {
            ctx->binding_count = saved_binding_count;
            ctx->call_depth--;
            return value;
        }
        if (!comptime_push_binding(ctx, param, value)) {
            ctx->binding_count = saved_binding_count;
            ctx->call_depth--;
            return comptime_error("out of memory while binding comptime lambda arguments");
        }
    }

    ComptimeValue result;
    if (lambda->is_expression && lambda->body_expr) {
        result = comptime_eval_expr(ctx, lambda->body_expr);
    } else if (lambda->body_block) {
        ComptimeControl control = {.kind = ComptimeControlKind::None};
        result = eval_comptime_block(ctx, lambda->body_block, &control, true);
        if (result.kind != COMPTIME_ERROR && control.kind != ComptimeControlKind::Return) {
            result = comptime_error("comptime lambda must return a value");
        }
    } else {
        result = comptime_error("comptime lambda body is missing");
    }
    if (closure_value && ctx->binding_count >=
                           capture_binding_start + closure_value->as.function_val.capture_count) {
        for (size_t i = 0; i < closure_value->as.function_val.capture_count; ++i) {
            closure_value->as.function_val.capture_values[i] =
                ctx->bindings[capture_binding_start + i].value;
        }
    }
    ctx->binding_count = saved_binding_count;
    ctx->call_depth--;
    return result;
}

static ComptimeValue eval_call(ComptimeContext* ctx, ASTExpr* expr) {
    ASTCallExpr const* call = &expr->as.call;
    if (!call->callee) return comptime_error("comptime call target is missing");
    ASTExpr* callee = call->callee;
    while (callee && callee->type == EXPR_GROUPING) {
        callee = callee->as.grouping.expr;
    }
    if (callee && callee->type == EXPR_LAMBDA) {
        return eval_lambda_call(ctx, &callee->as.lambda, call, nullptr);
    }

    ASTFuncDecl const* function = nullptr;
    ComptimeValue receiver = comptime_null();
    size_t parameter_offset = 0;
    if (callee && callee->type == EXPR_IDENTIFIER) {
        ComptimeValue bound_value;
        if (comptime_try_lookup_name(ctx, callee->as.identifier.name,
                                     callee->as.identifier.length, &bound_value)) {
            if (bound_value.kind != COMPTIME_FUNCTION) {
                return comptime_error("comptime identifier is not callable");
            }
            return eval_lambda_call(ctx, bound_value.as.function_val.lambda, call,
                                    &bound_value);
        }
        function = comptime_find_function(
            ctx, callee->as.identifier.name, callee->as.identifier.length);
    } else if (callee && callee->type == EXPR_MEMBER) {
        receiver = comptime_eval_expr(ctx, callee->as.member.object);
        if (receiver.kind == COMPTIME_ERROR) return receiver;
        if (receiver.kind == COMPTIME_OBJECT) {
            for (size_t i = 0; i < receiver.as.object_val.count; ++i) {
                if (receiver.as.object_val.name_lengths[i] == callee->as.member.member_length &&
                    memcmp(receiver.as.object_val.names[i], callee->as.member.member,
                            callee->as.member.member_length) == 0) {
                    ComptimeValue* field = &receiver.as.object_val.values[i];
                    if (field->kind == COMPTIME_FUNCTION) {
                        return eval_lambda_call(ctx, field->as.function_val.lambda, call, field);
                    }
                    return comptime_error("comptime member is not callable");
                }
            }
        }
        function = comptime_find_method(
            ctx, callee->as.member.member, callee->as.member.member_length);
        parameter_offset = 1;
    } else if (callee && callee->type == EXPR_INDEX) {
        ComptimeValue indexed = eval_index(ctx, callee);
        if (indexed.kind != COMPTIME_FUNCTION) {
            return indexed.kind == COMPTIME_ERROR
                       ? indexed
                       : comptime_error("comptime indexed value is not callable");
        }
        return eval_lambda_call(ctx, indexed.as.function_val.lambda, call, &indexed);
    } else {
        return comptime_error("only named functions and methods are available at compile time");
    }
    if (!function) return comptime_error("function is not available at compile time");
    if (parameter_offset > function->param_count ||
        call->arg_count > function->param_count - parameter_offset) {
        return comptime_error("comptime function argument count mismatch");
    }
    if (parameter_offset > 0 &&
        (function->param_count == 0 || function->params[0].name_length != 4 ||
         memcmp(function->params[0].name, "self", 4) != 0)) {
        return comptime_error("comptime method requires an explicit self receiver");
    }
    if (ctx->call_depth >= 64) {
        return comptime_error("comptime function call depth exceeded");
    }

    size_t const saved_binding_count = ctx->binding_count;
    ctx->call_depth++;
    if (parameter_offset > 0 && !comptime_push_binding(ctx, &function->params[0], receiver)) {
        ctx->binding_count = saved_binding_count;
        ctx->call_depth--;
        return comptime_error("out of memory while binding comptime receiver");
    }
    for (size_t i = parameter_offset; i < function->param_count; ++i) {
        size_t const argument_index = i - parameter_offset;
        ASTExpr* argument = argument_index < call->arg_count
                                ? call->arguments[argument_index]
                                : function->params[i].default_expr;
        if (!argument) {
            ctx->binding_count = saved_binding_count;
            ctx->call_depth--;
            return comptime_error("comptime function argument count mismatch");
        }
        ComptimeValue value = comptime_eval_expr(ctx, argument);
        if (value.kind == COMPTIME_ERROR) {
            ctx->binding_count = saved_binding_count;
            ctx->call_depth--;
            return value;
        }
        if (!comptime_push_binding(ctx, &function->params[i], value)) {
            ctx->binding_count = saved_binding_count;
            ctx->call_depth--;
            return comptime_error("out of memory while binding comptime arguments");
        }
    }
    ComptimeValue result = eval_function_body(ctx, function);
    ctx->binding_count = saved_binding_count;
    ctx->call_depth--;
    return result;
}

static void append_comptime_value_string(std::string& output, ComptimeValue value) {
    char buffer[64];
    switch (value.kind) {
        case COMPTIME_INT:
            snprintf(buffer, sizeof(buffer), "%lld", (long long)value.as.int_val);
            output += buffer;
            break;
        case COMPTIME_FLOAT:
            snprintf(buffer, sizeof(buffer), "%g", value.as.float_val);
            output += buffer;
            break;
        case COMPTIME_BOOL:
            output += value.as.bool_val ? "true" : "false";
            break;
        case COMPTIME_STRING:
            if (value.as.string_val.data && value.as.string_val.length > 0) {
                output.append(value.as.string_val.data, value.as.string_val.length);
            }
            break;
        case COMPTIME_NULL:
            output += "null";
            break;
        case COMPTIME_ARRAY:
        case COMPTIME_TUPLE:
            output += "[Array(";
            output += std::to_string(value.as.array_val.count);
            output += ")]";
            break;
        case COMPTIME_OBJECT:
            output += "<object>";
            break;
        case COMPTIME_FUNCTION:
            output += "<function>";
            break;
        case COMPTIME_ERROR:
            break;
    }
}

static ComptimeValue comptime_eval_expr_core(ComptimeContext* ctx, ASTExpr* expr) {
    if (!expr) {
        return comptime_error("null expression");
    }

    switch (expr->type) {
        case EXPR_INTEGER:
            return comptime_int(expr->as.integer_lit.value);

        case EXPR_FLOAT:
            return comptime_float(expr->as.float_lit.value);

        case EXPR_STRING:
            return comptime_string(expr->as.string_lit.value, expr->as.string_lit.length);

        case EXPR_BOOL:
            return comptime_bool(expr->as.bool_lit.value);

        case EXPR_NULL:
            return comptime_null();

        case EXPR_IDENTIFIER:
            return comptime_lookup_binding(ctx, expr);

        case EXPR_CALL:
            return eval_call(ctx, expr);

        case EXPR_INDEX:
            return eval_index(ctx, expr);

        case EXPR_MEMBER:
            return eval_member(ctx, expr);

        case EXPR_ASSIGNMENT:
            return eval_assignment(ctx, expr);

        case EXPR_UNARY:
            return eval_unary(ctx, expr);

        case EXPR_BINARY:
            return eval_binary(ctx, expr);

        case EXPR_GROUPING:
            return comptime_eval_expr(ctx, expr->as.grouping.expr);

        case EXPR_LAMBDA:
            return comptime_make_lambda_value(ctx, &expr->as.lambda);

        case EXPR_ARRAY:
        case EXPR_TUPLE: {
            ComptimeValue* elements = static_cast<ComptimeValue*>(
                arena_alloc(ctx->arena, expr->as.array.count * sizeof(ComptimeValue)));
            if (expr->as.array.count > 0 && !elements) {
                return comptime_error("out of memory while evaluating aggregate");
            }
            for (size_t i = 0; i < expr->as.array.count; i++) {
                elements[i] = comptime_eval_expr(ctx, expr->as.array.elements[i]);
                if (elements[i].kind == COMPTIME_ERROR) {
                    return elements[i];
                }
            }
            return (ComptimeValue){.kind = expr->type == EXPR_TUPLE
                                               ? COMPTIME_TUPLE
                                               : COMPTIME_ARRAY,
                                   .as.array_val.elements = elements,
                                   .as.array_val.count = expr->as.array.count};
        }

        case EXPR_STRUCT:
        case EXPR_OBJECT: {
            const ASTStructField* fields = expr->type == EXPR_STRUCT
                                                ? expr->as.struct_lit.fields
                                                : expr->as.object_lit.fields;
            size_t const count = expr->type == EXPR_STRUCT ? expr->as.struct_lit.field_count
                                                           : expr->as.object_lit.field_count;
            const char** names = nullptr;
            size_t* name_lengths = nullptr;
            ComptimeValue* values = nullptr;
            if (count > 0) {
                names = static_cast<const char**>(
                    arena_alloc(ctx->arena, count * sizeof(const char*)));
                name_lengths = static_cast<size_t*>(
                    arena_alloc(ctx->arena, count * sizeof(size_t)));
                values = static_cast<ComptimeValue*>(
                    arena_alloc(ctx->arena, count * sizeof(ComptimeValue)));
            }
            if (count > 0 && (!names || !name_lengths || !values)) {
                return comptime_error("out of memory while evaluating object");
            }
            for (size_t i = 0; i < count; i++) {
                const ASTStructField* field = &fields[i];
                names[i] = field->name;
                name_lengths[i] = field->name_length;
                values[i] = comptime_eval_expr(ctx, field->value);
                if (values[i].kind == COMPTIME_ERROR) {
                    return values[i];
                }
            }
            return (ComptimeValue){.kind = COMPTIME_OBJECT,
                                   .as.object_val.names = names,
                                   .as.object_val.name_lengths = name_lengths,
                                   .as.object_val.values = values,
                                   .as.object_val.count = count,
                                   .as.object_val.type_name =
                                       expr->type == EXPR_STRUCT ? expr->as.struct_lit.type_name
                                                                  : nullptr,
                                   .as.object_val.type_name_length =
                                       expr->type == EXPR_STRUCT
                                           ? expr->as.struct_lit.type_name_length
                                           : 0,
                                   .as.object_val.is_struct = expr->type == EXPR_STRUCT};
        }

        case EXPR_INTERPOLATED: {
            std::string rendered;
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                const ASTInterpPart* part = &expr->as.interpolated.parts[i];
                if (part->is_literal) {
                    if (part->as.string.value && part->as.string.length > 0) {
                        rendered.append(part->as.string.value, part->as.string.length);
                    }
                    continue;
                }

                ComptimeValue value = comptime_eval_expr(ctx, part->as.expr);
                if (value.kind == COMPTIME_ERROR) {
                    return value;
                }
                append_comptime_value_string(rendered, value);
            }

            char* data = static_cast<char*>(arena_alloc(ctx->arena, rendered.size() + 1));
            if (!data) {
                return comptime_error("out of memory while evaluating interpolation");
            }
            if (!rendered.empty()) {
                memcpy(data, rendered.data(), rendered.size());
            }
            data[rendered.size()] = '\0';
            return comptime_string(data, rendered.size());
        }

        case EXPR_COMPTIME:
            if (expr->as.comptime.is_block) {
                return comptime_error("comptime blocks cannot be evaluated as expressions");
            }
            return comptime_eval_expr(ctx, expr->as.comptime.expr);

        default:
            return comptime_error("expression cannot be evaluated at compile time");
    }
}

ComptimeValue comptime_eval_expr(ComptimeContext* ctx, ASTExpr* expr) {
    ComptimeValue result = comptime_eval_expr_core(ctx, expr);
    if (result.kind == COMPTIME_ERROR && ctx) {
        ctx->had_error = true;
        ctx->error_msg = result.as.error.message;
    }
    return result;
}

static ComptimeValue eval_unary(ComptimeContext* ctx, ASTExpr* expr) {
    ComptimeValue operand = comptime_eval_expr(ctx, expr->as.unary.operand);
    if (operand.kind == COMPTIME_ERROR) {
        return operand;
    }

    switch (expr->as.unary.op) {
        case ASTTokenKind::MINUS:
            if (operand.kind == COMPTIME_INT) {
                return comptime_int(-operand.as.int_val);
            } else if (operand.kind == COMPTIME_FLOAT) {
                return comptime_float(-operand.as.float_val);
            }
            return comptime_error("unary minus requires numeric operand");

        case ASTTokenKind::NOT:
            if (operand.kind == COMPTIME_BOOL) {
                return comptime_bool(!operand.as.bool_val);
            }
            return comptime_error("logical not requires boolean operand");

        case ASTTokenKind::BIT_NOT:
            if (operand.kind == COMPTIME_INT) {
                return comptime_int(~operand.as.int_val);
            }
            return comptime_error("bitwise not requires integer operand");

        default:
            return comptime_error("unsupported unary operator");
    }
}

static ComptimeValue eval_binary(ComptimeContext* ctx, ASTExpr* expr) {
    ComptimeValue left = comptime_eval_expr(ctx, expr->as.binary.left);
    if (left.kind == COMPTIME_ERROR) {
        return left;
    }

    ComptimeValue right = comptime_eval_expr(ctx, expr->as.binary.right);
    if (right.kind == COMPTIME_ERROR) {
        return right;
    }

    ASTTokenKind const op = expr->as.binary.op;

    // Integer operations
    if (left.kind == COMPTIME_INT && right.kind == COMPTIME_INT) {
        int64_t const l = left.as.int_val;
        int64_t const r = right.as.int_val;

        switch (op) {
            case ASTTokenKind::PLUS:
                return comptime_int(l + r);
            case ASTTokenKind::MINUS:
                return comptime_int(l - r);
            case ASTTokenKind::STAR:
                return comptime_int(l * r);
            case ASTTokenKind::SLASH:
                if (r == 0) {
                    return comptime_error("division by zero");
                }
                return comptime_int(l / r);
            case ASTTokenKind::MODULO:
                if (r == 0) {
                    return comptime_error("modulo by zero");
                }
                return comptime_int(l % r);
            case ASTTokenKind::BIT_AND:
                return comptime_int(l & r);
            case ASTTokenKind::BIT_OR:
                return comptime_int(l | r);
            case ASTTokenKind::BIT_XOR:
                return comptime_int(l ^ r);
            case ASTTokenKind::LEFT_SHIFT:
                return comptime_int(l << r);
            case ASTTokenKind::RIGHT_SHIFT:
                return comptime_int(l >> r);
            case ASTTokenKind::LESS:
                return comptime_bool(l < r);
            case ASTTokenKind::LESS_EQUAL:
                return comptime_bool(l <= r);
            case ASTTokenKind::GREATER:
                return comptime_bool(l > r);
            case ASTTokenKind::GREATER_EQUAL:
                return comptime_bool(l >= r);
            case ASTTokenKind::EQUAL:
                return comptime_bool(l == r);
            case ASTTokenKind::NOT_EQUAL:
                return comptime_bool(l != r);
            default:
                break;
        }
    }

    // Float operations (including int + float)
    if ((left.kind == COMPTIME_FLOAT || left.kind == COMPTIME_INT) &&
        (right.kind == COMPTIME_FLOAT || right.kind == COMPTIME_INT)) {
        double const l =
            (left.kind == COMPTIME_FLOAT) ? left.as.float_val : (double)left.as.int_val;
        double const r =
            (right.kind == COMPTIME_FLOAT) ? right.as.float_val : (double)right.as.int_val;

        switch (op) {
            case ASTTokenKind::PLUS:
                return comptime_float(l + r);
            case ASTTokenKind::MINUS:
                return comptime_float(l - r);
            case ASTTokenKind::STAR:
                return comptime_float(l * r);
            case ASTTokenKind::SLASH:
                if (r == 0.0) {
                    return comptime_error("division by zero");
                }
                return comptime_float(l / r);
            case ASTTokenKind::MODULO:
                if (r == 0.0) {
                    return comptime_error("modulo by zero");
                }
                return comptime_float(fmod(l, r));
            case ASTTokenKind::LESS:
                return comptime_bool(l < r);
            case ASTTokenKind::LESS_EQUAL:
                return comptime_bool(l <= r);
            case ASTTokenKind::GREATER:
                return comptime_bool(l > r);
            case ASTTokenKind::GREATER_EQUAL:
                return comptime_bool(l >= r);
            case ASTTokenKind::EQUAL:
                return comptime_bool(l == r);
            case ASTTokenKind::NOT_EQUAL:
                return comptime_bool(l != r);
            default:
                break;
        }
    }

    // Boolean operations
    if (left.kind == COMPTIME_BOOL && right.kind == COMPTIME_BOOL) {
        bool const l = left.as.bool_val;
        bool const r = right.as.bool_val;

        switch (op) {
            case ASTTokenKind::AND:
                return comptime_bool(l && r);
            case ASTTokenKind::OR:
                return comptime_bool(l || r);
            case ASTTokenKind::EQUAL:
                return comptime_bool(l == r);
            case ASTTokenKind::NOT_EQUAL:
                return comptime_bool(l != r);
            default:
                break;
        }
    }

    // String concatenation
    if (left.kind == COMPTIME_STRING && right.kind == COMPTIME_STRING &&
        op == ASTTokenKind::PLUS) {
        size_t const new_len = left.as.string_val.length + right.as.string_val.length;
        char* new_str = static_cast<char*>(arena_alloc(ctx->arena, new_len + 1));
        memcpy(new_str, left.as.string_val.data, left.as.string_val.length);
        memcpy(new_str + left.as.string_val.length, right.as.string_val.data,
               right.as.string_val.length);
        new_str[new_len] = '\0';
        return comptime_string(new_str, new_len);
    }

    // String equality
    if (left.kind == COMPTIME_STRING && right.kind == COMPTIME_STRING) {
        bool const equal = (left.as.string_val.length == right.as.string_val.length) &&
                           (memcmp(left.as.string_val.data, right.as.string_val.data,
                                   left.as.string_val.length) == 0);
        switch (op) {
            case ASTTokenKind::EQUAL:
                return comptime_bool(equal);
            case ASTTokenKind::NOT_EQUAL:
                return comptime_bool(!equal);
            default:
                break;
        }
    }

    // Null comparisons
    if (left.kind == COMPTIME_NULL || right.kind == COMPTIME_NULL) {
        bool const both_null = (left.kind == COMPTIME_NULL && right.kind == COMPTIME_NULL);
        switch (op) {
            case ASTTokenKind::EQUAL:
                return comptime_bool(both_null);
            case ASTTokenKind::NOT_EQUAL:
                return comptime_bool(!both_null);
            default:
                break;
        }
    }

    return comptime_error("unsupported binary operation for these types");
}

// ============================================================================
// Value to Expression Conversion
// ============================================================================

static bool comptime_capture_name_matches(const char* name, size_t name_length,
                                          const ComptimeValue& value,
                                          size_t* out_index) {
    if (!name || !value.as.function_val.capture_names ||
        !value.as.function_val.capture_name_lengths) {
        return false;
    }
    for (size_t i = 0; i < value.as.function_val.capture_count; ++i) {
        if (value.as.function_val.capture_name_lengths[i] == name_length &&
            memcmp(value.as.function_val.capture_names[i], name, name_length) == 0) {
            if (out_index) {
                *out_index = i;
            }
            return true;
        }
    }
    return false;
}


static ASTExpr* comptime_replace_captured_expr(Arena* arena, ASTExpr* expr,
                                               const ComptimeValue& closure);

static void comptime_remove_materialized_captures(Arena* arena, ASTLambdaExpr* lambda,
                                                  const ComptimeValue& closure) {
    if (!lambda || lambda->capture_count == 0 || !lambda->captures) {
        return;
    }
    size_t kept_count = 0;
    for (size_t i = 0; i < lambda->capture_count; ++i) {
        if (!comptime_capture_name_matches(lambda->captures[i].name,
                                           lambda->captures[i].name_length, closure, nullptr)) {
            kept_count++;
        }
    }
    if (kept_count == lambda->capture_count) {
        return;
    }
    ASTCapture* kept = nullptr;
    if (kept_count > 0) {
        kept = static_cast<ASTCapture*>(arena_alloc(arena, kept_count * sizeof(ASTCapture)));
        if (!kept) {
            return;
        }
    }
    if (kept_count > 0) {
        size_t output_index = 0;
        for (size_t i = 0; i < lambda->capture_count; ++i) {
            if (!comptime_capture_name_matches(lambda->captures[i].name,
                                               lambda->captures[i].name_length, closure, nullptr)) {
                kept[output_index++] = lambda->captures[i];
                kept[output_index - 1].index = (uint32_t)(output_index - 1);
            }
        }
    }
    lambda->captures = kept;
    lambda->capture_count = kept_count;
}

static void comptime_replace_captured_stmt(Arena* arena, ASTStmt* stmt,
                                           const ComptimeValue& closure) {
    if (!stmt) {
        return;
    }
    switch (stmt->type) {
        case STMT_EXPRESSION:
            stmt->as.expression.expr =
                comptime_replace_captured_expr(arena, stmt->as.expression.expr, closure);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; ++i) {
                comptime_replace_captured_stmt(arena, stmt->as.block.statements[i], closure);
            }
            break;
        case STMT_IF:
            stmt->as.if_stmt.condition =
                comptime_replace_captured_expr(arena, stmt->as.if_stmt.condition, closure);
            comptime_replace_captured_stmt(arena, stmt->as.if_stmt.then_branch, closure);
            comptime_replace_captured_stmt(arena, stmt->as.if_stmt.else_branch, closure);
            stmt->as.if_stmt.binding_value =
                comptime_replace_captured_expr(arena, stmt->as.if_stmt.binding_value, closure);
            break;
        case STMT_WHILE:
            stmt->as.while_stmt.condition =
                comptime_replace_captured_expr(arena, stmt->as.while_stmt.condition, closure);
            comptime_replace_captured_stmt(arena, stmt->as.while_stmt.body, closure);
            break;
        case STMT_FOR:
            comptime_replace_captured_stmt(arena, stmt->as.for_stmt.init, closure);
            stmt->as.for_stmt.condition =
                comptime_replace_captured_expr(arena, stmt->as.for_stmt.condition, closure);
            stmt->as.for_stmt.increment =
                comptime_replace_captured_expr(arena, stmt->as.for_stmt.increment, closure);
            comptime_replace_captured_stmt(arena, stmt->as.for_stmt.body, closure);
            break;
        case STMT_FOR_IN:
            stmt->as.for_in.iterable =
                comptime_replace_captured_expr(arena, stmt->as.for_in.iterable, closure);
            stmt->as.for_in.range_end =
                comptime_replace_captured_expr(arena, stmt->as.for_in.range_end, closure);
            comptime_replace_captured_stmt(arena, stmt->as.for_in.body, closure);
            break;
        case STMT_RETURN:
            stmt->as.return_stmt.value =
                comptime_replace_captured_expr(arena, stmt->as.return_stmt.value, closure);
            break;
        case STMT_THROW:
            stmt->as.throw_stmt.value =
                comptime_replace_captured_expr(arena, stmt->as.throw_stmt.value, closure);
            break;
        case STMT_DEFER:
            comptime_replace_captured_stmt(arena, stmt->as.defer_stmt.stmt, closure);
            break;
        case STMT_COMPTIME:
            comptime_replace_captured_stmt(arena, stmt->as.comptime.body, closure);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl &&
                stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                stmt->as.decl_stmt.decl->as.var.initializer = comptime_replace_captured_expr(
                    arena, stmt->as.decl_stmt.decl->as.var.initializer, closure);
            }
            break;
        case STMT_TRY:
            comptime_replace_captured_stmt(arena, stmt->as.try_catch.try_body, closure);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; ++i) {
                comptime_replace_captured_stmt(arena,
                                               stmt->as.try_catch.catch_clauses[i].body, closure);
            }
            comptime_replace_captured_stmt(arena, stmt->as.try_catch.finally_body, closure);
            break;
        case STMT_BREAK:
        case STMT_CONTINUE:
        case STMT_EMPTY:
            break;
    }
}

static ASTExpr* comptime_replace_captured_expr(Arena* arena, ASTExpr* expr,
                                               const ComptimeValue& closure) {
    if (!expr) {
        return nullptr;
    }
    switch (expr->type) {
        case EXPR_IDENTIFIER: {
            size_t capture_index = 0;
            if (comptime_capture_name_matches(expr->as.identifier.name,
                                               expr->as.identifier.length, closure,
                                               &capture_index)) {
                return comptime_value_to_expr(
                    arena, closure.as.function_val.capture_values[capture_index],
                    expr->location);
            }
            return expr;
        }
        case EXPR_BINARY:
            expr->as.binary.left =
                comptime_replace_captured_expr(arena, expr->as.binary.left, closure);
            expr->as.binary.right =
                comptime_replace_captured_expr(arena, expr->as.binary.right, closure);
            break;
        case EXPR_UNARY:
            expr->as.unary.operand =
                comptime_replace_captured_expr(arena, expr->as.unary.operand, closure);
            break;
        case EXPR_TERNARY:
            expr->as.ternary.condition =
                comptime_replace_captured_expr(arena, expr->as.ternary.condition, closure);
            expr->as.ternary.then_expr =
                comptime_replace_captured_expr(arena, expr->as.ternary.then_expr, closure);
            expr->as.ternary.else_expr =
                comptime_replace_captured_expr(arena, expr->as.ternary.else_expr, closure);
            break;
        case EXPR_GROUPING:
            expr->as.grouping.expr =
                comptime_replace_captured_expr(arena, expr->as.grouping.expr, closure);
            break;
        case EXPR_CALL:
            expr->as.call.callee =
                comptime_replace_captured_expr(arena, expr->as.call.callee, closure);
            for (size_t i = 0; i < expr->as.call.arg_count; ++i) {
                expr->as.call.arguments[i] =
                    comptime_replace_captured_expr(arena, expr->as.call.arguments[i], closure);
            }
            break;
        case EXPR_INDEX:
            expr->as.index.array =
                comptime_replace_captured_expr(arena, expr->as.index.array, closure);
            expr->as.index.index =
                comptime_replace_captured_expr(arena, expr->as.index.index, closure);
            break;
        case EXPR_MEMBER:
            expr->as.member.object =
                comptime_replace_captured_expr(arena, expr->as.member.object, closure);
            break;
        case EXPR_SCOPE_ACCESS:
            expr->as.scope.object =
                comptime_replace_captured_expr(arena, expr->as.scope.object, closure);
            break;
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t i = 0; i < expr->as.array.count; ++i) {
                expr->as.array.elements[i] =
                    comptime_replace_captured_expr(arena, expr->as.array.elements[i], closure);
            }
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; ++i) {
                expr->as.struct_lit.fields[i].value = comptime_replace_captured_expr(
                    arena, expr->as.struct_lit.fields[i].value, closure);
            }
            break;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; ++i) {
                expr->as.object_lit.fields[i].value = comptime_replace_captured_expr(
                    arena, expr->as.object_lit.fields[i].value, closure);
            }
            break;
        case EXPR_ASSIGNMENT:
            expr->as.assign.target =
                comptime_replace_captured_expr(arena, expr->as.assign.target, closure);
            expr->as.assign.value =
                comptime_replace_captured_expr(arena, expr->as.assign.value, closure);
            break;
        case EXPR_LAMBDA:
            if (expr->as.lambda.is_expression) {
                expr->as.lambda.body_expr =
                    comptime_replace_captured_expr(arena, expr->as.lambda.body_expr, closure);
            } else {
                comptime_replace_captured_stmt(arena, expr->as.lambda.body_block, closure);
            }
            comptime_remove_materialized_captures(arena, &expr->as.lambda, closure);
            break;
        case EXPR_INTERPOLATED:
            for (size_t i = 0; i < expr->as.interpolated.part_count; ++i) {
                if (!expr->as.interpolated.parts[i].is_literal) {
                    expr->as.interpolated.parts[i].as.expr = comptime_replace_captured_expr(
                        arena, expr->as.interpolated.parts[i].as.expr, closure);
                }
            }
            break;
        case EXPR_COMPTIME:
            expr->as.comptime.expr =
                comptime_replace_captured_expr(arena, expr->as.comptime.expr, closure);
            break;
        case EXPR_MATCH:
            expr->as.match.subject =
                comptime_replace_captured_expr(arena, expr->as.match.subject, closure);
            for (size_t i = 0; i < expr->as.match.arm_count; ++i) {
                expr->as.match.arms[i].value =
                    comptime_replace_captured_expr(arena, expr->as.match.arms[i].value, closure);
                comptime_replace_captured_stmt(arena, expr->as.match.arms[i].body, closure);
            }
            break;
        case EXPR_CAST:
            expr->as.cast.operand =
                comptime_replace_captured_expr(arena, expr->as.cast.operand, closure);
            break;
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
        case EXPR_DESTRUCT_ASSIGN:
        case EXPR_MACRO_CALL:
            break;
    }
    return expr;
}

static ASTExpr* comptime_materialize_function(Arena* arena, const ComptimeValue& value,
                                               Location loc) {
    if (!arena || value.kind != COMPTIME_FUNCTION || !value.as.function_val.lambda) {
        return nullptr;
    }
    ASTExpr source = {};
    source.type = EXPR_LAMBDA;
    source.location = loc;
    source.as.lambda = *value.as.function_val.lambda;
    ASTExpr* materialized = ast_clone_expr(arena, &source, AST_CLONE_DEFAULT);
    if (!materialized) {
        return nullptr;
    }
    if (materialized->as.lambda.is_expression) {
        materialized->as.lambda.body_expr = comptime_replace_captured_expr(
            arena, materialized->as.lambda.body_expr, value);
    } else {
        comptime_replace_captured_stmt(arena, materialized->as.lambda.body_block, value);
    }
    comptime_remove_materialized_captures(arena, &materialized->as.lambda, value);
    return materialized;
}

ASTExpr* comptime_value_to_expr(Arena* arena, ComptimeValue value, Location loc) {
    if (!arena) {
        return nullptr;
    }

    switch (value.kind) {
        case COMPTIME_INT:
            return ast_integer_lit(arena, value.as.int_val, loc);
        case COMPTIME_FLOAT:
            return ast_float_lit(arena, value.as.float_val, loc);
        case COMPTIME_BOOL:
            return ast_bool_lit(arena, value.as.bool_val, loc);
        case COMPTIME_NULL:
            return ast_null_lit(arena, loc);
        case COMPTIME_STRING: {
            char* copy = static_cast<char*>(arena_alloc(arena, value.as.string_val.length + 1));
            if (!copy) {
                return nullptr;
            }
            if (value.as.string_val.length > 0 && value.as.string_val.data) {
                memcpy(copy, value.as.string_val.data, value.as.string_val.length);
            }
            copy[value.as.string_val.length] = '\0';
            return ast_string_lit(arena, copy, value.as.string_val.length, loc);
        }
        case COMPTIME_ARRAY:
        case COMPTIME_TUPLE: {
            ASTExpr** elements = nullptr;
            if (value.as.array_val.count > 0) {
                elements = static_cast<ASTExpr**>(
                    arena_alloc(arena, sizeof(ASTExpr*) * value.as.array_val.count));
                if (!elements) {
                    return nullptr;
                }
                for (size_t i = 0; i < value.as.array_val.count; i++) {
                    elements[i] = comptime_value_to_expr(arena, value.as.array_val.elements[i], loc);
                    if (!elements[i]) {
                        return nullptr;
                    }
                }
            }
            return value.kind == COMPTIME_TUPLE
                       ? ast_tuple_lit(arena, elements, value.as.array_val.count, loc)
                       : ast_array_lit(arena, elements, value.as.array_val.count, loc);
        }
        case COMPTIME_OBJECT: {
            ASTStructField* fields = nullptr;
            size_t const count = value.as.object_val.count;
            if (count > 0) {
                fields = static_cast<ASTStructField*>(
                    arena_alloc(arena, count * sizeof(ASTStructField)));
                if (!fields) {
                    return nullptr;
                }
            }
            for (size_t i = 0; i < count; i++) {
                fields[i].name = value.as.object_val.names[i];
                fields[i].name_length = value.as.object_val.name_lengths[i];
                fields[i].value = comptime_value_to_expr(
                    arena, value.as.object_val.values[i], loc);
                fields[i].is_spread = false;
                fields[i].key_is_string = false;
                if (!fields[i].value) {
                    return nullptr;
                }
            }
            if (value.as.object_val.is_struct && value.as.object_val.type_name) {
                return ast_struct_lit(arena, value.as.object_val.type_name,
                                      value.as.object_val.type_name_length, fields, count, loc);
            }
            return ast_object_lit(arena, fields, count, loc);
        }
        case COMPTIME_FUNCTION:
            return comptime_materialize_function(arena, value, loc);
        case COMPTIME_ERROR:
        default:
            return nullptr;
    }
}

}  // namespace vj::semantic
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#include "vj/ast.hpp"
