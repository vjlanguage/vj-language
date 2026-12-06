/**
 * @file testInterface_semantic.cpp
 * @brief Tests for interface semantic analysis
 */

#include <doctest/doctest.h>

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>

#include "vj/ast.hpp"
#include "parser/llstar_test_helpers.h"
#include "vj/semantic_analyzer.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
using enum TypeKind;


// Global test state
static Arena* g_arena = nullptr;
static TypeContext* g_type_ctx = nullptr;

// Setup function for tests
static void test_setup(void) {
    g_arena = arena_create(static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE((g_arena != nullptr), "Arena should be created");

    g_type_ctx = static_cast<TypeContext*>(arena_alloc(g_arena, sizeof(TypeContext)));
    REQUIRE_MESSAGE((g_type_ctx != nullptr), "Type context should be allocated");
    REQUIRE_MESSAGE((type_context_init(g_type_ctx, g_arena) == true), "Type context should be initialized");
}

// Teardown function for tests
static void test_teardown(void) {
    if (g_arena) {
        arena_destroy(g_arena);
        g_arena = nullptr;
    }
    g_type_ctx = nullptr;
}

// Helper to parse source code (no assertions)
static ASTProgram* parse_source(const char* source) {
    return test_parse_program_llstar(source, g_arena);
}

/**
 * Test: Valid interface declaration
 */
TEST_CASE("valid_interface") {
    test_setup();
    struct ArenaCleanup { ~ArenaCleanup() { test_teardown(); } } cleanup;

    const char* source =
        "interface Animal { }";

    ASTProgram* program = parse_source(source);
    REQUIRE_MESSAGE((program != nullptr), "Program should be parsed");
    REQUIRE_MESSAGE((program->decl_count > 0), "Should have declarations");

    // Debug: print what declarations we have
    printf("\n    Parsed %zu declarations:\n", program->decl_count);
    for (size_t i = 0; i < program->decl_count; i++) {
        printf("    - Decl %zu: type=%d\n", i,
               static_cast<int>(program->declarations[i]->type));
    }

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE_MESSAGE((analyzer != nullptr), "Semantic analyzer should be created");
    analyzer->source_path = "/source/interface.vj";

    semantic_analyze(analyzer, program);
    struct AnalyzerCleanup { SemanticAnalyzer* analyzer; ~AnalyzerCleanup() { semantic_analyzer_destroy(analyzer); } } analyzer_cleanup{analyzer};

    // Print any errors for debugging
    if (semantic_analyzer_error_count(analyzer) > 0) {
        printf("\n    Errors found:\n");
        size_t const count = semantic_analyzer_error_count(analyzer);
        printf("    Total: %zu\n", count);
        const SemanticError* error = semantic_first_error(analyzer);
        while (error) {
            printf("    - %s (line %u)\n", error->message, error->line);
            error = error->next;
        }
    }

    REQUIRE_MESSAGE((semantic_analyzer_error_count(analyzer) == 0), "Should have no errors");


}

/**
 * Test: Interface with inheritance
 */
TEST_CASE("interface_inheritance") {
    test_setup();
    struct ArenaCleanup { ~ArenaCleanup() { test_teardown(); } } cleanup;

    const char* source =
        "interface Animal {\n"
        "    func speak() -> string;\n"
        "}\n"
        "interface Dog : Animal {\n"
        "    func bark();\n"
        "}";

    ASTProgram* program = parse_source(source);
    REQUIRE_MESSAGE((program != nullptr), "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE_MESSAGE((analyzer != nullptr), "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);
    struct AnalyzerCleanup { SemanticAnalyzer* analyzer; ~AnalyzerCleanup() { semantic_analyzer_destroy(analyzer); } } analyzer_cleanup{analyzer};
    REQUIRE_MESSAGE((semantic_analyzer_error_count(analyzer) == 0), "Should have no errors");

}

/**
 * Test: Undefined base interface
 */
TEST_CASE("undefined_base_interface") {
    test_setup();
    struct ArenaCleanup { ~ArenaCleanup() { test_teardown(); } } cleanup;

    const char* source =
        "interface Dog : Animal {\n"
        "    func bark();\n"
        "}";

    ASTProgram* program = parse_source(source);
    REQUIRE_MESSAGE((program != nullptr), "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE_MESSAGE((analyzer != nullptr), "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);
    struct AnalyzerCleanup { SemanticAnalyzer* analyzer; ~AnalyzerCleanup() { semantic_analyzer_destroy(analyzer); } } analyzer_cleanup{analyzer};
    REQUIRE_MESSAGE((semantic_analyzer_error_count(analyzer) > 0), "Should have error about undefined Animal");

}

/**
 * Test: Duplicate interface declaration
 */
TEST_CASE("duplicate_interface") {
    test_setup();
    struct ArenaCleanup { ~ArenaCleanup() { test_teardown(); } } cleanup;

    const char* source =
        "interface Animal { }\n"
        "interface Animal { }";

    ASTProgram* program = parse_source(source);
    REQUIRE_MESSAGE((program != nullptr), "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE_MESSAGE((analyzer != nullptr), "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);
    struct AnalyzerCleanup { SemanticAnalyzer* analyzer; ~AnalyzerCleanup() { semantic_analyzer_destroy(analyzer); } } analyzer_cleanup{analyzer};
    REQUIRE_MESSAGE((semantic_analyzer_error_count(analyzer) > 0), "Should have error about duplicate declaration");

}

/**
 * Test: Generic interface
 *
 * Tests that interfaces with type parameters can be parsed and analyzed.
 * The fix registers type parameters in scope before resolving method types.
 */
TEST_CASE("generic_interface") {
    test_setup();
    struct ArenaCleanup { ~ArenaCleanup() { test_teardown(); } } cleanup;

    // Test parsing and semantic analysis
    const char* source = "interface List<T> { }";
    ASTProgram* program = parse_source(source);
    REQUIRE_MESSAGE((program != nullptr), "Program should be parsed");
    REQUIRE_MESSAGE((program->decl_count == 1), "Should have 1 declaration");

    ASTDecl const* decl = program->declarations[0];
    REQUIRE_MESSAGE((decl->type == DECL_INTERFACE), "Should be interface declaration");

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    REQUIRE_MESSAGE((interface_decl->type_param_count == 1), "Should have 1 type parameter");

    // Now run semantic analysis (fixed - no longer hangs)
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE_MESSAGE((analyzer != nullptr), "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);
    struct AnalyzerCleanup { SemanticAnalyzer* analyzer; ~AnalyzerCleanup() { semantic_analyzer_destroy(analyzer); } } analyzer_cleanup{analyzer};
    REQUIRE_MESSAGE((semantic_analyzer_error_count(analyzer) == 0), "Should have no errors for generic interface");

    printf("    Generic interface `List<T>` semantic analysis passed!\n");

}

/**
 * Test: Generic interface with methods using type parameter
 *
 * Tests that type parameters can be used in method signatures.
 * The fix registers type parameters in scope before resolving method types.
 */
TEST_CASE("generic_interface_with_methods") {
    test_setup();
    struct ArenaCleanup { ~ArenaCleanup() { test_teardown(); } } cleanup;

    // Test: method with return type T
    const char* source =
        "interface Collection<T> {\n"
        "    func get(index: int) -> T;\n"
        "}";

    printf("    Testing interface with return type T...\n");
    fflush(stdout);

    printf("    Parsing...\n");
    fflush(stdout);
    ASTProgram* program = parse_source(source);
    REQUIRE_MESSAGE((program != nullptr), "Program should be parsed");
    printf("    Parsed OK\n");
    fflush(stdout);

    printf("    Creating analyzer...\n");
    fflush(stdout);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE_MESSAGE((analyzer != nullptr), "Semantic analyzer should be created");
    printf("    Analyzer created\n");
    fflush(stdout);

    printf("    Running semantic_analyze...\n");
    fflush(stdout);
    semantic_analyze(analyzer, program);
    struct AnalyzerCleanup { SemanticAnalyzer* analyzer; ~AnalyzerCleanup() { semantic_analyzer_destroy(analyzer); } } analyzer_cleanup{analyzer};
    printf("    semantic_analyze returned\n");
    fflush(stdout);

    REQUIRE_MESSAGE((semantic_analyzer_error_count(analyzer) == 0), "Should have no errors");

    printf("    Return type T passed!\n");

}

/**
 * Test: Interface data fields are rejected in favor of methods
 */
TEST_CASE("interface_data_fields_rejected") {
    test_setup();
    struct ArenaCleanup { ~ArenaCleanup() { test_teardown(); } } cleanup;

    const char* source =
        "interface Config {\n"
        "    name: string;\n"
        "    version: int;\n"
        "    readonly id: string;\n"
        "}";

    ASTProgram* program = parse_source(source);
    REQUIRE_MESSAGE((program != nullptr), "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE_MESSAGE((analyzer != nullptr), "Semantic analyzer should be created");

    semantic_analyze(analyzer, program);
    struct AnalyzerCleanup { SemanticAnalyzer* analyzer; ~AnalyzerCleanup() { semantic_analyzer_destroy(analyzer); } } analyzer_cleanup{analyzer};
    REQUIRE_MESSAGE((semantic_analyzer_error_count(analyzer) >= 3),
                    "Each interface data field should be rejected in favor of a method");

}

