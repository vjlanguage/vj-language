/**
 * @file test_ast_clone.cpp
 * @brief Unit tests for AST cloning utilities
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/token.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/ast_compare.hpp"
using enum ASTCompareFlags;
#include "vj/ast_clone.hpp"
using enum ASTCloneFlags;
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/module.hpp"
extern "C" {
#include "llstar_test_helpers.h"
}

#include <cstdio>
#include <cstring>

using enum Visibility;
using enum ASTTypeExprKind;

// ============================================================================
// Test Framework
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static bool test_##name(void)

#define RUN_TEST(name) do { \
    printf("  Testing %s... ", #name); \
    if (test_##name()) { \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        printf("FAILED\n"); \
        tests_failed++; \
    } \
} while (0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("\n    ASSERT FAILED: %s (line %d)\n", #cond, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("\n    ASSERT_EQ FAILED: %s != %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_NE(a, b) do { \
    if ((a) == (b)) { \
        printf("\n    ASSERT_NE FAILED: %s == %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))

// ============================================================================
// Helper Functions
// ============================================================================

static ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
}

struct DeclCloneFixture {
    Arena source_arena;
    Arena clone_arena;
    ASTProgram const* program;
    ASTDecl const* original;
    ASTDecl const* clone;
};

static bool create_decl_clone_fixture(const char* source, size_t arena_size, size_t decl_index,
                                      DeclCloneFixture* fixture) {
    if (source == nullptr || fixture == nullptr) return false;
    arena_init(&fixture->source_arena, arena_size);
    arena_init(&fixture->clone_arena, arena_size);
    fixture->program = parse_source(source, &fixture->source_arena);
    if (fixture->program == nullptr || decl_index >= fixture->program->decl_count) return false;
    fixture->original = fixture->program->declarations[decl_index];
    fixture->clone = ast_clone_decl(&fixture->clone_arena, fixture->original,
                                    AST_CLONE_DEFAULT);
    return fixture->clone != nullptr;
}

static void destroy_decl_clone_fixture(DeclCloneFixture* fixture) {
    if (fixture == nullptr) return;
    arena_destroy_contents(&fixture->source_arena);
    arena_destroy_contents(&fixture->clone_arena);
}

struct ExtendedExpressionFixture {
    ASTExpr* original;
    ASTInterpPart* parts;
    ASTStructField* fields;
    ASTExpr** macro_args;
    ASTExpr* comptime;
    ASTExpr* lambda;
};

static bool create_extended_expression_fixture(Arena* arena, Location loc,
                                               ExtendedExpressionFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) return false;
    fixture->parts = static_cast<ASTInterpPart*>(arena_alloc(arena, 2 * sizeof(ASTInterpPart)));
    if (fixture->parts == nullptr) return false;
    memset(fixture->parts, 0, 2 * sizeof(ASTInterpPart));
    fixture->parts[0].is_literal = true;
    fixture->parts[0].as.string.value = "hello ";
    fixture->parts[0].as.string.length = 6;
    fixture->parts[1].as.expr = ast_identifier(arena, "name", 4, loc);
    ASTExpr* interpolated = ast_interpolated_str(arena, fixture->parts, 2, loc);
    ASTExpr* scope = ast_scope_expr(arena, ast_identifier(arena, "Type", 4, loc), "value", 5, loc);
    fixture->fields = static_cast<ASTStructField*>(arena_alloc(arena, sizeof(ASTStructField)));
    if (fixture->fields == nullptr) return false;
    fixture->fields[0] = ASTStructField{"value", 5, scope, false, false};
    ASTExpr* structure = ast_struct_lit(arena, "Box", 3, fixture->fields, 1, loc);
    ASTPattern** destruct_elements = static_cast<ASTPattern**>(arena_alloc(arena, sizeof(ASTPattern*)));
    if (destruct_elements == nullptr) return false;
    destruct_elements[0] = ast_pattern_identifier(arena, "first", 5, false, loc);
    ASTExpr* destruct = ast_destruct_assign_expr(
        arena, ast_pattern_array(arena, destruct_elements, 1, nullptr, loc),
        ast_identifier(arena, "values", 6, loc), loc);
    fixture->macro_args = static_cast<ASTExpr**>(arena_alloc(arena, sizeof(ASTExpr*)));
    if (fixture->macro_args == nullptr) return false;
    fixture->macro_args[0] = destruct;
    ASTExpr* macro_call = ast_macro_call_expr(arena, "expand", 6, fixture->macro_args, 1, loc);
    fixture->comptime = ast_comptime_expr(
        arena, nullptr, ast_expr_stmt(arena, ast_integer_lit(arena, 7, loc), loc), true, loc);
    fixture->lambda = ast_lambda_expr(
        arena, nullptr, 0, ast_identifier(arena, "captured", 8, loc), nullptr, loc);
    if (fixture->lambda == nullptr) return false;
    fixture->lambda->as.lambda.captures = static_cast<ASTCapture*>(arena_alloc(arena, sizeof(ASTCapture)));
    if (fixture->lambda->as.lambda.captures == nullptr) return false;
    fixture->lambda->as.lambda.captures[0] = ASTCapture{"captured", 8, true, true, 2, 3};
    fixture->lambda->as.lambda.capture_count = 1;
    fixture->lambda->as.lambda.inferred_type = reinterpret_cast<Type*>(0x1234);
    ASTExpr** elements = static_cast<ASTExpr**>(arena_alloc(arena, 5 * sizeof(ASTExpr*)));
    if (elements == nullptr) return false;
    elements[0] = interpolated;
    elements[1] = structure;
    elements[2] = macro_call;
    elements[3] = fixture->comptime;
    elements[4] = fixture->lambda;
    fixture->original = ast_array_lit(arena, elements, 5, loc);
    return fixture->original != nullptr;
}

static bool verify_struct_decl_clone(ASTDecl const* original, ASTDecl const* clone) {
    ASSERT(original != nullptr);
    ASSERT(clone != nullptr);
    ASSERT_EQ(original->type, DECL_STRUCT);
    ASSERT_EQ(clone->type, DECL_STRUCT);
    ASSERT_EQ(clone->as.struct_decl.name_length, 3);
    ASSERT_NE(clone->as.struct_decl.name, original->as.struct_decl.name);
    ASSERT_EQ(clone->as.struct_decl.type_param_count, 1);
    ASSERT_NE(clone->as.struct_decl.type_params, original->as.struct_decl.type_params);
    ASSERT_EQ(clone->as.struct_decl.field_count, 1);
    ASSERT_NE(clone->as.struct_decl.fields, original->as.struct_decl.fields);
    ASSERT_NE(clone->as.struct_decl.fields[0].type_expr,
              original->as.struct_decl.fields[0].type_expr);
    ASSERT_NE(clone->as.struct_decl.fields[0].default_value,
              original->as.struct_decl.fields[0].default_value);
    ASSERT_EQ(clone->as.struct_decl.method_count, 1);
    ASSERT_NE(clone->as.struct_decl.methods, original->as.struct_decl.methods);
    ASSERT_NE(clone->as.struct_decl.methods[0], original->as.struct_decl.methods[0]);
    return true;
}

static bool verify_interface_clone(ASTDecl const* original_interface,
                                   ASTDecl const* cloned_interface) {
    ASSERT(original_interface != nullptr);
    ASSERT(cloned_interface != nullptr);
    ASSERT_EQ(original_interface->type, DECL_INTERFACE);
    ASSERT_EQ(cloned_interface->as.interface_decl.type_param_count, 1);
    ASSERT_EQ(cloned_interface->as.interface_decl.method_count, 1);
    ASSERT(!cloned_interface->as.interface_decl.methods[0].is_static);
    ASSERT_EQ(cloned_interface->as.interface_decl.field_count, 1);
    ASSERT(cloned_interface->as.interface_decl.fields[0].is_readonly);
    ASSERT_NE(cloned_interface->as.interface_decl.methods,
              original_interface->as.interface_decl.methods);
    ASSERT_NE(cloned_interface->as.interface_decl.fields,
              original_interface->as.interface_decl.fields);
    return true;
}

static bool verify_impl_clone(ASTDecl const* original_impl, ASTDecl const* cloned_impl) {
    ASSERT(original_impl != nullptr);
    ASSERT(cloned_impl != nullptr);
    ASSERT_EQ(original_impl->type, DECL_IMPL);
    ASSERT_EQ(cloned_impl->as.impl.type_param_count, 1);
    ASSERT_NE(cloned_impl->as.impl.target_type, original_impl->as.impl.target_type);
    ASSERT_NE(cloned_impl->as.impl.interface_type, original_impl->as.impl.interface_type);
    ASSERT_EQ(cloned_impl->as.impl.method_count, 2);
    ASSERT_NE(cloned_impl->as.impl.methods, original_impl->as.impl.methods);
    ASSERT_EQ(cloned_impl->as.impl.methods[0]->as.func.type_param_count, 1);
    ASSERT(cloned_impl->as.impl.methods[1]->as.func.is_operator);
    return true;
}

static bool verify_extended_expression_clone(ASTExpr const* original, ASTExpr const* clone,
                                             ASTInterpPart const* parts,
                                             ASTStructField const* fields,
                                             ASTExpr* const* macro_args,
                                             ASTExpr const* comptime,
                                             ASTExpr const* lambda) {
    ASSERT(original != nullptr);
    ASSERT(clone != nullptr);
    ASSERT_EQ(clone->as.array.elements[0]->type, EXPR_INTERPOLATED);
    ASSERT_NE(clone->as.array.elements[0]->as.interpolated.parts, parts);
    ASSERT_EQ(clone->as.array.elements[1]->type, EXPR_STRUCT);
    ASSERT_NE(clone->as.array.elements[1]->as.struct_lit.fields, fields);
    ASSERT_EQ(clone->as.array.elements[1]->as.struct_lit.fields[0].value->type,
              EXPR_SCOPE_ACCESS);
    ASSERT_EQ(clone->as.array.elements[2]->type, EXPR_MACRO_CALL);
    ASSERT_NE(clone->as.array.elements[2]->as.macro_call.args, macro_args);
    ASSERT_EQ(clone->as.array.elements[2]->as.macro_call.args[0]->type,
              EXPR_DESTRUCT_ASSIGN);
    ASSERT_EQ(clone->as.array.elements[3]->type, EXPR_COMPTIME);
    ASSERT_NE(clone->as.array.elements[3]->as.comptime.block, comptime->as.comptime.block);
    ASSERT_EQ(clone->as.array.elements[4]->as.lambda.capture_count, 1);
    ASSERT_NE(clone->as.array.elements[4]->as.lambda.captures, lambda->as.lambda.captures);
    ASSERT_EQ(clone->as.array.elements[4]->as.lambda.inferred_type,
              lambda->as.lambda.inferred_type);
    return true;
}

struct ForInCloneFixture {
    ASTStmt* original;
    ASTCatchClause* catches;
    ASTStmt* try_stmt;
    ASTStmt* comptime;
};

static bool create_for_in_clone_fixture(Arena* arena, Location loc, ForInCloneFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) return false;
    ASTStmt* throw_stmt = ast_throw_stmt(arena, ast_string_lit(arena, "boom", 4, loc), loc);
    ASTStmt** try_statements = static_cast<ASTStmt**>(arena_alloc(arena, sizeof(ASTStmt*)));
    if (try_statements == nullptr) return false;
    try_statements[0] = throw_stmt;
    ASTStmt* try_body = ast_block_stmt(arena, try_statements, 1, loc);
    fixture->catches = static_cast<ASTCatchClause*>(arena_alloc(arena, sizeof(ASTCatchClause)));
    if (fixture->catches == nullptr) return false;
    memset(fixture->catches, 0, sizeof(ASTCatchClause));
    fixture->catches[0].var_name = "error";
    fixture->catches[0].var_name_length = 5;
    fixture->catches[0].type_name = "Error";
    fixture->catches[0].type_name_length = 5;
    fixture->catches[0].body = ast_empty_stmt(arena, loc);
    ASTDecl* local = ast_var_decl(arena, "cleaned", 7, ast_bool_lit(arena, true, loc), false, loc);
    fixture->comptime = ast_comptime_stmt(arena, ast_decl_stmt(arena, local, loc), loc);
    fixture->try_stmt = ast_try_catch_stmt(arena, try_body, fixture->catches, 1,
                                           fixture->comptime, loc);
    ASTPattern** elements = static_cast<ASTPattern**>(arena_alloc(arena, 2 * sizeof(ASTPattern*)));
    if (elements == nullptr) return false;
    elements[0] = ast_pattern_identifier(arena, "key", 3, false, loc);
    elements[1] = ast_pattern_identifier(arena, "value", 5, false, loc);
    ASTPattern* pattern = ast_pattern_tuple(arena, elements, 2, loc);
    fixture->original = ast_for_in_stmt_pattern(
        arena, pattern, ast_identifier(arena, "items", 5, loc), ast_integer_lit(arena, 10, loc),
        true, fixture->try_stmt, loc);
    if (fixture->original == nullptr) return false;
    fixture->original->comments.trailing = static_cast<Comment*>(arena_alloc(arena, sizeof(Comment)));
    if (fixture->original->comments.trailing == nullptr) return false;
    fixture->original->comments.trailing[0] = Comment{"// loop", 7, true, 1};
    fixture->original->comments.trailing_count = 1;
    return true;
}

static bool verify_for_in_clone(ASTStmt const* original, ASTStmt const* clone,
                                ASTPattern const* pattern, ASTStmt const* try_stmt,
                                ASTStmt const* comptime, ASTCatchClause const* catches) {
    ASSERT(original != nullptr);
    ASSERT(clone != nullptr);
    ASSERT_EQ(clone->type, STMT_FOR_IN);
    ASSERT_NE(clone->as.for_in.pattern, pattern);
    ASSERT_NE(clone->as.for_in.iterable, original->as.for_in.iterable);
    ASSERT_NE(clone->as.for_in.range_end, original->as.for_in.range_end);
    ASSERT(clone->as.for_in.range_inclusive);
    ASSERT_NE(clone->as.for_in.body, original->as.for_in.body);
    ASSERT_EQ(clone->as.for_in.body->type, STMT_TRY);
    ASSERT_NE(clone->as.for_in.body->as.try_catch.catch_clauses, catches);
    ASSERT_NE(clone->as.for_in.body->as.try_catch.try_body, try_stmt);
    ASSERT_NE(clone->as.for_in.body->as.try_catch.finally_body, comptime);
    ASSERT_EQ(clone->as.for_in.body->as.try_catch.finally_body->type, STMT_COMPTIME);
    ASSERT_EQ(clone->as.for_in.body->as.try_catch.finally_body->as.comptime.body->type,
              STMT_DECL);
    ASSERT_NE(clone->comments.trailing, original->comments.trailing);
    return true;
}

struct ImportExportCloneFixture {
    ASTDecl const* import_decl;
    ASTDecl const* named_export_decl;
    ASTDecl const* declaration_export_decl;
    ASTDecl const* reexport_decl;
    VJImportDecl* import;
    VJExportSpecifier* export_specs;
    ASTDecl* exported_value;
    VJExportDecl* reexport;
};

static bool create_import_export_clone_fixture(Arena* arena, Location loc,
                                               ImportExportCloneFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) return false;
    fixture->import = static_cast<VJImportDecl*>(arena_alloc(arena, sizeof(VJImportDecl)));
    if (fixture->import == nullptr) return false;
    memset(fixture->import, 0, sizeof(VJImportDecl));
    fixture->import->kind = IMPORT_NAMED;
    fixture->import->module_path = "pkg/core";
    fixture->import->module_path_length = 8;
    fixture->import->location = loc;
    fixture->import->specifiers = static_cast<VJImportSpecifier*>(
        arena_alloc(arena, sizeof(VJImportSpecifier)));
    if (fixture->import->specifiers == nullptr) return false;
    fixture->import->specifiers[0] = VJImportSpecifier{"source", 6, "local", 5};
    fixture->import->specifier_count = 1;
    fixture->import->namespace_alias = "ns";
    fixture->import->namespace_alias_length = 2;
    fixture->import_decl = ast_import_decl(arena, fixture->import, loc);
    fixture->export_specs = static_cast<VJExportSpecifier*>(
        arena_alloc(arena, sizeof(VJExportSpecifier)));
    if (fixture->export_specs == nullptr) return false;
    fixture->export_specs[0] = VJExportSpecifier{"local", 5, "publicName", 10};
    VJExportDecl* named_export = static_cast<VJExportDecl*>(arena_alloc(arena, sizeof(VJExportDecl)));
    if (named_export == nullptr) return false;
    memset(named_export, 0, sizeof(VJExportDecl));
    named_export->kind = EXPORT_NAMED;
    named_export->as.named.specifiers = fixture->export_specs;
    named_export->as.named.specifier_count = 1;
    named_export->location = loc;
    named_export->as.named.from_module = "pkg/core";
    named_export->as.named.from_module_length = 8;
    fixture->named_export_decl = ast_export_decl(arena, named_export, loc);
    fixture->exported_value = ast_var_decl(
        arena, "answer", 6, ast_integer_lit(arena, 42, loc), false, loc);
    VJExportDecl* declaration_export = static_cast<VJExportDecl*>(
        arena_alloc(arena, sizeof(VJExportDecl)));
    if (declaration_export == nullptr) return false;
    memset(declaration_export, 0, sizeof(VJExportDecl));
    declaration_export->kind = EXPORT_DECLARATION;
    declaration_export->as.decl.declaration = fixture->exported_value;
    declaration_export->location = loc;
    fixture->declaration_export_decl = ast_export_decl(arena, declaration_export, loc);
    fixture->reexport = static_cast<VJExportDecl*>(arena_alloc(arena, sizeof(VJExportDecl)));
    if (fixture->reexport == nullptr) return false;
    memset(fixture->reexport, 0, sizeof(VJExportDecl));
    fixture->reexport->kind = EXPORT_ALL_AS;
    fixture->reexport->as.reexport.from_module = "pkg/extra";
    fixture->reexport->as.reexport.from_module_length = 9;
    fixture->reexport->as.reexport.alias = "extra";
    fixture->reexport->as.reexport.alias_length = 5;
    fixture->reexport->location = loc;
    fixture->reexport_decl = ast_export_decl(arena, fixture->reexport, loc);
    if (fixture->import_decl == nullptr || fixture->named_export_decl == nullptr) return false;
    if (fixture->declaration_export_decl == nullptr || fixture->reexport_decl == nullptr) {
        return false;
    }
    return true;
}

static bool verify_import_export_clone(ImportExportCloneFixture const* fixture,
                                       ASTDecl const* cloned_import,
                                       ASTDecl const* cloned_named,
                                       ASTDecl const* cloned_declaration,
                                       ASTDecl const* cloned_reexport) {
    ASSERT(fixture != nullptr);
    ASSERT(cloned_import != nullptr);
    ASSERT(cloned_named != nullptr);
    ASSERT(cloned_declaration != nullptr);
    ASSERT(cloned_reexport != nullptr);
    ASSERT_NE(cloned_import->as.import, fixture->import);
    ASSERT_NE(cloned_import->as.import->specifiers, fixture->import->specifiers);
    ASSERT_NE(cloned_named->as.export_decl->as.named.specifiers, fixture->export_specs);
    ASSERT_NE(cloned_declaration->as.export_decl->as.decl.declaration,
              fixture->exported_value);
    ASSERT_NE(cloned_reexport->as.export_decl, fixture->reexport);
    return true;
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST(clone_null_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr const* clone = ast_clone_expr(&arena, nullptr, AST_CLONE_DEFAULT);
    ASSERT_EQ(clone, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_null_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt const* clone = ast_clone_stmt(&arena, nullptr, AST_CLONE_DEFAULT);
    ASSERT_EQ(clone, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_null_decl) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTDecl const* clone = ast_clone_decl(&arena, nullptr, AST_CLONE_DEFAULT);
    ASSERT_EQ(clone, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_null_program) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram const* clone = ast_clone_program(&arena, nullptr, AST_CLONE_DEFAULT);
    ASSERT_EQ(clone, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Expression Cloning Tests
// ============================================================================

TEST(clone_integer_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* original = ast_integer_lit(&arena, 42, loc);
    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_NE(clone, original);  // Different pointers
    ASSERT_EQ(clone->type, EXPR_INTEGER);
    ASSERT_EQ(clone->as.integer_lit.value, 42);

    // Verify using comparison
    ASSERT_TRUE(ast_expr_equal(original, clone, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_float_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* original = ast_float_lit(&arena, 3.14, loc);
    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_FLOAT);
    ASSERT_EQ(clone->as.float_lit.value, 3.14);
    ASSERT_TRUE(ast_expr_equal(original, clone, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_string_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* original = ast_string_lit(&arena, "hello", 5, loc);
    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_STRING);
    ASSERT_EQ(clone->as.string_lit.length, 5);

    // String should be copied (different pointer)
    ASSERT_NE(clone->as.string_lit.value, original->as.string_lit.value);
    ASSERT(memcmp(clone->as.string_lit.value, "hello", 5) == 0);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_string_shared) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* original = ast_string_lit(&arena, "hello", 5, loc);
    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_SHARE_STRINGS);

    ASSERT_NE(clone, nullptr);

    // String should be shared (same pointer)
    ASSERT_EQ(clone->as.string_lit.value, original->as.string_lit.value);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_bool_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* original = ast_bool_lit(&arena, true, loc);
    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_BOOL);
    ASSERT_EQ(clone->as.bool_lit.value, true);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_identifier_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* original = ast_identifier(&arena, "foo", 3, loc);
    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_IDENTIFIER);
    ASSERT_EQ(clone->as.identifier.length, 3);
    ASSERT_NE(clone->as.identifier.name, original->as.identifier.name);
    ASSERT(memcmp(clone->as.identifier.name, "foo", 3) == 0);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_binary_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* left = ast_integer_lit(&arena, 1, loc);
    ASTExpr* right = ast_integer_lit(&arena, 2, loc);
    ASTExpr const* original = ast_binary_expr(&arena, left, TOKEN_PLUS, right, loc);

    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_BINARY);
    ASSERT_EQ(clone->as.binary.op, ast_token_kind(TOKEN_PLUS));

    // Children should be cloned (different pointers)
    ASSERT_NE(clone->as.binary.left, original->as.binary.left);
    ASSERT_NE(clone->as.binary.right, original->as.binary.right);

    // But structurally equal
    ASSERT_TRUE(ast_expr_equal(original, clone, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_unary_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* operand = ast_integer_lit(&arena, 5, loc);
    ASTExpr const* original = ast_unary_expr(&arena, TOKEN_MINUS, operand, true, loc);

    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_UNARY);
    ASSERT_EQ(clone->as.unary.op, ast_token_kind(TOKEN_MINUS));
    ASSERT_EQ(clone->as.unary.prefix, true);
    ASSERT_NE(clone->as.unary.operand, original->as.unary.operand);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_ternary_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* cond = ast_bool_lit(&arena, true, loc);
    ASTExpr* then_e = ast_integer_lit(&arena, 1, loc);
    ASTExpr* else_e = ast_integer_lit(&arena, 2, loc);
    ASTExpr const* original = ast_ternary_expr(&arena, cond, then_e, else_e, loc);

    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_TERNARY);
    ASSERT_NE(clone->as.ternary.condition, original->as.ternary.condition);
    ASSERT_NE(clone->as.ternary.then_expr, original->as.ternary.then_expr);
    ASSERT_NE(clone->as.ternary.else_expr, original->as.ternary.else_expr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_call_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* callee = ast_identifier(&arena, "foo", 3, loc);
    ASTExpr** args = static_cast<ASTExpr**>(arena_alloc(&arena, sizeof(ASTExpr*) * 2));
    args[0] = ast_integer_lit(&arena, 1, loc);
    args[1] = ast_integer_lit(&arena, 2, loc);
    ASTExpr const* original = ast_call_expr(&arena, callee, args, 2, loc);

    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_CALL);
    ASSERT_EQ(clone->as.call.arg_count, 2);
    ASSERT_NE(clone->as.call.callee, original->as.call.callee);
    ASSERT_NE(clone->as.call.arguments, original->as.call.arguments);
    ASSERT_NE(clone->as.call.arguments[0], original->as.call.arguments[0]);
    ASSERT_NE(clone->as.call.arguments[1], original->as.call.arguments[1]);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_array_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr** elements = static_cast<ASTExpr**>(arena_alloc(&arena, sizeof(ASTExpr*) * 3));
    elements[0] = ast_integer_lit(&arena, 1, loc);
    elements[1] = ast_integer_lit(&arena, 2, loc);
    elements[2] = ast_integer_lit(&arena, 3, loc);
    ASTExpr const* original = ast_array_lit(&arena, elements, 3, loc);

    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, EXPR_ARRAY);
    ASSERT_EQ(clone->as.array.count, 3);
    ASSERT_NE(clone->as.array.elements, original->as.array.elements);

    for (size_t i = 0; i < 3; i++) {
        ASSERT_NE(clone->as.array.elements[i], original->as.array.elements[i]);
    }

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_match_expr_with_nested_patterns) {
    Arena arena1;
    Arena arena2;
    arena_init(&arena1, 16384);
    arena_init(&arena2, 16384);
    Location const loc = {1, 1, 0};

    ASTPattern** tuple_elements = static_cast<ASTPattern**>(
        arena_alloc(&arena1, sizeof(ASTPattern*) * 2));
    tuple_elements[0] = ast_pattern_identifier(&arena1, "left", 4, false, loc);
    tuple_elements[1] = ast_pattern_wildcard(&arena1, loc);
    ASTPattern* tuple = ast_pattern_tuple(&arena1, tuple_elements, 2, loc);

    ASTPatternField* fields = static_cast<ASTPatternField*>(
        arena_alloc(&arena1, sizeof(ASTPatternField)));
    fields[0] = ASTPatternField{
        .name = "value",
        .name_length = 5,
        .pattern = ast_pattern_literal(&arena1, ast_integer_lit(&arena1, 7, loc), loc),
    };
    ASTPattern* structure = ast_pattern_struct(&arena1, "Point", 5, fields, 1, nullptr, loc);
    ASTPattern* variant = ast_pattern_variant(&arena1, "Result::Ok", 10, tuple, loc);
    ASTPattern* range = ast_pattern_range(
        &arena1, ast_integer_lit(&arena1, 1, loc), ast_integer_lit(&arena1, 9, loc), true, loc);

    ASTPattern** alternatives = static_cast<ASTPattern**>(
        arena_alloc(&arena1, sizeof(ASTPattern*) * 3));
    alternatives[0] = range;
    alternatives[1] = structure;
    alternatives[2] = variant;
    ASTPattern* guarded = ast_pattern_guard(
        &arena1, ast_pattern_or(&arena1, alternatives, 3, loc),
        ast_bool_lit(&arena1, true, loc), loc);

    ASTMatchArm* arms = static_cast<ASTMatchArm*>(
        arena_alloc(&arena1, sizeof(ASTMatchArm)));
    arms[0] = *ast_match_arm(&arena1, guarded, ast_integer_lit(&arena1, 42, loc), nullptr, false);
    ASTExpr const* original =
        ast_match_expr(&arena1, ast_identifier(&arena1, "subject", 7, loc), arms, 1, loc);

    ASTExpr const* clone = ast_clone_expr(&arena2, original, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);
    ASSERT_NE(clone->as.match.arms, original->as.match.arms);
    ASSERT_NE(clone->as.match.arms[0].pattern, original->as.match.arms[0].pattern);
    ASSERT_TRUE(ast_expr_equal(original, clone, AST_CMP_IGNORE_LOCATION));

    clone->as.match.arms[0].pattern->as.guard.condition->as.bool_lit.value = false;
    ASSERT_FALSE(ast_expr_equal(original, clone, AST_CMP_IGNORE_LOCATION));

    arena_destroy_contents(&arena1);
    arena_destroy_contents(&arena2);
    return true;
}

TEST(clone_extended_expression_families_cross_arena) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, 32768);
    arena_init(&clone_arena, 32768);
    Location const loc = {1, 1, 0};

    ExtendedExpressionFixture fixture{};
    ASSERT(create_extended_expression_fixture(&source_arena, loc, &fixture));
    ASTInterpPart* parts = fixture.parts;
    ASTStructField* fields = fixture.fields;
    ASTExpr** macro_args = fixture.macro_args;
    ASTExpr* comptime = fixture.comptime;
    ASTExpr* lambda = fixture.lambda;
    ASTExpr const* original = fixture.original;

    ASTExpr const* clone = ast_clone_expr(&clone_arena, original, AST_CLONE_DEFAULT);
    ASSERT(verify_extended_expression_clone(original, clone, parts, fields, macro_args,
                                            comptime, lambda));

    arena_destroy_contents(&source_arena);
    ASSERT(memcmp(clone->as.array.elements[0]->as.interpolated.parts[0].as.string.value,
                  "hello ", 6) == 0);
    ASSERT(memcmp(clone->as.array.elements[1]->as.struct_lit.type_name, "Box", 3) == 0);
    ASSERT(memcmp(clone->as.array.elements[2]->as.macro_call.name, "expand", 6) == 0);
    ASSERT(memcmp(clone->as.array.elements[4]->as.lambda.captures[0].name,
                  "captured", 8) == 0);

    arena_destroy_contents(&clone_arena);
    return true;
}

// ============================================================================
// Statement Cloning Tests
// ============================================================================

TEST(clone_expression_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* expr = ast_integer_lit(&arena, 42, loc);
    ASTStmt const* original = ast_expr_stmt(&arena, expr, loc);

    ASTStmt const* clone = ast_clone_stmt(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, STMT_EXPRESSION);
    ASSERT_NE(clone->as.expression.expr, original->as.expression.expr);
    ASSERT_TRUE(ast_stmt_equal(original, clone, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_block_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* expr1 = ast_integer_lit(&arena, 1, loc);
    ASTStmt* stmt1 = ast_expr_stmt(&arena, expr1, loc);
    ASTExpr* expr2 = ast_integer_lit(&arena, 2, loc);
    ASTStmt* stmt2 = ast_expr_stmt(&arena, expr2, loc);

    ASTStmt** stmts = static_cast<ASTStmt**>(arena_alloc(&arena, sizeof(ASTStmt*) * 2));
    stmts[0] = stmt1;
    stmts[1] = stmt2;
    ASTStmt const* original = ast_block_stmt(&arena, stmts, 2, loc);

    ASTStmt const* clone = ast_clone_stmt(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, STMT_BLOCK);
    ASSERT_EQ(clone->as.block.count, 2);
    ASSERT_NE(clone->as.block.statements, original->as.block.statements);
    ASSERT_NE(clone->as.block.statements[0], original->as.block.statements[0]);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_if_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* cond = ast_bool_lit(&arena, true, loc);
    ASTExpr* body_expr = ast_integer_lit(&arena, 1, loc);
    ASTStmt* body = ast_expr_stmt(&arena, body_expr, loc);
    ASTStmt const* original = ast_if_stmt(&arena, cond, body, nullptr, loc);

    ASTStmt const* clone = ast_clone_stmt(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, STMT_IF);
    ASSERT_NE(clone->as.if_stmt.condition, original->as.if_stmt.condition);
    ASSERT_NE(clone->as.if_stmt.then_branch, original->as.if_stmt.then_branch);
    ASSERT_EQ(clone->as.if_stmt.else_branch, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_while_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* cond = ast_bool_lit(&arena, true, loc);
    ASTExpr* body_expr = ast_integer_lit(&arena, 1, loc);
    ASTStmt* body = ast_expr_stmt(&arena, body_expr, loc);
    ASTStmt const* original = ast_while_stmt(&arena, cond, body, loc);

    ASTStmt const* clone = ast_clone_stmt(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, STMT_WHILE);
    ASSERT_NE(clone->as.while_stmt.condition, original->as.while_stmt.condition);
    ASSERT_NE(clone->as.while_stmt.body, original->as.while_stmt.body);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_return_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* value = ast_integer_lit(&arena, 42, loc);
    ASTStmt const* original = ast_return_stmt(&arena, value, loc);

    ASTStmt const* clone = ast_clone_stmt(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, STMT_RETURN);
    ASSERT_NE(clone->as.return_stmt.value, original->as.return_stmt.value);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_control_stmts) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTStmt const* break_orig = ast_break_stmt(&arena, loc);
    ASTStmt const* break_clone = ast_clone_stmt(&arena, break_orig, AST_CLONE_DEFAULT);
    ASSERT_NE(break_clone, nullptr);
    ASSERT_EQ(break_clone->type, STMT_BREAK);

    ASTStmt const* cont_orig = ast_continue_stmt(&arena, loc);
    ASTStmt const* cont_clone = ast_clone_stmt(&arena, cont_orig, AST_CLONE_DEFAULT);
    ASSERT_NE(cont_clone, nullptr);
    ASSERT_EQ(cont_clone->type, STMT_CONTINUE);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_for_in_try_comptime_cross_arena) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, 32768);
    arena_init(&clone_arena, 32768);
    Location const loc = {1, 1, 0};
    ForInCloneFixture fixture{};
    ASSERT(create_for_in_clone_fixture(&source_arena, loc, &fixture));
    ASTStmt* original = fixture.original;

    ASTStmt const* clone = ast_clone_stmt(&clone_arena, original, AST_CLONE_DEFAULT);
    ASSERT(verify_for_in_clone(original, clone,
                               original->as.for_in.pattern, fixture.try_stmt,
                               fixture.comptime, fixture.catches));

    arena_destroy_contents(&source_arena);
    ASSERT(memcmp(clone->as.for_in.pattern->as.array.elements[1]->as.identifier.name,
                  "value", 5) == 0);
    ASSERT(memcmp(clone->as.for_in.body->as.try_catch.catch_clauses[0].var_name,
                  "error", 5) == 0);
    ASSERT(memcmp(clone->comments.trailing[0].text, "// loop", 7) == 0);

    arena_destroy_contents(&clone_arena);
    return true;
}

// ============================================================================
// Declaration Cloning Tests
// ============================================================================

TEST(clone_var_decl) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* init = ast_integer_lit(&arena, 42, loc);
    ASTDecl const* original = ast_var_decl(&arena, "x", 1, init, false, loc);

    ASTDecl const* clone = ast_clone_decl(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, DECL_VARIABLE);
    ASSERT_EQ(clone->as.var.name_length, 1);
    ASSERT_NE(clone->as.var.name, original->as.var.name);
    ASSERT_NE(clone->as.var.initializer, original->as.var.initializer);
    ASSERT_EQ(clone->as.var.is_mutable, false);

    ASSERT_TRUE(ast_decl_equal(original, clone, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_func_decl) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTParam* params = static_cast<ASTParam*>(arena_alloc(&arena, sizeof(ASTParam)));
    memset(params, 0, sizeof(ASTParam));
    params[0].name = "x";
    params[0].name_length = 1;
    params[0].type_name = nullptr;
    params[0].type_name_length = 0;
    params[0].is_variadic = false;

    ASTExpr* ret_expr = ast_identifier(&arena, "x", 1, loc);
    ASTStmt* ret_stmt = ast_return_stmt(&arena, ret_expr, loc);
    ASTStmt** stmts = static_cast<ASTStmt**>(arena_alloc(&arena, sizeof(ASTStmt*)));
    stmts[0] = ret_stmt;
    ASTStmt* body = ast_block_stmt(&arena, stmts, 1, loc);

    ASTDecl const* original = ast_func_decl(&arena, "identity", 8, params, 1, body, nullptr, 0,
                                            false, false, TOKEN_ERROR, nullptr, 0, loc);

    ASTDecl const* clone = ast_clone_decl(&arena, original, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->type, DECL_FUNCTION);
    ASSERT_EQ(clone->as.func.name_length, 8);
    ASSERT_NE(clone->as.func.name, original->as.func.name);
    ASSERT_EQ(clone->as.func.param_count, 1);
    ASSERT_NE(clone->as.func.params, original->as.func.params);
    ASSERT_NE(clone->as.func.body, original->as.func.body);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_struct_decl_cross_arena) {
    DeclCloneFixture fixture{};
    ASSERT(create_decl_clone_fixture(
        "struct Box<T> {\n"
        "    value: T = 7,\n"
        "    func get() -> T { return value; }\n"
        "}\n",
        16384, 0, &fixture));
    ASTDecl const* original = fixture.original;
    ASTDecl const* clone = fixture.clone;
    ASSERT(verify_struct_decl_clone(original, clone));

    arena_destroy_contents(&fixture.source_arena);
    ASSERT(memcmp(clone->as.struct_decl.name, "Box", 3) == 0);
    ASSERT(memcmp(clone->as.struct_decl.fields[0].name, "value", 5) == 0);
    ASSERT(memcmp(clone->as.struct_decl.methods[0]->as.func.name, "get", 3) == 0);

    arena_destroy_contents(&fixture.clone_arena);
    return true;
}

TEST(clone_enum_decl_cross_arena) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, 16384);
    arena_init(&clone_arena, 16384);

    ASTProgram const* program =
        parse_source("enum Result<T> { None, Some(T), Error { code: int } }", &source_arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);
    ASTDecl const* original = program->declarations[0];
    ASSERT_EQ(original->type, DECL_ENUM);

    ASTDecl const* clone = ast_clone_decl(&clone_arena, original, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->as.enum_decl.type_param_count, 1);
    ASSERT_NE(clone->as.enum_decl.type_params, original->as.enum_decl.type_params);
    ASSERT_EQ(clone->as.enum_decl.variant_count, 3);
    ASSERT_NE(clone->as.enum_decl.variants, original->as.enum_decl.variants);
    ASSERT_EQ(clone->as.enum_decl.variants[1].tuple_type_count, 1);
    ASSERT_NE(clone->as.enum_decl.variants[1].tuple_types,
              original->as.enum_decl.variants[1].tuple_types);
    ASSERT_EQ(clone->as.enum_decl.variants[2].field_count, 1);
    ASSERT_NE(clone->as.enum_decl.variants[2].fields,
              original->as.enum_decl.variants[2].fields);

    arena_destroy_contents(&source_arena);
    ASSERT(memcmp(clone->as.enum_decl.name, "Result", 6) == 0);
    ASSERT(memcmp(clone->as.enum_decl.variants[1].name, "Some", 4) == 0);
    ASSERT(memcmp(clone->as.enum_decl.variants[2].fields[0].name, "code", 4) == 0);

    arena_destroy_contents(&clone_arena);
    return true;
}

TEST(clone_interface_and_impl_cross_arena) {
    DeclCloneFixture interface_fixture{};
    ASSERT(create_decl_clone_fixture(
        "interface Readable<T> {\n"
        "    func create(value: T) -> T;\n"
        "    readonly value: T;\n"
        "}\n"
        "impl<T> Readable<List<T>> for Box<List<T>> {\n"
        "    func get<U>(fallback: U) -> List<T> { return fallback; }\n"
        "    func operator+(other: Box<List<T>>) -> Box<List<T>> { return other; }\n"
        "}\n",
        32768, 0, &interface_fixture));
    ASTDecl const* original_interface = interface_fixture.original;
    ASTDecl const* original_impl = interface_fixture.program->declarations[1];
    ASTDecl const* cloned_interface = interface_fixture.clone;
    ASTDecl const* cloned_impl = ast_clone_decl(
        &interface_fixture.clone_arena, original_impl, AST_CLONE_DEFAULT);
    ASSERT(verify_interface_clone(original_interface, cloned_interface));
    ASSERT(verify_impl_clone(original_impl, cloned_impl));

    arena_destroy_contents(&interface_fixture.source_arena);
    ASSERT(memcmp(cloned_interface->as.interface_decl.name, "Readable", 8) == 0);
    ASSERT(memcmp(cloned_impl->as.impl.type_name, "Box", 3) == 0);
    ASSERT(memcmp(cloned_impl->as.impl.interface_name, "Readable", 8) == 0);
    ASSERT(memcmp(cloned_impl->as.impl.methods[0]->as.func.name, "get", 3) == 0);

    arena_destroy_contents(&interface_fixture.clone_arena);
    return true;
}

TEST(clone_macro_alias_and_module_cross_arena) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, 16384);
    arena_init(&clone_arena, 16384);
    Location const loc = {1, 1, 0};

    ASTTypeParam* params = static_cast<ASTTypeParam*>(
        arena_alloc(&source_arena, sizeof(ASTTypeParam)));
    memset(params, 0, sizeof(ASTTypeParam));
    params[0].name = "T";
    params[0].name_length = 1;
    ASTDecl* alias = ast_type_alias_decl(
        &source_arena, "Maybe", 5, params, 1,
        ast_type_nullable(&source_arena, ast_type_generic_param(&source_arena, "T", 1, loc), loc),
        loc);

    ASTParam* macro_params = static_cast<ASTParam*>(
        arena_alloc(&source_arena, sizeof(ASTParam)));
    memset(macro_params, 0, sizeof(ASTParam));
    macro_params[0].name = "value";
    macro_params[0].name_length = 5;
    ASTStmt* macro_body = ast_expr_stmt(
        &source_arena, ast_identifier(&source_arena, "value", 5, loc), loc);
    ASTDecl* macro = ast_macro_decl(
        &source_arena, "identity", 8, macro_params, 1, macro_body, loc);

    ASTDecl** declarations = static_cast<ASTDecl**>(
        arena_alloc(&source_arena, 2 * sizeof(ASTDecl*)));
    declarations[0] = alias;
    declarations[1] = macro;
    ASTDecl const* module = ast_module_decl(&source_arena, "core", 4, declarations, 2, loc);

    ASTDecl const* clone = ast_clone_decl(&clone_arena, module, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->as.module.decl_count, 2);
    ASSERT_NE(clone->as.module.declarations, module->as.module.declarations);
    ASSERT_EQ(clone->as.module.declarations[0]->type, DECL_TYPE_ALIAS);
    ASSERT_EQ(clone->as.module.declarations[0]->as.type_alias.type_param_count, 1);
    ASSERT_NE(clone->as.module.declarations[0]->as.type_alias.aliased_type,
              alias->as.type_alias.aliased_type);
    ASSERT_EQ(clone->as.module.declarations[1]->type, DECL_MACRO);
    ASSERT_NE(clone->as.module.declarations[1]->as.macro.params, macro->as.macro.params);
    ASSERT_NE(clone->as.module.declarations[1]->as.macro.body, macro->as.macro.body);

    arena_destroy_contents(&source_arena);
    ASSERT(memcmp(clone->as.module.name, "core", 4) == 0);
    ASSERT(memcmp(clone->as.module.declarations[0]->as.type_alias.name, "Maybe", 5) == 0);
    ASSERT(memcmp(clone->as.module.declarations[1]->as.macro.name, "identity", 8) == 0);

    arena_destroy_contents(&clone_arena);
    return true;
}

TEST(clone_nested_generic_type_contract_cross_arena) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, 32768);
    arena_init(&clone_arena, 32768);
    Location const loc = {1, 1, 0};

    ASTTypeParam* params = static_cast<ASTTypeParam*>(
        arena_alloc(&source_arena, sizeof(ASTTypeParam)));
    memset(params, 0, sizeof(ASTTypeParam));
    params[0].name = "T";
    params[0].name_length = 1;
    params[0].constraint = ast_type_named(&source_arena, "Comparable", 10, loc);
    params[0].default_type = ast_type_named(&source_arena, "int", 3, loc);

    ASTTypeExpr* nullable_t = ast_type_nullable(
        &source_arena, ast_type_generic_param(&source_arena, "T", 1, loc), loc);
    ASTTypeExpr* array_t = ast_type_array(&source_arena, nullable_t, loc);
    ASTTypeExpr** union_members = static_cast<ASTTypeExpr**>(
        arena_alloc(&source_arena, 2 * sizeof(ASTTypeExpr*)));
    union_members[0] = ast_type_generic_param(&source_arena, "T", 1, loc);
    union_members[1] = ast_type_named(&source_arena, "string", 6, loc);
    ASTTypeExpr* union_type = ast_type_union(&source_arena, union_members, 2, loc);
    ASTTypeExpr** applied_args = static_cast<ASTTypeExpr**>(
        arena_alloc(&source_arena, 2 * sizeof(ASTTypeExpr*)));
    applied_args[0] = array_t;
    applied_args[1] = union_type;
    ASTTypeExpr* applied = ast_type_applied(
        &source_arena, ast_type_named(&source_arena, "Result", 6, loc), applied_args, 2, loc);
    ASTDecl const* original =
        ast_type_alias_decl(&source_arena, "Nested", 6, params, 1, applied, loc);

    ASTDecl const* clone = ast_clone_decl(&clone_arena, original, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);
    ASSERT(ast_decl_equal(original, clone, AST_CMP_DEFAULT));
    ASSERT_NE(clone->as.type_alias.type_params, original->as.type_alias.type_params);
    ASSERT_NE(clone->as.type_alias.type_params[0].constraint,
              original->as.type_alias.type_params[0].constraint);
    ASSERT_NE(clone->as.type_alias.aliased_type, original->as.type_alias.aliased_type);
    ASSERT_EQ(clone->as.type_alias.aliased_type->kind, AST_TYPE_APPLIED);
    ASSERT_NE(clone->as.type_alias.aliased_type->as.applied.base,
              original->as.type_alias.aliased_type->as.applied.base);
    ASSERT_NE(clone->as.type_alias.aliased_type->as.applied.type_args[0],
              original->as.type_alias.aliased_type->as.applied.type_args[0]);
    ASSERT_NE(clone->as.type_alias.aliased_type->as.applied.type_args[1],
              original->as.type_alias.aliased_type->as.applied.type_args[1]);

    arena_destroy_contents(&source_arena);
    ASSERT(ast_decl_equal(clone, clone, AST_CMP_DEFAULT));
    ASSERT(memcmp(clone->as.type_alias.name, "Nested", 6) == 0);
    ASSERT(memcmp(clone->as.type_alias.aliased_type->as.applied.base->as.named.name,
                  "Result", 6) == 0);

    arena_destroy_contents(&clone_arena);
    return true;
}

TEST(clone_import_export_cross_arena) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, 32768);
    arena_init(&clone_arena, 32768);
    Location const loc = {1, 1, 0};
    ImportExportCloneFixture fixture{};
    ASSERT(create_import_export_clone_fixture(&source_arena, loc, &fixture));

    ASTDecl const* cloned_import = ast_clone_decl(&clone_arena, fixture.import_decl,
                                                  AST_CLONE_DEFAULT);
    ASTDecl const* cloned_named =
        ast_clone_decl(&clone_arena, fixture.named_export_decl, AST_CLONE_DEFAULT);
    ASTDecl const* cloned_declaration =
        ast_clone_decl(&clone_arena, fixture.declaration_export_decl, AST_CLONE_DEFAULT);
    ASTDecl const* cloned_reexport = ast_clone_decl(&clone_arena, fixture.reexport_decl,
                                                    AST_CLONE_DEFAULT);
    ASSERT(verify_import_export_clone(&fixture, cloned_import, cloned_named, cloned_declaration,
                                      cloned_reexport));

    arena_destroy_contents(&source_arena);
    ASSERT(memcmp(cloned_import->as.import->module_path, "pkg/core", 8) == 0);
    ASSERT(memcmp(cloned_named->as.export_decl->as.named.from_module, "pkg/core", 8) == 0);
    ASSERT(memcmp(cloned_declaration->as.export_decl->as.decl.declaration->as.var.name,
                  "answer", 6) == 0);
    ASSERT(memcmp(cloned_reexport->as.export_decl->as.reexport.alias, "extra", 5) == 0);

    arena_destroy_contents(&clone_arena);
    return true;
}

TEST(clone_declaration_metadata_cross_arena) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, 8192);
    arena_init(&clone_arena, 8192);
    Location const loc = {1, 1, 0};
    ASTDecl* original = ast_var_decl(
        &source_arena, "value", 5, ast_integer_lit(&source_arena, 1, loc), false, loc);
    original->visibility = VisibilityInfo{VISIBILITY_MODULE, "core::internal", 14};
    original->comments.leading = static_cast<Comment*>(
        arena_alloc(&source_arena, sizeof(Comment)));
    original->comments.leading[0] = Comment{"// contract", 11, true, 1};
    original->comments.leading_count = 1;
    ASTDecl const* clone = ast_clone_decl(&clone_arena, original, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);
    ASSERT_NE(clone->visibility.module_path, original->visibility.module_path);
    ASSERT_NE(clone->comments.leading, original->comments.leading);
    ASSERT_NE(clone->comments.leading[0].text, original->comments.leading[0].text);
    arena_destroy_contents(&source_arena);
    ASSERT(memcmp(clone->visibility.module_path, "core::internal", 14) == 0);
    ASSERT(memcmp(clone->comments.leading[0].text, "// contract", 11) == 0);
    arena_destroy_contents(&clone_arena);
    return true;
}

TEST(clone_deep_destructure_decl_cross_arena) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, 8192);
    arena_init(&clone_arena, 8192);
    Location const loc = {1, 1, 0};

    ASTPattern** level3_elements = static_cast<ASTPattern**>(
        arena_alloc(&source_arena, sizeof(ASTPattern*)));
    level3_elements[0] = ast_pattern_identifier(&source_arena, "leaf", 4, false, loc);
    ASTPattern* level3 =
        ast_pattern_array(&source_arena, level3_elements, 1, nullptr, loc);
    ASTPattern** level2_elements = static_cast<ASTPattern**>(
        arena_alloc(&source_arena, sizeof(ASTPattern*)));
    level2_elements[0] = level3;
    ASTPattern* level2 =
        ast_pattern_array(&source_arena, level2_elements, 1, nullptr, loc);
    ASTPattern** level1_elements = static_cast<ASTPattern**>(
        arena_alloc(&source_arena, sizeof(ASTPattern*)));
    level1_elements[0] = level2;
    ASTPattern* level1 =
        ast_pattern_array(&source_arena, level1_elements, 1, nullptr, loc);
    ASTDecl const* original = ast_destruct_decl(
        &source_arena, level1, ast_array_lit(&source_arena, nullptr, 0, loc), false, loc);

    ASTDecl const* clone = ast_clone_decl(&clone_arena, original, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);
    ASSERT_NE(clone->as.destruct.pattern, original->as.destruct.pattern);
    ASSERT_NE(clone->as.destruct.pattern->as.array.elements[0], level2);
    ASSERT_NE(clone->as.destruct.pattern->as.array.elements[0]->as.array.elements[0], level3);
    ASSERT_EQ(clone->as.destruct.pattern->as.array.elements[0]
                  ->as.array.elements[0]->as.array.element_count, 1);

    arena_destroy_contents(&source_arena);
    ASTPattern const* cloned_level3 =
        clone->as.destruct.pattern->as.array.elements[0]->as.array.elements[0];
    ASSERT(memcmp(cloned_level3->as.array.elements[0]->as.identifier.name, "leaf", 4) == 0);

    arena_destroy_contents(&clone_arena);
    return true;
}

// ============================================================================
// Program Cloning Tests
// ============================================================================

TEST(clone_program_simple) {
    Arena arena1;
    Arena arena2;
    arena_init(&arena1, 4096);
    arena_init(&arena2, 4096);

    ASTProgram const* original = parse_source("let x = 42", &arena1);
    ASSERT_NE(original, nullptr);

    ASTProgram const* clone = ast_clone_program(&arena2, original, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);
    ASSERT_NE(clone, original);

    // Verify structure is equal
    ASSERT_TRUE(ast_program_equal(original, clone, AST_CMP_IGNORE_LOCATION));

    arena_destroy_contents(&arena1);
    arena_destroy_contents(&arena2);
    return true;
}

TEST(clone_program_complex) {
    Arena arena1;
    Arena arena2;
    arena_init(&arena1, 8192);
    arena_init(&arena2, 8192);

    const char* source =
        "let x = 1\n"
        "let y = 2\n"
        "x + y * 2";

    ASTProgram const* original = parse_source(source, &arena1);
    ASSERT_NE(original, nullptr);

    ASTProgram const* clone = ast_clone_program(&arena2, original, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);

    ASSERT_EQ(clone->decl_count, original->decl_count);
    ASSERT_EQ(clone->stmt_count, original->stmt_count);
    ASSERT_TRUE(ast_program_equal(original, clone, AST_CMP_IGNORE_LOCATION));

    arena_destroy_contents(&arena1);
    arena_destroy_contents(&arena2);
    return true;
}

// ============================================================================
// Clone Flag Tests
// ============================================================================

TEST(clone_reset_location) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {10, 5, 100};
    ASTExpr const* original = ast_integer_lit(&arena, 42, loc);

    ASTExpr const* clone = ast_clone_expr(&arena, original, AST_CLONE_RESET_LOCATION);

    ASSERT_NE(clone, nullptr);
    ASSERT_EQ(clone->location.line, 0);
    ASSERT_EQ(clone->location.column, 0);
    ASSERT_EQ(clone->location.offset, 0);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_independence) {
    Arena arena1;
    Arena arena2;
    arena_init(&arena1, 4096);
    arena_init(&arena2, 4096);

    // Parse into arena1
    ASTProgram const* original = parse_source("let x = 42", &arena1);
    ASSERT_NE(original, nullptr);

    // Clone into arena2
    ASTProgram const* clone = ast_clone_program(&arena2, original, AST_CLONE_DEFAULT);
    ASSERT_NE(clone, nullptr);

    // Destroy arena1 - clone should still be valid
    arena_destroy_contents(&arena1);

    // Clone should still have valid data (in arena2)
    ASSERT_NE(clone->declarations, nullptr);
    ASSERT_EQ(clone->decl_count, 1);
    ASSERT_EQ(clone->declarations[0]->type, DECL_VARIABLE);

    arena_destroy_contents(&arena2);
    return true;
}

// ============================================================================
// Parameter Cloning Tests
// ============================================================================

TEST(clone_params) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTParam original[2] = {
        {"x", 1, "int", 3, nullptr, false, nullptr},
        {"y", 1, "float", 5, nullptr, true, nullptr}
    };

    ASTParam const* clone = ast_clone_params(&arena, original, 2, AST_CLONE_DEFAULT);

    ASSERT_NE(clone, nullptr);
    ASSERT_NE(clone, original);

    ASSERT_EQ(clone[0].name_length, 1);
    ASSERT_NE(clone[0].name, original[0].name);
    ASSERT_EQ(clone[0].is_variadic, false);

    ASSERT_EQ(clone[1].name_length, 1);
    ASSERT_EQ(clone[1].is_variadic, true);
    ASSERT_EQ(clone[1].type_name_length, 5);

    arena_destroy_contents(&arena);
    return true;
}

TEST(clone_params_null) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTParam const* clone = ast_clone_params(&arena, nullptr, 0, AST_CLONE_DEFAULT);
    ASSERT_EQ(clone, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_clone_null_tests(void) {
    printf("Null Safety Tests:\n");
    RUN_TEST(clone_null_expr);
    RUN_TEST(clone_null_stmt);
    RUN_TEST(clone_null_decl);
    RUN_TEST(clone_null_program);
}

static void run_clone_basic_expression_tests(void) {
    printf("\nExpression Cloning Tests:\n");
    RUN_TEST(clone_integer_expr);
    RUN_TEST(clone_float_expr);
    RUN_TEST(clone_string_expr);
    RUN_TEST(clone_string_shared);
    RUN_TEST(clone_bool_expr);
    RUN_TEST(clone_identifier_expr);
    RUN_TEST(clone_binary_expr);
    RUN_TEST(clone_unary_expr);
    RUN_TEST(clone_ternary_expr);
    RUN_TEST(clone_call_expr);
    RUN_TEST(clone_array_expr);
}

static void run_clone_extended_expression_tests(void) {
    printf("\nExtended Expression Cloning Tests:\n");
    RUN_TEST(clone_match_expr_with_nested_patterns);
    RUN_TEST(clone_extended_expression_families_cross_arena);
}

static void run_clone_statement_tests(void) {
    printf("\nStatement Cloning Tests:\n");
    RUN_TEST(clone_expression_stmt);
    RUN_TEST(clone_block_stmt);
    RUN_TEST(clone_if_stmt);
    RUN_TEST(clone_while_stmt);
    RUN_TEST(clone_return_stmt);
    RUN_TEST(clone_control_stmts);
    RUN_TEST(clone_for_in_try_comptime_cross_arena);
}

static void run_clone_declaration_tests(void) {
    printf("\nDeclaration Cloning Tests:\n");
    RUN_TEST(clone_var_decl);
    RUN_TEST(clone_func_decl);
    RUN_TEST(clone_struct_decl_cross_arena);
    RUN_TEST(clone_enum_decl_cross_arena);
    RUN_TEST(clone_interface_and_impl_cross_arena);
    RUN_TEST(clone_macro_alias_and_module_cross_arena);
    RUN_TEST(clone_nested_generic_type_contract_cross_arena);
    RUN_TEST(clone_import_export_cross_arena);
    RUN_TEST(clone_declaration_metadata_cross_arena);
    RUN_TEST(clone_deep_destructure_decl_cross_arena);
}

static void run_clone_program_tests(void) {
    printf("\nProgram Cloning Tests:\n");
    RUN_TEST(clone_program_simple);
    RUN_TEST(clone_program_complex);
}

static void run_clone_flag_tests(void) {
    printf("\nClone Flag Tests:\n");
    RUN_TEST(clone_reset_location);
    RUN_TEST(clone_independence);
}

static void run_clone_parameter_tests(void) {
    printf("\nParameter Cloning Tests:\n");
    RUN_TEST(clone_params);
    RUN_TEST(clone_params_null);
}

int main(void) {
    printf("\n=== AST Clone Tests ===\n\n");
    run_clone_null_tests();
    run_clone_basic_expression_tests();
    run_clone_extended_expression_tests();
    run_clone_statement_tests();
    run_clone_declaration_tests();
    run_clone_program_tests();
    run_clone_flag_tests();
    run_clone_parameter_tests();

    printf("\n=== Results: %d/%d tests passed ===\n\n",
           tests_passed, tests_passed + tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
