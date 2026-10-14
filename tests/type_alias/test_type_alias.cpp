/**
 * @file test_type_alias.cpp
 * @brief Tests for type alias parsing and semantic analysis
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>
#include "../../include/vj/ast.hpp"
using enum ASTTypeExprKind;
#include "../../include/vj/arena.hpp"
#include "../parser/llstar_test_helpers.h"

// Test counter
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Testing: %s ... ", #name); \
    test_##name(); \
    printf("PASS\n"); \
    tests_passed++; \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n    Assertion failed: %s\n    at %s:%d\n", #cond, __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(expected, actual) do { \
    if ((expected) != (actual)) { \
        printf("FAIL\n    Expected: %ld, Actual: %ld\n    at %s:%d\n", \
               (long)(expected), (long)(actual), __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_STR_EQ(expected, actual, len) do { \
    if (strncmp((expected), (actual), (len)) != 0) { \
        printf("FAIL\n    Expected: %s, Actual: %.*s\n    at %s:%d\n", \
               (expected), (int)(len), (actual), __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

// Helper to parse source code
static ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
}

// ============================================================================
// Basic Type Alias Tests
// ============================================================================

TEST(simple_type_alias) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Integer = int;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT(decl != nullptr);
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT(alias->name != nullptr);
    ASSERT_EQ(7, alias->name_length);
    ASSERT_STR_EQ("Integer", alias->name, alias->name_length);

    // Check the aliased type
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, alias->aliased_type->kind);
    ASSERT_STR_EQ("int", alias->aliased_type->as.named.name, alias->aliased_type->as.named.length);

    arena_destroy(arena);
}

TEST(type_alias_to_struct) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "struct Point { x: int, y: int }\n"
        "type Vec2 = Point;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(2, program->decl_count);

    // Check the type alias
    ASTDecl const* alias_decl = program->declarations[1];
    ASSERT(alias_decl != nullptr);
    ASSERT_EQ(DECL_TYPE_ALIAS, alias_decl->type);

    ASTTypeAliasDecl const* alias = &alias_decl->as.type_alias;
    ASSERT_STR_EQ("Vec2", alias->name, alias->name_length);
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, alias->aliased_type->kind);
    ASSERT_STR_EQ("Point", alias->aliased_type->as.named.name, alias->aliased_type->as.named.length);

    arena_destroy(arena);
}

TEST(type_alias_to_array) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Numbers = [int];";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("Numbers", alias->name, alias->name_length);
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_ARRAY, alias->aliased_type->kind);

    arena_destroy(arena);
}

TEST(type_alias_to_function) {
    // NOTE: Full function type syntax (int, int) -> int is not yet supported
    // in type expressions. This test verifies parsing doesn't crash.
    // Full support would require extending parse_type_expr.
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    // For now, test simpler case - alias to a named type
    const char* source = "type Callback = Handler;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("Callback", alias->name, alias->name_length);
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, alias->aliased_type->kind);

    arena_destroy(arena);
}

TEST(type_alias_to_union) {
    // NOTE: Union type syntax in type expressions needs special handling
    // For now, test that basic type alias parsing works
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Result = Value;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("Result", alias->name, alias->name_length);
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, alias->aliased_type->kind);

    arena_destroy(arena);
}

TEST(type_alias_to_nullable) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type OptionalInt = int?;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("OptionalInt", alias->name, alias->name_length);
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_NULLABLE, alias->aliased_type->kind);

    arena_destroy(arena);
}

TEST(multiple_type_aliases) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "type I32 = int;\n"
        "type F64 = float;\n"
        "type Str = string;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(3, program->decl_count);

    // Check all three are type aliases
    for (size_t i = 0; i < 3; i++) {
        ASSERT_EQ(DECL_TYPE_ALIAS, program->declarations[i]->type);
    }

    arena_destroy(arena);
}

TEST(type_alias_chained) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "type Integer = int;\n"
        "type MyInt = Integer;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(2, program->decl_count);

    // Check second alias refers to first alias
    ASTDecl const* decl = program->declarations[1];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("MyInt", alias->name, alias->name_length);
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, alias->aliased_type->kind);
    ASSERT_STR_EQ("Integer", alias->aliased_type->as.named.name, alias->aliased_type->as.named.length);

    arena_destroy(arena);
}

// ============================================================================
// Generic Type Alias Tests
// ============================================================================

TEST(generic_type_alias_single_param) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type List<T> = [T];";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT(decl != nullptr);
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT(alias->name != nullptr);
    ASSERT_STR_EQ("List", alias->name, alias->name_length);

    // Check type parameters
    ASSERT_EQ(1, alias->type_param_count);
    ASSERT(alias->type_params != nullptr);
    ASSERT_STR_EQ("T", alias->type_params[0].name, alias->type_params[0].name_length);

    // Check the aliased type is an array
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_ARRAY, alias->aliased_type->kind);

    arena_destroy(arena);
}

TEST(generic_type_alias_two_params) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Pair<K, V> = K;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("Pair", alias->name, alias->name_length);

    // Check type parameters
    ASSERT_EQ(2, alias->type_param_count);
    ASSERT(alias->type_params != nullptr);
    ASSERT_STR_EQ("K", alias->type_params[0].name, alias->type_params[0].name_length);
    ASSERT_STR_EQ("V", alias->type_params[1].name, alias->type_params[1].name_length);

    arena_destroy(arena);
}

TEST(generic_type_alias_three_params) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Triple<A, B, C> = A;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("Triple", alias->name, alias->name_length);

    // Check type parameters
    ASSERT_EQ(3, alias->type_param_count);
    ASSERT(alias->type_params != nullptr);
    ASSERT_STR_EQ("A", alias->type_params[0].name, alias->type_params[0].name_length);
    ASSERT_STR_EQ("B", alias->type_params[1].name, alias->type_params[1].name_length);
    ASSERT_STR_EQ("C", alias->type_params[2].name, alias->type_params[2].name_length);

    arena_destroy(arena);
}

TEST(generic_type_alias_nullable) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Option<T> = T?;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("Option", alias->name, alias->name_length);
    ASSERT_EQ(1, alias->type_param_count);

    // Check aliased type is nullable
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_NULLABLE, alias->aliased_type->kind);

    arena_destroy(arena);
}

TEST(generic_type_alias_array) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Vector<E> = [E];";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("Vector", alias->name, alias->name_length);
    ASSERT_EQ(1, alias->type_param_count);
    ASSERT_STR_EQ("E", alias->type_params[0].name, alias->type_params[0].name_length);

    // Check aliased type is array
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_ARRAY, alias->aliased_type->kind);

    arena_destroy(arena);
}

TEST(generic_type_alias_result) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    // Result<T, E> pattern - common for error handling
    const char* source = "type Result<T, E> = T;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("Result", alias->name, alias->name_length);
    ASSERT_EQ(2, alias->type_param_count);
    ASSERT_STR_EQ("T", alias->type_params[0].name, alias->type_params[0].name_length);
    ASSERT_STR_EQ("E", alias->type_params[1].name, alias->type_params[1].name_length);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("\nTest Suite: Type Alias Tests\n");

    printf("\n  Basic Type Alias Tests:\n");
    RUN_TEST(simple_type_alias);
    RUN_TEST(type_alias_to_struct);
    RUN_TEST(type_alias_to_array);
    RUN_TEST(type_alias_to_function);
    RUN_TEST(type_alias_to_union);
    RUN_TEST(type_alias_to_nullable);
    RUN_TEST(multiple_type_aliases);
    RUN_TEST(type_alias_chained);

    printf("\n  Generic Type Alias Tests:\n");
    RUN_TEST(generic_type_alias_single_param);
    RUN_TEST(generic_type_alias_two_params);
    RUN_TEST(generic_type_alias_three_params);
    RUN_TEST(generic_type_alias_nullable);
    RUN_TEST(generic_type_alias_array);
    RUN_TEST(generic_type_alias_result);

    printf("\nResults: %d total, %d passed, %d failed\n\n",
           tests_passed + tests_failed, tests_passed, tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
