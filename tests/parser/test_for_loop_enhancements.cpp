/**
 * @file test_for_loop_enhancements.cpp
 * @brief Tests for for loop enhancements (destructuring, ranges, etc.)
 */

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
#include "llstar_test_helpers.h"
}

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
    if (!(cond)) { \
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
    return test_parse_program_llstar(source, arena, had_error);
}

// Test C-style for loop
TEST(c_style_for_loop) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (mut i = 0; i < 10; i++) { println(i); }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR);
    ASSERT_NE(stmt->as.for_stmt.init, nullptr);
    ASSERT_NE(stmt->as.for_stmt.condition, nullptr);
    ASSERT_NE(stmt->as.for_stmt.increment, nullptr);
    ASSERT_NE(stmt->as.for_stmt.body, nullptr);

    arena_destroy(arena);
}

// Test C-style for loop without init
TEST(c_style_for_no_init) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for (; i < 10; i++) { println(i); }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR);
    ASSERT_EQ(stmt->as.for_stmt.init, nullptr);
    ASSERT_NE(stmt->as.for_stmt.condition, nullptr);
    ASSERT_NE(stmt->as.for_stmt.increment, nullptr);

    arena_destroy(arena);
}

// Test C-style for loop without condition
TEST(c_style_for_no_condition) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (mut i = 0; ; i++) { if (i > 10) { break; } }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR);
    ASSERT_NE(stmt->as.for_stmt.init, nullptr);
    ASSERT_EQ(stmt->as.for_stmt.condition, nullptr);
    ASSERT_NE(stmt->as.for_stmt.increment, nullptr);

    arena_destroy(arena);
}

// Test C-style for loop without increment
TEST(c_style_for_no_increment) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (mut i = 0; i < 10; ) { println(i); i++; }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR);
    ASSERT_NE(stmt->as.for_stmt.init, nullptr);
    ASSERT_NE(stmt->as.for_stmt.condition, nullptr);
    ASSERT_EQ(stmt->as.for_stmt.increment, nullptr);

    arena_destroy(arena);
}

// Test simple for-in loop
TEST(simple_for_in) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for x in items { println(x); }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_NE(stmt->as.for_in.pattern, nullptr);
    ASSERT_EQ(stmt->as.for_in.pattern->kind, PATTERN_IDENTIFIER);
    ASSERT_STR_EQ(stmt->as.for_in.pattern->as.identifier.name, "x", 1);
    ASSERT_NE(stmt->as.for_in.iterable, nullptr);
    ASSERT_EQ(stmt->as.for_in.range_end, nullptr);

    arena_destroy(arena);
}

// Test range-based for loop (exclusive)
TEST(range_for_exclusive) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for i in 0..10 { println(i); }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_EQ(stmt->as.for_in.pattern->kind, PATTERN_IDENTIFIER);
    ASSERT_STR_EQ(stmt->as.for_in.pattern->as.identifier.name, "i", 1);
    ASSERT_NE(stmt->as.for_in.iterable, nullptr);
    ASSERT_NE(stmt->as.for_in.range_end, nullptr);
    ASSERT_EQ(stmt->as.for_in.range_inclusive, false);

    arena_destroy(arena);
}

// Test range-based for loop (inclusive)
TEST(range_for_inclusive) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for i in 0..=10 { println(i); }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_EQ(stmt->as.for_in.pattern->kind, PATTERN_IDENTIFIER);
    ASSERT_STR_EQ(stmt->as.for_in.pattern->as.identifier.name, "i", 1);
    ASSERT_NE(stmt->as.for_in.iterable, nullptr);
    ASSERT_NE(stmt->as.for_in.range_end, nullptr);
    ASSERT_EQ(stmt->as.for_in.range_inclusive, true);

    arena_destroy(arena);
}

// Test for-in with tuple destructuring
TEST(for_in_tuple_destructuring) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (key, value) in map { println(key); }", arena, &had_error);
    if (had_error) {
        fprintf(stderr, "Parse error for tuple destructuring test\n");
    }
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_NE(stmt->as.for_in.pattern, nullptr);
    ASSERT_EQ(stmt->as.for_in.pattern->kind, PATTERN_TUPLE);
    ASSERT_EQ(stmt->as.for_in.pattern->as.array.element_count, 2);
    ASSERT_STR_EQ(stmt->as.for_in.pattern->as.array.elements[0]->as.identifier.name, "key", 3);
    ASSERT_STR_EQ(stmt->as.for_in.pattern->as.array.elements[1]->as.identifier.name, "value", 5);
    ASSERT_NE(stmt->as.for_in.iterable, nullptr);

    arena_destroy(arena);
}

