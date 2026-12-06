/**
 * @file testInterface_types.cpp
 * @brief Tests for interface type support in VJ language
 *
 * Tests interface as type annotations, type compatibility,
 * and dynamic dispatch infrastructure.
 */

#include <cstring>
#include "doctest/doctest.h"
#include "vj/ast.hpp"
#include "parser/llstar_test_helpers.h"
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
TEST_CASE("create_interface_type") {
    test_setup();

    // Create a simple interface type with no methods
    Type const* iface = type_interface(g_type_ctx, "Drawable", 8, nullptr, 0,  // no methods
                                       nullptr, 0,                             // no fields
                                       nullptr, 0,                             // no base interfaces
                                       nullptr);                               // no decl

    REQUIRE_MESSAGE((iface != nullptr), "Interface should be created");
    REQUIRE_MESSAGE((iface->kind == TYPE_INTERFACE), "Type kind should be TYPE_INTERFACE");
    REQUIRE_MESSAGE((((8) == ((int)iface->as.interface_type.name_length))), "Name length should be 8");
    REQUIRE_MESSAGE(((std::strcmp(("Drawable"), (iface->as.interface_type.name)) == 0)), "Name should be Drawable");
    REQUIRE_MESSAGE((((0) == ((int)iface->as.interface_type.method_count))), "Method count should be 0");
    REQUIRE_MESSAGE((((0) == ((int)iface->as.interface_type.field_count))), "Field count should be 0");

    test_teardown();
}

/**
 * Test 2: Interface with methods
 */
TEST_CASE("interface_with_methods") {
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
    methods[0].is_variadic = false;

    // getArea() -> float
    methods[1].name = "getArea";
    methods[1].name_length = 7;
    methods[1].param_types = nullptr;
    methods[1].param_count = 0;
    methods[1].return_type = type_float(g_type_ctx);
    methods[1].is_static = false;
    methods[1].is_variadic = false;

    Type const* iface =
        type_interface(g_type_ctx, "Shape", 5, methods, 2, nullptr, 0, nullptr, 0, nullptr);

    REQUIRE_MESSAGE((iface != nullptr), "Interface should be created");
    REQUIRE_MESSAGE((iface->kind == TYPE_INTERFACE), "Type kind should be TYPE_INTERFACE");
    REQUIRE_MESSAGE((((2) == ((int)iface->as.interface_type.method_count))), "Should have 2 methods");

    test_teardown();
}

/**
 * Test 3: Interface with fields
 */
TEST_CASE("interface_with_fields") {
    test_setup();

    // Create field signatures
    TypeInterfaceField fields[1];
    fields[0].name = "id";
    fields[0].name_length = 2;
    fields[0].type = type_int(g_type_ctx);
    fields[0].is_readonly = true;

    Type const* iface =
        type_interface(g_type_ctx, "Identifiable", 12, nullptr, 0, fields, 1, nullptr, 0, nullptr);

    REQUIRE_MESSAGE((iface != nullptr), "Interface should be created");
    REQUIRE_MESSAGE((((1) == ((int)iface->as.interface_type.field_count))), "Should have 1 field");

    test_teardown();
}

/**
 * Test 4: Interface inheritance
 */
