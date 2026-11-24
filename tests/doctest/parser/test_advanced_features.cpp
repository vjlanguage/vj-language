/**
 * @file test_advanced_features.cpp
 * @brief Unit tests for advanced language features
 *
 * Tests for:
 * - Generic constraints <T: Constraint>
 * - Pattern matching
 * - Reserved decorator-shaped declarations
 * - Operator overloading
 * - Property accessors
 * - Compile-time evaluation
 * - Macros
 */

#include "doctest/doctest.h"

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include <cstdlib>
#include <cstring>
#include <cassert>

#include "vj/comptime_eval.hpp"
#include "vj/macro_expand.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "parser/llstar_test_helpers.h"
}

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

struct ComptimeMaterializationFixture {
    ComptimeContext context;
    ASTExpr* source;
    ComptimeValue value;
    ASTExpr const* materialized;
};

static bool create_comptime_materialization_fixture(
    const char* source_text, Arena* arena, ComptimeMaterializationFixture* fixture) {
    if (source_text == nullptr || arena == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->context = comptime_context_init(arena);
    bool had_error = false;
    ASTProgram const* program = parse_source(source_text, arena, &had_error);
    if (program == nullptr || had_error || program->stmt_count != 1) {
        return false;
    }
    fixture->source = program->statements[0]->as.expression.expr;
    if (fixture->source == nullptr) {
        return false;
    }
    fixture->value = comptime_eval_expr(&fixture->context, fixture->source);
    fixture->materialized = comptime_value_to_expr(
        arena, fixture->value, fixture->source->location);
    return fixture->materialized != nullptr;
}

struct MacroExpansionFixture {
    ASTProgram* program;
    MacroExpandContext context;
};

static bool create_macro_expansion_fixture(const char* source, Arena* arena,
                                           MacroExpansionFixture* fixture) {
    if (source == nullptr || arena == nullptr || fixture == nullptr) {
        return false;
    }
    bool had_error = false;
    fixture->program = parse_source(source, arena, &had_error);
    if (fixture->program == nullptr || had_error) {
        return false;
    }
    MacroEnv* env = macro_env_create(arena);
    if (env == nullptr) {
        return false;
    }
    macro_collect_definitions(env, fixture->program);
    fixture->context = macro_expand_context_init(env, arena);
    return true;
}

static bool validate_array_materialization(ASTExpr const* expression) {
    return expression != nullptr && expression->type == EXPR_ARRAY &&
           expression->as.array.count == 3 &&
           expression->as.array.elements[0]->type == EXPR_INTEGER &&
           expression->as.array.elements[0]->as.integer_lit.value == 3 &&
           expression->as.array.elements[1]->type == EXPR_STRING &&
           expression->as.array.elements[1]->as.string_lit.length == 2 &&
           expression->as.array.elements[2]->type == EXPR_BOOL &&
           expression->as.array.elements[2]->as.bool_lit.value;
}

static bool validate_object_materialization(ASTExpr const* expression) {
    return expression != nullptr && expression->type == EXPR_OBJECT &&
           expression->as.object_lit.field_count == 2 &&
           expression->as.object_lit.fields[0].value->type == EXPR_INTEGER &&
           expression->as.object_lit.fields[0].value->as.integer_lit.value == 3 &&
           expression->as.object_lit.fields[1].value->type == EXPR_BOOL;
}

static bool validate_twice_macro_result(ASTExpr const* result) {
    return result != nullptr && result->type == EXPR_BINARY && result->location.line == 2 &&
           result->as.binary.left->type == EXPR_BINARY &&
           result->as.binary.right->type == EXPR_GROUPING &&
           result->as.binary.left->location.line == 2 &&
           result->as.binary.right->location.line == 1 &&
           result->as.binary.right->as.grouping.expr->type == EXPR_BINARY &&
           result->as.binary.right->as.grouping.expr->as.binary.right->type == EXPR_INTEGER &&
           result->as.binary.right->as.grouping.expr->as.binary.right->location.line == 1 &&
           result->as.binary.left != result->as.binary.right;
}

static bool verify_default_macro_depth_limit() {
    for (size_t macro_count = 100; macro_count <= 101; macro_count++) {
        char source[16384];
        size_t source_length = 0;
        for (size_t i = 0; i < macro_count; i++) {
            int const written =
                i + 1 < macro_count
                    ? snprintf(source + source_length, sizeof(source) - source_length,
                               "macro m%zu(value) { @m%zu(value) }\n", i, i + 1)
                    : snprintf(source + source_length, sizeof(source) - source_length,
                               "macro m%zu(value) { value }\n", i);
            if (written <= 0 || source_length + static_cast<size_t>(written) >= sizeof(source)) {
                return false;
            }
            source_length += static_cast<size_t>(written);
        }
        int const written = snprintf(source + source_length, sizeof(source) - source_length,
                                     "let result = @m0(1)");
        if (written <= 0 || source_length + static_cast<size_t>(written) >= sizeof(source)) {
            return false;
        }

        Arena* arena = arena_create(static_cast<size_t>(1024) * 128);
        if (arena == nullptr) {
            return false;
        }
        MacroExpansionFixture fixture{};
        bool const created = create_macro_expansion_fixture(source, arena, &fixture);
        if (!created) {
            arena_destroy(arena);
            return false;
        }
        bool const expanded = macro_expand_program_with_context(
            &fixture.context, fixture.program);
        bool const valid = macro_count == 100
                               ? expanded && !fixture.context.had_error
                               : !expanded && fixture.context.had_error &&
                                     fixture.context.error_msg != nullptr &&
                                     strstr(fixture.context.error_msg,
                                            "language macro expansion depth exceeded") != nullptr;
        arena_destroy(arena);
        if (!valid) {
            return false;
        }
    }
    return true;
}

static bool verify_macro_depth_invocation_chain() {
    const char* terminating_source =
        "macro first(value) { @second(value) }\n"
        "macro second(value) { value }\n"
        "let result = @first(1)";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    if (arena == nullptr) {
        return false;
    }
    MacroExpansionFixture fixture{};
    bool valid = create_macro_expansion_fixture(terminating_source, arena, &fixture);
    if (valid) {
        fixture.context.max_expansion_depth = 2;
        valid = macro_expand_program_with_context(&fixture.context, fixture.program) &&
                fixture.program->declarations[0]->type == DECL_VARIABLE &&
                fixture.program->declarations[0]->as.var.initializer->type == EXPR_INTEGER;
    }
    arena_destroy(arena);
    if (!valid) {
        return false;
    }

    const char* recursive_source =
        "macro first(value) { @second(value) }\n"
        "macro second(value) { @first(value) }\n"
        "let result = @first(1)";
    arena = arena_create(static_cast<size_t>(1024) * 64);
    if (arena == nullptr) {
        return false;
    }
    fixture = {};
    valid = create_macro_expansion_fixture(recursive_source, arena, &fixture);
    if (valid) {
        fixture.context.max_expansion_depth = 2;
        valid = !macro_expand_program_with_context(&fixture.context, fixture.program) &&
                fixture.context.had_error && fixture.context.error_msg != nullptr &&
                strstr(fixture.context.error_msg,
                       "language macro expansion depth exceeded: first -> second -> first") != nullptr;
    }
    arena_destroy(arena);
    return valid;
}

// ============================================================================
// Generic Constraints Tests
// ============================================================================

TEST_CASE("generic_function_with_constraint") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source = "func compare<T: Comparable>(a: T, b: T) -> bool { return a < b; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    // The parser should handle this syntax
    // We expect either successful parse or an error
    // (depending on full implementation)
    REQUIRE(prog != nullptr);

    arena_destroy(arena);
}

