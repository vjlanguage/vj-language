/**
 * @file test_parser.cpp
 * @brief Unit tests for the vjlanguage parser
 */

#include "doctest/doctest.h"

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
#include "vj/vj_grammar.hpp"
#include "vj/ast.hpp"

#include "parser/llstar_test_helpers.h"
#include "vj/arena.hpp"

using enum ASTPatternKind;

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {

    LLStarParser* parser = llstar_parser_create(source, arena);

    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    *had_error = llstar_has_errors(parser);

    return program;
}

// ============================================================================
// Expression Tests
// ============================================================================

TEST_CASE("integer_literal") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("42", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_INTEGER);
    REQUIRE(expr->as.integer_lit.value == 42);

    arena_destroy(arena);
}

TEST_CASE("float_literal") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("3.14", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_FLOAT);
    REQUIRE((expr->as.float_lit.value > 3.13 && expr->as.float_lit.value < 3.15));

    arena_destroy(arena);
}

TEST_CASE("string_literal") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("\"hello\"", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_STRING);
    REQUIRE(std::strncmp(expr->as.string_lit.value, "hello", 5) == 0);
    REQUIRE(expr->as.string_lit.length == 5);

    arena_destroy(arena);
}

TEST_CASE("boolean_literals") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("true", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_BOOL);
    REQUIRE(expr->as.bool_lit.value == true);

    prog = parse_source("false", arena, &had_error);
    REQUIRE(!had_error);
    expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_BOOL);
    REQUIRE(expr->as.bool_lit.value == false);

    arena_destroy(arena);
}

TEST_CASE("null_literal") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("null", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_NULL);

    arena_destroy(arena);
}

TEST_CASE("undefined_literal") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("undefined", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->statements[0]->as.expression.expr->type == EXPR_NULL);

    arena_destroy(arena);
}

TEST_CASE("identifier") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("foo", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_IDENTIFIER);
    REQUIRE(std::strncmp(expr->as.identifier.name, "foo", 3) == 0);

    arena_destroy(arena);
}

TEST_CASE("binary_arithmetic") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("1 + 2", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_BINARY);
    REQUIRE(expr->as.binary.op == ast_token_kind(TOKEN_PLUS));
    REQUIRE(expr->as.binary.left->type == EXPR_INTEGER);
    REQUIRE(expr->as.binary.right->type == EXPR_INTEGER);

    arena_destroy(arena);
}

TEST_CASE("precedence") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // 1 + 2 * 3 should be 1 + (2 * 3)
    ASTProgram const* prog = parse_source("1 + 2 * 3", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_BINARY);
    REQUIRE(expr->as.binary.op == ast_token_kind(TOKEN_PLUS));
    REQUIRE(expr->as.binary.left->as.integer_lit.value == 1);
    REQUIRE(expr->as.binary.right->type == EXPR_BINARY);
    REQUIRE(expr->as.binary.right->as.binary.op == ast_token_kind(TOKEN_STAR));

    arena_destroy(arena);
}

TEST_CASE("unary_minus") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("-42", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_UNARY);
    REQUIRE(expr->as.unary.op == ast_token_kind(TOKEN_MINUS));
    REQUIRE(expr->as.unary.prefix == true);
    REQUIRE(expr->as.unary.operand->as.integer_lit.value == 42);

    arena_destroy(arena);
}

TEST_CASE("grouping") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // (1 + 2) * 3 should be (1 + 2) * 3
    ASTProgram const* prog = parse_source("(1 + 2) * 3", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_BINARY);
    REQUIRE(expr->as.binary.op == ast_token_kind(TOKEN_STAR));
    REQUIRE(expr->as.binary.left->type == EXPR_GROUPING);

    arena_destroy(arena);
}

TEST_CASE("ternary") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("x ? 1 : 2", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_TERNARY);
    REQUIRE(expr->as.ternary.condition->type == EXPR_IDENTIFIER);
    REQUIRE(expr->as.ternary.then_expr->as.integer_lit.value == 1);
    REQUIRE(expr->as.ternary.else_expr->as.integer_lit.value == 2);

    arena_destroy(arena);
}

TEST_CASE("function_call") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("foo(1, 2, 3)", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_CALL);
    REQUIRE(expr->as.call.arg_count == 3);
    REQUIRE(expr->as.call.callee->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("array_index") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("arr[0]", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_INDEX);
    REQUIRE(expr->as.index.array->type == EXPR_IDENTIFIER);
    REQUIRE(expr->as.index.index->as.integer_lit.value == 0);

    arena_destroy(arena);
}

TEST_CASE("member_access") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("obj.field", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_MEMBER);
    REQUIRE(std::strncmp(expr->as.member.member, "field", 5) == 0);

    arena_destroy(arena);
}

TEST_CASE("array_literal") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("[1, 2, 3]", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_ARRAY);
    REQUIRE(expr->as.array.count == 3);

    arena_destroy(arena);
}

