/**
 * @file test_func_type_syntax.cpp
 * @brief Tests for function type syntax parsing: func(params) -> return_type
 */

#include "doctest/doctest.h"

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstdlib>
#include <cstring>
#include "vj/ast.hpp"
using enum ASTTypeExprKind;
#include "vj/arena.hpp"
#include "vj/ast_clone.hpp"
#include "vj/ast_compare.hpp"
using enum ASTCompareFlags;
#include "parser/llstar_test_helpers.h"

// Helper to parse source code
static ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
}

// ============================================================================
// Function Type Syntax Tests
// ============================================================================

// Test: type Callback = func() -> void
TEST_CASE("func_type_no_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Callback = func() -> void;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE(1 == program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    REQUIRE(decl != nullptr);
    REQUIRE(DECL_TYPE_ALIAS == decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(0 == alias->aliased_type->as.function.param_count);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    REQUIRE(return_type != nullptr);
    REQUIRE(AST_TYPE_NAMED == return_type->kind);
    REQUIRE(std::strncmp("void", return_type->as.named.name, return_type->as.named.length) == 0);

    arena_destroy(arena);
}

// Test: type UnaryOp = func(int) -> int
TEST_CASE("func_type_single_param") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type UnaryOp = func(int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE(1 == program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    REQUIRE(decl != nullptr);
    REQUIRE(DECL_TYPE_ALIAS == decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(1 == alias->aliased_type->as.function.param_count);

    ASTTypeExpr const* param = alias->aliased_type->as.function.param_types[0];
    REQUIRE(param != nullptr);
    REQUIRE(AST_TYPE_NAMED == param->kind);
    REQUIRE(std::strncmp("int", param->as.named.name, param->as.named.length) == 0);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    REQUIRE(return_type != nullptr);
    REQUIRE(AST_TYPE_NAMED == return_type->kind);
    REQUIRE(std::strncmp("int", return_type->as.named.name, return_type->as.named.length) == 0);

    arena_destroy(arena);
}

// Test: type BinaryOp = func(int, int) -> int
TEST_CASE("func_type_multiple_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type BinaryOp = func(int, int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE(1 == program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    REQUIRE(decl != nullptr);
    REQUIRE(DECL_TYPE_ALIAS == decl->type);

    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(alias->aliased_type != nullptr);
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(2 == alias->aliased_type->as.function.param_count);

    // First param
    ASTTypeExpr const* param1 = alias->aliased_type->as.function.param_types[0];
    REQUIRE(param1 != nullptr);
    REQUIRE(AST_TYPE_NAMED == param1->kind);
    REQUIRE(std::strncmp("int", param1->as.named.name, param1->as.named.length) == 0);

    // Second param
    ASTTypeExpr const* param2 = alias->aliased_type->as.function.param_types[1];
    REQUIRE(param2 != nullptr);
    REQUIRE(AST_TYPE_NAMED == param2->kind);
    REQUIRE(std::strncmp("int", param2->as.named.name, param2->as.named.length) == 0);

    arena_destroy(arena);
}

// Test: type Transform = func(string) -> string
TEST_CASE("func_type_string_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Transform = func(string) -> string;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(1 == alias->aliased_type->as.function.param_count);

    ASTTypeExpr const* param = alias->aliased_type->as.function.param_types[0];
    REQUIRE(std::strncmp("string", param->as.named.name, param->as.named.length) == 0);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    REQUIRE(std::strncmp("string", return_type->as.named.name, return_type->as.named.length) == 0);

    arena_destroy(arena);
}

// Test: type Predicate = func(int) -> bool
TEST_CASE("func_type_bool_return") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Predicate = func(int) -> bool;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    REQUIRE(std::strncmp("bool", return_type->as.named.name, return_type->as.named.length) == 0);

    arena_destroy(arena);
}

// Test: Type alias with function returning void: type Action = func() -> void
TEST_CASE("func_type_void_return") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Action = func() -> void;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(0 == alias->aliased_type->as.function.param_count);

    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    REQUIRE(std::strncmp("void", return_type->as.named.name, return_type->as.named.length) == 0);

    arena_destroy(arena);
}

// Test: Function parameter with function type
TEST_CASE("func_param_with_func_type") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "func apply(f: func(int) -> int, x: int) -> int { return f(x); }";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    REQUIRE(1 == program->decl_count);

    ASTDecl const* decl = program->declarations[0];
    REQUIRE(decl != nullptr);
    REQUIRE(DECL_FUNCTION == decl->type);

    ASTFuncDecl const* func = &decl->as.func;
    REQUIRE(2 == func->param_count);

    // First param should be a function type
    ASTParam const* param_f = &func->params[0];
    REQUIRE(param_f->type_expr != nullptr);
    REQUIRE(AST_TYPE_FUNCTION == param_f->type_expr->kind);
    REQUIRE(1 == param_f->type_expr->as.function.param_count);

    // Second param should be int
    ASTParam const* param_x = &func->params[1];
    REQUIRE(param_x->type_expr != nullptr);
    REQUIRE(AST_TYPE_NAMED == param_x->type_expr->kind);

    arena_destroy(arena);
}