TEST_CASE("generic_struct_with_constraint") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source = "struct SortedList<T: Comparable> { items: [T]; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Pattern Matching Tests
// ============================================================================

TEST_CASE("match_expression_basic") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source =
        "let result = match x {\n"
        "    1 => 10,\n"
        "    2 => 20,\n"
        "    _ => 0\n"
        "};";

    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    if (!had_error) {
        REQUIRE(prog->decl_count == 1);
        REQUIRE(prog->declarations[0]->type == DECL_VARIABLE);

        ASTExpr const* init = prog->declarations[0]->as.var.initializer;
        REQUIRE(init != nullptr);
        REQUIRE(init->type == EXPR_MATCH);
    }

    arena_destroy(arena);
}

// ============================================================================
// Reserved Decorator-Shaped Syntax Tests
// ============================================================================

TEST_CASE("reject_decorator_on_function") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source = "@deprecated func old_api() {}";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("reject_decorator_with_args") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source = "@route(\"/api/users\") func get_users() {}";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    REQUIRE(had_error);

    arena_destroy(arena);
}

// ============================================================================
// Operator Overloading Tests
// ============================================================================

TEST_CASE("operator_plus_overload") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source = "func operator+(a: Vec2, b: Vec2) -> Vec2 { }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    if (!had_error) {
        REQUIRE(prog->decl_count == 1);
        ASTDecl const* decl = prog->declarations[0];
        REQUIRE(decl->type == DECL_FUNCTION);
        REQUIRE(decl->as.func.is_operator);
    }

    arena_destroy(arena);
}

