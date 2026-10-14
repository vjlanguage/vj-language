/**
 * @file test_use_statements.cpp
 * @brief Contract tests for the reserved `use` keyword and canonical imports.
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/module.hpp"
extern "C" {
#include "../parser/llstar_test_helpers.h"
}

#include <cstdio>
#include <cstring>

static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running test: %s... ", #name); \
    tests_run++; \
    test_##name(); \
    if (tests_failed == failures_before) { tests_passed++; printf("PASSED\n"); } \
    failures_before = tests_failed; \
} while (0)
#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n  Assertion failed: %s\n  File: %s, Line: %d\n", \
               #cond, __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while (0)

static ASTProgram* parse_source(Arena* arena, const char* source, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

TEST(reserved_use_forms_are_rejected) {
    const char* cases[] = {
        "use module::item;",
        "use module::item as alias;",
        "use module::{first, second as local};",
        "use module::*;",
        "pub use module::item;",
        "mod nested { use module::item; }",
    };
    for (const char* source : cases) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        bool had_error = false;
        ASTProgram const* program = parse_source(arena, source, &had_error);
        ASSERT(program != nullptr);
        ASSERT(had_error);
        arena_destroy(arena);
    }
}

TEST(canonical_import_binding_forms_parse) {
    const char* const cases[] = {
        "import { first, second as local } from \"module\";",
        "import * as module from \"module\";",
        "import module from \"module\";",
        "import \"module\";",
    };
    const VJImportKind kinds[] = {
        IMPORT_NAMED,
        IMPORT_NAMESPACE,
        IMPORT_MODULE_ALIAS,
        IMPORT_SIDE_EFFECT,
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        bool had_error = false;
        ASTProgram const* program = parse_source(arena, cases[i], &had_error);
        ASSERT(program != nullptr);
        ASSERT(!had_error);
        ASSERT(program->decl_count == 1);
        ASSERT(program->declarations[0]->type == DECL_IMPORT);
        ASSERT(program->declarations[0]->as.import->kind == kinds[i]);
        arena_destroy(arena);
    }
}

TEST(canonical_reexport_forms_parse) {
    const char* const cases[] = {
        "export { first, second as local } from \"module\";",
        "export * from \"module\";",
        "export * as module from \"module\";",
    };
    const VJExportKind kinds[] = {
        EXPORT_NAMED,
        EXPORT_ALL,
        EXPORT_ALL_AS,
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        bool had_error = false;
        ASTProgram const* program = parse_source(arena, cases[i], &had_error);
        ASSERT(program != nullptr);
        ASSERT(!had_error);
        ASSERT(program->decl_count == 1);
        ASSERT(program->declarations[0]->type == DECL_EXPORT);
        ASSERT(program->declarations[0]->as.export_decl->kind == kinds[i]);
        arena_destroy(arena);
    }
}

int main(void) {
    int failures_before = 0;
    printf("\n=== VJ Reserved Use Contract Tests ===\n\n");
    RUN_TEST(reserved_use_forms_are_rejected);
    RUN_TEST(canonical_import_binding_forms_parse);
    RUN_TEST(canonical_reexport_forms_parse);
    printf("\nTotal: %d, Passed: %d, Failed: %d\n", tests_run, tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
