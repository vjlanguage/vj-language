/**
 * @file test_type_alias_coverage.cpp
 * @brief Extended coverage tests for type alias parsing — pointer types,
 *        function types, nested generics, aliases with structs/enums, etc.
 */

#include "doctest/doctest.h"
#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTTypeExprKind;
extern "C" {
#include "parser/llstar_test_helpers.h"
}


static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

// ============================================================================
// Pointer type aliases
// ============================================================================

TEST_CASE("type_alias_extended_alias_pointer_type") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type IntPtr = *int;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE((decl->type) == (DECL_TYPE_ALIAS));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(strncmp("IntPtr", alias->name, alias->name_length) == 0);
    REQUIRE((alias->aliased_type) != (nullptr));
    REQUIRE((alias->aliased_type->kind) == (AST_TYPE_POINTER));

    arena_destroy(arena);
}

// ============================================================================
// Type alias with struct and enum context
// ============================================================================

TEST_CASE("type_alias_extended_alias_after_enum") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "enum Color { Red, Green, Blue }\n"
        "type Shade = Color;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (2));

    REQUIRE((prog->declarations[0]->type) == (DECL_ENUM));
    REQUIRE((prog->declarations[1]->type) == (DECL_TYPE_ALIAS));

    ASTTypeAliasDecl const* alias = &prog->declarations[1]->as.type_alias;
    REQUIRE(strncmp("Shade", alias->name, alias->name_length) == 0);
    REQUIRE((alias->aliased_type->kind) == (AST_TYPE_NAMED));
    REQUIRE(strncmp("Color", alias->aliased_type->as.named.name, alias->aliased_type->as.named.length) == 0);

    arena_destroy(arena);
}

TEST_CASE("type_alias_extended_alias_in_function_context") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "type ID = int;\n"
        "func getID() -> ID { return 42; }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (2));

    REQUIRE((prog->declarations[0]->type) == (DECL_TYPE_ALIAS));
    REQUIRE((prog->declarations[1]->type) == (DECL_FUNCTION));

    arena_destroy(arena);
}

// ============================================================================
// Multiple generic type params with various aliased types
// ============================================================================

TEST_CASE("type_alias_extended_alias_generic_with_nullable_array") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type MaybeList<T> = [T]?;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE((decl->type) == (DECL_TYPE_ALIAS));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(strncmp("MaybeList", alias->name, alias->name_length) == 0);
    REQUIRE((alias->type_param_count) == (1));
    REQUIRE((alias->aliased_type) != (nullptr));
    // Should be nullable of array
    REQUIRE((alias->aliased_type->kind) == (AST_TYPE_NULLABLE));

    arena_destroy(arena);
}

TEST_CASE("type_alias_extended_alias_no_type_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type Byte = int;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    REQUIRE((alias->type_param_count) == (0));

    arena_destroy(arena);
}

// ============================================================================
// Alias naming edge cases
// ============================================================================

TEST_CASE("type_alias_extended_alias_single_char_name") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type I = int;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    REQUIRE((alias->name_length) == (1));
    REQUIRE(strncmp("I", alias->name, alias->name_length) == 0);

    arena_destroy(arena);
}

TEST_CASE("type_alias_extended_alias_long_name") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type VeryLongTypeAliasNameThatIsStillValid = int;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    REQUIRE(strncmp("VeryLongTypeAliasNameThatIsStillValid", alias->name, alias->name_length) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Alias to primitive types
// ============================================================================

TEST_CASE("type_alias_extended_alias_to_float") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type Real = float;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    REQUIRE(strncmp("Real", alias->name, alias->name_length) == 0);
    REQUIRE((alias->aliased_type->kind) == (AST_TYPE_NAMED));
    REQUIRE(strncmp("float", alias->aliased_type->as.named.name, alias->aliased_type->as.named.length) == 0);

    arena_destroy(arena);
}

TEST_CASE("type_alias_extended_alias_to_bool") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type Flag = bool;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    REQUIRE(strncmp("Flag", alias->name, alias->name_length) == 0);
    REQUIRE((alias->aliased_type->kind) == (AST_TYPE_NAMED));

    arena_destroy(arena);
}

TEST_CASE("type_alias_extended_alias_to_string") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type Name = string;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    REQUIRE(strncmp("Name", alias->name, alias->name_length) == 0);
    REQUIRE((alias->aliased_type->kind) == (AST_TYPE_NAMED));

    arena_destroy(arena);
}

// ============================================================================
// Multiple aliases in sequence
// ============================================================================

TEST_CASE("type_alias_extended_five_aliases_in_sequence") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "type A = int;\n"
        "type B = float;\n"
        "type C = string;\n"
        "type D = bool;\n"
        "type E = A;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (5));

    for (int i = 0; i < 5; i++) {
        REQUIRE((prog->declarations[i]->type) == (DECL_TYPE_ALIAS));
    }

    // Last one chains to first
    ASTTypeAliasDecl const* last = &prog->declarations[4]->as.type_alias;
    REQUIRE(strncmp("E", last->name, last->name_length) == 0);
    REQUIRE(strncmp("A", last->aliased_type->as.named.name, last->aliased_type->as.named.length) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================
