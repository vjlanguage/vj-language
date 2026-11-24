/**
 * @file test_type_alias_semantic.cpp
 * @brief Tests for type alias semantic analysis including error cases
 */

#include <cstring>
#include "doctest/doctest.h"
#include "vj/ast.hpp"
#include "parser/llstar_test_helpers.h"
#include "vj/semantic_analyzer.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"


struct TypeAliasFixture {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext* type_ctx = nullptr;

    TypeAliasFixture() {
        REQUIRE_MESSAGE(arena != nullptr, "Arena should be created");
        type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
        REQUIRE_MESSAGE(type_ctx != nullptr, "Type context should be allocated");
        REQUIRE_MESSAGE(type_context_init(type_ctx, arena), "Type context should be initialized");
    }

    ~TypeAliasFixture() {
        if (arena != nullptr) {
            arena_destroy(arena);
        }
    }
};

// Helper to parse source code
static ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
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
TEST_CASE("valid_basic_type_alias") {
    TypeAliasFixture fixture;

    const char* source = "type Integer = int;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    REQUIRE_MESSAGE(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for valid type alias");

}

/**
 * Test: Valid generic type alias
 */
TEST_CASE("valid_generic_type_alias") {
    TypeAliasFixture fixture;

    const char* source = "type List<T> = [T];";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    REQUIRE_MESSAGE(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for valid generic type alias");

}

/**
 * Test: Valid chained type aliases
 */
TEST_CASE("valid_chained_type_aliases") {
    TypeAliasFixture fixture;

    const char* source =
        "type Integer = int;\n"
        "type MyInt = Integer;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    REQUIRE_MESSAGE(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for chained type aliases");

}

// ============================================================================
// Error Case Tests
// ============================================================================

/**
 * Test: Duplicate type alias declaration
 */
TEST_CASE("error_duplicate_type_alias") {
    TypeAliasFixture fixture;

    const char* source =
        "type MyType = int;\n"
        "type MyType = float;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    // Should have at least one error
    size_t const error_count = semantic_analyzer_error_count(analyzer);
    REQUIRE_MESSAGE(error_count > 0, "Should have errors for duplicate type alias");

    // Check for duplicate-related error message
    bool const has_duplicate_error = has_error_containing(analyzer, "already declared") ||
                                     has_error_containing(analyzer, "duplicate") ||
                                     has_error_containing(analyzer, "Duplicate");
    REQUIRE_MESSAGE(has_duplicate_error, "Error should mention duplicate declaration");

}

/**
 * Test: Undefined aliased type
 */
TEST_CASE("error_undefined_aliased_type") {
    TypeAliasFixture fixture;

    const char* source = "type MyType = UndefinedType;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    // Should have at least one error
    size_t const error_count = semantic_analyzer_error_count(analyzer);
    REQUIRE_MESSAGE(error_count > 0, "Should have errors for undefined type");

    // Check for undefined type error message
    bool const has_undefined_error = has_error_containing(analyzer, "undefined") ||
                                     has_error_containing(analyzer, "Undefined") ||
                                     has_error_containing(analyzer, "Cannot resolve") ||
                                     has_error_containing(analyzer, "unknown type");
    REQUIRE_MESSAGE(has_undefined_error, "Error should mention undefined type");

}

/**
 * Test: Type alias conflicts with existing struct name
 */
TEST_CASE("error_type_alias_conflicts_with_struct") {
    TypeAliasFixture fixture;

    const char* source =
        "struct Point { x: int, y: int }\n"
        "type Point = int;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    // Should have error for conflicting name
    size_t const error_count = semantic_analyzer_error_count(analyzer);
    REQUIRE_MESSAGE(error_count > 0, "Should have errors for conflicting type alias");

}

/**
 * Test: Type alias conflicts with existing enum name
 */
TEST_CASE("error_type_alias_conflicts_with_enum") {
    TypeAliasFixture fixture;

    const char* source =
        "enum Color { Red, Green, Blue }\n"
        "type Color = int;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    // Should have error for conflicting name
    size_t const error_count = semantic_analyzer_error_count(analyzer);
    REQUIRE_MESSAGE(error_count > 0, "Should have errors for conflicting type alias with enum");

}

/**
 * Test: Type alias with nullable type
 */
TEST_CASE("valid_nullable_type_alias") {
    TypeAliasFixture fixture;

    const char* source = "type OptionalInt = int?;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    REQUIRE_MESSAGE(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for nullable type alias");

}

/**
 * Test: Type alias with array type
 */
TEST_CASE("valid_array_type_alias") {
    TypeAliasFixture fixture;

    const char* source = "type Numbers = [int];";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    REQUIRE_MESSAGE(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for array type alias");

}

/**
 * Test: Generic type alias with multiple parameters
 */
TEST_CASE("valid_multi_param_generic_type_alias") {
    TypeAliasFixture fixture;

    const char* source = "type Result<T, E> = T;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 1, "Should have 1 declaration");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    REQUIRE_MESSAGE(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for multi-param generic type alias");

}

/**
 * Test: Type alias to struct type
 */
TEST_CASE("valid_struct_type_alias") {
    TypeAliasFixture fixture;

    const char* source =
        "struct Point { x: int, y: int }\n"
        "type Vec2 = Point;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    REQUIRE_MESSAGE(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for struct type alias");

}

/**
 * Test: Type alias to enum type
 */
TEST_CASE("valid_enum_type_alias") {
    TypeAliasFixture fixture;

    const char* source =
        "enum Color { Red, Green, Blue }\n"
        "type RGB = Color;";

    ASTProgram* program = parse_source(source, fixture.arena);
    REQUIRE_MESSAGE(program != nullptr, "Program should be parsed");
    REQUIRE_MESSAGE(program->decl_count == 2, "Should have 2 declarations");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture.type_ctx, fixture.arena);
    REQUIRE_MESSAGE(analyzer != nullptr, "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);

    REQUIRE_MESSAGE(semantic_analyzer_error_count(analyzer) == 0,
                "Should have no errors for enum type alias");

}

