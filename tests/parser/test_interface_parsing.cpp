/**
 * @file testInterface_parsing.cpp
 * @brief Tests for interface declaration parsing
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
        printf("FAILED\n    Expected %d, got %d\n", (int)(b), (int)(a)); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_STR_EQ(a, b) do { \
    if (strcmp((a), (b)) != 0) { \
        printf("FAILED\n    Expected '%s', got '%s'\n", (b), (a)); \
        std::abort(); \
    } \
} while(0)

#define RUN_TEST(name) run_##name()

#define TEST_REPORT() \
    printf("\nTests: %d/%d passed\n", tests_passed, tests_run), \
    ((tests_run == tests_passed) ? 0 : 1)

// Helper to parse interface declaration
static ASTDecl* parse_interface(const char* source, Arena* arena) {

    LLStarParser* parser = llstar_parser_create(source, arena);

    return parser_parse_declaration(&parser);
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
    ASSERT_STR_EQ(decl->as.interface_decl.name, "Animal");
    ASSERT_EQ(decl->as.interface_decl.method_count, 0);
    ASSERT_EQ(decl->as.interface_decl.field_count, 0);
    ASSERT_EQ(decl->as.interface_decl.base_count, 0);

    arena_destroy(arena);
}

/**
 * Test: Interface with method signatures
 */
TEST(interface_with_methods) {
    const char* source =
        "interface Drawable {\n"
        "    func draw();\n"
        "    func move(x: int, y: int);\n"
        "    func getColor() -> string;\n"
        "}";

    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);
    ASSERT_STR_EQ(decl->as.interface_decl.name, "Drawable");
    ASSERT_EQ(decl->as.interface_decl.method_count, 3);

    // Check first method: draw()
    ASSERT_STR_EQ(decl->as.interface_decl.methods[0].name, "draw");
    ASSERT_EQ(decl->as.interface_decl.methods[0].param_count, 0);
    ASSERT(decl->as.interface_decl.methods[0].return_type == nullptr);

    // Check second method: move(x: int, y: int)
    ASSERT_STR_EQ(decl->as.interface_decl.methods[1].name, "move");
    ASSERT_EQ(decl->as.interface_decl.methods[1].param_count, 2);

    // Check third method: getColor() -> string
    ASSERT_STR_EQ(decl->as.interface_decl.methods[2].name, "getColor");
    ASSERT_EQ(decl->as.interface_decl.methods[2].param_count, 0);
    ASSERT(decl->as.interface_decl.methods[2].return_type != nullptr);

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
    ASSERT_EQ(decl->as.interface_decl.field_count, 3);

    // Check fields
    ASSERT_STR_EQ(decl->as.interface_decl.fields[0].name, "name");
    ASSERT(!decl->as.interface_decl.fields[0].is_readonly);

    ASSERT_STR_EQ(decl->as.interface_decl.fields[1].name, "version");
    ASSERT(!decl->as.interface_decl.fields[1].is_readonly);

    ASSERT_STR_EQ(decl->as.interface_decl.fields[2].name, "id");
    ASSERT(decl->as.interface_decl.fields[2].is_readonly);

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
    ASSERT_STR_EQ(decl->as.interface_decl.name, "Dog");
    ASSERT_EQ(decl->as.interface_decl.base_count, 2);

    arena_destroy(arena);
}

/**
 * Test: Generic interface
 */
TEST(generic_interface) {
    const char* source =
        "interface List<T> {\n"
        "    func add(item: T);\n"
        "    func get(index: int) -> T;\n"
        "}";

    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);
    ASSERT_STR_EQ(decl->as.interface_decl.name, "List");
    ASSERT_EQ(decl->as.interface_decl.type_param_count, 1);
    ASSERT_STR_EQ(decl->as.interface_decl.type_params[0].name, "T");
    ASSERT_EQ(decl->as.interface_decl.method_count, 2);

    arena_destroy(arena);
}

/**
 * Test: Static methods in interface
 */
TEST(interface_static_methods) {
    const char* source =
        "interface Factory {\n"
        "    func create() -> Factory;\n"
        "    func build();\n"
        "}";

    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);
    ASSERT_EQ(decl->as.interface_decl.method_count, 2);

    ASSERT(!decl->as.interface_decl.methods[0].is_static);
    ASSERT_STR_EQ(decl->as.interface_decl.methods[0].name, "create");

    // Check instance method
    ASSERT(!decl->as.interface_decl.methods[1].is_static);
    ASSERT_STR_EQ(decl->as.interface_decl.methods[1].name, "build");

    arena_destroy(arena);
}

/**
 * Test: Complex interface with everything
 */
TEST(complex_interface) {
    const char* source =
        "interface Collection<T> : Iterable<T> {\n"
        "    readonly size: int;\n"
        "    func add(item: T);\n"
        "    func remove(item: T) -> bool;\n"
        "    func contains(item: T) -> bool;\n"
        "    func empty() -> Collection<T>;\n"
        "}";

    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    ASSERT(decl != nullptr);
    ASSERT_EQ(decl->type, DECL_INTERFACE);
    ASSERT_STR_EQ(decl->as.interface_decl.name, "Collection");
    ASSERT_EQ(decl->as.interface_decl.type_param_count, 1);
    ASSERT_EQ(decl->as.interface_decl.base_count, 1);
    ASSERT_EQ(decl->as.interface_decl.field_count, 1);
    ASSERT_EQ(decl->as.interface_decl.method_count, 4);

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
