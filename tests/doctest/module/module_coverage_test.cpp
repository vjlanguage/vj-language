/**
 * @file test_module_coverage.cpp
 * @brief Extended coverage tests for module system parsing — import variants,
 *        export patterns, module declarations, reserved syntax, and combinations.
 */

#include "doctest/doctest.h"
#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
#include "vj/module.hpp"
extern "C" {
#include "parser/llstar_test_helpers.h"
}


// ============================================================================
// Test Utilities
// ============================================================================

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

// ============================================================================
// Import Declaration Tests
// ============================================================================

TEST_CASE("module_coverage_import_named_single") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "import { foo } from \"module\";";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE((decl->type) == (DECL_IMPORT));

    VJImportDecl const* import = decl->as.import;
    REQUIRE((import) != (nullptr));
    REQUIRE((import->kind) == (IMPORT_NAMED));
    REQUIRE(std::strncmp("module", import->module_path, import->module_path_length) == 0);
    REQUIRE((import->specifier_count) == (1));

    arena_destroy(arena);
}

TEST_CASE("module_coverage_import_named_multiple") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "import { foo, bar, baz } from \"utils\";";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    VJImportDecl const* import = prog->declarations[0]->as.import;
    REQUIRE((import->kind) == (IMPORT_NAMED));
    REQUIRE((import->specifier_count) == (3));

    arena_destroy(arena);
}

TEST_CASE("module_coverage_import_namespace") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "import * as math from \"math\";";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    VJImportDecl const* import = prog->declarations[0]->as.import;
    REQUIRE((import->kind) == (IMPORT_NAMESPACE));
    REQUIRE((import->namespace_alias) != (nullptr));
    REQUIRE(std::strncmp("math", import->namespace_alias, import->namespace_alias_length) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Export Declaration Tests
// ============================================================================

TEST_CASE("module_coverage_export_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "export func add(a: int, b: int) -> int { return a + b; }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE((decl->type) == (DECL_EXPORT));

    arena_destroy(arena);
}

TEST_CASE("module_coverage_export_variable") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "export let PI = 3.14159;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE((decl->type) == (DECL_EXPORT));

    arena_destroy(arena);
}

TEST_CASE("module_coverage_export_struct") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "export struct Point { x: int, y: int }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE((decl->type) == (DECL_EXPORT));

    arena_destroy(arena);
}

// ============================================================================
// Module Declaration Tests
// ============================================================================

TEST_CASE("module_coverage_module_declaration_empty") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "mod mymod { }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTDecl const* decl = prog->declarations[0];
    REQUIRE((decl->type) == (DECL_MODULE));

    ASTModuleDecl const* mod = &decl->as.module;
    REQUIRE(std::strncmp("mymod", mod->name, mod->name_length) == 0);
    REQUIRE((mod->decl_count) == (0));

    arena_destroy(arena);
}

TEST_CASE("module_coverage_module_declaration_with_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "mod math {\n"
        "    func add(a: int, b: int) -> int { return a + b; }\n"
        "}";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTModuleDecl const* mod = &prog->declarations[0]->as.module;
    REQUIRE(std::strncmp("math", mod->name, mod->name_length) == 0);
    REQUIRE((mod->decl_count) == (1));
    REQUIRE((mod->declarations[0]->type) == (DECL_FUNCTION));

    arena_destroy(arena);
}

TEST_CASE("module_coverage_module_declaration_with_multiple_items") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "mod utils {\n"
        "    let VERSION = 1;\n"
        "    func helper() { }\n"
        "    struct Config { name: string }\n"
        "}";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTModuleDecl const* mod = &prog->declarations[0]->as.module;
    REQUIRE(std::strncmp("utils", mod->name, mod->name_length) == 0);
    REQUIRE((mod->decl_count) == (3));

    REQUIRE((mod->declarations[0]->type) == (DECL_VARIABLE));
    REQUIRE((mod->declarations[1]->type) == (DECL_FUNCTION));
    REQUIRE((mod->declarations[2]->type) == (DECL_STRUCT));

    arena_destroy(arena);
}

