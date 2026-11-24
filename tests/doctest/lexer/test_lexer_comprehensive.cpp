// Comprehensive lexer tests for vjlanguage
// Additional edge cases and coverage tests
#include "doctest/doctest.h"
#include "vj/token.hpp"
#include "vj/lexer.hpp"

#include <cstring>

// Helper to check if token matches expected
static bool token_matches(const Token* actual, VJTokenType expected_type, const char* expected_lexeme) {
    if (actual->type != expected_type) return false;
    if (actual->length != strlen(expected_lexeme)) return false;
    return memcmp(actual->lexeme, expected_lexeme, actual->length) == 0;
}

// ============================================
// Additional Keyword Tests
// ============================================

TEST_CASE("test_all_keywords") {
    const char* source = "if else elif while for in break continue return "
                         "func fn struct enum impl interface type let mut const "
                         "true false null undefined import export from as "
                         "pub mod use try catch finally throw typeof instanceof new delete this super "
                         "operator comptime macro match get set static readonly defer";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {
        TOKEN_KW_IF,       TOKEN_KW_ELSE,     TOKEN_KW_ELIF,      TOKEN_KW_WHILE,
        TOKEN_KW_FOR,      TOKEN_KW_IN,       TOKEN_KW_BREAK,     TOKEN_KW_CONTINUE,
        TOKEN_KW_RETURN,   TOKEN_KW_FUNC,     TOKEN_KW_FN,        TOKEN_KW_STRUCT,
        TOKEN_KW_ENUM,     TOKEN_KW_IMPL,     TOKEN_KW_INTERFACE, TOKEN_KW_TYPE,
        TOKEN_KW_LET,      TOKEN_KW_MUT,      TOKEN_KW_CONST,     TOKEN_KW_TRUE,
        TOKEN_KW_FALSE,    TOKEN_KW_NULL,     TOKEN_KW_UNDEFINED, TOKEN_KW_IMPORT,
        TOKEN_KW_EXPORT,   TOKEN_KW_FROM,     TOKEN_KW_AS,        TOKEN_KW_PUB,
        TOKEN_KW_MOD,      TOKEN_KW_USE,      TOKEN_KW_TRY,       TOKEN_KW_CATCH,
        TOKEN_KW_FINALLY,  TOKEN_KW_THROW,    TOKEN_KW_TYPEOF,    TOKEN_KW_INSTANCEOF,
        TOKEN_KW_NEW,      TOKEN_KW_DELETE,   TOKEN_KW_THIS,      TOKEN_KW_SUPER,
        TOKEN_KW_OPERATOR, TOKEN_KW_COMPTIME, TOKEN_KW_MACRO,     TOKEN_KW_MATCH,
        TOKEN_KW_GET,      TOKEN_KW_SET,      TOKEN_KW_STATIC,    TOKEN_KW_READONLY,
        TOKEN_KW_DEFER};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "Keyword mismatch");
    }

    Token const eof = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(eof.type == TOKEN_EOF, "Expected EOF");

}

TEST_CASE("test_keyword_like_identifiers") {
    // Identifiers that start with keywords but aren't keywords
    const char* source = "iffy elseif whileLoop forEach function letter mutable constant";
    Lexer lexer;
    lexer_init(&lexer, source);

    const char* const expected[] = {"iffy",     "elseif", "whileLoop", "forEach",
                                          "function", "letter", "mutable",   "constant"};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, expected[i]), "Expected identifier");
    }

}

TEST_CASE("test_future_reserved_words_are_identifiers") {
    const char* source = "async await class package private";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token const async_token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&async_token, TOKEN_KW_ASYNC, "async"),
                    "Implemented async keyword should be tokenized as a keyword");
    Token const await_token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&await_token, TOKEN_KW_AWAIT, "await"),
                    "Implemented await keyword should be tokenized as a keyword");

    const char* const future_reserved[] = {"class", "package", "private"};
    for (size_t i = 0; i < sizeof(future_reserved) / sizeof(future_reserved[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, future_reserved[i]),
                        "Future reserved word should remain an identifier until implemented");
    }

    REQUIRE_MESSAGE(lexer_next_token(&lexer).type == TOKEN_EOF, "Expected EOF");
}

// ============================================
// Number Edge Cases
// ============================================

TEST_CASE("test_integer_edge_cases") {
    const char* source = "0 1 9 10 99 100 999 1000 2147483647";
    Lexer lexer;
    lexer_init(&lexer, source);

    const char* const expected[] = {"0",   "1",   "9",    "10",        "99",
                                          "100", "999", "1000", "2147483647"};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token_matches(&token, TOKEN_INTEGER, expected[i]), "Integer mismatch");
    }

}