TEST_CASE("object_literal") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source(
        "consume({ name: \"vj\", items: [1, 2], nested: { ok: true } })", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* call = prog->statements[0]->as.expression.expr;
    REQUIRE(call->type == EXPR_CALL);
    ASTExpr const* expr = call->as.call.arguments[0];
    REQUIRE(expr->type == EXPR_OBJECT);
    REQUIRE(expr->as.object_lit.field_count == 3);
    REQUIRE(std::strncmp(expr->as.object_lit.fields[0].name, "name", 4) == 0);
    REQUIRE(expr->as.object_lit.fields[1].value->type == EXPR_ARRAY);
    REQUIRE(expr->as.object_lit.fields[2].value->type == EXPR_OBJECT);

    arena_destroy(arena);
}

TEST_CASE("tuple_literal" * doctest::skip()) {
    Arena* arena = arena_create(4096);
    bool had_error;
    const char* source = "func demo() { let empty = (); let grouped = (1); let one = (1,); let pair = (1, 2,); }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    ASTStmt* const* statements = prog->declarations[0]->as.func.body->as.block.statements;
    ASTExpr const* empty = statements[0]->as.decl_stmt.decl->as.var.initializer;
    REQUIRE((empty->type == EXPR_TUPLE && empty->as.array.count == 0));
    REQUIRE(statements[1]->as.decl_stmt.decl->as.var.initializer->type == EXPR_GROUPING);
    ASTExpr const* one = statements[2]->as.decl_stmt.decl->as.var.initializer;
    ASTExpr const* pair = statements[3]->as.decl_stmt.decl->as.var.initializer;
    REQUIRE((one->type == EXPR_TUPLE && one->as.array.count == 1));
    REQUIRE((pair->type == EXPR_TUPLE && pair->as.array.count == 2));
    arena_destroy(arena);
}

TEST_CASE("grouped_logical_or_condition") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source =
        "if (a && b) || c { y }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_IF);

    ASTExpr const* condition = stmt->as.if_stmt.condition;
    REQUIRE(condition->type == EXPR_BINARY);
    REQUIRE(condition->as.binary.op == ast_token_kind(TOKEN_OR));
    REQUIRE(condition->as.binary.left->type == EXPR_GROUPING);
    REQUIRE(condition->as.binary.right->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("struct_literal") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Basic struct literal
    ASTProgram const* prog = parse_source("Point{ x: 1, y: 2 }", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_STRUCT);
    REQUIRE(std::strncmp(expr->as.struct_lit.type_name, "Point", 5) == 0);
    REQUIRE(expr->as.struct_lit.field_count == 2);

    // Check field names
    REQUIRE(std::strncmp(expr->as.struct_lit.fields[0].name, "x", 1) == 0);
    REQUIRE(std::strncmp(expr->as.struct_lit.fields[1].name, "y", 1) == 0);

    // Check field values
    REQUIRE(expr->as.struct_lit.fields[0].value->type == EXPR_INTEGER);
    REQUIRE(expr->as.struct_lit.fields[0].value->as.integer_lit.value == 1);
    REQUIRE(expr->as.struct_lit.fields[1].value->type == EXPR_INTEGER);
    REQUIRE(expr->as.struct_lit.fields[1].value->as.integer_lit.value == 2);

    arena_destroy(arena);
}

TEST_CASE("struct_literal_empty") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Empty struct literal
    ASTProgram const* prog = parse_source("Empty{}", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_STRUCT);
    REQUIRE(std::strncmp(expr->as.struct_lit.type_name, "Empty", 5) == 0);
    REQUIRE(expr->as.struct_lit.field_count == 0);

    arena_destroy(arena);
}

TEST_CASE("struct_literal_nested") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Nested struct literal
    ASTProgram const* prog = parse_source(
        "Rect{ origin: Point{ x: 0, y: 0 }, size: Size{ w: 10, h: 20 } }", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_STRUCT);
    REQUIRE(std::strncmp(expr->as.struct_lit.type_name, "Rect", 4) == 0);
    REQUIRE(expr->as.struct_lit.field_count == 2);

    // Check nested struct
    REQUIRE(expr->as.struct_lit.fields[0].value->type == EXPR_STRUCT);
    REQUIRE(std::strncmp(expr->as.struct_lit.fields[0].value->as.struct_lit.type_name, "Point", 5) == 0);

    arena_destroy(arena);
}

TEST_CASE("struct_literal_with_expressions") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Struct literal with expression values
    ASTProgram const* prog = parse_source("Vec{ x: a + b, y: c * 2 }", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_STRUCT);
    REQUIRE(expr->as.struct_lit.field_count == 2);

    // First field value is a binary expression
    REQUIRE(expr->as.struct_lit.fields[0].value->type == EXPR_BINARY);
    REQUIRE(expr->as.struct_lit.fields[0].value->as.binary.op == ast_token_kind(TOKEN_PLUS));

    // Second field value is a binary expression
    REQUIRE(expr->as.struct_lit.fields[1].value->type == EXPR_BINARY);
    REQUIRE(expr->as.struct_lit.fields[1].value->as.binary.op == ast_token_kind(TOKEN_STAR));

    arena_destroy(arena);
}

