#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cassert>
#include <cstring>
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/llstar_parser.hpp"
#include "llstar_test_helpers.h"

using enum Visibility;

namespace {

void test_simple_module(void) {
    printf("Testing simple module declaration...\n");

    const char* source = "mod utils { func add(x: int, y: int) { return x + y } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    assert(decl != nullptr);
    assert(decl->type == DECL_MODULE);
    assert(decl->as.module.name_length == 5);
    assert(strncmp(decl->as.module.name, "utils", 5) == 0);
    assert(decl->as.module.decl_count == 1);
    assert(decl->as.module.declarations[0]->type == DECL_FUNCTION);

    printf("✓ Simple module declaration works!\n");

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

void test_nested_modules(void) {
    printf("Testing nested modules...\n");

    const char* source =
        "mod outer {\n"
        "  func foo() { return 1 }\n"
        "  mod inner {\n"
        "    func bar() { return 2 }\n"
        "  }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    assert(decl != nullptr);
    assert(decl->type == DECL_MODULE);
    assert(strncmp(decl->as.module.name, "outer", 5) == 0);
    assert(decl->as.module.decl_count == 2);

    // Check first declaration (function)
    assert(decl->as.module.declarations[0]->type == DECL_FUNCTION);

    // Check second declaration (nested module)
    ASTDecl const* inner = decl->as.module.declarations[1];
    assert(inner->type == DECL_MODULE);
    assert(strncmp(inner->as.module.name, "inner", 5) == 0);
    assert(inner->as.module.decl_count == 1);
    assert(inner->as.module.declarations[0]->type == DECL_FUNCTION);

    printf("✓ Nested modules work!\n");

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

void test_module_with_visibility(void) {
    printf("Testing module with visibility modifiers...\n");

    const char* source =
        "pub mod utils {\n"
        "  pub func add(x: int, y: int) { return x + y }\n"
        "  func sub(x: int, y: int) { return x - y }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    assert(decl != nullptr);
    assert(decl->type == DECL_MODULE);
    assert(decl->visibility.level == VISIBILITY_PUBLIC);
    assert(decl->as.module.decl_count == 2);

    // Check visibility of functions inside
    assert(decl->as.module.declarations[0]->visibility.level == VISIBILITY_PUBLIC);
    assert(decl->as.module.declarations[1]->visibility.level == VISIBILITY_PRIVATE);

    printf("✓ Module with visibility modifiers works!\n");

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

void test_module_with_structs(void) {
    printf("Testing module with struct declarations...\n");

    const char* source =
        "mod data {\n"
        "  struct Point { x: i32, y: i32 }\n"
        "  func new_point(x: i32, y: i32) { return Point { x: x, y: y } }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    assert(decl != nullptr);
    assert(decl->type == DECL_MODULE);
    assert(decl->as.module.decl_count == 2);
    assert(decl->as.module.declarations[0]->type == DECL_STRUCT);
    assert(decl->as.module.declarations[1]->type == DECL_FUNCTION);

    printf("✓ Module with struct declarations works!\n");

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

void test_empty_module(void) {
    printf("Testing empty module...\n");

    const char* source = "mod empty { }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    assert(decl != nullptr);
    assert(decl->type == DECL_MODULE);
    assert(decl->as.module.decl_count == 0);

    printf("✓ Empty module works!\n");

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

void test_module_with_multiple_declarations(void) {
    printf("Testing module with multiple declarations...\n");

    const char* source =
        "mod math {\n"
        "  func add(x: int, y: int) { return x + y }\n"
        "  func sub(x: int, y: int) { return x - y }\n"
        "  func mul(x: int, y: int) { return x * y }\n"
        "  func div(x: int, y: int) { return x / y }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    assert(decl != nullptr);
    assert(decl->type == DECL_MODULE);
    assert(decl->as.module.decl_count == 4);

    for (size_t i = 0; i < decl->as.module.decl_count; i++) {
        assert(decl->as.module.declarations[i]->type == DECL_FUNCTION);
    }

    printf("✓ Module with multiple declarations works!\n");

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

void test_invalid_module_member_makes_progress(void) {
    printf("Testing invalid module member recovery...\n");

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("mod broken { func add(x) { return x } }", arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    assert(decl != nullptr);
    assert(decl->type == DECL_MODULE);
    assert(parser != nullptr && llstar_has_errors(parser));
    printf("✓ Invalid module member recovery makes progress!\n");

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

} // namespace

int main(void) {
    printf("=== Module Declaration Tests ===\n\n");

    test_simple_module();
    test_nested_modules();
    test_module_with_visibility();
    test_module_with_structs();
    test_empty_module();
    test_module_with_multiple_declarations();
    test_invalid_module_member_makes_progress();

    printf("\n=== All module tests passed! ===\n");
    return 0;
}
