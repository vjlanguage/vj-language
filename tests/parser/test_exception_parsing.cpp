/**
 * @file testException_parsing.cpp
 * @brief Coverage tests for try/catch/finally/throw parsing — all syntax
 *        variants including typed catch, multiple catch clauses, nested try,
 *        finally-only, throw expressions, etc.
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
extern "C" {
#include "llstar_test_helpers.h"
}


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
// Basic try/catch
// ============================================================================

TEST(try_catch_basic) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        risky();\n"
        "    } catch (e) {\n"
        "        handle(e);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    ASSERT_NE(tc->try_body, nullptr);
    ASSERT_EQ(tc->catch_count, 1);
    ASSERT_NE(tc->catch_clauses, nullptr);
    ASSERT_EQ(tc->finally_body, nullptr);

    // Check catch clause
    ASTCatchClause const* clause = &tc->catch_clauses[0];
    ASSERT_NE(clause->var_name, nullptr);
    ASSERT_STR_EQ("e", clause->var_name, clause->var_name_length);
    ASSERT_NE(clause->body, nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Try/catch with typed catch
// ============================================================================

TEST(try_catch_typed) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        divide(a, b);\n"
        "    } catch (e: DivisionError) {\n"
        "        print(\"division error\");\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    ASSERT_EQ(tc->catch_count, 1);

    ASTCatchClause const* clause = &tc->catch_clauses[0];
    ASSERT_STR_EQ("e", clause->var_name, clause->var_name_length);
    ASSERT_NE(clause->type_name, nullptr);
    ASSERT_STR_EQ("DivisionError", clause->type_name, clause->type_name_length);

    arena_destroy(arena);
}

// ============================================================================
// Multiple catch clauses
// ============================================================================

TEST(try_multiple_catches) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        process();\n"
        "    } catch (e: IOError) {\n"
        "        handleIO(e);\n"
        "    } catch (e: ParseError) {\n"
        "        handleParse(e);\n"
        "    } catch (e) {\n"
        "        handleGeneric(e);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    ASSERT_EQ(tc->catch_count, 3);

    // First catch: typed IOError
    ASSERT_STR_EQ("e", tc->catch_clauses[0].var_name, tc->catch_clauses[0].var_name_length);
    ASSERT_NE(tc->catch_clauses[0].type_name, nullptr);
    ASSERT_STR_EQ("IOError", tc->catch_clauses[0].type_name, tc->catch_clauses[0].type_name_length);

    // Second catch: typed ParseError
    ASSERT_NE(tc->catch_clauses[1].type_name, nullptr);
    ASSERT_STR_EQ("ParseError", tc->catch_clauses[1].type_name, tc->catch_clauses[1].type_name_length);

    // Third catch: untyped
    ASSERT_STR_EQ("e", tc->catch_clauses[2].var_name, tc->catch_clauses[2].var_name_length);

    arena_destroy(arena);
}

// ============================================================================
// Try/catch/finally
// ============================================================================

TEST(try_catch_finally) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        open();\n"
        "    } catch (e) {\n"
        "        log(e);\n"
        "    } finally {\n"
        "        close();\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    ASSERT_NE(tc->try_body, nullptr);
    ASSERT_EQ(tc->catch_count, 1);
    ASSERT_NE(tc->finally_body, nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Try/finally (no catch)
// ============================================================================

TEST(try_finally_no_catch) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        acquire();\n"
        "    } finally {\n"
        "        release();\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    ASSERT_NE(tc->try_body, nullptr);
    ASSERT_EQ(tc->catch_count, 0);
    ASSERT_NE(tc->finally_body, nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Throw statement
// ============================================================================

TEST(throw_string_literal) {
    const char* source =
        "func test() {\n"
        "    throw \"something went wrong\";\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_THROW);
    ASSERT_NE(stmt->as.throw_stmt.value, nullptr);
    ASSERT_EQ(stmt->as.throw_stmt.value->type, EXPR_STRING);

    arena_destroy(arena);
}

TEST(throw_identifier) {
    const char* source =
        "func test() {\n"
        "    throw error;\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_THROW);
    ASSERT_NE(stmt->as.throw_stmt.value, nullptr);
    ASSERT_EQ(stmt->as.throw_stmt.value->type, EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST(throw_expression) {
    const char* source =
        "func test() {\n"
        "    throw createError(404);\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_THROW);
    ASSERT_NE(stmt->as.throw_stmt.value, nullptr);
    ASSERT_EQ(stmt->as.throw_stmt.value->type, EXPR_CALL);

    arena_destroy(arena);
}

// ============================================================================
// Nested try/catch
// ============================================================================

TEST(nested_try_catch) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        try {\n"
        "            inner();\n"
        "        } catch (e) {\n"
        "            handleInner(e);\n"
        "        }\n"
        "    } catch (e) {\n"
        "        handleOuter(e);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* outer = get_first_body_stmt(prog);
    ASSERT_EQ(outer->type, STMT_TRY);

    ASTTryCatchStmt const* outer_tc = &outer->as.try_catch;
    ASSERT_EQ(outer_tc->catch_count, 1);

    // Inner try is inside outer try body
    ASSERT_NE(outer_tc->try_body, nullptr);
    ASSERT_EQ(outer_tc->try_body->type, STMT_BLOCK);
    ASSERT_EQ(outer_tc->try_body->as.block.count, 1);

    ASTStmt const* inner = outer_tc->try_body->as.block.statements[0];
    ASSERT_EQ(inner->type, STMT_TRY);
    ASSERT_EQ(inner->as.try_catch.catch_count, 1);

    arena_destroy(arena);
}

// ============================================================================
// Try/catch in various contexts
// ============================================================================

TEST(try_catch_in_loop) {
    const char* source =
        "func test() {\n"
        "    for (let i = 0; i < 10; i = i + 1) {\n"
        "        try {\n"
        "            process(i);\n"
        "        } catch (e) {\n"
        "            log(e);\n"
        "        }\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* for_stmt = get_first_body_stmt(prog);
    ASSERT_EQ(for_stmt->type, STMT_FOR);

    ASTStmt const* try_stmt = for_stmt->as.for_stmt.body->as.block.statements[0];
    ASSERT_EQ(try_stmt->type, STMT_TRY);

    arena_destroy(arena);
}

TEST(try_catch_with_return) {
    const char* source =
        "func test() -> int {\n"
        "    try {\n"
        "        return compute();\n"
        "    } catch (e) {\n"
        "        return 0;\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    // Try body should contain a return
    ASSERT_EQ(tc->try_body->as.block.count, 1);
    ASSERT_EQ(tc->try_body->as.block.statements[0]->type, STMT_RETURN);

    // Catch body should contain a return
    ASSERT_EQ(tc->catch_clauses[0].body->as.block.count, 1);
    ASSERT_EQ(tc->catch_clauses[0].body->as.block.statements[0]->type, STMT_RETURN);

    arena_destroy(arena);
}

TEST(try_catch_with_throw_inside) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        throw \"error\";\n"
        "    } catch (e) {\n"
        "        throw e;\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    // Try body has throw
    ASSERT_EQ(tc->try_body->as.block.statements[0]->type, STMT_THROW);
    // Catch body re-throws
    ASSERT_EQ(tc->catch_clauses[0].body->as.block.statements[0]->type, STMT_THROW);

    arena_destroy(arena);
}

TEST(try_catch_with_defer) {
    const char* source =
        "func test() {\n"
        "    defer cleanup();\n"
        "    try {\n"
        "        risky();\n"
        "    } catch (e) {\n"
        "        handle(e);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASSERT_EQ(body->as.block.count, 2);
    ASSERT_EQ(body->as.block.statements[0]->type, STMT_DEFER);
    ASSERT_EQ(body->as.block.statements[1]->type, STMT_TRY);

    arena_destroy(arena);
}

// ============================================================================
// Empty blocks
// ============================================================================

TEST(try_empty_catch_body) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        risky();\n"
        "    } catch (e) {\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    ASSERT_EQ(tc->catch_count, 1);
    // Catch body should be empty block
    ASSERT_EQ(tc->catch_clauses[0].body->type, STMT_BLOCK);
    ASSERT_EQ(tc->catch_clauses[0].body->as.block.count, 0);

    arena_destroy(arena);
}

TEST(try_multiple_statements_in_body) {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        let x = 1;\n"
        "        let y = 2;\n"
        "        compute(x, y);\n"
        "    } catch (e) {\n"
        "        log(e);\n"
        "        recover();\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    ASSERT_EQ(stmt->type, STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    ASSERT_EQ(tc->try_body->as.block.count, 3);
    ASSERT_EQ(tc->catch_clauses[0].body->as.block.count, 2);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("\n=== Exception Handling Coverage Tests ===\n\n");

    // Basic
    RUN_TEST(try_catch_basic);
    RUN_TEST(try_catch_typed);
    RUN_TEST(try_multiple_catches);
    RUN_TEST(try_catch_finally);
    RUN_TEST(try_finally_no_catch);

    // Throw
    RUN_TEST(throw_string_literal);
    RUN_TEST(throw_identifier);
    RUN_TEST(throw_expression);

    // Nesting/context
    RUN_TEST(nested_try_catch);
    RUN_TEST(try_catch_in_loop);
    RUN_TEST(try_catch_with_return);
    RUN_TEST(try_catch_with_throw_inside);
    RUN_TEST(try_catch_with_defer);

    // Edge cases
    RUN_TEST(try_empty_catch_body);
    RUN_TEST(try_multiple_statements_in_body);

    printf("\n=== Exception Handling Tests Complete ===\n");
    printf("Results: %d passed, %d failed\n", tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
