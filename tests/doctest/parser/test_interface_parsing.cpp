/**
 * @file testInterface_parsing.cpp
 * @brief Tests for interface declaration parsing
 */

#include "doctest/doctest.h"

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>
#include <string_view>
#include "vj/arena.hpp"
extern "C" {
#include "parser/llstar_test_helpers.h"
}

static bool name_equals(const char* name, size_t length, std::string_view expected) {
    return name != nullptr && std::string_view(name, length) == expected;
}

// Helper to parse interface declaration
static ASTDecl* parse_interface(const char* source, Arena* arena) {

    LLStarParser* parser = llstar_parser_create(source, arena);

    return reinterpret_cast<ASTDecl*>(llstar_parse_declaration(parser));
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
    REQUIRE(name_equals(decl->as.interface_decl.name, decl->as.interface_decl.name_length, "Animal"));
    REQUIRE(decl->as.interface_decl.method_count == 0);
    REQUIRE(decl->as.interface_decl.field_count == 0);
    REQUIRE(decl->as.interface_decl.base_count == 0);

    arena_destroy(arena);
}

/**
 * Test: Interface with method signatures
 */
TEST_CASE("interface_with_methods") {
    const char* source =
        "interface Drawable {\n"
        "    func draw();\n"
        "    func move(x: int, y: int);\n"
        "    func getColor() -> string;\n"
        "}";

    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);
    REQUIRE(name_equals(decl->as.interface_decl.name, decl->as.interface_decl.name_length, "Drawable"));
    REQUIRE(decl->as.interface_decl.method_count == 3);

    // Check first method: draw()
    REQUIRE(name_equals(decl->as.interface_decl.methods[0].name, decl->as.interface_decl.methods[0].name_length, "draw"));
    REQUIRE(decl->as.interface_decl.methods[0].param_count == 0);
    REQUIRE(decl->as.interface_decl.methods[0].return_type == nullptr);

    // Check second method: move(x: int, y: int)
    REQUIRE(name_equals(decl->as.interface_decl.methods[1].name, decl->as.interface_decl.methods[1].name_length, "move"));
    REQUIRE(decl->as.interface_decl.methods[1].param_count == 2);

    // Check third method: getColor() -> string
    REQUIRE(name_equals(decl->as.interface_decl.methods[2].name, decl->as.interface_decl.methods[2].name_length, "getColor"));
    REQUIRE(decl->as.interface_decl.methods[2].param_count == 0);
    REQUIRE(decl->as.interface_decl.methods[2].return_type != nullptr);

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
    REQUIRE(decl->as.interface_decl.field_count == 3);

    // Check fields
    REQUIRE(name_equals(decl->as.interface_decl.fields[0].name, decl->as.interface_decl.fields[0].name_length, "name"));
    REQUIRE(!decl->as.interface_decl.fields[0].is_readonly);

    REQUIRE(name_equals(decl->as.interface_decl.fields[1].name, decl->as.interface_decl.fields[1].name_length, "version"));
    REQUIRE(!decl->as.interface_decl.fields[1].is_readonly);

    REQUIRE(name_equals(decl->as.interface_decl.fields[2].name, decl->as.interface_decl.fields[2].name_length, "id"));
    REQUIRE(decl->as.interface_decl.fields[2].is_readonly);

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
    REQUIRE(name_equals(decl->as.interface_decl.name, decl->as.interface_decl.name_length, "Dog"));
    REQUIRE(decl->as.interface_decl.base_count == 2);

    arena_destroy(arena);
}

/**
 * Test: Generic interface
 */
TEST_CASE("generic_interface") {
    const char* source =
        "interface List<T> {\n"
        "    func add(item: T);\n"
        "    func get(index: int) -> T;\n"
        "}";

    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);
    REQUIRE(name_equals(decl->as.interface_decl.name, decl->as.interface_decl.name_length, "List"));
    REQUIRE(decl->as.interface_decl.type_param_count == 1);
    REQUIRE(name_equals(decl->as.interface_decl.type_params[0].name, decl->as.interface_decl.type_params[0].name_length, "T"));
    REQUIRE(decl->as.interface_decl.method_count == 2);

    arena_destroy(arena);
}

/**
 * Test: Static methods in interface
 */
TEST_CASE("interface_static_methods") {
    const char* source =
        "interface Factory {\n"
        "    func create() -> Factory;\n"
        "    func build();\n"
        "}";

    Arena* arena = arena_create(4096);

    ASTDecl const* decl = parse_interface(source, arena);
    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);
    REQUIRE(decl->as.interface_decl.method_count == 2);

    REQUIRE(!decl->as.interface_decl.methods[0].is_static);
    REQUIRE(name_equals(decl->as.interface_decl.methods[0].name, decl->as.interface_decl.methods[0].name_length, "create"));

    // Check instance method
    REQUIRE(!decl->as.interface_decl.methods[1].is_static);
    REQUIRE(name_equals(decl->as.interface_decl.methods[1].name, decl->as.interface_decl.methods[1].name_length, "build"));

    arena_destroy(arena);
}

/**
 * Test: Complex interface with everything
 */
TEST_CASE("complex_interface") {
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
    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_INTERFACE);
    REQUIRE(name_equals(decl->as.interface_decl.name, decl->as.interface_decl.name_length, "Collection"));
    REQUIRE(decl->as.interface_decl.type_param_count == 1);
    REQUIRE(decl->as.interface_decl.base_count == 1);
    REQUIRE(decl->as.interface_decl.field_count == 1);
    REQUIRE(decl->as.interface_decl.method_count == 4);

    arena_destroy(arena);
}

#include "vj/ast.hpp"