TEST_CASE("test_float_edge_cases") {
    const char* source = "0.0 1.0 0.1 0.01 1.23456789 1e10 1E10 1e+10 1e-10 1.0e10 1.5e+5 0.5e-3";
    Lexer lexer;
    lexer_init(&lexer, source);

    const char* const expected[] = {"0.0",        "1.0",    "0.1",    "0.01",
                                          "1.23456789", "1e10",   "1E10",   "1e+10",
                                          "1e-10",      "1.0e10", "1.5e+5", "0.5e-3"};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token_matches(&token, TOKEN_FLOAT, expected[i]), "Float mismatch");
    }

}

TEST_CASE("test_malformed_numeric_literals") {
    const char* source = "1e 1e+ 0x 0b102 0o89 1__2 1_ 0x_1";
    Lexer lexer;
    lexer_init(&lexer, source);

    for (int i = 0; i < 8; i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == TOKEN_ERROR, "Malformed numeric literal should be rejected");
    }
}

TEST_CASE("test_hex_edge_cases") {
    const char* source = "0x0 0xf 0xF 0x00 0xff 0xFF 0x123abc 0xABCDEF";
    Lexer lexer;
    lexer_init(&lexer, source);

    const char* const expected[] = {"0x0",  "0xf",  "0xF",      "0x00",
                                          "0xff", "0xFF", "0x123abc", "0xABCDEF"};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token_matches(&token, TOKEN_HEX, expected[i]), "Hex mismatch");
    }

}

TEST_CASE("test_binary_edge_cases") {
    const char* source = "0b0 0b1 0b00 0b11 0b0101 0b1111_0000";
    Lexer lexer;
    lexer_init(&lexer, source);

    const char* const expected[] = {"0b0", "0b1", "0b00", "0b11", "0b0101", "0b1111_0000"};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token_matches(&token, TOKEN_BINARY, expected[i]), "Binary mismatch");
    }

}

TEST_CASE("test_octal_edge_cases") {
    const char* source = "0o0 0o7 0o00 0o77 0o123 0o777";
    Lexer lexer;
    lexer_init(&lexer, source);

    const char* const expected[] = {"0o0", "0o7", "0o00", "0o77", "0o123", "0o777"};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token_matches(&token, TOKEN_OCTAL, expected[i]), "Octal mismatch");
    }

}

TEST_CASE("test_numbers_with_underscores") {
    const char* source = "1_000 1_000_000 0xFF_FF 0b1010_1010";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_INTEGER, "1_000"), "Expected 1_000");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_INTEGER, "1_000_000"), "Expected 1_000_000");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_HEX, "0xFF_FF"), "Expected 0xFF_FF");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_BINARY, "0b1010_1010"), "Expected 0b1010_1010");

}

// ============================================
// String Edge Cases
// ============================================

TEST_CASE("test_empty_string") {
    const char* source = "\"\" ''";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_STRING, "\"\""), "Expected empty double-quoted string");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_STRING, "''"), "Expected empty single-quoted string");

}

TEST_CASE("test_string_escapes") {
    const char* source = "\"\\n\" \"\\t\" \"\\r\" \"\\\\\" \"\\\"\" \"\\0\"";
    Lexer lexer;
    lexer_init(&lexer, source);

    const char* const expected[] = {"\"\\n\"",  "\"\\t\"",  "\"\\r\"",
                                          "\"\\\\\"", "\"\\\"\"", "\"\\0\""};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token_matches(&token, TOKEN_STRING, expected[i]), "Escape sequence mismatch");
    }

}

TEST_CASE("test_string_with_spaces") {
    const char* source = "\"hello world\" \"  spaces  \"";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_STRING, "\"hello world\""), "Expected string with space");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_STRING, "\"  spaces  \""),
                    "Expected string with multiple spaces");

}

TEST_CASE("test_mixed_quote_strings") {
    const char* source = "\"it's\" 'say \"hi\"'";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_STRING, "\"it's\""),
                    "Expected double-quoted with apostrophe");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_STRING, "'say \"hi\"'"),
                    "Expected single-quoted with double quotes");

}

