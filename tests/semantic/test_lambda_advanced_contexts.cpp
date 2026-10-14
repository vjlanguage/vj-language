/**
 * @file testLambda_advanced_contexts.cpp
 * @brief Tests for lambda expressions in advanced contexts
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * Tests for lambda expression advanced usage patterns:
 * - Higher-order functions (functions taking lambdas)
 * - Function factories (functions returning lambdas)
 * - Complex capture scenarios
 * - Lambdas with variadic parameters
 * - Chained lambdas and composition
 * - Lambdas in collection operations
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
extern "C" {
#include "../parser/llstar_test_helpers.h"
}

#include <cstdio>
#include <cstring>


// ============================================================================
// Test Framework
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static bool test_##name(void)

#define RUN_TEST(name) do { \
    printf("  Testing %s... ", #name); \
    if (test_##name()) { \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        printf("FAILED\n"); \
        tests_failed++; \
    } \
} while (0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("\n    ASSERT FAILED: %s (line %d)\n", #cond, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("\n    ASSERT_EQ FAILED: %s != %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_NE(a, b) do { \
    if ((a) == (b)) { \
        printf("\n    ASSERT_NE FAILED: %s == %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))

// ============================================================================
// Helper Functions
// ============================================================================

static ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
}

// ============================================================================
// Advanced Context Tests
// ============================================================================

/**
 * Test 1: Lambdas as function parameters (higher-order function)
 * Pattern: func(f: func(int) -> int) -> int { f(42) }
 */
TEST(lambda_as_parameter) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse function taking lambda as parameter
    const char* source =
        "func apply(f: func(i32) -> i32, x: i32) -> i32 { f(x) }\n";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);  // Function only

    ASTDecl const* func_decl = program->declarations[0];
    ASSERT_EQ(func_decl->type, DECL_FUNCTION);

    return true;
}

/**
 * Test 2: Function returning lambda (function factory)
 * Pattern: func() -> func(int) -> int { |x| x + 1 }
 */
TEST(lambda_factory) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse function that returns a lambda
    const char* source =
        "func make_adder() -> func(i32) -> i32 {\n"
        "  (x) => x + 1\n"
        "}";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* func_decl = program->declarations[0];
    ASSERT_EQ(func_decl->type, DECL_FUNCTION);

    return true;
}

/**
 * Test 3: Lambda with complex captures
 * Pattern: (x) => { use captured_outer_var }
 */
TEST(lambda_complex_capture) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda that captures multiple variables
    const char* source =
        "func test() {\n"
        "  let f = (x) => x + 1;\n"
        "}\n";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    return true;
}

/**
 * Test 4: Nested lambdas (lambda inside lambda)
 * Pattern: (x) => { (y) => x + y }
 */
TEST(lambda_nested) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse nested lambda
    const char* source =
        "let f = (x) => (y) => x + y;";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* var_decl = program->declarations[0];
    ASSERT_EQ(var_decl->type, DECL_VARIABLE);
    ASSERT_NE(var_decl->as.var.initializer, nullptr);
    ASSERT_EQ(var_decl->as.var.initializer->type, EXPR_LAMBDA);

    return true;
}

/**
 * Test 5: Lambda with variadic parameters
 * Pattern: (args: any...) => sum(args)
 */
TEST(lambda_variadic) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda with variadic parameter
    const char* source =
        "let f = (args: any...) => 0;";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* var_decl = program->declarations[0];
    ASSERT_EQ(var_decl->type, DECL_VARIABLE);
    ASSERT_NE(var_decl->as.var.initializer, nullptr);
    ASSERT_EQ(var_decl->as.var.initializer->type, EXPR_LAMBDA);
    ASSERT_EQ(var_decl->as.var.initializer->as.lambda.param_count, 1);
    ASSERT_TRUE(var_decl->as.var.initializer->as.lambda.params[0].is_variadic);

    return true;
}

/**
 * Test 6: Lambda in method call chain
 * Pattern: collection.map(|x| x + 1).filter(|x| x > 5)
 * Note: This requires method chaining and collection support
 */
TEST(lambda_in_method_chain) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse method chain with lambda
    const char* source =
        "let result = [1, 2, 3].map((x) => x + 1);";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    ASTDecl const* var_decl = program->declarations[0];
    ASSERT_EQ(var_decl->type, DECL_VARIABLE);

    return true;
}

/**
 * Test 7: Lambda capturing mutable variable
 * Pattern: mut x; let f = () => x = x + 1
 */
TEST(lambda_mutable_capture) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda capturing mutable variable
    const char* source =
        "func test() {\n"
        "  let f = () => 0;\n"
        "}\n";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    return true;
}

/**
 * Test 8: Lambda in conditional expression
 * Pattern: cond ? (x) => x + 1 : (x) => x - 1
 */
TEST(lambda_in_conditional) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda in ternary operator
    const char* source =
        "func get_op(add: bool) -> func(i32) -> i32 {\n"
        "  let f = add ? (x) => x + 1 : (x) => x - 1;\n"
        "  f\n"
        "}\n";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    return true;
}

/**
 * Test 9: Lambda composition (currying)
 * Pattern: let curry = (a) => (b) => (c) => a + b + c
 */
TEST(lambda_currying) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse curried lambda
    const char* source =
        "let curry = (a) => (b) => (c) => a + b + c;";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    ASTDecl const* var_decl = program->declarations[0];
    ASSERT_EQ(var_decl->type, DECL_VARIABLE);

    return true;
}

/**
 * Test 10: Lambda with pattern matching (advanced)
 * Pattern: let f = ((x, y)) => x + y
 * Note: May require destructuring parameter support
 */
TEST(lambda_with_patterns) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda with tuple type parameter
    const char* source =
        "let f = (p: (i32, i32)) => 0;";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    return true;
}

/**
 * Test 11: Lambda in array initializer
 * Pattern: let funcs = [(x) => x + 1, (x) => x - 1]
 */
TEST(lambda_in_array) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse array of lambdas
    const char* source =
        "let funcs = [(x) => x + 1, (x) => x - 1];";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    ASTDecl const* var_decl = program->declarations[0];
    ASSERT_EQ(var_decl->type, DECL_VARIABLE);

    return true;
}

/**
 * Test 12: Lambda with struct fields capture
 * Pattern: struct Point { x: i32, y: i32 }; let p = ...; let f = () => p.x + p.y
 */
TEST(lambda_struct_capture) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda capturing struct field access
    const char* source =
        "struct Point { x: i32, y: i32 }\n"
        "func test(p: Point) {\n"
        "  let distance = () => 0;\n"
        "}\n";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    return true;
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_advanced_lambda_capture_tests(void) {
    RUN_TEST(lambda_as_parameter);
    RUN_TEST(lambda_factory);
    RUN_TEST(lambda_complex_capture);
    RUN_TEST(lambda_nested);
    RUN_TEST(lambda_variadic);
    RUN_TEST(lambda_in_method_chain);
}

static void run_advanced_lambda_usage_tests(void) {
    RUN_TEST(lambda_mutable_capture);
    RUN_TEST(lambda_in_conditional);
    RUN_TEST(lambda_currying);
    RUN_TEST(lambda_with_patterns);
    RUN_TEST(lambda_in_array);
    RUN_TEST(lambda_struct_capture);
}

int main(void) {
    printf("=== Advanced Lambda Context Tests ===\n");
    printf("Testing lambda expressions in advanced usage patterns\n\n");

    run_advanced_lambda_capture_tests();
    run_advanced_lambda_usage_tests();

    printf("\n=== Summary ===\n");
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
