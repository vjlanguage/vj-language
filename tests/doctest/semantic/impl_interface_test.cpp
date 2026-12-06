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
#include "vj/symbol_table.hpp"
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

TEST_CASE("impl_interface_implicit_method_set") {
    test_setup();

    const char* source =
        "interface Readable { func read() -> int; }\n"
        "interface NamedReadable : Readable { func name() -> string; }\n"
        "struct Reader {}\n"
        "impl Reader {\n"
        "    func read(self: Reader) -> int { return 42; }\n"
        "    func name(self: Reader) -> string { return \"reader\"; }\n"
        "}\n"
        "struct MissingInheritedMethod {}\n"
        "impl MissingInheritedMethod { func name(self: MissingInheritedMethod) -> string { return \"missing\"; } }\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);
    analyzer->source_path = "implicit_interface_method_set.vj";

    semantic_analyze(analyzer, program);
    if (semantic_analyzer_error_count(analyzer) != 0) {
        semantic_print_errors(analyzer);
    }
    REQUIRE(semantic_analyzer_error_count(analyzer) == 0);

    Symbol const* reader = symbol_table_lookup(analyzer->symbol_table, "Reader");
    Symbol const* readable = symbol_table_lookup(analyzer->symbol_table, "Readable");
    Symbol const* named_readable = symbol_table_lookup(analyzer->symbol_table, "NamedReadable");
    Symbol const* missing_inherited =
        symbol_table_lookup(analyzer->symbol_table, "MissingInheritedMethod");
    REQUIRE(reader != nullptr);
    REQUIRE(readable != nullptr);
    REQUIRE(named_readable != nullptr);
    REQUIRE(missing_inherited != nullptr);
    CHECK(type_struct_implements(reader->type, readable->type));
    CHECK(type_struct_implements(reader->type, named_readable->type));
    CHECK_FALSE(type_struct_implements(missing_inherited->type, named_readable->type));

    test_teardown();
}

TEST_CASE("impl_interface_implicit_method_set_rejects_incomplete_or_mismatched_methods") {
    test_setup();

    const char* source =
        "interface Readable { func read() -> int; func close(); }\n"
        "struct MissingClose {}\n"
        "impl MissingClose { func read(self: MissingClose) -> int { return 42; } }\n"
        "struct WrongSignature {}\n"
        "impl WrongSignature { func read(self: WrongSignature) -> string { return \"no\"; } func close(self: WrongSignature) {} }\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);
    analyzer->source_path = "implicit_interface_method_set_negative.vj";

    semantic_analyze(analyzer, program);
    Symbol const* interface_symbol = symbol_table_lookup(analyzer->symbol_table, "Readable");
    Symbol const* missing = symbol_table_lookup(analyzer->symbol_table, "MissingClose");
    Symbol const* wrong = symbol_table_lookup(analyzer->symbol_table, "WrongSignature");
    REQUIRE(interface_symbol != nullptr);
    REQUIRE(missing != nullptr);
    REQUIRE(wrong != nullptr);
    CHECK_FALSE(type_struct_implements(missing->type, interface_symbol->type));
    CHECK_FALSE(type_struct_implements(wrong->type, interface_symbol->type));

    test_teardown();
}

TEST_CASE("impl_interface_implicit_generic_and_variadic_method_sets") {
    test_setup();

    const char* source =
        "interface Reader<T> { func read() -> T; }\n"
        "interface VariadicSink { func write(values: any...); }\n"
        "interface BoxView<T> { func get() -> T; }\n"
        "struct IntReader {}\n"
        "impl IntReader { func read(self: IntReader) -> int { return 42; } }\n"
        "struct GenericBox<T> { value: T }\n"
        "impl<T> GenericBox<T> { func get(self: GenericBox<T>) -> T { return self.value; } }\n"
        "struct FixedSink {}\n"
        "impl FixedSink { func write(self: FixedSink, value: any) {} }\n";

    ASTProgram* program = parse_source(source);
    REQUIRE(program != nullptr);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    REQUIRE(analyzer != nullptr);
    analyzer->source_path = "implicit_generic_interface_method_set.vj";
    semantic_analyze(analyzer, program);
    if (semantic_analyzer_error_count(analyzer) != 0) semantic_print_errors(analyzer);
    REQUIRE(semantic_analyzer_error_count(analyzer) == 0);

    Symbol const* int_reader = symbol_table_lookup(analyzer->symbol_table, "IntReader");
    Symbol const* reader = symbol_table_lookup(analyzer->symbol_table, "Reader");
    Symbol const* generic_box = symbol_table_lookup(analyzer->symbol_table, "GenericBox");
    Symbol const* box_view = symbol_table_lookup(analyzer->symbol_table, "BoxView");
    Symbol const* fixed_sink = symbol_table_lookup(analyzer->symbol_table, "FixedSink");
    Symbol const* variadic_sink = symbol_table_lookup(analyzer->symbol_table, "VariadicSink");
    REQUIRE(int_reader != nullptr);
    REQUIRE(reader != nullptr);
    REQUIRE(generic_box != nullptr);
    REQUIRE(box_view != nullptr);
    REQUIRE(fixed_sink != nullptr);
    REQUIRE(variadic_sink != nullptr);
    Type* int_type = type_int(g_type_ctx);
    Type* reader_args[] = {int_type};
    Type* int_reader_interface = type_instantiate(g_type_ctx, reader->type, reader_args, 1);
    CHECK(type_struct_implements(int_reader->type, int_reader_interface));

    Type* box_args[] = {int_type};
    Type* int_box = type_instantiate(g_type_ctx, generic_box->type, box_args, 1);
    Type* box_view_args[] = {int_type};
    Type* int_box_view = type_instantiate(g_type_ctx, box_view->type, box_view_args, 1);
    REQUIRE(int_box != nullptr);
    REQUIRE(int_box_view != nullptr);
    CHECK(type_struct_implements(int_box, int_box_view));
    CHECK_FALSE(type_struct_implements(fixed_sink->type, variadic_sink->type));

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
    analyzer->source_path = "generic_interface_substitution.vj";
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
    analyzer->source_path = "inherited_generic_interface.vj";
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
    analyzer->source_path = "inherited_generic_interface_contract.vj";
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
