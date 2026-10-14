/**
 * @file test_func_type_syntax.cpp
 * @brief Tests for function type syntax parsing: func(params) -> return_type
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>
#include "../../include/vj/ast.hpp"
using enum ASTTypeExprKind;
#include "../../include/vj/arena.hpp"
#include "../../include/vj/ast_clone.hpp"
#include "../../include/vj/ast_compare.hpp"
using enum ASTCompareFlags;
#include "llstar_test_helpers.h"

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
    if (static_cast<bool>(cond) == false) { \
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

#define ASSERT_STR_N_EQ(expected, actual, len) do { \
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
// Function Type Syntax Tests
// ============================================================================

// Test: type Callback = func() -> void
TEST(func_type_no_params) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Callback = func() -> void;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT(decl != nullptr);
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT_EQ(0, alias->aliased_type->as.function.param_count);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    ASSERT(return_type != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, return_type->kind);
    ASSERT_STR_N_EQ("void", return_type->as.named.name, return_type->as.named.length);

    arena_destroy(arena);
}

// Test: type UnaryOp = func(int) -> int
TEST(func_type_single_param) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type UnaryOp = func(int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT(decl != nullptr);
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT_EQ(1, alias->aliased_type->as.function.param_count);

    ASTTypeExpr const* param = alias->aliased_type->as.function.param_types[0];
    ASSERT(param != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, param->kind);
    ASSERT_STR_N_EQ("int", param->as.named.name, param->as.named.length);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    ASSERT(return_type != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, return_type->kind);
    ASSERT_STR_N_EQ("int", return_type->as.named.name, return_type->as.named.length);

    arena_destroy(arena);
}

// Test: type BinaryOp = func(int, int) -> int
TEST(func_type_multiple_params) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type BinaryOp = func(int, int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT(decl != nullptr);
    ASSERT_EQ(DECL_TYPE_ALIAS, decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT(alias->aliased_type != nullptr);
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT_EQ(2, alias->aliased_type->as.function.param_count);

    // First param
    ASTTypeExpr const* param1 = alias->aliased_type->as.function.param_types[0];
    ASSERT(param1 != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, param1->kind);
    ASSERT_STR_N_EQ("int", param1->as.named.name, param1->as.named.length);

    // Second param
    ASTTypeExpr const* param2 = alias->aliased_type->as.function.param_types[1];
    ASSERT(param2 != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, param2->kind);
    ASSERT_STR_N_EQ("int", param2->as.named.name, param2->as.named.length);

    arena_destroy(arena);
}

// Test: type Transform = func(string) -> string
TEST(func_type_string_params) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Transform = func(string) -> string;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT_EQ(1, alias->aliased_type->as.function.param_count);

    ASTTypeExpr const* param = alias->aliased_type->as.function.param_types[0];
    ASSERT_STR_N_EQ("string", param->as.named.name, param->as.named.length);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    ASSERT_STR_N_EQ("string", return_type->as.named.name, return_type->as.named.length);

    arena_destroy(arena);
}

// Test: type Predicate = func(int) -> bool
TEST(func_type_bool_return) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Predicate = func(int) -> bool;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    ASSERT_STR_N_EQ("bool", return_type->as.named.name, return_type->as.named.length);

    arena_destroy(arena);
}

// Test: Type alias with function returning void: type Action = func() -> void
TEST(func_type_void_return) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Action = func() -> void;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT_EQ(0, alias->aliased_type->as.function.param_count);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    ASSERT_STR_N_EQ("void", return_type->as.named.name, return_type->as.named.length);

    arena_destroy(arena);
}

// Test: Function parameter with function type
TEST(func_param_with_func_type) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "func apply(f: func(int) -> int, x: int) -> int { return f(x); }";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASSERT_EQ(1, program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    ASSERT(decl != nullptr);
    ASSERT_EQ(DECL_FUNCTION, decl->type);

    ASTFuncDecl const* func = &decl->as.func;
    ASSERT_EQ(2, func->param_count);

    // First param should be a function type
    ASTParam const* param_f = &func->params[0];
    ASSERT(param_f->type_expr != nullptr);
    ASSERT_EQ(AST_TYPE_FUNCTION, param_f->type_expr->kind);
    ASSERT_EQ(1, param_f->type_expr->as.function.param_count);

    // Second param should be int
    ASTParam const* param_x = &func->params[1];
    ASSERT(param_x->type_expr != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, param_x->type_expr->kind);

    arena_destroy(arena);
}

// Test: Nested function types: func(func(int) -> int) -> int
TEST(nested_func_type) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type HigherOrder = func(func(int) -> int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT_EQ(1, alias->aliased_type->as.function.param_count);

    // The param should itself be a function type
    ASTTypeExpr const* inner_func = alias->aliased_type->as.function.param_types[0];
    ASSERT_EQ(AST_TYPE_FUNCTION, inner_func->kind);
    ASSERT_EQ(1, inner_func->as.function.param_count);

    arena_destroy(arena);
}

// Test: Function returning function: func() -> func(int) -> int
TEST(func_returning_func) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Factory = func() -> func(int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT_EQ(0, alias->aliased_type->as.function.param_count);

    // The return type should be a function type
    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    ASSERT_EQ(AST_TYPE_FUNCTION, return_type->kind);
    ASSERT_EQ(1, return_type->as.function.param_count);

    arena_destroy(arena);
}

// Test: Function type with three params
TEST(func_type_three_params) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type TernaryOp = func(int, int, int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT_EQ(3, alias->aliased_type->as.function.param_count);

    arena_destroy(arena);
}

// Test: Nullable function type: func(int) -> int?
TEST(func_type_nullable_return) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type MaybeInt = func(int) -> int?;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);

    // The return type should be nullable
    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    ASSERT_EQ(AST_TYPE_NULLABLE, return_type->kind);

    arena_destroy(arena);
}

// Test: Array of function types: func(int) -> [int]
// Note: This parses as func(int) -> ([int]) due to precedence
TEST(func_type_array_return) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type ArrayProducer = func(int) -> [int];";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);

    // The return type should be an array
    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    ASSERT_EQ(AST_TYPE_ARRAY, return_type->kind);

    arena_destroy(arena);
}

TEST(fixed_array_type_preserves_size) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Triple = [int; 3];";
    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASTTypeExpr const* type = program->declarations[0]->as.type_alias.aliased_type;
    ASSERT_EQ(AST_TYPE_ARRAY, type->kind);
    ASSERT_EQ(3, type->as.array.size);
    arena_destroy(arena);
}

// Test: Variadic function type: func(rest: any...) -> void
TEST(func_type_variadic_any_param) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Next = func(rest: any...) -> void;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    ASSERT_EQ(AST_TYPE_FUNCTION, alias->aliased_type->kind);
    ASSERT(alias->aliased_type->as.function.is_variadic);
    ASSERT_EQ(1, alias->aliased_type->as.function.param_count);
    ASSERT(alias->aliased_type->as.function.param_names != nullptr);
    ASSERT_STR_N_EQ("rest",
                    alias->aliased_type->as.function.param_names[0],
                    alias->aliased_type->as.function.param_name_lengths[0]);

    ASTTypeExpr const* param = alias->aliased_type->as.function.param_types[0];
    ASSERT(param != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, param->kind);
    ASSERT_STR_N_EQ("any", param->as.named.name, param->as.named.length);

    arena_destroy(arena);
}

TEST(fn_type_alias_uses_same_function_type_ast) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Callback = fn(name: string, rest: any...) -> int?;";
    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASTTypeExpr const* type = program->declarations[0]->as.type_alias.aliased_type;
    ASSERT(type != nullptr && type->kind == AST_TYPE_FUNCTION);
    ASSERT_EQ(2, type->as.function.param_count);
    ASSERT(type->as.function.is_variadic);
    ASSERT_STR_N_EQ("name", type->as.function.param_names[0],
                    type->as.function.param_name_lengths[0]);
    ASSERT_STR_N_EQ("rest", type->as.function.param_names[1],
                    type->as.function.param_name_lengths[1]);
    ASSERT(type->as.function.return_type->kind == AST_TYPE_NULLABLE);
    arena_destroy(arena);
}

TEST(reference_type_keeps_reference_ast_kind) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Ref = &int;";
    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASTTypeExpr const* type = program->declarations[0]->as.type_alias.aliased_type;
    ASSERT(type != nullptr && type->kind == AST_TYPE_REFERENCE);
    ASSERT(type->as.pointer.pointee != nullptr);
    ASSERT_STR_N_EQ("int", type->as.pointer.pointee->as.named.name,
                    type->as.pointer.pointee->as.named.length);
    arena_destroy(arena);
}

static void assert_scalar_union_type(ASTProgram const* program) {
    ASTTypeExpr const* scalar = program->declarations[0]->as.type_alias.aliased_type;
    ASSERT(scalar != nullptr);
    ASSERT_EQ(AST_TYPE_UNION, scalar->kind);
    ASSERT_EQ(2, scalar->as.union_type.member_count);
}

static void assert_nullable_union_type(ASTProgram const* program) {
    ASTTypeExpr const* maybe_scalar = program->declarations[1]->as.type_alias.aliased_type;
    ASSERT(maybe_scalar != nullptr);
    ASSERT_EQ(AST_TYPE_NULLABLE, maybe_scalar->kind);
    ASSERT(maybe_scalar->as.nullable.inner != nullptr);
    ASSERT_EQ(AST_TYPE_UNION, maybe_scalar->as.nullable.inner->kind);
    ASSERT_EQ(2, maybe_scalar->as.nullable.inner->as.union_type.member_count);
}

static void assert_scalar_array_type(ASTProgram const* program) {
    ASTTypeExpr const* scalar_array = program->declarations[2]->as.type_alias.aliased_type;
    ASSERT(scalar_array != nullptr);
    ASSERT_EQ(AST_TYPE_ARRAY, scalar_array->kind);
    ASSERT(scalar_array->as.array.element_type != nullptr);
    ASSERT_EQ(AST_TYPE_NAMED, scalar_array->as.array.element_type->kind);
    ASSERT_STR_N_EQ("Scalar", scalar_array->as.array.element_type->as.named.name,
                    scalar_array->as.array.element_type->as.named.length);
}

static void assert_union_and_parenthesized_types(ASTProgram const* program) {
    ASSERT_EQ(3, program->decl_count);
    assert_scalar_union_type(program);
    assert_nullable_union_type(program);
    assert_scalar_array_type(program);
}

TEST(union_and_parenthesized_type_contract) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "type Scalar = int | string;\n"
        "type MaybeScalar = (int | string)?;\n"
        "type ScalarArray = [Scalar];\n";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    assert_union_and_parenthesized_types(program);

    arena_destroy(arena);
}

TEST(func_type_composed_parameters_preserve_ast) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "type Callback = func(Box<int>, ns.Box<string>, *Box<bool>, "
        "(int | string)?) -> Box<int>;";

    ASTProgram const* program = parse_source(source, arena);
    ASSERT(program != nullptr);
    ASTTypeExpr const* callback = program->declarations[0]->as.type_alias.aliased_type;
    ASSERT(callback != nullptr && callback->kind == AST_TYPE_FUNCTION);
    ASSERT_EQ(4, callback->as.function.param_count);
    ASSERT(callback->as.function.param_types[0]->kind == AST_TYPE_APPLIED);
    ASSERT(callback->as.function.param_types[0]->as.applied.arg_count == 1);
    ASSERT(callback->as.function.param_types[1]->kind == AST_TYPE_APPLIED);
    ASSERT(callback->as.function.param_types[2]->kind == AST_TYPE_POINTER);
    ASSERT(callback->as.function.param_types[2]->as.pointer.pointee->kind == AST_TYPE_APPLIED);
    ASSERT(callback->as.function.param_types[3]->kind == AST_TYPE_NULLABLE);
    ASSERT(callback->as.function.param_types[3]->as.nullable.inner->kind == AST_TYPE_UNION);
    ASSERT(callback->as.function.return_type->kind == AST_TYPE_APPLIED);
    arena_destroy(arena);
}

TEST(func_type_clone_preserves_mixed_parameter_names) {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, static_cast<size_t>(1024) * 64);
    arena_init(&clone_arena, static_cast<size_t>(1024) * 64);
    const char* source =
        "type Callback = func(value: Box<int>, *Box<bool>, fallback: (int | string)?) -> Box<int>;";

    ASTProgram const* original = parse_source(source, &source_arena);
    ASSERT(original != nullptr);
    ASTProgram const* clone = ast_clone_program(&clone_arena, original,
                                                 ASTCloneFlags::AST_CLONE_DEFAULT);
    ASSERT(clone != nullptr);
    ASSERT(ast_program_equal(original, clone, AST_CMP_IGNORE_LOCATION));

    ASTTypeExpr const* original_type = original->declarations[0]->as.type_alias.aliased_type;
    ASTTypeExpr const* clone_type = clone->declarations[0]->as.type_alias.aliased_type;
    ASSERT(clone_type != original_type);
    ASSERT(clone_type->as.function.param_names != original_type->as.function.param_names);
    ASSERT(clone_type->as.function.param_names[0] != nullptr);
    ASSERT(clone_type->as.function.param_names[1] == nullptr);
    ASSERT(clone_type->as.function.param_names[2] != nullptr);

    arena_destroy_contents(&source_arena);
    arena_destroy_contents(&clone_arena);
}

// ============================================================================
// Main
// ============================================================================

static void run_basic_function_type_tests(void) {
    RUN_TEST(func_type_no_params);
    RUN_TEST(func_type_single_param);
    RUN_TEST(func_type_multiple_params);
    RUN_TEST(func_type_string_params);
    RUN_TEST(func_type_bool_return);
    RUN_TEST(func_type_void_return);
    RUN_TEST(func_param_with_func_type);
    RUN_TEST(nested_func_type);
    RUN_TEST(func_returning_func);
    RUN_TEST(func_type_three_params);
    RUN_TEST(func_type_nullable_return);
    RUN_TEST(func_type_array_return);
    RUN_TEST(fixed_array_type_preserves_size);
}

static void run_advanced_function_type_tests(void) {
    RUN_TEST(func_type_variadic_any_param);
    RUN_TEST(fn_type_alias_uses_same_function_type_ast);
    RUN_TEST(reference_type_keeps_reference_ast_kind);
    RUN_TEST(union_and_parenthesized_type_contract);
    RUN_TEST(func_type_composed_parameters_preserve_ast);
    RUN_TEST(func_type_clone_preserves_mixed_parameter_names);
}

int main(void) {
    printf("\n=== Function Type Syntax Tests ===\n\n");
    run_basic_function_type_tests();
    run_advanced_function_type_tests();

    printf("\n=== Results: %d passed, %d failed ===\n", tests_passed, tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
