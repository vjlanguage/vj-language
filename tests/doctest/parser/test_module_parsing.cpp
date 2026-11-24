#include "doctest/doctest.h"

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include <cstring>
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/llstar_parser.hpp"
#include "parser/llstar_test_helpers.h"

using enum Visibility;

namespace {

TEST_CASE("simple_module") {
    const char* source = "mod utils { func add(x: int, y: int) { return x + y } }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_MODULE);
    REQUIRE(decl->as.module.name_length == 5);
    REQUIRE(strncmp(decl->as.module.name, "utils", 5) == 0);
    REQUIRE(decl->as.module.decl_count == 1);
    REQUIRE(decl->as.module.declarations[0]->type == DECL_FUNCTION);

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("nested_modules") {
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

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_MODULE);
    REQUIRE(strncmp(decl->as.module.name, "outer", 5) == 0);
    REQUIRE(decl->as.module.decl_count == 2);

    // Check first declaration (function)
    REQUIRE(decl->as.module.declarations[0]->type == DECL_FUNCTION);

    // Check second declaration (nested module)
    ASTDecl const* inner = decl->as.module.declarations[1];
    REQUIRE(inner->type == DECL_MODULE);
    REQUIRE(strncmp(inner->as.module.name, "inner", 5) == 0);
    REQUIRE(inner->as.module.decl_count == 1);
    REQUIRE(inner->as.module.declarations[0]->type == DECL_FUNCTION);

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("module_with_visibility") {
    const char* source =
        "pub mod utils {\n"
        "  pub func add(x: int, y: int) { return x + y }\n"
        "  func sub(x: int, y: int) { return x - y }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_MODULE);
    REQUIRE(decl->visibility.level == VISIBILITY_PUBLIC);
    REQUIRE(decl->as.module.decl_count == 2);

    // Check visibility of functions inside
    REQUIRE(decl->as.module.declarations[0]->visibility.level == VISIBILITY_PUBLIC);
    REQUIRE(decl->as.module.declarations[1]->visibility.level == VISIBILITY_PRIVATE);

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("module_with_structs") {
    const char* source =
        "mod data {\n"
        "  struct Point { x: i32, y: i32 }\n"
        "  func new_point(x: i32, y: i32) { return Point { x: x, y: y } }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_MODULE);
    REQUIRE(decl->as.module.decl_count == 2);
    REQUIRE(decl->as.module.declarations[0]->type == DECL_STRUCT);
    REQUIRE(decl->as.module.declarations[1]->type == DECL_FUNCTION);

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("empty_module") {
    const char* source = "mod empty { }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_MODULE);
    REQUIRE(decl->as.module.decl_count == 0);

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("module_with_multiple_declarations") {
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

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_MODULE);
    REQUIRE(decl->as.module.decl_count == 4);

    for (size_t i = 0; i < decl->as.module.decl_count; i++) {
        REQUIRE(decl->as.module.declarations[i]->type == DECL_FUNCTION);
    }

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("invalid_module_member_makes_progress") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("mod broken { func add(x) { return x } }", arena);
    ASTDecl const* decl = parser ? reinterpret_cast<ASTDecl const*>(llstar_parse_rule(parser, RULE_MODULE_DECL)) : nullptr;

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_MODULE);
    REQUIRE((parser != nullptr && llstar_has_errors(parser)));
    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

} // namespace