TEST_CASE("interpolated_string_simple") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Simple interpolation: "Hello, ${name}!"
    ASTProgram const* prog = parse_source("\"Hello, ${name}!\"", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_INTERPOLATED);
    REQUIRE(expr->as.interpolated.part_count == 3);

    // First part: "Hello, "
    REQUIRE(expr->as.interpolated.parts[0].is_literal);
    REQUIRE(std::strncmp(expr->as.interpolated.parts[0].as.string.value, "Hello, ", 7) == 0);

    // Second part: expression (name)
    REQUIRE(!expr->as.interpolated.parts[1].is_literal);
    REQUIRE(expr->as.interpolated.parts[1].as.expr->type == EXPR_IDENTIFIER);

    // Third part: "!"
    REQUIRE(expr->as.interpolated.parts[2].is_literal);
    REQUIRE(std::strncmp(expr->as.interpolated.parts[2].as.string.value, "!", 1) == 0);

    arena_destroy(arena);
}

TEST_CASE("interpolated_string_multiple") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Multiple interpolations: "${a} + ${b} = ${c}"
    ASTProgram const* prog = parse_source("\"${a} + ${b} = ${c}\"", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_INTERPOLATED);

    // Should have: expr(a), " + ", expr(b), " = ", expr(c)
    REQUIRE(expr->as.interpolated.part_count == 5);

    // First part: expression a
    REQUIRE(!expr->as.interpolated.parts[0].is_literal);
    REQUIRE(expr->as.interpolated.parts[0].as.expr->type == EXPR_IDENTIFIER);

    // Second part: " + "
    REQUIRE(expr->as.interpolated.parts[1].is_literal);

    arena_destroy(arena);
}

TEST_CASE("interpolated_string_expression") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Expression inside interpolation: "Result: ${a + b}"
    ASTProgram const* prog = parse_source("\"Result: ${a + b}\"", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_INTERPOLATED);
    REQUIRE(expr->as.interpolated.part_count == 2);

    // First part: "Result: "
    REQUIRE(expr->as.interpolated.parts[0].is_literal);

    // Second part: expression (a + b)
    REQUIRE(!expr->as.interpolated.parts[1].is_literal);
    REQUIRE(expr->as.interpolated.parts[1].as.expr->type == EXPR_BINARY);
    REQUIRE(expr->as.interpolated.parts[1].as.expr->as.binary.op == ast_token_kind(TOKEN_PLUS));

    arena_destroy(arena);
}

TEST_CASE("assignment") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("x = 42", arena, &had_error);
    REQUIRE(!had_error);
    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_ASSIGNMENT);
    REQUIRE(expr->as.assign.op == ast_token_kind(TOKEN_ASSIGN));

    arena_destroy(arena);
}

// ============================================================================
// Statement Tests
// ============================================================================

TEST_CASE("if_statement") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("if x { y }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_IF);
    REQUIRE(stmt->as.if_stmt.condition->type == EXPR_IDENTIFIER);
    REQUIRE(stmt->as.if_stmt.then_branch != nullptr);
    REQUIRE(stmt->as.if_stmt.else_branch == nullptr);

    arena_destroy(arena);
}

TEST_CASE("if_else_statement") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("if x { y } else { z }", arena, &had_error);
    REQUIRE(!had_error);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_IF);
    REQUIRE(stmt->as.if_stmt.else_branch != nullptr);

    arena_destroy(arena);
}

TEST_CASE("while_statement") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("while x { y }", arena, &had_error);
    REQUIRE(!had_error);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_WHILE);
    REQUIRE(stmt->as.while_stmt.condition->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("for_statement") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (let i = 0; i < 10; i = i + 1) { x }", arena, &had_error);
    REQUIRE(!had_error);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR);
    REQUIRE(stmt->as.for_stmt.init != nullptr);
    REQUIRE(stmt->as.for_stmt.condition != nullptr);
    REQUIRE(stmt->as.for_stmt.increment != nullptr);

    arena_destroy(arena);
}

TEST_CASE("block_statement") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("{ a; b; c }", arena, &had_error);
    REQUIRE(!had_error);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_BLOCK);
    REQUIRE(stmt->as.block.count == 3);

    arena_destroy(arena);
}

TEST_CASE("empty_statement") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Single empty statement (just a semicolon)
    ASTProgram const* prog = parse_source(";", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EMPTY);

    arena_destroy(arena);
}

TEST_CASE("multiple_empty_statements") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Multiple empty statements
    ASTProgram const* prog = parse_source(";;;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 3);

    REQUIRE(prog->statements[0]->type == STMT_EMPTY);
    REQUIRE(prog->statements[1]->type == STMT_EMPTY);
    REQUIRE(prog->statements[2]->type == STMT_EMPTY);

    arena_destroy(arena);
}

TEST_CASE("newline_as_terminator") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Statements separated by newlines (Go-style)
    ASTProgram const* prog = parse_source("let x = 1\nlet y = 2\nlet z = 3", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 3);

    arena_destroy(arena);
}

TEST_CASE("mixed_terminators") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Mix of semicolons and newlines
    ASTProgram const* prog = parse_source("let a = 1;\nlet b = 2\nlet c = 3;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 3);

    arena_destroy(arena);
}

