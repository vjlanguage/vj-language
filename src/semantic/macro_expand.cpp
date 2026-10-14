/**
 * @file macro_expand.c
 * @brief Macro expansion implementation
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/ast_clone.hpp"
using enum ASTCloneFlags;
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include "vj/token.hpp"
#include "vj/macro_expand.hpp"
#include "vj/macro_expand_impl.hpp"

using enum ASTPatternKind;

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>

#define macro_env_create macro_env_create_impl
#define macro_env_define macro_env_define_impl
#define macro_env_lookup macro_env_lookup_impl
#define macro_expand_context_init macro_expand_context_init_impl
#define macro_expand_call macro_expand_call_impl
#define macro_expand_expr macro_expand_expr_impl
#define macro_expand_stmt macro_expand_stmt_impl
#define macro_collect_definitions macro_collect_definitions_impl
#define macro_expand_program macro_expand_program_impl
#define macro_expand_program_with_context macro_expand_program_with_context_impl

namespace vj::semantic {

static void macro_set_error(MacroExpandContext* ctx, const char* message, Location loc);

static bool macro_arena_contains(const MacroExpandContext* ctx, const void* pointer) {
    if (!ctx || !ctx->arena || !pointer) return false;
    uintptr_t const address = reinterpret_cast<uintptr_t>(pointer);
    for (const ArenaBlock* block = ctx->arena->current; block; block = block->next) {
        uintptr_t const begin = reinterpret_cast<uintptr_t>(block->memory);
        if (address >= begin && address - begin < block->used) return true;
    }
    return false;
}


// ============================================================================
// Hash function for macro names
// ============================================================================

static uint32_t hash_string(const char* str, size_t length) {
    uint32_t hash = 5381;
    for (size_t i = 0; i < length; i++) {
        hash = ((hash << 5) + hash) + (unsigned char)str[i];
    }
    return hash;
}

// ============================================================================
// Macro Environment
// ============================================================================

MacroEnv* macro_env_create(Arena* arena) {
    MacroEnv* env = static_cast<MacroEnv*>(arena_alloc(arena, sizeof(MacroEnv)));
    env->arena = arena;
    env->bucket_count = 16;
    env->count = 0;
    env->buckets =
        static_cast<MacroDef**>(arena_alloc(arena, env->bucket_count * sizeof(MacroDef*)));

    for (size_t i = 0; i < env->bucket_count; i++) {
        env->buckets[i] = nullptr;
    }

    return env;
}

bool macro_env_define(MacroEnv* env, ASTMacroDecl* macro) {
    if (!env || !macro) {
        return false;
    }

    // Check for redefinition
    if (macro_env_lookup(env, macro->name, macro->name_length)) {
        return false;  // Already defined
    }

    // Create macro definition
    MacroDef* def = static_cast<MacroDef*>(arena_alloc(env->arena, sizeof(MacroDef)));
    def->name = macro->name;
    def->name_length = macro->name_length;
    def->params = macro->params;
    def->param_count = macro->param_count;
    def->body = macro->body;

    // Insert into hash table with chaining
    uint32_t const hash = hash_string(def->name, def->name_length);
    size_t const index = hash % env->bucket_count;

    def->next = env->buckets[index];
    env->buckets[index] = def;
    env->count++;

    return true;
}

MacroDef* macro_env_lookup(MacroEnv* env, const char* name, size_t name_len) {
    if (!env || !name) {
        return nullptr;
    }

    uint32_t const hash = hash_string(name, name_len);
    size_t const index = hash % env->bucket_count;

    MacroDef* def = env->buckets[index];
    while (def) {
        if (def->name_length == name_len && memcmp(def->name, name, name_len) == 0) {
            return def;
        }
        def = def->next;
    }

    return nullptr;
}

// ============================================================================
// Macro Expansion Context
// ============================================================================

MacroExpandContext macro_expand_context_init(MacroEnv* env, Arena* arena) {
    return (MacroExpandContext){.env = env,
                                .arena = arena,
                                .had_error = false,
                                .error_msg = nullptr,
                                .error_location = {},
                                .substitution_scope = nullptr,
                                .expansion_names = nullptr,
                                .expansion_name_lengths = nullptr,
                                .expansion_stack_count = 0,
                                .expansion_stack_capacity = 0,
                                .expansion_depth = 0,
                                .max_expansion_depth = 100,
                                .traversal_depth = 0,
                                .max_traversal_depth = 512};
}

// ============================================================================
// Macro Call Expansion
// ============================================================================

static void macro_set_error(MacroExpandContext* ctx, const char* message, Location loc) {
    if (!ctx || ctx->had_error) return;
    ctx->had_error = true;
    ctx->error_msg = message;
    ctx->error_location = loc;
}

static bool macro_push_expansion(MacroExpandContext* ctx, const ASTMacroCallExpr* call) {
    if (!ctx || !call) return false;
    if (ctx->expansion_stack_count == ctx->expansion_stack_capacity) {
        size_t const capacity =
            ctx->expansion_stack_capacity == 0 ? 8 : ctx->expansion_stack_capacity * 2;
        const char** names = static_cast<const char**>(
            arena_alloc(ctx->arena, capacity * sizeof(const char*)));
        size_t* lengths = static_cast<size_t*>(arena_alloc(ctx->arena, capacity * sizeof(size_t)));
        if (!names || !lengths) return false;
        if (ctx->expansion_stack_count > 0) {
            memcpy(reinterpret_cast<void*>(names), reinterpret_cast<const void*>(ctx->expansion_names),
                   ctx->expansion_stack_count * sizeof(const char*));
            memcpy(lengths, ctx->expansion_name_lengths,
                   ctx->expansion_stack_count * sizeof(size_t));
        }
        ctx->expansion_names = names;
        ctx->expansion_name_lengths = lengths;
        ctx->expansion_stack_capacity = capacity;
    }
    ctx->expansion_names[ctx->expansion_stack_count] = call->name;
    ctx->expansion_name_lengths[ctx->expansion_stack_count] = call->name_length;
    ctx->expansion_stack_count++;
    return true;
}

static void macro_pop_expansion(MacroExpandContext* ctx) {
    if (ctx && ctx->expansion_stack_count > 0) ctx->expansion_stack_count--;
}

static void macro_set_recursion_error(MacroExpandContext* ctx, const ASTMacroCallExpr* call,
                                      Location loc) {
    if (!ctx || ctx->had_error) return;
    const char* prefix = "language macro expansion depth exceeded: ";
    size_t message_length = strlen(prefix);
    for (size_t i = 0; i < ctx->expansion_stack_count; i++) {
        message_length += ctx->expansion_name_lengths[i] + (i == 0 ? 0 : 4);
    }
    message_length += call ? call->name_length + (ctx->expansion_stack_count ? 4 : 0) : 0;
    char* message = static_cast<char*>(arena_alloc(ctx->arena, message_length + 1));
    if (!message) {
        macro_set_error(ctx, "language macro expansion depth exceeded", loc);
        return;
    }
    size_t write = 0;
    memcpy(message + write, prefix, strlen(prefix));
    write += strlen(prefix);
    for (size_t i = 0; i < ctx->expansion_stack_count; i++) {
        if (i > 0) {
            memcpy(message + write, " -> ", 4);
            write += 4;
        }
        memcpy(message + write, ctx->expansion_names[i], ctx->expansion_name_lengths[i]);
        write += ctx->expansion_name_lengths[i];
    }
    if (call) {
        if (ctx->expansion_stack_count > 0) {
            memcpy(message + write, " -> ", 4);
            write += 4;
        }
        memcpy(message + write, call->name, call->name_length);
        write += call->name_length;
    }
    message[write] = '\0';
    macro_set_error(ctx, message, loc);
}

static bool macro_name_matches(const char* name, size_t length, const char* candidate,
                               size_t candidate_length) {
    return (name != nullptr) && (candidate != nullptr) && length == candidate_length &&
           memcmp(name, candidate, length) == 0;
}

static bool macro_scope_contains(const MacroBindingScope* scope, const char* name,
                                 size_t name_length) {
    for (const MacroBindingScope* current = scope; current; current = current->parent) {
        for (size_t i = 0; i < current->param_count; i++) {
            if (macro_name_matches(name, name_length, current->params[i].name,
                                   current->params[i].name_length)) {
                return true;
            }
        }
    }
    return false;
}

static bool macro_param_index(const MacroDef* def, const char* name, size_t name_length,
                              size_t* index_out) {
    if (!def) return false;
    for (size_t i = 0; i < def->param_count; i++) {
        if (macro_name_matches(name, name_length, def->params[i].name,
                               def->params[i].name_length)) {
            if (index_out) *index_out = i;
            return true;
        }
    }
    return false;
}

static bool macro_validate_expr(MacroExpandContext* ctx, const ASTExpr* expr,
                                const MacroDef* def, const MacroBindingScope* scope);

static bool macro_validate_pattern(MacroExpandContext* ctx, const ASTPattern* pattern,
                                   const MacroDef* def, const MacroBindingScope* scope) {
    if (!pattern || ctx->had_error) return !ctx->had_error;
    switch (pattern->kind) {
        case PATTERN_LITERAL:
            return macro_validate_expr(ctx, pattern->as.literal.value, def, scope);
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                if (!macro_validate_pattern(ctx, pattern->as.array.elements[i], def, scope)) {
                    return false;
                }
            }
            return macro_validate_pattern(ctx, pattern->as.array.rest, def, scope);
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                if (!macro_validate_pattern(ctx, pattern->as.struct_pattern.fields[i].pattern,
                                            def, scope)) {
                    return false;
                }
            }
            return macro_validate_pattern(ctx, pattern->as.struct_pattern.rest, def, scope);
        case PATTERN_VARIANT:
            return macro_validate_pattern(ctx, pattern->as.variant.inner, def, scope);
        case PATTERN_RANGE:
            return macro_validate_expr(ctx, pattern->as.range.start, def, scope) &&
                   macro_validate_expr(ctx, pattern->as.range.end, def, scope);
        case PATTERN_OR:
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                if (!macro_validate_pattern(ctx, pattern->as.or_pattern.patterns[i], def, scope)) {
                    return false;
                }
            }
            return true;
        case PATTERN_GUARD:
            return macro_validate_pattern(ctx, pattern->as.guard.pattern, def, scope) &&
                   macro_validate_expr(ctx, pattern->as.guard.condition, def, scope);
        default:
            return true;
    }
}

static bool macro_pattern_binding_count(const ASTPattern* pattern, size_t* count) {
    if (!pattern || !count) return true;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER:
            (*count)++;
            return true;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                if (!macro_pattern_binding_count(pattern->as.array.elements[i], count)) return false;
            }
            return macro_pattern_binding_count(pattern->as.array.rest, count);
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                if (field->pattern) {
                    if (!macro_pattern_binding_count(field->pattern, count)) return false;
                } else {
                    (*count)++;
                }
            }
            return macro_pattern_binding_count(pattern->as.struct_pattern.rest, count);
        case PATTERN_VARIANT:
            return macro_pattern_binding_count(pattern->as.variant.inner, count);
        case PATTERN_OR:
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                if (!macro_pattern_binding_count(pattern->as.or_pattern.patterns[i], count)) return false;
            }
            return true;
        case PATTERN_GUARD:
            return macro_pattern_binding_count(pattern->as.guard.pattern, count);
        default:
            return true;
    }
}

static void macro_pattern_bindings(const ASTPattern* pattern, ASTParam* bindings,
                                   size_t* write_index) {
    if (!pattern || !bindings || !write_index) return;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER:
            memset(&bindings[*write_index], 0, sizeof(ASTParam));
            bindings[*write_index].name = pattern->as.identifier.name;
            bindings[*write_index].name_length = pattern->as.identifier.name_length;
            (*write_index)++;
            break;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                macro_pattern_bindings(pattern->as.array.elements[i], bindings, write_index);
            }
            macro_pattern_bindings(pattern->as.array.rest, bindings, write_index);
            break;
        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                if (field->pattern) {
                    macro_pattern_bindings(field->pattern, bindings, write_index);
                } else {
                    memset(&bindings[*write_index], 0, sizeof(ASTParam));
                    bindings[*write_index].name = field->name;
                    bindings[*write_index].name_length = field->name_length;
                    (*write_index)++;
                }
            }
            macro_pattern_bindings(pattern->as.struct_pattern.rest, bindings, write_index);
            break;
        case PATTERN_VARIANT:
            macro_pattern_bindings(pattern->as.variant.inner, bindings, write_index);
            break;
        case PATTERN_OR:
            // Every alternative must bind compatibly; the first defines the scope.
            if (pattern->as.or_pattern.pattern_count > 0) {
                macro_pattern_bindings(pattern->as.or_pattern.patterns[0], bindings, write_index);
            }
            break;
        case PATTERN_GUARD:
            macro_pattern_bindings(pattern->as.guard.pattern, bindings, write_index);
            break;
        default:
            break;
    }
}

static bool macro_validate_expr(MacroExpandContext* ctx, const ASTExpr* expr, // NOLINT(readability-function-size): macro expression validation is one recursive AST-kind pass.
                                const MacroDef* def, const MacroBindingScope* scope) {
    if (!expr || ctx->had_error) return !ctx->had_error;
    if (expr->type == EXPR_IDENTIFIER) {
        size_t parameter_index = 0;
        if (macro_scope_contains(scope, expr->as.identifier.name, expr->as.identifier.length) ||
            macro_param_index(def, expr->as.identifier.name, expr->as.identifier.length,
                              &parameter_index)) {
            return true;
        }
        macro_set_error(ctx,
                        "language macro body contains an unbound identifier; pass external values as parameters",
                        expr->location);
        return false;
    }

    switch (expr->type) {
        case EXPR_INTERPOLATED:
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                if (!expr->as.interpolated.parts[i].is_literal &&
                    !macro_validate_expr(ctx, expr->as.interpolated.parts[i].as.expr, def, scope)) {
                    return false;
                }
            }
            return true;
        case EXPR_BINARY:
            return macro_validate_expr(ctx, expr->as.binary.left, def, scope) &&
                   macro_validate_expr(ctx, expr->as.binary.right, def, scope);
        case EXPR_UNARY:
            return macro_validate_expr(ctx, expr->as.unary.operand, def, scope);
        case EXPR_TERNARY:
            return macro_validate_expr(ctx, expr->as.ternary.condition, def, scope) &&
                   macro_validate_expr(ctx, expr->as.ternary.then_expr, def, scope) &&
                   macro_validate_expr(ctx, expr->as.ternary.else_expr, def, scope);
        case EXPR_GROUPING:
            return macro_validate_expr(ctx, expr->as.grouping.expr, def, scope);
        case EXPR_CALL:
            if (!macro_validate_expr(ctx, expr->as.call.callee, def, scope)) return false;
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                if (!macro_validate_expr(ctx, expr->as.call.arguments[i], def, scope)) return false;
            }
            return true;
        case EXPR_INDEX:
            return macro_validate_expr(ctx, expr->as.index.array, def, scope) &&
                   macro_validate_expr(ctx, expr->as.index.index, def, scope);
        case EXPR_MEMBER:
            return macro_validate_expr(ctx, expr->as.member.object, def, scope);
        case EXPR_SCOPE_ACCESS:
            return macro_validate_expr(ctx, expr->as.scope.object, def, scope);
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t i = 0; i < expr->as.array.count; i++) {
                if (!macro_validate_expr(ctx, expr->as.array.elements[i], def, scope)) return false;
            }
            return true;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
                if (!macro_validate_expr(ctx, expr->as.object_lit.fields[i].value, def, scope)) return false;
            }
            return true;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
                if (!macro_validate_expr(ctx, expr->as.struct_lit.fields[i].value, def, scope)) return false;
            }
            return true;
        case EXPR_ASSIGNMENT:
            return macro_validate_expr(ctx, expr->as.assign.target, def, scope) &&
                   macro_validate_expr(ctx, expr->as.assign.value, def, scope);
        case EXPR_DESTRUCT_ASSIGN:
            return macro_validate_expr(ctx, expr->as.destruct_assign.value, def, scope);
        case EXPR_LAMBDA: {
            if (!expr->as.lambda.is_expression) {
                macro_set_error(ctx, "language macro templates do not support block-bodied lambdas",
                                expr->location);
                return false;
            }
            MacroBindingScope const lambda_scope = {
                .params = expr->as.lambda.params,
                .param_count = expr->as.lambda.param_count,
                .parent = scope,
            };
            return macro_validate_expr(ctx, expr->as.lambda.body_expr, def, &lambda_scope);
        }
        case EXPR_COMPTIME:
            if (expr->as.comptime.is_block) {
                macro_set_error(ctx, "language macro templates do not support comptime blocks",
                                expr->location);
                return false;
            }
            return macro_validate_expr(ctx, expr->as.comptime.expr, def, scope);
        case EXPR_MACRO_CALL:
            for (size_t i = 0; i < expr->as.macro_call.arg_count; i++) {
                if (!macro_validate_expr(ctx, expr->as.macro_call.args[i], def, scope)) return false;
            }
            return true;
        case EXPR_MATCH:
            if (!macro_validate_expr(ctx, expr->as.match.subject, def, scope)) return false;
            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                const ASTMatchArm* arm = &expr->as.match.arms[i];
                if (arm->is_block) {
                    macro_set_error(ctx, "language macro templates do not support block match arms",
                                    expr->location);
                    return false;
                }
                size_t binding_count = 0;
                macro_pattern_binding_count(arm->pattern, &binding_count);
                ASTParam* bindings = nullptr;
                if (binding_count > 0) {
                    bindings = static_cast<ASTParam*>(arena_alloc(
                        ctx->arena, binding_count * sizeof(ASTParam)));
                    if (!bindings) {
                        macro_set_error(ctx, "failed to allocate language macro pattern bindings",
                                        expr->location);
                        return false;
                    }
                    size_t write_index = 0;
                    macro_pattern_bindings(arm->pattern, bindings, &write_index);
                }
                MacroBindingScope const arm_scope = {
                    .params = bindings,
                    .param_count = binding_count,
                    .parent = scope,
                };
                if (!macro_validate_pattern(ctx, arm->pattern, def, &arm_scope) ||
                    !macro_validate_expr(ctx, arm->value, def, &arm_scope)) {
                    return false;
                }
            }
            return true;
        case EXPR_CAST:
            return macro_validate_expr(ctx, expr->as.cast.operand, def, scope);
        default:
            return true;
    }
}

static ASTExpr* macro_substitute_expr(MacroExpandContext* ctx, ASTExpr* expr,
                                      const MacroDef* def, const ASTMacroCallExpr* call);

static ASTStmt* macro_substitute_stmt(MacroExpandContext* ctx, ASTStmt* stmt,
                                      const MacroDef* def, const ASTMacroCallExpr* call) {
    if (!stmt || ctx->had_error) return stmt;
    switch (stmt->type) {
        case STMT_EXPRESSION:
            stmt->as.expression.expr =
                macro_substitute_expr(ctx, stmt->as.expression.expr, def, call);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                stmt->as.block.statements[i] =
                    macro_substitute_stmt(ctx, stmt->as.block.statements[i], def, call);
            }
            break;
        case STMT_IF:
            stmt->as.if_stmt.condition =
                macro_substitute_expr(ctx, stmt->as.if_stmt.condition, def, call);
            stmt->as.if_stmt.then_branch =
                macro_substitute_stmt(ctx, stmt->as.if_stmt.then_branch, def, call);
            stmt->as.if_stmt.else_branch =
                macro_substitute_stmt(ctx, stmt->as.if_stmt.else_branch, def, call);
            break;
        case STMT_WHILE:
            stmt->as.while_stmt.condition =
                macro_substitute_expr(ctx, stmt->as.while_stmt.condition, def, call);
            stmt->as.while_stmt.body =
                macro_substitute_stmt(ctx, stmt->as.while_stmt.body, def, call);
            break;
        case STMT_FOR:
            stmt->as.for_stmt.init =
                macro_substitute_stmt(ctx, stmt->as.for_stmt.init, def, call);
            stmt->as.for_stmt.condition =
                macro_substitute_expr(ctx, stmt->as.for_stmt.condition, def, call);
            stmt->as.for_stmt.increment =
                macro_substitute_expr(ctx, stmt->as.for_stmt.increment, def, call);
            stmt->as.for_stmt.body =
                macro_substitute_stmt(ctx, stmt->as.for_stmt.body, def, call);
            break;
        case STMT_FOR_IN:
            stmt->as.for_in.iterable =
                macro_substitute_expr(ctx, stmt->as.for_in.iterable, def, call);
            stmt->as.for_in.range_end =
                macro_substitute_expr(ctx, stmt->as.for_in.range_end, def, call);
            stmt->as.for_in.body =
                macro_substitute_stmt(ctx, stmt->as.for_in.body, def, call);
            break;
        case STMT_RETURN:
            stmt->as.return_stmt.value =
                macro_substitute_expr(ctx, stmt->as.return_stmt.value, def, call);
            break;
        case STMT_THROW:
            stmt->as.throw_stmt.value =
                macro_substitute_expr(ctx, stmt->as.throw_stmt.value, def, call);
            break;
        case STMT_DEFER:
            stmt->as.defer_stmt.stmt =
                macro_substitute_stmt(ctx, stmt->as.defer_stmt.stmt, def, call);
            break;
        case STMT_COMPTIME:
            stmt->as.comptime.body =
                macro_substitute_stmt(ctx, stmt->as.comptime.body, def, call);
            break;
        case STMT_TRY:
            stmt->as.try_catch.try_body =
                macro_substitute_stmt(ctx, stmt->as.try_catch.try_body, def, call);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                stmt->as.try_catch.catch_clauses[i].body = macro_substitute_stmt(
                    ctx, stmt->as.try_catch.catch_clauses[i].body, def, call);
            }
            stmt->as.try_catch.finally_body =
                macro_substitute_stmt(ctx, stmt->as.try_catch.finally_body, def, call);
            break;
        default:
            break;
    }
    return stmt;
}

static ASTExpr* macro_substitute_expr(MacroExpandContext* ctx, ASTExpr* expr, // NOLINT(readability-function-size): macro substitution preserves one recursive expression transformation.
                                      const MacroDef* def, const ASTMacroCallExpr* call) {
    if (!expr || ctx->had_error) return expr;
    if (expr->type == EXPR_IDENTIFIER) {
        const MacroBindingScope* scope = ctx->substitution_scope;
        if (macro_scope_contains(scope, expr->as.identifier.name, expr->as.identifier.length)) {
            return expr;
        }
        for (size_t i = 0; i < def->param_count; i++) {
            if (expr->as.identifier.length == def->params[i].name_length &&
                memcmp(expr->as.identifier.name, def->params[i].name,
                       def->params[i].name_length) == 0) {
                ASTExpr* replacement = ast_clone_expr(ctx->arena, call->args[i], AST_CLONE_DEFAULT);
                if (!replacement) macro_set_error(ctx, "failed to clone macro argument", expr->location);
                return replacement;
            }
        }
        return expr;
    }

    switch (expr->type) {
        case EXPR_INTERPOLATED:
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                if (!expr->as.interpolated.parts[i].is_literal) {
                    expr->as.interpolated.parts[i].as.expr = macro_substitute_expr(
                        ctx, expr->as.interpolated.parts[i].as.expr, def, call);
                }
            }
            break;
        case EXPR_BINARY:
            expr->as.binary.left = macro_substitute_expr(ctx, expr->as.binary.left, def, call);
            expr->as.binary.right = macro_substitute_expr(ctx, expr->as.binary.right, def, call);
            break;
        case EXPR_UNARY:
            expr->as.unary.operand = macro_substitute_expr(ctx, expr->as.unary.operand, def, call);
            break;
        case EXPR_TERNARY:
            expr->as.ternary.condition = macro_substitute_expr(ctx, expr->as.ternary.condition, def, call);
            expr->as.ternary.then_expr = macro_substitute_expr(ctx, expr->as.ternary.then_expr, def, call);
            expr->as.ternary.else_expr = macro_substitute_expr(ctx, expr->as.ternary.else_expr, def, call);
            break;
        case EXPR_GROUPING:
            expr->as.grouping.expr = macro_substitute_expr(ctx, expr->as.grouping.expr, def, call);
            break;
        case EXPR_CALL:
            expr->as.call.callee = macro_substitute_expr(ctx, expr->as.call.callee, def, call);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                expr->as.call.arguments[i] =
                    macro_substitute_expr(ctx, expr->as.call.arguments[i], def, call);
            }
            break;
        case EXPR_INDEX:
            expr->as.index.array = macro_substitute_expr(ctx, expr->as.index.array, def, call);
            expr->as.index.index = macro_substitute_expr(ctx, expr->as.index.index, def, call);
            break;
        case EXPR_MEMBER:
            expr->as.member.object = macro_substitute_expr(ctx, expr->as.member.object, def, call);
            break;
        case EXPR_SCOPE_ACCESS:
            expr->as.scope.object = macro_substitute_expr(ctx, expr->as.scope.object, def, call);
            break;
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t i = 0; i < expr->as.array.count; i++) {
                expr->as.array.elements[i] =
                    macro_substitute_expr(ctx, expr->as.array.elements[i], def, call);
            }
            break;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
                expr->as.object_lit.fields[i].value =
                    macro_substitute_expr(ctx, expr->as.object_lit.fields[i].value, def, call);
            }
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
                expr->as.struct_lit.fields[i].value =
                    macro_substitute_expr(ctx, expr->as.struct_lit.fields[i].value, def, call);
            }
            break;
        case EXPR_ASSIGNMENT:
            expr->as.assign.target = macro_substitute_expr(ctx, expr->as.assign.target, def, call);
            expr->as.assign.value = macro_substitute_expr(ctx, expr->as.assign.value, def, call);
            break;
        case EXPR_DESTRUCT_ASSIGN:
            expr->as.destruct_assign.value = macro_substitute_expr(ctx, expr->as.destruct_assign.value, def, call);
            break;
        case EXPR_LAMBDA:
            if (expr->as.lambda.is_expression) {
                MacroBindingScope lambda_scope = {
                    .params = expr->as.lambda.params,
                    .param_count = expr->as.lambda.param_count,
                    .parent = ctx->substitution_scope,
                };
                const MacroBindingScope* previous_scope = ctx->substitution_scope;
                ctx->substitution_scope = &lambda_scope;
                expr->as.lambda.body_expr =
                    macro_substitute_expr(ctx, expr->as.lambda.body_expr, def, call);
                ctx->substitution_scope = previous_scope;
            } else {
                expr->as.lambda.body_block =
                    macro_substitute_stmt(ctx, expr->as.lambda.body_block, def, call);
            }
            break;
        case EXPR_COMPTIME:
            expr->as.comptime.expr = macro_substitute_expr(ctx, expr->as.comptime.expr, def, call);
            expr->as.comptime.block = macro_substitute_stmt(ctx, expr->as.comptime.block, def, call);
            break;
        case EXPR_MACRO_CALL:
            for (size_t i = 0; i < expr->as.macro_call.arg_count; i++) {
                expr->as.macro_call.args[i] =
                    macro_substitute_expr(ctx, expr->as.macro_call.args[i], def, call);
            }
            break;
        case EXPR_MATCH:
            expr->as.match.subject = macro_substitute_expr(ctx, expr->as.match.subject, def, call);
            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                size_t binding_count = 0;
                macro_pattern_binding_count(expr->as.match.arms[i].pattern, &binding_count);
                ASTParam* bindings = nullptr;
                if (binding_count > 0) {
                    bindings = static_cast<ASTParam*>(arena_alloc(
                        ctx->arena, binding_count * sizeof(ASTParam)));
                    if (!bindings) {
                        macro_set_error(ctx, "failed to allocate language macro pattern bindings",
                                        expr->location);
                        break;
                    }
                    size_t write_index = 0;
                    macro_pattern_bindings(expr->as.match.arms[i].pattern, bindings,
                                           &write_index);
                }
                MacroBindingScope arm_scope = {
                    .params = bindings,
                    .param_count = binding_count,
                    .parent = ctx->substitution_scope,
                };
                const MacroBindingScope* previous_scope = ctx->substitution_scope;
                ctx->substitution_scope = &arm_scope;
                expr->as.match.arms[i].value =
                    macro_substitute_expr(ctx, expr->as.match.arms[i].value, def, call);
                expr->as.match.arms[i].body =
                    macro_substitute_stmt(ctx, expr->as.match.arms[i].body, def, call);
                ctx->substitution_scope = previous_scope;
            }
            break;
        case EXPR_CAST:
            expr->as.cast.operand =
                macro_substitute_expr(ctx, expr->as.cast.operand, def, call);
            break;
        default:
            break;
    }
    return expr;
}

ASTExpr* macro_expand_call(MacroExpandContext* ctx, ASTMacroCallExpr* call, Location loc) {
    if (!ctx || !call) {
        return nullptr;
    }
    (void)loc;

    // Look up the macro
    MacroDef const* def = macro_env_lookup(ctx->env, call->name, call->name_length);

    if (!def) {
        macro_set_error(ctx, "undefined language macro", loc);
        return nullptr;
    }

    if (call->arg_count != def->param_count) {
        macro_set_error(ctx, "language macro argument count mismatch", loc);
        return nullptr;
    }

    if (!def->body || def->body->type != STMT_BLOCK || def->body->as.block.count != 1 ||
        !def->body->as.block.statements[0] ||
        def->body->as.block.statements[0]->type != STMT_EXPRESSION) {
        macro_set_error(ctx, "language macro body must contain exactly one expression", loc);
        return nullptr;
    }

    // Check recursion depth
    if (ctx->expansion_depth >= ctx->max_expansion_depth) {
        macro_set_recursion_error(ctx, call, loc);
        return nullptr;
    }

    if (!macro_push_expansion(ctx, call)) {
        macro_set_error(ctx, "failed to record language macro expansion", loc);
        return nullptr;
    }
    ctx->expansion_depth++;

    ASTExpr* body = ast_clone_expr(ctx->arena,
                                  def->body->as.block.statements[0]->as.expression.expr,
                                  AST_CLONE_DEFAULT);
    if (!body) {
        macro_set_error(ctx, "failed to clone language macro body", loc);
        ctx->expansion_depth--;
        macro_pop_expansion(ctx);
        return nullptr;
    }
    const MacroBindingScope* previous_scope = ctx->substitution_scope;
    ctx->substitution_scope = nullptr;
    body = macro_substitute_expr(ctx, body, def, call);
    ctx->substitution_scope = previous_scope;
    if (body && !ctx->had_error) {
        body->location = loc;
        body = macro_expand_expr(ctx, body);
    }
    ctx->expansion_depth--;
    macro_pop_expansion(ctx);
    return ctx->had_error ? nullptr : body;
}

// ============================================================================
// Expression Expansion
// ============================================================================

ASTExpr* macro_expand_expr(MacroExpandContext* ctx, ASTExpr* expr) {
    if (!expr) {
        return nullptr;
    }
    if (!ctx || ctx->traversal_depth >= ctx->max_traversal_depth) {
        macro_set_error(ctx, "language expression traversal depth exceeded", expr->location);
        return expr;
    }
    struct TraversalGuard {
        MacroExpandContext* context;
        explicit TraversalGuard(MacroExpandContext* value) : context(value) {
            ++context->traversal_depth;
        }
        ~TraversalGuard() { --context->traversal_depth; }
    } traversal_guard(ctx);
    if (!macro_arena_contains(ctx, expr)) {
        macro_set_error(ctx, "parser produced an AST expression outside its arena", Location{});
        return nullptr;
    }
    if (ctx->had_error) {
        return expr;
    }

    switch (expr->type) {
        case EXPR_MACRO_CALL: {
            ASTExpr* expanded = macro_expand_call(ctx, &expr->as.macro_call, expr->location);
            return expanded ? expanded : expr;
        }

        case EXPR_BINARY:
            expr->as.binary.left = macro_expand_expr(ctx, expr->as.binary.left);
            expr->as.binary.right = macro_expand_expr(ctx, expr->as.binary.right);
            return expr;

        case EXPR_UNARY:
            expr->as.unary.operand = macro_expand_expr(ctx, expr->as.unary.operand);
            return expr;

        case EXPR_CALL:
            expr->as.call.callee = macro_expand_expr(ctx, expr->as.call.callee);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                expr->as.call.arguments[i] = macro_expand_expr(ctx, expr->as.call.arguments[i]);
            }
            return expr;

        case EXPR_INDEX:
            expr->as.index.array = macro_expand_expr(ctx, expr->as.index.array);
            expr->as.index.index = macro_expand_expr(ctx, expr->as.index.index);
            return expr;

        case EXPR_MEMBER:
            expr->as.member.object = macro_expand_expr(ctx, expr->as.member.object);
            return expr;

        case EXPR_SCOPE_ACCESS:
            expr->as.scope.object = macro_expand_expr(ctx, expr->as.scope.object);
            return expr;

        case EXPR_TERNARY:
            expr->as.ternary.condition = macro_expand_expr(ctx, expr->as.ternary.condition);
            expr->as.ternary.then_expr = macro_expand_expr(ctx, expr->as.ternary.then_expr);
            expr->as.ternary.else_expr = macro_expand_expr(ctx, expr->as.ternary.else_expr);
            return expr;

        case EXPR_GROUPING:
            expr->as.grouping.expr = macro_expand_expr(ctx, expr->as.grouping.expr);
            return expr;

        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t i = 0; i < expr->as.array.count; i++) {
                expr->as.array.elements[i] = macro_expand_expr(ctx, expr->as.array.elements[i]);
            }
            return expr;

        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
                expr->as.object_lit.fields[i].value =
                    macro_expand_expr(ctx, expr->as.object_lit.fields[i].value);
            }
            return expr;

        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
                expr->as.struct_lit.fields[i].value =
                    macro_expand_expr(ctx, expr->as.struct_lit.fields[i].value);
            }
            return expr;

        case EXPR_ASSIGNMENT:
            expr->as.assign.target = macro_expand_expr(ctx, expr->as.assign.target);
            expr->as.assign.value = macro_expand_expr(ctx, expr->as.assign.value);
            return expr;

        case EXPR_DESTRUCT_ASSIGN:
            expr->as.destruct_assign.value =
                macro_expand_expr(ctx, expr->as.destruct_assign.value);
            return expr;

        case EXPR_LAMBDA:
            if (expr->as.lambda.is_expression) {
                expr->as.lambda.body_expr = macro_expand_expr(ctx, expr->as.lambda.body_expr);
            } else {
                expr->as.lambda.body_block = macro_expand_stmt(ctx, expr->as.lambda.body_block);
            }
            return expr;

        case EXPR_COMPTIME:
            if (expr->as.comptime.is_block) {
                expr->as.comptime.block = macro_expand_stmt(ctx, expr->as.comptime.block);
            } else {
                expr->as.comptime.expr = macro_expand_expr(ctx, expr->as.comptime.expr);
            }
            return expr;

        case EXPR_MATCH:
            expr->as.match.subject = macro_expand_expr(ctx, expr->as.match.subject);
            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                if (expr->as.match.arms[i].is_block) {
                    expr->as.match.arms[i].body =
                        macro_expand_stmt(ctx, expr->as.match.arms[i].body);
                } else {
                    expr->as.match.arms[i].value =
                        macro_expand_expr(ctx, expr->as.match.arms[i].value);
                }
            }
            return expr;

        case EXPR_CAST:
            expr->as.cast.operand = macro_expand_expr(ctx, expr->as.cast.operand);
            return expr;

        case EXPR_INTERPOLATED:
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                if (!expr->as.interpolated.parts[i].is_literal) {
                    expr->as.interpolated.parts[i].as.expr =
                        macro_expand_expr(ctx, expr->as.interpolated.parts[i].as.expr);
                }
            }
            return expr;

        // Literals and identifiers don't need expansion
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
        case EXPR_IDENTIFIER:
        default:
            return expr;
    }
}

// ============================================================================
// Statement Expansion
// ============================================================================

static void macro_expand_decl(MacroExpandContext* ctx, ASTDecl* decl) {
    if (!ctx || !decl || ctx->had_error) return;
    switch (decl->type) {
        case DECL_VARIABLE:
            decl->as.var.initializer = macro_expand_expr(ctx, decl->as.var.initializer);
            break;
        case DECL_FUNCTION:
            decl->as.func.body = macro_expand_stmt(ctx, decl->as.func.body);
            break;
        case DECL_DESTRUCTURE:
            decl->as.destruct.initializer =
                macro_expand_expr(ctx, decl->as.destruct.initializer);
            break;
        case DECL_STRUCT:
            for (size_t i = 0; i < decl->as.struct_decl.field_count; i++) {
                decl->as.struct_decl.fields[i].default_value = macro_expand_expr(
                    ctx, decl->as.struct_decl.fields[i].default_value);
            }
            for (size_t i = 0; i < decl->as.struct_decl.method_count; i++) {
                macro_expand_decl(ctx, decl->as.struct_decl.methods[i]);
            }
            for (size_t i = 0; i < decl->as.struct_decl.accessor_count; i++) {
                decl->as.struct_decl.accessors[i].body = macro_expand_stmt(
                    ctx, decl->as.struct_decl.accessors[i].body);
            }
            break;
        case DECL_IMPL:
            for (size_t i = 0; i < decl->as.impl.method_count; i++) {
                macro_expand_decl(ctx, decl->as.impl.methods[i]);
            }
            break;
        default:
            break;
    }
}

ASTStmt* macro_expand_stmt(MacroExpandContext* ctx, ASTStmt* stmt) {
    if (!stmt) {
        return nullptr;
    }
    if (ctx->had_error) {
        return stmt;
    }

    switch (stmt->type) {
        case STMT_EXPRESSION:
            stmt->as.expression.expr = macro_expand_expr(ctx, stmt->as.expression.expr);
            return stmt;

        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                stmt->as.block.statements[i] = macro_expand_stmt(ctx, stmt->as.block.statements[i]);
            }
            return stmt;

        case STMT_IF:
            stmt->as.if_stmt.condition = macro_expand_expr(ctx, stmt->as.if_stmt.condition);
            stmt->as.if_stmt.then_branch = macro_expand_stmt(ctx, stmt->as.if_stmt.then_branch);
            if (stmt->as.if_stmt.else_branch) {
                stmt->as.if_stmt.else_branch = macro_expand_stmt(ctx, stmt->as.if_stmt.else_branch);
            }
            return stmt;

        case STMT_WHILE:
            stmt->as.while_stmt.condition = macro_expand_expr(ctx, stmt->as.while_stmt.condition);
            stmt->as.while_stmt.body = macro_expand_stmt(ctx, stmt->as.while_stmt.body);
            return stmt;

        case STMT_FOR:
            if (stmt->as.for_stmt.init) {
                stmt->as.for_stmt.init = macro_expand_stmt(ctx, stmt->as.for_stmt.init);
            }
            if (stmt->as.for_stmt.condition) {
                stmt->as.for_stmt.condition = macro_expand_expr(ctx, stmt->as.for_stmt.condition);
            }
            if (stmt->as.for_stmt.increment) {
                stmt->as.for_stmt.increment = macro_expand_expr(ctx, stmt->as.for_stmt.increment);
            }
            stmt->as.for_stmt.body = macro_expand_stmt(ctx, stmt->as.for_stmt.body);
            return stmt;

        case STMT_RETURN:
            if (stmt->as.return_stmt.value) {
                stmt->as.return_stmt.value = macro_expand_expr(ctx, stmt->as.return_stmt.value);
            }
            return stmt;

        case STMT_THROW:
            if (stmt->as.throw_stmt.value) {
                stmt->as.throw_stmt.value = macro_expand_expr(ctx, stmt->as.throw_stmt.value);
            }
            return stmt;

        case STMT_TRY:
            // Expand try body
            if (stmt->as.try_catch.try_body) {
                stmt->as.try_catch.try_body = macro_expand_stmt(ctx, stmt->as.try_catch.try_body);
            }

            // Expand catch clauses
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                if (stmt->as.try_catch.catch_clauses[i].body) {
                    stmt->as.try_catch.catch_clauses[i].body =
                        macro_expand_stmt(ctx, stmt->as.try_catch.catch_clauses[i].body);
                }
            }

            // Expand finally body
            if (stmt->as.try_catch.finally_body) {
                stmt->as.try_catch.finally_body =
                    macro_expand_stmt(ctx, stmt->as.try_catch.finally_body);
            }

            return stmt;

        case STMT_DECL:
            macro_expand_decl(ctx, stmt->as.decl_stmt.decl);
            return stmt;

        default:
            return stmt;
    }
}

// ============================================================================
// Collect Macro Definitions
// ============================================================================

void macro_collect_definitions(MacroEnv* env, ASTProgram* program) {
    if (!env || !program) {
        return;
    }

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (decl && decl->type == DECL_MACRO) {
            macro_env_define(env, &decl->as.macro);
        }
    }
}

// ============================================================================
// Program Expansion
// ============================================================================

bool macro_expand_program_with_context(MacroExpandContext* ctx, ASTProgram* program) {
    if (!program || !ctx || !ctx->env || !ctx->arena) {
        return false;
    }

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* decl = program->declarations[i];
        if (!decl || decl->type != DECL_MACRO) continue;
        ASTMacroDecl const* macro = &decl->as.macro;
        if (!macro->body || macro->body->type != STMT_BLOCK ||
            macro->body->as.block.count != 1 ||
            !macro->body->as.block.statements[0] ||
            macro->body->as.block.statements[0]->type != STMT_EXPRESSION) {
            macro_set_error(ctx, "language macro body must contain exactly one expression",
                            decl->location);
            return false;
        }
        for (size_t p = 0; p < macro->param_count; p++) {
            for (size_t q = p + 1; q < macro->param_count; q++) {
                if (macro->params[p].name_length == macro->params[q].name_length &&
                    memcmp(macro->params[p].name, macro->params[q].name,
                           macro->params[p].name_length) == 0) {
                    macro_set_error(ctx, "duplicate language macro parameter", decl->location);
                    return false;
                }
            }
        }
        MacroDef const* definition = macro_env_lookup(ctx->env, macro->name, macro->name_length);
        if (!definition || !macro_validate_expr(
                               ctx, macro->body->as.block.statements[0]->as.expression.expr,
                               definition, nullptr)) {
            return false;
        }
        for (size_t j = i + 1; j < program->decl_count; j++) {
            ASTDecl const* other = program->declarations[j];
            if (other && other->type == DECL_MACRO &&
                macro->name_length == other->as.macro.name_length &&
                memcmp(macro->name, other->as.macro.name, macro->name_length) == 0) {
                macro_set_error(ctx, "duplicate language macro declaration", other->location);
                return false;
            }
        }
    }

    // Expand macros in all declarations
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (!decl) {
            continue;
        }

        macro_expand_decl(ctx, decl);

        if (ctx->had_error) {
            return false;
        }
    }

    // Expand macros in all statements
    for (size_t i = 0; i < program->stmt_count; i++) {
        program->statements[i] = macro_expand_stmt(ctx, program->statements[i]);
        if (ctx->had_error) {
            return false;
        }
    }

    size_t write = 0;
    for (size_t read = 0; read < program->decl_count; read++) {
        ASTDecl* decl = program->declarations[read];
        if (decl && decl->type == DECL_MACRO) continue;
        program->declarations[write++] = decl;
    }
    program->decl_count = write;

    return true;
}

bool macro_expand_program(MacroEnv* env, ASTProgram* program, Arena* arena) {
    if (!program || !env || !arena) return false;
    MacroExpandContext ctx = macro_expand_context_init(env, arena);
    return macro_expand_program_with_context(&ctx, program);
}

}  // namespace vj::semantic
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#include "vj/ast.hpp"
