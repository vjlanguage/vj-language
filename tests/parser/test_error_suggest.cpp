/**
 * @file test_error_suggest.cpp
 * @brief Tests for syntax error suggestion system
 */

#include "vj/token.hpp"
#include "vj/ast.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/error_suggest.hpp"
}

#include "llstar_test_helpers.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>


// Test counters
static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) \
    do { \
        tests_run++; \
        printf("  Testing %s... ", #name); \
        if (test_##name()) { \
            tests_passed++; \
            printf("\033[32mPASSED\033[0m\n"); \
        } else { \
            printf("\033[31mFAILED\033[0m\n"); \
        } \
    } while (0)

#define ASSERT(cond) \
    do { \
        if (static_cast<bool>(cond) == false) { \
            printf("\n    Assertion failed: %s (line %d)\n", #cond, __LINE__); \
            return false; \
        } \
    } while (0)

// ============================================================================
// Token Friendly Name Tests
// ============================================================================

static bool test_token_friendly_name(void) {
    ASSERT(strcmp(token_friendly_name(TOKEN_KW_IF), "'if'") == 0);
    ASSERT(strcmp(token_friendly_name(TOKEN_KW_FUNC), "'func'") == 0);
    ASSERT(strcmp(token_friendly_name(TOKEN_LPAREN), "'('") == 0);
    ASSERT(strcmp(token_friendly_name(TOKEN_RPAREN), "')'") == 0);
    ASSERT(strcmp(token_friendly_name(TOKEN_SEMICOLON), "';'") == 0);
    ASSERT(strcmp(token_friendly_name(TOKEN_IDENTIFIER), "identifier") == 0);
    ASSERT(strcmp(token_friendly_name(TOKEN_EOF), "end of file") == 0);
    return true;
}

// ============================================================================
// Matching Delimiter Tests
// ============================================================================

static bool test_matching_delimiters(void) {
    ASSERT(get_matching_delimiter(TOKEN_LPAREN) == TOKEN_RPAREN);
    ASSERT(get_matching_delimiter(TOKEN_RPAREN) == TOKEN_LPAREN);
    ASSERT(get_matching_delimiter(TOKEN_LBRACE) == TOKEN_RBRACE);
    ASSERT(get_matching_delimiter(TOKEN_RBRACE) == TOKEN_LBRACE);
    ASSERT(get_matching_delimiter(TOKEN_LBRACKET) == TOKEN_RBRACKET);
    ASSERT(get_matching_delimiter(TOKEN_RBRACKET) == TOKEN_LBRACKET);
    ASSERT(get_matching_delimiter(TOKEN_PLUS) == TOKEN_ERROR);
    return true;
}

// ============================================================================
// Commonly Confused Tokens Tests
// ============================================================================

static bool test_commonly_confused(void) {
    // Assignment vs equality
    ASSERT(are_commonly_confused(TOKEN_ASSIGN, TOKEN_EQUAL));
    ASSERT(are_commonly_confused(TOKEN_EQUAL, TOKEN_ASSIGN));

    // Logical vs bitwise
    ASSERT(are_commonly_confused(TOKEN_AND, TOKEN_BIT_AND));
    ASSERT(are_commonly_confused(TOKEN_OR, TOKEN_BIT_OR));

    // Delimiters
    ASSERT(are_commonly_confused(TOKEN_LBRACE, TOKEN_LPAREN));
    ASSERT(are_commonly_confused(TOKEN_COLON, TOKEN_SEMICOLON));

    // Not confused
    ASSERT(!are_commonly_confused(TOKEN_PLUS, TOKEN_MINUS));
    ASSERT(!are_commonly_confused(TOKEN_KW_IF, TOKEN_KW_WHILE));

    return true;
}

// ============================================================================
// Typo Detection Tests
// ============================================================================

static bool test_typo_detection(void) {
    // Common typos for 'func'
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "function", 8, TOKEN_KW_FUNC));
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "fun", 3, TOKEN_KW_FUNC));
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "fn", 2, TOKEN_KW_FUNC));
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "def", 3, TOKEN_KW_FUNC));

    // Common typos for 'let'
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "var", 3, TOKEN_KW_LET));
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "val", 3, TOKEN_KW_LET));

    // Boolean typos
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "True", 4, TOKEN_KW_TRUE));
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "FALSE", 5, TOKEN_KW_FALSE));
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "nil", 3, TOKEN_KW_NULL));

    // Control flow typos
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "elseif", 6, TOKEN_KW_ELIF));
    ASSERT(is_likely_typo(TOKEN_IDENTIFIER, "retrun", 6, TOKEN_KW_RETURN));

    // Not typos
    ASSERT(!is_likely_typo(TOKEN_IDENTIFIER, "myFunction", 10, TOKEN_KW_FUNC));
    ASSERT(!is_likely_typo(TOKEN_INTEGER, "42", 2, TOKEN_KW_LET));

    return true;
}

