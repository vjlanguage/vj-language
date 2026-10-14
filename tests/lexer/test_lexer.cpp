// Lexer tests for vjlanguage
#include "test.h"
#include "vj/token.hpp"
#include "vj/lexer.hpp"

#include <cstring>


// Helper function to create a token for comparison
[[maybe_unused]] static Token make_expected_token(VJTokenType type, const char* lexeme, size_t line, size_t column) {
    Token token;
    token.type = type;
    token.lexeme = lexeme;
    token.length = strlen(lexeme);
    token.location.line = line;
    token.location.column = column;
    token.location.offset = 0;
    return token;
}

// Helper to check if token matches expected
static bool token_matches(const Token* actual, VJTokenType expected_type, const char* expected_lexeme) {
    if (actual->type != expected_type) return false;
    if (actual->length != strlen(expected_lexeme)) return false;
    return memcmp(actual->lexeme, expected_lexeme, actual->length) == 0;
}

static bool lexer_matches_types(const char* source, const VJTokenType* expected, size_t count) {
    Lexer lexer;
    lexer_init(&lexer, source);
    for (size_t i = 0; i < count; ++i) {
        Token const token = lexer_next_token(&lexer);
        if (token.type != expected[i]) return false;
    }
    return true;
}

TEST(test_keywords) {
    const char* source = "if else while for func let mut const return break continue";
    VJTokenType const expected[] = {TOKEN_KW_IF, TOKEN_KW_ELSE, TOKEN_KW_WHILE, TOKEN_KW_FOR,
                                    TOKEN_KW_FUNC, TOKEN_KW_LET, TOKEN_KW_MUT, TOKEN_KW_CONST,
                                    TOKEN_KW_RETURN, TOKEN_KW_BREAK, TOKEN_KW_CONTINUE};
    ASSERT(lexer_matches_types(source, expected, sizeof(expected) / sizeof(expected[0])),
           "Expected all keyword tokens");

    TEST_PASS();
}

TEST(test_identifiers) {
    const char* source = "foo bar_baz camelCase snake_case _private __internal";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected identifier 'foo'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "bar_baz"), "Expected identifier 'bar_baz'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "camelCase"), "Expected identifier 'camelCase'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "snake_case"), "Expected identifier 'snake_case'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "_private"), "Expected identifier '_private'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "__internal"), "Expected identifier '__internal'");

    TEST_PASS();
}

TEST(test_utf8_identifiers) {
    const char* source = "变量 переменная variable";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Expected UTF-8 identifier");
    ASSERT(token.length == 6, "UTF-8 identifier should have 6 bytes");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Expected Cyrillic identifier");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "variable"), "Expected ASCII identifier");

    TEST_PASS();
}

TEST(test_integers) {
    const char* source = "0 42 123 1_000_000";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_INTEGER, "0"), "Expected integer '0'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_INTEGER, "42"), "Expected integer '42'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_INTEGER, "123"), "Expected integer '123'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_INTEGER, "1_000_000"), "Expected integer '1_000_000'");

    TEST_PASS();
}

TEST(test_floats) {
    const char* source = "3.14 2.5e10 1.0E-5 0.123";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_FLOAT, "3.14"), "Expected float '3.14'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_FLOAT, "2.5e10"), "Expected float '2.5e10'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_FLOAT, "1.0E-5"), "Expected float '1.0E-5'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_FLOAT, "0.123"), "Expected float '0.123'");

    TEST_PASS();
}

TEST(test_hex_numbers) {
    const char* source = "0xFF 0x1A2B 0xDEADBEEF";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_HEX, "0xFF"), "Expected hex '0xFF'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_HEX, "0x1A2B"), "Expected hex '0x1A2B'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_HEX, "0xDEADBEEF"), "Expected hex '0xDEADBEEF'");

    TEST_PASS();
}

TEST(test_binary_numbers) {
    const char* source = "0b0 0b1010 0b11110000";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_BINARY, "0b0"), "Expected binary '0b0'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_BINARY, "0b1010"), "Expected binary '0b1010'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_BINARY, "0b11110000"), "Expected binary '0b11110000'");

    TEST_PASS();
}

TEST(test_octal_numbers) {
    const char* source = "0o755 0o644 0o777";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_OCTAL, "0o755"), "Expected octal '0o755'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_OCTAL, "0o644"), "Expected octal '0o644'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_OCTAL, "0o777"), "Expected octal '0o777'");

    TEST_PASS();
}

TEST(test_strings) {
    const char* source = "\"hello\" \"world\\n\" 'single' \"escape\\\"quote\"";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_STRING, "\"hello\""), "Expected string \"hello\"");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_STRING, "\"world\\n\""), "Expected string with newline");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_STRING, "'single'"), "Expected single-quoted string");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_STRING, "\"escape\\\"quote\""), "Expected escaped quote");

    TEST_PASS();
}

