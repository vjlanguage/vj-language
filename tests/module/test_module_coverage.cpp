/**
 * @file test_module_coverage.cpp
 * @brief Extended coverage tests for module system parsing — import variants,
 *        export patterns, module declarations, reserved syntax, and combinations.
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
#include "vj/module.hpp"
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
// Import Declaration Tests
// ============================================================================

TEST(import_named_single) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "import { foo } from \"module\";";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    ASSERT_NE(import, nullptr);
    ASSERT_EQ(import->kind, IMPORT_NAMED);
    ASSERT_STR_EQ("module", import->module_path, import->module_path_length);
    ASSERT_EQ(import->specifier_count, 1);

    arena_destroy(arena);
}

TEST(import_named_multiple) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "import { foo, bar, baz } from \"utils\";";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    VJImportDecl const* import = prog->declarations[0]->as.import;
    ASSERT_EQ(import->kind, IMPORT_NAMED);
    ASSERT_EQ(import->specifier_count, 3);

    arena_destroy(arena);
}

TEST(import_namespace) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "import * as math from \"math\";";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    VJImportDecl const* import = prog->declarations[0]->as.import;
    ASSERT_EQ(import->kind, IMPORT_NAMESPACE);
    ASSERT_NE(import->namespace_alias, nullptr);
    ASSERT_STR_EQ("math", import->namespace_alias, import->namespace_alias_length);

    arena_destroy(arena);
}

// ============================================================================
// Export Declaration Tests
// ============================================================================

TEST(export_function) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "export func add(a: int, b: int) -> int { return a + b; }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_EXPORT);

    arena_destroy(arena);
}

TEST(export_variable) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "export let PI = 3.14159;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_EXPORT);

    arena_destroy(arena);
}

TEST(export_struct) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "export struct Point { x: int, y: int }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_EXPORT);

    arena_destroy(arena);
}

// ============================================================================
// Module Declaration Tests
// ============================================================================

TEST(module_declaration_empty) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "mod mymod { }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTDecl const* decl = prog->declarations[0];
    ASSERT_EQ(decl->type, DECL_MODULE);

    ASTModuleDecl const* mod = &decl->as.module;
    ASSERT_STR_EQ("mymod", mod->name, mod->name_length);
    ASSERT_EQ(mod->decl_count, 0);

    arena_destroy(arena);
}

TEST(module_declaration_with_function) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "mod math {\n"
        "    func add(a: int, b: int) -> int { return a + b; }\n"
        "}";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTModuleDecl const* mod = &prog->declarations[0]->as.module;
    ASSERT_STR_EQ("math", mod->name, mod->name_length);
    ASSERT_EQ(mod->decl_count, 1);
    ASSERT_EQ(mod->declarations[0]->type, DECL_FUNCTION);

    arena_destroy(arena);
}

TEST(module_declaration_with_multiple_items) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "mod utils {\n"
        "    let VERSION = 1;\n"
        "    func helper() { }\n"
        "    struct Config { name: string }\n"
        "}";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTModuleDecl const* mod = &prog->declarations[0]->as.module;
    ASSERT_STR_EQ("utils", mod->name, mod->name_length);
    ASSERT_EQ(mod->decl_count, 3);

    ASSERT_EQ(mod->declarations[0]->type, DECL_VARIABLE);
    ASSERT_EQ(mod->declarations[1]->type, DECL_FUNCTION);
    ASSERT_EQ(mod->declarations[2]->type, DECL_STRUCT);

    arena_destroy(arena);
}

static void assert_helper_global_export_order(const ASTModuleDecl* mod) {
    ASSERT_STR_EQ("api", mod->name, mod->name_length);
    ASSERT_EQ(mod->decl_count, 3);
    ASSERT_EQ(mod->declarations[0]->type, DECL_VARIABLE);
    ASSERT_EQ(mod->declarations[1]->type, DECL_FUNCTION);
    ASSERT_EQ(mod->declarations[2]->type, DECL_EXPORT);
    ASSERT_NE(mod->declarations[2]->as.export_decl, nullptr);
    ASSERT_EQ(mod->declarations[2]->as.export_decl->kind, EXPORT_DECLARATION);
    ASSERT_NE(mod->declarations[2]->as.export_decl->as.decl.declaration, nullptr);
    ASSERT_EQ(mod->declarations[2]->as.export_decl->as.decl.declaration->type,
              DECL_FUNCTION);
}

TEST(module_declaration_with_helper_global_export_order) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "mod api {\n"
        "    let BASE = 41;\n"
        "    func helper() -> int { return BASE; }\n"
        "    export func entry() -> int { return helper() + 1; }\n"
        "}";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 1);

    ASTModuleDecl const* mod = &prog->declarations[0]->as.module;
    assert_helper_global_export_order(mod);

    arena_destroy(arena);
}

// ============================================================================
// Reserved Use Declaration Tests
// ============================================================================

TEST(use_single_item_is_rejected) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "use std::io;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(had_error);
    ASSERT_NE(prog, nullptr);

    arena_destroy(arena);
}

TEST(use_glob_is_rejected) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "use std::collections::*;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(had_error);
    ASSERT_NE(prog, nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Combined Module + Import/Export
// ============================================================================

TEST(import_then_function) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "import { helper } from \"utils\";\n"
        "func main() { helper(); }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 2);

    ASSERT_EQ(prog->declarations[0]->type, DECL_IMPORT);
    ASSERT_EQ(prog->declarations[1]->type, DECL_FUNCTION);

    arena_destroy(arena);
}

TEST(multiple_imports) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "import { read } from \"fs\";\n"
        "import { parse } from \"json\";\n"
        "import { log } from \"logger\";";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 3);

    for (int i = 0; i < 3; i++) {
        ASSERT_EQ(prog->declarations[i]->type, DECL_IMPORT);
    }

    arena_destroy(arena);
}

TEST(export_and_import_mixed) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "import { base } from \"base\";\n"
        "export func derived() { base(); }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->decl_count, 2);

    ASSERT_EQ(prog->declarations[0]->type, DECL_IMPORT);
    ASSERT_EQ(prog->declarations[1]->type, DECL_EXPORT);

    arena_destroy(arena);
}

// ============================================================================
// Module API Tests
// ============================================================================

TEST(module_create_basic) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    VJModule const* mod = module_create(arena, "test_mod", 8, "/path/to/mod.vj", 15);
    ASSERT_NE(mod, nullptr);
    ASSERT_STR_EQ("test_mod", mod->name, 8);

    arena_destroy(arena);
}

TEST(module_create_and_lookup_symbol) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    VJModule* mod = module_create(arena, "mymod", 5, "/mymod.vj", 9);
    ASSERT_NE(mod, nullptr);

    // Symbol not found before adding
    VJModuleSymbol const* sym = module_get_symbol(mod, "x", 1);
    ASSERT_EQ(sym, nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

static void run_module_import_export_tests(void) {
    RUN_TEST(import_named_single);
    RUN_TEST(import_named_multiple);
    RUN_TEST(import_namespace);
}

static void run_module_export_tests(void) {
    RUN_TEST(export_function);
    RUN_TEST(export_variable);
    RUN_TEST(export_struct);
}

static void run_module_declaration_tests(void) {
    RUN_TEST(module_declaration_empty);
    RUN_TEST(module_declaration_with_function);
    RUN_TEST(module_declaration_with_multiple_items);
    RUN_TEST(use_single_item_is_rejected);
    RUN_TEST(use_glob_is_rejected);
}

static void run_module_api_tests(void) {
    RUN_TEST(import_then_function);
    RUN_TEST(multiple_imports);
    RUN_TEST(export_and_import_mixed);
    RUN_TEST(module_create_basic);
    RUN_TEST(module_create_and_lookup_symbol);
}

int main(void) {
    printf("\n=== Module System Coverage Tests ===\n\n");

    run_module_import_export_tests();
    run_module_export_tests();
    run_module_declaration_tests();
    run_module_api_tests();

    printf("\n=== Module System Tests Complete ===\n");
    printf("Results: %d passed, %d failed\n", tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