TEST_CASE("expression_newline_terminator") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Expressions terminated by newlines
    ASTProgram const* prog = parse_source("x\ny\nz", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 3);

    arena_destroy(arena);
}

// ============================================================================
// Declaration Tests
// ============================================================================

TEST_CASE("let_declaration") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("let x = 42", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_VARIABLE);
    REQUIRE(std::strncmp(decl->as.var.name, "x", 1) == 0);
    REQUIRE(decl->as.var.is_mutable == false);
    REQUIRE(decl->as.var.initializer != nullptr);

    arena_destroy(arena);
}

TEST_CASE("mut_declaration") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("mut y = 0", arena, &had_error);
    REQUIRE(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_VARIABLE);
    REQUIRE(decl->as.var.is_mutable == true);

    arena_destroy(arena);
}

TEST_CASE("function_declaration") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("func add(a: int, b: int) { return a + b }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(std::strncmp(decl->as.func.name, "add", 3) == 0);
    REQUIRE(decl->as.func.param_count == 2);
    REQUIRE(decl->as.func.body != nullptr);

    arena_destroy(arena);
}

TEST_CASE("function_with_type_annotations") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("func add(a: int, b: int) -> int { return a + b }", arena, &had_error);
    REQUIRE(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->as.func.return_type != nullptr);
    REQUIRE(std::strncmp(decl->as.func.return_type, "int", 3) == 0);

    arena_destroy(arena);
}

TEST_CASE("variadic_function") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("func printf(fmt: string, args: any...) { }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(std::strncmp(decl->as.func.name, "printf", 6) == 0);
    REQUIRE(decl->as.func.param_count == 2);
    REQUIRE(decl->as.func.is_variadic == true);

    // Check first param is not variadic
    REQUIRE(decl->as.func.params[0].is_variadic == false);
    REQUIRE(std::strncmp(decl->as.func.params[0].name, "fmt", 3) == 0);

    // Check second param is variadic
    REQUIRE(decl->as.func.params[1].is_variadic == true);
    REQUIRE(std::strncmp(decl->as.func.params[1].name, "args", 4) == 0);

    arena_destroy(arena);
}

TEST_CASE("variadic_function_only_variadic") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Test variadic function with only variadic parameter
    ASTProgram const* prog = parse_source("func varargs(items: any...) { }", arena, &had_error);
    REQUIRE(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->as.func.param_count == 1);
    REQUIRE(decl->as.func.is_variadic == true);
    REQUIRE(decl->as.func.params[0].is_variadic == true);
    REQUIRE(std::strncmp(decl->as.func.params[0].name, "items", 5) == 0);

    arena_destroy(arena);
}

TEST_CASE("variadic_function_with_type") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Test variadic parameter with type annotation
    ASTProgram const* prog =
        parse_source("func sum(nums: int...) -> int { return 0 }", arena, &had_error);
    REQUIRE(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->as.func.is_variadic == true);
    REQUIRE(decl->as.func.params[0].is_variadic == true);
    REQUIRE(std::strncmp(decl->as.func.params[0].type_name, "int", 3) == 0);

    arena_destroy(arena);
}

TEST_CASE("variadic_function_error_not_last") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Variadic parameter must be last - this should error
    parse_source("func bad(args: any..., x: int) { }", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

// ============================================================================
// Lambda/Arrow Function Tests
// ============================================================================

TEST_CASE("lambda_no_params") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with no parameters: () => 42
    ASTProgram const* prog = parse_source("() => 42", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.param_count == 0);
    REQUIRE(expr->as.lambda.is_expression == true);
    REQUIRE(expr->as.lambda.body_expr != nullptr);
    REQUIRE(expr->as.lambda.body_expr->type == EXPR_INTEGER);

    arena_destroy(arena);
}

TEST_CASE("lambda_single_param") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with single parameter: (x) => x + 1
    ASTProgram const* prog = parse_source("(x) => x + 1", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.param_count == 1);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].name, "x", 1) == 0);
    REQUIRE(expr->as.lambda.is_expression == true);

    arena_destroy(arena);
}

TEST_CASE("lambda_block_body") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with block body: () => { return 42 }
    ASTProgram const* prog = parse_source("() => { return 42 }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.is_expression == false);
    REQUIRE(expr->as.lambda.body_block != nullptr);

    arena_destroy(arena);
}

TEST_CASE("lambda_in_expression") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda assigned to variable
    ASTProgram const* prog = parse_source("let f = (x) => x * 2", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_VARIABLE);
    REQUIRE(decl->as.var.initializer != nullptr);
    REQUIRE(decl->as.var.initializer->type == EXPR_LAMBDA);

    arena_destroy(arena);
}

TEST_CASE("grouping_not_lambda") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Regular grouping expression (not followed by =>)
    ASTProgram const* prog = parse_source("(a + b) * c", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_BINARY);  // Should be * binary expression
    REQUIRE(expr->as.binary.left->type == EXPR_GROUPING);  // Left is grouping

    arena_destroy(arena);
}