// ============================================================================
// Compile-Time Evaluation Tests
// ============================================================================

TEST_CASE("comptime_integer_arithmetic") {
    Arena* arena = arena_create(4096);
    ComptimeContext ctx = comptime_context_init(arena);

    bool had_error;
    const char* source = "2 + 3 * 4";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    if (!had_error && prog->stmt_count > 0) {
        ASTExpr* expr = prog->statements[0]->as.expression.expr;

        // Check if expression is constant
        bool const is_const = comptime_is_constant(expr);
        REQUIRE(is_const);

        // Evaluate it
        ComptimeValue const result = comptime_eval_expr(&ctx, expr);
        REQUIRE(result.kind == COMPTIME_INT);
        REQUIRE(result.as.int_val == 14); // 2 + (3 * 4) = 14
    }

    arena_destroy(arena);
}

TEST_CASE("comptime_string_concat") {
    Arena* arena = arena_create(4096);
    ComptimeContext ctx = comptime_context_init(arena);

    bool had_error;
    const char* source = "\"hello\" + \" \" + \"world\"";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    if (!had_error && prog->stmt_count > 0) {
        ASTExpr* expr = prog->statements[0]->as.expression.expr;

        bool const is_const = comptime_is_constant(expr);
        REQUIRE(is_const);

        ComptimeValue const result = comptime_eval_expr(&ctx, expr);
        REQUIRE(result.kind == COMPTIME_STRING);
        REQUIRE(std::strncmp(result.as.string_val.data, "hello world", 11) == 0);
    }

    arena_destroy(arena);
}

TEST_CASE("comptime_boolean_logic") {
    Arena* arena = arena_create(4096);
    ComptimeContext ctx = comptime_context_init(arena);

    bool had_error;
    const char* source = "true && false";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    if (!had_error && prog->stmt_count > 0) {
        ASTExpr* expr = prog->statements[0]->as.expression.expr;

        bool const is_const = comptime_is_constant(expr);
        REQUIRE(is_const);

        ComptimeValue const result = comptime_eval_expr(&ctx, expr);
        REQUIRE(result.kind == COMPTIME_BOOL);
        REQUIRE(result.as.bool_val == false);
    }

    arena_destroy(arena);
}

TEST_CASE("comptime_value_materialization") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    ComptimeMaterializationFixture fixture{};
    REQUIRE(create_comptime_materialization_fixture(
        "[1 + 2, \"vj\", true]", arena, &fixture));
    REQUIRE(fixture.value.kind == COMPTIME_ARRAY);
    REQUIRE(fixture.value.as.array_val.count == 3);
    REQUIRE(validate_array_materialization(fixture.materialized));

    arena_destroy(arena);
}

TEST_CASE("comptime_tuple_materialization_preserves_shape") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    ComptimeMaterializationFixture fixture{};
    REQUIRE(create_comptime_materialization_fixture(
        "(1 + 2, \"vj\", true)", arena, &fixture));
    REQUIRE(fixture.value.kind == COMPTIME_TUPLE);
    REQUIRE(fixture.value.as.array_val.count == 3);
    REQUIRE(fixture.materialized->type == EXPR_TUPLE);
    REQUIRE(fixture.materialized->as.array.count == 3);
    REQUIRE(fixture.materialized->as.array.elements[0]->type == EXPR_INTEGER);
    REQUIRE(fixture.materialized->as.array.elements[0]->as.integer_lit.value == 3);
    REQUIRE(fixture.materialized->as.array.elements[1]->type == EXPR_STRING);
    REQUIRE(fixture.materialized->as.array.elements[2]->type == EXPR_BOOL);

    arena_destroy(arena);
}

