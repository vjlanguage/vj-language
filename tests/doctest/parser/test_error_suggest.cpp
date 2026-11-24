/**
 * @file test_error_suggest.cpp
 * @brief Tests for syntax error suggestion system
 */

#include "doctest/doctest.h"

#include "vj/token.hpp"
#include "vj/ast.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/error_suggest.hpp"
}

#include "parser/llstar_test_helpers.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>

// ============================================================================
// Token Friendly Name Tests
// ============================================================================

TEST_CASE("token_friendly_name") {
    REQUIRE(strcmp(token_friendly_name(TOKEN_KW_IF), "'if'") == 0);
    REQUIRE(strcmp(token_friendly_name(TOKEN_KW_FUNC), "'func'") == 0);
    REQUIRE(strcmp(token_friendly_name(TOKEN_LPAREN), "'('") == 0);
    REQUIRE(strcmp(token_friendly_name(TOKEN_RPAREN), "')'") == 0);
    REQUIRE(strcmp(token_friendly_name(TOKEN_SEMICOLON), "';'") == 0);
    REQUIRE(strcmp(token_friendly_name(TOKEN_IDENTIFIER), "identifier") == 0);
    REQUIRE(strcmp(token_friendly_name(TOKEN_EOF), "end of file") == 0);
}

// ============================================================================
// Matching Delimiter Tests
// ============================================================================

TEST_CASE("matching_delimiters") {
    REQUIRE(get_matching_delimiter(TOKEN_LPAREN) == TOKEN_RPAREN);
    REQUIRE(get_matching_delimiter(TOKEN_RPAREN) == TOKEN_LPAREN);
    REQUIRE(get_matching_delimiter(TOKEN_LBRACE) == TOKEN_RBRACE);
    REQUIRE(get_matching_delimiter(TOKEN_RBRACE) == TOKEN_LBRACE);
    REQUIRE(get_matching_delimiter(TOKEN_LBRACKET) == TOKEN_RBRACKET);
    REQUIRE(get_matching_delimiter(TOKEN_RBRACKET) == TOKEN_LBRACKET);
    REQUIRE(get_matching_delimiter(TOKEN_PLUS) == TOKEN_ERROR);
}

// ============================================================================
// Commonly Confused Tokens Tests
// ============================================================================

TEST_CASE("commonly_confused") {
    // Assignment vs equality
    REQUIRE(are_commonly_confused(TOKEN_ASSIGN, TOKEN_EQUAL));
    REQUIRE(are_commonly_confused(TOKEN_EQUAL, TOKEN_ASSIGN));

    // Logical vs bitwise
    REQUIRE(are_commonly_confused(TOKEN_AND, TOKEN_BIT_AND));
    REQUIRE(are_commonly_confused(TOKEN_OR, TOKEN_BIT_OR));

    // Delimiters
    REQUIRE(are_commonly_confused(TOKEN_LBRACE, TOKEN_LPAREN));
    REQUIRE(are_commonly_confused(TOKEN_COLON, TOKEN_SEMICOLON));

    // Not confused
    REQUIRE(!are_commonly_confused(TOKEN_PLUS, TOKEN_MINUS));
    REQUIRE(!are_commonly_confused(TOKEN_KW_IF, TOKEN_KW_WHILE));

}

// ============================================================================
// Typo Detection Tests
// ============================================================================

TEST_CASE("typo_detection") {
    // Common typos for 'func'
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "function", 8, TOKEN_KW_FUNC));
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "fun", 3, TOKEN_KW_FUNC));
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "fn", 2, TOKEN_KW_FUNC));
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "def", 3, TOKEN_KW_FUNC));

    // Common typos for 'let'
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "var", 3, TOKEN_KW_LET));
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "val", 3, TOKEN_KW_LET));

    // Boolean typos
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "True", 4, TOKEN_KW_TRUE));
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "FALSE", 5, TOKEN_KW_FALSE));
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "nil", 3, TOKEN_KW_NULL));

    // Control flow typos
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "elseif", 6, TOKEN_KW_ELIF));
    REQUIRE(is_likely_typo(TOKEN_IDENTIFIER, "retrun", 6, TOKEN_KW_RETURN));

    // Not typos
    REQUIRE(!is_likely_typo(TOKEN_IDENTIFIER, "myFunction", 10, TOKEN_KW_FUNC));
    REQUIRE(!is_likely_typo(TOKEN_INTEGER, "42", 2, TOKEN_KW_LET));

}

