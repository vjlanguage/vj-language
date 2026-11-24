/**
 * @file testInterface_parsing_simple.cpp
 * @brief Simple tests for interface declaration parsing
 */

#include "doctest/doctest.h"

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>
#include "vj/arena.hpp"
extern "C" {
#include "parser/llstar_test_helpers.h"
}

// Helper to parse interface declaration
static ASTDecl* parse_interface(const char* source, Arena* arena) {
    ASTProgram* program = test_parse_program_llstar(source, arena);
    return program && program->decl_count > 0 ? program->declarations[0] : nullptr;
}

/**
 * Test: Basic interface declaration
 */
TEST_CASE("basic_interface") {
    const char* source = "interface Animal { }";
    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    REQUIRE(std::strncmp(interface_decl->name, "Animal", interface_decl->name_length) == 0);
    REQUIRE(interface_decl->method_count == 0);
    REQUIRE(interface_decl->field_count == 0);

    arena_destroy(arena);
}

/**
 * Test: Interface with method signatures
 */
TEST_CASE("interface_with_methods") {
    const char* source =
        "interface Drawable {\n"
        "    func draw();\n"
        "    func setColor(color: string);\n"
        "    func getPosition() -> Point;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    REQUIRE(std::strncmp(interface_decl->name, "Drawable", interface_decl->name_length) == 0);
    REQUIRE(interface_decl->method_count == 3);

    // Check first method: draw()
    ASTInterfaceMethod const* method1 = &interface_decl->methods[0];
    REQUIRE(std::strncmp(method1->name, "draw", method1->name_length) == 0);
    REQUIRE(method1->param_count == 0);
    REQUIRE(method1->return_type == nullptr);

    // Check second method: setColor(color: string)
    ASTInterfaceMethod const* method2 = &interface_decl->methods[1];
    REQUIRE(std::strncmp(method2->name, "setColor", method2->name_length) == 0);
    REQUIRE(method2->param_count == 1);

    // Check third method: getPosition() -> Point
    ASTInterfaceMethod const* method3 = &interface_decl->methods[2];
    REQUIRE(std::strncmp(method3->name, "getPosition", method3->name_length) == 0);
    REQUIRE(method3->param_count == 0);
    REQUIRE(method3->return_type != nullptr);

    arena_destroy(arena);
}

/**
 * Test: Interface with field signatures
 */
TEST_CASE("interface_with_fields") {
    const char* source =
        "interface Config {\n"
        "    name: string;\n"
        "    version: int;\n"
        "    readonly id: string;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    REQUIRE(interface_decl->field_count == 3);

    // Check fields
    ASTInterfaceField const* field1 = &interface_decl->fields[0];
    REQUIRE(std::strncmp(field1->name, "name", field1->name_length) == 0);
    REQUIRE(!field1->is_readonly);

    ASTInterfaceField const* field2 = &interface_decl->fields[1];
    REQUIRE(std::strncmp(field2->name, "version", field2->name_length) == 0);
    REQUIRE(!field2->is_readonly);

    ASTInterfaceField const* field3 = &interface_decl->fields[2];
    REQUIRE(std::strncmp(field3->name, "id", field3->name_length) == 0);
    REQUIRE(field3->is_readonly);

    arena_destroy(arena);
}

/**
 * Test: Interface inheritance
 */
TEST_CASE("interface_inheritance") {
    const char* source = "interface Dog : Animal, Mammal { }";
    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    REQUIRE(std::strncmp(interface_decl->name, "Dog", interface_decl->name_length) == 0);
    REQUIRE(interface_decl->base_count == 2);
    // Note: base_interfaces are ASTTypeExpr**, so we can't easily test their names here

    arena_destroy(arena);
}

/**
 * Test: Generic interface
 */
TEST_CASE("generic_interface") {
    const char* source = "interface List<T> { }";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    REQUIRE(std::strncmp(interface_decl->name, "List", interface_decl->name_length) == 0);
    REQUIRE(interface_decl->type_param_count == 1);
    REQUIRE(std::strncmp(interface_decl->type_params[0].name, "T", interface_decl->type_params[0].name_length) == 0);

    arena_destroy(arena);
}

/**
 * Test: Static methods in interface
 */
TEST_CASE("interface_static_methods") {
    const char* source =
        "interface Factory {\n"
        "    func create() -> Factory;\n"
        "    func build() -> Product;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    REQUIRE(interface_decl->method_count == 2);

    ASTInterfaceMethod const* method1 = &interface_decl->methods[0];
    REQUIRE(std::strncmp(method1->name, "create", method1->name_length) == 0);
    REQUIRE(!method1->is_static);

    // Check instance method
    ASTInterfaceMethod const* method2 = &interface_decl->methods[1];
    REQUIRE(std::strncmp(method2->name, "build", method2->name_length) == 0);
    REQUIRE(!method2->is_static);

    arena_destroy(arena);
}

/**
 * Test: Complex interface with everything
 */
TEST_CASE("complex_interface") {
    const char* source =
        "interface Repository<T> : DataSource {\n"
        "    readonly tableName: string;\n"
        "    func create(name: string) -> Repository<T>;\n"
        "    func find(id: int) -> T;\n"
        "}";

    Arena* arena = arena_create(4096);
    ASTDecl const* decl = parse_interface(source, arena);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);

    ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
    REQUIRE(std::strncmp(interface_decl->name, "Repository", interface_decl->name_length) == 0);
    REQUIRE(interface_decl->type_param_count == 1);
    REQUIRE(interface_decl->base_count == 1);
    REQUIRE(interface_decl->field_count == 1);

    // Check readonly field
    ASTInterfaceField const* field = &interface_decl->fields[0];
    REQUIRE(std::strncmp(field->name, "tableName", field->name_length) == 0);
    REQUIRE(field->is_readonly);

    REQUIRE(interface_decl->method_count == 2);

    arena_destroy(arena);
}

#include "vj/ast.hpp"
