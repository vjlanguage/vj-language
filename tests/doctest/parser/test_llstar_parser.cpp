/**
 * @file test_llstar_parser.cpp
 * @brief Test suite for LL(*) parser
 */

// This file is an exhaustive parser-contract fixture and intentionally reaches
// through the parser's internal grammar/AST surface via its public umbrella
// headers. Keep those test-only dependency and cohesive-fixture diagnostics
// local to this contract test.
// NOLINTBEGIN(misc-include-cleaner)
// NOLINTBEGIN(readability-function-size)

#include "doctest/doctest.h"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/llstar_parser.hpp"
#include "vj/arena.hpp"
#include "vj/ast_compare.hpp"
using enum ASTCompareFlags;
#include "vj/module.hpp"
#include "vj/preprocessor.hpp"
#include "vj/parser/llstar_util_impl.hpp"
#include "vj/parser/parse_state_impl.hpp"
#include "vj/parser/grammar_impl.hpp"

using enum ASTPatternKind;
using enum ASTGrammarPayloadKind;
using enum ASTTypeExprKind;

#include <cstdio>
#include <cstdbool>
#include <cstring>

using enum Visibility;

// ============================================================================
// Parser Creation Tests
// ============================================================================

TEST_CASE("test_llstar_parser_create") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 42;";

    LLStarParser const* parser = llstar_parser_create(source, arena);

    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    REQUIRE_MESSAGE(parser->grammar != nullptr, "Parser should have grammar");
    REQUIRE_MESSAGE(parser->state != nullptr, "Parser should have state");
    REQUIRE_MESSAGE(parser->arena == arena, "Parser arena should match");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parser_create_from_lexer") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let y = 10;";

    // Create and initialize lexer
    Lexer* lexer = static_cast<Lexer*>(arena_alloc(arena, sizeof(Lexer)));
    lexer_init(lexer, source);

    LLStarParser const* parser = llstar_parser_create_from_lexer(lexer, arena);

    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created from lexer");
    REQUIRE_MESSAGE(parser->state != nullptr, "Parser state should exist");
    REQUIRE_MESSAGE(parser->state->stream != nullptr, "Parser should have token stream");

    arena_destroy(arena);
}

// ============================================================================
// Token Matching Tests
// ============================================================================

TEST_CASE("test_llstar_match_token") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Match 'let' keyword
    bool const matched = llstar_match(parser, TOKEN_KW_LET);
    REQUIRE_MESSAGE(matched, "Should match TOKEN_KW_LET");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_match_text") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "foo";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Match identifier with specific text
    bool const matched = llstar_match_text(parser, TOKEN_IDENTIFIER, "foo");
    REQUIRE_MESSAGE(matched, "Should match identifier 'foo'");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_lookahead") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 42;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // LA(1) should be 'let'
    Token const* tok1 = llstar_lookahead(parser, 1);
    REQUIRE_MESSAGE(tok1 != nullptr, "LA(1) should return token");
    REQUIRE_MESSAGE(tok1->type == TOKEN_KW_LET, "LA(1) should be TOKEN_KW_LET");

    // LA(2) should be 'x'
    Token const* tok2 = llstar_lookahead(parser, 2);
    REQUIRE_MESSAGE(tok2 != nullptr, "LA(2) should return token");
    REQUIRE_MESSAGE(tok2->type == TOKEN_IDENTIFIER, "LA(2) should be TOKEN_IDENTIFIER");

    arena_destroy(arena);
}

// ============================================================================
// Parsing Tests
// ============================================================================

TEST_CASE("test_llstar_parse_simple_program") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "";  // Empty program

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTNode const* program = llstar_parse_program(parser);
    // Empty program should parse successfully (may be nullptr or empty node)
    // Just verify no crash

    printf("  Parsed empty program (result=%p)\n", (void*)program);

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_statement") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "return 42;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTNode const* stmt = llstar_parse_statement(parser);
    // Just verify no crash - AST structure depends on action functions

    printf("  Parsed statement (result=%p)\n", (void*)stmt);

    arena_destroy(arena);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST_CASE("test_llstar_error_reporting") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x";  // Incomplete statement

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // This should generate errors
    ASTNode const* result = llstar_parse_program(parser);

    // Check that errors were recorded
    bool const has_errors = llstar_has_errors(parser);
    printf("  Parser has errors: %s\n", has_errors ? "yes" : "no");
    printf("  Error count: %d\n", llstar_error_count(parser));

    (void)result;
    arena_destroy(arena);
}

TEST_CASE("test_llstar_error_expected") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Try to match wrong token - this should just return false
    // (Bug #7 fix: llstar_match no longer reports errors for optional/star patterns)
    bool const matched = llstar_match(parser, TOKEN_KW_FN);
    REQUIRE_MESSAGE(!matched, "Should not match TOKEN_KW_FN");

    // llstar_match doesn't report errors anymore (Phase 6.1 design decision)
    // Error reporting happens at parse rule level, not token matching level
    // So we expect no error from just a failed match
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Should not have error from failed match alone");

    arena_destroy(arena);
}

// ============================================================================
// Memoization Tests
// ============================================================================

TEST_CASE("test_llstar_memoization") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 42;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Enable memoization
    vj::parser::parse_state_enable_memoization_impl(parser->state, true);

    // Store a memo entry
    llstar_memo_store(parser, RULE_EXPR, 0, 5, nullptr);

    // Look it up
    ASTNode* result = nullptr;
    bool const found = llstar_memo_lookup(parser, RULE_EXPR, 0, &result);

    printf("  Memo lookup %s\n", found ? "succeeded" : "failed");

    arena_destroy(arena);
}

// ============================================================================
// Utility Tests
// ============================================================================

TEST_CASE("test_llstar_set_trace") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 1;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    llstar_set_trace(parser, true);
    REQUIRE_MESSAGE(vj::parser::llstar_trace_enabled_impl(parser), "Trace should be enabled");

    llstar_set_trace(parser, false);
    REQUIRE_MESSAGE(!vj::parser::llstar_trace_enabled_impl(parser), "Trace should be disabled");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_set_recovery") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 1;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    llstar_set_recovery(parser, false);
    REQUIRE_MESSAGE(!vj::parser::llstar_recovery_enabled_impl(parser), "Recovery should be disabled");

    llstar_set_recovery(parser, true);
    REQUIRE_MESSAGE(vj::parser::llstar_recovery_enabled_impl(parser), "Recovery should be enabled");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_reset") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 1; let y = 2;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Consume some tokens
    llstar_consume(parser);
    llstar_consume(parser);

    // Reset should go back to start
    llstar_reset(parser);

    Token const* current = llstar_current_token(parser);
    REQUIRE_MESSAGE(current != nullptr, "Should have current token after reset");
    REQUIRE_MESSAGE(current->type == TOKEN_KW_LET, "Should be back at first token");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_reset_clears_speculative_diagnostic_state") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 1;";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    vj::parser::llstar_set_speculating_impl(parser, true);
    llstar_error(parser, "Rest pattern must be the final array element");
    vj::parser::llstar_set_speculating_impl(parser, false);
    llstar_reset(parser);

    ASTNode const* program = llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Reset parser should parse the valid source again");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Reset parser should not retain prior errors");
    REQUIRE_MESSAGE(llstar_error_count(parser) == 0, "Reset parser error count should be zero");

    arena_destroy(arena);

    Arena* invalid_arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* invalid_parser =
        llstar_parser_create("func main() { let broken = ; }", invalid_arena);
    REQUIRE_MESSAGE(invalid_parser != nullptr, "Invalid parser should be created");
    llstar_parse_program(invalid_parser);
    REQUIRE_MESSAGE(llstar_has_errors(invalid_parser), "Invalid parse should set parser errors");
    REQUIRE_MESSAGE(llstar_error_message(invalid_parser) != nullptr,
                    "Invalid parse should expose its first error message");
    REQUIRE_MESSAGE(llstar_error_lexeme_length(invalid_parser) > 0,
                    "Invalid parse should expose its first error lexeme");
    llstar_reset(invalid_parser);
    REQUIRE_MESSAGE(!llstar_has_errors(invalid_parser), "Reset should clear real parser errors");
    REQUIRE_MESSAGE(llstar_error_count(invalid_parser) == 0,
                    "Reset should clear the real parser error count");
    REQUIRE_MESSAGE(llstar_error_message(invalid_parser) == nullptr,
                    "Reset should clear the retained error message");
    REQUIRE_MESSAGE(llstar_error_lexeme_length(invalid_parser) == 0,
                    "Reset should clear the retained error lexeme");
    REQUIRE_MESSAGE(llstar_error_location(invalid_parser).line == 0,
                    "Reset should clear the retained error location");
    llstar_parse_program(invalid_parser);
    REQUIRE_MESSAGE(llstar_has_errors(invalid_parser),
                    "Reparsing the invalid source should report its error again");
    arena_destroy(invalid_arena);
}

TEST_CASE("test_llstar_expected_error_supersedes_pending_speculative_diagnostic") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("func main() {", arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    vj::parser::llstar_set_speculating_impl(parser, true);
    llstar_error(parser, "Rest pattern must be the final array element");
    vj::parser::llstar_set_speculating_impl(parser, false);
    llstar_error_expected(parser, TOKEN_RBRACE);
    REQUIRE_MESSAGE(llstar_error_count(parser) == 1,
                    "Concrete expected-token error should be the only retained diagnostic");

    llstar_error(parser, "Unable to parse complete program");
    REQUIRE_MESSAGE(llstar_error_count(parser) == 1,
                    "Enclosing recovery should remain suppressed after the concrete error");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_malformed_match_arms_keep_first_actionable_error") {
    const char* const sources[] = {
        "func main() { let value = match input { "
        "[..rest, tail] => 1, lower..=upper => 2, _ => 0 }; }",
        "func main() { let value = match input { "
        "lower..=upper => 1, [..rest, tail] => 2, _ => 0 }; }",
    };
    const char* const expected_messages[] = {
        "Expected function body",
        "Range pattern must start with a literal",
    };
    const char* const expected_lexemes[] = {"let", "upper"};

    for (size_t index = 0; index < sizeof(sources) / sizeof(sources[0]); index++) {
        const char* source = sources[index];
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);
        REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

        ASTNode const* program = llstar_parse_program(parser);
        REQUIRE_MESSAGE((program == nullptr || llstar_has_errors(parser)),
                        "Malformed match arms must not produce an error-free program");
        REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed match arms should report an error");
        REQUIRE_MESSAGE(llstar_error_count(parser) == 1,
                        "A malformed source should retain only its first actionable diagnostic");
        REQUIRE_MESSAGE(llstar_error_message(parser) != nullptr,
                        "Malformed source should expose its first diagnostic message");
        REQUIRE_MESSAGE(llstar_error_lexeme_length(parser) > 0,
                        "Malformed source should expose the first diagnostic lexeme");
        Location const location = llstar_error_location(parser);
        REQUIRE_MESSAGE(location.line > 0, "First diagnostic should preserve its source line");
        REQUIRE_MESSAGE(strcmp(llstar_error_message(parser), expected_messages[index]) == 0,
                        "Malformed arm order should preserve the exact first diagnostic message");
        REQUIRE_MESSAGE(llstar_error_lexeme_length(parser) == strlen(expected_lexemes[index]),
                        "Malformed arm order should preserve the exact first diagnostic lexeme length");
        REQUIRE_MESSAGE(strncmp(llstar_error_lexeme(parser), expected_lexemes[index],
                       llstar_error_lexeme_length(parser)) == 0,
                        "Malformed arm order should preserve the exact first diagnostic lexeme");
        REQUIRE_MESSAGE(location.line == 1, "Malformed arm diagnostic should remain on source line one");

        arena_destroy(arena);
    }
}

