/**
 * @file test_defer.cpp
 * @brief Tests for defer statement functionality
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
extern "C" {
#include "../parser/llstar_test_helpers.h"
}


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

// ============================================================================
// Helper Functions
// ============================================================================

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

// ============================================================================
// Defer Tests
// ============================================================================

// Test basic defer statement parsing
TEST(defer_parse_basic) {
    const char* source = "func test() { defer print(42); }";

    Arena* arena = arena_create(4096);
    ASSERT(arena != nullptr);
    bool had_error;

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    // Check function declaration
    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);

    // Check function body
    ASTStmt const* body = decl->as.func.body;
    ASSERT_NE(body, nullptr);
    ASSERT_EQ(body->type, STMT_BLOCK);
    ASSERT_EQ(body->as.block.count, 1);

    // Check defer statement
    ASTStmt const* defer_stmt = body->as.block.statements[0];
    ASSERT_EQ(defer_stmt->type, STMT_DEFER);
    ASSERT_NE(defer_stmt->as.defer_stmt.stmt, nullptr);

    arena_destroy(arena);
}

// Test defer with block
TEST(defer_parse_block) {
    const char* source =
        "func test() {\n"
        "    defer {\n"
        "        print(1);\n"
        "        print(2);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(4096);
    ASSERT(arena != nullptr);
    bool had_error;

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    // Check function body
    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASSERT_EQ(body->as.block.count, 1);

    // Check defer statement has block
    ASTStmt const* defer_stmt = body->as.block.statements[0];
    ASSERT_EQ(defer_stmt->type, STMT_DEFER);
    ASSERT_EQ(defer_stmt->as.defer_stmt.stmt->type, STMT_BLOCK);
    ASSERT_EQ(defer_stmt->as.defer_stmt.stmt->as.block.count, 2);

    arena_destroy(arena);
}

// Test multiple defer statements
TEST(defer_multiple) {
    const char* source =
        "func test() {\n"
        "    defer print(1);\n"
        "    defer print(2);\n"
        "    defer print(3);\n"
        "}";

    Arena* arena = arena_create(4096);
    ASSERT(arena != nullptr);
    bool had_error;

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    // Check function body has 3 defer statements
    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASSERT_EQ(body->as.block.count, 3);

    for (int i = 0; i < 3; i++) {
        ASTStmt const* s = body->as.block.statements[i];
        ASSERT_EQ(s->type, STMT_DEFER);
    }

    arena_destroy(arena);
}

// Test defer with return
TEST(defer_with_return) {
    const char* source =
        "func test() {\n"
        "    defer print(\"cleanup\");\n"
        "    return 42;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASSERT(arena != nullptr);
    bool had_error;

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    // Check function body
    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASSERT_EQ(body->as.block.count, 2);
    ASSERT_EQ(body->as.block.statements[0]->type, STMT_DEFER);
    ASSERT_EQ(body->as.block.statements[1]->type, STMT_RETURN);

    arena_destroy(arena);
}

// Test defer in nested scopes
TEST(defer_nested_scopes) {
    const char* source =
        "func test() {\n"
        "    defer print(1);\n"
        "    {\n"
        "        defer print(2);\n"
        "    }\n"
        "    defer print(3);\n"
        "}";

    Arena* arena = arena_create(4096);
    ASSERT(arena != nullptr);
    bool had_error;

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    // Check outer scope has 3 statements
    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASSERT_EQ(body->as.block.count, 3);

    // First and third are defers
    ASSERT_EQ(body->as.block.statements[0]->type, STMT_DEFER);
    ASSERT_EQ(body->as.block.statements[2]->type, STMT_DEFER);

    // Second is a block containing a defer
    ASSERT_EQ(body->as.block.statements[1]->type, STMT_BLOCK);
    ASTStmt const* inner_block = body->as.block.statements[1];
    ASSERT_EQ(inner_block->as.block.count, 1);
    ASSERT_EQ(inner_block->as.block.statements[0]->type, STMT_DEFER);

    arena_destroy(arena);
}

// Test suite
int main(void) {
    RUN_TEST(defer_parse_basic);
    RUN_TEST(defer_parse_block);
    RUN_TEST(defer_multiple);
    RUN_TEST(defer_with_return);
    RUN_TEST(defer_nested_scopes);

    printf("\n=== Defer Tests Complete ===\n");
    return 0;
}
#include "vj/ast.hpp"