TEST_CASE("test_single_character_literal") {
    Lexer lexer;
    lexer_init(&lexer, "'a' 'world'");

    Token const character = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&character, TOKEN_CHAR, "'a'"),
                    "Single raw byte literal should emit TOKEN_CHAR");

    Token const string = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&string, TOKEN_STRING, "'world'"),
                    "Long single-quoted text should remain TOKEN_STRING");
}

// ============================================
// Operator Edge Cases
// ============================================

TEST_CASE("test_bitwise_operators") {
    const char* source = "& | ^ ~ << >>";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {TOKEN_BIT_AND, TOKEN_BIT_OR,     TOKEN_BIT_XOR,
                                    TOKEN_BIT_NOT, TOKEN_LEFT_SHIFT, TOKEN_RIGHT_SHIFT};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "Bitwise operator mismatch");
    }

}

TEST_CASE("test_operator_sequences") {
    // Test operators that could be confused
    const char* source = "++ + += -- - -= ** * *= == = != !";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {
        TOKEN_INCREMENT,    TOKEN_PLUS,      TOKEN_PLUS_ASSIGN, TOKEN_DECREMENT,   TOKEN_MINUS,
        TOKEN_MINUS_ASSIGN, TOKEN_POWER,     TOKEN_STAR,        TOKEN_STAR_ASSIGN, TOKEN_EQUAL,
        TOKEN_ASSIGN,       TOKEN_NOT_EQUAL, TOKEN_NOT};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "Operator sequence mismatch");
    }

}

TEST_CASE("test_comparison_operators") {
    const char* source = "< <= > >= == !=";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {TOKEN_LESS,          TOKEN_LESS_EQUAL, TOKEN_GREATER,
                                    TOKEN_GREATER_EQUAL, TOKEN_EQUAL,      TOKEN_NOT_EQUAL};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "Comparison operator mismatch");
    }

}

TEST_CASE("test_special_delimiters") {
    const char* source = "? @";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_QUESTION, "Expected '?'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_AT, "Expected '@'");

}

// ============================================
// Comment Edge Cases
// ============================================

TEST_CASE("test_comment_at_end_of_file") {
    const char* source = "foo // comment at end";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected 'foo'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_EOF, "Expected EOF after trailing comment");

}

TEST_CASE("test_empty_block_comment") {
    const char* source = "foo /**/ bar";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected 'foo'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "bar"), "Expected 'bar'");

}

TEST_CASE("test_comment_with_stars") {
    const char* source = "foo /* ** */ bar";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected 'foo'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "bar"), "Expected 'bar'");

}

// ============================================
// Whitespace Handling
// ============================================

TEST_CASE("test_whitespace_variations") {
    const char* source = "foo   bar\t\tbaz\n\nqux";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected 'foo'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "bar"), "Expected 'bar'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "baz"), "Expected 'baz'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_NEWLINE, "Expected newline");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "qux"), "Expected 'qux'");

}

TEST_CASE("test_empty_source") {
    const char* source = "";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token const token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_EOF, "Expected EOF for empty source");

}

TEST_CASE("test_only_whitespace") {
    const char* source = "   \t\t\n\n   ";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token const token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_EOF, "Expected EOF for whitespace-only source");

}

TEST_CASE("test_only_comments") {
    const char* source = "// comment\n/* another */";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token const token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_EOF, "Expected EOF for comment-only source");

}

// ============================================
// Complex Expressions
// ============================================

TEST_CASE("test_function_declaration") {
    const char* source = "func add(a, b) { return a + b }";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {
        TOKEN_KW_FUNC,    TOKEN_IDENTIFIER, TOKEN_LPAREN, TOKEN_IDENTIFIER, TOKEN_COMMA,
        TOKEN_IDENTIFIER, TOKEN_RPAREN,     TOKEN_LBRACE, TOKEN_KW_RETURN,  TOKEN_IDENTIFIER,
        TOKEN_PLUS,       TOKEN_IDENTIFIER, TOKEN_RBRACE};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "Function declaration token mismatch");
    }

}

TEST_CASE("test_if_else_statement") {
    const char* source = "if (x > 0) { y = 1 } else { y = -1 }";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {
        TOKEN_KW_IF,  TOKEN_LPAREN,  TOKEN_IDENTIFIER, TOKEN_GREATER,    TOKEN_INTEGER,
        TOKEN_RPAREN, TOKEN_LBRACE,  TOKEN_IDENTIFIER, TOKEN_ASSIGN,     TOKEN_INTEGER,
        TOKEN_RBRACE, TOKEN_KW_ELSE, TOKEN_LBRACE,     TOKEN_IDENTIFIER, TOKEN_ASSIGN,
        TOKEN_MINUS,  TOKEN_INTEGER, TOKEN_RBRACE};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "If-else statement token mismatch");
    }

}

