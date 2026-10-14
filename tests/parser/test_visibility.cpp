/**
 * @file test_visibility.cpp
 * @brief Test module visibility rules (pub, pub(crate), pub(super))
 */

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "llstar_test_helpers.h"
#include "vj/arena.hpp"


#include <cstdio>
#include <cstring>
#include <cassert>

using enum Visibility;

namespace {

static ASTDecl const* parse_first_decl(LLStarParser* parser) {
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(
        llstar_parse_program(parser));
    return program && program->decl_count > 0 ? program->declarations[0] : nullptr;
}

void test_private_by_default(void) {
    printf("Testing private visibility (default)...\n");

    const char* source = "func privateFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    assert(decl != nullptr);
    assert(decl->type == DECL_FUNCTION);
    assert(decl->visibility.level == VISIBILITY_PRIVATE);

    printf("✓ Private visibility (default) works!\n");

    arena_destroy(arena);
}

void test_pub_visibility(void) {
    printf("Testing pub visibility...\n");

    const char* source = "pub func publicFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    assert(decl != nullptr);
    assert(decl->type == DECL_FUNCTION);
    assert(decl->visibility.level == VISIBILITY_PUBLIC);

    printf("✓ pub visibility works!\n");

    arena_destroy(arena);
}

void test_pub_crate_visibility(void) {
    printf("Testing pub(crate) visibility...\n");

    const char* source = "pub(crate) func crateFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    assert(decl != nullptr);
    assert(decl->type == DECL_FUNCTION);
    assert(decl->visibility.level == VISIBILITY_CRATE);

    printf("✓ pub(crate) visibility works!\n");

    arena_destroy(arena);
}

void test_pub_super_visibility(void) {
    printf("Testing pub(super) visibility...\n");

    const char* source = "pub(super) func superFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    assert(decl != nullptr);
    assert(decl->type == DECL_FUNCTION);
    assert(decl->visibility.level == VISIBILITY_SUPER);

    printf("✓ pub(super) visibility works!\n");

    arena_destroy(arena);
}

void test_pub_in_module_visibility(void) {
    printf("Testing pub(in module::path) visibility...\n");

    const char* source = "pub(in crate::utils) func utilFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    assert(decl != nullptr);
    assert(decl->type == DECL_FUNCTION);
    assert(decl->visibility.level == VISIBILITY_MODULE);
    assert(decl->visibility.module_path != nullptr);

    printf("✓ pub(in module::path) visibility works!\n");

    arena_destroy(arena);
}

void test_pub_struct(void) {
    printf("Testing pub struct...\n");

    const char* source = "pub struct Point { x: i32, y: i32 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    assert(decl != nullptr);
    assert(decl->type == DECL_STRUCT);
    assert(decl->visibility.level == VISIBILITY_PUBLIC);

    printf("✓ pub struct works!\n");

    arena_destroy(arena);
}

void test_pub_enum(void) {
    printf("Testing pub enum...\n");

    const char* source = "pub enum Color { Red, Green, Blue }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    assert(decl != nullptr);
    assert(decl->type == DECL_ENUM);
    assert(decl->visibility.level == VISIBILITY_PUBLIC);

    printf("✓ pub enum works!\n");

    arena_destroy(arena);
}

void test_pub_const(void) {
    printf("Testing pub const...\n");

    const char* source = "pub const PI = 3.14159";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = parse_first_decl(parser);

    assert(decl != nullptr);
    assert(decl->type == DECL_VARIABLE);
    assert(decl->visibility.level == VISIBILITY_PUBLIC);

    printf("✓ pub const works!\n");

    arena_destroy(arena);
}

void test_mixed_visibility(void) {
    printf("Testing mixed visibility declarations...\n");

    const char* source =
        "func privateFunc() { return 1 }\n"
        "pub func publicFunc() { return 2 }\n"
        "pub(crate) func crateFunc() { return 3 }\n";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse three declarations
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(
        llstar_parse_program(parser));
    assert(program != nullptr && program->decl_count == 3);
    ASTDecl const* decl1 = program->declarations[0];
    ASTDecl const* decl2 = program->declarations[1];
    ASTDecl const* decl3 = program->declarations[2];

    assert(decl1 != nullptr && decl1->visibility.level == VISIBILITY_PRIVATE);
    assert(decl2 != nullptr && decl2->visibility.level == VISIBILITY_PUBLIC);
    assert(decl3 != nullptr && decl3->visibility.level == VISIBILITY_CRATE);

    printf("✓ Mixed visibility declarations work!\n");

    arena_destroy(arena);
}

} // namespace

int main(void) {
    printf("=== Module Visibility Tests ===\n\n");

    test_private_by_default();
    test_pub_visibility();
    test_pub_crate_visibility();
    test_pub_super_visibility();
    test_pub_in_module_visibility();
    test_pub_struct();
    test_pub_enum();
    test_pub_const();
    test_mixed_visibility();

    printf("\n=== All visibility tests passed! ===\n");
    return 0;
}
