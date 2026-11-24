/**
 * @file test_impl_interface.cpp
 * @brief Tests for interface implementation checking in VJ language
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "doctest/doctest.h"
#include "vj/ast.hpp"
#include "parser/llstar_test_helpers.h"
#include "vj/semantic_analyzer.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"


// Global test state
static Arena* g_arena = nullptr;
static TypeContext* g_type_ctx = nullptr;

// Setup function for tests
static void test_setup(void) {
    g_arena = arena_create(static_cast<size_t>(1024) * 1024);
    g_type_ctx = static_cast<TypeContext*>(arena_alloc(g_arena, sizeof(TypeContext)));
    type_context_init(g_type_ctx, g_arena);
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

// ============================================================================
// Test Cases
// ============================================================================

/**
 * Test 1: Basic impl block parsing (without interface)
 */
TEST_CASE("impl_interface_basic_impl_parsing") {
    test_setup();

    const char* source =
        "struct Point {\n"
        "    x: int,\n"
        "    y: int\n"
        "}\n"
        "\n"
        "impl Point {\n"
        "    func new(x: int, y: int) -> Point {\n"
        "        return Point { x: x, y: y };\n"
        "    }\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    printf("    Basic impl parsing: errors=%zu\n", error_count);

    test_teardown();
    
}

/**
 * Test 2: Impl interface for type syntax parsing
 */
TEST_CASE("impl_interface_impl_interface_syntax_parsing") {
    test_setup();

    const char* source =
        "interface Drawable {\n"
        "    func draw();\n"
        "}\n"
        "\n"
        "struct Circle {\n"
        "    radius: float\n"
        "}\n"
        "\n"
        "impl Drawable for Circle {\n"
        "    func draw() {\n"
        "    }\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    printf("    Impl Interface for Type syntax: errors=%zu\n", error_count);

    test_teardown();
    
}

/**
 * Test 3: Missing interface method should report error
 */
TEST_CASE("impl_interface_missing_interface_method") {
    test_setup();

    const char* source =
        "interface Drawable {\n"
        "    func draw();\n"
        "    func erase();\n"
        "}\n"
        "\n"
        "struct Circle {\n"
        "    radius: float\n"
        "}\n"
        "\n"
        "impl Drawable for Circle {\n"
        "    func draw() {\n"
        "    }\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    // Should have error for missing 'erase' method
    printf("    Missing method: errors=%zu (expect >=1)\n", error_count);
    REQUIRE(error_count >= 1);

    test_teardown();
    
}

/**
 * Test 4: Unknown interface should report error
 */
TEST_CASE("impl_interface_unknown_interface") {
    test_setup();

    const char* source =
        "struct Circle {\n"
        "    radius: float\n"
        "}\n"
        "\n"
        "impl UnknownInterface for Circle {\n"
        "    func draw() {\n"
        "    }\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    // Should have error for unknown interface
    printf("    Unknown interface: errors=%zu (expect >=1)\n", error_count);
    REQUIRE(error_count >= 1);

    test_teardown();
    
}

/**
 * Test 5: Method signature mismatch should report error
 */
TEST_CASE("impl_interface_method_signature_mismatch") {
    test_setup();

    const char* source =
        "interface Calculator {\n"
        "    func add(a: int, b: int) -> int;\n"
        "}\n"
        "\n"
        "struct SimpleCalc {\n"
        "}\n"
        "\n"
        "impl Calculator for SimpleCalc {\n"
        "    func add(a: float) -> int {\n"
        "        return 0;\n"
        "    }\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    // Should have error for signature mismatch
    printf("    Signature mismatch: errors=%zu (expect >=1)\n", error_count);
    REQUIRE(error_count >= 1);

    test_teardown();
    
}

/**
 * Test 6: Complete interface implementation should pass
 */
TEST_CASE("impl_interface_complete_impl") {
    test_setup();

    const char* source =
        "interface Animal {\n"
        "    func speak();\n"
        "    func eat();\n"
        "}\n"
        "\n"
        "struct Dog {\n"
        "    name: string\n"
        "}\n"
        "\n"
        "impl Animal for Dog {\n"
        "    func speak() {\n"
        "    }\n"
        "    func eat() {\n"
        "    }\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    printf("    Complete impl: errors=%zu\n", error_count);

    test_teardown();
    
}

/**
 * Test 7: Multiple interfaces implementation
 */