TEST_CASE("test_for_loop") {
    const char* source = "for i = 0; i < 10; i++ { println(i) }";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {
        TOKEN_KW_FOR,     TOKEN_IDENTIFIER, TOKEN_ASSIGN,     TOKEN_INTEGER,   TOKEN_SEMICOLON,
        TOKEN_IDENTIFIER, TOKEN_LESS,       TOKEN_INTEGER,    TOKEN_SEMICOLON, TOKEN_IDENTIFIER,
        TOKEN_INCREMENT,  TOKEN_LBRACE,     TOKEN_IDENTIFIER, TOKEN_LPAREN,    TOKEN_IDENTIFIER,
        TOKEN_RPAREN,     TOKEN_RBRACE};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "For loop token mismatch");
    }

}

TEST_CASE("test_method_chain") {
    const char* source = "obj.method1().method2(arg).field";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {TOKEN_IDENTIFIER, TOKEN_DOT,    TOKEN_IDENTIFIER,
                                    TOKEN_LPAREN,     TOKEN_RPAREN, TOKEN_DOT,
                                    TOKEN_IDENTIFIER, TOKEN_LPAREN, TOKEN_IDENTIFIER,
                                    TOKEN_RPAREN,     TOKEN_DOT,    TOKEN_IDENTIFIER};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "Method chain token mismatch");
    }

}

TEST_CASE("test_array_access") {
    const char* source = "arr[0] matrix[i][j] nested[a + b]";
    Lexer lexer;
    lexer_init(&lexer, source);

    VJTokenType const expected[] = {
        TOKEN_IDENTIFIER, TOKEN_LBRACKET,   TOKEN_INTEGER,  TOKEN_RBRACKET,   TOKEN_IDENTIFIER,
        TOKEN_LBRACKET,   TOKEN_IDENTIFIER, TOKEN_RBRACKET, TOKEN_LBRACKET,   TOKEN_IDENTIFIER,
        TOKEN_RBRACKET,   TOKEN_IDENTIFIER, TOKEN_LBRACKET, TOKEN_IDENTIFIER, TOKEN_PLUS,
        TOKEN_IDENTIFIER, TOKEN_RBRACKET};

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE(token.type == expected[i], "Array access token mismatch");
    }

}

// ============================================
// Error Cases
// ============================================

TEST_CASE("test_unterminated_block_comment") {
    // Unterminated block comments should return TOKEN_ERROR
    const char* source = "foo /* unterminated";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected 'foo'");

    // New behavior: returns TOKEN_ERROR for unterminated block comment
    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_ERROR, "Expected TOKEN_ERROR for unterminated block comment");

}

TEST_CASE("test_invalid_character") {
    const char* source = "foo $ bar";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "foo"), "Expected 'foo'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_ERROR, "Expected error for invalid character '$'");

}

// ============================================
// Location Tracking
// ============================================

TEST_CASE("test_multiline_location_tracking") {
    const char* source = "a\nb\nc";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.location.line == 1, "First token line");

    lexer_next_token(&lexer); // NEWLINE

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.location.line == 2, "Second token line");

    lexer_next_token(&lexer); // NEWLINE

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.location.line == 3, "Third token line");

}

TEST_CASE("test_column_tracking") {
    const char* source = "ab cd ef";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.location.column == 1, "First token column");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.location.column == 4, "Second token column");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.location.column == 7, "Third token column");

}

// ============================================
// Semicolon Insertion Tests
// ============================================

TEST_CASE("test_no_semicolon_after_operators") {
    const char* source = "a +\nb";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "a"), "Expected 'a'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_PLUS, "Expected '+'");

    // No NEWLINE should be inserted after '+'
    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_IDENTIFIER, "b"), "Expected 'b' without newline");

}

TEST_CASE("test_semicolon_after_return") {
    const char* source = "return\n42";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_KW_RETURN, "Expected 'return'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_NEWLINE, "Expected auto-inserted newline after return");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token_matches(&token, TOKEN_INTEGER, "42"), "Expected '42'");

}

TEST_CASE("test_semicolon_after_break_continue") {
    const char* source = "break\ncontinue\n";
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_KW_BREAK, "Expected 'break'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_NEWLINE, "Expected newline after break");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_KW_CONTINUE, "Expected 'continue'");

    token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_NEWLINE, "Expected newline after continue");

}
