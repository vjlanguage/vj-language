/**
 * @file test_visibility.cpp
 * @brief Test module visibility rules (pub, pub(crate), pub(super))
 */

#include "doctest/doctest.h"

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "parser/llstar_test_helpers.h"
#include "vj/arena.hpp"

#include <cstdio>
#include <cstring>

using enum Visibility;

namespace {

static ASTDecl const* parse_first_decl(LLStarParser* parser) {
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(
        llstar_parse_program(parser));
    return program && program->decl_count > 0 ? program->declarations[0] : nullptr;
}

TEST_CASE("private_by_default") {
    const char* source = "func privateFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->visibility.level == VISIBILITY_PRIVATE);

    arena_destroy(arena);
}

TEST_CASE("pub_visibility") {
    const char* source = "pub func publicFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->visibility.level == VISIBILITY_PUBLIC);

    arena_destroy(arena);
}

TEST_CASE("pub_crate_visibility") {
    const char* source = "pub(crate) func crateFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->visibility.level == VISIBILITY_CRATE);

    arena_destroy(arena);
}

TEST_CASE("pub_super_visibility") {
    const char* source = "pub(super) func superFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->visibility.level == VISIBILITY_SUPER);

    arena_destroy(arena);
}

TEST_CASE("pub_in_module_visibility") {
    const char* source = "pub(in crate::utils) func utilFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_FUNCTION);
    REQUIRE(decl->visibility.level == VISIBILITY_MODULE);
    REQUIRE(decl->visibility.module_path != nullptr);

    arena_destroy(arena);
}

TEST_CASE("pub_struct") {
    const char* source = "pub struct Point { x: i32, y: i32 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_STRUCT);
    REQUIRE(decl->visibility.level == VISIBILITY_PUBLIC);

    arena_destroy(arena);
}

TEST_CASE("pub_enum") {
    const char* source = "pub enum Color { Red, Green, Blue }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_ENUM);
    REQUIRE(decl->visibility.level == VISIBILITY_PUBLIC);

    arena_destroy(arena);
}

TEST_CASE("pub_const") {
    const char* source = "pub const PI = 3.14159";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_VARIABLE);
    REQUIRE(decl->visibility.level == VISIBILITY_PUBLIC);

    arena_destroy(arena);
}

TEST_CASE("mixed_visibility") {
    const char* source =
        "func privateFunc() { return 1 }\n"
        "pub func publicFunc() { return 2 }\n"
        "pub(crate) func crateFunc() { return 3 }\n";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse three declarations
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(
        llstar_parse_program(parser));
    REQUIRE((program != nullptr && program->decl_count == 3));
    ASTDecl const* decl1 = program->declarations[0];
    ASTDecl const* decl2 = program->declarations[1];
    ASTDecl const* decl3 = program->declarations[2];

    REQUIRE((decl1 != nullptr && decl1->visibility.level == VISIBILITY_PRIVATE));
    REQUIRE((decl2 != nullptr && decl2->visibility.level == VISIBILITY_PUBLIC));
    REQUIRE((decl3 != nullptr && decl3->visibility.level == VISIBILITY_CRATE));

    arena_destroy(arena);
}

} // namespace