// ============================================================================
TEST_CASE("test_llstar_first_error_snapshot_is_stable_across_later_errors") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("let x = 1;", arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    llstar_error(parser, "first diagnostic");
    REQUIRE_MESSAGE(llstar_error_count(parser) == 1, "First error should increment the count");
    REQUIRE_MESSAGE(strcmp(llstar_error_message(parser), "first diagnostic") == 0,
                    "First error message should be retained");
    REQUIRE_MESSAGE((llstar_error_lexeme_length(parser) == 3 &&
               strncmp(llstar_error_lexeme(parser), "let", 3) == 0),
                    "First error lexeme should be retained with its explicit length");

    llstar_error(parser, "second diagnostic");
    REQUIRE_MESSAGE(llstar_error_count(parser) == 2,
                    "Later diagnostics should increase the aggregate error count");
    REQUIRE_MESSAGE(strcmp(llstar_error_message(parser), "first diagnostic") == 0,
                    "Later diagnostics must not overwrite the first message snapshot");
    REQUIRE_MESSAGE((llstar_error_lexeme_length(parser) == 3 &&
               strncmp(llstar_error_lexeme(parser), "let", 3) == 0),
                    "Later diagnostics must not overwrite the first lexeme snapshot");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_retains_multiple_concrete_errors") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x =\nlet y =\nlet z = 42";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTNode const* program = llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should still return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declarations should report errors");
    REQUIRE_MESSAGE(llstar_error_count(parser) >= 2,
                    "Recovery should retain both malformed declaration diagnostics");
    REQUIRE_MESSAGE(llstar_error_message(parser) != nullptr,
                    "Recovery should retain the first diagnostic snapshot");
    REQUIRE_MESSAGE(llstar_error_location(parser).line == 1,
                    "First recovery diagnostic should point to the first malformed line");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_valid_declarations_after_malformed_input") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "let broken = ;\n"
        "let valid = 42;\n"
        "func stable() { return valid; }\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 2,
                    "Recovery should preserve the valid variable and function declarations");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_VARIABLE,
                    "First preserved declaration should be the valid variable");
    REQUIRE_MESSAGE(program->declarations[0]->as.var.name_length == 5,
                    "Preserved variable name should have the expected length");
    REQUIRE_MESSAGE(strncmp(program->declarations[0]->as.var.name, "valid", 5) == 0,
                    "Preserved variable name should match");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_FUNCTION,
                    "Second preserved declaration should be the valid function");
    REQUIRE_MESSAGE(program->declarations[1]->as.func.name_length == 6,
                    "Preserved function name should have the expected length");
    REQUIRE_MESSAGE(strncmp(program->declarations[1]->as.func.name, "stable", 6) == 0,
                    "Preserved function name should match");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_import_export_and_module_after_malformed_input") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "let broken =\n"
        "import { value } from \"pkg\";\n"
        "export { value as publicValue } from \"pkg\";\n"
        "mod nested { const answer = 42; }\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve import, export, and module declarations");
    REQUIRE_MESSAGE(program->import_count == 1, "Recovery should preserve the import collection");
    REQUIRE_MESSAGE(program->export_count == 1, "Recovery should preserve the export collection");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_IMPORT,
                    "First preserved declaration should be the import");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_EXPORT,
                    "Second preserved declaration should be the export");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_MODULE,
                    "Third preserved declaration should be the module");
    REQUIRE_MESSAGE(program->declarations[2]->as.module.decl_count == 1,
                    "Preserved module should retain its nested declaration");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_public_function_and_type_alias_after_malformed_input") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "let broken =\n"
        "pub func stable() { return 1; }\n"
        "pub type Alias = int;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 2,
                    "Recovery should preserve the public function and type alias");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "First preserved declaration should be the public function");
    REQUIRE_MESSAGE(program->declarations[0]->visibility.level == VISIBILITY_PUBLIC,
                    "Public function visibility should be preserved");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_TYPE_ALIAS,
                    "Second preserved declaration should be the type alias");
    REQUIRE_MESSAGE(program->declarations[1]->visibility.level == VISIBILITY_PUBLIC,
                    "Public type alias visibility should be preserved");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_generic_alias_with_module_visibility") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "let broken =\n"
        "pub(in outer::inner) type Result<T> = T;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 1, "Recovery should preserve the generic type alias");
    ASTDecl const* alias = program->declarations[0];
    REQUIRE_MESSAGE(alias->type == DECL_TYPE_ALIAS, "Preserved declaration should be a type alias");
    REQUIRE_MESSAGE(alias->visibility.level == VISIBILITY_MODULE,
                    "Module-qualified visibility should be preserved");
    REQUIRE_MESSAGE(alias->visibility.module_path_length == 12,
                    "Visibility module path should preserve its full length");
    REQUIRE_MESSAGE(strncmp(alias->visibility.module_path, "outer::inner", 12) == 0,
                    "Visibility module path should preserve its segments");
    REQUIRE_MESSAGE(alias->as.type_alias.type_param_count == 1,
                    "Generic type alias should preserve its type parameter");
    REQUIRE_MESSAGE(alias->as.type_alias.aliased_type != nullptr,
                    "Generic type alias should preserve its aliased type");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_qualified_module_with_nested_generic_alias") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "let broken =\n"
        "pub(in outer::inner) mod nested { type Result<T> = T; }\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 1,
                    "Recovery should preserve the qualified module declaration");
    ASTDecl const* module = program->declarations[0];
    REQUIRE_MESSAGE(module->type == DECL_MODULE, "Preserved declaration should be a module");
    REQUIRE_MESSAGE(module->visibility.level == VISIBILITY_MODULE,
                    "Module-qualified visibility should be preserved on the module");
    REQUIRE_MESSAGE(module->visibility.module_path_length == 12,
                    "Module visibility path should preserve its full length");
    REQUIRE_MESSAGE(strncmp(module->visibility.module_path, "outer::inner", 12) == 0,
                    "Module visibility path should preserve its segments");
    REQUIRE_MESSAGE(module->as.module.decl_count == 1,
                    "Qualified module should retain its nested generic alias");
    REQUIRE_MESSAGE(module->as.module.declarations[0]->type == DECL_TYPE_ALIAS,
                    "Nested declaration should remain a type alias");
    REQUIRE_MESSAGE(module->as.module.declarations[0]->as.type_alias.type_param_count == 1,
                    "Nested generic alias should preserve its type parameter");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_module_import_export_and_generic_function") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "let broken =\n"
        "pub(in outer::inner) mod nested {\n"
        "    import { value } from \"pkg\";\n"
        "    export { value as publicValue } from \"pkg\";\n"
        "    func wrap<T>(value: T) -> T { return value; }\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 1, "Recovery should preserve the module declaration");
    ASTDecl const* module = program->declarations[0];
    REQUIRE_MESSAGE(module->type == DECL_MODULE, "Preserved declaration should be a module");
    REQUIRE_MESSAGE(module->as.module.decl_count == 3,
                    "Module should retain import, export, and generic function declarations");
    REQUIRE_MESSAGE(module->as.module.declarations[0]->type == DECL_IMPORT,
                    "Module should retain its import declaration");
    REQUIRE_MESSAGE(module->as.module.declarations[1]->type == DECL_EXPORT,
                    "Module should retain its export declaration");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->type == DECL_FUNCTION,
                    "Module should retain its generic function declaration");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->as.func.type_param_count == 1,
                    "Nested generic function should preserve its type parameter");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_qualified_import_and_nested_generic_composition") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "let broken =\n"
        "pub(in outer::inner) mod nested {\n"
        "    import std.fs;\n"
        "    type Result<T> = T;\n"
        "    func wrap<T>(value: T) -> Result<T> { return value; }\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 1, "Recovery should preserve the qualified module");
    ASTDecl const* module = program->declarations[0];
    REQUIRE_MESSAGE(module->type == DECL_MODULE, "Preserved declaration should be a module");
    REQUIRE_MESSAGE(module->as.module.decl_count == 3,
                    "Module should retain import, alias, and generic function declarations");
    REQUIRE_MESSAGE(module->as.module.declarations[0]->type == DECL_IMPORT,
                    "Module should retain its qualified import");
    REQUIRE_MESSAGE(module->as.module.declarations[0]->as.import->module_path_length == 6,
                    "Qualified import path should preserve its length");
    REQUIRE_MESSAGE(strncmp(module->as.module.declarations[0]->as.import->module_path, "std.fs", 6) == 0,
                    "Qualified import path should preserve its segments");
    REQUIRE_MESSAGE(module->as.module.declarations[1]->type == DECL_TYPE_ALIAS,
                    "Module should retain its generic alias");
    REQUIRE_MESSAGE(module->as.module.declarations[1]->as.type_alias.type_param_count == 1,
                    "Nested alias should preserve its generic parameter");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->type == DECL_FUNCTION,
                    "Module should retain its generic function");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->as.func.type_param_count == 1,
                    "Nested function should preserve its generic parameter");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->as.func.return_type_expr != nullptr,
                    "Nested function should preserve its generic return type");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->as.func.return_type_expr->kind == AST_TYPE_APPLIED,
                    "Nested function return type should remain an applied generic type");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_continues_after_malformed_nested_module_declaration") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod nested {\n"
        "    let broken =\n"
        "    import { value } from \"pkg\";\n"
        "    export { value as publicValue } from \"pkg\";\n"
        "    func wrap<T>(value: T) -> T { return value; }\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Nested recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed nested declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 1, "Recovery should preserve the module declaration");
    ASTDecl const* module = program->declarations[0];
    REQUIRE_MESSAGE(module->type == DECL_MODULE, "Preserved declaration should be a module");
    REQUIRE_MESSAGE(module->as.module.decl_count == 3,
                    "Module recovery should preserve declarations after the malformed nested item");
    REQUIRE_MESSAGE(module->as.module.declarations[0]->type == DECL_IMPORT,
                    "Module recovery should preserve the import");
    REQUIRE_MESSAGE(module->as.module.declarations[1]->type == DECL_EXPORT,
                    "Module recovery should preserve the export");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->type == DECL_FUNCTION,
                    "Module recovery should preserve the generic function");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->as.func.type_param_count == 1,
                    "Module recovery should preserve the generic function parameter");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_recurses_through_malformed_generic_alias_and_nested_module") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    type Broken<T> =\n"
        "    mod inner {\n"
        "        let broken =\n"
        "        func stable<U>(value: U) -> U { return value; }\n"
        "    }\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recursive recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser),
                    "Malformed generic alias and nested declaration should error");
    REQUIRE_MESSAGE(program->decl_count == 1, "Recovery should preserve the outer module");
    ASTDecl const* outer = program->declarations[0];
    REQUIRE_MESSAGE(outer->type == DECL_MODULE, "Outer declaration should remain a module");
    REQUIRE_MESSAGE(outer->as.module.decl_count == 1,
                    "Outer module should retain the nested module after alias recovery");
    ASTDecl const* inner = outer->as.module.declarations[0];
    REQUIRE_MESSAGE(inner->type == DECL_MODULE, "Nested declaration should remain a module");
    REQUIRE_MESSAGE(inner->as.module.decl_count == 1,
                    "Nested module should retain the function after nested recovery");
    REQUIRE_MESSAGE(inner->as.module.declarations[0]->type == DECL_FUNCTION,
                    "Nested recovery should preserve the generic function");
    REQUIRE_MESSAGE(inner->as.module.declarations[0]->as.func.type_param_count == 1,
                    "Nested generic function should preserve its type parameter");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_partial_nested_modules_at_eof") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "mod outer {\n"
        "    mod inner {\n"
        "        func stable() { return 1; }\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "EOF recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Missing module delimiters should report errors");
    REQUIRE_MESSAGE(program->decl_count == 1, "Recovery should preserve the outer module");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_MODULE,
                    "Outer declaration should remain a module");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.decl_count == 1,
                    "Outer module should preserve the partial nested module");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.declarations[0]->type == DECL_MODULE,
                    "Nested declaration should remain a module at EOF");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.declarations[0]->as.module.decl_count == 1,
                    "Partial nested module should preserve its function");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_sibling_declaration_order") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "mod outer {\n"
        "    let broken =\n"
        "    func first() {}\n"
        "    mod sibling { func nested() {} }\n"
        "    func last() {}\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Sibling recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed sibling declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 1, "Recovery should preserve the outer module");
    ASTDecl const* module = program->declarations[0];
    REQUIRE_MESSAGE(module->as.module.decl_count == 3,
                    "Recovery should retain every valid sibling declaration");
    REQUIRE_MESSAGE(module->as.module.declarations[0]->type == DECL_FUNCTION,
                    "First sibling should remain first");
    REQUIRE_MESSAGE(strncmp(module->as.module.declarations[0]->as.func.name, "first", 5) == 0,
                    "First sibling name should be preserved");
    REQUIRE_MESSAGE(module->as.module.declarations[1]->type == DECL_MODULE,
                    "Nested sibling module should remain in the middle");
    REQUIRE_MESSAGE(module->as.module.declarations[2]->type == DECL_FUNCTION,
                    "Last sibling should remain last");
    REQUIRE_MESSAGE(strncmp(module->as.module.declarations[2]->as.func.name, "last", 4) == 0,
                    "Last sibling name should be preserved");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_sibling_module_and_trailing_top_level_declaration") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "mod outer {\n"
        "    mod broken;\n"
        "    mod sibling { func nested() {} }\n"
        "}\n"
        "func trailing() {}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Delimiter recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser),
                    "Malformed nested module delimiter should report an error");
    REQUIRE_MESSAGE(program->decl_count == 2,
                    "Recovery should preserve the outer module and trailing function");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_MODULE,
                    "Outer declaration should remain first");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.decl_count == 1,
                    "Outer module should retain the valid sibling module");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.declarations[0]->type == DECL_MODULE,
                    "Valid sibling module should remain in the outer module");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_FUNCTION,
                    "Trailing top-level function should remain after the module");
    REQUIRE_MESSAGE(strncmp(program->declarations[1]->as.func.name, "trailing", 8) == 0,
                    "Trailing top-level function name should be preserved");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_multiple_siblings_and_trailing_import_export") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "mod outer {\n"
        "    mod broken;\n"
        "    mod first { func one() {} }\n"
        "    mod second { func two() {} }\n"
        "}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed delimiter should report an error");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve outer module and trailing import/export declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Trailing import should enter the program import registry");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Trailing export should enter the program export registry");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_MODULE,
                    "Outer module should remain first");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.decl_count == 2,
                    "Outer module should preserve both valid sibling modules");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.declarations[0]->type == DECL_MODULE,
                    "First sibling module should remain ordered");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.declarations[1]->type == DECL_MODULE,
                    "Second sibling module should remain ordered");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "Trailing import should remain after the outer module");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "Trailing export should remain after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_function_between_malformed_and_trailing_import_export") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "mod broken;\n"
        "func stable() {}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n"
        "mod alsoBroken;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed declarations should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the function and both trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import after the first malformed declaration should enter the registry");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export after the first malformed declaration should enter the registry");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "The valid function between malformed declarations should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "The import should retain order after the valid function");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "The export should retain order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_function_between_malformed_type_and_trailing_import_export") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "type broken =\n"
        "func stable() {}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n"
        "type alsoBroken =\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed type aliases should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the function and both trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import after malformed type aliases should enter the registry");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export after malformed type aliases should enter the registry");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "The valid function between malformed type aliases should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "The import should retain order after the valid function");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "The export should retain order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_function_between_malformed_struct_and_trailing_import_export") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "struct broken;\n"
        "func stable() {}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n"
        "struct alsoBroken;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed struct declarations should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the function and both trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import after malformed struct declarations should enter the registry");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export after malformed struct declarations should enter the registry");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "The valid function between malformed structs should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "The import should retain order after the valid function");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "The export should retain order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_function_between_malformed_interface_and_trailing_import_export") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "interface broken;\n"
        "func stable() {}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n"
        "interface alsoBroken;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed interface declarations should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the function and both trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import after malformed interface declarations should enter the registry");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export after malformed interface declarations should enter the registry");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "The valid function between malformed interfaces should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "The import should retain order after the valid function");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "The export should retain order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_function_between_malformed_impl_and_trailing_import_export") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "impl broken;\n"
        "func stable() {}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n"
        "impl alsoBroken;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed impl declarations should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the function and both trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import after malformed impl declarations should enter the registry");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export after malformed impl declarations should enter the registry");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "The valid function between malformed impls should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "The import should retain order after the valid function");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "The export should retain order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_function_between_malformed_macro_and_trailing_import_export") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "macro broken;\n"
        "func stable() {}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n"
        "macro alsoBroken;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed macro declarations should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the function and both trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import after malformed macro declarations should enter the registry");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export after malformed macro declarations should enter the registry");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "The valid function between malformed macros should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "The import should retain order after the valid function");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "The export should retain order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_function_between_visibility_prefixed_malformed_types") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub type broken =\n"
        "func stable() {}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n"
        "pub type alsoBroken =\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser),
                    "Visibility-prefixed malformed types should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the function and both trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import after visibility-prefixed malformed types should enter the registry");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export after visibility-prefixed malformed types should enter the registry");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "The valid function between visibility-prefixed malformed types should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "The import should retain order after the valid function");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "The export should retain order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_order_across_mixed_visibility_prefixed_errors") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub type broken =\n"
        "pub struct brokenStruct;\n"
        "pub interface brokenInterface;\n"
        "func stable() {}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n"
        "pub impl brokenImpl;\n"
        "pub macro brokenMacro;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser),
                    "Mixed visibility-prefixed errors should report diagnostics");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the function and both registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import should enter the registry after mixed visibility-prefixed errors");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export should enter the registry after mixed visibility-prefixed errors");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_FUNCTION,
                    "The valid function should remain first after mixed recovery");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "The import should retain source order after mixed recovery");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "The export should retain source order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_nested_generic_module_before_trailing_registries") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    type Broken<T> =\n"
        "    mod inner {\n"
        "        pub type Nested<U> =\n"
        "        func stable<V>(value: V) -> V { return value; }\n"
        "    }\n"
        "}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Nested recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser),
                    "Malformed nested generic declarations should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the nested module and trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Trailing import should enter the registry after nested recovery");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Trailing export should enter the registry after nested recovery");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_MODULE,
                    "Outer generic module should remain first");
    REQUIRE_MESSAGE(program->declarations[0]->as.module.decl_count == 1,
                    "Outer module should preserve the nested module");
    ASTDecl const* inner = program->declarations[0]->as.module.declarations[0];
    REQUIRE_MESSAGE(inner->type == DECL_MODULE, "Nested declaration should remain a module");
    REQUIRE_MESSAGE(inner->as.module.decl_count == 1,
                    "Nested module should preserve the valid generic function");
    REQUIRE_MESSAGE(inner->as.module.declarations[0]->type == DECL_FUNCTION,
                    "Valid generic function should survive nested recovery");
    REQUIRE_MESSAGE(inner->as.module.declarations[0]->as.func.type_param_count == 1,
                    "Valid generic function should preserve its type parameter");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "Trailing import should retain source order after the module");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "Trailing export should retain source order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_visibility_siblings_with_nested_generics") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    pub type Broken<T> =\n"
        "    pub(in outer::inner) mod first {\n"
        "        func one<U>(value: U) -> U { return value; }\n"
        "    }\n"
        "    pub(in outer::inner) mod second {\n"
        "        pub type Nested<V> =\n"
        "        func two<W>(value: W) -> W { return value; }\n"
        "    }\n"
        "}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Nested sibling recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser),
                    "Malformed nested generic declarations should report errors");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the outer module and trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Trailing import should enter the registry after sibling recovery");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Trailing export should enter the registry after sibling recovery");
    ASTDecl const* outer = program->declarations[0];
    REQUIRE_MESSAGE(outer->type == DECL_MODULE, "Outer declaration should remain a module");
    REQUIRE_MESSAGE(outer->as.module.decl_count == 2,
                    "Outer module should preserve both visibility-qualified siblings");
    ASTDecl const* first = outer->as.module.declarations[0];
    ASTDecl const* second = outer->as.module.declarations[1];
    REQUIRE_MESSAGE((first->type == DECL_MODULE && second->type == DECL_MODULE),
                    "Sibling declarations should remain modules in source order");
    REQUIRE_MESSAGE((first->as.module.decl_count == 1 &&
               first->as.module.declarations[0]->type == DECL_FUNCTION),
                    "First sibling should preserve its generic function");
    REQUIRE_MESSAGE((second->as.module.decl_count == 1 &&
               second->as.module.declarations[0]->type == DECL_FUNCTION),
                    "Second sibling should preserve its generic function after nested recovery");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "Trailing import should retain source order after the outer module");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "Trailing export should retain source order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_malformed_siblings_at_unclosed_outer_eof") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    pub(in outer::inner) mod first {\n"
        "        pub type Broken<T> =\n"
        "        func one<U>(value: U) -> U { return value; }\n"
        "    }\n"
        "    pub(in outer::inner) mod second {\n"
        "        func two<V>(value: V) -> V { return value; }\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "EOF recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed sibling body and EOF should report errors");
    REQUIRE_MESSAGE(program->decl_count == 1, "Recovery should preserve the partial outer module");
    ASTDecl const* outer = program->declarations[0];
    REQUIRE_MESSAGE(outer->type == DECL_MODULE, "Outer declaration should remain a module");
    REQUIRE_MESSAGE(outer->as.module.decl_count == 2,
                    "Outer module should preserve both sibling modules before EOF");
    ASTDecl const* first = outer->as.module.declarations[0];
    ASTDecl const* second = outer->as.module.declarations[1];
    REQUIRE_MESSAGE((first->type == DECL_MODULE && second->type == DECL_MODULE),
                    "Both sibling declarations should remain modules");
    REQUIRE_MESSAGE((first->as.module.decl_count == 1 &&
               first->as.module.declarations[0]->type == DECL_FUNCTION),
                    "First sibling should preserve its valid function after the malformed alias");
    REQUIRE_MESSAGE((second->as.module.decl_count == 1 &&
               second->as.module.declarations[0]->type == DECL_FUNCTION),
                    "Second sibling should preserve its function before outer EOF recovery");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_trailing_registries_after_partial_inner_brace") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    pub(in outer::inner) mod first {\n"
        "        pub type Broken<T> =\n"
        "        pub(in outer::inner) mod second {\n"
        "            func two<U>(value: U) -> U { return value; }\n"
        "        }\n"
        "    }\n"
        "}\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Partial-brace recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed nested alias should report an error");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Recovery should preserve the module and trailing registrable declarations");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Trailing import should enter the registry after partial inner recovery");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Trailing export should enter the registry after partial inner recovery");
    ASTDecl const* outer = program->declarations[0];
    REQUIRE_MESSAGE((outer->type == DECL_MODULE && outer->as.module.decl_count == 1),
                    "Outer module should preserve its first sibling");
    ASTDecl const* first = outer->as.module.declarations[0];
    REQUIRE_MESSAGE((first->type == DECL_MODULE && first->as.module.decl_count == 1),
                    "First sibling should preserve the nested second module");
    REQUIRE_MESSAGE(first->as.module.declarations[0]->type == DECL_MODULE,
                    "Nested second module should retain its declaration kind");
    REQUIRE_MESSAGE((first->as.module.declarations[0]->as.module.decl_count == 1 &&
               first->as.module.declarations[0]->as.module.declarations[0]->type == DECL_FUNCTION),
                    "Nested second module should preserve its generic function");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_IMPORT,
                    "Trailing import should remain after the partial module");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_EXPORT,
                    "Trailing export should remain after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_mixed_siblings_and_trailing_top_level_function") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    pub type Broken<T> =\n"
        "    func first<U>(value: U) -> U { return value; }\n"
        "    pub(in outer::inner) mod sibling {\n"
        "        func nested<V>(value: V) -> V { return value; }\n"
        "    }\n"
        "}\n"
        "func trailing<W>(value: W) -> W { return value; }\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Mixed sibling recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed sibling declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 4,
                    "Recovery should preserve the module, trailing function, import, and export");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import should enter the registry after mixed sibling recovery");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export should enter the registry after mixed sibling recovery");
    ASTDecl const* outer = program->declarations[0];
    REQUIRE_MESSAGE((outer->type == DECL_MODULE && outer->as.module.decl_count == 2),
                    "Outer module should preserve the function/module sibling order");
    REQUIRE_MESSAGE(outer->as.module.declarations[0]->type == DECL_FUNCTION,
                    "First mixed sibling should remain a function");
    REQUIRE_MESSAGE(outer->as.module.declarations[1]->type == DECL_MODULE,
                    "Second mixed sibling should remain a module");
    REQUIRE_MESSAGE((outer->as.module.declarations[1]->as.module.decl_count == 1 &&
               outer->as.module.declarations[1]->as.module.declarations[0]->type == DECL_FUNCTION),
                    "Nested sibling module should preserve its generic function");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_FUNCTION,
                    "Trailing top-level function should remain after the module");
    REQUIRE_MESSAGE(program->declarations[1]->as.func.type_param_count == 1,
                    "Trailing top-level function should preserve its generic parameter");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_IMPORT,
                    "Trailing import should retain source order after the function");
    REQUIRE_MESSAGE(program->declarations[3]->type == DECL_EXPORT,
                    "Trailing export should retain source order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_trailing_struct_enum_and_registries") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    pub type Broken<T> =\n"
        "    func first<U>(value: U) -> U { return value; }\n"
        "}\n"
        "func trailing<V>(value: V) -> V { return value; }\n"
        "struct Tail { value: int }\n"
        "enum Status { Ready }\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Trailing declaration recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed module declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 6,
                    "Recovery should preserve the module, function, struct, enum, import, and export");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import should enter the registry after trailing declarations");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export should enter the registry after trailing declarations");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_MODULE,
                    "Recovered module should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_FUNCTION,
                    "Trailing generic function should remain after the module");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_STRUCT,
                    "Trailing struct should remain after the function");
    REQUIRE_MESSAGE(program->declarations[3]->type == DECL_ENUM,
                    "Trailing enum should remain after the struct");
    REQUIRE_MESSAGE(program->declarations[4]->type == DECL_IMPORT,
                    "Import should retain source order after struct and enum");
    REQUIRE_MESSAGE(program->declarations[5]->type == DECL_EXPORT,
                    "Export should retain source order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_trailing_interface_impl_macro_visibility") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    pub type Broken<T> =\n"
        "    func first<U>(value: U) -> U { return value; }\n"
        "}\n"
        "func trailing<V>(value: V) -> V { return value; }\n"
        "pub struct PublicTail { value: int }\n"
        "interface Tail { readonly value: int; }\n"
        "impl Tail { func get() -> int { return 1; } }\n"
        "macro trace(value) { value; }\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Trailing declaration recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed module declaration should report an error");
    REQUIRE_MESSAGE(program->decl_count == 8,
                    "Recovery should preserve all trailing declarations and registries");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import should enter the registry after interface, impl, and macro");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export should enter the registry after interface, impl, and macro");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_MODULE,
                    "Recovered module should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_FUNCTION,
                    "Trailing generic function should remain after the module");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_STRUCT,
                    "Visibility-qualified struct should remain in source order");
    REQUIRE_MESSAGE(program->declarations[3]->type == DECL_INTERFACE,
                    "Trailing interface should remain after the struct");
    REQUIRE_MESSAGE(program->declarations[4]->type == DECL_IMPL,
                    "Trailing impl should remain after the interface");
    REQUIRE_MESSAGE(program->declarations[5]->type == DECL_MACRO,
                    "Trailing macro should remain after the impl");
    REQUIRE_MESSAGE(program->declarations[6]->type == DECL_IMPORT,
                    "Import should remain after all trailing declarations");
    REQUIRE_MESSAGE(program->declarations[7]->type == DECL_EXPORT,
                    "Export should remain after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_nested_visibility_errors_before_high_level_tail") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    pub interface Broken;\n"
        "    pub(in outer::inner) mod nested {\n"
        "        pub impl Broken;\n"
        "        pub macro broken;\n"
        "        func stable<T>(value: T) -> T { return value; }\n"
        "    }\n"
        "}\n"
        "pub struct Tail { value: int }\n"
        "interface TailInterface { readonly value: int; }\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Nested visibility recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Nested visibility errors should report diagnostics");
    REQUIRE_MESSAGE(program->decl_count == 5,
                    "Recovery should preserve the outer module, high-level tail, and registries");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import should enter the registry after nested visibility errors");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export should enter the registry after nested visibility errors");
    ASTDecl const* outer = program->declarations[0];
    REQUIRE_MESSAGE((outer->type == DECL_MODULE && outer->as.module.decl_count == 1),
                    "Outer module should preserve the nested module");
    ASTDecl const* nested = outer->as.module.declarations[0];
    REQUIRE_MESSAGE((nested->type == DECL_MODULE && nested->as.module.decl_count == 1),
                    "Nested module should preserve its valid function after malformed visibility bodies");
    REQUIRE_MESSAGE(nested->as.module.declarations[0]->type == DECL_FUNCTION,
                    "Valid nested function should remain after malformed impl/macro declarations");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_STRUCT,
                    "Trailing visibility-qualified struct should remain after the module");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_INTERFACE,
                    "Trailing interface should remain after the struct");
    REQUIRE_MESSAGE(program->declarations[3]->type == DECL_IMPORT,
                    "Import should retain source order after the high-level tail");
    REQUIRE_MESSAGE((program->export_count == 1 && program->declarations[4]->type == DECL_EXPORT),
                    "Export should retain source order after the import");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_recovery_preserves_qualified_visibility_trailing_declarations") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "pub(in outer::inner) mod outer {\n"
        "    pub(in outer::inner) type Broken<T> =\n"
        "    pub(in outer::inner) mod nested {\n"
        "        func stable<U>(value: U) -> U { return value; }\n"
        "    }\n"
        "}\n"
        "pub(in outer::inner) struct QualifiedTail { value: int }\n"
        "pub interface PublicInterface { readonly value: int; }\n"
        "interface TailInterface { readonly value: int; }\n"
        "impl TailInterface { func get() -> int { return 1; } }\n"
        "macro trace(value) { value; }\n"
        "import std.fs;\n"
        "export { value as publicValue } from \"pkg\";\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Qualified visibility recovery should return a program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Malformed qualified type should report an error");
    REQUIRE_MESSAGE(program->decl_count == 8,
                    "Recovery should preserve the module and every qualified trailing declaration");
    REQUIRE_MESSAGE(program->import_count == 1,
                    "Import should enter the registry after qualified trailing declarations");
    REQUIRE_MESSAGE(program->export_count == 1,
                    "Export should enter the registry after qualified trailing declarations");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_MODULE,
                    "Recovered module should remain first");
    REQUIRE_MESSAGE(program->declarations[1]->type == DECL_STRUCT,
                    "Qualified trailing struct should remain after the module");
    REQUIRE_MESSAGE(program->declarations[2]->type == DECL_INTERFACE,
                    "Public interface should retain source order");
    REQUIRE_MESSAGE(program->declarations[3]->type == DECL_INTERFACE,
                    "Ordinary interface should remain after the public interface");
    REQUIRE_MESSAGE(program->declarations[4]->type == DECL_IMPL,
                    "Trailing impl should remain after the interfaces");
    REQUIRE_MESSAGE(program->declarations[5]->type == DECL_MACRO,
                    "Trailing macro should remain after the impl");
    REQUIRE_MESSAGE(program->declarations[6]->type == DECL_IMPORT,
                    "Import should retain source order after qualified declarations");
    REQUIRE_MESSAGE((program->export_count == 1 && program->decl_count == 8 &&
               program->declarations[7]->type == DECL_EXPORT),
                    "Export should retain source order after the import");

    arena_destroy(arena);
}