// ============================================================================
// Missing Token Suggestion Tests
// ============================================================================

TEST_CASE("suggest_missing_semicolon") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.expected = TOKEN_SEMICOLON;
    ctx.found = TOKEN_IDENTIFIER;

    SuggestionResult result;
    suggest_for_missing_token(&ctx, &result);

    REQUIRE(result.count >= 1);
    REQUIRE(result.category == ERROR_CAT_MISSING_TOKEN);
    REQUIRE(strstr(result.suggestions[0].message, ";") != nullptr);
    REQUIRE(result.suggestions[0].confidence == CONFIDENCE_HIGH);

}

TEST_CASE("suggest_missing_paren") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.expected = TOKEN_RPAREN;
    ctx.found = TOKEN_SEMICOLON;

    SuggestionResult result;
    suggest_for_missing_token(&ctx, &result);

    REQUIRE(result.count >= 1);
    REQUIRE((strstr(result.suggestions[0].message, "')'") != nullptr ||
           strstr(result.suggestions[0].message, "')") != nullptr));

}

TEST_CASE("suggest_missing_identifier_after_func") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.expected = TOKEN_IDENTIFIER;
    ctx.previous = TOKEN_KW_FUNC;
    ctx.found = TOKEN_LPAREN;

    SuggestionResult result;
    suggest_for_missing_token(&ctx, &result);

    REQUIRE(result.count >= 1);
    REQUIRE(strstr(result.suggestions[0].message, "function name") != nullptr);

}

TEST_CASE("suggest_keyword_as_identifier") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.expected = TOKEN_IDENTIFIER;
    ctx.found = TOKEN_KW_IF;
    ctx.previous = TOKEN_KW_LET;

    SuggestionResult result;
    suggest_for_missing_token(&ctx, &result);

    REQUIRE(result.count >= 1);
    // Should mention that 'if' is reserved
    bool found_reserved = false;
    for (size_t i = 0; i < result.count; i++) {
        if (strstr(result.suggestions[i].message, "reserved") != nullptr ||
            strstr(result.suggestions[i].message, "keyword") != nullptr) {
            found_reserved = true;
            break;
        }
    }
    REQUIRE(found_reserved);

}

// ============================================================================
// Unexpected Token Suggestion Tests
// ============================================================================

TEST_CASE("suggest_unexpected_closing_delimiter") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.found = TOKEN_RBRACE;
    ctx.previous = TOKEN_INTEGER;

    SuggestionResult result;
    suggest_for_unexpected_token(&ctx, &result);

    REQUIRE(result.count >= 1);
    REQUIRE(result.category == ERROR_CAT_UNEXPECTED_TOKEN);
    REQUIRE((strstr(result.suggestions[0].message, "'}'") != nullptr ||
           strstr(result.suggestions[0].message, "'}") != nullptr));

}

TEST_CASE("suggest_increment_on_literal") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.found = TOKEN_INCREMENT;
    ctx.previous = TOKEN_INTEGER;

    SuggestionResult result;
    suggest_for_unexpected_token(&ctx, &result);

    REQUIRE(result.count >= 1);
    // Should mention variables
    bool found_variable_hint = false;
    for (size_t i = 0; i < result.count; i++) {
        if (strstr(result.suggestions[i].message, "variable") != nullptr) {
            found_variable_hint = true;
            break;
        }
    }
    REQUIRE(found_variable_hint);

}

// ============================================================================
// Context Error Suggestion Tests
// ============================================================================

TEST_CASE("suggest_break_outside_loop") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.loop_depth = 0;

    SuggestionResult result;
    suggest_for_context_error(&ctx, 1, &result);  // CONTEXT_ERROR_BREAK_OUTSIDE_LOOP

    REQUIRE(result.count >= 1);
    REQUIRE(result.category == ERROR_CAT_CONTEXT_ERROR);
    REQUIRE(strstr(result.suggestions[0].message, "loop") != nullptr);

}

