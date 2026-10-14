/**
 * @file test_export_parsing.cpp
 * @brief Test export statement parsing
 */

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/module.hpp"


#include <cstdio>
#include <cstring>
#include <cassert>

namespace {

void test_export_named(void) {
    printf("Testing export { a, b } syntax...\n");

    const char* source = "export { x, y, z }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));

    assert(decl != nullptr);
    assert(decl->type == DECL_EXPORT);

    VJExportDecl const* export_decl = decl->as.export_decl;
    assert(export_decl->kind == EXPORT_NAMED);
    assert(export_decl->as.named.specifier_count == 3);

    printf("✓ export { a, b } parsing works!\n");

    arena_destroy(arena);
}

void test_export_reexport(void) {
    printf("Testing export * from \"module\" syntax...\n");

    const char* source = "export * from \"my_module\"";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));

    assert(decl != nullptr);
    assert(decl->type == DECL_EXPORT);

    VJExportDecl const* export_decl = decl->as.export_decl;
    assert(export_decl->kind == EXPORT_ALL);

    // Check module path
    const char* expected = "my_module";
    assert(export_decl->as.reexport.from_module_length == strlen(expected));
    assert(strncmp(export_decl->as.reexport.from_module, expected, strlen(expected)) == 0);

    printf("✓ export * from \"module\" parsing works!\n");

    arena_destroy(arena);
}

void test_export_named_reexport(void) {
    printf("Testing export { a as b } from \"module\" syntax...\n");

    const char* source = "export { sourceValue as publicValue } from \"my_module\"";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);

    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));
    assert(decl != nullptr && decl->type == DECL_EXPORT);
    VJExportDecl const* export_decl = decl->as.export_decl;
    assert(export_decl->kind == EXPORT_NAMED);
    assert(export_decl->as.named.specifier_count == 1);
    assert(export_decl->as.named.from_module_length == strlen("my_module"));
    assert(strncmp(export_decl->as.named.from_module, "my_module",
                   export_decl->as.named.from_module_length) == 0);
    assert(export_decl->as.named.specifiers[0].alias_length == strlen("publicValue"));

    printf("✓ named re-export preserves its source module!\n");
    arena_destroy(arena);
}

void test_export_split_named_reexport(void) {
    printf("Testing fully split named re-export syntax...\n");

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
    assert(decl != nullptr && decl->type == DECL_EXPORT);
    VJExportDecl const* export_decl = decl->as.export_decl;
    assert(export_decl->kind == EXPORT_NAMED);
    assert(export_decl->as.named.specifier_count == 1);
    assert(export_decl->as.named.specifiers[0].alias_length == strlen("publicValue"));
    assert(export_decl->as.named.from_module_length == strlen("./source"));
    assert(strncmp(export_decl->as.named.from_module, "./source",
                   export_decl->as.named.from_module_length) == 0);

    printf("✓ fully split named re-export preserves its AST ownership!\n");
    arena_destroy(arena);
}

void test_export_split_namespace_reexport(void) {
    printf("Testing fully split namespace re-export syntax...\n");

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
    assert(decl != nullptr && decl->type == DECL_EXPORT);
    VJExportDecl const* export_decl = decl->as.export_decl;
    assert(export_decl->kind == EXPORT_ALL_AS);
    assert(export_decl->as.reexport.alias_length == strlen("namespaceValue"));
    assert(export_decl->as.reexport.from_module_length == strlen("./namespace"));
    assert(strncmp(export_decl->as.reexport.from_module, "./namespace",
                   export_decl->as.reexport.from_module_length) == 0);

    printf("✓ fully split namespace re-export preserves its AST ownership!\n");
    arena_destroy(arena);
}

void test_export_split_all_reexport(void) {
    printf("Testing fully split export-all re-export syntax...\n");

    const char* source =
        "export\n"
        "*\n"
        "from\n"
        "\"./all\"\n";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);

    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));
    assert(decl != nullptr && decl->type == DECL_EXPORT);
    VJExportDecl const* export_decl = decl->as.export_decl;
    assert(export_decl->kind == EXPORT_ALL);
    assert(export_decl->as.reexport.from_module_length == strlen("./all"));
    assert(strncmp(export_decl->as.reexport.from_module, "./all",
                   export_decl->as.reexport.from_module_length) == 0);

    printf("✓ fully split export-all re-export preserves its AST ownership!\n");
    arena_destroy(arena);
}

void test_export_split_multi_named_reexport(void) {
    printf("Testing fully split multi-specifier named re-export syntax...\n");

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
    assert(decl != nullptr && decl->type == DECL_EXPORT);
    VJExportDecl const* export_decl = decl->as.export_decl;
    assert(export_decl->kind == EXPORT_NAMED);
    assert(export_decl->as.named.specifier_count == 2);
    assert(export_decl->as.named.specifiers[0].alias_length == strlen("publicValue"));
    assert(export_decl->as.named.specifiers[1].alias_length == strlen("anotherValue"));
    assert(export_decl->as.named.from_module_length == strlen("./source"));

    printf("✓ fully split multi-specifier re-export preserves its AST ownership!\n");
    arena_destroy(arena);
}

void test_export_default_is_rejected(void) {
    printf("Testing export default rejection...\n");

    const char* source = "export default 42";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));

    assert(decl == nullptr);
    assert(llstar_has_errors(parser));

    printf("✓ export default is rejected in favor of named exports!\n");

    arena_destroy(arena);
}

void test_export_declaration(void) {
    printf("Testing export func declaration...\n");

    const char* source = "export func myFunc() { return 42 }";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    LLStarParser* parser = llstar_parser_create(source, arena);

    // Parse declaration
    ASTDecl const* decl = reinterpret_cast<ASTDecl const*>(
        llstar_parse_rule(parser, RULE_EXPORT_DECL));

    assert(decl != nullptr);
    assert(decl->type == DECL_EXPORT);

    VJExportDecl const* export_decl = decl->as.export_decl;
    assert(export_decl->kind == EXPORT_DECLARATION);
    assert(export_decl->as.decl.declaration != nullptr);
    assert(export_decl->as.decl.declaration->type == DECL_FUNCTION);

    printf("✓ export func declaration parsing works!\n");

    arena_destroy(arena);
}

void test_noncanonical_exports_are_rejected(void) {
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
        assert(llstar_has_errors(parser));
        arena_destroy(arena);
    }
}

} // namespace

int main(void) {
    printf("=== Export Parsing Tests ===\n\n");

    test_export_named();
    test_export_reexport();
    test_export_named_reexport();
    test_export_split_named_reexport();
    test_export_split_namespace_reexport();
    test_export_split_all_reexport();
    test_export_split_multi_named_reexport();
    test_export_default_is_rejected();
    test_export_declaration();
    test_noncanonical_exports_are_rejected();

    printf("\n=== All export parsing tests passed! ===\n");
    return 0;
}