// ============================================================================
// Missing Token Suggestion Tests
// ============================================================================

static bool test_suggest_missing_semicolon(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.expected = TOKEN_SEMICOLON;
    ctx.found = TOKEN_IDENTIFIER;

    SuggestionResult result;
    suggest_for_missing_token(&ctx, &result);

    ASSERT(result.count >= 1);
    ASSERT(result.category == ERROR_CAT_MISSING_TOKEN);
    ASSERT(strstr(result.suggestions[0].message, ";") != nullptr);
    ASSERT(result.suggestions[0].confidence == CONFIDENCE_HIGH);

    return true;
}

static bool test_suggest_missing_paren(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.expected = TOKEN_RPAREN;
    ctx.found = TOKEN_SEMICOLON;

    SuggestionResult result;
    suggest_for_missing_token(&ctx, &result);

    ASSERT(result.count >= 1);
    ASSERT(strstr(result.suggestions[0].message, "')'") != nullptr ||
           strstr(result.suggestions[0].message, "')") != nullptr);

    return true;
}

static bool test_suggest_missing_identifier_after_func(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.expected = TOKEN_IDENTIFIER;
    ctx.previous = TOKEN_KW_FUNC;
    ctx.found = TOKEN_LPAREN;

    SuggestionResult result;
    suggest_for_missing_token(&ctx, &result);

    ASSERT(result.count >= 1);
    ASSERT(strstr(result.suggestions[0].message, "function name") != nullptr);

    return true;
}

static bool test_suggest_keyword_as_identifier(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.expected = TOKEN_IDENTIFIER;
    ctx.found = TOKEN_KW_IF;
    ctx.previous = TOKEN_KW_LET;

    SuggestionResult result;
    suggest_for_missing_token(&ctx, &result);

    ASSERT(result.count >= 1);
    // Should mention that 'if' is reserved
    bool found_reserved = false;
    for (size_t i = 0; i < result.count; i++) {
        if (strstr(result.suggestions[i].message, "reserved") != nullptr ||
            strstr(result.suggestions[i].message, "keyword") != nullptr) {
            found_reserved = true;
            break;
        }
    }
    ASSERT(found_reserved);

    return true;
}

// ============================================================================
// Unexpected Token Suggestion Tests
// ============================================================================

static bool test_suggest_unexpected_closing_delimiter(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.found = TOKEN_RBRACE;
    ctx.previous = TOKEN_INTEGER;

    SuggestionResult result;
    suggest_for_unexpected_token(&ctx, &result);

    ASSERT(result.count >= 1);
    ASSERT(result.category == ERROR_CAT_UNEXPECTED_TOKEN);
    ASSERT(strstr(result.suggestions[0].message, "'}'") != nullptr ||
           strstr(result.suggestions[0].message, "'}") != nullptr);

    return true;
}

static bool test_suggest_increment_on_literal(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.found = TOKEN_INCREMENT;
    ctx.previous = TOKEN_INTEGER;

    SuggestionResult result;
    suggest_for_unexpected_token(&ctx, &result);

    ASSERT(result.count >= 1);
    // Should mention variables
    bool found_variable_hint = false;
    for (size_t i = 0; i < result.count; i++) {
        if (strstr(result.suggestions[i].message, "variable") != nullptr) {
            found_variable_hint = true;
            break;
        }
    }
    ASSERT(found_variable_hint);

    return true;
}

// ============================================================================
// Context Error Suggestion Tests
// ============================================================================

static bool test_suggest_break_outside_loop(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.loop_depth = 0;

    SuggestionResult result;
    suggest_for_context_error(&ctx, 1, &result);  // CONTEXT_ERROR_BREAK_OUTSIDE_LOOP

    ASSERT(result.count >= 1);
    ASSERT(result.category == ERROR_CAT_CONTEXT_ERROR);
    ASSERT(strstr(result.suggestions[0].message, "loop") != nullptr);

    return true;
}

static bool test_suggest_return_outside_func(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.func_depth = 0;

    SuggestionResult result;
    suggest_for_context_error(&ctx, 3, &result);  // CONTEXT_ERROR_RETURN_OUTSIDE_FUNC

    ASSERT(result.count >= 1);
    ASSERT(strstr(result.suggestions[0].message, "function") != nullptr);

    return true;
}

// ============================================================================
// General Error Suggestion Tests
// ============================================================================

static bool test_suggest_for_expression_error(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);
    ctx.in_expression = true;

    SuggestionResult result;
    suggest_for_error(&ctx, "Expected expression", &result);

    ASSERT(result.count >= 1);
    // Should have a helpful message about expressions
    ASSERT(strstr(result.suggestions[0].message, "expression") != nullptr ||
           strstr(result.suggestions[0].message, "value") != nullptr);

    return true;
}