TEST_CASE("interface_inheritance") {
    test_setup();

    // Create base interface
    Type* base_iface = type_interface(g_type_ctx,
                                      "Base", 4,
                                      nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    // Create derived interface
    Type* base_interfaces[1] = { base_iface };
    Type const* derived_iface = type_interface(g_type_ctx, "Derived", 7, nullptr, 0, nullptr, 0,
                                               base_interfaces, 1, nullptr);

    REQUIRE_MESSAGE((derived_iface != nullptr), "Derived interface should be created");
    REQUIRE_MESSAGE((((1) == ((int)derived_iface->as.interface_type.base_count))), "Should have 1 base");
    REQUIRE_MESSAGE((derived_iface->as.interface_type.base_interfaces[0] == base_iface), "Base should match");

    test_teardown();
}

// ============================================================================
// Test: Interface Type Compatibility
// ============================================================================

/**
 * Test 5: Interface types are equal by name
 */
TEST_CASE("interface_type_equality") {
    test_setup();

    Type const* iface1 =
        type_interface(g_type_ctx, "Drawable", 8, nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    Type const* iface2 =
        type_interface(g_type_ctx, "Drawable", 8, nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    Type const* iface3 =
        type_interface(g_type_ctx, "Printable", 9, nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    // Same name should be equal
    REQUIRE_MESSAGE((type_equal(iface1, iface2)), "Same name interfaces should be equal");

    // Different name should not be equal
    REQUIRE_MESSAGE((!type_equal(iface1, iface3)), "Different name interfaces should not be equal");

    test_teardown();
}

/**
 * Interface runtime identities must be stable across independently allocated
 * equivalent declarations because module bytecode is compiled and cached
 * separately.
 */
TEST_CASE("interface_runtime_id_is_stable_for_equivalent_declarations") {
    test_setup();

    Type const* first = type_interface(g_type_ctx, "StableContract", 14, nullptr, 0, nullptr, 0,
                                       nullptr, 0, nullptr);
    Type const* second = type_interface(g_type_ctx, "StableContract", 14, nullptr, 0, nullptr, 0,
                                        nullptr, 0, nullptr);
    Type const* different = type_interface(g_type_ctx, "DifferentContract", 17, nullptr, 0, nullptr,
                                           0, nullptr, 0, nullptr);

    REQUIRE_MESSAGE(((((int)type_interface_id(first)) == ((int)type_interface_id(second)))), "Equivalent interface declarations must share a runtime identity");
    REQUIRE_MESSAGE((type_interface_id(first) != type_interface_id(different)), "Different interface names must not share a runtime identity");

    test_teardown();
}

/**
 * Test 6: Explicit conformance, not matching fields, establishes the relation
 */
TEST_CASE("struct_implements_interface") {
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

    REQUIRE_MESSAGE((!type_struct_implements_interface(g_compat_checker, strct, iface)),
                    "Matching fields alone must not establish interface conformance");
    REQUIRE_MESSAGE((type_struct_add_interface(g_type_ctx, const_cast<Type*>(strct),
                                               const_cast<Type*>(iface))),
                    "Explicit conformance should register");
    REQUIRE_MESSAGE((type_struct_implements_interface(g_compat_checker, strct, iface)),
                    "Explicitly registered interface should be accepted");

    test_teardown();
}

/**
 * Test 7: Explicit conformance does not require matching field layout
 */
TEST_CASE("struct_missing_field") {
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

    REQUIRE_MESSAGE((type_struct_add_interface(g_type_ctx, const_cast<Type*>(strct),
                                               const_cast<Type*>(iface))),
                    "Explicit conformance should register");
    REQUIRE_MESSAGE((type_struct_implements_interface(g_compat_checker, strct, iface)),
                    "Interface conformance must not depend on concrete field layout");

    test_teardown();
}

/**
 * Test 8: Type compatibility - struct compatible with interface
 */
TEST_CASE("type_compatible_struct_interface") {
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
    REQUIRE_MESSAGE((!type_compatible(iface, strct)), "Matching fields alone must not invent an interface implementation");
    REQUIRE_MESSAGE((type_struct_add_interface(g_type_ctx, strct, iface)), "Explicit interface implementation should register successfully");

    // type_compatible should return true: interface <- struct that implements it
    REQUIRE_MESSAGE((type_compatible(iface, strct)), "Struct should be compatible with interface it implements");

    test_teardown();
}

/**
 * Test 9: type_kind_name for interface
 */
TEST_CASE("type_kind_name_interface") {
    REQUIRE_MESSAGE(((std::strcmp(("interface"), (type_kind_name(TYPE_INTERFACE))) == 0)), "TYPE_INTERFACE kind name should be 'interface'");
}

/**
 * Test 10: type_to_string for interface
 */
TEST_CASE("type_to_string_interface") {
    test_setup();

    Type const* iface =
        type_interface(g_type_ctx, "Comparable", 10, nullptr, 0, nullptr, 0, nullptr, 0, nullptr);

    char buffer[64];
    size_t const len = type_to_string(iface, buffer, sizeof(buffer));

    REQUIRE_MESSAGE((len > 0), "type_to_string should return positive length");
    REQUIRE_MESSAGE(((std::strcmp(("Comparable"), (buffer)) == 0)), "type_to_string should return interface name");

    test_teardown();
}

/**
 * Test 11: Interface type resolution in semantic analyzer
 */
TEST_CASE("interface_type_resolution") {
    test_setup();

    const char* source =
        "interface Drawable {\n"
        "    func draw() -> void;\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    REQUIRE_MESSAGE((program != nullptr), "Program should parse successfully");
    REQUIRE_MESSAGE((program->decl_count >= 1), "Program should have at least one declaration");

    // Create semantic analyzer with default config
    SemanticConfig const config = semantic_config_default();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);
    REQUIRE_MESSAGE((analyzer != nullptr), "Analyzer should be created");

    // Analyze the program
    bool const success = semantic_analyze(analyzer, program);
    REQUIRE_MESSAGE((success), "Semantic analysis should succeed");

    // The interface should be registered in the symbol table
    // and resolvable as a type
    Type const* resolved = semantic_resolve_type(analyzer, "Drawable", 8);
    REQUIRE_MESSAGE((resolved != nullptr), "Interface should be resolvable as type");
    REQUIRE_MESSAGE((resolved->kind == TYPE_INTERFACE), "Resolved type should be TYPE_INTERFACE");

    semantic_analyzer_destroy(analyzer);
    test_teardown();
}