// Integration Tests
// ============================================================================

TEST_CASE("test_llstar_parse_var_decl") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 42;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Try to parse as a program
    ASTNode const* program = llstar_parse_program(parser);

    printf("  Parsed var decl program (result=%p, has_errors=%d)\n", (void*)program,
           static_cast<int>(llstar_has_errors(parser)));

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_function") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "fn add(a, b) { return a + b; }";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Try to parse
    ASTNode const* program = llstar_parse_program(parser);

    printf("  Parsed function (result=%p, has_errors=%d)\n", (void*)program,
           static_cast<int>(llstar_has_errors(parser)));

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_import_forms") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "import \"express/mod\";\n"
        "import * as collections from \"std.collections\";\n"
        "import { createApp, get as getRoute } from \"express/app\";\n"
        "import markdown from \"std.markdown\";\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Import forms should parse without LL(*) errors");
    REQUIRE_MESSAGE(program->decl_count == 4, "Should produce four top-level import declarations");
    REQUIRE_MESSAGE(program->import_count == 4, "Program should track all parsed imports");

    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_IMPORT, "First declaration should be import");
    REQUIRE_MESSAGE(program->declarations[0]->as.import->kind == IMPORT_SIDE_EFFECT,
                    "First import should be side-effect import");

    REQUIRE_MESSAGE(program->declarations[1]->as.import->kind == IMPORT_NAMESPACE,
                    "Second import should be namespace import");
    REQUIRE_MESSAGE(program->declarations[1]->as.import->namespace_alias_length == strlen("collections"),
                    "Namespace alias length should match");

    REQUIRE_MESSAGE(program->declarations[2]->as.import->kind == IMPORT_NAMED,
                    "Third import should be named import");
    REQUIRE_MESSAGE(program->declarations[2]->as.import->specifier_count == 2,
                    "Named import should keep both specifiers");
    REQUIRE_MESSAGE(program->declarations[2]->as.import->specifiers[1].alias_length == strlen("getRoute"),
                    "Named alias should be captured");

    REQUIRE_MESSAGE(program->declarations[3]->as.import->kind == IMPORT_MODULE_ALIAS,
                    "Fourth import should be a module-alias import");
    REQUIRE_MESSAGE(program->declarations[3]->as.import->specifier_count == 1,
                    "Module-alias import should preserve one local binding specifier");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_rejects_empty_named_import_list") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "import {} from \"mymodule\";\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program should still be returned for diagnostics");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Empty named import list must be rejected");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_import_qualified_paths_and_multiline_boundaries") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "import { sqrt }\n"
        "from std.math;\n"
        "import *\n"
        "as math\n"
        "from std.math;\n"
        "import json\n"
        "from std.json;\n"
        "import handlers\n"
        "from \"./handlers/http\";\n"
        "import { Handler,\n"
        "  Middleware as MiddlewareAlias,\n"
        "}\n"
        "from \"./handlers/http\";\n"
        "import\n"
        "{ Handler,\n"
        "  Middleware as MiddlewareAlias,\n"
        "}\n"
        "from\n"
        "\"./handlers/http\"\n"
        "import std.math.{ sin,\n"
        "  cos as cosine,\n"
        "};\n"
        "import\n"
        "handlers\n"
        "from\n"
        "\"./handlers/http\"\n"
        "import\n"
        "*\n"
        "as\n"
        "handlers\n"
        "from\n"
        "\"./handlers/http\"\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Qualified multiline imports should parse");
    REQUIRE_MESSAGE(program->decl_count == 9, "Nine import declarations should be preserved");
    REQUIRE_MESSAGE(program->declarations[0]->as.import->kind == IMPORT_NAMED,
                    "First import should be named");
    REQUIRE_MESSAGE(program->declarations[1]->as.import->kind == IMPORT_NAMESPACE,
                    "Second import should be namespace");
    REQUIRE_MESSAGE(program->declarations[2]->as.import->kind == IMPORT_MODULE_ALIAS,
                    "Third import should be module alias");
    REQUIRE_MESSAGE(program->declarations[3]->as.import->kind == IMPORT_MODULE_ALIAS,
                    "Fourth import should be relative module alias");
    REQUIRE_MESSAGE(strncmp(program->declarations[0]->as.import->module_path, "std.math", 8) == 0,
                    "First import path should be std.math");
    REQUIRE_MESSAGE(strncmp(program->declarations[2]->as.import->module_path, "std.json", 8) == 0,
                    "Third import path should be std.json");
    REQUIRE_MESSAGE(strncmp(program->declarations[3]->as.import->module_path, "./handlers/http",
                   strlen("./handlers/http")) == 0,
                    "Fourth import path should preserve the quoted relative path");
    REQUIRE_MESSAGE(program->declarations[4]->as.import->kind == IMPORT_NAMED,
                    "Fifth import should be named relative import");
    REQUIRE_MESSAGE(program->declarations[4]->as.import->specifier_count == 2,
                    "Fifth import should preserve both named specifiers");
    REQUIRE_MESSAGE(strncmp(program->declarations[4]->as.import->module_path, "./handlers/http",
                   strlen("./handlers/http")) == 0,
                    "Fifth import path should preserve the quoted relative path");
    REQUIRE_MESSAGE(program->declarations[5]->as.import->kind == IMPORT_NAMED,
                    "Sixth import should be split named relative import");
    REQUIRE_MESSAGE(program->declarations[5]->as.import->specifier_count == 2,
                    "Sixth import should preserve both split named specifiers");
    REQUIRE_MESSAGE(strncmp(program->declarations[5]->as.import->module_path, "./handlers/http",
                   strlen("./handlers/http")) == 0,
                    "Sixth import should preserve the split relative path");
    REQUIRE_MESSAGE(program->declarations[6]->as.import->kind == IMPORT_NAMED,
                    "Seventh import should be dotted named import");
    REQUIRE_MESSAGE(program->declarations[6]->as.import->specifier_count == 2,
                    "Seventh import should preserve both dotted specifiers");
    REQUIRE_MESSAGE(strncmp(program->declarations[6]->as.import->module_path, "std.math",
                   strlen("std.math")) == 0,
                    "Seventh import path should preserve the dotted module path");
    REQUIRE_MESSAGE(program->declarations[7]->as.import->kind == IMPORT_MODULE_ALIAS,
                    "Eighth import should be a split module alias");
    REQUIRE_MESSAGE(program->declarations[7]->as.import->specifier_count == 1,
                    "Eighth import should preserve one module alias specifier");
    REQUIRE_MESSAGE(strncmp(program->declarations[7]->as.import->specifiers[0].alias, "handlers",
                   strlen("handlers")) == 0,
                    "Eighth import should preserve the module alias binding");
    REQUIRE_MESSAGE(strncmp(program->declarations[7]->as.import->module_path, "./handlers/http",
                   strlen("./handlers/http")) == 0,
                    "Eighth import should preserve the split relative path");
    REQUIRE_MESSAGE(program->declarations[8]->as.import->kind == IMPORT_NAMESPACE,
                    "Ninth import should be a split namespace import");
    REQUIRE_MESSAGE(strncmp(program->declarations[8]->as.import->namespace_alias, "handlers",
                   strlen("handlers")) == 0,
                    "Ninth import should preserve the namespace alias");
    REQUIRE_MESSAGE(strncmp(program->declarations[8]->as.import->module_path, "./handlers/http",
                   strlen("./handlers/http")) == 0,
                    "Ninth import should preserve the split namespace path");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_named_reexport_preserves_source") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "export { sourceValue as publicValue } from \"./source\";\n"
        "export * from \"./all\";\n"
        "export * as namespaceValue from \"./namespace\";\n"
        "export\n"
        "{ sourceValue\n"
        "as publicValue,\n"
        "}\n"
        "from\n"
        "\"./source\"\n"
        "export\n"
        "*\n"
        "as\n"
        "namespaceValue\n"
        "from\n"
        "\"./namespace\"\n"
        "export\n"
        "*\n"
        "from\n"
        "\"./all\"\n"
        "export\n"
        "{ sourceValue\n"
        "as publicValue,\n"
        "otherValue\n"
        "as anotherValue,\n"
        "}\n"
        "from\n"
        "\"./source\"\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)), "Re-exports should parse");
    REQUIRE_MESSAGE(program->export_count == 7, "Program should retain all re-exports");
    VJExportDecl const* named = program->exports[0];
    REQUIRE_MESSAGE(named->kind == EXPORT_NAMED, "First export should be named");
    REQUIRE_MESSAGE(named->as.named.from_module_length == strlen("./source"),
                    "Named re-export should retain source path length");
    REQUIRE_MESSAGE(strncmp(named->as.named.from_module, "./source",
                   named->as.named.from_module_length) == 0,
                    "Named re-export should retain source path");
    VJExportDecl const* split_named = program->exports[3];
    REQUIRE_MESSAGE(split_named->kind == EXPORT_NAMED,
                    "Split named re-export should preserve named kind");
    REQUIRE_MESSAGE(split_named->as.named.specifier_count == 1,
                    "Split named re-export should preserve one specifier");
    REQUIRE_MESSAGE(strncmp(split_named->as.named.from_module, "./source",
                   split_named->as.named.from_module_length) == 0,
                    "Split named re-export should preserve source path");
    VJExportDecl const* split_namespace = program->exports[4];
    REQUIRE_MESSAGE(split_namespace->kind == EXPORT_ALL_AS,
                    "Split namespace re-export should preserve namespace kind");
    REQUIRE_MESSAGE(strncmp(split_namespace->as.reexport.alias, "namespaceValue",
                   strlen("namespaceValue")) == 0,
                    "Split namespace re-export should preserve alias");
    REQUIRE_MESSAGE(strncmp(split_namespace->as.reexport.from_module, "./namespace",
                   strlen("./namespace")) == 0,
                    "Split namespace re-export should preserve source path");
    VJExportDecl const* split_all = program->exports[5];
    REQUIRE_MESSAGE(split_all->kind == EXPORT_ALL,
                    "Split export-all re-export should preserve export-all kind");
    REQUIRE_MESSAGE(strncmp(split_all->as.reexport.from_module, "./all",
                   strlen("./all")) == 0,
                    "Split export-all re-export should preserve source path");
    VJExportDecl const* split_multi_named = program->exports[6];
    REQUIRE_MESSAGE(split_multi_named->kind == EXPORT_NAMED,
                    "Split multi-specifier re-export should preserve named kind");
    REQUIRE_MESSAGE(split_multi_named->as.named.specifier_count == 2,
                    "Split multi-specifier re-export should preserve both specifiers");
    REQUIRE_MESSAGE(strncmp(split_multi_named->as.named.specifiers[1].alias, "anotherValue",
                   strlen("anotherValue")) == 0,
                    "Split multi-specifier re-export should preserve the second alias");
    REQUIRE_MESSAGE(named->as.named.specifiers[0].alias_length == strlen("publicValue"),
                    "Named re-export should retain public alias");
    REQUIRE_MESSAGE(program->exports[1]->kind == EXPORT_ALL, "Second export should be export-all");
    REQUIRE_MESSAGE(program->exports[2]->kind == EXPORT_ALL_AS,
                    "Third export should be namespace re-export");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_rejects_default_export") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("export default 42;", arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program == nullptr || llstar_has_errors(parser)),
                    "JavaScript-style default exports must be rejected");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_native_bundle_entry_imports") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "import \"express/app\";\n"
        "import * as collections from \"std.collections\";\n"
        "import { createApp } from \"express/app\";\n"
        "import { enableLogger, getRoute } from \"express/appRoutes\";\n"
        "import { run } from \"express/appServer\";\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Native bundle import surface should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Native bundle imports should not raise LL(*) errors");
    REQUIRE_MESSAGE(program->decl_count == 5, "Should parse all native bundle imports");
    REQUIRE_MESSAGE(program->import_count == 5, "Import count should match declarations");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_bare_imports_create_no_namespace_binding") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "import mymodule;\n"
        "import std.fs;\n"
        "import std.fs as fs;\n"
        "import std.fs\n"
        "as fs;\n"
        "import std.net\n"
        "import \"std.net\"\n"
        "import \"./handlers/http\"\n"
        "import\n"
        "\"./handlers/http\"\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Bare and aliased module imports should parse");
    REQUIRE_MESSAGE(program->decl_count == 8, "Program should contain eight imports");
    REQUIRE_MESSAGE(program->declarations[0]->as.import->kind == IMPORT_SIDE_EFFECT,
                    "Single-segment bare import should be side-effect only");
    REQUIRE_MESSAGE(program->declarations[1]->as.import->kind == IMPORT_SIDE_EFFECT,
                    "Dotted bare import should be side-effect only");
    REQUIRE_MESSAGE(program->declarations[2]->as.import->kind == IMPORT_NAMESPACE,
                    "Explicit alias should create a namespace import");
    REQUIRE_MESSAGE(program->declarations[2]->as.import->namespace_alias_length == 2,
                    "Explicit namespace alias should be preserved");
    REQUIRE_MESSAGE(strncmp(program->declarations[2]->as.import->module_path, "std.fs",
                   strlen("std.fs")) == 0,
                    "Explicit namespace alias should preserve the dotted module path");
    REQUIRE_MESSAGE(program->declarations[3]->as.import->kind == IMPORT_NAMESPACE,
                    "Newline before alias should preserve namespace import kind");
    REQUIRE_MESSAGE(program->declarations[3]->as.import->namespace_alias_length == 2,
                    "Newline before alias should preserve namespace alias");
    REQUIRE_MESSAGE(strncmp(program->declarations[3]->as.import->module_path, "std.fs",
                   strlen("std.fs")) == 0,
                    "Newline before alias should preserve the dotted module path");
    REQUIRE_MESSAGE(program->declarations[4]->as.import->kind == IMPORT_SIDE_EFFECT,
                    "Qualified side-effect import should accept an ASI newline");
    REQUIRE_MESSAGE(strncmp(program->declarations[4]->as.import->module_path, "std.net",
                   strlen("std.net")) == 0,
                    "Qualified side-effect import should preserve its path");
    REQUIRE_MESSAGE(program->declarations[5]->as.import->kind == IMPORT_SIDE_EFFECT,
                    "Quoted qualified side-effect import should preserve side-effect kind");
    REQUIRE_MESSAGE(strncmp(program->declarations[5]->as.import->module_path, "std.net",
                   strlen("std.net")) == 0,
                    "Quoted qualified side-effect import should preserve its path");
    REQUIRE_MESSAGE(program->declarations[6]->as.import->kind == IMPORT_SIDE_EFFECT,
                    "Quoted relative side-effect import should preserve side-effect kind");
    REQUIRE_MESSAGE(strncmp(program->declarations[6]->as.import->module_path, "./handlers/http",
                   strlen("./handlers/http")) == 0,
                    "Quoted relative side-effect import should preserve its path");
    REQUIRE_MESSAGE(program->declarations[7]->as.import->kind == IMPORT_SIDE_EFFECT,
                    "Quoted relative side-effect import should allow a newline after import");
    REQUIRE_MESSAGE(strncmp(program->declarations[7]->as.import->module_path, "./handlers/http",
                   strlen("./handlers/http")) == 0,
                    "Newline-separated quoted relative side-effect import should preserve its path");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_many_top_level_imports") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "import \"m0\";\n"
        "import \"m1\";\n"
        "import \"m2\";\n"
        "import \"m3\";\n"
        "import \"m4\";\n"
        "import \"m5\";\n"
        "import \"m6\";\n"
        "import \"m7\";\n"
        "import \"m8\";\n"
        "import \"m9\";\n"
        "import \"m10\";\n"
        "import \"m11\";\n"
        "import \"m12\";\n"
        "import \"m13\";\n"
        "import \"m14\";\n"
        "import \"m15\";\n"
        "import \"m16\";\n"
        "import \"m17\";\n"
        "import \"m18\";\n"
        "import \"m19\";\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program with many imports should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Many imports should not corrupt parser state");
    REQUIRE_MESSAGE(program->decl_count == 20, "Should preserve all top-level imports");
    REQUIRE_MESSAGE(program->import_count == 20, "Import registry should include all imports");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_with_preprocessor_macros") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "#define DEBUG 1\n"
        "#define DOUBLE(x) ((x) * 2)\n"
        "let enabled = DEBUG;\n"
        "let score = DOUBLE(21);\n";

    Preprocessor* pp = preprocessor_create(arena);
    REQUIRE_MESSAGE(pp != nullptr, "Preprocessor should be created");

    LLStarParser* parser = llstar_parser_create_with_preprocessor(source, arena, pp);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created with preprocessor");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program with preprocessor macros should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Preprocessor-backed LL(*) parse should be error-free");
    REQUIRE_MESSAGE(program->decl_count == 2, "Both declarations should survive preprocessing");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_preprocessor_and_language_macro_names_remain_separate") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "#define twice 99\n"
        "macro twice(value) { value + value }\n"
        "let result = @twice(21);\n";

    Preprocessor* pp = preprocessor_create(arena);
    REQUIRE_MESSAGE(pp != nullptr, "Preprocessor should be created");
    LLStarParser* parser = llstar_parser_create_with_preprocessor(source, arena, pp);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created with preprocessor");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Language macro names must survive token preprocessing");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Macro name collision must not become a parse error");
    REQUIRE_MESSAGE(program->decl_count == 2, "Macro and variable declarations should survive");
    REQUIRE_MESSAGE(program->declarations[0]->type == DECL_MACRO,
                    "First declaration should remain a macro");
    REQUIRE_MESSAGE(program->declarations[0]->as.macro.name_length == 5,
                    "Macro name length should be preserved");
    REQUIRE_MESSAGE(memcmp(program->declarations[0]->as.macro.name, "twice", 5) == 0,
                    "Macro declaration name should not be preprocessor-expanded");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_with_preprocessor_import_export_program") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "import \"express/app\";\n"
        "import * as collections from \"std.collections\";\n"
        "import { createApp } from \"express/app\";\n"
        "\n"
        "export func stdlibNativeBundleAnchor() {\n"
        "    let app = createApp();\n"
        "}\n";

    Preprocessor* pp = preprocessor_create(arena);
    REQUIRE_MESSAGE(pp != nullptr, "Preprocessor should be created");
    preprocessor_add_predefined_macros(pp, "tests/parser/preprocessorImportExportProgram.vj");

    LLStarParser* parser = llstar_parser_create_with_preprocessor(source, arena, pp);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created with preprocessor");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program with imports/exports should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Import/export program should be error-free");
    REQUIRE_MESSAGE(program->decl_count >= 4, "Program should preserve import/export declarations");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_import_export_program_without_preprocessor") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "import \"express/app\";\n"
        "import * as collections from \"std.collections\";\n"
        "import { createApp } from \"express/app\";\n"
        "\n"
        "export func stdlibNativeBundleAnchor() {\n"
        "    let app = createApp();\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program should parse without preprocessor too");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Program should be error-free without preprocessor");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_with_preprocessor_export_only_program") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "export func stdlibNativeBundleAnchor() {\n"
        "    let app = 1;\n"
        "}\n";

    Preprocessor* pp = preprocessor_create(arena);
    REQUIRE_MESSAGE(pp != nullptr, "Preprocessor should be created");
    preprocessor_add_predefined_macros(pp, "tests/parser/preprocessorExportOnlyProgram.vj");

    LLStarParser* parser = llstar_parser_create_with_preprocessor(source, arena, pp);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created with preprocessor");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Export-only program should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Export-only program should be error-free");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_optional_type_annotations") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "let maybeName: string?;\n"
        "let maybeCount: [int]?;\n"
        "let typedOnly: Result<string>;\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Optional type annotations should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Optional type annotations should not recurse indefinitely");
    REQUIRE_MESSAGE(program->decl_count == 3, "All typed declarations should be preserved");
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* decl = program->declarations[i];
        REQUIRE_MESSAGE((decl != nullptr && decl->type == DECL_VARIABLE),
                        "Typed declaration should remain a variable declaration");
        REQUIRE_MESSAGE(decl->as.var.type_expr != nullptr,
                        "Typed declaration should preserve its type expression");
        REQUIRE_MESSAGE(decl->as.var.initializer == nullptr,
                        "A type expression must never be reinterpreted as an initializer");
    }
    REQUIRE_MESSAGE(program->declarations[2]->as.var.type_expr->kind == AST_TYPE_APPLIED,
                    "Applied generic annotation should remain a type expression");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_fixed_array_type") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "type Triple = [int; 3];\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Fixed array type should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Fixed array type should be error-free");
    ASTTypeExpr const* type = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE_MESSAGE((type != nullptr && type->kind == AST_TYPE_ARRAY),
                    "Alias should preserve array type AST");
    REQUIRE_MESSAGE(type->as.array.size == 3, "Fixed array size should be preserved in AST");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_fixed_array_local_annotation") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo() {\n"
        "    let values: [int; 3] = [1, 2, 3]\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Fixed local array annotation should parse");
    ASTDecl const* decl = program->declarations[0];
    ASTStmt const* stmt = decl->as.func.body->as.block.statements[0];
    ASTVarDecl const* var = &stmt->as.decl_stmt.decl->as.var;
    REQUIRE_MESSAGE(var->type_expr != nullptr, "Local annotation should use structured type AST");
    REQUIRE_MESSAGE(var->type_expr->kind == AST_TYPE_ARRAY, "Local annotation should be array type");
    REQUIRE_MESSAGE(var->type_expr->as.array.size == 3, "Local fixed array size should be preserved");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_fixed_array_local_annotation_with_preprocessor") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    Preprocessor* preprocessor = preprocessor_create(arena);
    const char* source =
        "func demo() {\n"
        "    let values: [int; 3] = [1, 2, 3]\n"
        "}\n";
    LLStarParser* parser =
        llstar_parser_create_with_preprocessor(source, arena, preprocessor);
    REQUIRE_MESSAGE(parser != nullptr, "Parser with preprocessor should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Fixed local array annotation should parse with preprocessor");
    ASTDecl const* decl = program->declarations[0];
    ASTStmt const* stmt = decl->as.func.body->as.block.statements[0];
    ASTVarDecl const* var = &stmt->as.decl_stmt.decl->as.var;
    REQUIRE_MESSAGE(var->type_expr != nullptr,
                    "Preprocessor parser path should preserve structured type AST");
    REQUIRE_MESSAGE(var->type_expr->kind == AST_TYPE_ARRAY,
                    "Preprocessor parser path should preserve array type");
    REQUIRE_MESSAGE(var->type_expr->as.array.size == 3,
                    "Preprocessor parser path should preserve fixed array size");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_declaration_state_does_not_leak_from_prediction") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo(value: int) {\n"
        "    mut text = \"ok\";\n"
        "    mut count = 0;\n"
        "    count = count + 1;\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Predicted declarations should parse without state leakage");

    ASTStmt const* body = program->declarations[0]->as.func.body;
    REQUIRE_MESSAGE((body != nullptr && body->type == STMT_BLOCK), "Function body should be a block");
    REQUIRE_MESSAGE(body->as.block.count == 3, "All local declarations and assignment should remain");
    ASTDecl const* text_decl = body->as.block.statements[0]->as.decl_stmt.decl;
    ASTDecl const* count_decl = body->as.block.statements[1]->as.decl_stmt.decl;
    REQUIRE_MESSAGE((text_decl->as.var.is_mutable && count_decl->as.var.is_mutable),
                    "mut modifiers should survive LL(*) prediction");
    REQUIRE_MESSAGE((text_decl->as.var.type_expr == nullptr && count_decl->as.var.type_expr == nullptr),
                    "Unannotated declarations must not inherit a parameter type");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_function_type_contract") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "type Callback = fn(name: string, rest: any...) -> int?;\n"
        "type Factory = func(fn(int) -> int) -> [int; 2]?;\n"
        "type NullableParameter = func(Value?) -> void;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Function type aliases should parse without errors");

    ASTTypeExpr const* callback = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE_MESSAGE(callback->kind == AST_TYPE_FUNCTION, "fn alias should produce function type");
    REQUIRE_MESSAGE(callback->as.function.param_count == 2, "Named variadic parameters should be kept");
    REQUIRE_MESSAGE(callback->as.function.is_variadic, "Variadic function type should preserve its flag");
    REQUIRE_MESSAGE(callback->as.function.return_type->kind == AST_TYPE_NULLABLE,
                    "Nullable function return type should be preserved");

    ASTTypeExpr const* factory = program->declarations[1]->as.type_alias.aliased_type;
    REQUIRE_MESSAGE(factory->kind == AST_TYPE_FUNCTION, "Nested function type should be preserved");
    REQUIRE_MESSAGE(factory->as.function.param_types[0]->kind == AST_TYPE_FUNCTION,
                    "Nested callback parameter should be a function type");
    ASTTypeExpr const* result = factory->as.function.return_type;
    REQUIRE_MESSAGE(result->kind == AST_TYPE_NULLABLE, "Nullable array return should be preserved");
    REQUIRE_MESSAGE(result->as.nullable.inner->kind == AST_TYPE_ARRAY,
                    "Nullable array return should retain its array node");
    REQUIRE_MESSAGE(result->as.nullable.inner->as.array.size == 2,
                    "Nested fixed array return should retain its size");
    ASTTypeExpr const* nullable_parameter = program->declarations[2]->as.type_alias.aliased_type;
    REQUIRE_MESSAGE(nullable_parameter->kind == AST_TYPE_FUNCTION,
                    "Nullable function parameter alias should retain its function type");
    REQUIRE_MESSAGE(nullable_parameter->as.function.param_count == 1,
                    "Nullable function parameter should remain one parameter");
    ASTTypeExpr const* nullable_parameter_type = nullable_parameter->as.function.param_types[0];
    REQUIRE_MESSAGE(nullable_parameter_type->kind == AST_TYPE_NULLABLE,
                    "Nullable nominal function parameter should retain its nullable type");
    REQUIRE_MESSAGE(nullable_parameter_type->as.nullable.inner->kind == AST_TYPE_NAMED,
                    "Nullable function parameter should retain its nominal inner type");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_null_type_contract") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func mapNull(value: any) -> null { return null; }\n"
        "func reduceNull(left: null, right: null) -> null { return null; }\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Typed null function signatures should parse without errors");
    REQUIRE_MESSAGE(program->declarations[0]->as.func.return_type_expr->kind == AST_TYPE_PRIMITIVE,
                    "Null return type should be represented as a primitive type node");
    REQUIRE_MESSAGE(program->declarations[0]->as.func.return_type_expr->as.named.length == 4,
                    "Null return type should preserve its spelling");
    REQUIRE_MESSAGE(program->declarations[1]->as.func.params[0].type_expr->kind == AST_TYPE_PRIMITIVE,
                    "Null parameter type should be represented as a primitive type node");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_union_and_parenthesized_type_contract") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "type Scalar = int | string;\n"
        "type MaybeScalar = (int | string)?;\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Union and parenthesized types should parse without errors");

    ASTTypeExpr const* scalar = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE_MESSAGE(scalar != nullptr, "Union alias should have a type expression");
    REQUIRE_MESSAGE(scalar->kind == AST_TYPE_UNION, "Union alias should produce a union type");
    REQUIRE_MESSAGE(scalar->as.union_type.member_count == 2,
                    "Union alias should preserve both members");

    ASTTypeExpr const* maybe_scalar = program->declarations[1]->as.type_alias.aliased_type;
    REQUIRE_MESSAGE(maybe_scalar != nullptr, "Nullable union alias should have a type expression");
    REQUIRE_MESSAGE(maybe_scalar->kind == AST_TYPE_NULLABLE,
                    "Parenthesized union should remain inside nullable type");
    REQUIRE_MESSAGE(maybe_scalar->as.nullable.inner != nullptr,
                    "Nullable union should preserve its inner type");
    REQUIRE_MESSAGE(maybe_scalar->as.nullable.inner->kind == AST_TYPE_UNION,
                    "Nullable inner type should be a union");
    REQUIRE_MESSAGE(maybe_scalar->as.nullable.inner->as.union_type.member_count == 2,
                    "Nullable union should preserve both members");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_rejects_leading_null_union_alias") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("type MaybeInt = null | int;\n", arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    (void)llstar_parse_program(parser);
    REQUIRE_MESSAGE(llstar_has_errors(parser),
                    "Leading null union aliases must be rejected in favor of nullable T?");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_type_rule_entrypoint_preserves_composed_ast") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser =
        llstar_parser_create("(int | string)?\n", arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTTypeExpr const* type = (ASTTypeExpr*)llstar_parse_rule(parser, RULE_TYPE);
    REQUIRE_MESSAGE(type != nullptr, "RULE_TYPE should return a structured type AST");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "RULE_TYPE should parse without errors");
    REQUIRE_MESSAGE(type->kind == AST_TYPE_NULLABLE,
                    "RULE_TYPE should preserve the outer nullable node");
    REQUIRE_MESSAGE(type->as.nullable.inner != nullptr,
                    "RULE_TYPE should preserve the nullable inner node");
    REQUIRE_MESSAGE(type->as.nullable.inner->kind == AST_TYPE_UNION,
                    "RULE_TYPE should preserve the inner union node");
    REQUIRE_MESSAGE(type->as.nullable.inner->as.union_type.member_count == 2,
                    "RULE_TYPE should preserve all union members");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_match_expression_initializer") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func main() {\n"
        "    let values = [7, 11];\n"
        "    let sum = match values {\n"
        "        (left, right) => left + right,\n"
        "        (single) => single,\n"
        "        _ => 0\n"
        "    };\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTNode const* program = llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Match expression initializer should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Match expression initializer should not report errors");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_pattern_rule_entrypoints_preserve_ast") {
    {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create("1..=3", arena);
        ASTPattern const* pattern = (ASTPattern*)llstar_parse_rule(parser, RULE_PATTERN);
        REQUIRE_MESSAGE(pattern != nullptr, "Inclusive range pattern should parse");
        REQUIRE_MESSAGE(pattern->kind == PATTERN_RANGE, "Range pattern should keep its AST kind");
        REQUIRE_MESSAGE(pattern->as.range.inclusive, "Range pattern should preserve '..='");
        REQUIRE_MESSAGE(pattern->as.range.start->as.integer_lit.value == 1,
                        "Range start should be preserved");
        REQUIRE_MESSAGE(pattern->as.range.end->as.integer_lit.value == 3,
                        "Range end should be preserved");
        REQUIRE_MESSAGE(llstar_current_token(parser)->type == TOKEN_EOF,
                        "Range rule should consume the complete pattern");
        arena_destroy(arena);
    }

    {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create("1 | 2 | 3", arena);
        ASTPattern const* pattern = (ASTPattern*)llstar_parse_rule(parser, RULE_OR_PATTERN);
        REQUIRE_MESSAGE(pattern != nullptr, "OR pattern should parse");
        REQUIRE_MESSAGE(pattern->kind == PATTERN_OR, "OR pattern should keep its AST kind");
        REQUIRE_MESSAGE(pattern->as.or_pattern.pattern_count == 3,
                        "OR pattern should preserve every alternative");
        REQUIRE_MESSAGE(llstar_current_token(parser)->type == TOKEN_EOF,
                        "OR rule should consume the complete pattern");
        arena_destroy(arena);
    }

    {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create("[head, ...rest]", arena);
        ASTPattern const* pattern = (ASTPattern*)llstar_parse_rule(parser, RULE_ARRAY_PATTERN);
        REQUIRE_MESSAGE(pattern != nullptr, "Array rest pattern should parse");
        REQUIRE_MESSAGE(pattern->kind == PATTERN_ARRAY, "Array rest should remain an array pattern");
        REQUIRE_MESSAGE(pattern->as.array.element_count == 1,
                        "Array rest pattern should preserve prefix elements");
        REQUIRE_MESSAGE(pattern->as.array.rest != nullptr,
                        "Array rest pattern should preserve the rest binding");
        REQUIRE_MESSAGE(pattern->as.array.rest->kind == PATTERN_IDENTIFIER,
                        "Array rest should be an identifier binding");
        REQUIRE_MESSAGE(llstar_current_token(parser)->type == TOKEN_EOF,
                        "Array rule should consume the complete pattern");
        arena_destroy(arena);
    }

    {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create("Point{x, y: 2}", arena);
        ASTPattern const* pattern = (ASTPattern*)llstar_parse_rule(parser, RULE_STRUCT_PATTERN);
        REQUIRE_MESSAGE(pattern != nullptr, "Struct pattern should parse");
        REQUIRE_MESSAGE(pattern->kind == PATTERN_STRUCT, "Struct pattern should keep its AST kind");
        REQUIRE_MESSAGE(pattern->as.struct_pattern.field_count == 2,
                        "Struct pattern should preserve all fields");
        REQUIRE_MESSAGE(pattern->as.struct_pattern.fields[0].pattern == nullptr,
                        "Struct shorthand should remain shorthand");
        REQUIRE_MESSAGE(pattern->as.struct_pattern.fields[1].pattern != nullptr,
                        "Explicit struct field pattern should be preserved");
        REQUIRE_MESSAGE(pattern->as.struct_pattern.fields[1].pattern->kind == PATTERN_LITERAL,
                        "Explicit struct field should preserve its literal pattern");
        REQUIRE_MESSAGE(llstar_current_token(parser)->type == TOKEN_EOF,
                        "Struct rule should consume the complete pattern");
        arena_destroy(arena);
    }

    {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create("Result::Pair(left, right)", arena);
        ASTPattern const* pattern = (ASTPattern*)llstar_parse_rule(parser, RULE_ENUM_PATTERN);
        REQUIRE_MESSAGE(pattern != nullptr, "Enum payload pattern should parse");
        REQUIRE_MESSAGE(pattern->kind == PATTERN_VARIANT, "Enum payload should remain a variant pattern");
        REQUIRE_MESSAGE(pattern->as.variant.inner != nullptr,
                        "Enum payload should preserve its inner pattern");
        REQUIRE_MESSAGE(pattern->as.variant.inner->kind == PATTERN_TUPLE,
                        "Multiple enum payload fields should use a tuple pattern");
        REQUIRE_MESSAGE(pattern->as.variant.inner->as.array.element_count == 2,
                        "Enum tuple payload should preserve every field");
        REQUIRE_MESSAGE(llstar_current_token(parser)->type == TOKEN_EOF,
                        "Enum rule should consume the complete pattern");
        arena_destroy(arena);
    }

    {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser =
            llstar_parser_create("Result::Record { code, message: \"ok\" }", arena);
        ASTPattern const* pattern = (ASTPattern*)llstar_parse_rule(parser, RULE_ENUM_PATTERN);
        REQUIRE_MESSAGE(pattern != nullptr, "Enum struct payload pattern should parse");
        REQUIRE_MESSAGE(pattern->kind == PATTERN_VARIANT,
                        "Enum struct payload should preserve its outer variant tag");
        REQUIRE_MESSAGE(pattern->as.variant.inner != nullptr,
                        "Enum struct payload should preserve its inner pattern");
        REQUIRE_MESSAGE(pattern->as.variant.inner->kind == PATTERN_STRUCT,
                        "Enum struct payload should use a nested struct pattern");
        REQUIRE_MESSAGE(pattern->as.variant.inner->as.struct_pattern.field_count == 2,
                        "Enum struct payload should preserve every field");
        REQUIRE_MESSAGE(llstar_current_token(parser)->type == TOKEN_EOF,
                        "Enum struct pattern should consume the complete input");
        arena_destroy(arena);
    }

}