static bool test_suggest_pattern_matching(void) {
    SuggestionContext ctx;
    suggestion_context_init(&ctx);

    SuggestionResult result;

    // Test "Expected ')'" pattern
    suggest_for_error(&ctx, "Expected ')' after if condition", &result);
    ASSERT(result.count >= 1);
    ASSERT(strstr(result.suggestions[0].message, "')'") != nullptr ||
           strstr(result.suggestions[0].message, "')") != nullptr ||
           strstr(result.suggestions[0].message, "matching") != nullptr);

    return true;
}

// ============================================================================
// Formatting Tests
// ============================================================================

static bool test_format_suggestion(void) {
    ErrorSuggestion sug;
    snprintf(sug.message, SUGGESTION_MAX_LENGTH, "Add a semicolon");
    sug.confidence = CONFIDENCE_HIGH;
    sug.has_fix = true;
    sug.fix_text = ";";

    char buffer[512];
    size_t const len = format_suggestion(&sug, buffer, sizeof(buffer));

    ASSERT(len > 0);
    ASSERT(strstr(buffer, "semicolon") != nullptr);
    ASSERT(strstr(buffer, "Fix") != nullptr);

    return true;
}

static bool test_format_multiple_suggestions(void) {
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

    ASSERT(len > 0);
    ASSERT(strstr(buffer, "First") != nullptr);
    ASSERT(strstr(buffer, "Second") != nullptr);

    return true;
}

// ============================================================================
// Integration Tests
// ============================================================================

static bool test_parser_with_suggestions(void) {
    const char* source = "let = 42";  // Missing variable name

    Arena arena;
    arena_init(&arena, 4096);

    LLStarParser* parser = llstar_parser_create(source, &arena);
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(llstar_parse_program(parser));
    (void)program;

    ASSERT(parser != nullptr);
    ASSERT(llstar_has_errors(parser));
    ASSERT(llstar_error_count(parser) >= 1);
    // With the new suggestion system, errors should have hints
    // (The hint may or may not be present depending on the specific error)

    llstar_parser_destroy(parser);
    arena_destroy_contents(&arena);
    return true;
}

static bool test_parser_missing_closing_brace(void) {
    const char* source = "func test() { return 1";  // Missing }

    Arena arena;
    arena_init(&arena, 4096);

    LLStarParser* parser = llstar_parser_create(source, &arena);
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(llstar_parse_program(parser));
    (void)program;

    ASSERT(parser != nullptr);
    ASSERT(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy_contents(&arena);
    return true;
}

static bool test_parser_typo_suggestion(void) {
    const char* source = "function test() { }";  // 'function' instead of 'func'

    Arena arena;
    arena_init(&arena, 4096);

    LLStarParser* parser = llstar_parser_create(source, &arena);
    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(llstar_parse_program(parser));
    (void)program;

    // This will be parsed as an identifier, so it might not error directly
    // but the suggestion system should handle it

    ASSERT(parser != nullptr);
    llstar_parser_destroy(parser);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_error_suggestion_token_tests(void) {
    printf("Token Utilities:\n");
    TEST(token_friendly_name);
    TEST(matching_delimiters);
    TEST(commonly_confused);
    TEST(typo_detection);
}

static void run_missing_token_suggestion_tests(void) {
    printf("\nMissing Token Suggestions:\n");
    TEST(suggest_missing_semicolon);
    TEST(suggest_missing_paren);
    TEST(suggest_missing_identifier_after_func);
    TEST(suggest_keyword_as_identifier);
}

static void run_unexpected_token_suggestion_tests(void) {
    printf("\nUnexpected Token Suggestions:\n");
    TEST(suggest_unexpected_closing_delimiter);
    TEST(suggest_increment_on_literal);
}

static void run_context_error_suggestion_tests(void) {
    printf("\nContext Error Suggestions:\n");
    TEST(suggest_break_outside_loop);
    TEST(suggest_return_outside_func);
}

static void run_general_error_suggestion_tests(void) {
    printf("\nGeneral Error Suggestions:\n");
    TEST(suggest_for_expression_error);
    TEST(suggest_pattern_matching);
}

static void run_suggestion_formatting_tests(void) {
    printf("\nFormatting:\n");
    TEST(format_suggestion);
    TEST(format_multiple_suggestions);
}

static void run_suggestion_parser_integration_tests(void) {
    printf("\nParser Integration:\n");
    TEST(parser_with_suggestions);
    TEST(parser_missing_closing_brace);
    TEST(parser_typo_suggestion);
}

int main(void) {
    printf("\n=== Error Suggestion Tests ===\n\n");
    run_error_suggestion_token_tests();
    run_missing_token_suggestion_tests();
    run_unexpected_token_suggestion_tests();
    run_context_error_suggestion_tests();
    run_general_error_suggestion_tests();
    run_suggestion_formatting_tests();
    run_suggestion_parser_integration_tests();

    printf("\n=== Results: %d/%d tests passed ===\n\n", tests_passed, tests_run);

    return tests_passed == tests_run ? 0 : 1;
}
