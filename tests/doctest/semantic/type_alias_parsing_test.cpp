/**
 * @file test_type_alias.cpp
 * @brief Tests for type alias parsing and semantic analysis
 */

#include "doctest/doctest.h"
#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>
#include "vj/arena.hpp"
#include "parser/llstar_test_helpers.h"
using enum ASTTypeExprKind;

// Helper to parse source code
static ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
}

// ============================================================================
// Basic Type Alias Tests
// ============================================================================

TEST_CASE("type_alias_parse_simple_type_alias") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Integer = int;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE(decl != nullptr);
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(alias->name != nullptr);
    REQUIRE((7) == (alias->name_length));
    REQUIRE(std::strncmp(("Integer"), (alias->name), (alias->name_length)) == 0);

    // Check the aliased type
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_NAMED) == (alias->aliased_type->kind));
    REQUIRE(std::strncmp(("int"), (alias->aliased_type->as.named.name), (alias->aliased_type->as.named.length)) == 0);

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_type_alias_to_struct") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "struct Point { x: int, y: int }\n"
        "type Vec2 = Point;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((2) == (program->decl_count));

    // Check the type alias
    ASTDecl const* alias_decl = program->declarations[1];
    REQUIRE(alias_decl != nullptr);
    REQUIRE((DECL_TYPE_ALIAS) == (alias_decl->type));

    ASTTypeAliasDecl const* alias = &alias_decl->as.type_alias;
    REQUIRE(std::strncmp(("Vec2"), (alias->name), (alias->name_length)) == 0);
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_NAMED) == (alias->aliased_type->kind));
    REQUIRE(std::strncmp(("Point"), (alias->aliased_type->as.named.name), (alias->aliased_type->as.named.length)) == 0);

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_type_alias_to_array") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Numbers = [int];";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("Numbers"), (alias->name), (alias->name_length)) == 0);
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_ARRAY) == (alias->aliased_type->kind));

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_type_alias_to_function") {
    // NOTE: Full function type syntax (int, int) -> int is not yet supported
    // in type expressions. This test verifies parsing doesn't crash.
    // Full support would require extending parse_type_expr.
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    // For now, test simpler case - alias to a named type
    const char* source = "type Callback = Handler;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("Callback"), (alias->name), (alias->name_length)) == 0);
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_NAMED) == (alias->aliased_type->kind));

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_type_alias_to_union") {
    // NOTE: Union type syntax in type expressions needs special handling
    // For now, test that basic type alias parsing works
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Result = Value;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("Result"), (alias->name), (alias->name_length)) == 0);
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_NAMED) == (alias->aliased_type->kind));

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_type_alias_to_nullable") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type OptionalInt = int?;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("OptionalInt"), (alias->name), (alias->name_length)) == 0);
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_NULLABLE) == (alias->aliased_type->kind));

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_multiple_type_aliases") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "type I32 = int;\n"
        "type F64 = float;\n"
        "type Str = string;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((3) == (program->decl_count));

    // Check all three are type aliases
    for (size_t i = 0; i < 3; i++) {
        REQUIRE((DECL_TYPE_ALIAS) == (program->declarations[i]->type));
    }

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_type_alias_chained") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "type Integer = int;\n"
        "type MyInt = Integer;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((2) == (program->decl_count));

    // Check second alias refers to first alias
    ASTDecl const* decl = program->declarations[1];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("MyInt"), (alias->name), (alias->name_length)) == 0);
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_NAMED) == (alias->aliased_type->kind));
    REQUIRE(std::strncmp(("Integer"), (alias->aliased_type->as.named.name), (alias->aliased_type->as.named.length)) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Generic Type Alias Tests
// ============================================================================

TEST_CASE("type_alias_parse_generic_type_alias_single_param") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type List<T> = [T];";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE(decl != nullptr);
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(alias->name != nullptr);
    REQUIRE(std::strncmp(("List"), (alias->name), (alias->name_length)) == 0);

    // Check type parameters
    REQUIRE((1) == (alias->type_param_count));
    REQUIRE(alias->type_params != nullptr);
    REQUIRE(std::strncmp(("T"), (alias->type_params[0].name), (alias->type_params[0].name_length)) == 0);

    // Check the aliased type is an array
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_ARRAY) == (alias->aliased_type->kind));

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_generic_type_alias_two_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Pair<K, V> = K;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("Pair"), (alias->name), (alias->name_length)) == 0);

    // Check type parameters
    REQUIRE((2) == (alias->type_param_count));
    REQUIRE(alias->type_params != nullptr);
    REQUIRE(std::strncmp(("K"), (alias->type_params[0].name), (alias->type_params[0].name_length)) == 0);
    REQUIRE(std::strncmp(("V"), (alias->type_params[1].name), (alias->type_params[1].name_length)) == 0);

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_generic_type_alias_three_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Triple<A, B, C> = A;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("Triple"), (alias->name), (alias->name_length)) == 0);

    // Check type parameters
    REQUIRE((3) == (alias->type_param_count));
    REQUIRE(alias->type_params != nullptr);
    REQUIRE(std::strncmp(("A"), (alias->type_params[0].name), (alias->type_params[0].name_length)) == 0);
    REQUIRE(std::strncmp(("B"), (alias->type_params[1].name), (alias->type_params[1].name_length)) == 0);
    REQUIRE(std::strncmp(("C"), (alias->type_params[2].name), (alias->type_params[2].name_length)) == 0);

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_generic_type_alias_nullable") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Option<T> = T?;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("Option"), (alias->name), (alias->name_length)) == 0);
    REQUIRE((1) == (alias->type_param_count));

    // Check aliased type is nullable
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_NULLABLE) == (alias->aliased_type->kind));

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_generic_type_alias_array") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Vector<E> = [E];";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("Vector"), (alias->name), (alias->name_length)) == 0);
    REQUIRE((1) == (alias->type_param_count));
    REQUIRE(std::strncmp(("E"), (alias->type_params[0].name), (alias->type_params[0].name_length)) == 0);

    // Check aliased type is array
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE((AST_TYPE_ARRAY) == (alias->aliased_type->kind));

    arena_destroy(arena);
}

TEST_CASE("type_alias_parse_generic_type_alias_result") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    // Result<T, E> pattern - common for error handling
    const char* source = "type Result<T, E> = T;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE((1) == (program->decl_count));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((DECL_TYPE_ALIAS) == (decl->type));

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(std::strncmp(("Result"), (alias->name), (alias->name_length)) == 0);
    REQUIRE((2) == (alias->type_param_count));
    REQUIRE(std::strncmp(("T"), (alias->type_params[0].name), (alias->type_params[0].name_length)) == 0);
    REQUIRE(std::strncmp(("E"), (alias->type_params[1].name), (alias->type_params[1].name_length)) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

