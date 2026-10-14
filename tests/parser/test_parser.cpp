/**
 * @file test_parser.cpp
 * @brief Unit tests for the vjlanguage parser
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>
#include <cassert>
#include "vj/token.hpp"
#include "vj/ast.hpp"

#include "llstar_test_helpers.h"
#include "vj/arena.hpp"


using enum ASTPatternKind;


// ============================================================================
// Test Utilities
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  %-50s", #name "..."); \
    test_##name(); \
    printf("PASS\n"); \
    tests_passed++; \
} while (0)

#define ASSERT(cond) do { \
    if (static_cast<bool>(cond) == false) { \
        printf("FAIL\n"); \
        printf("    Assertion failed: %s\n", #cond); \
        printf("    at %s:%d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while (0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_STR_EQ(a, b, len) ASSERT(strncmp(a, b, len) == 0)

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {

    LLStarParser* parser = llstar_parser_create(source, arena);

    ASTProgram* program = llstar_parse_program(parser);
    *had_error = llstar_has_errors(parser);

    return program;
}

// ============================================================================
// Expression Tests
// ============================================================================

TEST(integer_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("42", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.integer_lit.value, 42);

    arena_destroy(arena);
}

TEST(float_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("3.14", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_FLOAT);
    ASSERT(expr->as.float_lit.value > 3.13 && expr->as.float_lit.value < 3.15);

    arena_destroy(arena);
}

TEST(string_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("\"hello\"", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_STRING);
    ASSERT_STR_EQ(expr->as.string_lit.value, "hello", 5);
    ASSERT_EQ(expr->as.string_lit.length, 5);

    arena_destroy(arena);
}

TEST(boolean_literals) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("true", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BOOL);
    ASSERT_EQ(expr->as.bool_lit.value, true);

    prog = parse_source("false", arena, &had_error);
    ASSERT(!had_error);
    expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BOOL);
    ASSERT_EQ(expr->as.bool_lit.value, false);

    arena_destroy(arena);
}

TEST(null_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("null", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_NULL);

    arena_destroy(arena);
}

TEST(undefined_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("undefined", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->statements[0]->as.expression.expr->type, EXPR_NULL);

    arena_destroy(arena);
}

TEST(identifier) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("foo", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_IDENTIFIER);
    ASSERT_STR_EQ(expr->as.identifier.name, "foo", 3);

    arena_destroy(arena);
}

TEST(binary_arithmetic) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("1 + 2", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_PLUS));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_INTEGER);

    arena_destroy(arena);
}

TEST(precedence) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // 1 + 2 * 3 should be 1 + (2 * 3)
    ASTProgram const* prog = parse_source("1 + 2 * 3", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_PLUS));
    ASSERT_EQ(expr->as.binary.left->as.integer_lit.value, 1);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, TOKEN_STAR);

    arena_destroy(arena);
}

TEST(unary_minus) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("-42", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_UNARY);
    ASSERT_EQ(expr->as.unary.op, ast_token_kind(TOKEN_MINUS));
    ASSERT_EQ(expr->as.unary.prefix, true);
    ASSERT_EQ(expr->as.unary.operand->as.integer_lit.value, 42);

    arena_destroy(arena);
}

TEST(grouping) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // (1 + 2) * 3 should be (1 + 2) * 3
    ASTProgram const* prog = parse_source("(1 + 2) * 3", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_STAR);
    ASSERT_EQ(expr->as.binary.left->type, EXPR_GROUPING);

    arena_destroy(arena);
}

TEST(ternary) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("x ? 1 : 2", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_TERNARY);
    ASSERT_EQ(expr->as.ternary.condition->type, EXPR_IDENTIFIER);
    ASSERT_EQ(expr->as.ternary.then_expr->as.integer_lit.value, 1);
    ASSERT_EQ(expr->as.ternary.else_expr->as.integer_lit.value, 2);

    arena_destroy(arena);
}

TEST(function_call) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("foo(1, 2, 3)", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_CALL);
    ASSERT_EQ(expr->as.call.arg_count, 3);
    ASSERT_EQ(expr->as.call.callee->type, EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST(array_index) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("arr[0]", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_INDEX);
    ASSERT_EQ(expr->as.index.array->type, EXPR_IDENTIFIER);
    ASSERT_EQ(expr->as.index.index->as.integer_lit.value, 0);

    arena_destroy(arena);
}

TEST(member_access) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("obj.field", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_MEMBER);
    ASSERT_STR_EQ(expr->as.member.member, "field", 5);

    arena_destroy(arena);
}

TEST(array_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("[1, 2, 3]", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_ARRAY);
    ASSERT_EQ(expr->as.array.count, 3);

    arena_destroy(arena);
}

TEST(object_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source(
        "consume({ name: \"vj\", items: [1, 2], nested: { ok: true } })", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* call = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(call->type, EXPR_CALL);
    ASTExpr const* expr = call->as.call.arguments[0];
    ASSERT_EQ(expr->type, EXPR_OBJECT);
    ASSERT_EQ(expr->as.object_lit.field_count, 3);
    ASSERT_STR_EQ(expr->as.object_lit.fields[0].name, "name", 4);
    ASSERT_EQ(expr->as.object_lit.fields[1].value->type, EXPR_ARRAY);
    ASSERT_EQ(expr->as.object_lit.fields[2].value->type, EXPR_OBJECT);

    arena_destroy(arena);
}

TEST(tuple_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;
    const char* source = "func demo() { let empty = (); let grouped = (1); let one = (1,); let pair = (1, 2,); }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASTStmt* const* statements = prog->declarations[0]->as.func.body->as.block.statements;
    ASTExpr const* empty = statements[0]->as.decl_stmt.decl->as.var.initializer;
    ASSERT(empty->type == EXPR_TUPLE && empty->as.array.count == 0);
    ASSERT(statements[1]->as.decl_stmt.decl->as.var.initializer->type == EXPR_GROUPING);
    ASTExpr const* one = statements[2]->as.decl_stmt.decl->as.var.initializer;
    ASTExpr const* pair = statements[3]->as.decl_stmt.decl->as.var.initializer;
    ASSERT(one->type == EXPR_TUPLE && one->as.array.count == 1);
    ASSERT(pair->type == EXPR_TUPLE && pair->as.array.count == 2);
    arena_destroy(arena);
}

TEST(grouped_logical_or_condition) {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source =
        "if (a && b) || c { y }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_IF);

    ASTExpr const* condition = stmt->as.if_stmt.condition;
    ASSERT_EQ(condition->type, EXPR_BINARY);
    ASSERT_EQ(condition->as.binary.op, ast_token_kind(TOKEN_OR));
    ASSERT_EQ(condition->as.binary.left->type, EXPR_GROUPING);
    ASSERT_EQ(condition->as.binary.right->type, EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST(struct_literal) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Basic struct literal
    ASTProgram const* prog = parse_source("Point{ x: 1, y: 2 }", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_STRUCT);
    ASSERT_STR_EQ(expr->as.struct_lit.type_name, "Point", 5);
    ASSERT_EQ(expr->as.struct_lit.field_count, 2);

    // Check field names
    ASSERT_STR_EQ(expr->as.struct_lit.fields[0].name, "x", 1);
    ASSERT_STR_EQ(expr->as.struct_lit.fields[1].name, "y", 1);

    // Check field values
    ASSERT_EQ(expr->as.struct_lit.fields[0].value->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.struct_lit.fields[0].value->as.integer_lit.value, 1);
    ASSERT_EQ(expr->as.struct_lit.fields[1].value->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.struct_lit.fields[1].value->as.integer_lit.value, 2);

    arena_destroy(arena);
}

TEST(struct_literal_empty) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Empty struct literal
    ASTProgram const* prog = parse_source("Empty{}", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_STRUCT);
    ASSERT_STR_EQ(expr->as.struct_lit.type_name, "Empty", 5);
    ASSERT_EQ(expr->as.struct_lit.field_count, 0);

    arena_destroy(arena);
}

TEST(struct_literal_nested) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Nested struct literal
    ASTProgram const* prog = parse_source(
        "Rect{ origin: Point{ x: 0, y: 0 }, size: Size{ w: 10, h: 20 } }", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_STRUCT);
    ASSERT_STR_EQ(expr->as.struct_lit.type_name, "Rect", 4);
    ASSERT_EQ(expr->as.struct_lit.field_count, 2);

    // Check nested struct
    ASSERT_EQ(expr->as.struct_lit.fields[0].value->type, EXPR_STRUCT);
    ASSERT_STR_EQ(expr->as.struct_lit.fields[0].value->as.struct_lit.type_name, "Point", 5);

    arena_destroy(arena);
}

TEST(struct_literal_with_expressions) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Struct literal with expression values
    ASTProgram const* prog = parse_source("Vec{ x: a + b, y: c * 2 }", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_STRUCT);
    ASSERT_EQ(expr->as.struct_lit.field_count, 2);

    // First field value is a binary expression
    ASSERT_EQ(expr->as.struct_lit.fields[0].value->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.struct_lit.fields[0].value->as.binary.op, ast_token_kind(TOKEN_PLUS));

    // Second field value is a binary expression
    ASSERT_EQ(expr->as.struct_lit.fields[1].value->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.struct_lit.fields[1].value->as.binary.op, TOKEN_STAR);

    arena_destroy(arena);
}

TEST(interpolated_string_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Simple interpolation: "Hello, ${name}!"
    ASTProgram const* prog = parse_source("\"Hello, ${name}!\"", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_INTERPOLATED);
    ASSERT_EQ(expr->as.interpolated.part_count, 3);

    // First part: "Hello, "
    ASSERT(expr->as.interpolated.parts[0].is_literal);
    ASSERT_STR_EQ(expr->as.interpolated.parts[0].as.string.value, "Hello, ", 7);

    // Second part: expression (name)
    ASSERT(!expr->as.interpolated.parts[1].is_literal);
    ASSERT_EQ(expr->as.interpolated.parts[1].as.expr->type, EXPR_IDENTIFIER);

    // Third part: "!"
    ASSERT(expr->as.interpolated.parts[2].is_literal);
    ASSERT_STR_EQ(expr->as.interpolated.parts[2].as.string.value, "!", 1);

    arena_destroy(arena);
}

TEST(interpolated_string_multiple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Multiple interpolations: "${a} + ${b} = ${c}"
    ASTProgram const* prog = parse_source("\"${a} + ${b} = ${c}\"", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_INTERPOLATED);

    // Should have: expr(a), " + ", expr(b), " = ", expr(c)
    ASSERT_EQ(expr->as.interpolated.part_count, 5);

    // First part: expression a
    ASSERT(!expr->as.interpolated.parts[0].is_literal);
    ASSERT_EQ(expr->as.interpolated.parts[0].as.expr->type, EXPR_IDENTIFIER);

    // Second part: " + "
    ASSERT(expr->as.interpolated.parts[1].is_literal);

    arena_destroy(arena);
}

TEST(interpolated_string_expression) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Expression inside interpolation: "Result: ${a + b}"
    ASTProgram const* prog = parse_source("\"Result: ${a + b}\"", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_INTERPOLATED);
    ASSERT_EQ(expr->as.interpolated.part_count, 2);

    // First part: "Result: "
    ASSERT(expr->as.interpolated.parts[0].is_literal);

    // Second part: expression (a + b)
    ASSERT(!expr->as.interpolated.parts[1].is_literal);
    ASSERT_EQ(expr->as.interpolated.parts[1].as.expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.interpolated.parts[1].as.expr->as.binary.op, ast_token_kind(TOKEN_PLUS));

    arena_destroy(arena);
}

TEST(assignment) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("x = 42", arena, &had_error);
    ASSERT(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_ASSIGNMENT);
    ASSERT_EQ(expr->as.assign.op, ast_token_kind(TOKEN_ASSIGN));

    arena_destroy(arena);
}

// ============================================================================
// Statement Tests
// ============================================================================

TEST(if_statement) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("if x { y }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_IF);
    ASSERT_EQ(stmt->as.if_stmt.condition->type, EXPR_IDENTIFIER);
    ASSERT_NE(stmt->as.if_stmt.then_branch, nullptr);
    ASSERT_EQ(stmt->as.if_stmt.else_branch, nullptr);

    arena_destroy(arena);
}

TEST(if_else_statement) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("if x { y } else { z }", arena, &had_error);
    ASSERT(!had_error);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_IF);
    ASSERT_NE(stmt->as.if_stmt.else_branch, nullptr);

    arena_destroy(arena);
}

TEST(while_statement) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("while x { y }", arena, &had_error);
    ASSERT(!had_error);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_WHILE);
    ASSERT_EQ(stmt->as.while_stmt.condition->type, EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST(for_statement) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (let i = 0; i < 10; i = i + 1) { x }", arena, &had_error);
    ASSERT(!had_error);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR);
    ASSERT_NE(stmt->as.for_stmt.init, nullptr);
    ASSERT_NE(stmt->as.for_stmt.condition, nullptr);
    ASSERT_NE(stmt->as.for_stmt.increment, nullptr);

    arena_destroy(arena);
}

TEST(block_statement) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("{ a; b; c }", arena, &had_error);
    ASSERT(!had_error);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_BLOCK);
    ASSERT_EQ(stmt->as.block.count, 3);

    arena_destroy(arena);
}

TEST(empty_statement) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Single empty statement (just a semicolon)
    ASTProgram const* prog = parse_source(";", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EMPTY);

    arena_destroy(arena);
}

TEST(multiple_empty_statements) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Multiple empty statements
    ASTProgram const* prog = parse_source(";;;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 3);

    ASSERT_EQ(prog->statements[0]->type, STMT_EMPTY);
    ASSERT_EQ(prog->statements[1]->type, STMT_EMPTY);
    ASSERT_EQ(prog->statements[2]->type, STMT_EMPTY);

    arena_destroy(arena);
}

TEST(newline_as_terminator) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Statements separated by newlines (Go-style)
    ASTProgram const* prog = parse_source("let x = 1\nlet y = 2\nlet z = 3", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 3);

    arena_destroy(arena);
}

TEST(mixed_terminators) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Mix of semicolons and newlines
    ASTProgram const* prog = parse_source("let a = 1;\nlet b = 2\nlet c = 3;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 3);

    arena_destroy(arena);
}

TEST(expression_newline_terminator) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Expressions terminated by newlines
    ASTProgram const* prog = parse_source("x\ny\nz", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 3);

    arena_destroy(arena);
}

// ============================================================================
// Declaration Tests
// ============================================================================

TEST(let_declaration) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("let x = 42", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_VARIABLE);
    ASSERT_STR_EQ(decl->as.var.name, "x", 1);
    ASSERT_EQ(decl->as.var.is_mutable, false);
    ASSERT_NE(decl->as.var.initializer, nullptr);

    arena_destroy(arena);
}

TEST(mut_declaration) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("mut y = 0", arena, &had_error);
    ASSERT(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_VARIABLE);
    ASSERT_EQ(decl->as.var.is_mutable, true);

    arena_destroy(arena);
}

TEST(function_declaration) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("func add(a: int, b: int) { return a + b }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT_STR_EQ(decl->as.func.name, "add", 3);
    ASSERT_EQ(decl->as.func.param_count, 2);
    ASSERT_NE(decl->as.func.body, nullptr);

    arena_destroy(arena);
}

TEST(function_with_type_annotations) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("func add(a: int, b: int) -> int { return a + b }", arena, &had_error);
    ASSERT(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT_NE(decl->as.func.return_type, nullptr);
    ASSERT_STR_EQ(decl->as.func.return_type, "int", 3);

    arena_destroy(arena);
}

TEST(variadic_function) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("func printf(fmt: string, args: any...) { }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT_STR_EQ(decl->as.func.name, "printf", 6);
    ASSERT_EQ(decl->as.func.param_count, 2);
    ASSERT_EQ(decl->as.func.is_variadic, true);

    // Check first param is not variadic
    ASSERT_EQ(decl->as.func.params[0].is_variadic, false);
    ASSERT_STR_EQ(decl->as.func.params[0].name, "fmt", 3);

    // Check second param is variadic
    ASSERT_EQ(decl->as.func.params[1].is_variadic, true);
    ASSERT_STR_EQ(decl->as.func.params[1].name, "args", 4);

    arena_destroy(arena);
}

TEST(variadic_function_only_variadic) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Test variadic function with only variadic parameter
    ASTProgram const* prog = parse_source("func varargs(items: any...) { }", arena, &had_error);
    ASSERT(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT_EQ(decl->as.func.param_count, 1);
    ASSERT_EQ(decl->as.func.is_variadic, true);
    ASSERT_EQ(decl->as.func.params[0].is_variadic, true);
    ASSERT_STR_EQ(decl->as.func.params[0].name, "items", 5);

    arena_destroy(arena);
}

TEST(variadic_function_with_type) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Test variadic parameter with type annotation
    ASTProgram const* prog =
        parse_source("func sum(nums: int...) -> int { return 0 }", arena, &had_error);
    ASSERT(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT_EQ(decl->as.func.is_variadic, true);
    ASSERT_EQ(decl->as.func.params[0].is_variadic, true);
    ASSERT_STR_EQ(decl->as.func.params[0].type_name, "int", 3);

    arena_destroy(arena);
}

TEST(variadic_function_error_not_last) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Variadic parameter must be last - this should error
    parse_source("func bad(args: any..., x: int) { }", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

// ============================================================================
// Lambda/Arrow Function Tests
// ============================================================================

TEST(lambda_no_params) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with no parameters: () => 42
    ASTProgram const* prog = parse_source("() => 42", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.param_count, 0);
    ASSERT_EQ(expr->as.lambda.is_expression, true);
    ASSERT_NE(expr->as.lambda.body_expr, nullptr);
    ASSERT_EQ(expr->as.lambda.body_expr->type, EXPR_INTEGER);

    arena_destroy(arena);
}

TEST(lambda_single_param) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with single parameter: (x) => x + 1
    ASTProgram const* prog = parse_source("(x) => x + 1", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.param_count, 1);
    ASSERT_STR_EQ(expr->as.lambda.params[0].name, "x", 1);
    ASSERT_EQ(expr->as.lambda.is_expression, true);

    arena_destroy(arena);
}

TEST(lambda_block_body) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with block body: () => { return 42 }
    ASTProgram const* prog = parse_source("() => { return 42 }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.is_expression, false);
    ASSERT_NE(expr->as.lambda.body_block, nullptr);

    arena_destroy(arena);
}

TEST(lambda_in_expression) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda assigned to variable
    ASTProgram const* prog = parse_source("let f = (x) => x * 2", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_VARIABLE);
    ASSERT_NE(decl->as.var.initializer, nullptr);
    ASSERT_EQ(decl->as.var.initializer->type, EXPR_LAMBDA);

    arena_destroy(arena);
}

TEST(grouping_not_lambda) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Regular grouping expression (not followed by =>)
    ASTProgram const* prog = parse_source("(a + b) * c", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);  // Should be * binary expression
    ASSERT_EQ(expr->as.binary.left->type, EXPR_GROUPING);  // Left is grouping

    arena_destroy(arena);
}

TEST(legacy_lambda_arrow_is_rejected) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // `->` is reserved for return and function-type arrows. Lambda expressions
    // use the canonical `=>` spelling.
    parse_source("let f = () -> 42", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);

    arena = arena_create(4096);
    Lexer lexer;
    lexer_init(&lexer, "int[]");
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT_EQ(parse_type_expr(&parser), nullptr);
    ASSERT(llstar_has_errors(parser));
    arena_destroy(arena);
}

TEST(lambda_multi_params) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with multiple parameters: (x, y) => x + y
    ASTProgram const* prog = parse_source("(x, y) => x + y", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.param_count, 2);
    ASSERT_STR_EQ(expr->as.lambda.params[0].name, "x", 1);
    ASSERT_STR_EQ(expr->as.lambda.params[1].name, "y", 1);
    ASSERT_EQ(expr->as.lambda.is_expression, true);

    arena_destroy(arena);
}

TEST(lambda_three_params) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with three parameters
    ASTProgram const* prog = parse_source("(a, b, c) => a + b + c", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.param_count, 3);
    ASSERT_STR_EQ(expr->as.lambda.params[0].name, "a", 1);
    ASSERT_STR_EQ(expr->as.lambda.params[1].name, "b", 1);
    ASSERT_STR_EQ(expr->as.lambda.params[2].name, "c", 1);

    arena_destroy(arena);
}

TEST(lambda_typed_params) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with type-annotated parameters: (x: i32) => x + 1
    ASTProgram const* prog = parse_source("(x: i32) => x + 1", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.param_count, 1);
    ASSERT_STR_EQ(expr->as.lambda.params[0].name, "x", 1);
    ASSERT_STR_EQ(expr->as.lambda.params[0].type_name, "i32", 3);

    arena_destroy(arena);
}

TEST(lambda_multi_typed_params) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with multiple type-annotated parameters
    ASTProgram const* prog = parse_source("(x: i32, y: i32) => x + y", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.param_count, 2);
    ASSERT_STR_EQ(expr->as.lambda.params[0].name, "x", 1);
    ASSERT_STR_EQ(expr->as.lambda.params[0].type_name, "i32", 3);
    ASSERT_STR_EQ(expr->as.lambda.params[1].name, "y", 1);
    ASSERT_STR_EQ(expr->as.lambda.params[1].type_name, "i32", 3);

    arena_destroy(arena);
}

TEST(lambda_mixed_typed_untyped) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with mixed typed and untyped parameters
    ASTProgram const* prog = parse_source("(x: i32, y) => x + y", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.param_count, 2);
    ASSERT_STR_EQ(expr->as.lambda.params[0].name, "x", 1);
    ASSERT_STR_EQ(expr->as.lambda.params[0].type_name, "i32", 3);
    ASSERT_STR_EQ(expr->as.lambda.params[1].name, "y", 1);
    ASSERT_EQ(expr->as.lambda.params[1].type_name, nullptr);  // No type

    arena_destroy(arena);
}

TEST(lambda_multi_params_block_body) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with multiple parameters and block body
    ASTProgram const* prog = parse_source("(x, y) => { return x * y }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_LAMBDA);
    ASSERT_EQ(expr->as.lambda.param_count, 2);
    ASSERT_EQ(expr->as.lambda.is_expression, false);
    ASSERT_NE(expr->as.lambda.body_block, nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Operator Overloading Tests
// ============================================================================

TEST(operator_overload_plus) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Binary operator overload: func operator+(other: Point) -> Point { return self; }
    ASTProgram const* prog =
        parse_source("func operator+(other: Point) -> Point { return self; }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT(decl->as.func.is_operator);
    ASSERT_EQ(decl->as.func.operator_token, ast_token_kind(TOKEN_PLUS));
    ASSERT_EQ(decl->as.func.param_count, 1);
    ASSERT_STR_EQ(decl->as.func.params[0].name, "other", 5);
    ASSERT_STR_EQ(decl->as.func.return_type, "Point", 5);

    arena_destroy(arena);
}

TEST(operator_overload_minus_unary) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Unary operator overload: func operator-() -> int { return 0; }
    ASTProgram const* prog =
        parse_source("func operator-() -> int { return 0; }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT(decl->as.func.is_operator);
    ASSERT_EQ(decl->as.func.operator_token, ast_token_kind(TOKEN_MINUS));
    ASSERT_EQ(decl->as.func.param_count, 0);  // Unary, no params

    arena_destroy(arena);
}

TEST(operator_overload_comparison) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Comparison operator: func operator==(other: Point) -> bool { return true; }
    ASTProgram const* prog =
        parse_source("func operator==(other: Point) -> bool { return true; }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT(decl->as.func.is_operator);
    ASSERT_EQ(decl->as.func.operator_token, TOKEN_EQUAL);
    ASSERT_EQ(decl->as.func.param_count, 1);

    arena_destroy(arena);
}

TEST(operator_overload_index) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Index operator: func operator[](index: int) -> int { return 0; }
    ASTProgram const* prog =
        parse_source("func operator[](index: int) -> int { return 0; }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);
    ASSERT(decl->as.func.is_operator);
    ASSERT_EQ(decl->as.func.operator_token, TOKEN_LBRACKET);
    ASSERT_STR_EQ(decl->as.func.name, "[]", 2);  // Index operator name

    arena_destroy(arena);
}

TEST(operator_overload_bitwise) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Bitwise operators
    ASTProgram const* prog =
        parse_source("func operator&(other: Mask) -> Mask { return self; }", arena, &had_error);
    ASSERT(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT(decl->as.func.is_operator);
    ASSERT_EQ(decl->as.func.operator_token, TOKEN_BIT_AND);

    arena_destroy(arena);
}

TEST(operator_overload_error_invalid) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Invalid operator (semicolon is not overloadable)
    parse_source("func operator;() { }", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

// ============================================================================
// Destructuring Tests
// ============================================================================

TEST(destruct_array_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Simple array destructuring: let [a, b, c] = arr;
    ASTProgram const* prog = parse_source("let [a, b, c] = arr", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_DESTRUCTURE);
    ASSERT(!decl->as.destruct.is_mutable);
    ASSERT_EQ(decl->as.destruct.pattern->kind, PATTERN_ARRAY);
    ASSERT_EQ(decl->as.destruct.pattern->as.array.element_count, 3);

    // Check elements
    ASSERT_STR_EQ(decl->as.destruct.pattern->as.array.elements[0]->as.identifier.name, "a", 1);
    ASSERT_STR_EQ(decl->as.destruct.pattern->as.array.elements[1]->as.identifier.name, "b", 1);
    ASSERT_STR_EQ(decl->as.destruct.pattern->as.array.elements[2]->as.identifier.name, "c", 1);

    // Check initializer
    ASSERT_EQ(decl->as.destruct.initializer->type, EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST(destruct_array_with_rest) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Array with rest: let [first, ...rest] = arr;
    ASTProgram const* prog = parse_source("let [first, ...rest] = arr", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->as.destruct.pattern->as.array.element_count, 1);
    ASSERT_NE(decl->as.destruct.pattern->as.array.rest, nullptr);
    ASSERT_STR_EQ(decl->as.destruct.pattern->as.array.rest->as.identifier.name, "rest", 4);

    arena_destroy(arena);
}

TEST(destruct_array_with_skip) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Array with skip: let [x, _, z] = arr;
    ASTProgram const* prog = parse_source("let [x, _, z] = arr", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->as.destruct.pattern->as.array.element_count, 3);
    ASSERT_EQ(decl->as.destruct.pattern->as.array.elements[0]->kind, PATTERN_IDENTIFIER);
    ASSERT_EQ(decl->as.destruct.pattern->as.array.elements[1]->kind, PATTERN_WILDCARD);
    ASSERT_EQ(decl->as.destruct.pattern->as.array.elements[2]->kind, PATTERN_IDENTIFIER);

    arena_destroy(arena);
}

TEST(destruct_struct_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Simple struct destructuring: let {x, y} = point;
    ASTProgram const* prog = parse_source("let {x, y} = point", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_DESTRUCTURE);
    ASSERT_EQ(decl->as.destruct.pattern->kind, PATTERN_STRUCT);
    ASSERT_EQ(decl->as.destruct.pattern->as.struct_pattern.field_count, 2);

    ASSERT_STR_EQ(decl->as.destruct.pattern->as.struct_pattern.fields[0].name, "x", 1);
    ASSERT_STR_EQ(decl->as.destruct.pattern->as.struct_pattern.fields[1].name, "y", 1);

    arena_destroy(arena);
}

TEST(destruct_struct_with_alias) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Struct with alias: let {x: newX, y: newY} = point;
    ASTProgram const* prog = parse_source("let {x: newX, y: newY} = point", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->as.destruct.pattern->as.struct_pattern.field_count, 2);

    // First element: x renamed to newX
    ASTPatternField const* field = &decl->as.destruct.pattern->as.struct_pattern.fields[0];
    ASSERT_STR_EQ(field->name, "x", 1);
    ASSERT_EQ(field->pattern->kind, PATTERN_IDENTIFIER);
    ASSERT_STR_EQ(field->pattern->as.identifier.name, "newX", 4);

    arena_destroy(arena);
}

TEST(destruct_mutable) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Mutable destructuring: mut [a, b] = arr;
    ASTProgram const* prog = parse_source("mut [a, b] = arr", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_DESTRUCTURE);
    ASSERT(decl->as.destruct.is_mutable);

    arena_destroy(arena);
}

TEST(destruct_array_nested) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Nested array: let [a, [b, c], d] = arr;
    ASTProgram const* prog = parse_source("let [a, [b, c], d] = arr", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->as.destruct.pattern->as.array.element_count, 3);

    // First and third are identifiers
    ASSERT_STR_EQ(decl->as.destruct.pattern->as.array.elements[0]->as.identifier.name, "a", 1);
    ASSERT_STR_EQ(decl->as.destruct.pattern->as.array.elements[2]->as.identifier.name, "d", 1);

    // Second is nested pattern
    ASTPattern const* nested = decl->as.destruct.pattern->as.array.elements[1];
    ASSERT_NE(nested, nullptr);
    ASSERT_EQ(nested->kind, PATTERN_ARRAY);
    ASSERT_EQ(nested->as.array.element_count, 2);

    arena_destroy(arena);
}

TEST(destruct_error_no_initializer) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Destructuring requires initializer
    parse_source("let [a, b]", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

TEST(destruct_error_rest_not_last) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Rest must be last
    parse_source("let [...rest, x] = arr", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

// ============================================================================
// Error Tests
// ============================================================================

TEST(error_missing_paren) {
    Arena* arena = arena_create(4096);
    bool had_error;

    parse_source("(1 + 2", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

TEST(error_recovery) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Parser should recover and parse second statement
    ASTProgram const* prog = parse_source("let x = ; let y = 42", arena, &had_error);
    ASSERT(had_error);
    ASSERT_NE(prog, nullptr);
    // Should have recovered and parsed let y = 42
    ASSERT(prog->decl_count >= 1);

    arena_destroy(arena);
}

TEST(error_recovery_missing_brace) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Missing closing brace - should recover at next statement
    ASTProgram const* prog = parse_source("if true { let x = 1\nlet y = 2", arena, &had_error);
    ASSERT(had_error);
    ASSERT_NE(prog, nullptr);

    arena_destroy(arena);
}

TEST(error_recovery_bad_expression) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Invalid operator sequence - should recover
    ASTProgram const* prog = parse_source("let a = 1 + +\nlet b = 2", arena, &had_error);
    ASSERT(had_error);
    ASSERT_NE(prog, nullptr);
    // Should have recovered at 'let b'
    ASSERT(prog->decl_count >= 1);

    arena_destroy(arena);
}

TEST(error_recovery_multiple_errors) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Multiple syntax errors - parser should find multiple
    ASTProgram const* prog = parse_source("let x =\nlet y =\nlet z = 42", arena, &had_error);
    ASSERT(had_error);
    ASSERT_NE(prog, nullptr);
    // Should have parsed at least the valid declaration
    ASSERT(prog->decl_count >= 1);

    arena_destroy(arena);
}

TEST(error_recovery_function) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Bad function syntax - should recover for next declaration
    ASTProgram const* prog = parse_source("func {\nfunc foo() { return 1 }", arena, &had_error);
    ASSERT(had_error);
    ASSERT_NE(prog, nullptr);

    arena_destroy(arena);
}

TEST(error_break_outside_loop) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // break outside loop should error
    parse_source("break", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

TEST(error_continue_outside_loop) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // continue outside loop should error
    parse_source("continue", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

TEST(error_return_outside_function) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // return outside function should error
    parse_source("return 42", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

TEST(error_missing_semicolon_recovery) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Missing semicolon but newline acts as terminator - should parse OK
    ASTProgram const* prog = parse_source("let x = 1\nlet y = 2", arena, &had_error);
    ASSERT(!had_error);  // Newline acts as terminator
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 2);

    arena_destroy(arena);
}

TEST(error_unclosed_string) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Unclosed string should error
    parse_source("let s = \"hello", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

TEST(error_unexpected_token) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Unexpected token at statement position
    parse_source(") + 1", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

TEST(error_recovery_for_loop) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Malformed for loop - should recover
    ASTProgram const* prog = parse_source("for in { }\nlet x = 1", arena, &had_error);
    ASSERT(had_error);
    ASSERT_NE(prog, nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Macro and Comptime Tests
// ============================================================================

TEST(macro_declaration_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Note: 'return' is only valid in functions, so we use a simple expression
    ASTProgram const* prog = parse_source("macro foo() { 1 }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_MACRO);
    ASSERT_STR_EQ(decl->as.macro.name, "foo", 3);
    ASSERT_EQ(decl->as.macro.param_count, 0);

    arena_destroy(arena);
}

TEST(macro_declaration_with_params) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("macro bar(x, y) { x + y }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_MACRO);
    ASSERT_STR_EQ(decl->as.macro.name, "bar", 3);
    ASSERT_EQ(decl->as.macro.param_count, 2);
    ASSERT_STR_EQ(decl->as.macro.params[0].name, "x", 1);
    ASSERT_STR_EQ(decl->as.macro.params[1].name, "y", 1);

    arena_destroy(arena);
}

TEST(macro_call_expression) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("@foo()", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_MACRO_CALL);
    ASSERT_STR_EQ(expr->as.macro_call.name, "foo", 3);
    ASSERT_EQ(expr->as.macro_call.arg_count, 0);

    arena_destroy(arena);
}

TEST(macro_call_with_args) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("@bar(1, 2, 3)", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_MACRO_CALL);
    ASSERT_STR_EQ(expr->as.macro_call.name, "bar", 3);
    ASSERT_EQ(expr->as.macro_call.arg_count, 3);

    ASSERT_EQ(expr->as.macro_call.args[0]->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.macro_call.args[0]->as.integer_lit.value, 1);
    ASSERT_EQ(expr->as.macro_call.args[1]->as.integer_lit.value, 2);
    ASSERT_EQ(expr->as.macro_call.args[2]->as.integer_lit.value, 3);

    arena_destroy(arena);
}

TEST(macro_call_without_parens) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Macro call without parentheses should parse as name only
    ASTProgram const* prog = parse_source("@baz", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_MACRO_CALL);
    ASSERT_STR_EQ(expr->as.macro_call.name, "baz", 3);
    ASSERT_EQ(expr->as.macro_call.arg_count, 0);

    arena_destroy(arena);
}

TEST(comptime_expression) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // comptime as an expression - wraps the expression
    ASTProgram const* prog = parse_source("comptime 1 + 2", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_COMPTIME);
    ASSERT(!expr->as.comptime.is_block);
    ASSERT_NE(expr->as.comptime.expr, nullptr);
    ASSERT_EQ(expr->as.comptime.expr->type, EXPR_BINARY);

    arena_destroy(arena);
}

TEST(comptime_block) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // comptime { ... } is parsed as a statement, not an expression
    ASTProgram const* prog = parse_source("comptime { let x = 1 }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    // comptime { ... } is parsed as a comptime statement
    ASSERT_EQ(stmt->type, STMT_COMPTIME);
    ASSERT_NE(stmt->as.comptime.body, nullptr);
    ASSERT_EQ(stmt->as.comptime.body->type, STMT_BLOCK);

    arena_destroy(arena);
}

TEST(comptime_statement) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("comptime { let x = 1 + 2 }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    // comptime { ... } as a statement
    ASSERT_EQ(stmt->type, STMT_COMPTIME);
    ASSERT_NE(stmt->as.comptime.body, nullptr);

    arena_destroy(arena);
}

TEST(macro_and_comptime_combined) {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source =
        "macro debug(x) { x }\n"
        "@debug(42)";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_MACRO);
    ASSERT_STR_EQ(decl->as.macro.name, "debug", 5);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_MACRO_CALL);
    ASSERT_STR_EQ(expr->as.macro_call.name, "debug", 5);

    arena_destroy(arena);
}

TEST(macro_error_missing_name) {
    Arena* arena = arena_create(4096);
    bool had_error;

    parse_source("macro () {}", arena, &had_error);
    ASSERT(had_error);

    arena_destroy(arena);
}

TEST(comptime_error_missing_block) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // comptime with just an expression should work fine
    (void)parse_source("comptime 42", arena, &had_error);
    ASSERT(!had_error);

    arena_destroy(arena);
}

static void validate_tuple_match_pattern(ASTExpr const* match) {
    ASTPattern const* tuple = match->as.match.arms[0].pattern;
    ASSERT_EQ(tuple->kind, PATTERN_TUPLE);
    ASSERT_EQ(tuple->as.array.element_count, 2);
}

static void validate_grouped_match_pattern(ASTExpr const* match) {
    ASTPattern const* grouped = match->as.match.arms[1].pattern;
    ASSERT_EQ(grouped->kind, PATTERN_IDENTIFIER);
    ASSERT_STR_EQ(grouped->as.identifier.name, "single", grouped->as.identifier.name_length);
}

static void validate_variant_match_pattern(ASTExpr const* match) {
    ASTPattern const* variant = match->as.match.arms[2].pattern;
    ASSERT_EQ(variant->kind, PATTERN_VARIANT);
    ASSERT_NE(variant->as.variant.inner, nullptr);
    ASSERT_EQ(variant->as.variant.inner->kind, PATTERN_TUPLE);
    ASSERT_EQ(variant->as.variant.inner->as.array.element_count, 2);
}

TEST(match_pattern_tuple_and_grouping_shape) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error = false;
    const char* source =
        "match value {\n"
        "    (left, right) => left,\n"
        "    (single) => single,\n"
        "    Pair::Values(first, second) => first,\n"
        "    _ => 0\n"
        "}";

    ASTProgram const* program = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->stmt_count, 1);
    ASTExpr const* match = program->statements[0]->as.expression.expr;
    ASSERT_EQ(match->type, EXPR_MATCH);
    ASSERT_EQ(match->as.match.arm_count, 4);

    validate_tuple_match_pattern(match);
    validate_grouped_match_pattern(match);
    validate_variant_match_pattern(match);

    arena_destroy(arena);
}

TEST(macro_multiple_declarations) {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source =
        "macro foo() { 1 }\n"
        "macro bar(x) { x }\n"
        "macro baz(a, b) { a + b }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 3);

    ASSERT_EQ(prog->declarations[0]->type, DECL_MACRO);
    ASSERT_STR_EQ(prog->declarations[0]->as.macro.name, "foo", 3);

    ASSERT_EQ(prog->declarations[1]->type, DECL_MACRO);
    ASSERT_STR_EQ(prog->declarations[1]->as.macro.name, "bar", 3);

    ASSERT_EQ(prog->declarations[2]->type, DECL_MACRO);
    ASSERT_STR_EQ(prog->declarations[2]->as.macro.name, "baz", 3);

    arena_destroy(arena);
}

// ============================================================================
// Complex Program Tests
// ============================================================================

TEST(complex_program) {
    Arena* arena = arena_create(65536);
    bool had_error;

    const char* source =
        "func fibonacci(n: int) {\n"
        "    if n <= 1 {\n"
        "        return n\n"
        "    }\n"
        "    return fibonacci(n - 1) + fibonacci(n - 2)\n"
        "}\n"
        "\n"
        "let result = fibonacci(10)\n";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_EQ(prog->decl_count, 2);  // fibonacci function + result variable

    ASTDecl const* func = prog->declarations[0];
    ASSERT_EQ(func->type, DECL_FUNCTION);
    ASSERT_STR_EQ(func->as.func.name, "fibonacci", 9);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

static void run_literal_expression_parser_tests(void) {
    printf("Expression Tests:\n");
    RUN_TEST(integer_literal);
    RUN_TEST(float_literal);
    RUN_TEST(string_literal);
    RUN_TEST(boolean_literals);
    RUN_TEST(null_literal);
    RUN_TEST(undefined_literal);
    RUN_TEST(identifier);
    RUN_TEST(binary_arithmetic);
    RUN_TEST(precedence);
    RUN_TEST(unary_minus);
    RUN_TEST(grouping);
    RUN_TEST(ternary);
}

static void run_composite_expression_parser_tests(void) {
    printf("\nComposite Expression Tests:\n");
    RUN_TEST(function_call);
    RUN_TEST(array_index);
    RUN_TEST(member_access);
    RUN_TEST(array_literal);
    RUN_TEST(object_literal);
    RUN_TEST(grouped_logical_or_condition);
    RUN_TEST(struct_literal);
    RUN_TEST(struct_literal_empty);
    RUN_TEST(struct_literal_nested);
    RUN_TEST(struct_literal_with_expressions);
}

static void run_extended_expression_parser_tests(void) {
    printf("\nExtended Expression Tests:\n");
    RUN_TEST(interpolated_string_simple);
    RUN_TEST(interpolated_string_multiple);
    RUN_TEST(interpolated_string_expression);
    RUN_TEST(assignment);
}

static void run_statement_parser_tests(void) {
    printf("\nStatement Tests:\n");
    RUN_TEST(if_statement);
    RUN_TEST(if_else_statement);
    RUN_TEST(while_statement);
    RUN_TEST(for_statement);
    RUN_TEST(block_statement);
    RUN_TEST(empty_statement);
    RUN_TEST(multiple_empty_statements);
    RUN_TEST(newline_as_terminator);
    RUN_TEST(mixed_terminators);
    RUN_TEST(expression_newline_terminator);
}

static void run_declaration_parser_tests(void) {
    printf("\nDeclaration Tests:\n");
    RUN_TEST(let_declaration);
    RUN_TEST(mut_declaration);
    RUN_TEST(function_declaration);
    RUN_TEST(function_with_type_annotations);
    RUN_TEST(variadic_function);
    RUN_TEST(variadic_function_only_variadic);
    RUN_TEST(variadic_function_with_type);
    RUN_TEST(variadic_function_error_not_last);
}

static void run_lambda_parser_tests(void) {
    printf("\nLambda/Arrow Function Tests:\n");
    RUN_TEST(lambda_no_params);
    RUN_TEST(lambda_single_param);
    RUN_TEST(lambda_multi_params);
    RUN_TEST(lambda_three_params);
    RUN_TEST(lambda_typed_params);
    RUN_TEST(lambda_multi_typed_params);
    RUN_TEST(lambda_mixed_typed_untyped);
    RUN_TEST(lambda_block_body);
    RUN_TEST(lambda_multi_params_block_body);
    RUN_TEST(lambda_in_expression);
    RUN_TEST(grouping_not_lambda);
    RUN_TEST(legacy_lambda_arrow_is_rejected);
}

static void run_operator_parser_tests(void) {
    printf("\nOperator Overloading Tests:\n");
    RUN_TEST(operator_overload_plus);
    RUN_TEST(operator_overload_minus_unary);
    RUN_TEST(operator_overload_comparison);
    RUN_TEST(operator_overload_index);
    RUN_TEST(operator_overload_bitwise);
    RUN_TEST(operator_overload_error_invalid);
}

static void run_destructuring_parser_tests(void) {
    printf("\nDestructuring Tests:\n");
    RUN_TEST(destruct_array_simple);
    RUN_TEST(destruct_array_with_rest);
    RUN_TEST(destruct_array_with_skip);
    RUN_TEST(destruct_struct_simple);
    RUN_TEST(destruct_struct_with_alias);
    RUN_TEST(destruct_mutable);
    RUN_TEST(destruct_array_nested);
    RUN_TEST(destruct_error_no_initializer);
    RUN_TEST(destruct_error_rest_not_last);
}

static void run_macro_parser_tests(void) {
    printf("\nMacro and Comptime Tests:\n");
    RUN_TEST(macro_declaration_simple);
    RUN_TEST(macro_declaration_with_params);
    RUN_TEST(macro_call_expression);
    RUN_TEST(macro_call_with_args);
    RUN_TEST(macro_call_without_parens);
    RUN_TEST(comptime_expression);
    RUN_TEST(comptime_block);
    RUN_TEST(comptime_statement);
    RUN_TEST(macro_and_comptime_combined);
    RUN_TEST(macro_error_missing_name);
    RUN_TEST(comptime_error_missing_block);
    RUN_TEST(macro_multiple_declarations);
    RUN_TEST(match_pattern_tuple_and_grouping_shape);
}

static void run_parser_error_tests(void) {
    printf("\nError Tests:\n");
    RUN_TEST(error_missing_paren);
    RUN_TEST(error_recovery);
    RUN_TEST(error_recovery_missing_brace);
    RUN_TEST(error_recovery_bad_expression);
    RUN_TEST(error_recovery_multiple_errors);
    RUN_TEST(error_recovery_function);
    RUN_TEST(error_break_outside_loop);
    RUN_TEST(error_continue_outside_loop);
    RUN_TEST(error_return_outside_function);
    RUN_TEST(error_missing_semicolon_recovery);
    RUN_TEST(error_unclosed_string);
    RUN_TEST(error_unexpected_token);
    RUN_TEST(error_recovery_for_loop);
}

static void run_complex_parser_tests(void) {
    printf("\nComplex Program Tests:\n");
    RUN_TEST(complex_program);
}

int main(void) {
    printf("\n=== Parser Tests ===\n\n");
    run_literal_expression_parser_tests();
    run_composite_expression_parser_tests();
    run_extended_expression_parser_tests();
    run_statement_parser_tests();
    run_declaration_parser_tests();
    run_lambda_parser_tests();
    run_operator_parser_tests();
    run_destructuring_parser_tests();
    run_macro_parser_tests();
    run_parser_error_tests();
    run_complex_parser_tests();

    printf("\n=== Results ===\n");
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
