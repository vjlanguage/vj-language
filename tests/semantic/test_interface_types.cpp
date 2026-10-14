/**
 * @file testInterface_types.cpp
 * @brief Tests for interface type support in VJ language
 *
 * Tests interface as type annotations, type compatibility,
 * and dynamic dispatch infrastructure.
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "test.h"
#include "vj/ast.hpp"
#include "../parser/llstar_test_helpers.h"
#include "vj/semantic_analyzer.hpp"
#include "vj/type_compat.hpp"
using enum TypeKind;
#include "vj/arena.hpp"
#include "vj/type.hpp"


// Global test state
static Arena* g_arena = nullptr;
static TypeContext* g_type_ctx = nullptr;
static TypeCompatChecker* g_compat_checker = nullptr;

// Setup function for tests
static void test_setup(void) {
    g_arena = arena_create(static_cast<size_t>(1024) * 1024);
    g_type_ctx = static_cast<TypeContext*>(arena_alloc(g_arena, sizeof(TypeContext)));
    type_context_init(g_type_ctx, g_arena);

    g_compat_checker = static_cast<TypeCompatChecker*>(arena_alloc(g_arena, sizeof(TypeCompatChecker)));
    type_compat_init(g_compat_checker, g_type_ctx, g_arena);
}

// Teardown function for tests
static void test_teardown(void) {
    if (g_compat_checker) {
        type_compat_destroy(g_compat_checker);
        g_compat_checker = nullptr;
    }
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
// Test: TYPE_INTERFACE in Type System
// ============================================================================

/**
 * Test 1: Create basic interface type
 */
