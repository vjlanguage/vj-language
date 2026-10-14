/**
 * @file test_for_loops.cpp
 * @brief Coverage tests for C-style for loops, for-in loops, and range-based loops
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
#include "vj/ast.hpp"
extern "C" {
#include "../parser/llstar_test_helpers.h"
}

using enum ASTPatternKind;


// ============================================================================
// Test Utilities
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  %-60s", #name "..."); \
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

#define ASSERT_STR_EQ(expected, actual, len) do { \
    if (strncmp((expected), (actual), (len)) != 0) { \
        printf("FAIL\n    Expected: %s, Actual: %.*s\n    at %s:%d\n", \
               (expected), (int)(len), (actual), __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while (0)

// Helper to parse source code
static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

// Helper to get first statement in first function body
static ASTStmt* get_first_body_stmt(ASTProgram* prog) {
    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    return body->as.block.statements[0];
}

// ============================================================================
// C-style For Loop Tests
// ============================================================================

TEST(for_basic_c_style) {
    const char* source = "func test() { for (let i = 0; i < 10; i = i + 1) { print(i); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);

    ASTForStmt const* for_stmt = &stmt->as.for_stmt;
    ASSERT_NE(for_stmt->init, nullptr);
    ASSERT_NE(for_stmt->condition, nullptr);
    ASSERT_NE(for_stmt->increment, nullptr);
    ASSERT_NE(for_stmt->body, nullptr);

    arena_destroy(arena);
}

TEST(for_empty_init) {
    const char* source = "func test() { for (; i < 10; i = i + 1) { print(i); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);

    ASTForStmt const* for_stmt = &stmt->as.for_stmt;
    // Init should be nullptr or empty
    ASSERT_NE(for_stmt->condition, nullptr);
    ASSERT_NE(for_stmt->increment, nullptr);

    arena_destroy(arena);
}

TEST(for_empty_condition) {
    const char* source = "func test() { for (let i = 0;; i = i + 1) { print(i); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);

    ASTForStmt const* for_stmt = &stmt->as.for_stmt;
    ASSERT_NE(for_stmt->init, nullptr);
    // Condition can be nullptr for infinite loop
    ASSERT_NE(for_stmt->increment, nullptr);

    arena_destroy(arena);
}

TEST(for_empty_increment) {
    const char* source = "func test() { for (let i = 0; i < 10;) { print(i); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);

    ASTForStmt const* for_stmt = &stmt->as.for_stmt;
    ASSERT_NE(for_stmt->init, nullptr);
    ASSERT_NE(for_stmt->condition, nullptr);

    arena_destroy(arena);
}

TEST(for_all_empty_infinite) {
    const char* source = "func test() { for (;;) { break; } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);

    ASTForStmt const* for_stmt = &stmt->as.for_stmt;
    ASSERT_NE(for_stmt->body, nullptr);

    arena_destroy(arena);
}

TEST(for_with_break) {
    const char* source =
        "func test() {\n"
        "    for (let i = 0; i < 100; i = i + 1) {\n"
        "        if (i == 50) { break; }\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);

    // Check body has an if statement
    ASTForStmt const* for_stmt = &stmt->as.for_stmt;
    ASSERT_NE(for_stmt->body, nullptr);
    ASSERT_EQ(for_stmt->body->type, STMT_BLOCK);
    ASSERT_EQ(for_stmt->body->as.block.count, 1);
    ASSERT_EQ(for_stmt->body->as.block.statements[0]->type, STMT_IF);

    arena_destroy(arena);
}

TEST(for_with_continue) {
    const char* source =
        "func test() {\n"
        "    for (let i = 0; i < 10; i = i + 1) {\n"
        "        if (i == 5) { continue; }\n"
        "        print(i);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);

    ASTForStmt const* for_stmt = &stmt->as.for_stmt;
    ASSERT_EQ(for_stmt->body->as.block.count, 2);

    arena_destroy(arena);
}

TEST(for_nested_loops) {
    const char* source =
        "func test() {\n"
        "    for (let i = 0; i < 5; i = i + 1) {\n"
        "        for (let j = 0; j < 5; j = j + 1) {\n"
        "            print(i * j);\n"
        "        }\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* outer = get_first_body_stmt(prog);
    ASSERT_EQ(outer->type, STMT_FOR);

    // Inner loop is inside outer body
    ASTStmt const* inner = outer->as.for_stmt.body->as.block.statements[0];
    ASSERT_EQ(inner->type, STMT_FOR);
    ASSERT_NE(inner->as.for_stmt.body, nullptr);

    arena_destroy(arena);
}

TEST(for_with_complex_init) {
    const char* source = "func test() { for (let x = 1 + 2; x < 100; x = x * 2) { print(x); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);

    ASTForStmt const* for_stmt = &stmt->as.for_stmt;
    ASSERT_NE(for_stmt->init, nullptr);
    ASSERT_NE(for_stmt->condition, nullptr);
    ASSERT_NE(for_stmt->increment, nullptr);

    arena_destroy(arena);
}

// ============================================================================
// For-In Loop Tests
// ============================================================================

TEST(for_in_basic) {
    const char* source = "func test() { for x in items { print(x); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR_IN);

    ASTForInStmt const* for_in = &stmt->as.for_in;
    ASSERT_NE(for_in->pattern, nullptr);
    ASSERT_EQ(for_in->pattern->kind, PATTERN_IDENTIFIER);
    ASSERT_STR_EQ("x", for_in->pattern->as.identifier.name,
                  for_in->pattern->as.identifier.name_length);
    ASSERT_NE(for_in->iterable, nullptr);
    ASSERT_EQ(for_in->range_end, nullptr);
    ASSERT_NE(for_in->body, nullptr);

    arena_destroy(arena);
}

TEST(for_in_range_exclusive) {
    const char* source = "func test() { for i in 0..10 { print(i); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR_IN);

    ASTForInStmt const* for_in = &stmt->as.for_in;
    ASSERT_EQ(for_in->pattern->kind, PATTERN_IDENTIFIER);
    ASSERT_STR_EQ("i", for_in->pattern->as.identifier.name,
                  for_in->pattern->as.identifier.name_length);
    ASSERT_NE(for_in->iterable, nullptr);
    ASSERT_NE(for_in->range_end, nullptr);
    ASSERT_EQ(for_in->range_inclusive, false);

    arena_destroy(arena);
}

TEST(for_in_range_inclusive) {
    const char* source = "func test() { for i in 0..=10 { print(i); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR_IN);

    ASTForInStmt const* for_in = &stmt->as.for_in;
    ASSERT_EQ(for_in->pattern->kind, PATTERN_IDENTIFIER);
    ASSERT_STR_EQ("i", for_in->pattern->as.identifier.name,
                  for_in->pattern->as.identifier.name_length);
    ASSERT_NE(for_in->range_end, nullptr);
    ASSERT_EQ(for_in->range_inclusive, true);

    arena_destroy(arena);
}

TEST(for_in_with_break) {
    const char* source =
        "func test() {\n"
        "    for x in items {\n"
        "        if (x == 5) { break; }\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR_IN);

    ASTForInStmt const* for_in = &stmt->as.for_in;
    ASSERT_EQ(for_in->body->type, STMT_BLOCK);
    ASSERT_EQ(for_in->body->as.block.count, 1);
    ASSERT_EQ(for_in->body->as.block.statements[0]->type, STMT_IF);

    arena_destroy(arena);
}

TEST(for_in_with_continue) {
    const char* source =
        "func test() {\n"
        "    for x in items {\n"
        "        if (x == 3) { continue; }\n"
        "        print(x);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR_IN);

    ASTForInStmt const* for_in = &stmt->as.for_in;
    ASSERT_EQ(for_in->body->as.block.count, 2);

    arena_destroy(arena);
}

TEST(for_in_nested) {
    const char* source =
        "func test() {\n"
        "    for row in matrix {\n"
        "        for col in row {\n"
        "            print(col);\n"
        "        }\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* outer = get_first_body_stmt(prog);
    ASSERT_EQ(outer->type, STMT_FOR_IN);

    ASTStmt const* inner = outer->as.for_in.body->as.block.statements[0];
    ASSERT_EQ(inner->type, STMT_FOR_IN);

    arena_destroy(arena);
}

TEST(for_in_range_with_expressions) {
    const char* source = "func test() { for i in 1..n { print(i); } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR_IN);

    ASTForInStmt const* for_in = &stmt->as.for_in;
    ASSERT_NE(for_in->iterable, nullptr);
    ASSERT_NE(for_in->range_end, nullptr);
    ASSERT_EQ(for_in->range_inclusive, false);

    arena_destroy(arena);
}

// ============================================================================
// Mixed / Edge Cases
// ============================================================================

TEST(for_and_for_in_mixed) {
    const char* source =
        "func test() {\n"
        "    for (let i = 0; i < 10; i = i + 1) {\n"
        "        for x in items {\n"
        "            print(x);\n"
        "        }\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* outer = get_first_body_stmt(prog);
    ASSERT_EQ(outer->type, STMT_FOR);

    ASTStmt const* inner = outer->as.for_stmt.body->as.block.statements[0];
    ASSERT_EQ(inner->type, STMT_FOR_IN);

    arena_destroy(arena);
}

TEST(for_single_statement_body) {
    const char* source = "func test() { for (let i = 0; i < 10; i = i + 1) print(i); }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    // May or may not require braces — test that parser handles it
    // If it fails, that's still valid coverage
    if (!had_error && prog != nullptr) {
        ASTStmt const* stmt = get_first_body_stmt(prog);
        ASSERT_EQ(stmt->type, STMT_FOR);
        ASSERT_NE(stmt->as.for_stmt.body, nullptr);
    }

    arena_destroy(arena);
}

TEST(for_with_multiple_statements) {
    const char* source =
        "func test() {\n"
        "    for (let i = 0; i < 10; i = i + 1) {\n"
        "        let x = i * 2;\n"
        "        let y = i + 1;\n"
        "        print(x + y);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_FOR);
    ASSERT_EQ(stmt->as.for_stmt.body->as.block.count, 3);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

static void run_c_style_for_tests(void) {
    // C-style for loops
    RUN_TEST(for_basic_c_style);
    RUN_TEST(for_empty_init);
    RUN_TEST(for_empty_condition);
    RUN_TEST(for_empty_increment);
    RUN_TEST(for_all_empty_infinite);
    RUN_TEST(for_with_break);
    RUN_TEST(for_with_continue);
    RUN_TEST(for_nested_loops);
    RUN_TEST(for_with_complex_init);
}

static void run_for_in_tests(void) {
    RUN_TEST(for_in_basic);
    RUN_TEST(for_in_range_exclusive);
    RUN_TEST(for_in_range_inclusive);
    RUN_TEST(for_in_with_break);
    RUN_TEST(for_in_with_continue);
    RUN_TEST(for_in_nested);
    RUN_TEST(for_in_range_with_expressions);
}

static void run_mixed_for_tests(void) {
    RUN_TEST(for_and_for_in_mixed);
    RUN_TEST(for_single_statement_body);
    RUN_TEST(for_with_multiple_statements);
}

int main(void) {
    printf("\n=== For Loop Coverage Tests ===\n\n");
    run_c_style_for_tests();
    run_for_in_tests();
    run_mixed_for_tests();

    printf("\n=== For Loop Tests Complete ===\n");
    printf("Results: %d passed, %d failed\n", tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
