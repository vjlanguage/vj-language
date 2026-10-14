/**
 * @file test_impl_interface.cpp
 * @brief Tests for interface implementation checking in VJ language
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
TEST(basic_impl_parsing) {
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
    TEST_ASSERT(program != nullptr, "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    printf("    Basic impl parsing: errors=%zu\n", error_count);

    test_teardown();
    TEST_PASS();
}

/**
 * Test 2: Impl interface for type syntax parsing
 */
TEST(impl_interface_syntax_parsing) {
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
    TEST_ASSERT(program != nullptr, "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    printf("    Impl Interface for Type syntax: errors=%zu\n", error_count);

    test_teardown();
    TEST_PASS();
}

/**
 * Test 3: Missing interface method should report error
 */
TEST(missing_interface_method) {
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
    TEST_ASSERT(program != nullptr, "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    // Should have error for missing 'erase' method
    printf("    Missing method: errors=%zu (expect >=1)\n", error_count);
    TEST_ASSERT(error_count >= 1, "Should have error for missing 'erase' method");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 4: Unknown interface should report error
 */
TEST(unknown_interface) {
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
    TEST_ASSERT(program != nullptr, "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    // Should have error for unknown interface
    printf("    Unknown interface: errors=%zu (expect >=1)\n", error_count);
    TEST_ASSERT(error_count >= 1, "Should have error for unknown interface");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 5: Method signature mismatch should report error
 */
TEST(method_signature_mismatch) {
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
    TEST_ASSERT(program != nullptr, "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    // Should have error for signature mismatch
    printf("    Signature mismatch: errors=%zu (expect >=1)\n", error_count);
    TEST_ASSERT(error_count >= 1, "Should have error for signature mismatch");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 6: Complete interface implementation should pass
 */
TEST(complete_impl) {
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
    TEST_ASSERT(program != nullptr, "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    printf("    Complete impl: errors=%zu\n", error_count);

    test_teardown();
    TEST_PASS();
}

/**
 * Test 7: Multiple interfaces implementation
 */
TEST(multiple_interfaces) {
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
    TEST_ASSERT(program != nullptr, "Program should be parsed");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");

    semantic_analyze(analyzer, program);
    size_t const error_count = semantic_analyzer_error_count(analyzer);

    printf("    Multiple interfaces: errors=%zu\n", error_count);

    test_teardown();
    TEST_PASS();
}

TEST(generic_interface_substitution) {
    test_setup();
    const char* source =
        "interface Mapper<T> { func map(value: T) -> [T]; }\n"
        "struct IntMapper {}\n"
        "impl Mapper<int> for IntMapper {\n"
        "    func map(value: int) -> [int] { return [value]; }\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Generic interface implementation should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Interface type parameters should substitute into nested method types");
    test_teardown();
    TEST_PASS();
}

TEST(nested_generic_signature_mismatch) {
    test_setup();
    const char* source =
        "interface Mapper<T> { func map(value: T) -> [T]; }\n"
        "struct BadMapper {}\n"
        "impl Mapper<int> for BadMapper {\n"
        "    func map(value: int) -> [string] { return [\"bad\"]; }\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Nested generic mismatch fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) >= 1,
                "Different nested generic arguments must not share a signature");
    test_teardown();
    TEST_PASS();
}

TEST(function_typed_interface_field_mismatch) {
    test_setup();
    const char* source =
        "interface Handler<T> { readonly callback: func(value: T) -> string; }\n"
        "struct BadHandler { readonly callback: func(value: int) -> int }\n"
        "impl Handler<int> for BadHandler {}\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Function-typed field mismatch fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) >= 1,
                "Function-typed interface fields require full signature equality");
    test_teardown();
    TEST_PASS();
}

TEST(interface_generic_arity_mismatch) {
    test_setup();
    const char* source =
        "interface Pair<K, V> { func first() -> K; }\n"
        "struct BrokenPair {}\n"
        "impl Pair<int> for BrokenPair { func first() -> int { return 1; } }\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Generic arity mismatch fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) >= 1,
                "Impl interface type arguments must match interface arity");
    test_teardown();
    TEST_PASS();
}

TEST(duplicate_impl_method) {
    test_setup();
    const char* source =
        "interface Named { func name() -> string; }\n"
        "struct Duplicate {}\n"
        "impl Named for Duplicate {\n"
        "    func name() -> string { return \"one\"; }\n"
        "    func name() -> string { return \"two\"; }\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Duplicate impl method fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) >= 1,
                "Duplicate impl methods must be rejected deterministically");
    test_teardown();
    TEST_PASS();
}

TEST(inherited_generic_interface_contract) {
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
    TEST_ASSERT(program != nullptr, "Inherited generic interface fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    if (semantic_analyzer_error_count(analyzer) != 0) semantic_print_errors(analyzer);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Child impl should satisfy recursively substituted base contracts");
    test_teardown();
    TEST_PASS();
}

TEST(inherited_interface_method_mismatch) {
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
    TEST_ASSERT(program != nullptr, "Inherited mismatch fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) >= 1,
                "Base interface signatures must be validated through inheritance");
    test_teardown();
    TEST_PASS();
}

TEST(duplicate_interface_members) {
    test_setup();
    const char* source =
        "interface Broken {\n"
        "    func value() -> int;\n"
        "    func value() -> int;\n"
        "    readonly item: int;\n"
        "    readonly item: int;\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Duplicate interface member fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) >= 2,
                "Duplicate interface methods and fields must be rejected");
    test_teardown();
    TEST_PASS();
}

TEST(interface_method_field_name_collision) {
    test_setup();
    const char* source =
        "interface Broken { func value() -> int; readonly value: int; }\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Interface name collision fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) >= 1,
                "Interface methods and fields cannot share a member name");
    test_teardown();
    TEST_PASS();
}

TEST(non_interface_base_rejected) {
    test_setup();
    const char* source =
        "struct Concrete {}\n"
        "interface Broken : Concrete {}\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Non-interface base fixture should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) >= 1,
                "Interface inheritance must reject concrete base types");
    test_teardown();
    TEST_PASS();
}

// ============================================================================
// Test Runner
// ============================================================================

int main(void) {
    printf("=== Interface Implementation Tests ===\n\n");

    RUN_TEST(basic_impl_parsing);
    RUN_TEST(impl_interface_syntax_parsing);
    RUN_TEST(missing_interface_method);
    RUN_TEST(unknown_interface);
    RUN_TEST(method_signature_mismatch);
    RUN_TEST(complete_impl);
    RUN_TEST(multiple_interfaces);
    RUN_TEST(generic_interface_substitution);
    RUN_TEST(nested_generic_signature_mismatch);
    RUN_TEST(function_typed_interface_field_mismatch);
    RUN_TEST(interface_generic_arity_mismatch);
    RUN_TEST(duplicate_impl_method);
    RUN_TEST(inherited_generic_interface_contract);
    RUN_TEST(inherited_interface_method_mismatch);
    RUN_TEST(duplicate_interface_members);
    RUN_TEST(interface_method_field_name_collision);
    RUN_TEST(non_interface_base_rejected);

    TEST_END();
}