TEST_CASE("test_llstar_parse_enum_payload_declaration") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "enum Result<T> {\n"
        "    None,\n"
        "    Value(T),\n"
        "    Pair(int, string),\n"
        "    Record { code: int, message: string }\n"
        "}\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Payload enum declaration should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Payload enum declaration should not report errors");
    REQUIRE_MESSAGE(program->decl_count == 1, "Program should contain one enum declaration");
    ASTDecl const* decl = program->declarations[0];
    REQUIRE_MESSAGE(decl->type == DECL_ENUM, "Declaration should remain an enum");
    REQUIRE_MESSAGE(decl->as.enum_decl.type_param_count == 1,
                    "Generic enum parameter should be preserved");
    REQUIRE_MESSAGE(decl->as.enum_decl.variant_count == 4, "Every enum variant should be preserved");
    REQUIRE_MESSAGE(decl->as.enum_decl.variants[1].tuple_type_count == 1,
                    "Single tuple payload type should be preserved");
    REQUIRE_MESSAGE(decl->as.enum_decl.variants[2].tuple_type_count == 2,
                    "Multiple tuple payload types should be preserved");
    REQUIRE_MESSAGE(decl->as.enum_decl.variants[3].is_struct_variant,
                    "Struct payload kind should be preserved");
    REQUIRE_MESSAGE(decl->as.enum_decl.variants[3].field_count == 2,
                    "Struct payload fields should be preserved");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_generic_function_declaration") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func choose<T: Comparable + Printable = int, U = string>("
        "value: T, fallback: U) -> T { return value; }\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Generic function declaration should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Generic function declaration should not report LL(*) errors");
    REQUIRE_MESSAGE(program->decl_count == 1, "Program should contain one function declaration");

    ASTDecl const* decl = program->declarations[0];
    REQUIRE_MESSAGE((decl != nullptr && decl->type == DECL_FUNCTION),
                    "Generic declaration should remain a function");
    REQUIRE_MESSAGE(decl->as.func.type_param_count == 2,
                    "Generic function should preserve both type parameters");

    ASTTypeParam const* first = &decl->as.func.type_params[0];
    REQUIRE_MESSAGE((first->name_length == 1 && strncmp(first->name, "T", 1) == 0),
                    "First type parameter name should be T");
    REQUIRE_MESSAGE((first->constraint != nullptr && first->constraint->kind == AST_TYPE_UNION),
                    "Multiple generic constraints should remain a structured type composition");
    REQUIRE_MESSAGE(first->constraint->as.union_type.member_count == 2,
                    "Both generic constraints should be preserved");
    REQUIRE_MESSAGE((first->default_type != nullptr && first->default_type->kind == AST_TYPE_NAMED),
                    "First type parameter should preserve its default type");
    REQUIRE_MESSAGE((first->default_type->as.named.length == 3 &&
               strncmp(first->default_type->as.named.name, "int", 3) == 0),
                    "First generic default should be int");

    ASTTypeParam const* second = &decl->as.func.type_params[1];
    REQUIRE_MESSAGE((second->name_length == 1 && strncmp(second->name, "U", 1) == 0),
                    "Second type parameter name should be U");
    REQUIRE_MESSAGE(second->constraint == nullptr,
                    "Unconstrained generic parameter should not gain a synthetic constraint");
    REQUIRE_MESSAGE((second->default_type != nullptr && second->default_type->kind == AST_TYPE_NAMED),
                    "Second type parameter should preserve its default type");
    REQUIRE_MESSAGE((second->default_type->as.named.length == 6 &&
               strncmp(second->default_type->as.named.name, "string", 6) == 0),
                    "Second generic default should be string");

    REQUIRE_MESSAGE((decl->as.func.return_type_expr != nullptr &&
               decl->as.func.return_type_expr->kind == AST_TYPE_GENERIC_PARAM),
                    "Generic function return type should retain generic parameter identity");
    REQUIRE_MESSAGE((decl->as.func.return_type_expr->as.named.length == 1 &&
               strncmp(decl->as.func.return_type_expr->as.named.name, "T", 1) == 0),
                    "Generic function return type should reference T");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_rejects_invalid_pattern_forms") {
    const char* invalid_patterns[] = {
        "value..3",
        "1 |",
        "[...rest, tail]",
        "Result::Pair(left,",
        "Result::Record { code: }",
    };
    for (const char* source : invalid_patterns) {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);
        ASTPattern const* pattern = (ASTPattern*)llstar_parse_rule(parser, RULE_PATTERN);
        REQUIRE_MESSAGE((pattern == nullptr || llstar_has_errors(parser)),
                        "Invalid pattern form must be rejected with a parser error");
        arena_destroy(arena);
    }
}

