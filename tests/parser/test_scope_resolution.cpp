/**
 * @file test_scope_resolution.cpp
 * @brief Test chained scope resolution (::) operator
 */

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/module.hpp"


#include <cstdio>
#include <cstring>
#include <cassert>

namespace {

void test_simple_scope_resolution(void) {
    printf("Testing simple scope resolution: module::function...\n");

    const char* source = "module::function()";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    assert(expr != nullptr);
    assert(expr->type == EXPR_CALL);

    // The callee should be a scope access expression
    ASTExpr const* callee = expr->as.call.callee;
    assert(callee->type == EXPR_SCOPE_ACCESS);
    assert(callee->as.scope.object->type == EXPR_IDENTIFIER);

    printf("✓ Simple scope resolution works!\n");

    arena_destroy(arena);
}

void test_type_variant_resolution(void) {
    printf("Testing Type::Variant syntax...\n");

    const char* source = "Option::Some(42)";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    assert(expr != nullptr);
    assert(expr->type == EXPR_CALL);

    // The callee should be a scope access expression
    ASTExpr const* callee = expr->as.call.callee;
    assert(callee->type == EXPR_SCOPE_ACCESS);

    printf("✓ Type::Variant syntax works!\n");

    arena_destroy(arena);
}

void test_chained_scope_resolution(void) {
    printf("Testing chained scope resolution: module::Type::method...\n");

    const char* source = "module::Type::method()";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    assert(expr != nullptr);
    assert(expr->type == EXPR_CALL);

    // The callee should be a scope access expression
    ASTExpr const* callee = expr->as.call.callee;
    assert(callee->type == EXPR_SCOPE_ACCESS);

    // Check that it's chained: the object is also a scope access
    ASTExpr const* inner = callee->as.scope.object;
    assert(inner->type == EXPR_SCOPE_ACCESS);

    // The innermost object should be an identifier (module)
    assert(inner->as.scope.object->type == EXPR_IDENTIFIER);

    printf("✓ Chained scope resolution works!\n");

    arena_destroy(arena);
}

void test_deeply_nested_paths(void) {
    printf("Testing deeply nested paths: a::b::c::d::e...\n");

    const char* source = "a::b::c::d::e";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    assert(expr != nullptr);
    assert(expr->type == EXPR_SCOPE_ACCESS);

    // Verify it's chained correctly by counting depth
    int depth = 0;
    ASTExpr const* current = expr;
    while (current->type == EXPR_SCOPE_ACCESS) {
        depth++;
        current = current->as.scope.object;
    }

    // Should have 4 scope access nodes (a::b, b::c, c::d, d::e)
    assert(depth == 4);
    assert(current->type == EXPR_IDENTIFIER);

    printf("✓ Deeply nested paths work!\n");

    arena_destroy(arena);
}

void test_scope_with_member_access(void) {
    printf("Testing scope resolution with member access: module::Type::method().field...\n");

    const char* source = "module::Type::create().value";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    assert(expr != nullptr);
    assert(expr->type == EXPR_MEMBER);

    // The object should be a call expression
    ASTExpr const* call = expr->as.member.object;
    assert(call->type == EXPR_CALL);

    // The callee should be chained scope access
    ASTExpr const* callee = call->as.call.callee;
    assert(callee->type == EXPR_SCOPE_ACCESS);
    assert(callee->as.scope.object->type == EXPR_SCOPE_ACCESS);

    printf("✓ Scope resolution with member access works!\n");

    arena_destroy(arena);
}

void test_scope_in_assignment(void) {
    printf("Testing scope resolution in assignment: module::value = 42...\n");

    const char* source = "module::config::value = 42";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse expression
    ASTExpr const* expr = reinterpret_cast<ASTExpr*>(llstar_parse_expression(parser));

    assert(expr != nullptr);
    assert(expr->type == EXPR_ASSIGNMENT);

    // The target should be chained scope access
    ASTExpr const* target = expr->as.assign.target;
    assert(target->type == EXPR_SCOPE_ACCESS);
    assert(target->as.scope.object->type == EXPR_SCOPE_ACCESS);

    printf("✓ Scope resolution in assignment works!\n");

    arena_destroy(arena);
}

void test_nested_module_import(void) {
    printf("Testing import with nested module paths...\n");

    const char* source = "import { Item } from \"path/to/deeply/nested/module\"";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASTProgram* program = test_parse_program_llstar(source, arena);
    ASTDecl const* decl = program && program->decl_count > 0 ? program->declarations[0] : nullptr;

    assert(decl != nullptr);
    assert(decl->type == DECL_IMPORT);

    VJImportDecl const* import = decl->as.import;
    assert(import->kind == IMPORT_NAMED);

    // Check the module path supports nested directories
    const char* expected = "path/to/deeply/nested/module";
    assert(import->module_path_length == strlen(expected));
    assert(strncmp(import->module_path, expected, strlen(expected)) == 0);

    printf("✓ Import with nested module paths works!\n");

    arena_destroy(arena);
}

} // namespace

int main(void) {
    printf("=== Chained Scope Resolution Tests ===\n\n");

    test_simple_scope_resolution();
    test_type_variant_resolution();
    test_chained_scope_resolution();
    test_deeply_nested_paths();
    test_scope_with_member_access();
    test_scope_in_assignment();
    test_nested_module_import();

    printf("\n=== All chained scope resolution tests passed! ===\n");
    return 0;
}