TEST_CASE("legacy_lambda_arrow_is_rejected") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // `->` is reserved for return and function-type arrows. Lambda expressions
    // use the canonical `=>` spelling.
    parse_source("let f = () -> 42", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);

    arena = arena_create(4096);
    LLStarParser* parser = llstar_parser_create("int[]", arena);
    REQUIRE(llstar_parse_rule(parser, RULE_TYPE) == nullptr);
    REQUIRE(llstar_has_errors(parser));
    arena_destroy(arena);
}

TEST_CASE("lambda_multi_params") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with multiple parameters: (x, y) => x + y
    ASTProgram const* prog = parse_source("(x, y) => x + y", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.param_count == 2);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].name, "x", 1) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[1].name, "y", 1) == 0);
    REQUIRE(expr->as.lambda.is_expression == true);

    arena_destroy(arena);
}

TEST_CASE("lambda_three_params") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with three parameters
    ASTProgram const* prog = parse_source("(a, b, c) => a + b + c", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.param_count == 3);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].name, "a", 1) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[1].name, "b", 1) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[2].name, "c", 1) == 0);

    arena_destroy(arena);
}

TEST_CASE("lambda_typed_params") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with type-annotated parameters: (x: i32) => x + 1
    ASTProgram const* prog = parse_source("(x: i32) => x + 1", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.param_count == 1);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].name, "x", 1) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].type_name, "i32", 3) == 0);

    arena_destroy(arena);
}

TEST_CASE("lambda_multi_typed_params") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with multiple type-annotated parameters
    ASTProgram const* prog = parse_source("(x: i32, y: i32) => x + y", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.param_count == 2);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].name, "x", 1) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].type_name, "i32", 3) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[1].name, "y", 1) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[1].type_name, "i32", 3) == 0);

    arena_destroy(arena);
}

TEST_CASE("lambda_mixed_typed_untyped") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with mixed typed and untyped parameters
    ASTProgram const* prog = parse_source("(x: i32, y) => x + y", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.param_count == 2);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].name, "x", 1) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[0].type_name, "i32", 3) == 0);
    REQUIRE(std::strncmp(expr->as.lambda.params[1].name, "y", 1) == 0);
    REQUIRE(expr->as.lambda.params[1].type_name == nullptr);  // No type

    arena_destroy(arena);
}

TEST_CASE("lambda_multi_params_block_body") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Lambda with multiple parameters and block body
    ASTProgram const* prog = parse_source("(x, y) => { return x * y }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_LAMBDA);
    REQUIRE(expr->as.lambda.param_count == 2);
    REQUIRE(expr->as.lambda.is_expression == false);
    REQUIRE(expr->as.lambda.body_block != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Operator Overloading Tests
// ============================================================================

TEST_CASE("operator_overload_plus") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Binary operator overload: func operator+(other: Point) -> Point { return self; }
    ASTProgram const* prog =
        parse_source("func operator+(other: Point) -> Point { return self; }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->as.func.is_operator);
    REQUIRE(decl->as.func.operator_token == ast_token_kind(TOKEN_PLUS));
    REQUIRE(decl->as.func.param_count == 1);
    REQUIRE(std::strncmp(decl->as.func.params[0].name, "other", 5) == 0);
    REQUIRE(std::strncmp(decl->as.func.return_type, "Point", 5) == 0);

    arena_destroy(arena);
}

TEST_CASE("operator_overload_minus_unary") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Unary operator overload: func operator-() -> int { return 0; }
    ASTProgram const* prog =
        parse_source("func operator-() -> int { return 0; }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->as.func.is_operator);
    REQUIRE(decl->as.func.operator_token == ast_token_kind(TOKEN_MINUS));
    REQUIRE(decl->as.func.param_count == 0);  // Unary, no params

    arena_destroy(arena);
}

TEST_CASE("operator_overload_comparison") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Comparison operator: func operator==(other: Point) -> bool { return true; }
    ASTProgram const* prog =
        parse_source("func operator==(other: Point) -> bool { return true; }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->as.func.is_operator);
    REQUIRE(decl->as.func.operator_token == ast_token_kind(TOKEN_EQUAL));
    REQUIRE(decl->as.func.param_count == 1);

    arena_destroy(arena);
}

TEST_CASE("operator_overload_index") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Index operator: func operator[](index: int) -> int { return 0; }
    ASTProgram const* prog =
        parse_source("func operator[](index: int) -> int { return 0; }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->as.func.is_operator);
    REQUIRE(decl->as.func.operator_token == ast_token_kind(TOKEN_LBRACKET));
    REQUIRE(std::strncmp(decl->as.func.name, "[]", 2) == 0);  // Index operator name

    arena_destroy(arena);
}

TEST_CASE("operator_overload_bitwise") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Bitwise operators
    ASTProgram const* prog =
        parse_source("func operator&(other: Mask) -> Mask { return self; }", arena, &had_error);
    REQUIRE(!had_error);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->as.func.is_operator);
    REQUIRE(decl->as.func.operator_token == ast_token_kind(TOKEN_BIT_AND));

    arena_destroy(arena);
}