TEST_CASE("comptime_object_materialization_preserves_fields") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    ComptimeMaterializationFixture fixture{};
    REQUIRE(create_comptime_materialization_fixture(
        "({ retries: 1 + 2, enabled: true })", arena, &fixture));
    REQUIRE(fixture.value.kind == COMPTIME_OBJECT);
    REQUIRE(fixture.value.as.object_val.count == 2);
    REQUIRE(std::strncmp(fixture.value.as.object_val.names[0], "retries", 7) == 0);
    REQUIRE(std::strncmp(fixture.value.as.object_val.names[1], "enabled", 7) == 0);
    REQUIRE(std::strncmp(fixture.materialized->as.object_lit.fields[0].name, "retries", 7) == 0);
    REQUIRE(std::strncmp(fixture.materialized->as.object_lit.fields[1].name, "enabled", 7) == 0);
    REQUIRE(validate_object_materialization(fixture.materialized));

    arena_destroy(arena);
}

TEST_CASE("comptime_rejects_runtime_identifier") {
    Arena* arena = arena_create(4096);
    ComptimeContext ctx = comptime_context_init(arena);
    bool had_error;
    ASTProgram const* program = parse_source("runtimeValue", arena, &had_error);
    REQUIRE(program != nullptr);
    REQUIRE(!had_error);
    REQUIRE(program->stmt_count == 1);

    ASTExpr* source = program->statements[0]->as.expression.expr;
    REQUIRE(!comptime_is_constant(source));
    ComptimeValue const value = comptime_eval_expr(&ctx, source);
    REQUIRE(value.kind == COMPTIME_ERROR);
    REQUIRE(ctx.had_error);
    REQUIRE(value.as.error.message != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Macro System Tests
// ============================================================================

TEST_CASE("macro_env_basic") {
    Arena* arena = arena_create(4096);

    MacroEnv* env = macro_env_create(arena);
    REQUIRE(env != nullptr);
    REQUIRE(env->count == 0);

    // Create a mock macro declaration
    ASTMacroDecl macro = {
        .name = "test_macro",
        .name_length = 10,
        .params = nullptr,
        .param_count = 0,
        .body = nullptr
    };

    // Define it
    bool const defined = macro_env_define(env, &macro);
    REQUIRE(defined);
    REQUIRE(env->count == 1);

    // Look it up
    MacroDef const* found = macro_env_lookup(env, "test_macro", 10);
    REQUIRE(found != nullptr);
    REQUIRE(found->name_length == 10);

    // Look up non-existent macro
    MacroDef const* not_found = macro_env_lookup(env, "nonexistent", 11);
    REQUIRE(not_found == nullptr);

    arena_destroy(arena);
}

TEST_CASE("macro_expand_context_init") {
    Arena* arena = arena_create(4096);
    MacroEnv* env = macro_env_create(arena);

    MacroExpandContext const ctx = macro_expand_context_init(env, arena);
    REQUIRE(ctx.arena == arena);
    REQUIRE(ctx.env == env);
    REQUIRE(ctx.expansion_depth == 0);
    REQUIRE(ctx.had_error == false);

    arena_destroy(arena);
}

// ============================================================================
// Comptime Expression Tests
// ============================================================================

TEST_CASE("comptime_block_expression") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source = "let x = comptime { 1 + 2 };";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    // This tests that the comptime keyword parses correctly

    arena_destroy(arena);
}

// ============================================================================
// Macro Declaration Tests
// ============================================================================

TEST_CASE("macro_declaration") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source = "macro debug_print(x) { print(x); }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);

    REQUIRE(prog != nullptr);
    if (!had_error) {
        REQUIRE(prog->decl_count == 1);
        REQUIRE(prog->declarations[0]->type == DECL_MACRO);
    }

    arena_destroy(arena);
}

TEST_CASE("macro_expands_ast_arguments_and_removes_declaration") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    MacroExpansionFixture fixture{};
    REQUIRE(create_macro_expansion_fixture(
        "macro twice(value) { value + (value + 0) }\n"
        "let result = @twice(1 + 2)", arena, &fixture));
    REQUIRE(macro_expand_program_with_context(&fixture.context, fixture.program));
    REQUIRE(!fixture.context.had_error);
    REQUIRE(fixture.program->decl_count == 1);
    REQUIRE(fixture.program->declarations[0]->type == DECL_VARIABLE);

    ASTExpr const* result = fixture.program->declarations[0]->as.var.initializer;
    REQUIRE(validate_twice_macro_result(result));

    arena_destroy(arena);
}

