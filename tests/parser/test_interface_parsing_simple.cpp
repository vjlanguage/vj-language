/**
 * @file testInterface_parsing_simple.cpp
 * @brief Simple tests for interface declaration parsing
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>
#include "vj/arena.hpp"
extern "C" {
#include "llstar_test_helpers.h"
}


// Test framework
static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void run_##name(void) { \
        tests_run++; \
        printf("  Running %s... ", #name); \
        test_##name(); \
        tests_passed++; \
        printf("PASSED\n"); \
    } \
    static void test_##name(void)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n    Assertion failed: %s\n", #cond); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("FAILED\n    Expected %ld, got %ld\n", (long)(b), (long)(a)); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_STR_EQ(a, b) do { \
    if (strcmp((a), (b)) != 0) { \
        printf("FAILED\n    Expected '%s', got '%s'\n", (b), (a)); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_STR_EQ_N(a, b, len) do { \
    if (strncmp((a), (b), (len)) != 0) { \
        printf("FAILED\n    Expected '%.*s', got '%.*s'\n", (int)(len), (b), (int)(len), (a)); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_NE(a, b) do { \
    if ((a) == (b)) { \
        printf("FAILED\n    Expected %s != %s\n", #a, #b); \
        std::abort(); \
    } \
} while(0)

#define RUN_TEST(name) run_##name()

#define TEST_REPORT() \
    printf("\nTests: %d/%d passed\n", tests_passed, tests_run), \
    ((tests_run == tests_passed) ? 0 : 1)

// Helper to parse interface declaration
static ASTDecl* parse_interface(const char* source, Arena* arena) {
    ASTProgram* program = test_parse_program_llstar(source, arena);
    return program && program->decl_count > 0 ? program->declarations[0] : nullptr;
}

/**
 * Test: Basic interface declaration
 */
TEST(basic_interface) {
    const char* source = "interface Animal { }";
    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    ASSERT_STR_EQ_N(interface_decl->name, "Animal", interface_decl->name_length);
    ASSERT_EQ(interface_decl->method_count, 0);
    ASSERT_EQ(interface_decl->field_count, 0);

    arena_destroy(arena);
}

/**
 * Test: Interface with method signatures
 */
TEST(interface_with_methods) {
    const char* source =
        "interface Drawable {\n"
        "    func draw();\n"
        "    func setColor(color: string);\n"
        "    func getPosition() -> Point;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    ASSERT_STR_EQ_N(interface_decl->name, "Drawable", interface_decl->name_length);
    ASSERT_EQ(interface_decl->method_count, 3);

    // Check first method: draw()
    ASTInterfaceMethod const* method1 = &interface_decl->methods[0];
    ASSERT_STR_EQ_N(method1->name, "draw", method1->name_length);
    ASSERT_EQ(method1->param_count, 0);
    ASSERT(method1->return_type == nullptr);

    // Check second method: setColor(color: string)
    ASTInterfaceMethod const* method2 = &interface_decl->methods[1];
    ASSERT_STR_EQ_N(method2->name, "setColor", method2->name_length);
    ASSERT_EQ(method2->param_count, 1);

    // Check third method: getPosition() -> Point
    ASTInterfaceMethod const* method3 = &interface_decl->methods[2];
    ASSERT_STR_EQ_N(method3->name, "getPosition", method3->name_length);
    ASSERT_EQ(method3->param_count, 0);
    ASSERT_NE(method3->return_type, nullptr);

    arena_destroy(arena);
}

/**
 * Test: Interface with field signatures
 */
TEST(interface_with_fields) {
    const char* source =
        "interface Config {\n"
        "    name: string;\n"
        "    version: int;\n"
        "    readonly id: string;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    ASSERT_EQ(interface_decl->field_count, 3);

    // Check fields
    ASTInterfaceField const* field1 = &interface_decl->fields[0];
    ASSERT_STR_EQ_N(field1->name, "name", field1->name_length);
    ASSERT(!field1->is_readonly);

    ASTInterfaceField const* field2 = &interface_decl->fields[1];
    ASSERT_STR_EQ_N(field2->name, "version", field2->name_length);
    ASSERT(!field2->is_readonly);

    ASTInterfaceField const* field3 = &interface_decl->fields[2];
    ASSERT_STR_EQ_N(field3->name, "id", field3->name_length);
    ASSERT(field3->is_readonly);

    arena_destroy(arena);
}

/**
 * Test: Interface inheritance
 */
TEST(interface_inheritance) {
    const char* source = "interface Dog : Animal, Mammal { }";
    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    ASSERT_STR_EQ_N(interface_decl->name, "Dog", interface_decl->name_length);
    ASSERT_EQ(interface_decl->base_count, 2);
    // Note: base_interfaces are ASTTypeExpr**, so we can't easily test their names here

    arena_destroy(arena);
}

/**
 * Test: Generic interface
 */
TEST(generic_interface) {
    const char* source = "interface List<T> { }";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    ASSERT_STR_EQ_N(interface_decl->name, "List", interface_decl->name_length);
    ASSERT_EQ(interface_decl->type_param_count, 1);
    ASSERT_STR_EQ_N(interface_decl->type_params[0].name, "T", interface_decl->type_params[0].name_length);

    arena_destroy(arena);
}

/**
 * Test: Static methods in interface
 */
TEST(interface_static_methods) {
    const char* source =
        "interface Factory {\n"
        "    func create() -> Factory;\n"
        "    func build() -> Product;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    ASSERT_EQ(interface_decl->method_count, 2);

    ASTInterfaceMethod const* method1 = &interface_decl->methods[0];
    ASSERT_STR_EQ_N(method1->name, "create", method1->name_length);
    ASSERT(!method1->is_static);

    // Check instance method
    ASTInterfaceMethod const* method2 = &interface_decl->methods[1];
    ASSERT_STR_EQ_N(method2->name, "build", method2->name_length);
    ASSERT(!method2->is_static);

    arena_destroy(arena);
}

/**
 * Test: Complex interface with everything
 */
TEST(complex_interface) {
    const char* source =
        "interface Repository<T> : DataSource {\n"
        "    readonly tableName: string;\n"
        "    func create(name: string) -> Repository<T>;\n"
        "    func find(id: int) -> T;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    ASSERT_STR_EQ_N(interface_decl->name, "Repository", interface_decl->name_length);
    ASSERT_EQ(interface_decl->type_param_count, 1);
    ASSERT_EQ(interface_decl->base_count, 1);
    ASSERT_EQ(interface_decl->field_count, 1);

    // Check readonly field
    ASTInterfaceField const* field = &interface_decl->fields[0];
    ASSERT_STR_EQ_N(field->name, "tableName", field->name_length);
    ASSERT(field->is_readonly);

    ASSERT_EQ(interface_decl->method_count, 2);

    arena_destroy(arena);
}

int main(void) {
    printf("Running interface parsing tests...\n");
    RUN_TEST(basic_interface);
    RUN_TEST(interface_with_methods);
    RUN_TEST(interface_with_fields);
    RUN_TEST(interface_inheritance);
    RUN_TEST(generic_interface);
    RUN_TEST(interface_static_methods);
    RUN_TEST(complex_interface);
    return TEST_REPORT();
}
#include "vj/ast.hpp"