// Test: Nested function types: func(func(int) -> int) -> int
TEST_CASE("nested_func_type") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type HigherOrder = func(func(int) -> int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(1 == alias->aliased_type->as.function.param_count);

    // The param should itself be a function type
    ASTTypeExpr const* inner_func = alias->aliased_type->as.function.param_types[0];
    REQUIRE(AST_TYPE_FUNCTION == inner_func->kind);
    REQUIRE(1 == inner_func->as.function.param_count);

    arena_destroy(arena);
}

// Test: Function returning function: func() -> func(int) -> int
TEST_CASE("func_returning_func") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Factory = func() -> func(int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(0 == alias->aliased_type->as.function.param_count);

    // The return type should be a function type
    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    REQUIRE(AST_TYPE_FUNCTION == return_type->kind);
    REQUIRE(1 == return_type->as.function.param_count);

    arena_destroy(arena);
}

// Test: Function type with three params
TEST_CASE("func_type_three_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type TernaryOp = func(int, int, int) -> int;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(3 == alias->aliased_type->as.function.param_count);

    arena_destroy(arena);
}

// Test: Nullable function type: func(int) -> int?
TEST_CASE("func_type_nullable_return") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type MaybeInt = func(int) -> int?;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);

    // The return type should be nullable
    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    REQUIRE(AST_TYPE_NULLABLE == return_type->kind);

    arena_destroy(arena);
}

// Test: Array of function types: func(int) -> [int]
// Note: This parses as func(int) -> ([int]) due to precedence
TEST_CASE("func_type_array_return") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type ArrayProducer = func(int) -> [int];";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);

    // The return type should be an array
    ASTTypeExpr const* return_type = alias->aliased_type->as.function.return_type;
    REQUIRE(AST_TYPE_ARRAY == return_type->kind);

    arena_destroy(arena);
}

TEST_CASE("fixed_array_type_preserves_size") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Triple = [int; 3];";
    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    ASTTypeExpr const* type = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE(AST_TYPE_ARRAY == type->kind);
    REQUIRE(3 == type->as.array.size);
    arena_destroy(arena);
}

// Test: Variadic function type: func(rest: any...) -> void
TEST_CASE("func_type_variadic_any_param") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Next = func(rest: any...) -> void;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTTypeAliasDecl const* alias = &decl->as.type_alias;
    REQUIRE(AST_TYPE_FUNCTION == alias->aliased_type->kind);
    REQUIRE(alias->aliased_type->as.function.is_variadic);
    REQUIRE(1 == alias->aliased_type->as.function.param_count);
    REQUIRE(alias->aliased_type->as.function.param_names != nullptr);
    REQUIRE(std::strncmp("rest", alias->aliased_type->as.function.param_names[0], alias->aliased_type->as.function.param_name_lengths[0]) == 0);

    ASTTypeExpr const* param = alias->aliased_type->as.function.param_types[0];
    REQUIRE(param != nullptr);
    REQUIRE(AST_TYPE_NAMED == param->kind);
    REQUIRE(std::strncmp("any", param->as.named.name, param->as.named.length) == 0);

    arena_destroy(arena);
}

TEST_CASE("fn_type_alias_uses_same_function_type_ast") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Callback = fn(name: string, rest: any...) -> int?;";
    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    ASTTypeExpr const* type = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE((type != nullptr && type->kind == AST_TYPE_FUNCTION));
    REQUIRE(2 == type->as.function.param_count);
    REQUIRE(type->as.function.is_variadic);
    REQUIRE(std::strncmp("name", type->as.function.param_names[0], type->as.function.param_name_lengths[0]) == 0);
    REQUIRE(std::strncmp("rest", type->as.function.param_names[1], type->as.function.param_name_lengths[1]) == 0);
    REQUIRE(type->as.function.return_type->kind == AST_TYPE_NULLABLE);
    arena_destroy(arena);
}

TEST_CASE("reference_type_keeps_reference_ast_kind") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source = "type Ref = &int;";
    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    ASTTypeExpr const* type = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE((type != nullptr && type->kind == AST_TYPE_REFERENCE));
    REQUIRE(type->as.pointer.pointee != nullptr);
    REQUIRE(std::strncmp("int", type->as.pointer.pointee->as.named.name, type->as.pointer.pointee->as.named.length) == 0);
    arena_destroy(arena);
}

