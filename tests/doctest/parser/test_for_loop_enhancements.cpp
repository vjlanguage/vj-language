/**
 * @file test_for_loop_enhancements.cpp
 * @brief Tests for for loop enhancements (destructuring, ranges, etc.)
 */

#include "doctest/doctest.h"

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>
#include <cassert>

#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/token.hpp"
extern "C" {
#include "parser/llstar_test_helpers.h"
}

using enum ASTPatternKind;

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

// Test C-style for loop
TEST_CASE("c_style_for_loop") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (mut i = 0; i < 10; i++) { println(i); }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);
    REQUIRE(prog->stmt_count == 1);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR);
    REQUIRE(stmt->as.for_stmt.init != nullptr);
    REQUIRE(stmt->as.for_stmt.condition != nullptr);
    REQUIRE(stmt->as.for_stmt.increment != nullptr);
    REQUIRE(stmt->as.for_stmt.body != nullptr);

    arena_destroy(arena);
}

// Test C-style for loop without init
TEST_CASE("c_style_for_no_init") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for (; i < 10; i++) { println(i); }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR);
    REQUIRE(stmt->as.for_stmt.init == nullptr);
    REQUIRE(stmt->as.for_stmt.condition != nullptr);
    REQUIRE(stmt->as.for_stmt.increment != nullptr);

    arena_destroy(arena);
}

// Test C-style for loop without condition
TEST_CASE("c_style_for_no_condition") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (mut i = 0; ; i++) { if (i > 10) { break; } }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR);
    REQUIRE(stmt->as.for_stmt.init != nullptr);
    REQUIRE(stmt->as.for_stmt.condition == nullptr);
    REQUIRE(stmt->as.for_stmt.increment != nullptr);

    arena_destroy(arena);
}

// Test C-style for loop without increment
TEST_CASE("c_style_for_no_increment") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (mut i = 0; i < 10; ) { println(i); i++; }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR);
    REQUIRE(stmt->as.for_stmt.init != nullptr);
    REQUIRE(stmt->as.for_stmt.condition != nullptr);
    REQUIRE(stmt->as.for_stmt.increment == nullptr);

    arena_destroy(arena);
}

// Test simple for-in loop
TEST_CASE("simple_for_in") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for x in items { println(x); }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.pattern != nullptr);
    REQUIRE(stmt->as.for_in.pattern->kind == PATTERN_IDENTIFIER);
    REQUIRE(std::strncmp(stmt->as.for_in.pattern->as.identifier.name, "x", 1) == 0);
    REQUIRE(stmt->as.for_in.iterable != nullptr);
    REQUIRE(stmt->as.for_in.range_end == nullptr);

    arena_destroy(arena);
}

// Test range-based for loop (exclusive)
TEST_CASE("range_for_exclusive") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for i in 0..10 { println(i); }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.pattern->kind == PATTERN_IDENTIFIER);
    REQUIRE(std::strncmp(stmt->as.for_in.pattern->as.identifier.name, "i", 1) == 0);
    REQUIRE(stmt->as.for_in.iterable != nullptr);
    REQUIRE(stmt->as.for_in.range_end != nullptr);
    REQUIRE(stmt->as.for_in.range_inclusive == false);

    arena_destroy(arena);
}

// Test range-based for loop (inclusive)
TEST_CASE("range_for_inclusive") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for i in 0..=10 { println(i); }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.pattern->kind == PATTERN_IDENTIFIER);
    REQUIRE(std::strncmp(stmt->as.for_in.pattern->as.identifier.name, "i", 1) == 0);
    REQUIRE(stmt->as.for_in.iterable != nullptr);
    REQUIRE(stmt->as.for_in.range_end != nullptr);
    REQUIRE(stmt->as.for_in.range_inclusive == true);

    arena_destroy(arena);
}

// Test for-in with tuple destructuring
TEST_CASE("for_in_tuple_destructuring") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (key, value) in map { println(key); }", arena, &had_error);
    if (had_error) {
        fprintf(stderr, "Parse error for tuple destructuring test\n");
    }
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.pattern != nullptr);
    REQUIRE(stmt->as.for_in.pattern->kind == PATTERN_TUPLE);
    REQUIRE(stmt->as.for_in.pattern->as.array.element_count == 2);
    REQUIRE(std::strncmp(stmt->as.for_in.pattern->as.array.elements[0]->as.identifier.name, "key", 3) == 0);
    REQUIRE(std::strncmp(stmt->as.for_in.pattern->as.array.elements[1]->as.identifier.name, "value", 5) == 0);
    REQUIRE(stmt->as.for_in.iterable != nullptr);

    arena_destroy(arena);
}

// Test for-in with array destructuring
TEST_CASE("for_in_array_destructuring") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for [a, b, c] in items { println(a); }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.pattern != nullptr);
    REQUIRE(stmt->as.for_in.pattern->kind == PATTERN_ARRAY);
    REQUIRE(stmt->as.for_in.pattern->as.array.element_count == 3);
    REQUIRE(std::strncmp(stmt->as.for_in.pattern->as.array.elements[0]->as.identifier.name, "a", 1) == 0);
    REQUIRE(std::strncmp(stmt->as.for_in.pattern->as.array.elements[1]->as.identifier.name, "b", 1) == 0);
    REQUIRE(std::strncmp(stmt->as.for_in.pattern->as.array.elements[2]->as.identifier.name, "c", 1) == 0);

    arena_destroy(arena);
}

// Test for-in with single element tuple
TEST_CASE("for_in_single_tuple") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for (x) in items { println(x); }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.pattern != nullptr);
    REQUIRE(stmt->as.for_in.pattern->kind == PATTERN_IDENTIFIER);

    arena_destroy(arena);
}

// Test nested for loops
TEST_CASE("nested_for_loops") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for i in 0..10 { for j in 0..5 { println(i); } }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.body != nullptr);
    REQUIRE(stmt->as.for_in.body->type == STMT_BLOCK);

    // Check inner loop (first statement in block)
    ASTStmt const* inner = stmt->as.for_in.body->as.block.statements[0];
    REQUIRE(inner->type == STMT_FOR_IN);

    arena_destroy(arena);
}

// Test for loop with break
TEST_CASE("for_with_break") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for i in 0..10 { if (i > 5) { break; } }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.body != nullptr);

    arena_destroy(arena);
}

// Test for loop with continue
TEST_CASE("for_with_continue") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for i in 0..10 { if (i == 5) { continue; } println(i); }", arena,
                     &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR_IN);
    REQUIRE(stmt->as.for_in.body != nullptr);

    arena_destroy(arena);
}

// Test C-style for with mutable variable
TEST_CASE("c_style_for_mutable") {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (mut i = 0; i < 10; i++) { println(i); }", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = prog->statements[0];
    REQUIRE(stmt->type == STMT_FOR);
    REQUIRE(stmt->as.for_stmt.init != nullptr);
    REQUIRE(stmt->as.for_stmt.init->type == STMT_DECL);
    REQUIRE(stmt->as.for_stmt.init->as.decl_stmt.decl != nullptr);
    REQUIRE(stmt->as.for_stmt.init->as.decl_stmt.decl->type == DECL_VARIABLE);
    REQUIRE(std::strncmp(stmt->as.for_stmt.init->as.decl_stmt.decl->as.var.name, "i", 1) == 0);
    REQUIRE(stmt->as.for_stmt.init->as.decl_stmt.decl->as.var.is_mutable);
    REQUIRE(stmt->as.for_stmt.init->as.decl_stmt.decl->as.var.initializer != nullptr);

    arena_destroy(arena);
}

#include "vj/ast.hpp"