TEST_CASE("operator_overload_error_invalid") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Invalid operator (semicolon is not overloadable)
    parse_source("func operator;() { }", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

// ============================================================================
// Destructuring Tests
// ============================================================================

TEST_CASE("destruct_array_simple") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Simple array destructuring: let [a, b, c] = arr;
    ASTProgram const* prog = parse_source("let [a, b, c] = arr", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_DESTRUCTURE);
    REQUIRE(!decl->as.destruct.is_mutable);
    REQUIRE(decl->as.destruct.pattern->kind == PATTERN_ARRAY);
    REQUIRE(decl->as.destruct.pattern->as.array.element_count == 3);

    // Check elements
    REQUIRE(std::strncmp(decl->as.destruct.pattern->as.array.elements[0]->as.identifier.name, "a", 1) == 0);
    REQUIRE(std::strncmp(decl->as.destruct.pattern->as.array.elements[1]->as.identifier.name, "b", 1) == 0);
    REQUIRE(std::strncmp(decl->as.destruct.pattern->as.array.elements[2]->as.identifier.name, "c", 1) == 0);

    // Check initializer
    REQUIRE(decl->as.destruct.initializer->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("destruct_array_with_rest") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Array with rest: let [first, ...rest] = arr;
    ASTProgram const* prog = parse_source("let [first, ...rest] = arr", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->as.destruct.pattern->as.array.element_count == 1);
    REQUIRE(decl->as.destruct.pattern->as.array.rest != nullptr);
    REQUIRE(std::strncmp(decl->as.destruct.pattern->as.array.rest->as.identifier.name, "rest", 4) == 0);

    arena_destroy(arena);
}

TEST_CASE("destruct_array_with_skip") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Array with skip: let [x, _, z] = arr;
    ASTProgram const* prog = parse_source("let [x, _, z] = arr", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->as.destruct.pattern->as.array.element_count == 3);
    REQUIRE(decl->as.destruct.pattern->as.array.elements[0]->kind == PATTERN_IDENTIFIER);
    REQUIRE(decl->as.destruct.pattern->as.array.elements[1]->kind == PATTERN_WILDCARD);
    REQUIRE(decl->as.destruct.pattern->as.array.elements[2]->kind == PATTERN_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("destruct_struct_simple") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Simple struct destructuring: let {x, y} = point;
    ASTProgram const* prog = parse_source("let {x, y} = point", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_DESTRUCTURE);
    REQUIRE(decl->as.destruct.pattern->kind == PATTERN_STRUCT);
    REQUIRE(decl->as.destruct.pattern->as.struct_pattern.field_count == 2);

    REQUIRE(std::strncmp(decl->as.destruct.pattern->as.struct_pattern.fields[0].name, "x", 1) == 0);
    REQUIRE(std::strncmp(decl->as.destruct.pattern->as.struct_pattern.fields[1].name, "y", 1) == 0);

    arena_destroy(arena);
}

TEST_CASE("destruct_struct_with_alias") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Struct with alias: let {x: newX, y: newY} = point;
    ASTProgram const* prog = parse_source("let {x: newX, y: newY} = point", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->as.destruct.pattern->as.struct_pattern.field_count == 2);

    // First element: x renamed to newX
    ASTPatternField const* field = &decl->as.destruct.pattern->as.struct_pattern.fields[0];
    REQUIRE(std::strncmp(field->name, "x", 1) == 0);
    REQUIRE(field->pattern->kind == PATTERN_IDENTIFIER);
    REQUIRE(std::strncmp(field->pattern->as.identifier.name, "newX", 4) == 0);

    arena_destroy(arena);
}

TEST_CASE("destruct_mutable") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Mutable destructuring: mut [a, b] = arr;
    ASTProgram const* prog = parse_source("mut [a, b] = arr", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_DESTRUCTURE);
    REQUIRE(decl->as.destruct.is_mutable);

    arena_destroy(arena);
}

TEST_CASE("destruct_array_nested") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Nested array: let [a, [b, c], d] = arr;
    ASTProgram const* prog = parse_source("let [a, [b, c], d] = arr", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->as.destruct.pattern->as.array.element_count == 3);

    // First and third are identifiers
    REQUIRE(std::strncmp(decl->as.destruct.pattern->as.array.elements[0]->as.identifier.name, "a", 1) == 0);
    REQUIRE(std::strncmp(decl->as.destruct.pattern->as.array.elements[2]->as.identifier.name, "d", 1) == 0);

    // Second is nested pattern
    ASTPattern const* nested = decl->as.destruct.pattern->as.array.elements[1];
    REQUIRE(nested != nullptr);
    REQUIRE(nested->kind == PATTERN_ARRAY);
    REQUIRE(nested->as.array.element_count == 2);

    arena_destroy(arena);
}