// Test for-in with array destructuring
TEST(for_in_array_destructuring) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for [a, b, c] in items { println(a); }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_NE(stmt->as.for_in.pattern, nullptr);
    ASSERT_EQ(stmt->as.for_in.pattern->kind, PATTERN_ARRAY);
    ASSERT_EQ(stmt->as.for_in.pattern->as.array.element_count, 3);
    ASSERT_STR_EQ(stmt->as.for_in.pattern->as.array.elements[0]->as.identifier.name, "a", 1);
    ASSERT_STR_EQ(stmt->as.for_in.pattern->as.array.elements[1]->as.identifier.name, "b", 1);
    ASSERT_STR_EQ(stmt->as.for_in.pattern->as.array.elements[2]->as.identifier.name, "c", 1);

    arena_destroy(arena);
}

// Test for-in with single element tuple
TEST(for_in_single_tuple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog = parse_source("for (x) in items { println(x); }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_NE(stmt->as.for_in.pattern, nullptr);
    ASSERT_EQ(stmt->as.for_in.pattern->kind, PATTERN_IDENTIFIER);

    arena_destroy(arena);
}

// Test nested for loops
TEST(nested_for_loops) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for i in 0..10 { for j in 0..5 { println(i); } }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_NE(stmt->as.for_in.body, nullptr);
    ASSERT_EQ(stmt->as.for_in.body->type, STMT_BLOCK);

    // Check inner loop (first statement in block)
    ASTStmt const* inner = stmt->as.for_in.body->as.block.statements[0];
    ASSERT_EQ(inner->type, STMT_FOR_IN);

    arena_destroy(arena);
}

// Test for loop with break
TEST(for_with_break) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for i in 0..10 { if (i > 5) { break; } }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_NE(stmt->as.for_in.body, nullptr);

    arena_destroy(arena);
}

// Test for loop with continue
TEST(for_with_continue) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for i in 0..10 { if (i == 5) { continue; } println(i); }", arena,
                     &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR_IN);
    ASSERT_NE(stmt->as.for_in.body, nullptr);

    arena_destroy(arena);
}

// Test C-style for with mutable variable
TEST(c_style_for_mutable) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* prog =
        parse_source("for (mut i = 0; i < 10; i++) { println(i); }", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = prog->statements[0];
    ASSERT_EQ(stmt->type, STMT_FOR);
    ASSERT_NE(stmt->as.for_stmt.init, nullptr);
    ASSERT_EQ(stmt->as.for_stmt.init->type, STMT_DECL);
    ASSERT_NE(stmt->as.for_stmt.init->as.decl_stmt.decl, nullptr);
    ASSERT_EQ(stmt->as.for_stmt.init->as.decl_stmt.decl->type, DECL_VARIABLE);
    ASSERT_STR_EQ(stmt->as.for_stmt.init->as.decl_stmt.decl->as.var.name, "i", 1);
    ASSERT(stmt->as.for_stmt.init->as.decl_stmt.decl->as.var.is_mutable);
    ASSERT_NE(stmt->as.for_stmt.init->as.decl_stmt.decl->as.var.initializer, nullptr);

    arena_destroy(arena);
}

int main(void) {
    printf("=== For Loop Enhancements Tests ===\n\n");

    RUN_TEST(c_style_for_loop);
    RUN_TEST(c_style_for_no_init);
    RUN_TEST(c_style_for_no_condition);
    RUN_TEST(c_style_for_no_increment);
    RUN_TEST(simple_for_in);
    RUN_TEST(range_for_exclusive);
    RUN_TEST(range_for_inclusive);
    RUN_TEST(for_in_tuple_destructuring);
    RUN_TEST(for_in_array_destructuring);
    RUN_TEST(for_in_single_tuple);
    RUN_TEST(nested_for_loops);
    RUN_TEST(for_with_break);
    RUN_TEST(for_with_continue);
    RUN_TEST(c_style_for_mutable);

    printf("\n=== Results: %d/%d tests passed ===\n",
           tests_passed, tests_passed + tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
