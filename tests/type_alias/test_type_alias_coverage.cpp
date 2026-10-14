/**
 * @file test_type_alias_coverage.cpp
 * @brief Extended coverage tests for type alias parsing — pointer types,
 *        function types, nested generics, aliases with structs/enums, etc.
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTTypeExprKind;
extern "C" {
#include "../parser/llstar_test_helpers.h"
}


// ============================================================================
// Test Utilities
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  %-60s", #name "..."); \
    test_##name(); \
    printf("PASS\n"); \
    tests_passed++; \
} while (0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n"); \
        printf("    Assertion failed: %s\n", #cond); \
        printf("    at %s:%d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while (0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))

#define ASSERT_STR_EQ(expected, actual, len) do { \
    if (strncmp((expected), (actual), (len)) != 0) { \
        printf("FAIL\n    Expected: %s, Actual: %.*s\n    at %s:%d\n", \
               (expected), (int)(len), (actual), __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while (0)

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

// ============================================================================
// Pointer type aliases
// ============================================================================

TEST(alias_pointer_type) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type IntPtr = *int;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_TYPE_ALIAS);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("IntPtr", alias->name, alias->name_length);
    ASSERT_NE(alias->aliased_type, nullptr);
    ASSERT_EQ(alias->aliased_type->kind, AST_TYPE_POINTER);

    arena_destroy(arena);
}

// ============================================================================
// Type alias with struct and enum context
// ============================================================================

TEST(alias_after_enum) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "enum Color { Red, Green, Blue }\n"
        "type Shade = Color;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 2);

    ASSERT_EQ(prog->declarations[0]->type, DECL_ENUM);
    ASSERT_EQ(prog->declarations[1]->type, DECL_TYPE_ALIAS);

    ASTTypeAliasDecl const* alias = &prog->declarations[1]->as.type_alias;
    ASSERT_STR_EQ("Shade", alias->name, alias->name_length);
    ASSERT_EQ(alias->aliased_type->kind, AST_TYPE_NAMED);
    ASSERT_STR_EQ("Color", alias->aliased_type->as.named.name, alias->aliased_type->as.named.length);

    arena_destroy(arena);
}

TEST(alias_in_function_context) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "type ID = int;\n"
        "func getID() -> ID { return 42; }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 2);

    ASSERT_EQ(prog->declarations[0]->type, DECL_TYPE_ALIAS);
    ASSERT_EQ(prog->declarations[1]->type, DECL_FUNCTION);

    arena_destroy(arena);
}

// ============================================================================
// Multiple generic type params with various aliased types
// ============================================================================

TEST(alias_generic_with_nullable_array) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type MaybeList<T> = [T]?;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_TYPE_ALIAS);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_STR_EQ("MaybeList", alias->name, alias->name_length);
    ASSERT_EQ(alias->type_param_count, 1);
    ASSERT_NE(alias->aliased_type, nullptr);
    // Should be nullable of array
    ASSERT_EQ(alias->aliased_type->kind, AST_TYPE_NULLABLE);

    arena_destroy(arena);
}

TEST(alias_no_type_params) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type Byte = int;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    ASSERT_EQ(alias->type_param_count, 0);

    arena_destroy(arena);
}

// ============================================================================
// Alias naming edge cases
// ============================================================================

TEST(alias_single_char_name) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type I = int;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    ASSERT_EQ(alias->name_length, 1);
    ASSERT_STR_EQ("I", alias->name, alias->name_length);

    arena_destroy(arena);
}

TEST(alias_long_name) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type VeryLongTypeAliasNameThatIsStillValid = int;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    ASSERT_STR_EQ("VeryLongTypeAliasNameThatIsStillValid", alias->name, alias->name_length);

    arena_destroy(arena);
}

// ============================================================================
// Alias to primitive types
// ============================================================================

TEST(alias_to_float) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type Real = float;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    ASSERT_STR_EQ("Real", alias->name, alias->name_length);
    ASSERT_EQ(alias->aliased_type->kind, AST_TYPE_NAMED);
    ASSERT_STR_EQ("float", alias->aliased_type->as.named.name, alias->aliased_type->as.named.length);

    arena_destroy(arena);
}

TEST(alias_to_bool) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type Flag = bool;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    ASSERT_STR_EQ("Flag", alias->name, alias->name_length);
    ASSERT_EQ(alias->aliased_type->kind, AST_TYPE_NAMED);

    arena_destroy(arena);
}

TEST(alias_to_string) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "type Name = string;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTTypeAliasDecl const* alias = &prog->declarations[0]->as.type_alias;
    ASSERT_STR_EQ("Name", alias->name, alias->name_length);
    ASSERT_EQ(alias->aliased_type->kind, AST_TYPE_NAMED);

    arena_destroy(arena);
}

// ============================================================================
// Multiple aliases in sequence
// ============================================================================

TEST(five_aliases_in_sequence) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "type A = int;\n"
        "type B = float;\n"
        "type C = string;\n"
        "type D = bool;\n"
        "type E = A;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 5);

    for (int i = 0; i < 5; i++) {
        ASSERT_EQ(prog->declarations[i]->type, DECL_TYPE_ALIAS);
    }

    // Last one chains to first
    ASTTypeAliasDecl const* last = &prog->declarations[4]->as.type_alias;
    ASSERT_STR_EQ("E", last->name, last->name_length);
    ASSERT_STR_EQ("A", last->aliased_type->as.named.name, last->aliased_type->as.named.length);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("\n=== Type Alias Extended Coverage Tests ===\n\n");

    RUN_TEST(alias_pointer_type);
    RUN_TEST(alias_after_enum);
    RUN_TEST(alias_in_function_context);
    RUN_TEST(alias_generic_with_nullable_array);
    RUN_TEST(alias_no_type_params);
    RUN_TEST(alias_single_char_name);
    RUN_TEST(alias_long_name);
    RUN_TEST(alias_to_float);
    RUN_TEST(alias_to_bool);
    RUN_TEST(alias_to_string);
    RUN_TEST(five_aliases_in_sequence);

    printf("\n=== Type Alias Extended Tests Complete ===\n");
    printf("Results: %d passed, %d failed\n", tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
