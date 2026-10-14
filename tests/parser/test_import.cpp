/**
 * @file test_import.cpp
 * @brief Tests for import statement parsing
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>

#include "llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/module.hpp"



// ============================================================================
// Test Utilities
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  %-50s", #name "..."); \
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
#define ASSERT_NOT_NULL(a) ASSERT((a) != nullptr)
#define ASSERT_STR_EQ(a, b, len) ASSERT(strncmp(a, b, len) == 0)

static ASTProgram const* parse_import_test_source(Arena* arena, const char* source) {
    if (arena == nullptr || source == nullptr) {
        return nullptr;
    }
    bool had_error = false;
    ASTProgram* program = test_parse_program_llstar(source, arena, &had_error);
    return had_error ? nullptr : program;
}

// Test parsing simple side-effect import
TEST(parse_import_side_effect) {
    const char* source = "import \"mymodule\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    ASSERT_NOT_NULL(import);
    ASSERT_EQ(import->kind, IMPORT_SIDE_EFFECT);
    ASSERT_STR_EQ(import->module_path, "mymodule", import->module_path_length);

    arena_destroy(arena);
}

// Test parsing named imports
TEST(parse_import_named) {
    const char* source = "import { foo, bar } from \"mymodule\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    ASSERT_NOT_NULL(import);
    ASSERT_EQ(import->kind, IMPORT_NAMED);
    ASSERT_STR_EQ(import->module_path, "mymodule", import->module_path_length);
    ASSERT_EQ(import->specifier_count, 2);
    ASSERT_STR_EQ(import->specifiers[0].name, "foo", import->specifiers[0].name_length);
    ASSERT_STR_EQ(import->specifiers[1].name, "bar", import->specifiers[1].name_length);

    arena_destroy(arena);
}

// Test parsing named import with alias
TEST(parse_import_named_with_alias) {
    const char* source = "import { foo as f, bar as b } from \"mymodule\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    ASSERT_NOT_NULL(import);
    ASSERT_EQ(import->kind, IMPORT_NAMED);
    ASSERT_EQ(import->specifier_count, 2);
    ASSERT_STR_EQ(import->specifiers[0].name, "foo", import->specifiers[0].name_length);
    ASSERT_STR_EQ(import->specifiers[0].alias, "f", import->specifiers[0].alias_length);
    ASSERT_STR_EQ(import->specifiers[1].name, "bar", import->specifiers[1].name_length);
    ASSERT_STR_EQ(import->specifiers[1].alias, "b", import->specifiers[1].alias_length);

    arena_destroy(arena);
}

TEST(parse_import_empty_named_list_rejected) {
    const char* source = "import {} from \"mymodule\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    bool had_error = false;
    ASTProgram const* program = test_parse_program_llstar(source, arena, &had_error);

    ASSERT(had_error);
    ASSERT_NOT_NULL(program);

    arena_destroy(arena);
}

TEST(parse_import_named_keyword_with_alias) {
    const char* source = "import { delete as deletePath, get as getProp } from \"std/fs\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    ASSERT_NOT_NULL(import);
    ASSERT_EQ(import->kind, IMPORT_NAMED);
    ASSERT_EQ(import->specifier_count, 2);
    ASSERT_STR_EQ(import->specifiers[0].name, "delete", import->specifiers[0].name_length);
    ASSERT_STR_EQ(import->specifiers[0].alias, "deletePath", import->specifiers[0].alias_length);
    ASSERT_STR_EQ(import->specifiers[1].name, "get", import->specifiers[1].name_length);
    ASSERT_STR_EQ(import->specifiers[1].alias, "getProp", import->specifiers[1].alias_length);

    arena_destroy(arena);
}

// Test parsing namespace import
TEST(parse_import_namespace) {
    const char* source = "import * as MyModule from \"mymodule\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    ASSERT_NOT_NULL(import);
    ASSERT_EQ(import->kind, IMPORT_NAMESPACE);
    ASSERT_STR_EQ(import->module_path, "mymodule", import->module_path_length);
    ASSERT_STR_EQ(import->namespace_alias, "MyModule", import->namespace_alias_length);

    arena_destroy(arena);
}

// Test parsing a module alias with a quoted module path
TEST(parse_import_module_alias_quoted_path) {
    const char* source = "import string from \"mymodule\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    ASSERT_NOT_NULL(import);
    ASSERT_EQ(import->kind, IMPORT_MODULE_ALIAS);
    ASSERT_EQ(import->specifier_count, 1);
    ASSERT_STR_EQ(import->specifiers[0].alias, "string", import->specifiers[0].alias_length);
    ASSERT_STR_EQ(import->specifiers[0].name, "*", import->specifiers[0].name_length);
    ASSERT_STR_EQ(import->module_path, "mymodule", import->module_path_length);

    arena_destroy(arena);
}

// Test parsing a module alias with a bare module identifier
TEST(parse_import_module_alias_bare_identifier) {
    const char* source = "import string from mymodule;";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    ASSERT_NOT_NULL(import);
    ASSERT_EQ(import->kind, IMPORT_MODULE_ALIAS);
    ASSERT_EQ(import->specifier_count, 1);
    ASSERT_STR_EQ(import->specifiers[0].alias, "string", import->specifiers[0].alias_length);
    ASSERT_STR_EQ(import->module_path, "mymodule", import->module_path_length);

    arena_destroy(arena);
}

static void assert_qualified_imports_standard_group(ASTProgram const* program) {
    VJImportDecl const* named = program->declarations[0]->as.import;
    ASSERT_EQ(named->kind, IMPORT_NAMED);
    ASSERT_STR_EQ(named->module_path, "std.math", named->module_path_length);

    VJImportDecl const* namespace_import = program->declarations[1]->as.import;
    ASSERT_EQ(namespace_import->kind, IMPORT_NAMESPACE);
    ASSERT_STR_EQ(namespace_import->module_path, "std.math", namespace_import->module_path_length);
    ASSERT_STR_EQ(namespace_import->namespace_alias, "math", namespace_import->namespace_alias_length);

    VJImportDecl const* module_alias = program->declarations[2]->as.import;
    ASSERT_EQ(module_alias->kind, IMPORT_MODULE_ALIAS);
    ASSERT_STR_EQ(module_alias->module_path, "std.json", module_alias->module_path_length);

}

static void assert_qualified_imports_relative_group(ASTProgram const* program) {
    VJImportDecl const* relative_alias = program->declarations[3]->as.import;
    ASSERT_EQ(relative_alias->kind, IMPORT_MODULE_ALIAS);
    ASSERT_STR_EQ(relative_alias->module_path, "./handlers/http", relative_alias->module_path_length);
    ASSERT_STR_EQ(relative_alias->specifiers[0].alias, "handlers",
                  relative_alias->specifiers[0].alias_length);

    VJImportDecl const* relative_named = program->declarations[4]->as.import;
    ASSERT_EQ(relative_named->kind, IMPORT_NAMED);
    ASSERT_STR_EQ(relative_named->module_path, "./handlers/http", relative_named->module_path_length);
    ASSERT_EQ(relative_named->specifier_count, 2);
    ASSERT_STR_EQ(relative_named->specifiers[0].name, "Handler",
                  relative_named->specifiers[0].name_length);
    ASSERT_STR_EQ(relative_named->specifiers[1].alias, "MiddlewareAlias",
                  relative_named->specifiers[1].alias_length);
}

static void assert_qualified_imports_dotted_group(ASTProgram const* program) {
    VJImportDecl const* dotted_named = program->declarations[6]->as.import;
    ASSERT_EQ(dotted_named->kind, IMPORT_NAMED);
    ASSERT_STR_EQ(dotted_named->module_path, "std.math", dotted_named->module_path_length);
    ASSERT_EQ(dotted_named->specifier_count, 2);
    ASSERT_STR_EQ(dotted_named->specifiers[0].name, "sin",
                  dotted_named->specifiers[0].name_length);
    ASSERT_STR_EQ(dotted_named->specifiers[1].alias, "cosine",
                  dotted_named->specifiers[1].alias_length);

}

static void assert_qualified_imports_split_group(ASTProgram const* program) {
    VJImportDecl const* split_alias = program->declarations[7]->as.import;
    ASSERT_EQ(split_alias->kind, IMPORT_MODULE_ALIAS);
    ASSERT_STR_EQ(split_alias->module_path, "./handlers/http", split_alias->module_path_length);
    ASSERT_EQ(split_alias->specifier_count, 1);
    ASSERT_STR_EQ(split_alias->specifiers[0].alias, "handlers",
                  split_alias->specifiers[0].alias_length);
}

static void assert_qualified_imports_split_namespace(ASTProgram const* program) {
    VJImportDecl const* split_namespace = program->declarations[8]->as.import;
    ASSERT_EQ(split_namespace->kind, IMPORT_NAMESPACE);
    ASSERT_STR_EQ(split_namespace->namespace_alias, "handlers",
                  split_namespace->namespace_alias_length);
    ASSERT_STR_EQ(split_namespace->module_path, "./handlers/http",
                  split_namespace->module_path_length);
}

static void assert_qualified_imports_split_named(ASTProgram const* program) {
    VJImportDecl const* split_named = program->declarations[5]->as.import;
    ASSERT_EQ(split_named->kind, IMPORT_NAMED);
    ASSERT_STR_EQ(split_named->module_path, "./handlers/http", split_named->module_path_length);
    ASSERT_EQ(split_named->specifier_count, 2);
    ASSERT_STR_EQ(split_named->specifiers[0].name, "Handler",
                  split_named->specifiers[0].name_length);
    ASSERT_STR_EQ(split_named->specifiers[1].alias, "MiddlewareAlias",
                  split_named->specifiers[1].alias_length);

}

TEST(parse_import_qualified_paths_and_multiline_boundaries) {
    const char* source =
        "import { sqrt }\n"
        "from std.math;\n"
        "import *\n"
        "as math\n"
        "from std.math;\n"
        "import json\n"
        "from std.json;\n"
        "import handlers\n"
        "from \"./handlers/http\";\n"
        "import { Handler,\n"
        "  Middleware as MiddlewareAlias,\n"
        "}\n"
        "from \"./handlers/http\";\n"
        "import\n"
        "{ Handler,\n"
        "  Middleware as MiddlewareAlias,\n"
        "}\n"
        "from\n"
        "\"./handlers/http\"\n"
        "import std.math.{ sin,\n"
        "  cos as cosine,\n"
        "};\n"
        "import\n"
        "handlers\n"
        "from\n"
        "\"./handlers/http\"\n"
        "import\n"
        "*\n"
        "as\n"
        "handlers\n"
        "from\n"
        "\"./handlers/http\"\n";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 9);

    assert_qualified_imports_standard_group(program);
    assert_qualified_imports_relative_group(program);
    assert_qualified_imports_dotted_group(program);
    assert_qualified_imports_split_group(program);
    assert_qualified_imports_split_namespace(program);
    assert_qualified_imports_split_named(program);

    arena_destroy(arena);
}

static void assert_bare_imports_first_group(ASTProgram const* program) {
    ASSERT_EQ(program->declarations[0]->as.import->kind, IMPORT_SIDE_EFFECT);
    ASSERT_EQ(program->declarations[1]->as.import->kind, IMPORT_SIDE_EFFECT);
    ASSERT_EQ(program->declarations[2]->as.import->kind, IMPORT_NAMESPACE);
    ASSERT_STR_EQ(program->declarations[2]->as.import->namespace_alias, "fs", 2);
    ASSERT_STR_EQ(program->declarations[2]->as.import->module_path, "std.fs",
                  program->declarations[2]->as.import->module_path_length);
    ASSERT_EQ(program->declarations[3]->as.import->kind, IMPORT_NAMESPACE);
    ASSERT_STR_EQ(program->declarations[3]->as.import->namespace_alias, "fs", 2);
    ASSERT_STR_EQ(program->declarations[3]->as.import->module_path, "std.fs",
                  program->declarations[3]->as.import->module_path_length);
}

static void assert_bare_imports_second_group(ASTProgram const* program) {
    ASSERT_EQ(program->declarations[4]->as.import->kind, IMPORT_SIDE_EFFECT);
    ASSERT_STR_EQ(program->declarations[4]->as.import->module_path, "std.net",
                  program->declarations[4]->as.import->module_path_length);
    ASSERT_EQ(program->declarations[5]->as.import->kind, IMPORT_SIDE_EFFECT);
    ASSERT_STR_EQ(program->declarations[5]->as.import->module_path, "std.net",
                  program->declarations[5]->as.import->module_path_length);
    ASSERT_EQ(program->declarations[6]->as.import->kind, IMPORT_SIDE_EFFECT);
    ASSERT_STR_EQ(program->declarations[6]->as.import->module_path, "./handlers/http",
                  program->declarations[6]->as.import->module_path_length);
    ASSERT_EQ(program->declarations[7]->as.import->kind, IMPORT_SIDE_EFFECT);
    ASSERT_STR_EQ(program->declarations[7]->as.import->module_path, "./handlers/http",
                  program->declarations[7]->as.import->module_path_length);
}

TEST(parse_bare_and_aliased_module_imports) {
    const char* source =
        "import mymodule;\n"
        "import std.fs;\n"
        "import std.fs as fs;\n"
        "import std.fs\n"
        "as fs;\n"
        "import std.net\n"
        "import \"std.net\"\n"
        "import \"./handlers/http\"\n"
        "import\n"
        "\"./handlers/http\"\n";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 8);
    assert_bare_imports_first_group(program);
    assert_bare_imports_second_group(program);

    arena_destroy(arena);
}

// Test parsing multiple imports
TEST(parse_multiple_imports) {
    const char* source =
        "import \"lib1\";\n"
        "import { a, b } from \"lib2\";\n"
        "import * as Lib3 from \"lib3\";\n"
        "func main() {}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 4);  // 3 imports + 1 function

    // Check first import
    ASSERT_EQ(program->declarations[0]->type, DECL_IMPORT);
    VJImportDecl const* import1 = program->declarations[0]->as.import;
    ASSERT_EQ(import1->kind, IMPORT_SIDE_EFFECT);

    // Check second import
    ASSERT_EQ(program->declarations[1]->type, DECL_IMPORT);
    VJImportDecl const* import2 = program->declarations[1]->as.import;
    ASSERT_EQ(import2->kind, IMPORT_NAMED);
    ASSERT_EQ(import2->specifier_count, 2);

    // Check third import
    ASSERT_EQ(program->declarations[2]->type, DECL_IMPORT);
    VJImportDecl const* import3 = program->declarations[2]->as.import;
    ASSERT_EQ(import3->kind, IMPORT_NAMESPACE);

    // Check function
    ASSERT_EQ(program->declarations[3]->type, DECL_FUNCTION);

    arena_destroy(arena);
}

// ============================================================================
// Namespace Resolution (::) Tests
// ============================================================================

// Test parsing scope access expression: math::sqrt
TEST(parse_scope_access_simple) {
    const char* source = "let x = math::sqrt(16);";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    // Check variable declaration
    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_VARIABLE);

    // Check that initializer is a call expression
    ASTExpr const* init = decl->as.var.initializer;
    ASSERT_NOT_NULL(init);
    ASSERT_EQ(init->type, EXPR_CALL);

    // Check that callee is a scope access
    ASTExpr const* callee = init->as.call.callee;
    ASSERT_NOT_NULL(callee);
    ASSERT_EQ(callee->type, EXPR_SCOPE_ACCESS);

    // Check scope object is identifier "math"
    ASSERT_EQ(callee->as.scope.object->type, EXPR_IDENTIFIER);
    ASSERT_STR_EQ(callee->as.scope.object->as.identifier.name, "math", 4);

    // Check scope name is "sqrt"
    ASSERT_STR_EQ(callee->as.scope.name, "sqrt", callee->as.scope.name_length);

    arena_destroy(arena);
}

// Test parsing chained scope access: std::io::println
TEST(parse_scope_access_chained) {
    const char* source = "func test() { std::io::println(\"hello\"); }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    // Check function declaration
    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_FUNCTION);

    // Get the body and check the call
    ASTFuncDecl const* func = &decl->as.func;
    ASSERT_NOT_NULL(func->body);
    ASSERT_EQ(func->body->type, STMT_BLOCK);
    ASSERT(func->body->as.block.count >= 1);

    // Get expression statement
    ASTStmt const* stmt = func->body->as.block.statements[0];
    ASSERT_EQ(stmt->type, STMT_EXPRESSION);

    // Check it's a call
    ASTExpr const* call = stmt->as.expression.expr;
    ASSERT_EQ(call->type, EXPR_CALL);

    // Check callee is chained scope access
    ASTExpr const* callee = call->as.call.callee;
    ASSERT_EQ(callee->type, EXPR_SCOPE_ACCESS);

    // The callee object should also be scope access (std::io)
    ASSERT_EQ(callee->as.scope.object->type, EXPR_SCOPE_ACCESS);

    arena_destroy(arena);
}

// Test parsing enum variant access: Option::Some
TEST(parse_enum_variant) {
    const char* source = "let x = Option::Some(42);";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 1);

    // Check variable declaration
    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_VARIABLE);

    // Check that initializer is a call expression
    ASTExpr const* init = decl->as.var.initializer;
    ASSERT_NOT_NULL(init);
    ASSERT_EQ(init->type, EXPR_CALL);

    // Check that callee is a scope access
    ASTExpr const* callee = init->as.call.callee;
    ASSERT_NOT_NULL(callee);
    ASSERT_EQ(callee->type, EXPR_SCOPE_ACCESS);

    // Check scope object is identifier "Option"
    ASSERT_EQ(callee->as.scope.object->type, EXPR_IDENTIFIER);
    ASSERT_STR_EQ(callee->as.scope.object->as.identifier.name, "Option", 6);

    // Check scope name is "Some"
    ASSERT_STR_EQ(callee->as.scope.name, "Some", callee->as.scope.name_length);

    arena_destroy(arena);
}

// Test scope vs member access distinction
TEST(parse_scope_vs_member) {
    const char* source =
        "let a = math::sqrt(16);\n"  // Scope access
        "let b = obj.field;\n";       // Member access

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    ASTProgram const* program = parse_import_test_source(arena, source);
    ASSERT_NOT_NULL(program);
    ASSERT_EQ(program->decl_count, 2);

    // First declaration - scope access
    ASTExpr const* init1 = program->declarations[0]->as.var.initializer;
    ASSERT_NOT_NULL(init1);
    ASSERT_EQ(init1->type, EXPR_CALL);
    ASSERT_EQ(init1->as.call.callee->type, EXPR_SCOPE_ACCESS);

    // Second declaration - member access
    ASTExpr const* init2 = program->declarations[1]->as.var.initializer;
    ASSERT_NOT_NULL(init2);
    ASSERT_EQ(init2->type, EXPR_MEMBER);

    arena_destroy(arena);
}

static void run_import_declaration_tests() {
    RUN_TEST(parse_import_side_effect);
    RUN_TEST(parse_import_named);
    RUN_TEST(parse_import_named_with_alias);
    RUN_TEST(parse_import_empty_named_list_rejected);
    RUN_TEST(parse_import_named_keyword_with_alias);
    RUN_TEST(parse_import_namespace);
    RUN_TEST(parse_import_module_alias_quoted_path);
    RUN_TEST(parse_import_module_alias_bare_identifier);
    RUN_TEST(parse_import_qualified_paths_and_multiline_boundaries);
    RUN_TEST(parse_bare_and_aliased_module_imports);
    RUN_TEST(parse_multiple_imports);
}

static void run_import_scope_tests() {
    RUN_TEST(parse_scope_access_simple);
    RUN_TEST(parse_scope_access_chained);
    RUN_TEST(parse_enum_variant);
    RUN_TEST(parse_scope_vs_member);
}

int main(void) {
    printf("Running import parsing tests...\n");
    run_import_declaration_tests();

    printf("\nRunning namespace resolution (::) tests...\n");
    run_import_scope_tests();

    printf("\n=== Results ===\n");
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);

    if (tests_failed == 0) {
        printf("=== All tests passed! ===\n");
        return 0;
    }
    printf("=== Some tests failed ===\n");
    return 1;
}
#include "vj/ast.hpp"