TEST_CASE("test_llstar_function_type_rule_entrypoint_preserves_signature") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(
        "fn(name: string, rest: any...) -> int?\n", arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTTypeExpr const* type = (ASTTypeExpr*)llstar_parse_rule(parser, RULE_FUNC_TYPE);
    REQUIRE_MESSAGE(type != nullptr, "RULE_FUNC_TYPE should return a structured type AST");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "RULE_FUNC_TYPE should parse without errors");
    REQUIRE_MESSAGE(type->kind == AST_TYPE_FUNCTION,
                    "RULE_FUNC_TYPE should preserve the function type node");
    REQUIRE_MESSAGE(type->as.function.param_count == 2,
                    "RULE_FUNC_TYPE should preserve named and variadic parameters");
    REQUIRE_MESSAGE(type->as.function.is_variadic,
                    "RULE_FUNC_TYPE should preserve variadic state");
    REQUIRE_MESSAGE(type->as.function.return_type != nullptr,
                    "RULE_FUNC_TYPE should preserve the return type");
    REQUIRE_MESSAGE(type->as.function.return_type->kind == AST_TYPE_NULLABLE,
                    "RULE_FUNC_TYPE should preserve nullable return type");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_reference_type_contract") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("type Ref = &int;\n", arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Reference type should parse without errors");
    ASTTypeExpr const* type = program->declarations[0]->as.type_alias.aliased_type;
    REQUIRE_MESSAGE(type->kind == AST_TYPE_REFERENCE,
                    "Reference type should not be lowered to its pointee");
    REQUIRE_MESSAGE(type->as.pointer.pointee->kind == AST_TYPE_NAMED,
                    "Reference pointee should remain a type expression");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_block_wraps_local_decls_as_stmt_decls") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "export func stdlibNativeBundleAnchor() {\n"
        "    let app = 1;\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Program should be error-free");
    REQUIRE_MESSAGE(program->decl_count == 1, "Program should contain one export declaration");

    ASTDecl const* export_decl_wrapper = program->declarations[0];
    REQUIRE_MESSAGE(export_decl_wrapper->type == DECL_EXPORT, "Top-level decl should be export");

    ASTDecl const* inner_decl = export_decl_wrapper->as.export_decl->as.decl.declaration;
    REQUIRE_MESSAGE(inner_decl != nullptr, "Export should wrap a declaration");
    REQUIRE_MESSAGE(inner_decl->type == DECL_FUNCTION, "Inner declaration should be a function");
    REQUIRE_MESSAGE(inner_decl->as.func.body != nullptr, "Function body should exist");
    REQUIRE_MESSAGE(inner_decl->as.func.body->type == STMT_BLOCK, "Function body should be a block");
    REQUIRE_MESSAGE(inner_decl->as.func.body->as.block.count == 1, "Block should contain one statement");
    REQUIRE_MESSAGE(inner_decl->as.func.body->as.block.statements[0] != nullptr,
                    "Block statement should not be null");
    REQUIRE_MESSAGE(inner_decl->as.func.body->as.block.statements[0]->type == STMT_DECL,
                    "Local let declaration should be wrapped as STMT_DECL");
    REQUIRE_MESSAGE(inner_decl->as.func.body->as.block.statements[0]->as.decl_stmt.decl != nullptr,
                    "Wrapped declaration should exist");
    REQUIRE_MESSAGE(inner_decl->as.func.body->as.block.statements[0]->as.decl_stmt.decl->type ==
               DECL_VARIABLE,
                    "Wrapped declaration should be a variable declaration");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_export_function_keeps_call_initializer") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "export func stdlibNativeBundleAnchor() {\n"
        "    let app = createApp();\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Program should be error-free");

    ASTDecl const* fn_decl = program->declarations[0]->as.export_decl->as.decl.declaration;
    REQUIRE_MESSAGE(fn_decl != nullptr, "Function declaration should exist");
    REQUIRE_MESSAGE(fn_decl->type == DECL_FUNCTION, "Export inner declaration should be a function");
    REQUIRE_MESSAGE(fn_decl->as.func.body != nullptr, "Function body should exist");
    REQUIRE_MESSAGE(fn_decl->as.func.body->as.block.count == 1, "Function body should contain one stmt");

    ASTStmt const* stmt = fn_decl->as.func.body->as.block.statements[0];
    REQUIRE_MESSAGE(stmt != nullptr, "Local declaration statement should exist");
    REQUIRE_MESSAGE(stmt->type == STMT_DECL, "Local let should be wrapped as STMT_DECL");
    REQUIRE_MESSAGE(stmt->as.decl_stmt.decl != nullptr, "Wrapped declaration should exist");
    REQUIRE_MESSAGE(stmt->as.decl_stmt.decl->type == DECL_VARIABLE,
                    "Wrapped declaration should be a variable");
    REQUIRE_MESSAGE(stmt->as.decl_stmt.decl->as.var.initializer != nullptr,
                    "Variable initializer should exist");
    REQUIRE_MESSAGE(stmt->as.decl_stmt.decl->as.var.initializer->type == EXPR_CALL,
                    "Initializer should be parsed as a call expression");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_array_literal_in_function_body") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func collect() {\n"
        "    let records = [];\n"
        "    return records;\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Program with empty array literal should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Empty array literal in function body should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_object_literal") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo() {\n"
        "    let name = \"vj\"\n"
        "    let payload = { name, items: [1, 2], nested: { ok: true } }\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Object literal should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Object literal should not raise LL(*) errors");
    ASTStmt const* statement = program->declarations[0]->as.func.body->as.block.statements[1];
    ASTExpr const* object = statement->as.decl_stmt.decl->as.var.initializer;
    REQUIRE_MESSAGE((object != nullptr && object->type == EXPR_OBJECT),
                    "Initializer should be an object AST");
    REQUIRE_MESSAGE(object->as.object_lit.field_count == 3, "Object should preserve all fields");
    REQUIRE_MESSAGE(object->as.object_lit.fields[0].value->type == EXPR_IDENTIFIER,
                    "Object shorthand should preserve its identifier value");
    REQUIRE_MESSAGE(object->as.object_lit.fields[1].value->type == EXPR_ARRAY,
                    "Object array field should preserve array AST");
    REQUIRE_MESSAGE(object->as.object_lit.fields[2].value->type == EXPR_OBJECT,
                    "Nested object should preserve object AST");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_tuple_literal") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo() {\n"
        "    let grouped = (1);\n"
        "    let one = (1,);\n"
        "    let pair = (1, \"vj\",);\n"
        "    let nested = (pair, (true, false));\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Tuple literal program should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Tuple literals should not raise LL(*) errors");

    ASTStmt* const* statements = program->declarations[0]->as.func.body->as.block.statements;
    ASTExpr const* grouped = statements[0]->as.decl_stmt.decl->as.var.initializer;
    ASTExpr const* one = statements[1]->as.decl_stmt.decl->as.var.initializer;
    ASTExpr const* pair = statements[2]->as.decl_stmt.decl->as.var.initializer;
    ASTExpr const* nested = statements[3]->as.decl_stmt.decl->as.var.initializer;
    REQUIRE_MESSAGE(grouped->type == EXPR_GROUPING, "A single expression remains grouping");
    REQUIRE_MESSAGE((one->type == EXPR_TUPLE && one->as.array.count == 1),
                    "A trailing comma creates a one-element tuple");
    REQUIRE_MESSAGE((pair->type == EXPR_TUPLE && pair->as.array.count == 2),
                    "Tuple preserves element count and trailing comma");
    REQUIRE_MESSAGE((nested->type == EXPR_TUPLE && nested->as.array.elements[1]->type == EXPR_TUPLE),
                    "Nested tuple preserves tuple nodes");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_array_destructuring_assignment") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "[a, _, c] = values;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTExpr const* expr = (ASTExpr*)llstar_parse_expression(parser);
    REQUIRE_MESSAGE(expr != nullptr, "Array destructuring assignment should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Array destructuring assignment should not raise LL(*) errors");
    REQUIRE_MESSAGE(expr->type == EXPR_DESTRUCT_ASSIGN,
                    "Array destructuring assignment should produce dedicated AST");
    REQUIRE_MESSAGE(expr->as.destruct_assign.pattern != nullptr, "Destructuring pattern should exist");
    REQUIRE_MESSAGE(expr->as.destruct_assign.pattern->kind == PATTERN_ARRAY,
                    "Pattern should be an array pattern");
    REQUIRE_MESSAGE(expr->as.destruct_assign.pattern->as.array.element_count == 3,
                    "Pattern should contain three elements");
    REQUIRE_MESSAGE(expr->as.destruct_assign.pattern->as.array.elements[1]->kind == PATTERN_WILDCARD,
                    "Underscore target should be marked as skipped");
    REQUIRE_MESSAGE(expr->as.destruct_assign.value != nullptr, "Assignment value should exist");
    REQUIRE_MESSAGE(expr->as.destruct_assign.value->type == EXPR_IDENTIFIER,
                    "Assignment value should be an identifier");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_nested_array_destructuring_assignment") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "[first, [inner, _], ...rest] = values;";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTExpr const* expr = (ASTExpr*)llstar_parse_expression(parser);
    REQUIRE_MESSAGE(expr != nullptr, "Nested array destructuring assignment should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Nested array pattern should not raise LL(*) errors");
    REQUIRE_MESSAGE(expr->type == EXPR_DESTRUCT_ASSIGN,
                    "Nested assignment should produce dedicated AST");

    ASTPattern const* pattern = expr->as.destruct_assign.pattern;
    REQUIRE_MESSAGE((pattern != nullptr && pattern->kind == PATTERN_ARRAY &&
               pattern->as.array.element_count == 2 && pattern->as.array.rest),
                    "Nested pattern should contain three elements");
    REQUIRE_MESSAGE(pattern->as.array.elements[1]->kind == PATTERN_ARRAY,
                    "Nested array pattern should be preserved");
    REQUIRE_MESSAGE(pattern->as.array.elements[1]->as.array.element_count == 2,
                    "Nested array pattern should contain two elements");
    REQUIRE_MESSAGE(pattern->as.array.elements[1]->as.array.elements[1]->kind == PATTERN_WILDCARD,
                    "Nested underscore target should be marked as skipped");
    REQUIRE_MESSAGE(pattern->as.array.rest->kind == PATTERN_IDENTIFIER,
                    "Final pattern element should be rest");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_tuple_and_struct_destructuring_assignments") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "struct Point { x: int } "
        "func f(pair: any, point: Point) { "
        "let Point { named } = point; ([first, ...tail], right) = pair; "
        "{ x: { y: vertical }, .. } = point; }";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Tuple and struct destructuring assignments should parse");

    ASTStmt* const* statements = program->declarations[1]->as.func.body->as.block.statements;
    ASTDecl const* named = statements[0]->as.decl_stmt.decl;
    ASTExpr const* tuple = statements[1]->as.expression.expr;
    ASTExpr const* structure = statements[2]->as.expression.expr;
    REQUIRE_MESSAGE((named->type == DECL_DESTRUCTURE &&
               named->as.destruct.pattern->kind == PATTERN_STRUCT &&
               named->as.destruct.pattern->as.struct_pattern.type_name_length == 5),
                    "Named struct declarations should use a canonical struct pattern");
    REQUIRE_MESSAGE((tuple->type == EXPR_DESTRUCT_ASSIGN &&
               tuple->as.destruct_assign.pattern->kind == PATTERN_TUPLE),
                    "Tuple target should use a canonical tuple pattern");
    REQUIRE_MESSAGE((tuple->as.destruct_assign.pattern->as.array.elements[0]->kind == PATTERN_ARRAY &&
               tuple->as.destruct_assign.pattern->as.array.elements[0]
                       ->as.array.rest->kind == PATTERN_IDENTIFIER),
                    "Tuple target should preserve nested array rest patterns");
    REQUIRE_MESSAGE((structure->type == EXPR_DESTRUCT_ASSIGN &&
               structure->as.destruct_assign.pattern->kind == PATTERN_STRUCT),
                    "Struct target should use a canonical struct pattern");
    REQUIRE_MESSAGE(structure->as.destruct_assign.pattern->as.struct_pattern.field_count == 1,
                    "Struct target should preserve its explicit field");
    REQUIRE_MESSAGE((structure->as.destruct_assign.pattern->as.struct_pattern.fields[0]
                       .pattern->kind == PATTERN_STRUCT &&
               structure->as.destruct_assign.pattern->as.struct_pattern.rest != nullptr),
                    "Struct target should preserve nested fields and wildcard rest");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_preserves_mut_modifier_after_initializer") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "func main() { mut values = [1, 2, 3]; }";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Mutable declaration with an initializer should parse");

    ASTDecl const* function = program->declarations[0];
    REQUIRE_MESSAGE(function->type == DECL_FUNCTION, "Top-level declaration should be a function");
    ASTStmt const* statement = function->as.func.body->as.block.statements[0];
    REQUIRE_MESSAGE(statement->type == STMT_DECL, "Function body statement should be a declaration");
    REQUIRE_MESSAGE(statement->as.decl_stmt.decl->type == DECL_VARIABLE,
                    "Function body declaration should be a variable");
    REQUIRE_MESSAGE(statement->as.decl_stmt.decl->as.var.is_mutable,
                    "Mutable modifier must survive parsing the full initializer");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_accepts_let_mut_declaration") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "func main() { let mut values = [1, 2, 3]; }";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "let mut declaration should parse in LL(*)");

    ASTStmt const* statement = program->declarations[0]->as.func.body->as.block.statements[0];
    REQUIRE_MESSAGE(statement->type == STMT_DECL, "Function body statement should be a declaration");
    REQUIRE_MESSAGE(statement->as.decl_stmt.decl->as.var.is_mutable,
                    "let mut declaration should produce a mutable variable");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_export_func_returning_empty_array") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "export func mountedRouters(app: App) -> [MountedRouterInfo] {\n"
        "    return [];\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Exported function returning empty array should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Exported function returning empty array should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_while_statement_with_identifier_condition") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func loop(count: int) {\n"
        "    let i = 0;\n"
        "    while i < count {\n"
        "        i = i + 1;\n"
        "    }\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "While statement with identifier condition should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "While statement with identifier condition should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_if_statement_with_identifier_condition") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func check(ok: bool) {\n"
        "    if ok {\n"
        "        return;\n"
        "    }\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "If statement with identifier condition should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "If statement with identifier condition should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_return_without_semicolon") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "export func parse(json: string) -> string {\n"
        "    return _json_parse(json)\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Return without semicolon should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Return without semicolon should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_export_const_without_semicolon") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "export const PI: float = 3.14159\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Export const without semicolon should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Export const without semicolon should not raise LL(*) errors");
    REQUIRE_MESSAGE(program->decl_count == 1, "Export const should produce one declaration");
    ASTDecl const* exported = program->declarations[0];
    REQUIRE_MESSAGE(exported->type == DECL_EXPORT, "Declaration should retain export wrapper");
    ASTDecl const* constant = exported->as.export_decl->as.decl.declaration;
    REQUIRE_MESSAGE((constant != nullptr && constant->type == DECL_VARIABLE),
                    "Export const should contain a variable declaration");
    REQUIRE_MESSAGE(constant->as.var.binding_kind == ASTBindingKind::AST_BINDING_CONST,
                    "Const binding kind must survive LL(*) parsing");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_export_func_named_get") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "export func get(obj: string, path: string) -> string {\n"
        "    return obj\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Exported function named soft keyword should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Exported function named soft keyword should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_let_without_semicolon") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo() -> string {\n"
        "    let current = \"x\"\n"
        "    return current\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Let without semicolon should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Let without semicolon should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_asi_else_after_newline") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo(enabled: bool) -> int {\n"
        "    if enabled {\n"
        "        return 1\n"
        "    }\n"
        "    else {\n"
        "        return 0\n"
        "    }\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Else on the following line should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "ASI before else should not create an error");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_asi_catch_finally_after_newline") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo() {\n"
        "    try {\n"
        "        throw 1\n"
        "    }\n"
        "    catch (err: Error) {\n"
        "        println(err)\n"
        "    }\n"
        "    finally {\n"
        "        println(0)\n"
        "    }\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "try/catch/finally should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "ASI around catch/finally should not create an error");
    REQUIRE_MESSAGE(program->decl_count == 1, "Program should contain one function");
    ASTStmt const* body = program->declarations[0]->as.func.body;
    REQUIRE_MESSAGE((body != nullptr && body->as.block.count == 1),
                    "Function should contain one try statement");
    ASTStmt const* try_stmt = body->as.block.statements[0];
    REQUIRE_MESSAGE(try_stmt->type == STMT_TRY, "Statement should be a try statement");
    REQUIRE_MESSAGE(try_stmt->as.try_catch.catch_count == 1, "Try should contain one catch clause");
    REQUIRE_MESSAGE(try_stmt->as.try_catch.finally_body != nullptr, "Try should contain finally body");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_asi_continuation_and_multiline_array") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo(obj: any, index: int) -> any {\n"
        "    let values = [\n"
        "        1,\n"
        "        2,\n"
        "        3\n"
        "    ]\n"
        "    let value = obj\n"
        "        .items\n"
        "        [index]\n"
        "    return values[0] + value\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Multiline array and member/index continuation should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Continuation newlines should not create an error");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_lambda_block_body") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo() -> int {\n"
        "    let f = (req, res, next) => {\n"
        "        next();\n"
        "    };\n"
        "    return 1;\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Lambda block body should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Lambda block body should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_rejects_legacy_lambda_arrow") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let f = () -> 42;\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Recovery should return a partial program AST");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Legacy -> lambda syntax must be rejected");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_rejects_postfix_array_type") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source = "let xs: int[] = [];\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    (void)program;
    Token const* trailing = llstar_current_token(parser);
    REQUIRE_MESSAGE(((program == nullptr) || llstar_has_errors(parser) ||
               (trailing && trailing->type != TOKEN_EOF)),
                    "Postfix T[] array syntax must be rejected");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_rejects_prefix_array_type") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("let xs: []int = [];\n", arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program == nullptr || llstar_has_errors(parser)),
                    "Prefix []T array syntax must be rejected");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_multiline_call_arguments") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo(entry: any) -> any {\n"
        "    let value = middlewareEntryValue(\n"
        "        entry.name,\n"
        "        entry.path,\n"
        "        entry.handlerName\n"
        "    );\n"
        "    return value;\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Multiline call arguments should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser), "Multiline call arguments should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_multiline_function_declaration") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "struct ParsedTemplate {}\n"
        "func templateRenderWithLayout(\n"
        "    layoutTemplate: ParsedTemplate,\n"
        "    contentTemplate: ParsedTemplate,\n"
        "    data: any\n"
        ") -> string {\n"
        "    return \"\";\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Multiline function declaration should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Multiline function declaration should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_multiline_export_function_declaration") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "struct ParsedTemplate {}\n"
        "export func templateRenderWithLayout(\n"
        "    layoutTemplate: ParsedTemplate,\n"
        "    contentTemplate: ParsedTemplate,\n"
        "    data: any\n"
        ") -> string {\n"
        "    return \"\";\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Multiline export function declaration should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Multiline export function declaration should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_multiline_logical_or_continuation") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func demo(app: any) -> bool {\n"
        "    let hasDefaultHeaders = app.enableCors\n"
        "        || json.hasObjectField(app.settings, \"cors_headers\")\n"
        "        || json.hasObjectField(app.settings, \"security_headers\");\n"
        "    return hasDefaultHeaders;\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Multiline logical-or continuation should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Multiline logical-or continuation should not raise LL(*) errors");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_parse_nested_function_type_parameter") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func callRouteErrorMiddlewareHandler(\n"
        "    handler: func(Request, Response, func(HttpError) -> void) -> void,\n"
        "    req: Request,\n"
        "    res: Response,\n"
        "    nextErrorFn: func(HttpError) -> void\n"
        ") -> bool {\n"
        "    return true;\n"
        "}\n";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE(program != nullptr, "Nested function type parameter program should parse");
    REQUIRE_MESSAGE(!llstar_has_errors(parser),
                    "Nested function type parameter program should not raise LL(*) errors");
    REQUIRE_MESSAGE(program->decl_count == 1, "Program should contain one function declaration");

    ASTDecl const* decl = program->declarations[0];
    REQUIRE_MESSAGE(decl != nullptr, "Function declaration should exist");
    REQUIRE_MESSAGE(decl->type == DECL_FUNCTION, "Top-level declaration should be a function");
    REQUIRE_MESSAGE(decl->as.func.param_count == 4, "Function should keep all four parameters");

    ASTTypeExpr const* handler_type = decl->as.func.params[0].type_expr;
    REQUIRE_MESSAGE(handler_type != nullptr, "Handler parameter type should exist");
    REQUIRE_MESSAGE(handler_type->kind == AST_TYPE_FUNCTION,
                    "Handler parameter should be a function type");
    REQUIRE_MESSAGE(handler_type->as.function.param_count == 3,
                    "Outer handler function type should keep three parameters");

    ASTTypeExpr const* nested_next_type = handler_type->as.function.param_types[2];
    REQUIRE_MESSAGE(nested_next_type != nullptr, "Nested callback type should exist");
    REQUIRE_MESSAGE(nested_next_type->kind == AST_TYPE_FUNCTION,
                    "Third outer handler parameter should be a nested function type");
    REQUIRE_MESSAGE(nested_next_type->as.function.param_count == 1,
                    "Nested callback type should keep its HttpError parameter");

    ASTTypeExpr const* next_error_type = decl->as.func.params[3].type_expr;
    REQUIRE_MESSAGE(next_error_type != nullptr, "nextErrorFn type should exist");
    REQUIRE_MESSAGE(next_error_type->kind == AST_TYPE_FUNCTION, "nextErrorFn should be a function type");
    REQUIRE_MESSAGE(next_error_type->as.function.param_count == 1,
                    "nextErrorFn type should keep its HttpError parameter");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_generic_rule_payloads_preserve_children") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* params_parser = llstar_parser_create("<T: Comparable, U = int>", arena);
    ASTGenericParamList const* params =
        (ASTGenericParamList*)llstar_parse_rule(params_parser, RULE_GENERIC_PARAMS);
    REQUIRE_MESSAGE((params != nullptr && !llstar_has_errors(params_parser)),
                    "Generic parameter rule should parse constraints and defaults");
    REQUIRE_MESSAGE((params->kind == AST_GRAMMAR_GENERIC_PARAMS && params->count == 2),
                    "Generic parameter rule should return a typed two-item payload");
    REQUIRE_MESSAGE(params->params[0].constraint != nullptr,
                    "First generic parameter should preserve its constraint");
    REQUIRE_MESSAGE(params->params[1].default_type != nullptr,
                    "Second generic parameter should preserve its default type");

    LLStarParser* args_parser =
        llstar_parser_create("<string, List<int>>", arena);
    ASTGenericArgList const* args =
        (ASTGenericArgList*)llstar_parse_rule(args_parser, RULE_GENERIC_ARGS);
    REQUIRE_MESSAGE((args != nullptr && !llstar_has_errors(args_parser)),
                    "Generic argument rule should parse nested closing-angle boundaries");
    REQUIRE_MESSAGE((args->kind == AST_GRAMMAR_GENERIC_ARGS && args->count == 2),
                    "Generic argument rule should preserve both arguments");
    REQUIRE_MESSAGE(args->args[1]->kind == AST_TYPE_APPLIED,
                    "Nested generic argument should remain an applied type");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_generic_rule_payloads_split_newlines_and_reject_trailing_commas") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    LLStarParser* params_parser = llstar_parser_create(
        "<\n"
        "T: Comparable + Serializable,\n"
        "U = List<\n"
        "int\n"
        ">\n"
        ">\n",
        arena);
    ASTGenericParamList const* params =
        (ASTGenericParamList*)llstar_parse_rule(params_parser, RULE_GENERIC_PARAMS);
    REQUIRE_MESSAGE((params != nullptr && !llstar_has_errors(params_parser)),
                    "Split generic parameters should parse with constraints and nested defaults");
    REQUIRE_MESSAGE(params->count == 2, "Split generic parameters should preserve both parameters");
    REQUIRE_MESSAGE(params->params[0].constraint != nullptr,
                    "Split generic parameters should preserve the first constraint");
    REQUIRE_MESSAGE(params->params[1].default_type != nullptr,
                    "Split generic parameters should preserve the nested default type");
    REQUIRE_MESSAGE(params->params[1].default_type->kind == AST_TYPE_APPLIED,
                    "Split generic default should preserve applied type ownership");

    LLStarParser* args_parser = llstar_parser_create(
        "<\n"
        "List<\n"
        "int\n"
        ">,\n"
        "string\n"
        ">\n",
        arena);
    ASTGenericArgList const* args =
        (ASTGenericArgList*)llstar_parse_rule(args_parser, RULE_GENERIC_ARGS);
    REQUIRE_MESSAGE((args != nullptr && !llstar_has_errors(args_parser)),
                    "Split generic arguments should parse nested applied types");
    REQUIRE_MESSAGE(args->count == 2, "Split generic arguments should preserve both arguments");
    REQUIRE_MESSAGE(args->args[0]->kind == AST_TYPE_APPLIED,
                    "Split generic arguments should preserve the nested applied type");

    LLStarParser* invalid_params = llstar_parser_create("<T,>", arena);
    REQUIRE_MESSAGE(llstar_parse_rule(invalid_params, RULE_GENERIC_PARAMS) == nullptr,
                    "Generic parameter trailing comma should remain rejected");
    REQUIRE_MESSAGE(llstar_has_errors(invalid_params),
                    "Rejected generic parameter trailing comma should report an error");

    LLStarParser* invalid_args = llstar_parser_create("<int,>", arena);
    REQUIRE_MESSAGE(llstar_parse_rule(invalid_args, RULE_GENERIC_ARGS) == nullptr,
                    "Generic argument trailing comma should remain rejected");
    REQUIRE_MESSAGE(llstar_has_errors(invalid_args),
                    "Rejected generic argument trailing comma should report an error");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_generic_rule_payloads_match_applied_alias_ownership") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);

    LLStarParser* args_parser =
        llstar_parser_create("<Box<List<int>>, string>", arena);
    ASTGenericArgList const* args =
        (ASTGenericArgList*)llstar_parse_rule(args_parser, RULE_GENERIC_ARGS);
    REQUIRE_MESSAGE(args != nullptr, "Direct generic arguments should produce an owned payload");
    REQUIRE_MESSAGE(!llstar_has_errors(args_parser),
                    "Direct generic arguments should not report nested closer errors");
    REQUIRE_MESSAGE(args->count == 2,
                    "Direct generic arguments should preserve the complete argument list");
    REQUIRE_MESSAGE((args->args[0]->kind == AST_TYPE_APPLIED && args->args[0]->as.applied.arg_count == 1),
                    "Direct generic arguments should preserve the outer applied type");
    REQUIRE_MESSAGE(args->args[0]->as.applied.type_args[0]->kind == AST_TYPE_APPLIED,
                    "Direct generic arguments should preserve nested applied types");
    REQUIRE_MESSAGE(args->args[0]->as.applied.type_args[0]->as.applied.arg_count == 1,
                    "Nested applied type should preserve its own argument count");

    LLStarParser* alias_parser = llstar_parser_create(
        "type Alias<T: Comparable = int> = Box<List<T>>;", arena);
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(alias_parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(alias_parser) && program->decl_count == 1),
                    "Generic alias declaration should parse without losing its grammar payload");
    ASTDecl const* alias = program->declarations[0];
    REQUIRE_MESSAGE((alias->type == DECL_TYPE_ALIAS && alias->as.type_alias.type_param_count == 1),
                    "Alias declaration should own its generic parameter list");
    REQUIRE_MESSAGE((alias->as.type_alias.type_params[0].constraint != nullptr &&
               alias->as.type_alias.type_params[0].default_type != nullptr),
                    "Alias declaration should preserve constraint and default ownership");
    ASTTypeExpr const* applied = alias->as.type_alias.aliased_type;
    REQUIRE_MESSAGE((applied != nullptr && applied->kind == AST_TYPE_APPLIED && applied->as.applied.arg_count == 1),
                    "Alias declaration should own the outer applied type payload");
    REQUIRE_MESSAGE((applied->as.applied.type_args[0]->kind == AST_TYPE_APPLIED &&
               applied->as.applied.type_args[0]->as.applied.arg_count == 1),
                    "Alias declaration should own the nested applied type payload");
    REQUIRE_MESSAGE(applied->as.applied.type_args[0]->as.applied.type_args[0]->kind == AST_TYPE_GENERIC_PARAM,
                    "Nested applied alias argument should retain the generic parameter node");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_nested_generic_call_preserves_type_argument_ownership") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser =
        llstar_parser_create("make<Box<List<int>>, string>(value)", arena);
    ASTExpr const* call = (ASTExpr*)llstar_parse_rule(parser, RULE_EXPR);
    REQUIRE_MESSAGE((call != nullptr && !llstar_has_errors(parser)),
                    "Nested explicit generic call should parse without closer or ownership errors");
    REQUIRE_MESSAGE((call->type == EXPR_CALL && call->as.call.type_arg_count == 2),
                    "Explicit generic call should preserve both type arguments");
    REQUIRE_MESSAGE((call->as.call.type_args[0]->kind == AST_TYPE_APPLIED &&
               call->as.call.type_args[0]->as.applied.arg_count == 1),
                    "Generic call should preserve the outer applied type argument");
    REQUIRE_MESSAGE((call->as.call.type_args[0]->as.applied.type_args[0]->kind == AST_TYPE_APPLIED &&
               call->as.call.type_args[0]->as.applied.type_args[0]->as.applied.arg_count == 1),
                    "Generic call should preserve the nested applied type argument");
    REQUIRE_MESSAGE((call->as.call.arg_count == 1 && call->as.call.arguments[0]->type == EXPR_IDENTIFIER),
                    "Generic call should preserve its ordinary argument list after nested closers");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_generic_metadata_and_nested_scope_ownership") {
    Arena* arena = arena_create(static_cast<size_t>(16) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "struct Box<T: Comparable<T> = List<T>> { "
        "value: T; "
        "func map<U: Wrapper<U> = T>(value: U) -> T { return value; } "
        "} "
        "interface View<T: Comparable<T>> { readonly value: T; "
        "func get(value: T) -> T; } "
        "impl<T: Comparable<T>> Box<T> { "
        "func map<U: Wrapper<U> = T>(value: U) -> T { return value; } "
        "}";
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program != nullptr && !llstar_has_errors(parser)),
                    "Generic metadata and nested declaration scopes should parse");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Combined struct, interface, and impl declarations should remain distinct");

    ASTDecl const* box = program->declarations[0];
    REQUIRE_MESSAGE((box->type == DECL_STRUCT && box->as.struct_decl.type_param_count == 1),
                    "Generic struct should preserve its type parameter list");
    ASTTypeParam const* box_param = &box->as.struct_decl.type_params[0];
    REQUIRE_MESSAGE((box_param->constraint && box_param->constraint->kind == AST_TYPE_APPLIED),
                    "Struct generic constraint should remain an applied type");
    REQUIRE_MESSAGE(box_param->constraint->as.applied.type_args[0]->kind == AST_TYPE_GENERIC_PARAM,
                    "Struct constraint argument should bind to the owning T");
    REQUIRE_MESSAGE((box_param->default_type && box_param->default_type->kind == AST_TYPE_APPLIED),
                    "Struct generic default should remain an applied type");
    REQUIRE_MESSAGE(box_param->default_type->as.applied.type_args[0]->kind == AST_TYPE_GENERIC_PARAM,
                    "Struct default argument should bind to the owning T");
    REQUIRE_MESSAGE(box->as.struct_decl.fields[0].type_expr->kind == AST_TYPE_GENERIC_PARAM,
                    "Struct field should bind to the outer generic parameter");
    ASTDecl const* box_method = box->as.struct_decl.methods[0];
    REQUIRE_MESSAGE(box_method->as.func.type_param_count == 1,
                    "Struct method should preserve its own generic parameter list");
    REQUIRE_MESSAGE(box_method->as.func.type_params[0].constraint->as.applied.type_args[0]->kind ==
               AST_TYPE_GENERIC_PARAM,
                    "Nested method constraint should bind U in its local scope");
    REQUIRE_MESSAGE((box_method->as.func.type_params[0].default_type->kind == AST_TYPE_GENERIC_PARAM &&
               box_method->as.func.type_params[0].default_type->as.named.length == 1 &&
               box_method->as.func.type_params[0].default_type->as.named.name[0] == 'T'),
                    "Nested method default should bind the outer T without shadowing it");
    REQUIRE_MESSAGE((box_method->as.func.params[0].type_expr->kind == AST_TYPE_GENERIC_PARAM &&
               box_method->as.func.params[0].type_expr->as.named.name[0] == 'U'),
                    "Nested method parameter should bind its local U");
    REQUIRE_MESSAGE((box_method->as.func.return_type_expr->kind == AST_TYPE_GENERIC_PARAM &&
               box_method->as.func.return_type_expr->as.named.name[0] == 'T'),
                    "Nested method return should bind the outer T");

    ASTDecl const* view = program->declarations[1];
    REQUIRE_MESSAGE((view->type == DECL_INTERFACE && view->as.interface_decl.type_param_count == 1),
                    "Generic interface should preserve its type parameter list");
    REQUIRE_MESSAGE(view->as.interface_decl.type_params[0].constraint->as.applied.type_args[0]->kind ==
               AST_TYPE_GENERIC_PARAM,
                    "Interface constraint should bind its own generic parameter");
    REQUIRE_MESSAGE((view->as.interface_decl.fields[0].type->kind == AST_TYPE_GENERIC_PARAM &&
               view->as.interface_decl.methods[0].params[0].type_expr->kind ==
                   AST_TYPE_GENERIC_PARAM &&
               view->as.interface_decl.methods[0].return_type->kind == AST_TYPE_GENERIC_PARAM),
                    "Interface members should bind the enclosing generic parameter");

    ASTDecl const* impl = program->declarations[2];
    REQUIRE_MESSAGE((impl->type == DECL_IMPL && impl->as.impl.type_param_count == 1),
                    "Generic impl should preserve its type parameter list");
    REQUIRE_MESSAGE(impl->as.impl.target_type->as.applied.type_args[0]->kind == AST_TYPE_GENERIC_PARAM,
                    "Impl target should bind the enclosing generic parameter");
    ASTDecl const* impl_method = impl->as.impl.methods[0];
    REQUIRE_MESSAGE((impl_method->as.func.type_params[0].constraint->as.applied.type_args[0]->kind ==
               AST_TYPE_GENERIC_PARAM &&
               impl_method->as.func.type_params[0].default_type->kind ==
                   AST_TYPE_GENERIC_PARAM),
                    "Impl method should preserve local constraint and outer default ownership");
    REQUIRE_MESSAGE((impl_method->as.func.return_type_expr->kind == AST_TYPE_GENERIC_PARAM &&
               impl_method->as.func.return_type_expr->as.named.name[0] == 'T'),
                    "Impl method return should bind the outer generic parameter");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_qualified_name_rule_preserves_scope_chain") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("outer::inner::Value", arena);
    ASTExpr const* name = (ASTExpr*)llstar_parse_rule(parser, RULE_QUALIFIED_NAME);
    REQUIRE_MESSAGE((name && !llstar_has_errors(parser)),
                    "Qualified-name rule should parse a nested scope chain");
    REQUIRE_MESSAGE(name->type == EXPR_SCOPE_ACCESS,
                    "Qualified name should end in a scope-access expression");
    REQUIRE_MESSAGE((name->as.scope.object && name->as.scope.object->type == EXPR_SCOPE_ACCESS),
                    "Qualified name should preserve the intermediate scope segment");
    REQUIRE_MESSAGE((name->as.scope.object->as.scope.object &&
               name->as.scope.object->as.scope.object->type == EXPR_IDENTIFIER),
                    "Qualified name should preserve its root identifier");

    LLStarParser* invalid = llstar_parser_create("outer::", arena);
    REQUIRE_MESSAGE(llstar_parse_rule(invalid, RULE_QUALIFIED_NAME) == nullptr,
                    "Qualified-name rule should reject a missing final segment");
    REQUIRE_MESSAGE(llstar_has_errors(invalid),
                    "Malformed qualified names should report a parser error");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_enum_variant_rule_preserves_payloads") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);

    LLStarParser* unit_parser = llstar_parser_create("Unit,", arena);
    ASTEnumVariantPayload const* unit =
        (ASTEnumVariantPayload*)llstar_parse_rule(unit_parser, RULE_ENUM_VARIANT);
    REQUIRE_MESSAGE((unit && unit->kind == AST_GRAMMAR_ENUM_VARIANT &&
               !unit->variant.has_data && !llstar_has_errors(unit_parser)),
                    "Unit enum variant should produce a typed grammar payload");

    LLStarParser* tuple_parser =
        llstar_parser_create("Pair(int, List<string>),", arena);
    ASTEnumVariantPayload const* tuple =
        (ASTEnumVariantPayload*)llstar_parse_rule(tuple_parser, RULE_ENUM_VARIANT);
    REQUIRE_MESSAGE((tuple && tuple->variant.has_data && !tuple->variant.is_struct_variant &&
               tuple->variant.tuple_type_count == 2 && !llstar_has_errors(tuple_parser)),
                    "Tuple enum variant should preserve every payload type");
    REQUIRE_MESSAGE(tuple->variant.tuple_types[1]->kind == AST_TYPE_APPLIED,
                    "Tuple enum variant should preserve nested generic payload types");

    LLStarParser* struct_parser = llstar_parser_create(
        "Record { pub name: string, values: [int], },", arena);
    ASTEnumVariantPayload const* record =
        (ASTEnumVariantPayload*)llstar_parse_rule(struct_parser, RULE_ENUM_VARIANT);
    REQUIRE_MESSAGE((record && record->variant.is_struct_variant &&
               record->variant.field_count == 2 && !llstar_has_errors(struct_parser)),
                    "Struct enum variant should preserve every field");
    REQUIRE_MESSAGE(record->variant.fields[0].is_public,
                    "Struct enum variant should preserve field visibility");

    const char* malformed[] = {"Pair(int,", "Record { name int }"};
    for (const char* source : malformed) {
        LLStarParser* invalid = llstar_parser_create(source, arena);
        REQUIRE_MESSAGE(llstar_parse_rule(invalid, RULE_ENUM_VARIANT) == nullptr,
                        "Malformed enum variant should not produce a payload");
        REQUIRE_MESSAGE(llstar_has_errors(invalid),
                        "Malformed enum variant should report a parser error");
    }
    arena_destroy(arena);
}