TEST_CASE("destruct_error_no_initializer") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Destructuring requires initializer
    parse_source("let [a, b]", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("destruct_error_rest_not_last") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Rest must be last
    parse_source("let [...rest, x] = arr", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

// ============================================================================
// Error Tests
// ============================================================================

TEST_CASE("error_missing_paren") {
    Arena* arena = arena_create(4096);
    bool had_error;

    parse_source("(1 + 2", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("error_recovery") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Parser should recover and parse second statement
    ASTProgram const* prog = parse_source("let x = ; let y = 42", arena, &had_error);
    REQUIRE(had_error);
    REQUIRE(prog != nullptr);
    // Should have recovered and parsed let y = 42
    REQUIRE(prog->decl_count >= 1);

    arena_destroy(arena);
}

TEST_CASE("error_recovery_missing_brace") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Missing closing brace - should recover at next statement
    ASTProgram const* prog = parse_source("if true { let x = 1\nlet y = 2", arena, &had_error);
    REQUIRE(had_error);
    REQUIRE(prog != nullptr);

    arena_destroy(arena);
}

TEST_CASE("error_recovery_bad_expression") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Invalid operator sequence - should recover
    ASTProgram const* prog = parse_source("let a = 1 + +\nlet b = 2", arena, &had_error);
    REQUIRE(had_error);
    REQUIRE(prog != nullptr);
    // Should have recovered at 'let b'
    REQUIRE(prog->decl_count >= 1);

    arena_destroy(arena);
}

TEST_CASE("error_recovery_multiple_errors") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Multiple syntax errors - parser should find multiple
    ASTProgram const* prog = parse_source("let x =\nlet y =\nlet z = 42", arena, &had_error);
    REQUIRE(had_error);
    REQUIRE(prog != nullptr);
    // Should have parsed at least the valid declaration
    REQUIRE(prog->decl_count >= 1);

    arena_destroy(arena);
}

TEST_CASE("error_recovery_function") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Bad function syntax - should recover for next declaration
    ASTProgram const* prog = parse_source("func {\nfunc foo() { return 1 }", arena, &had_error);
    REQUIRE(had_error);
    REQUIRE(prog != nullptr);

    arena_destroy(arena);
}

TEST_CASE("error_break_outside_loop") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // break outside loop should error
    parse_source("break", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("error_continue_outside_loop") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // continue outside loop should error
    parse_source("continue", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("error_return_outside_function") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // return outside function should error
    parse_source("return 42", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("error_missing_semicolon_recovery") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Missing semicolon but newline acts as terminator - should parse OK
    ASTProgram const* prog = parse_source("let x = 1\nlet y = 2", arena, &had_error);
    REQUIRE(!had_error);  // Newline acts as terminator
    REQUIRE(prog != nullptr);
    REQUIRE(prog->decl_count == 2);

    arena_destroy(arena);
}

TEST_CASE("error_unclosed_string") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Unclosed string should error
    parse_source("let s = \"hello", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("error_unexpected_token") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Unexpected token at statement position
    parse_source(") + 1", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("error_recovery_for_loop") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Malformed for loop - should recover
    ASTProgram const* prog = parse_source("for in { }\nlet x = 1", arena, &had_error);
    REQUIRE(had_error);
    REQUIRE(prog != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Macro and Comptime Tests
// ============================================================================

TEST_CASE("macro_declaration_simple") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Note: 'return' is only valid in functions, so we use a simple expression
    ASTProgram const* prog = parse_source("macro foo() { 1 }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_MACRO);
    REQUIRE(std::strncmp(decl->as.macro.name, "foo", 3) == 0);
    REQUIRE(decl->as.macro.param_count == 0);

    arena_destroy(arena);
}

TEST_CASE("macro_declaration_with_params") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("macro bar(x, y) { x + y }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->decl_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_MACRO);
    REQUIRE(std::strncmp(decl->as.macro.name, "bar", 3) == 0);
    REQUIRE(decl->as.macro.param_count == 2);
    REQUIRE(std::strncmp(decl->as.macro.params[0].name, "x", 1) == 0);
    REQUIRE(std::strncmp(decl->as.macro.params[1].name, "y", 1) == 0);

    arena_destroy(arena);
}

TEST_CASE("macro_call_expression") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("@foo()", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_MACRO_CALL);
    REQUIRE(std::strncmp(expr->as.macro_call.name, "foo", 3) == 0);
    REQUIRE(expr->as.macro_call.arg_count == 0);

    arena_destroy(arena);
}

TEST_CASE("macro_call_with_args") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("@bar(1, 2, 3)", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_MACRO_CALL);
    REQUIRE(std::strncmp(expr->as.macro_call.name, "bar", 3) == 0);
    REQUIRE(expr->as.macro_call.arg_count == 3);

    REQUIRE(expr->as.macro_call.args[0]->type == EXPR_INTEGER);
    REQUIRE(expr->as.macro_call.args[0]->as.integer_lit.value == 1);
    REQUIRE(expr->as.macro_call.args[1]->as.integer_lit.value == 2);
    REQUIRE(expr->as.macro_call.args[2]->as.integer_lit.value == 3);

    arena_destroy(arena);
}

TEST_CASE("macro_call_without_parens") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Macro call without parentheses should parse as name only
    ASTProgram const* prog = parse_source("@baz", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_MACRO_CALL);
    REQUIRE(std::strncmp(expr->as.macro_call.name, "baz", 3) == 0);
    REQUIRE(expr->as.macro_call.arg_count == 0);

    arena_destroy(arena);
}

TEST_CASE("comptime_expression") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // comptime as an expression - wraps the expression
    ASTProgram const* prog = parse_source("comptime 1 + 2", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_EXPRESSION);

    ASTExpr const* expr = stmt->as.expression.expr;
    REQUIRE(expr->type == EXPR_COMPTIME);
    REQUIRE(!expr->as.comptime.is_block);
    REQUIRE(expr->as.comptime.expr != nullptr);
    REQUIRE(expr->as.comptime.expr->type == EXPR_BINARY);

    arena_destroy(arena);
}

TEST_CASE("comptime_block") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // comptime { ... } is parsed as a statement, not an expression
    ASTProgram const* prog = parse_source("comptime { let x = 1 }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    // comptime { ... } is parsed as a comptime statement
    REQUIRE(stmt->type == STMT_COMPTIME);
    REQUIRE(stmt->as.comptime.body != nullptr);
    REQUIRE(stmt->as.comptime.body->type == STMT_BLOCK);

    arena_destroy(arena);
}

TEST_CASE("comptime_statement") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("comptime { let x = 1 + 2 }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    // comptime { ... } as a statement
    REQUIRE(stmt->type == STMT_COMPTIME);
    REQUIRE(stmt->as.comptime.body != nullptr);

    arena_destroy(arena);
}

TEST_CASE("macro_and_comptime_combined") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source =
        "macro debug(x) { x }\n"
        "@debug(42)";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->decl_count == 1);
    REQUIRE(prog->stmt_count == 1);

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE(decl->type == DECL_MACRO);
    REQUIRE(std::strncmp(decl->as.macro.name, "debug", 5) == 0);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    REQUIRE(expr->type == EXPR_MACRO_CALL);
    REQUIRE(std::strncmp(expr->as.macro_call.name, "debug", 5) == 0);

    arena_destroy(arena);
}

