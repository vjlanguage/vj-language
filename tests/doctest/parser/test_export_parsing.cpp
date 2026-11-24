/**
 * @file test_export_parsing.cpp
 * @brief Test export statement parsing
 */

#include "doctest/doctest.h"

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/module.hpp"

#include <cstdio>
#include <cstring>

namespace {

TEST_CASE("export_named") {
    const char* source = "export { x, y, z }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_EXPORT);

    VJExportDecl const* export_decl = decl->as.export_decl;
    REQUIRE(export_decl->kind == EXPORT_NAMED);
    REQUIRE(export_decl->as.named.specifier_count == 3);

    arena_destroy(arena);
}

TEST_CASE("export_reexport") {
    const char* source = "export * from \"my_module\"";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_EXPORT);

    VJExportDecl const* export_decl = decl->as.export_decl;
    REQUIRE(export_decl->kind == EXPORT_ALL);

    // Check module path
    const char* expected = "my_module";
    REQUIRE(export_decl->as.reexport.from_module_length == strlen(expected));
    REQUIRE(strncmp(export_decl->as.reexport.from_module, expected, strlen(expected)) == 0);

    arena_destroy(arena);
}

TEST_CASE("export_named_reexport") {
    const char* source = "export { sourceValue as publicValue } from \"my_module\"";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);

    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));
    REQUIRE((decl != nullptr && decl->type == DECL_EXPORT));
    VJExportDecl const* export_decl = decl->as.export_decl;
    REQUIRE(export_decl->kind == EXPORT_NAMED);
    REQUIRE(export_decl->as.named.specifier_count == 1);
    REQUIRE(export_decl->as.named.from_module_length == strlen("my_module"));
    REQUIRE(strncmp(export_decl->as.named.from_module, "my_module",
                   export_decl->as.named.from_module_length) == 0);
    REQUIRE(export_decl->as.named.specifiers[0].alias_length == strlen("publicValue"));

    arena_destroy(arena);
}

TEST_CASE("export_split_named_reexport") {
    const char* source =
        "export\n"
        "{ sourceValue\n"
        "as publicValue,\n"
        "}\n"
        "from\n"
        "\"./source\"\n";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);

    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));
    REQUIRE((decl != nullptr && decl->type == DECL_EXPORT));
    VJExportDecl const* export_decl = decl->as.export_decl;
    REQUIRE(export_decl->kind == EXPORT_NAMED);
    REQUIRE(export_decl->as.named.specifier_count == 1);
    REQUIRE(export_decl->as.named.specifiers[0].alias_length == strlen("publicValue"));
    REQUIRE(export_decl->as.named.from_module_length == strlen("./source"));
    REQUIRE(strncmp(export_decl->as.named.from_module, "./source",
                   export_decl->as.named.from_module_length) == 0);

    arena_destroy(arena);
}

TEST_CASE("export_split_namespace_reexport") {
    const char* source =
        "export\n"
        "*\n"
        "as\n"
        "namespaceValue\n"
        "from\n"
        "\"./namespace\"\n";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);

    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));
    REQUIRE((decl != nullptr && decl->type == DECL_EXPORT));
    VJExportDecl const* export_decl = decl->as.export_decl;
    REQUIRE(export_decl->kind == EXPORT_ALL_AS);
    REQUIRE(export_decl->as.reexport.alias_length == strlen("namespaceValue"));
    REQUIRE(export_decl->as.reexport.from_module_length == strlen("./namespace"));
    REQUIRE(strncmp(export_decl->as.reexport.from_module, "./namespace",
                   export_decl->as.reexport.from_module_length) == 0);

    arena_destroy(arena);
}

TEST_CASE("export_split_all_reexport") {
    const char* source =
        "export\n"
        "*\n"
        "from\n"
        "\"./all\"\n";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);

    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));
    REQUIRE((decl != nullptr && decl->type == DECL_EXPORT));
    VJExportDecl const* export_decl = decl->as.export_decl;
    REQUIRE(export_decl->kind == EXPORT_ALL);
    REQUIRE(export_decl->as.reexport.from_module_length == strlen("./all"));
    REQUIRE(strncmp(export_decl->as.reexport.from_module, "./all",
                   export_decl->as.reexport.from_module_length) == 0);

    arena_destroy(arena);
}

TEST_CASE("export_split_multi_named_reexport") {
    const char* source =
        "export\n"
        "{ sourceValue\n"
        "as publicValue,\n"
        "otherValue\n"
        "as anotherValue,\n"
        "}\n"
        "from\n"
        "\"./source\"\n";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);

    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));
    REQUIRE((decl != nullptr && decl->type == DECL_EXPORT));
    VJExportDecl const* export_decl = decl->as.export_decl;
    REQUIRE(export_decl->kind == EXPORT_NAMED);
    REQUIRE(export_decl->as.named.specifier_count == 2);
    REQUIRE(export_decl->as.named.specifiers[0].alias_length == strlen("publicValue"));
    REQUIRE(export_decl->as.named.specifiers[1].alias_length == strlen("anotherValue"));
    REQUIRE(export_decl->as.named.from_module_length == strlen("./source"));

    arena_destroy(arena);
}

TEST_CASE("export_default_is_rejected") {
    const char* source = "export default 42";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));

    REQUIRE(decl == nullptr);
    REQUIRE(llstar_has_errors(parser));

    arena_destroy(arena);
}

TEST_CASE("export_declaration") {
    const char* source = "export func myFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));

    REQUIRE(decl != nullptr);
    REQUIRE(decl->type == DECL_EXPORT);

    VJExportDecl const* export_decl = decl->as.export_decl;
    REQUIRE(export_decl->kind == EXPORT_DECLARATION);
    REQUIRE(export_decl->as.decl.declaration != nullptr);
    REQUIRE(export_decl->as.decl.declaration->type == DECL_FUNCTION);

    arena_destroy(arena);
}

TEST_CASE("noncanonical_exports_are_rejected") {
    const char* invalid_sources[] = {
        "const value = 1; export value;",
        "export {};",
        "export impl Box {}",
        "export macro identity(value) { value; }",
        "export mod nested {}",
    };

    for (const char* source : invalid_sources) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        Lexer lexer;
        lexer_init(&lexer, source);
        LLStarParser* parser = llstar_parser_create(source, arena);
        ASTProgram const* program = reinterpret_cast<ASTProgram const*>(
            llstar_parse_program(parser));
        (void)program;
        REQUIRE(llstar_has_errors(parser));
        arena_destroy(arena);
    }
}

} // namespace