TEST_CASE("test_llstar_generic_default_order_is_rejected") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create("<T = int, U>", arena);
    ASTNode const* result = llstar_parse_rule(parser, RULE_GENERIC_PARAMS);
    REQUIRE_MESSAGE(result == nullptr, "Required generic parameters after defaults must be rejected");
    REQUIRE_MESSAGE(llstar_has_errors(parser), "Invalid generic default order should report an error");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parameter_contract_preserves_defaults_and_variadics") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    const char* source =
        "func configure<T>(callback: func(value: T) -> T, "
        "options: any = { retries: 3, tags: [\"vj\", \"lang\"] }, "
        "values: T...) -> T { return callback(values[0]); }\n"
        "let transform = (options: any = { enabled: true }, values: any...) => values;\n"
        "interface Runner { func run(options: any = [1, 2], values: any...) -> any; }\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program && !llstar_has_errors(parser)),
                    "Combined parameter contract should parse across functions, lambdas, and interfaces");
    REQUIRE_MESSAGE(program->decl_count == 3,
                    "Combined parameter contract should preserve all declarations");

    ASTFuncDecl const* function = &program->declarations[0]->as.func;
    REQUIRE_MESSAGE((function->param_count == 3 && function->is_variadic),
                    "Generic function should preserve required, defaulted, and variadic parameters");
    REQUIRE_MESSAGE(function->params[0].type_expr->kind == AST_TYPE_FUNCTION,
                    "Callback parameter should preserve its nested function type");
    REQUIRE_MESSAGE((function->params[1].default_expr &&
               function->params[1].default_expr->type == EXPR_OBJECT),
                    "Function parameter should preserve an object-literal default");
    REQUIRE_MESSAGE(function->params[2].is_variadic,
                    "Function should mark only its final parameter variadic");

    ASTExpr const* lambda = program->declarations[1]->as.var.initializer;
    REQUIRE_MESSAGE((lambda && lambda->type == EXPR_LAMBDA &&
               lambda->as.lambda.params[0].default_expr &&
               lambda->as.lambda.params[1].is_variadic),
                    "Lambda should use the same default and variadic AST contract");

    ASTInterfaceDecl const* interface_decl = &program->declarations[2]->as.interface_decl;
    REQUIRE_MESSAGE((interface_decl->method_count == 1 &&
               interface_decl->methods[0].params[0].default_expr &&
               interface_decl->methods[0].params[1].is_variadic),
                    "Interface method should use the same default and variadic AST contract");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parameter_contract_rejects_invalid_order_and_ellipsis") {
    const char* invalid[] = {
        "func bad(...values: any) { }",
        "func bad(values: ...any) { }",
        "func bad(values: any..., tail: any) { }",
        "func bad(values: any... = []) { }",
        "func bad(options: any = {}, required: any) { }",
        "let bad = (...values: any) => values;",
        "interface Bad { func run(values: any..., tail: any); }",
        "type Bad = func(...values) -> void;",
        "type Bad = func(any...) -> void;",
    };
    for (const char* source : invalid) {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);
        ASTNode const* program = llstar_parse_program(parser);
        REQUIRE_MESSAGE((program == nullptr || llstar_has_errors(parser)),
                        "Invalid parameter contract must not produce an error-free program");
        REQUIRE_MESSAGE(llstar_has_errors(parser),
                        "Invalid parameter order or ellipsis placement should report an error");
        arena_destroy(arena);
    }
}