TEST_CASE("macro_error_missing_name") {
    Arena* arena = arena_create(4096);
    bool had_error;

    parse_source("macro () {}", arena, &had_error);
    REQUIRE(had_error);

    arena_destroy(arena);
}

TEST_CASE("comptime_error_missing_block") {
    Arena* arena = arena_create(4096);
    bool had_error;

    // comptime with just an expression should work fine
    (void)parse_source("comptime 42", arena, &had_error);
    REQUIRE(!had_error);

    arena_destroy(arena);
}

static void validate_tuple_match_pattern(ASTExpr const* match) {
    ASTPattern const* tuple = match->as.match.arms[0].pattern;
    REQUIRE(tuple->kind == PATTERN_TUPLE);
    REQUIRE(tuple->as.array.element_count == 2);
}

static void validate_grouped_match_pattern(ASTExpr const* match) {
    ASTPattern const* grouped = match->as.match.arms[1].pattern;
    REQUIRE(grouped->kind == PATTERN_IDENTIFIER);
    REQUIRE(std::strncmp(grouped->as.identifier.name, "single", grouped->as.identifier.name_length) == 0);
}

static void validate_variant_match_pattern(ASTExpr const* match) {
    ASTPattern const* variant = match->as.match.arms[2].pattern;
    REQUIRE(variant->kind == PATTERN_VARIANT);
    REQUIRE(variant->as.variant.inner != nullptr);
    REQUIRE(variant->as.variant.inner->kind == PATTERN_TUPLE);
    REQUIRE(variant->as.variant.inner->as.array.element_count == 2);
}

TEST_CASE("match_pattern_tuple_and_grouping_shape") {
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
    REQUIRE(!had_error);
    REQUIRE(program != nullptr);
    REQUIRE(program->stmt_count == 1);
    ASTExpr const* match = program->statements[0]->as.expression.expr;
    REQUIRE(match->type == EXPR_MATCH);
    REQUIRE(match->as.match.arm_count == 4);

    validate_tuple_match_pattern(match);
    validate_grouped_match_pattern(match);
    validate_variant_match_pattern(match);

    arena_destroy(arena);
}

TEST_CASE("macro_multiple_declarations") {
    Arena* arena = arena_create(4096);
    bool had_error;

    const char* source =
        "macro foo() { 1 }\n"
        "macro bar(x) { x }\n"
        "macro baz(a, b) { a + b }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->decl_count == 3);

    REQUIRE(prog->declarations[0]->type == DECL_MACRO);
    REQUIRE(std::strncmp(prog->declarations[0]->as.macro.name, "foo", 3) == 0);

    REQUIRE(prog->declarations[1]->type == DECL_MACRO);
    REQUIRE(std::strncmp(prog->declarations[1]->as.macro.name, "bar", 3) == 0);

    REQUIRE(prog->declarations[2]->type == DECL_MACRO);
    REQUIRE(std::strncmp(prog->declarations[2]->as.macro.name, "baz", 3) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Complex Program Tests
// ============================================================================

TEST_CASE("complex_program") {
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
    REQUIRE(!had_error);
    REQUIRE(prog->decl_count == 2);  // fibonacci function + result variable

    ASTDecl const* func = prog->declarations[0];
    REQUIRE(func->type == DECL_FUNCTION);
    REQUIRE(std::strncmp(func->as.func.name, "fibonacci", 9) == 0);

    arena_destroy(arena);
}

#include "vj/ast.hpp"
