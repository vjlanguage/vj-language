/**
 * @file test_nested_modules.cpp
 * @brief Tests for nested module declarations and resolution
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/vj_grammar.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>

using enum Visibility;

// Test framework macros
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void test_##name(void)

#define RUN_TEST(name) do { \
    printf("Running test: %s... ", #name); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n"); \
        printf("  Assertion failed: %s\n", #cond); \
        printf("  File: %s, Line: %d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)
#define ASSERT_NOT_NULL(x) ASSERT((x) != nullptr)
#define ASSERT_NULL(x) ASSERT((x) == nullptr)

// Helper to parse a single declaration
static ASTDecl* parse_decl(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    if (!parser) return nullptr;
    ASTDecl* declaration = reinterpret_cast<ASTDecl*>(
        llstar_parse_rule(parser, RULE_MODULE_DECL));
    llstar_parser_destroy(parser);
    return declaration;
}

// ============================================================================
// Simple Nested Module Tests
// ============================================================================

TEST(parse_simple_nested_module) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "mod parent {\n"
        "  func parentFunc() { return 1 }\n"
        "  mod child {\n"
        "    func childFunc() { return 2 }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(strncmp(decl->as.module.name, "parent", 6) == 0);
    ASSERT(decl->as.module.decl_count == 2);

    // Check first declaration (function)
    ASSERT(decl->as.module.declarations[0]->type == DECL_FUNCTION);

    // Check second declaration (nested module)
    ASTDecl const* child = decl->as.module.declarations[1];
    ASSERT(child->type == DECL_MODULE);
    ASSERT(strncmp(child->as.module.name, "child", 5) == 0);
    ASSERT(child->as.module.decl_count == 1);

    arena_destroy(arena);
}

TEST(parse_deeply_nested_modules) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "mod level1 {\n"
        "  func level1Func() { return 1 }\n"
        "  mod level2 {\n"
        "    func level2Func() { return 2 }\n"
        "    mod level3 {\n"
        "      func level3Func() { return 3 }\n"
        "    }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(decl->as.module.decl_count == 2);

    // Check level2 nested module
    ASTDecl const* level2 = decl->as.module.declarations[1];
    ASSERT(level2->type == DECL_MODULE);
    ASSERT(strncmp(level2->as.module.name, "level2", 6) == 0);
    ASSERT(level2->as.module.decl_count == 2);

    // Check level3 nested module
    ASTDecl const* level3 = level2->as.module.declarations[1];
    ASSERT(level3->type == DECL_MODULE);
    ASSERT(strncmp(level3->as.module.name, "level3", 6) == 0);

    arena_destroy(arena);
}

TEST(parse_multiple_sibling_modules) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "mod parent {\n"
        "  mod child1 {\n"
        "    func func1() { return 1 }\n"
        "  }\n"
        "  mod child2 {\n"
        "    func func2() { return 2 }\n"
        "  }\n"
        "  mod child3 {\n"
        "    func func3() { return 3 }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(decl->as.module.decl_count == 3);

    // Check all three sibling modules
    ASSERT(decl->as.module.declarations[0]->type == DECL_MODULE);
    ASSERT(decl->as.module.declarations[1]->type == DECL_MODULE);
    ASSERT(decl->as.module.declarations[2]->type == DECL_MODULE);

    ASSERT(strncmp(decl->as.module.declarations[0]->as.module.name, "child1", 6) == 0);
    ASSERT(strncmp(decl->as.module.declarations[1]->as.module.name, "child2", 6) == 0);
    ASSERT(strncmp(decl->as.module.declarations[2]->as.module.name, "child3", 6) == 0);

    arena_destroy(arena);
}

TEST(parse_nested_module_with_structs) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "mod geometry {\n"
        "  struct Point {\n"
        "    x: i32,\n"
        "    y: i32\n"
        "  }\n"
        "  mod shapes {\n"
        "    struct Circle {\n"
        "      radius: f64\n"
        "    }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(decl->as.module.decl_count == 2);

    // Check struct declaration
    ASSERT(decl->as.module.declarations[0]->type == DECL_STRUCT);

    // Check nested shapes module
    ASTDecl const* shapes = decl->as.module.declarations[1];
    ASSERT(shapes->type == DECL_MODULE);
    ASSERT(shapes->as.module.decl_count == 1);
    ASSERT(shapes->as.module.declarations[0]->type == DECL_STRUCT);

    arena_destroy(arena);
}

TEST(parse_nested_module_with_enums) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "mod types {\n"
        "  enum Color {\n"
        "    Red,\n"
        "    Green,\n"
        "    Blue\n"
        "  }\n"
        "  mod errors {\n"
        "    enum ErrorKind {\n"
        "      NotFound,\n"
        "      PermissionDenied\n"
        "    }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(decl->as.module.decl_count == 2);

    // Check enum declaration
    ASSERT(decl->as.module.declarations[0]->type == DECL_ENUM);

    // Check nested errors module
    ASTDecl const* errors_mod = decl->as.module.declarations[1];
    ASSERT(errors_mod->type == DECL_MODULE);
    ASSERT(errors_mod->as.module.decl_count == 1);
    ASSERT(errors_mod->as.module.declarations[0]->type == DECL_ENUM);

    arena_destroy(arena);
}

// ============================================================================
// Visibility Tests
// ============================================================================

TEST(nested_module_visibility) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "pub mod utils {\n"
        "  pub func helper() { return 1 }\n"
        "  func internal() { return 2 }\n"
        "  pub mod sub {\n"
        "    pub func subHelper() { return 3 }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(decl->visibility.level == VISIBILITY_PUBLIC);
    ASSERT(decl->as.module.decl_count == 3);

    // Check visibility of functions
    ASSERT(decl->as.module.declarations[0]->visibility.level == VISIBILITY_PUBLIC);
    ASSERT(decl->as.module.declarations[1]->visibility.level == VISIBILITY_PRIVATE);

    // Check nested module visibility
    ASTDecl const* sub = decl->as.module.declarations[2];
    ASSERT(sub->type == DECL_MODULE);
    ASSERT(sub->visibility.level == VISIBILITY_PUBLIC);

    arena_destroy(arena);
}

TEST(nested_module_pub_super) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "mod parent {\n"
        "  mod child {\n"
        "    pub(super) func parentOnly() { return 1 }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);

    ASTDecl const* child = decl->as.module.declarations[0];
    ASSERT(child->type == DECL_MODULE);

    ASTDecl const* func = child->as.module.declarations[0];
    ASSERT(func->type == DECL_FUNCTION);
    ASSERT(func->visibility.level == VISIBILITY_SUPER);

    arena_destroy(arena);
}

// ============================================================================
// Edge Case Tests
// ============================================================================

TEST(nested_module_empty_body) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "mod parent {\n"
        "  mod empty {\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(decl->as.module.decl_count == 1);

    ASTDecl const* empty = decl->as.module.declarations[0];
    ASSERT(empty->type == DECL_MODULE);
    ASSERT(empty->as.module.decl_count == 0);

    arena_destroy(arena);
}

TEST(nested_module_name_conflict) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    // Parsing should succeed - duplicate detection is semantic analysis
    const char* source =
        "mod parent {\n"
        "  mod child {\n"
        "    func test() { return 1 }\n"
        "  }\n"
        "  mod child {\n"
        "    func test2() { return 2 }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(decl->as.module.decl_count == 2);

    arena_destroy(arena);
}

TEST(nested_modules_mixed_declarations) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source =
        "mod mylib {\n"
        "  let VERSION: i32 = 1\n"
        "  struct Config {\n"
        "    value: i32\n"
        "  }\n"
        "  func init() { return 0 }\n"
        "  mod sub {\n"
        "    func subFunc() { return 1 }\n"
        "  }\n"
        "}";

    ASTDecl const* decl = parse_decl(arena, source);
    ASSERT_NOT_NULL(decl);
    ASSERT(decl->type == DECL_MODULE);
    ASSERT(decl->as.module.decl_count == 4);

    // Check declaration types in order
    ASSERT(decl->as.module.declarations[0]->type == DECL_VARIABLE);
    ASSERT(decl->as.module.declarations[1]->type == DECL_STRUCT);
    ASSERT(decl->as.module.declarations[2]->type == DECL_FUNCTION);
    ASSERT(decl->as.module.declarations[3]->type == DECL_MODULE);

    arena_destroy(arena);
}

// ============================================================================
// Main Test Runner
// ============================================================================

int main(void) {
    printf("\n=== VJ Language Nested Module Tests ===\n\n");

    printf("--- Simple Nested Module Tests ---\n");
    RUN_TEST(parse_simple_nested_module);
    RUN_TEST(parse_deeply_nested_modules);
    RUN_TEST(parse_multiple_sibling_modules);
    RUN_TEST(parse_nested_module_with_structs);
    RUN_TEST(parse_nested_module_with_enums);

    printf("\n--- Visibility Tests ---\n");
    RUN_TEST(nested_module_visibility);
    RUN_TEST(nested_module_pub_super);

    printf("\n--- Edge Case Tests ---\n");
    RUN_TEST(nested_module_empty_body);
    RUN_TEST(nested_module_name_conflict);
    RUN_TEST(nested_modules_mixed_declarations);

    printf("\n=== Test Results ===\n");
    printf("Total:  %d\n", tests_run);
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("==================\n\n");

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