TEST_CASE("test_llstar_parameter_rules_preserve_semantic_fields") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* param_parser =
        llstar_parser_create("options: any = { retries: 3 }", arena);
    ASTParamPayload const* param = (ASTParamPayload*)llstar_parse_rule(param_parser, RULE_PARAM);
    REQUIRE_MESSAGE((param && param->kind == AST_GRAMMAR_PARAM &&
               param->param.default_expr && !llstar_has_errors(param_parser)),
                    "RULE_PARAM should preserve its default expression");

    LLStarParser* list_parser = llstar_parser_create(
        "(callback: func(value: int) -> int, options: any = [1, 2], values: int...,)",
        arena);
    ASTParamListPayload const* list =
        (ASTParamListPayload*)llstar_parse_rule(list_parser, RULE_PARAM_LIST);
    REQUIRE_MESSAGE((list && list->kind == AST_GRAMMAR_PARAM_LIST && list->count == 3 &&
               list->is_variadic && !llstar_has_errors(list_parser)),
                    "RULE_PARAM_LIST should preserve nested types, defaults, trailing comma, and variadicity");
    REQUIRE_MESSAGE((list->params[0].type_expr->kind == AST_TYPE_FUNCTION &&
               list->params[1].default_expr->type == EXPR_ARRAY &&
               list->params[2].is_variadic),
                    "RULE_PARAM_LIST should retain every semantic parameter child");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_missing_type_children_never_become_any") {
    const char* invalid_sources[] = {
        "type Broken = ;",
        "struct Broken { field: , }",
        "func broken(value:) { return; }",
        "func broken() -> { return; }",
    };
    for (const char* source : invalid_sources) {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);
        ASTNode const* program = llstar_parse_program(parser);
        REQUIRE_MESSAGE((program == nullptr || llstar_has_errors(parser)),
                        "Missing type children must fail instead of becoming any");
        REQUIRE_MESSAGE(llstar_has_errors(parser), "Missing type child should report a parser error");
        arena_destroy(arena);
    }
}

TEST_CASE("test_llstar_trait_and_impl_item_actions_return_owned_ast") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* method_parser =
        llstar_parser_create("func map(value: int) -> string;", arena);
    ASTInterfaceItem const* method =
        (ASTInterfaceItem*)llstar_parse_rule(method_parser, RULE_TRAIT_ITEM);
    REQUIRE_MESSAGE((method != nullptr && method->kind == AST_GRAMMAR_INTERFACE_METHOD),
                    "Trait method rule should return a method payload");
    REQUIRE_MESSAGE((!method->as.method.is_static && method->as.method.param_count == 1),
                    "Trait method should preserve parameter metadata without inventing static ownership");
    REQUIRE_MESSAGE(method->as.method.return_type != nullptr,
                    "Trait method should preserve its return type");
    REQUIRE_MESSAGE((method->as.method.location.line > 0 && method->as.method.location.column > 0),
                    "Trait method should preserve its native source location");

    LLStarParser* field_parser =
        llstar_parser_create("readonly value: List<int>;", arena);
    ASTInterfaceItem const* field =
        (ASTInterfaceItem*)llstar_parse_rule(field_parser, RULE_TRAIT_ITEM);
    REQUIRE_MESSAGE((field != nullptr && field->kind == AST_GRAMMAR_INTERFACE_FIELD),
                    "Trait field rule should return a field payload");
    REQUIRE_MESSAGE((field->as.field.is_readonly && field->as.field.type != nullptr),
                    "Trait field should preserve readonly and type metadata");
    REQUIRE_MESSAGE((field->as.field.location.line > 0 && field->as.field.location.column > 0),
                    "Trait field should preserve its native source location");

    LLStarParser* impl_parser =
        llstar_parser_create("pub func map<T>(value: T) -> T { return value; }", arena);
    ASTDecl const* impl_method = (ASTDecl*)llstar_parse_rule(impl_parser, RULE_IMPL_ITEM);
    REQUIRE_MESSAGE((impl_method != nullptr && impl_method->type == DECL_FUNCTION),
                    "Impl item rule should return a function declaration");
    REQUIRE_MESSAGE(impl_method->as.func.type_param_count == 1,
                    "Impl method should preserve generic parameters");
    REQUIRE_MESSAGE(impl_method->as.func.body != nullptr,
                    "Impl method should preserve its body");

    LLStarParser* impl_decl_parser =
        llstar_parser_create("impl Box { func get() -> int { return 1; } }", arena);
    ASTDecl const* impl_decl = (ASTDecl*)llstar_parse_rule(impl_decl_parser, RULE_IMPL_DECL);
    REQUIRE_MESSAGE((impl_decl != nullptr && !llstar_has_errors(impl_decl_parser)),
                    "Impl declaration rule should produce an owned AST");
    REQUIRE_MESSAGE((impl_decl->type == DECL_IMPL && impl_decl->as.impl.method_count == 1),
                    "Impl declaration should preserve its method list");

    LLStarParser* interface_decl_parser = llstar_parser_create(
        "interface Child<T> : Parent<T>, Auditable { readonly value: T; }", arena);
    ASTDecl const* interface_decl =
        (ASTDecl*)llstar_parse_rule(interface_decl_parser, RULE_TRAIT_DECL);
    REQUIRE_MESSAGE((interface_decl != nullptr && !llstar_has_errors(interface_decl_parser)),
                    "Interface declaration rule should parse generic base interfaces");
    REQUIRE_MESSAGE((interface_decl->type == DECL_INTERFACE &&
               interface_decl->as.interface_decl.type_param_count == 1 &&
               interface_decl->as.interface_decl.base_count == 2),
                    "Interface declaration action should preserve generics and every base interface");
    REQUIRE_MESSAGE((interface_decl->as.interface_decl.base_interfaces[0]->kind == AST_TYPE_APPLIED &&
               interface_decl->as.interface_decl.base_interfaces[1]->kind == AST_TYPE_NAMED),
                    "Interface declaration action should preserve applied and named base types");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_interface_rejects_unsupported_member_forms") {
    const char* invalid_sources[] = {
        "interface Broken { readonly func read() -> int; }",
        "interface Broken { static value: int; }",
        "interface Broken { static func create() -> Broken; }",
        "interface Broken { func map<T>(value: T) -> T; }",
    };
    for (const char* source : invalid_sources) {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);
        ASTNode const* program = llstar_parse_program(parser);
        REQUIRE_MESSAGE((program == nullptr || llstar_has_errors(parser)),
                        "Unsupported interface member forms must be rejected");
        REQUIRE_MESSAGE(llstar_has_errors(parser),
                        "Unsupported interface member form should report a parser error");
        arena_destroy(arena);
    }
}