TEST(create_interface_type) {
    test_setup();

    // Create a simple interface type with no methods
    Type const* iface = type_interface(g_type_ctx, "Drawable", 8, nullptr, 0,  // no methods
                                       nullptr, 0,                             // no fields
                                       nullptr, 0,                             // no base interfaces
                                       nullptr);                               // no decl

    ASSERT(iface != nullptr, "Interface should be created");
    ASSERT(iface->kind == TYPE_INTERFACE, "Type kind should be TYPE_INTERFACE");
    ASSERT_EQ(8, (int)iface->as.interface_type.name_length, "Name length should be 8");
    ASSERT_STR_EQ("Drawable", iface->as.interface_type.name, "Name should be Drawable");
    ASSERT_EQ(0, (int)iface->as.interface_type.method_count, "Method count should be 0");
    ASSERT_EQ(0, (int)iface->as.interface_type.field_count, "Field count should be 0");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 2: Interface with methods
 */
TEST(interface_with_methods) {
    test_setup();

    // Create method signatures
    TypeInterfaceMethod methods[2];

    // draw() -> void
    methods[0].name = "draw";
    methods[0].name_length = 4;
    methods[0].param_types = nullptr;
    methods[0].param_count = 0;
    methods[0].return_type = type_void(g_type_ctx);
    methods[0].is_static = false;

    // getArea() -> float
    methods[1].name = "getArea";
    methods[1].name_length = 7;
    methods[1].param_types = nullptr;
    methods[1].param_count = 0;
    methods[1].return_type = type_float(g_type_ctx);
    methods[1].is_static = false;

    Type const* iface =
        type_interface(g_type_ctx, "Shape", 5, methods, 2, nullptr, 0, nullptr, 0, nullptr);

    ASSERT(iface != nullptr, "Interface should be created");
    ASSERT(iface->kind == TYPE_INTERFACE, "Type kind should be TYPE_INTERFACE");
    ASSERT_EQ(2, (int)iface->as.interface_type.method_count, "Should have 2 methods");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 3: Interface with fields
 */
TEST(interface_with_fields) {
    test_setup();

    // Create field signatures
    TypeInterfaceField fields[1];
    fields[0].name = "id";
    fields[0].name_length = 2;
    fields[0].type = type_int(g_type_ctx);
    fields[0].is_readonly = true;

    Type const* iface =
        type_interface(g_type_ctx, "Identifiable", 12, nullptr, 0, fields, 1, nullptr, 0, nullptr);

    ASSERT(iface != nullptr, "Interface should be created");
    ASSERT_EQ(1, (int)iface->as.interface_type.field_count, "Should have 1 field");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 4: Interface inheritance
 */
TEST(interface_inheritance) {
    test_setup();

    // Create base interface
    Type* base_iface = type_interface(g_type_ctx,
                                      "Base", 4,
                                      nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    // Create derived interface
    Type* base_interfaces[1] = { base_iface };
    Type const* derived_iface = type_interface(g_type_ctx, "Derived", 7, nullptr, 0, nullptr, 0,
                                               base_interfaces, 1, nullptr);

    ASSERT(derived_iface != nullptr, "Derived interface should be created");
    ASSERT_EQ(1, (int)derived_iface->as.interface_type.base_count, "Should have 1 base");
    ASSERT(derived_iface->as.interface_type.base_interfaces[0] == base_iface, "Base should match");

    test_teardown();
    TEST_PASS();
}

// ============================================================================
// Test: Interface Type Compatibility
// ============================================================================

/**
 * Test 5: Interface types are equal by name
 */
TEST(interface_type_equality) {
    test_setup();

    Type const* iface1 =
        type_interface(g_type_ctx, "Drawable", 8, nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    Type const* iface2 =
        type_interface(g_type_ctx, "Drawable", 8, nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    Type const* iface3 =
        type_interface(g_type_ctx, "Printable", 9, nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    // Same name should be equal
    ASSERT(type_equal(iface1, iface2), "Same name interfaces should be equal");

    // Different name should not be equal
    ASSERT(!type_equal(iface1, iface3), "Different name interfaces should not be equal");

    test_teardown();
    TEST_PASS();
}

/**
 * Interface runtime identities must be stable across independently allocated
 * equivalent declarations because module bytecode is compiled and cached
 * separately.
 */
TEST(interface_runtime_id_is_stable_for_equivalent_declarations) {
    test_setup();

    Type const* first = type_interface(g_type_ctx, "StableContract", 14, nullptr, 0, nullptr, 0,
                                       nullptr, 0, nullptr);
    Type const* second = type_interface(g_type_ctx, "StableContract", 14, nullptr, 0, nullptr, 0,
                                        nullptr, 0, nullptr);
    Type const* different = type_interface(g_type_ctx, "DifferentContract", 17, nullptr, 0, nullptr,
                                           0, nullptr, 0, nullptr);

    ASSERT_EQ((int)type_interface_id(first), (int)type_interface_id(second),
              "Equivalent interface declarations must share a runtime identity");
    ASSERT(type_interface_id(first) != type_interface_id(different),
           "Different interface names must not share a runtime identity");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 6: Struct implements interface (basic field check)
 */
TEST(struct_implements_interface) {
    test_setup();

    // Create interface with one required field
    TypeInterfaceField iface_fields[1];
    iface_fields[0].name = "id";
    iface_fields[0].name_length = 2;
    iface_fields[0].type = type_int(g_type_ctx);
    iface_fields[0].is_readonly = false;

    Type const* iface =
        type_interface(g_type_ctx, "HasId", 5, nullptr, 0, iface_fields, 1, nullptr, 0, nullptr);

    // Create struct with matching field
    TypeField struct_fields[2];
    struct_fields[0].name = "id";
    struct_fields[0].name_length = 2;
    struct_fields[0].type = type_int(g_type_ctx);
    struct_fields[0].is_optional = false;
    struct_fields[0].is_readonly = false;

    struct_fields[1].name = "name";
    struct_fields[1].name_length = 4;
    struct_fields[1].type = type_string(g_type_ctx);
    struct_fields[1].is_optional = false;
    struct_fields[1].is_readonly = false;

    Type const* strct = type_struct(g_type_ctx, "User", 4, struct_fields, 2);

    // Struct should implement interface
    ASSERT(type_struct_implements_interface(g_compat_checker, strct, iface), "Struct with field should implement interface");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 7: Struct missing required field does not implement interface
 */
TEST(struct_missing_field) {
    test_setup();

    // Create interface with required field
    TypeInterfaceField iface_fields[1];
    iface_fields[0].name = "id";
    iface_fields[0].name_length = 2;
    iface_fields[0].type = type_int(g_type_ctx);
    iface_fields[0].is_readonly = false;

    Type const* iface =
        type_interface(g_type_ctx, "HasId", 5, nullptr, 0, iface_fields, 1, nullptr, 0, nullptr);

    // Create struct WITHOUT matching field
    TypeField struct_fields[1];
    struct_fields[0].name = "name";
    struct_fields[0].name_length = 4;
    struct_fields[0].type = type_string(g_type_ctx);
    struct_fields[0].is_optional = false;
    struct_fields[0].is_readonly = false;

    Type const* strct = type_struct(g_type_ctx, "User", 4, struct_fields, 1);

    // Struct should NOT implement interface
    ASSERT(!type_struct_implements_interface(g_compat_checker, strct, iface), "Struct without required field should not implement interface");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 8: Type compatibility - struct compatible with interface
 */
TEST(type_compatible_struct_interface) {
    test_setup();

    // Create interface
    TypeInterfaceField iface_fields[1];
    iface_fields[0].name = "x";
    iface_fields[0].name_length = 1;
    iface_fields[0].type = type_int(g_type_ctx);
    iface_fields[0].is_readonly = false;

    Type* iface = type_interface(g_type_ctx,
                                 "HasX", 4,
                                 nullptr, 0,
                                 iface_fields, 1,
                                 nullptr, 0,
                                 nullptr);

    // Create struct that implements interface
    TypeField struct_fields[1];
    struct_fields[0].name = "x";
    struct_fields[0].name_length = 1;
    struct_fields[0].type = type_int(g_type_ctx);
    struct_fields[0].is_optional = false;
    struct_fields[0].is_readonly = false;

    Type* strct = type_struct(g_type_ctx,
                              "Point", 5,
                              struct_fields, 1);
    ASSERT(!type_compatible(iface, strct),
           "Matching fields alone must not invent an interface implementation");
    ASSERT(type_struct_add_interface(g_type_ctx, strct, iface),
           "Explicit interface implementation should register successfully");

    // type_compatible should return true: interface <- struct that implements it
    ASSERT(type_compatible(iface, strct), "Struct should be compatible with interface it implements");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 9: type_kind_name for interface
 */
TEST(type_kind_name_interface) {
    ASSERT_STR_EQ("interface", type_kind_name(TYPE_INTERFACE), "TYPE_INTERFACE kind name should be 'interface'");
    TEST_PASS();
}

/**
 * Test 10: type_to_string for interface
 */
TEST(type_to_string_interface) {
    test_setup();

    Type const* iface =
        type_interface(g_type_ctx, "Comparable", 10, nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    char buffer[64];
    size_t const len = type_to_string(iface, buffer, sizeof(buffer));

    ASSERT(len > 0, "type_to_string should return positive length");
    ASSERT_STR_EQ("Comparable", buffer, "type_to_string should return interface name");

    test_teardown();
    TEST_PASS();
}

/**
 * Test 11: Interface type resolution in semantic analyzer
 */
TEST(interface_type_resolution) {
    test_setup();

    const char* source =
        "interface Drawable {\n"
        "    func draw() -> void;\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "Program should parse successfully");
    ASSERT(program->decl_count >= 1, "Program should have at least one declaration");

    // Create semantic analyzer with default config
    SemanticConfig const config = semantic_config_default();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);
    ASSERT(analyzer != nullptr, "Analyzer should be created");

    // Analyze the program
    bool const success = semantic_analyze(analyzer, program);
    ASSERT(success, "Semantic analysis should succeed");

    // The interface should be registered in the symbol table
    // and resolvable as a type
    Type const* resolved = semantic_resolve_type(analyzer, "Drawable", 8);
    ASSERT(resolved != nullptr, "Interface should be resolvable as type");
    ASSERT(resolved->kind == TYPE_INTERFACE, "Resolved type should be TYPE_INTERFACE");

    semantic_analyzer_destroy(analyzer);
    test_teardown();
    TEST_PASS();
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("=== Interface Types Tests ===\n\n");

    RUN_TEST(create_interface_type);
    RUN_TEST(interface_with_methods);
    RUN_TEST(interface_with_fields);
    RUN_TEST(interface_inheritance);
    RUN_TEST(interface_type_equality);
    RUN_TEST(struct_implements_interface);
    RUN_TEST(struct_missing_field);
    RUN_TEST(type_compatible_struct_interface);
    RUN_TEST(type_kind_name_interface);
    RUN_TEST(type_to_string_interface);
    RUN_TEST(interface_type_resolution);

    TEST_SUITE_END();
}