static void assert_helper_global_export_order(const ASTModuleDecl* mod) {
    REQUIRE(std::strncmp("api", mod->name, mod->name_length) == 0);
    REQUIRE((mod->decl_count) == (3));
    REQUIRE((mod->declarations[0]->type) == (DECL_VARIABLE));
    REQUIRE((mod->declarations[1]->type) == (DECL_FUNCTION));
    REQUIRE((mod->declarations[2]->type) == (DECL_EXPORT));
    REQUIRE((mod->declarations[2]->as.export_decl) != (nullptr));
    REQUIRE((mod->declarations[2]->as.export_decl->kind) == (EXPORT_DECLARATION));
    REQUIRE((mod->declarations[2]->as.export_decl->as.decl.declaration) != (nullptr));
    REQUIRE((mod->declarations[2]->as.export_decl->as.decl.declaration->type) == (DECL_FUNCTION));
}

TEST_CASE("module_coverage_module_declaration_with_helper_global_export_order") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "mod api {\n"
        "    let BASE = 41;\n"
        "    func helper() -> int { return BASE; }\n"
        "    export func entry() -> int { return helper() + 1; }\n"
        "}";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (1));

    ASTModuleDecl const* mod = &prog->declarations[0]->as.module;
    assert_helper_global_export_order(mod);

    arena_destroy(arena);
}

// ============================================================================
// Reserved Use Declaration Tests
// ============================================================================

TEST_CASE("module_coverage_use_single_item_is_rejected") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "use std::io;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(had_error);
    REQUIRE((prog) != (nullptr));

    arena_destroy(arena);
}

TEST_CASE("module_coverage_use_glob_is_rejected") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "use std::collections::*;";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(had_error);
    REQUIRE((prog) != (nullptr));

    arena_destroy(arena);
}

// ============================================================================
// Combined Module + Import/Export
// ============================================================================

TEST_CASE("module_coverage_import_then_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "import { helper } from \"utils\";\n"
        "func main() { helper(); }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (2));

    REQUIRE((prog->declarations[0]->type) == (DECL_IMPORT));
    REQUIRE((prog->declarations[1]->type) == (DECL_FUNCTION));

    arena_destroy(arena);
}

TEST_CASE("module_coverage_multiple_imports") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "import { read } from \"fs\";\n"
        "import { parse } from \"json\";\n"
        "import { log } from \"logger\";";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (3));

    for (int i = 0; i < 3; i++) {
        REQUIRE((prog->declarations[i]->type) == (DECL_IMPORT));
    }

    arena_destroy(arena);
}

TEST_CASE("module_coverage_export_and_import_mixed") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source =
        "import { base } from \"base\";\n"
        "export func derived() { base(); }";

    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->decl_count) == (2));

    REQUIRE((prog->declarations[0]->type) == (DECL_IMPORT));
    REQUIRE((prog->declarations[1]->type) == (DECL_EXPORT));

    arena_destroy(arena);
}

// ============================================================================
// Module API Tests
// ============================================================================

TEST_CASE("module_coverage_module_create_basic") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    VJModule const* mod = module_create(arena, "test_mod", 8, "/path/to/mod.vj", 15);
    REQUIRE((mod) != (nullptr));
    REQUIRE(std::strncmp("test_mod", mod->name, 8) == 0);

    arena_destroy(arena);
}

TEST_CASE("module_coverage_module_create_and_lookup_symbol") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    VJModule* mod = module_create(arena, "mymod", 5, "/mymod.vj", 9);
    REQUIRE((mod) != (nullptr));

    // Symbol not found before adding
    VJModuleSymbol const* sym = module_get_symbol(mod, "x", 1);
    REQUIRE((sym) == (nullptr));

    arena_destroy(arena);
}