TEST_CASE("test_llstar_operator_precedence_and_postfix_contract") {
    Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(
        "let power = 2 ** 3 ** 2; let pre = ++counter; let post = counter--; "
        "let safe = value?.field;", arena);
    ASTProgram const* program = (ASTProgram*)llstar_parse_program(parser);
    REQUIRE_MESSAGE((program && !llstar_has_errors(parser)),
                    "LL(*) should own the active power, increment, and safe-member syntax");
    REQUIRE_MESSAGE(program->decl_count == 4, "Every operator contract declaration should parse");

    ASTExpr const* power = program->declarations[0]->as.var.initializer;
    REQUIRE_MESSAGE((power->type == EXPR_BINARY && power->as.binary.op == ast_token_kind(TOKEN_POWER)),
                    "Power should be a binary expression");
    REQUIRE_MESSAGE((power->as.binary.right->type == EXPR_BINARY &&
               power->as.binary.right->as.binary.op == ast_token_kind(TOKEN_POWER)),
                    "Power must remain right-associative in LL(*)");
    ASTExpr const* pre = program->declarations[1]->as.var.initializer;
    ASTExpr const* post = program->declarations[2]->as.var.initializer;
    REQUIRE_MESSAGE((pre->type == EXPR_UNARY && pre->as.unary.op == ast_token_kind(TOKEN_INCREMENT) && pre->as.unary.prefix),
                    "Prefix increment should preserve unary metadata");
    REQUIRE_MESSAGE((post->type == EXPR_UNARY && post->as.unary.op == ast_token_kind(TOKEN_DECREMENT) && !post->as.unary.prefix),
                    "Postfix decrement should preserve unary metadata");
    ASTExpr const* safe = program->declarations[3]->as.var.initializer;
    REQUIRE_MESSAGE((safe->type == EXPR_BINARY && safe->as.binary.op == ast_token_kind(TOKEN_QUESTION_DOT)),
                    "Safe member access should preserve its operator token");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_top_level_extension_rule_entrypoints") {
    Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);

    LLStarParser* module_parser = llstar_parser_create(
        "mod nested { const answer = 42; func value() -> int { return answer; } }", arena);
    ASTDecl const* module_decl = (ASTDecl*)llstar_parse_rule(module_parser, RULE_MODULE_DECL);
    REQUIRE_MESSAGE((module_decl && module_decl->type == DECL_MODULE && !llstar_has_errors(module_parser)),
                    "Module rule should produce a module declaration");
    REQUIRE_MESSAGE(module_decl->as.module.decl_count == 2,
                    "Module rule should preserve every nested declaration");

    LLStarParser* export_parser =
        llstar_parser_create("export { value as renamed, other } from \"pkg\";", arena);
    ASTDecl const* export_decl = (ASTDecl*)llstar_parse_rule(export_parser, RULE_EXPORT_DECL);
    REQUIRE_MESSAGE((export_decl && export_decl->type == DECL_EXPORT && !llstar_has_errors(export_parser)),
                    "Export rule should produce an export declaration");
    REQUIRE_MESSAGE((export_decl->as.export_decl->kind == EXPORT_NAMED &&
               export_decl->as.export_decl->as.named.specifier_count == 2),
                    "Named export rule should preserve every specifier");
    REQUIRE_MESSAGE(export_decl->as.export_decl->as.named.from_module_length == 3,
                    "Named re-export should preserve its module path");

    LLStarParser* macro_parser =
        llstar_parser_create("macro trace(value, label) { value; }", arena);
    ASTDecl const* macro_decl = (ASTDecl*)llstar_parse_rule(macro_parser, RULE_MACRO_DECL);
    REQUIRE_MESSAGE((macro_decl && macro_decl->type == DECL_MACRO && !llstar_has_errors(macro_parser)),
                    "Macro rule should produce a macro declaration");
    REQUIRE_MESSAGE((macro_decl->as.macro.param_count == 2 && macro_decl->as.macro.body),
                    "Macro rule should preserve parameters and body");

    LLStarParser* comptime_block_parser =
        llstar_parser_create("comptime { let value = 1; }", arena);
    ASTStmt const* comptime_block =
        (ASTStmt*)llstar_parse_rule(comptime_block_parser, RULE_COMPTIME_STMT);
    REQUIRE_MESSAGE((comptime_block && comptime_block->type == STMT_COMPTIME &&
               comptime_block->as.comptime.body),
                    "Comptime block rule should preserve its block body");

    LLStarParser* comptime_expr_parser = llstar_parser_create("comptime 1 + 2;", arena);
    ASTStmt const* comptime_expr =
        (ASTStmt*)llstar_parse_rule(comptime_expr_parser, RULE_COMPTIME_STMT);
    REQUIRE_MESSAGE((comptime_expr && comptime_expr->type == STMT_EXPRESSION &&
               comptime_expr->as.expression.expr->type == EXPR_COMPTIME),
                    "Comptime expression statement should preserve its expression wrapper");

    LLStarParser* try_parser = llstar_parser_create(
        "try { throw first; } catch (first: Error) { first; } "
        "catch (second) { second; } finally { 0; }", arena);
    ASTStmt const* try_stmt = (ASTStmt*)llstar_parse_rule(try_parser, RULE_TRY_STMT);
    REQUIRE_MESSAGE((try_stmt && try_stmt->type == STMT_TRY && !llstar_has_errors(try_parser)),
                    "Try rule should produce a try statement");
    REQUIRE_MESSAGE((try_stmt->as.try_catch.catch_count == 2 && try_stmt->as.try_catch.finally_body),
                    "Try rule should preserve multiple catches and finally");
    REQUIRE_MESSAGE(try_stmt->as.try_catch.catch_clauses[0].type_name_length == 5,
                    "Typed catch should preserve its exception type");

    LLStarParser* throw_parser = llstar_parser_create("throw failure;", arena);
    ASTStmt const* throw_stmt = (ASTStmt*)llstar_parse_rule(throw_parser, RULE_THROW_STMT);
    REQUIRE_MESSAGE((throw_stmt && throw_stmt->type == STMT_THROW && throw_stmt->as.throw_stmt.value),
                    "Throw rule should preserve its required value");

    LLStarParser* empty_parser = llstar_parser_create(";", arena);
    ASTStmt const* empty_stmt = (ASTStmt*)llstar_parse_rule(empty_parser, RULE_EMPTY_STMT);
    REQUIRE_MESSAGE((empty_stmt && empty_stmt->type == STMT_EMPTY),
                    "Empty statement rule should produce a real AST node");

    arena_destroy(arena);
}

TEST_CASE("test_llstar_top_level_extension_rule_entrypoints_reject_malformed_input") {
    struct InvalidRuleCase {
        const char* source;
        int rule_id;
    };
    const InvalidRuleCase cases[] = {
        {"mod nested;", RULE_MODULE_DECL},
        {"export *;", RULE_EXPORT_DECL},
        {"macro trace(value)", RULE_MACRO_DECL},
        {"comptime", RULE_COMPTIME_STMT},
        {"try { 1; }", RULE_TRY_STMT},
        {"throw\nvalue;", RULE_THROW_STMT},
        {"value;", RULE_EMPTY_STMT},
    };
    for (const InvalidRuleCase& test_case : cases) {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(test_case.source, arena);
        ASTNode const* result = llstar_parse_rule(parser, test_case.rule_id);
        REQUIRE_MESSAGE((result == nullptr || llstar_has_errors(parser)),
                        "Malformed direct-rule input must not produce an error-free AST");
        REQUIRE_MESSAGE(llstar_has_errors(parser),
                        "Malformed direct-rule input should report a parser diagnostic");
        arena_destroy(arena);
    }
}

TEST_CASE("test_llstar_rejects_reserved_use_declarations") {
    const char* cases[] = {
        "use core::item;",
        "pub use core::item as local;",
        "pub(crate) use core::{first, second as local};",
        "pub(super) use core::*;",
        "pub(in outer::inner) use core::item;",
        "mod nested { use core::item; }",
    };
    for (const char* source : cases) {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(source, arena);
        ASTNode const* program = llstar_parse_program(parser);
        REQUIRE_MESSAGE((!program || llstar_has_errors(parser)),
                        "Reserved use declarations must not produce an error-free program");
        REQUIRE_MESSAGE(llstar_has_errors(parser),
                        "Reserved use declarations should report a parser diagnostic");
        arena_destroy(arena);
    }
}

TEST_CASE("test_llstar_primary_component_rules_match_primary_ast") {
    struct PrimaryCase {
        const char* source;
        int rule_id;
        ASTExprType expected_type;
    };
    const PrimaryCase cases[] = {
        {"42", RULE_LITERAL, EXPR_INTEGER},
        {"value", RULE_IDENTIFIER, EXPR_IDENTIFIER},
        {"[1, { nested: [2, 3] }]", RULE_ARRAY_LITERAL, EXPR_ARRAY},
        {"(1, { ok: true },)", RULE_TUPLE_LITERAL, EXPR_TUPLE},
        {"Point{ x: 1, values: [2, 3] }", RULE_STRUCT_LITERAL, EXPR_STRUCT},
        {"{ name: \"vj\", \"nested-key\": [1, 2] }", RULE_OBJECT_LITERAL, EXPR_OBJECT},
        {"(1 + 2 * 3)", RULE_GROUPING_EXPR, EXPR_GROUPING},
        {"(value: int, fallback) => { return value; }", RULE_LAMBDA_EXPR, EXPR_LAMBDA},
        {"\"hello ${name}, ${1 + 2}!\"", RULE_INTERPOLATED_STRING, EXPR_INTERPOLATED},
        {"match value { 1 => \"one\", _ => \"other\" }", RULE_MATCH_EXPR, EXPR_MATCH},
        {"comptime { let value = [1, 2]; value; }", RULE_COMPTIME_EXPR, EXPR_COMPTIME},
        {"@trace(value, { ok: true })", RULE_MACRO_CALL, EXPR_MACRO_CALL},
    };

    for (const PrimaryCase& test_case : cases) {
        Arena* component_arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
        Arena* primary_arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
        LLStarParser* component_parser =
            llstar_parser_create(test_case.source, component_arena);
        LLStarParser* primary_parser = llstar_parser_create(test_case.source, primary_arena);
        ASTExpr const* component = (ASTExpr*)llstar_parse_rule(component_parser, test_case.rule_id);
        ASTExpr const* primary = (ASTExpr*)llstar_parse_rule(primary_parser, RULE_PRIMARY);

        REQUIRE_MESSAGE((component && !llstar_has_errors(component_parser)),
                        "Concrete primary component rule should parse without errors");
        REQUIRE_MESSAGE((primary && !llstar_has_errors(primary_parser)),
                        "RULE_PRIMARY should parse the same source without errors");
        REQUIRE_MESSAGE((component->type == test_case.expected_type &&
                   primary->type == test_case.expected_type),
                        "Concrete and aggregate primary rules should preserve expression kind");
        ASTCompareResult const comparison =
            ast_expr_compare(component, primary, AST_CMP_IGNORE_LOCATION);
        REQUIRE_MESSAGE(comparison.equal,
                        "Concrete primary component and RULE_PRIMARY ASTs should match");

        arena_destroy(component_arena);
        arena_destroy(primary_arena);
    }
}

TEST_CASE("test_llstar_primary_component_rules_reject_malformed_input") {
    struct InvalidPrimaryCase {
        const char* source;
        int rule_id;
    };
    const InvalidPrimaryCase cases[] = {
        {"[1, 2", RULE_ARRAY_LITERAL},
        {"(1)", RULE_TUPLE_LITERAL},
        {"Point{ x }", RULE_STRUCT_LITERAL},
        {"{ \"key\" }", RULE_OBJECT_LITERAL},
        {"()", RULE_GROUPING_EXPR},
        {"(value) -> value", RULE_LAMBDA_EXPR},
        {"\"hello ${name\"", RULE_INTERPOLATED_STRING},
        {"match value", RULE_MATCH_EXPR},
        {"comptime", RULE_COMPTIME_EXPR},
        {"@", RULE_MACRO_CALL},
    };
    for (const InvalidPrimaryCase& test_case : cases) {
        Arena* arena = arena_create(static_cast<size_t>(4) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(test_case.source, arena);
        ASTNode const* result = llstar_parse_rule(parser, test_case.rule_id);
        REQUIRE_MESSAGE((result == nullptr || llstar_has_errors(parser)),
                        "Malformed primary component must not produce an error-free AST");
        REQUIRE_MESSAGE(llstar_has_errors(parser),
                        "Malformed primary component should report a parser diagnostic");
        arena_destroy(arena);
    }
}

TEST_CASE("test_llstar_grammar_first_routes_survive_alternative_reordering") {
    Arena* statement_arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
    LLStarParser* statement_parser =
        llstar_parser_create("let value = 1;", statement_arena);
    GrammarRule* statement_rule =
        grammar_get_rule(statement_parser->grammar, RULE_STATEMENT);
    REQUIRE_MESSAGE((statement_rule && vj::parser::grammar_rule_alternative_count_impl(statement_rule) > 2),
                    "Statement rule should expose alternatives for mutation coverage");

    Alternative* inserted = alternative_create(statement_arena);
    alternative_add(inserted, element_token(statement_arena, TOKEN_AT));
    alternative_set_label(inserted, "inserted_test_route");
    int const original_count = vj::parser::grammar_rule_alternative_count_impl(statement_rule);
    rule_add_alternative(statement_rule, inserted);
    Alternative** statement_alternatives =
        vj::parser::grammar_rule_alternatives_impl(statement_rule);
    for (int i = vj::parser::grammar_rule_alternative_count_impl(statement_rule) - 1;
         i > 0; --i) {
        statement_alternatives[i] = statement_alternatives[i - 1];
    }
    statement_alternatives[0] = inserted;
    REQUIRE_MESSAGE(vj::parser::grammar_rule_alternative_count_impl(statement_rule) == original_count + 1,
                    "Mutation should insert a real alternative before existing routes");

    DecisionState statement_decision = {};
    REQUIRE_MESSAGE(vj::parser::decision_state_init_impl(
               &statement_decision, RULE_STATEMENT,
               vj::parser::grammar_rule_alternative_count_impl(statement_rule),
               RULE_STATEMENT),
                    "Statement decision state should initialize");
    int const statement_index = llstar_adaptive_predict(statement_parser, &statement_decision);
    vj::parser::decision_state_destroy_impl(&statement_decision);
    REQUIRE_MESSAGE((statement_index >= 0 &&
               statement_index < vj::parser::grammar_rule_alternative_count_impl(statement_rule)),
                    "Statement prediction should return a valid reordered index");
    REQUIRE_MESSAGE(std::strcmp(vj::parser::alternative_label_impl(statement_alternatives[statement_index]), "var_decl") == 0,
                    "Statement prediction should resolve the named var route after insertion");
    arena_destroy(statement_arena);

    const char* const primary_sources[] = {"42", "[1, 2]"};
    const char* const expected_labels[] = {"literal", "array_literal"};
    for (size_t i = 0; i < 2; i++) {
        Arena* arena = arena_create(static_cast<size_t>(8) * static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(primary_sources[i], arena);
        GrammarRule const* primary_rule = grammar_get_rule(parser->grammar, RULE_PRIMARY);
        Alternative** primary_alternatives =
            vj::parser::grammar_rule_alternatives_impl(const_cast<GrammarRule*>(primary_rule));
        int const primary_count = vj::parser::grammar_rule_alternative_count_impl(primary_rule);
        Alternative* first = primary_alternatives[0];
        primary_alternatives[0] = primary_alternatives[primary_count - 1];
        primary_alternatives[primary_count - 1] = first;

        DecisionState primary_decision = {};
        REQUIRE_MESSAGE(vj::parser::decision_state_init_impl(
                   &primary_decision, RULE_PRIMARY, primary_count, RULE_PRIMARY),
                        "Primary decision state should initialize");
        int const primary_index = llstar_adaptive_predict(parser, &primary_decision);
        vj::parser::decision_state_destroy_impl(&primary_decision);
        REQUIRE_MESSAGE((primary_index >= 0 && primary_index < primary_count),
                        "Primary prediction should return a valid reordered index");
        if (strcmp(vj::parser::alternative_label_impl(primary_alternatives[primary_index]),
                   expected_labels[i]) != 0) {
            printf("  reordered primary route: source=%s expected=%s actual=%s index=%d\n",
                   primary_sources[i], expected_labels[i],
                   vj::parser::alternative_label_impl(primary_alternatives[primary_index]),
                   primary_index);
        }
        REQUIRE_MESSAGE(std::strcmp(vj::parser::alternative_label_impl(primary_alternatives[primary_index]), expected_labels[i]) == 0,
                        "Primary prediction should resolve its named route after reordering");
        arena_destroy(arena);
    }
}

// NOLINTEND(readability-function-size)
// NOLINTEND(misc-include-cleaner)
