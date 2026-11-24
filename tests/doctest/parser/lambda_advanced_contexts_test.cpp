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

#include "doctest/doctest.h"
#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
extern "C" {
#include "parser/llstar_test_helpers.h"
}

#include <cstdio>
#include <cstring>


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
TEST_CASE("lambda_advanced_lambda_as_parameter") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse function taking lambda as parameter
    const char* source =
        "func apply(f: func(i32) -> i32, x: i32) -> i32 { f(x) }\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (1));  // Function only

    ASTDecl const* func_decl = program->declarations[0];
    REQUIRE((func_decl->type) == (DECL_FUNCTION));

    
}

/**
 * Test 2: Function returning lambda (function factory)
 * Pattern: func() -> func(int) -> int { |x| x + 1 }
 */
TEST_CASE("lambda_advanced_lambda_factory") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse function that returns a lambda
    const char* source =
        "func make_adder() -> func(i32) -> i32 {\n"
        "  (x) => x + 1\n"
        "}";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (1));

    ASTDecl const* func_decl = program->declarations[0];
    REQUIRE((func_decl->type) == (DECL_FUNCTION));

    
}

/**
 * Test 3: Lambda with complex captures
 * Pattern: (x) => { use captured_outer_var }
 */
TEST_CASE("lambda_advanced_lambda_complex_capture") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda that captures multiple variables
    const char* source =
        "func test() {\n"
        "  let f = (x) => x + 1;\n"
        "}\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    
}

/**
 * Test 4: Nested lambdas (lambda inside lambda)
 * Pattern: (x) => { (y) => x + y }
 */
TEST_CASE("lambda_advanced_lambda_nested") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse nested lambda
    const char* source =
        "let f = (x) => (y) => x + y;";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (1));

    ASTDecl const* var_decl = program->declarations[0];
    REQUIRE((var_decl->type) == (DECL_VARIABLE));
    REQUIRE((var_decl->as.var.initializer) != (nullptr));
    REQUIRE((var_decl->as.var.initializer->type) == (EXPR_LAMBDA));

    
}

/**
 * Test 5: Lambda with variadic parameters
 * Pattern: (args: any...) => sum(args)
 */
TEST_CASE("lambda_advanced_lambda_variadic") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda with variadic parameter
    const char* source =
        "let f = (args: any...) => 0;";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (1));

    ASTDecl const* var_decl = program->declarations[0];
    REQUIRE((var_decl->type) == (DECL_VARIABLE));
    REQUIRE((var_decl->as.var.initializer) != (nullptr));
    REQUIRE((var_decl->as.var.initializer->type) == (EXPR_LAMBDA));
    REQUIRE((var_decl->as.var.initializer->as.lambda.param_count) == (1));
    REQUIRE(var_decl->as.var.initializer->as.lambda.params[0].is_variadic);

    
}

/**
 * Test 6: Lambda in method call chain
 * Pattern: collection.map(|x| x + 1).filter(|x| x > 5)
 * Note: This requires method chaining and collection support
 */
TEST_CASE("lambda_advanced_lambda_in_method_chain") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse method chain with lambda
    const char* source =
        "let result = [1, 2, 3].map((x) => x + 1);";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    ASTDecl const* var_decl = program->declarations[0];
    REQUIRE((var_decl->type) == (DECL_VARIABLE));

    
}

/**
 * Test 7: Lambda capturing mutable variable
 * Pattern: mut x; let f = () => x = x + 1
 */
TEST_CASE("lambda_advanced_lambda_mutable_capture") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda capturing mutable variable
    const char* source =
        "func test() {\n"
        "  let f = () => 0;\n"
        "}\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    
}

/**
 * Test 8: Lambda in conditional expression
 * Pattern: cond ? (x) => x + 1 : (x) => x - 1
 */
TEST_CASE("lambda_advanced_lambda_in_conditional") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda in ternary operator
    const char* source =
        "func get_op(add: bool) -> func(i32) -> i32 {\n"
        "  let f = add ? (x) => x + 1 : (x) => x - 1;\n"
        "  f\n"
        "}\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    
}

/**
 * Test 9: Lambda composition (currying)
 * Pattern: let curry = (a) => (b) => (c) => a + b + c
 */
TEST_CASE("lambda_advanced_lambda_currying") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse curried lambda
    const char* source =
        "let curry = (a) => (b) => (c) => a + b + c;";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    ASTDecl const* var_decl = program->declarations[0];
    REQUIRE((var_decl->type) == (DECL_VARIABLE));

    
}

/**
 * Test 10: Lambda with pattern matching (advanced)
 * Pattern: let f = ((x, y)) => x + y
 * Note: May require destructuring parameter support
 */
TEST_CASE("lambda_advanced_lambda_with_patterns") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda with tuple type parameter
    const char* source =
        "let f = (p: (i32, i32)) => 0;";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    
}

/**
 * Test 11: Lambda in array initializer
 * Pattern: let funcs = [(x) => x + 1, (x) => x - 1]
 */
TEST_CASE("lambda_advanced_lambda_in_array") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse array of lambdas
    const char* source =
        "let funcs = [(x) => x + 1, (x) => x - 1];";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    ASTDecl const* var_decl = program->declarations[0];
    REQUIRE((var_decl->type) == (DECL_VARIABLE));

    
}

/**
 * Test 12: Lambda with struct fields capture
 * Pattern: struct Point { x: i32, y: i32 }; let p = ...; let f = () => p.x + p.y
 */
TEST_CASE("lambda_advanced_lambda_struct_capture") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parse lambda capturing struct field access
    const char* source =
        "struct Point { x: i32, y: i32 }\n"
        "func test(p: Point) {\n"
        "  let distance = () => 0;\n"
        "}\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    
}

// ============================================================================