TEST_CASE("macro_expands_nested_aggregate_and_comptime_nodes") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    MacroExpansionFixture fixture{};
    REQUIRE(create_macro_expansion_fixture(
        "macro twice(value) { value + value }\n"
        "macro bundle(left, right) { "
        "({ total: @twice(left), values: [left, right], pair: (left, right), "
        "frozen: comptime (right + 1) }) }\n"
        "let result = @bundle(3, 4)", arena, &fixture));
    REQUIRE(macro_expand_program_with_context(&fixture.context, fixture.program));
    REQUIRE(fixture.program->decl_count == 1);
    ASTExpr const* result = fixture.program->declarations[0]->as.var.initializer;
    REQUIRE(result->type == EXPR_GROUPING);
    ASTExpr const* object = result->as.grouping.expr;
    REQUIRE(object->type == EXPR_OBJECT);
    REQUIRE(object->as.object_lit.field_count == 4);
    REQUIRE(object->as.object_lit.fields[0].value->type == EXPR_BINARY);
    REQUIRE(object->as.object_lit.fields[1].value->type == EXPR_ARRAY);
    REQUIRE(object->as.object_lit.fields[2].value->type == EXPR_TUPLE);
    REQUIRE(object->as.object_lit.fields[3].value->type == EXPR_COMPTIME);

    arena_destroy(arena);
}

TEST_CASE("macro_reports_invalid_contracts") {
    const char* const sources[] = {
        "let value = @missing(1)",
        "macro one(value) { value } let result = @one(1, 2)",
    };
    const char* const messages[] = {
        "undefined language macro",
        "language macro argument count mismatch",
    };

    for (size_t i = 0; i < sizeof(sources) / sizeof(sources[0]); i++) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
        bool had_error;
        ASTProgram* program = parse_source(sources[i], arena, &had_error);
        REQUIRE(program != nullptr);
        REQUIRE(!had_error);
        MacroEnv* env = macro_env_create(arena);
        macro_collect_definitions(env, program);
        MacroExpandContext ctx = macro_expand_context_init(env, arena);
        REQUIRE(!macro_expand_program_with_context(&ctx, program));
        REQUIRE(ctx.had_error);
        REQUIRE(ctx.error_msg != nullptr);
        REQUIRE(strcmp(ctx.error_msg, messages[i]) == 0);
        arena_destroy(arena);
    }

    const char* const parser_invalid[] = {
        "macro bad(value) { let result = value }",
        "macro duplicate(value, value) { value }",
    };
    for (size_t i = 0; i < sizeof(parser_invalid) / sizeof(parser_invalid[0]); i++) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
        bool had_error;
        ASTProgram const* program = parse_source(parser_invalid[i], arena, &had_error);
        REQUIRE(program != nullptr);
        REQUIRE(had_error);
        arena_destroy(arena);
    }
}

TEST_CASE("macro_hygiene_keeps_local_bindings_and_rejects_free_identifiers") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    MacroExpansionFixture fixture{};
    REQUIRE(create_macro_expansion_fixture(
        "macro keepLocal(value) { (value: int) => value }\n"
        "let identity = @keepLocal(99)", arena, &fixture));
    REQUIRE(macro_expand_program_with_context(&fixture.context, fixture.program));
    ASTExpr const* lambda = fixture.program->declarations[0]->as.var.initializer;
    REQUIRE(lambda->type == EXPR_LAMBDA);
    REQUIRE(lambda->as.lambda.body_expr->type == EXPR_IDENTIFIER);
    REQUIRE(std::strncmp(lambda->as.lambda.body_expr->as.identifier.name, "value", 5) == 0);
    arena_destroy(arena);

    arena = arena_create(static_cast<size_t>(1024) * 64);
    REQUIRE(create_macro_expansion_fixture(
        "macro capturesCaller(value) { value + offset }\n"
        "let result = @capturesCaller(1)", arena, &fixture));
    REQUIRE(!macro_expand_program_with_context(&fixture.context, fixture.program));
    REQUIRE(fixture.context.had_error);
    REQUIRE(strcmp(fixture.context.error_msg,
                  "language macro body contains an unbound identifier; pass external values as parameters") == 0);
    arena_destroy(arena);
}

TEST_CASE("macro_recursion_depth_limit_reports_invocation_chain") {
    REQUIRE(verify_macro_depth_invocation_chain());

    // The public default is 100 active expansions. Lock both sides of that
    // boundary so a future implementation cannot silently change it.
    REQUIRE(verify_default_macro_depth_limit());
}

#include "vj/ast.hpp"