TEST_CASE("impl_interface_multiple_interfaces") {
    test_setup();

    const char* source =
        "interface Printable {\n"
        "    func print();\n"
        "}\n"
        "\n"
        "interface Comparable {\n"
        "    func compare() -> int;\n"
        "}\n"
        "\n"
        "struct Item {\n"
        "    value: int\n"
        "}\n"
        "\n"
        "impl Printable for Item {\n"
        "    func print() {\n"
        "    }\n"
        "}\n"
        "\n"
        "impl Comparable for Item {\n"
        "    func compare() -> int {\n"
        "        return 0;\n"
        "    }\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    printf("    Multiple interfaces: errors=%zu\n", error_count);

    test_teardown();
    
}

TEST_CASE("impl_interface_generic_interface_substitution") {
    test_setup();
    const char* source =
        "interface Mapper<T> { func map(value: T) -> [T]; }\n"
        "struct IntMapper {}\n"
        "impl Mapper<int> for IntMapper {\n"
        "    func map(value: int) -> [int] { return [value]; }\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) == 0);
    test_teardown();
    
}

TEST_CASE("impl_interface_nested_generic_signature_mismatch") {
    test_setup();
    const char* source =
        "interface Mapper<T> { func map(value: T) -> [T]; }\n"
        "struct BadMapper {}\n"
        "impl Mapper<int> for BadMapper {\n"
        "    func map(value: int) -> [string] { return [\"bad\"]; }\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) >= 1);
    test_teardown();
    
}

TEST_CASE("impl_interface_function_typed_interface_field_mismatch") {
    test_setup();
    const char* source =
        "interface Handler<T> { readonly callback: func(value: T) -> string; }\n"
        "struct BadHandler { readonly callback: func(value: int) -> int }\n"
        "impl Handler<int> for BadHandler {}\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) >= 1);
    test_teardown();
    
}

TEST_CASE("impl_interface_interface_generic_arity_mismatch") {
    test_setup();
    const char* source =
        "interface Pair<K, V> { func first() -> K; }\n"
        "struct BrokenPair {}\n"
        "impl Pair<int> for BrokenPair { func first() -> int { return 1; } }\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) >= 1);
    test_teardown();
    
}

TEST_CASE("impl_interface_duplicate_impl_method") {
    test_setup();
    const char* source =
        "interface Named { func name() -> string; }\n"
        "struct Duplicate {}\n"
        "impl Named for Duplicate {\n"
        "    func name() -> string { return \"one\"; }\n"
        "    func name() -> string { return \"two\"; }\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) >= 1);
    test_teardown();
    
}

TEST_CASE("impl_interface_inherited_generic_interface_contract") {
    test_setup();
    const char* source =
        "interface Base<T> { func base(value: T) -> T; }\n"
        "interface Child<T> : Base<[T]> { func child(value: T) -> T; }\n"
        "struct Complete {}\n"
        "impl Child<int> for Complete {\n"
        "    func base(value: [int]) -> [int] { return value; }\n"
        "    func child(value: int) -> int { return value; }\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    if (semantic_analyzer_error_count(analyzer) != 0) semantic_print_errors(analyzer);
    REQUIRE(semantic_analyzer_error_count(analyzer) == 0);
    test_teardown();
    
}

TEST_CASE("impl_interface_inherited_interface_method_mismatch") {
    test_setup();
    const char* source =
        "interface Base<T> { func base(value: T) -> T; }\n"
        "interface Child<T> : Base<[T]> { func child(value: T) -> T; }\n"
        "struct Incomplete {}\n"
        "impl Child<int> for Incomplete {\n"
        "    func base(value: [string]) -> [string] { return value; }\n"
        "    func child(value: int) -> int { return value; }\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) >= 1);
    test_teardown();
    
}

TEST_CASE("impl_interface_duplicate_interface_members") {
    test_setup();
    const char* source =
        "interface Broken {\n"
        "    func value() -> int;\n"
        "    func value() -> int;\n"
        "    readonly item: int;\n"
        "    readonly item: int;\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) >= 2);
    test_teardown();
    
}

TEST_CASE("impl_interface_interface_method_field_name_collision") {
    test_setup();
    const char* source =
        "interface Broken { func value() -> int; readonly value: int; }\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) >= 1);
    test_teardown();
    
}

TEST_CASE("impl_interface_non_interface_base_rejected") {
    test_setup();
    const char* source =
        "struct Concrete {}\n"
        "interface Broken : Concrete {}\n";
    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    REQUIRE(semantic_analyzer_error_count(analyzer) >= 1);
    test_teardown();
    
}

// ============================================================================
// Test Runner
// ============================================================================