TEST(test_operators) {
    const char* source = "+ - * / % == != < > <= >= && || !";
    VJTokenType const expected[] = {TOKEN_PLUS, TOKEN_MINUS, TOKEN_STAR, TOKEN_SLASH, TOKEN_MODULO,
                                    TOKEN_EQUAL, TOKEN_NOT_EQUAL, TOKEN_LESS, TOKEN_GREATER,
                                    TOKEN_LESS_EQUAL, TOKEN_GREATER_EQUAL, TOKEN_AND, TOKEN_OR,
                                    TOKEN_NOT};
    ASSERT(lexer_matches_types(source, expected, sizeof(expected) / sizeof(expected[0])),
           "Expected all operator tokens");

    TEST_PASS();
}

TEST(test_compound_operators) {
    const char* source = "+= -= *= /= %= ++ -- **";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_PLUS_ASSIGN, "Expected '+='");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_MINUS_ASSIGN, "Expected '-='");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_STAR_ASSIGN, "Expected '*='");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_SLASH_ASSIGN, "Expected '/='");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_MODULO_ASSIGN, "Expected '%='");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_INCREMENT, "Expected '++'");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_DECREMENT, "Expected '--'");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_POWER, "Expected '**'");

    TEST_PASS();
}

TEST(test_delimiters) {
    const char* source = "( ) { } [ ] ; : , . -> ::";
    VJTokenType const expected[] = {TOKEN_LPAREN, TOKEN_RPAREN, TOKEN_LBRACE, TOKEN_RBRACE,
                                    TOKEN_LBRACKET, TOKEN_RBRACKET, TOKEN_SEMICOLON, TOKEN_COLON,
                                    TOKEN_COMMA, TOKEN_DOT, TOKEN_ARROW, TOKEN_SCOPE};
    ASSERT(lexer_matches_types(source, expected, sizeof(expected) / sizeof(expected[0])),
           "Expected all delimiter tokens");

    TEST_PASS();
}

TEST(test_line_comments) {
    const char* source = "foo // this is a comment\nbar";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected 'foo'");
    
    // Should get semicolon insertion (NEWLINE) after foo
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_NEWLINE, "Expected NEWLINE after identifier");
    
    // Comment should be skipped
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "bar"), "Expected 'bar' after comment");

    TEST_PASS();
}

TEST(test_block_comments) {
    const char* source = "foo /* block comment */ bar /* multi\nline\ncomment */ baz";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected 'foo'");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "bar"), "Expected 'bar' after block comment");
    
    token = lexer_next_token(&lexer);
    ASSERT(token_matches(&token, TOKEN_IDENTIFIER, "baz"), "Expected 'baz' after multi-line comment");

    TEST_PASS();
}

TEST(test_semicolon_insertion) {
    const char* source = "let x = 42\nlet y = 10\n";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    // let x = 42
    lexer_next_token(&lexer); // let
    lexer_next_token(&lexer); // x
    lexer_next_token(&lexer); // =
    token = lexer_next_token(&lexer); // 42
    ASSERT_EQ(token.type, TOKEN_INTEGER, "Expected integer");
    
    // Should insert semicolon
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_NEWLINE, "Expected auto-inserted semicolon (newline)");
    
    // let y = 10
    lexer_next_token(&lexer); // let
    lexer_next_token(&lexer); // y
    lexer_next_token(&lexer); // =
    token = lexer_next_token(&lexer); // 10
    ASSERT_EQ(token.type, TOKEN_INTEGER, "Expected integer");
    
    // Should insert semicolon
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_NEWLINE, "Expected auto-inserted semicolon (newline)");

    TEST_PASS();
}

TEST(test_location_tracking) {
    const char* source = "foo\nbar";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.location.line, 1, "First token should be on line 1");
    ASSERT_EQ(token.location.column, 1, "First token should be at column 1");
    
    // Skip NEWLINE token (semicolon insertion)
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_NEWLINE, "Expected NEWLINE token");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.location.line, 2, "Second token should be on line 2");
    ASSERT_EQ(token.location.column, 1, "Second token should be at column 1");

    TEST_PASS();
}

TEST(test_unterminated_string) {
    const char* source = "\"unterminated";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token const token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_ERROR, "Expected error for unterminated string");

    TEST_PASS();
}

static void run_lexer_literal_tests(void) {
    RUN_TEST(test_keywords);
    RUN_TEST(test_identifiers);
    RUN_TEST(test_utf8_identifiers);
    RUN_TEST(test_integers);
    RUN_TEST(test_floats);
    RUN_TEST(test_hex_numbers);
    RUN_TEST(test_binary_numbers);
    RUN_TEST(test_octal_numbers);
    RUN_TEST(test_strings);
}

static void run_lexer_operator_tests(void) {
    RUN_TEST(test_operators);
    RUN_TEST(test_compound_operators);
    RUN_TEST(test_delimiters);
    RUN_TEST(test_line_comments);
    RUN_TEST(test_block_comments);
}

static void run_lexer_state_tests(void) {
    RUN_TEST(test_semicolon_insertion);
    RUN_TEST(test_location_tracking);
    RUN_TEST(test_unterminated_string);
}

int main(void) {
    TEST_SUITE_BEGIN("Lexer Tests");
    run_lexer_literal_tests();
    run_lexer_operator_tests();
    run_lexer_state_tests();
    TEST_SUITE_END();
}
