/**
 * @file test_scope_resolution.cpp
 * @brief Test chained scope resolution (::) operator
 */

#include "doctest/doctest.h"

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/module.hpp"

#include <cstdio>
#include <cstring>

namespace {

TEST_CASE("simple_scope_resolution") {
    const char* source = "module::function()";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    REQUIRE(expr != nullptr);
    REQUIRE(expr->type == EXPR_CALL);

    // The callee should be a scope access expression
    ASTExpr const* callee = expr->as.call.callee;
    REQUIRE(callee->type == EXPR_SCOPE_ACCESS);
    REQUIRE(callee->as.scope.object->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("type_variant_resolution") {
    const char* source = "Option::Some(42)";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    REQUIRE(expr != nullptr);
    REQUIRE(expr->type == EXPR_CALL);

    // The callee should be a scope access expression
    ASTExpr const* callee = expr->as.call.callee;
    REQUIRE(callee->type == EXPR_SCOPE_ACCESS);

    arena_destroy(arena);
}

TEST_CASE("chained_scope_resolution") {
    const char* source = "module::Type::method()";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    REQUIRE(expr != nullptr);
    REQUIRE(expr->type == EXPR_CALL);

    // The callee should be a scope access expression
    ASTExpr const* callee = expr->as.call.callee;
    REQUIRE(callee->type == EXPR_SCOPE_ACCESS);

    // Check that it's chained: the object is also a scope access
    ASTExpr const* inner = callee->as.scope.object;
    REQUIRE(inner->type == EXPR_SCOPE_ACCESS);

    // The innermost object should be an identifier (module)
    REQUIRE(inner->as.scope.object->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("deeply_nested_paths") {
    const char* source = "a::b::c::d::e";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    REQUIRE(expr != nullptr);
    REQUIRE(expr->type == EXPR_SCOPE_ACCESS);

    // Verify it's chained correctly by counting depth
    int depth = 0;
    ASTExpr const* current = expr;
    while (current->type == EXPR_SCOPE_ACCESS) {
        depth++;
        current = current->as.scope.object;
    }

    // Should have 4 scope access nodes (a::b, b::c, c::d, d::e)
    REQUIRE(depth == 4);
    REQUIRE(current->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("scope_with_member_access") {
    const char* source = "module::Type::create().value";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    REQUIRE(expr != nullptr);
    REQUIRE(expr->type == EXPR_MEMBER);

    // The object should be a call expression
    ASTExpr const* call = expr->as.member.object;
    REQUIRE(call->type == EXPR_CALL);

    // The callee should be chained scope access
    ASTExpr const* callee = call->as.call.callee;
    REQUIRE(callee->type == EXPR_SCOPE_ACCESS);
    REQUIRE(callee->as.scope.object->type == EXPR_SCOPE_ACCESS);

    arena_destroy(arena);
}

TEST_CASE("scope_in_assignment") {
    const char* source = "module::config::value = 42";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    REQUIRE(expr != nullptr);
    REQUIRE(expr->type == EXPR_ASSIGNMENT);

    // The target should be chained scope access
    ASTExpr const* target = expr->as.assign.target;
    REQUIRE(target->type == EXPR_SCOPE_ACCESS);
    REQUIRE(target->as.scope.object->type == EXPR_SCOPE_ACCESS);

    arena_destroy(arena);
}

TEST_CASE("nested_module_import") {
    const char* source = "import { Item } from \"path/to/deeply/nested/module\"";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram* program = test_parse_program_llstar(source, arena);
    ASTDecl const* decl = program && program->decl_count > 0 ? program->declarations[0] : nullptr;

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    REQUIRE(import->kind == IMPORT_NAMED);

    // Check the module path supports nested directories
    const char* expected = "path/to/deeply/nested/module";
    REQUIRE(import->module_path_length == strlen(expected));
    REQUIRE(strncmp(import->module_path, expected, strlen(expected)) == 0);

    arena_destroy(arena);
}

} // namespace