static void assert_scalar_union_type(ASTProgram const* program) {
    ASTTypeExpr const* scalar = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE(scalar != nullptr);
    REQUIRE(AST_TYPE_UNION == scalar->kind);
    REQUIRE(2 == scalar->as.union_type.member_count);
}

static void assert_nullable_union_type(ASTProgram const* program) {
    ASTTypeExpr const* maybe_scalar = program->declarations[1]->as.type_alias.aliased_type;
    REQUIRE(maybe_scalar != nullptr);
    REQUIRE(AST_TYPE_NULLABLE == maybe_scalar->kind);
    REQUIRE(maybe_scalar->as.nullable.inner != nullptr);
    REQUIRE(AST_TYPE_UNION == maybe_scalar->as.nullable.inner->kind);
    REQUIRE(2 == maybe_scalar->as.nullable.inner->as.union_type.member_count);
}

static void assert_scalar_array_type(ASTProgram const* program) {
    ASTTypeExpr const* scalar_array = program->declarations[2]->as.type_alias.aliased_type;
    REQUIRE(scalar_array != nullptr);
    REQUIRE(AST_TYPE_ARRAY == scalar_array->kind);
    REQUIRE(scalar_array->as.array.element_type != nullptr);
    REQUIRE(AST_TYPE_NAMED == scalar_array->as.array.element_type->kind);
    REQUIRE(std::strncmp("Scalar", scalar_array->as.array.element_type->as.named.name, scalar_array->as.array.element_type->as.named.length) == 0);
}

static void assert_union_and_parenthesized_types(ASTProgram const* program) {
    REQUIRE(3 == program->decl_count);
    assert_scalar_union_type(program);
    assert_nullable_union_type(program);
    assert_scalar_array_type(program);
}

TEST_CASE("union_and_parenthesized_type_contract") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "type Scalar = int | string;\n"
        "type MaybeScalar = (int | string)?;\n"
        "type ScalarArray = [Scalar];\n";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    assert_union_and_parenthesized_types(program);

    arena_destroy(arena);
}

TEST_CASE("func_type_composed_parameters_preserve_ast") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    const char* source =
        "type Callback = func(Box<int>, ns.Box<string>, *Box<bool>, "
        "(int | string)?) -> Box<int>;";

    ASTProgram const* program = parse_source(source, arena);
    REQUIRE(program != nullptr);
    ASTTypeExpr const* callback = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE((callback != nullptr && callback->kind == AST_TYPE_FUNCTION));
    REQUIRE(4 == callback->as.function.param_count);
    REQUIRE(callback->as.function.param_types[0]->kind == AST_TYPE_APPLIED);
    REQUIRE(callback->as.function.param_types[0]->as.applied.arg_count == 1);
    REQUIRE(callback->as.function.param_types[1]->kind == AST_TYPE_APPLIED);
    REQUIRE(callback->as.function.param_types[2]->kind == AST_TYPE_POINTER);
    REQUIRE(callback->as.function.param_types[2]->as.pointer.pointee->kind == AST_TYPE_APPLIED);
    REQUIRE(callback->as.function.param_types[3]->kind == AST_TYPE_NULLABLE);
    REQUIRE(callback->as.function.param_types[3]->as.nullable.inner->kind == AST_TYPE_UNION);
    REQUIRE(callback->as.function.return_type->kind == AST_TYPE_APPLIED);
    arena_destroy(arena);
}

TEST_CASE("func_type_clone_preserves_mixed_parameter_names") {
    Arena source_arena;
    Arena clone_arena;
    arena_init(&source_arena, static_cast<size_t>(1024) * 64);
    arena_init(&clone_arena, static_cast<size_t>(1024) * 64);
    const char* source =
        "type Callback = func(value: Box<int>, *Box<bool>, fallback: (int | string)?) -> Box<int>;";

    ASTProgram const* original = parse_source(source, &source_arena);
    REQUIRE(original != nullptr);
    ASTProgram const* clone = ast_clone_program(&clone_arena, original,
                                                 ASTCloneFlags::AST_CLONE_DEFAULT);
    REQUIRE(clone != nullptr);
    REQUIRE(ast_program_equal(original, clone, AST_CMP_IGNORE_LOCATION));

    ASTTypeExpr const* original_type = original->declarations[0]->as.type_alias.aliased_type;
    ASTTypeExpr const* clone_type = clone->declarations[0]->as.type_alias.aliased_type;
    REQUIRE(clone_type != original_type);
    REQUIRE(clone_type->as.function.param_names != original_type->as.function.param_names);
    REQUIRE(clone_type->as.function.param_names[0] != nullptr);
    REQUIRE(clone_type->as.function.param_names[1] == nullptr);
    REQUIRE(clone_type->as.function.param_names[2] != nullptr);

    arena_destroy_contents(&source_arena);
    arena_destroy_contents(&clone_arena);
}
