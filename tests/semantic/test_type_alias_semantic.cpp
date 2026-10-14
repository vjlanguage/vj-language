/**
 * @file test_type_alias_semantic.cpp
 * @brief Tests for type alias semantic analysis including error cases
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "test.h"
#include "vj/ast.hpp"
#include "../parser/llstar_test_helpers.h"
#include "vj/semantic_analyzer.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"


// Global test state
static Arena* g_arena = nullptr;
static TypeContext* g_type_ctx = nullptr;

// Setup function for tests
static void test_setup(void) {
    g_arena = arena_create(static_cast<size_t>(1024) * 1024);
    TEST_ASSERT(g_arena != nullptr, "Arena should be created");

    g_type_ctx = static_cast<TypeContext*>(arena_alloc(g_arena, sizeof(TypeContext)));
    TEST_ASSERT(g_type_ctx != nullptr, "Type context should be allocated");
    TEST_ASSERT(type_context_init(g_type_ctx, g_arena) == true,
                "Type context should be initialized");
}

// Teardown function for tests
static void test_teardown(void) {
    if (g_arena) {
        arena_destroy(g_arena);
        g_arena = nullptr;
    }
    g_type_ctx = nullptr;
}

// Helper to parse source code
static ASTProgram* parse_source(const char* source) {
    return test_parse_program_llstar(source, g_arena);
}

// Helper to check if a specific error message is present
static bool has_error_containing(SemanticAnalyzer* analyzer, const char* substring) {
    const SemanticError* error = semantic_first_error(analyzer);
    while (error) {
        if (strstr(error->message, substring) != nullptr) {
            return true;
        }
        error = error->next;
    }
    return false;
}

// ============================================================================
// Valid Type Alias Tests
// ============================================================================

/**
 * Test: Valid basic type alias
 */
TEST(valid_basic_type_alias) {
    test_setup();

    const char* source = "type Integer = int;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for valid type alias");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Valid generic type alias
 */
TEST(valid_generic_type_alias) {
    test_setup();

    const char* source = "type List<T> = [T];";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for valid generic type alias");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Valid chained type aliases
 */
TEST(valid_chained_type_aliases) {
    test_setup();

    const char* source =
        "type Integer = int;\n"
        "type MyInt = Integer;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for chained type aliases");

    test_teardown();
    TEST_PASS();
}

// ============================================================================
// Error Case Tests
// ============================================================================

/**
 * Test: Duplicate type alias declaration
 */
TEST(error_duplicate_type_alias) {
    test_setup();

    const char* source =
        "type MyType = int;\n"
        "type MyType = float;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    // Should have at least one error
    size_t const error_count = semantic_analyzer_error_count(analyzer);
    TEST_ASSERT(error_count > 0, "Should have errors for duplicate type alias");

    // Check for duplicate-related error message
    bool const has_duplicate_error = has_error_containing(analyzer, "already declared") ||
                                     has_error_containing(analyzer, "duplicate") ||
                                     has_error_containing(analyzer, "Duplicate");
    TEST_ASSERT(has_duplicate_error, "Error should mention duplicate declaration");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Undefined aliased type
 */
TEST(error_undefined_aliased_type) {
    test_setup();

    const char* source = "type MyType = UndefinedType;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    // Should have at least one error
    size_t const error_count = semantic_analyzer_error_count(analyzer);
    TEST_ASSERT(error_count > 0, "Should have errors for undefined type");

    // Check for undefined type error message
    bool const has_undefined_error = has_error_containing(analyzer, "undefined") ||
                                     has_error_containing(analyzer, "Undefined") ||
                                     has_error_containing(analyzer, "Cannot resolve") ||
                                     has_error_containing(analyzer, "unknown type");
    TEST_ASSERT(has_undefined_error, "Error should mention undefined type");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Type alias conflicts with existing struct name
 */
TEST(error_type_alias_conflicts_with_struct) {
    test_setup();

    const char* source =
        "struct Point { x: int, y: int }\n"
        "type Point = int;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    // Should have error for conflicting name
    size_t const error_count = semantic_analyzer_error_count(analyzer);
    TEST_ASSERT(error_count > 0, "Should have errors for conflicting type alias");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Type alias conflicts with existing enum name
 */
TEST(error_type_alias_conflicts_with_enum) {
    test_setup();

    const char* source =
        "enum Color { Red, Green, Blue }\n"
        "type Color = int;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    // Should have error for conflicting name
    size_t const error_count = semantic_analyzer_error_count(analyzer);
    TEST_ASSERT(error_count > 0, "Should have errors for conflicting type alias with enum");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Type alias with nullable type
 */
TEST(valid_nullable_type_alias) {
    test_setup();

    const char* source = "type OptionalInt = int?;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for nullable type alias");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Type alias with array type
 */
TEST(valid_array_type_alias) {
    test_setup();

    const char* source = "type Numbers = [int];";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for array type alias");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Generic type alias with multiple parameters
 */
TEST(valid_multi_param_generic_type_alias) {
    test_setup();

    const char* source = "type Result<T, E> = T;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for multi-param generic type alias");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Type alias to struct type
 */
TEST(valid_struct_type_alias) {
    test_setup();

    const char* source =
        "struct Point { x: int, y: int }\n"
        "type Vec2 = Point;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for struct type alias");

    test_teardown();
    TEST_PASS();
}

/**
 * Test: Type alias to enum type
 */
TEST(valid_enum_type_alias) {
    test_setup();

    const char* source =
        "enum Color { Red, Green, Blue }\n"
        "type RGB = Color;";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should be parsed");
    TEST_ASSERT(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for enum type alias");

    test_teardown();
    TEST_PASS();
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    TEST_SUITE_BEGIN("Type Alias Semantic Analysis Tests");

    printf("\n  Valid Type Alias Tests:\n");
    RUN_TEST(valid_basic_type_alias);
    RUN_TEST(valid_generic_type_alias);
    RUN_TEST(valid_chained_type_aliases);
    RUN_TEST(valid_nullable_type_alias);
    RUN_TEST(valid_array_type_alias);
    RUN_TEST(valid_multi_param_generic_type_alias);
    RUN_TEST(valid_struct_type_alias);
    RUN_TEST(valid_enum_type_alias);

    printf("\n  Error Case Tests:\n");
    RUN_TEST(error_duplicate_type_alias);
    RUN_TEST(error_undefined_aliased_type);
    RUN_TEST(error_type_alias_conflicts_with_struct);
    RUN_TEST(error_type_alias_conflicts_with_enum);

    TEST_SUITE_END();
}