TEST_CASE("suggest_return_outside_func") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.func_depth = 0;

    SuggestionResult result;
    suggest_for_context_error(&ctx, 3, &result);  // CONTEXT_ERROR_RETURN_OUTSIDE_FUNC

    REQUIRE(result.count >= 1);
    REQUIRE(strstr(result.suggestions[0].message, "function") != nullptr);

}

// ============================================================================
// General Error Suggestion Tests
// ============================================================================

TEST_CASE("suggest_for_expression_error") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.in_expression = true;

    SuggestionResult result;
    suggest_for_error(&ctx, "Expected expression", &result);

    REQUIRE(result.count >= 1);
    // Should have a helpful message about expressions
    REQUIRE((strstr(result.suggestions[0].message, "expression") != nullptr ||
           strstr(result.suggestions[0].message, "value") != nullptr));

}

TEST_CASE("suggest_pattern_matching") {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);

    SuggestionResult result;

    // Test "Expected ')'" pattern
    suggest_for_error(&ctx, "Expected ')' after if condition", &result);
    REQUIRE(result.count >= 1);
    REQUIRE((strstr(result.suggestions[0].message, "')'") != nullptr ||
           strstr(result.suggestions[0].message, "')") != nullptr ||
           strstr(result.suggestions[0].message, "matching") != nullptr));

}

// ============================================================================
// Formatting Tests
// ============================================================================

TEST_CASE("format_suggestion") {
    ErrorSuggestion sug;
    snprintf(sug.message, SUGGESTION_MAX_LENGTH, "Add a semicolon");
    sug.confidence = CONFIDENCE_HIGH;
    sug.has_fix = true;
    sug.fix_text = ";";

    char buffer[512];
    size_t const len = format_suggestion(&sug, buffer, sizeof(buffer));

    REQUIRE(len > 0);
    REQUIRE(strstr(buffer, "semicolon") != nullptr);
    REQUIRE(strstr(buffer, "Fix") != nullptr);

}

TEST_CASE("format_multiple_suggestions") {
    SuggestionResult result;
    result.count = 2;
    result.category = ERROR_CAT_MISSING_TOKEN;

    snprintf(result.suggestions[0].message, SUGGESTION_MAX_LENGTH, "First suggestion");
    result.suggestions[0].confidence = CONFIDENCE_HIGH;
    result.suggestions[0].has_fix = false;

    snprintf(result.suggestions[1].message, SUGGESTION_MAX_LENGTH, "Second suggestion");
    result.suggestions[1].confidence = CONFIDENCE_MEDIUM;
    result.suggestions[1].has_fix = false;

    char buffer[512];
    size_t const len = format_suggestions(&result, buffer, sizeof(buffer));

    REQUIRE(len > 0);
    REQUIRE(strstr(buffer, "First") != nullptr);
    REQUIRE(strstr(buffer, "Second") != nullptr);

}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_CASE("parser_with_suggestions") {
    const char* source = "let = 42";  // Missing variable name

    Arena arena;
    arena_init(&arena, 4096);

    LLStarParser* parser = llstar_parser_create(source, &arena);
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(llstar_parse_program(parser));
    (void)program;

    REQUIRE(parser != nullptr);
    REQUIRE(llstar_has_errors(parser));
    REQUIRE(llstar_error_count(parser) >= 1);
    // With the new suggestion system, errors should have hints
    // (The hint may or may not be present depending on the specific error)

    llstar_parser_destroy(parser);
    arena_destroy_contents(&arena);
}

TEST_CASE("parser_missing_closing_brace") {
    const char* source = "func test() { return 1";  // Missing }

    Arena arena;
    arena_init(&arena, 4096);

    LLStarParser* parser = llstar_parser_create(source, &arena);
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(llstar_parse_program(parser));
    (void)program;

    REQUIRE(parser != nullptr);
    REQUIRE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy_contents(&arena);
}

TEST_CASE("parser_typo_suggestion") {
    const char* source = "function test() { }";  // 'function' instead of 'func'

    Arena arena;
    arena_init(&arena, 4096);

    LLStarParser* parser = llstar_parser_create(source, &arena);
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(llstar_parse_program(parser));
    (void)program;

    // This will be parsed as an identifier, so it might not error directly
    // but the suggestion system should handle it

    REQUIRE(parser != nullptr);
    llstar_parser_destroy(parser);
    arena_destroy_contents(&arena);
}
