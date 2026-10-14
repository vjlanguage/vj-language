/**
 * @file testTryCatch.cpp
 * @brief Tests for try-catch-finally statement parsing
 *
 * Tests all forms of try-catch-finally statements:
 * - try { ... } catch (e) { ... }
 * - try { ... } catch (e: ErrorType) { ... }
 * - try { ... } finally { ... }
 * - try { ... } catch (e) { ... } finally { ... }
 * - Multiple catch clauses
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
extern "C" {
#include "llstar_test_helpers.h"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// Test framework macros
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void test_##name(void)

#define RUN_TEST(name) do { \
    printf("Running test: %s... ", #name); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n"); \
        printf("  Assertion failed: %s\n", #cond); \
        printf("  File: %s, Line: %d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(expected, actual) do { \
    if ((expected) != (actual)) { \
        printf("FAILED\n"); \
        printf("  Expected: %d, Got: %d\n", (int)(expected), (int)(actual)); \
        printf("  File: %s, Line: %d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_NOT_NULL(ptr) do { \
    if ((ptr) == nullptr) { \
        printf("FAILED\n"); \
        printf("  Unexpected nullptr: %s\n", #ptr); \
        printf("  File: %s, Line: %d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_STR_EQ_LEN(expected, actual, len) do { \
    if (strncmp((expected), (actual), (len)) != 0) { \
        printf("FAILED\n"); \
        printf("  Expected: %s, Got: %.*s\n", (expected), (int)(len), (actual)); \
        printf("  File: %s, Line: %d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

// Helper function to parse a statement
static ASTStmt* parse_stmt(Arena* arena, const char* source) {

    LLStarParser* parser = llstar_parser_create(source, arena);

    return stmt_parse(&parser);
}

// ============================================================================
// Basic Try-Catch Tests
// ============================================================================

static void assert_single_catch_shape(ASTTryCatchStmt const* try_catch) {
    ASSERT_NOT_NULL(try_catch->try_body);
    ASSERT_EQ(try_catch->try_body->type, STMT_BLOCK);
    ASSERT_EQ(try_catch->catch_count, 1);
    ASSERT_NOT_NULL(try_catch->catch_clauses);
    ASTCatchClause const* catch0 = &try_catch->catch_clauses[0];
    ASSERT_STR_EQ_LEN("e", catch0->var_name, catch0->var_name_length);
    ASSERT(catch0->type_name == nullptr);
    ASSERT_NOT_NULL(catch0->body);
    ASSERT_EQ(catch0->body->type, STMT_BLOCK);
    ASSERT(try_catch->finally_body == nullptr);
}

TEST(parse_try_single_catch) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e) { x = 2 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    assert_single_catch_shape(try_catch);

    arena_destroy(arena);
}

TEST(parse_try_catch_with_type) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e: Error) { x = 2 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    ASSERT_EQ(try_catch->catch_count, 1);

    ASTCatchClause const* catch0 = &try_catch->catch_clauses[0];
    ASSERT_STR_EQ_LEN("e", catch0->var_name, catch0->var_name_length);
    ASSERT_NOT_NULL(catch0->type_name);
    ASSERT_STR_EQ_LEN("Error", catch0->type_name, catch0->type_name_length);

    arena_destroy(arena);
}

TEST(parse_try_finally_only) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } finally { cleanup() }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    ASSERT_NOT_NULL(try_catch->try_body);

    // No catch clauses
    ASSERT_EQ(try_catch->catch_count, 0);

    // Has finally block
    ASSERT_NOT_NULL(try_catch->finally_body);
    ASSERT_EQ(try_catch->finally_body->type, STMT_BLOCK);

    arena_destroy(arena);
}

TEST(parse_try_catch_finally) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e) { x = 2 } finally { cleanup() }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    ASSERT_NOT_NULL(try_catch->try_body);

    // Has catch clause
    ASSERT_EQ(try_catch->catch_count, 1);
    ASSERT_NOT_NULL(try_catch->catch_clauses);

    // Has finally block
    ASSERT_NOT_NULL(try_catch->finally_body);

    arena_destroy(arena);
}

// ============================================================================
// Multiple Catch Clauses Tests
// ============================================================================

TEST(parse_try_multiple_catches) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e: TypeError) { x = 2 } catch (e: ValueError) { x = 3 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

    // Two catch clauses
    ASSERT_EQ(try_catch->catch_count, 2);
    ASSERT_NOT_NULL(try_catch->catch_clauses);

    // First catch: TypeError
    ASTCatchClause const* catch0 = &try_catch->catch_clauses[0];
    ASSERT_STR_EQ_LEN("e", catch0->var_name, catch0->var_name_length);
    ASSERT_STR_EQ_LEN("TypeError", catch0->type_name, catch0->type_name_length);

    // Second catch: ValueError
    ASTCatchClause const* catch1 = &try_catch->catch_clauses[1];
    ASSERT_STR_EQ_LEN("e", catch1->var_name, catch1->var_name_length);
    ASSERT_STR_EQ_LEN("ValueError", catch1->type_name, catch1->type_name_length);

    arena_destroy(arena);
}

TEST(parse_try_multiple_catches_with_finally) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e: Error) { x = 2 } catch (ex) { x = 3 } finally { done() }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

    // Two catch clauses
    ASSERT_EQ(try_catch->catch_count, 2);

    // First catch with type
    ASSERT_NOT_NULL(try_catch->catch_clauses[0].type_name);

    // Second catch without type
    ASSERT(try_catch->catch_clauses[1].type_name == nullptr);
    ASSERT_STR_EQ_LEN("ex", try_catch->catch_clauses[1].var_name, try_catch->catch_clauses[1].var_name_length);

    // Has finally
    ASSERT_NOT_NULL(try_catch->finally_body);

    arena_destroy(arena);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(parse_try_nested) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { try { x = 1 } catch (inner) { y = 2 } } catch (outer) { z = 3 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    ASSERT_NOT_NULL(try_catch->try_body);
    ASSERT_EQ(try_catch->catch_count, 1);

    // Outer catch variable
    ASSERT_STR_EQ_LEN("outer", try_catch->catch_clauses[0].var_name, try_catch->catch_clauses[0].var_name_length);

    // Check inner try is in the try body block
    ASSERT_EQ(try_catch->try_body->type, STMT_BLOCK);
    ASSERT(try_catch->try_body->as.block.count > 0);

    ASTStmt const* inner_stmt = try_catch->try_body->as.block.statements[0];
    ASSERT_NOT_NULL(inner_stmt);
    ASSERT_EQ(inner_stmt->type, STMT_TRY);

    arena_destroy(arena);
}

TEST(parse_try_empty_bodies) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { } catch (e) { }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

    // Empty try body
    ASSERT_EQ(try_catch->try_body->type, STMT_BLOCK);
    ASSERT_EQ(try_catch->try_body->as.block.count, 0);

    // Empty catch body
    ASSERT_EQ(try_catch->catch_clauses[0].body->type, STMT_BLOCK);
    ASSERT_EQ(try_catch->catch_clauses[0].body->as.block.count, 0);

    arena_destroy(arena);
}

TEST(parse_try_with_statements_in_body) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1; y = 2; z = 3 } catch (e) { handle(e) }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

    // Try body has multiple statements
    ASSERT_EQ(try_catch->try_body->type, STMT_BLOCK);
    ASSERT_EQ(try_catch->try_body->as.block.count, 3);

    arena_destroy(arena);
}

TEST(parse_try_three_catches) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (a: TypeA) { } catch (b: TypeB) { } catch (c: TypeC) { }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    ASSERT_EQ(try_catch->catch_count, 3);

    ASSERT_STR_EQ_LEN("a", try_catch->catch_clauses[0].var_name, try_catch->catch_clauses[0].var_name_length);
    ASSERT_STR_EQ_LEN("TypeA", try_catch->catch_clauses[0].type_name, try_catch->catch_clauses[0].type_name_length);

    ASSERT_STR_EQ_LEN("b", try_catch->catch_clauses[1].var_name, try_catch->catch_clauses[1].var_name_length);
    ASSERT_STR_EQ_LEN("TypeB", try_catch->catch_clauses[1].type_name, try_catch->catch_clauses[1].type_name_length);

    ASSERT_STR_EQ_LEN("c", try_catch->catch_clauses[2].var_name, try_catch->catch_clauses[2].var_name_length);
    ASSERT_STR_EQ_LEN("TypeC", try_catch->catch_clauses[2].type_name, try_catch->catch_clauses[2].type_name_length);

    arena_destroy(arena);
}

// ============================================================================
// Throw Statement Tests
// ============================================================================

TEST(parse_throw_simple) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "throw Error()";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_THROW);

    ASTThrowStmt const* throw_stmt = &stmt->as.throw_stmt;
    ASSERT_NOT_NULL(throw_stmt->value);
    ASSERT_EQ(throw_stmt->value->type, EXPR_CALL);

    arena_destroy(arena);
}

TEST(parse_throw_string_literal) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "throw \"error message\"";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_THROW);

    ASTThrowStmt const* throw_stmt = &stmt->as.throw_stmt;
    ASSERT_NOT_NULL(throw_stmt->value);
    ASSERT_EQ(throw_stmt->value->type, EXPR_STRING);

    arena_destroy(arena);
}

TEST(parse_throw_variable) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "throw err";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_THROW);

    ASTThrowStmt const* throw_stmt = &stmt->as.throw_stmt;
    ASSERT_NOT_NULL(throw_stmt->value);
    ASSERT_EQ(throw_stmt->value->type, EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST(parse_throw_in_try) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { throw Error() } catch (e) { x = 1 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    ASSERT_NOT_NULL(try_catch->try_body);
    ASSERT_EQ(try_catch->try_body->type, STMT_BLOCK);

    // Check that try body contains a throw statement
    ASSERT(try_catch->try_body->as.block.count > 0);
    ASTStmt const* inner = try_catch->try_body->as.block.statements[0];
    ASSERT_EQ(inner->type, STMT_THROW);

    arena_destroy(arena);
}

TEST(parse_throw_in_catch) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e) { throw e }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    ASSERT_NOT_NULL(stmt);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    ASTCatchClause const* catch0 = &try_catch->catch_clauses[0];

    // Check catch body contains throw
    ASSERT_EQ(catch0->body->type, STMT_BLOCK);
    ASSERT(catch0->body->as.block.count > 0);

    ASTStmt const* throw_in_catch = catch0->body->as.block.statements[0];
    ASSERT_EQ(throw_in_catch->type, STMT_THROW);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

static void run_basic_try_catch_tests(void) {
    printf("--- Basic Try-Catch Tests ---\n");
    RUN_TEST(parse_try_single_catch);
    RUN_TEST(parse_try_catch_with_type);
    RUN_TEST(parse_try_finally_only);
    RUN_TEST(parse_try_catch_finally);
}

static void run_multiple_catch_tests(void) {
    printf("\n--- Multiple Catch Clauses Tests ---\n");
    RUN_TEST(parse_try_multiple_catches);
    RUN_TEST(parse_try_multiple_catches_with_finally);
}

static void run_try_catch_edge_case_tests(void) {
    printf("\n--- Edge Case Tests ---\n");
    RUN_TEST(parse_try_nested);
    RUN_TEST(parse_try_empty_bodies);
    RUN_TEST(parse_try_with_statements_in_body);
    RUN_TEST(parse_try_three_catches);
}

static void run_throw_tests(void) {
    printf("\n--- Throw Statement Tests ---\n");
    RUN_TEST(parse_throw_simple);
    RUN_TEST(parse_throw_string_literal);
    RUN_TEST(parse_throw_variable);
    RUN_TEST(parse_throw_in_try);
    RUN_TEST(parse_throw_in_catch);
}

int main(void) {
    printf("\n=== VJ Language Try-Catch-Finally Tests ===\n\n");
    run_basic_try_catch_tests();
    run_multiple_catch_tests();
    run_try_catch_edge_case_tests();
    run_throw_tests();

    printf("\n=== Test Results ===\n");
    printf("Total:  %d\n", tests_run);
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("==================\n\n");

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
