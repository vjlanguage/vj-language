// String interpolation lexer test
#include "../test.h"
#include "vj/token.hpp"
#include "vj/lexer.hpp"

#include <cstring>
#include <cstdio>

TEST(test_basic_interpolation) {
    const char* source = "\"Hello, ${name}!\"";
    
    Lexer lexer;
    lexer_init(&lexer, source);
    
    Token token;
    
    // Token 1: STRING_PART - "Hello, "
    token = lexer_next_token(&lexer);
    printf("Token 1: %s '%.*s'\n", token_type_to_string(token.type), (int)token.length, token.lexeme);
    ASSERT_EQ(token.type, TOKEN_STRING_PART, "Expected STRING_PART");
    
    // Token 2: INTERP_START - ${
    token = lexer_next_token(&lexer);
    printf("Token 2: %s '%.*s'\n", token_type_to_string(token.type), (int)token.length, token.lexeme);
    ASSERT_EQ(token.type, TOKEN_INTERP_START, "Expected INTERP_START");
    
    // Token 3: IDENTIFIER - name
    token = lexer_next_token(&lexer);
    printf("Token 3: %s '%.*s'\n", token_type_to_string(token.type), (int)token.length, token.lexeme);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Expected IDENTIFIER");
    
    // Token 4: INTERP_END - }
    token = lexer_next_token(&lexer);
    printf("Token 4: %s '%.*s'\n", token_type_to_string(token.type), (int)token.length, token.lexeme);
    ASSERT_EQ(token.type, TOKEN_INTERP_END, "Expected INTERP_END");
    
    // Token 5: STRING (continuation) - !"
    token = lexer_continue_string(&lexer);
    printf("Token 5: %s '%.*s'\n", token_type_to_string(token.type), (int)token.length, token.lexeme);
    ASSERT_EQ(token.type, TOKEN_STRING, "Expected STRING (final part)");
    
    // Token 6: EOF
    token = lexer_next_token(&lexer);
    printf("Token 6: %s '%.*s'\n", token_type_to_string(token.type), (int)token.length, token.lexeme);
    ASSERT_EQ(token.type, TOKEN_EOF, "Expected EOF");
}

static void assert_first_interpolation(Lexer* lexer) {
    Token token;
    // "Sum: "
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_STRING_PART, "Expected STRING_PART");
    
    // ${
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_INTERP_START, "Expected INTERP_START");
    
    // a
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Expected IDENTIFIER");
    
    // +
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_PLUS, "Expected PLUS");
    
    // b
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Expected IDENTIFIER");
    
    // }
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_INTERP_END, "Expected INTERP_END");
}

static void assert_second_interpolation(Lexer* lexer) {
    Token token;
    // ", Product: "
    token = lexer_continue_string(lexer);
    ASSERT_EQ(token.type, TOKEN_STRING_PART, "Expected STRING_PART");
    
    // ${
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_INTERP_START, "Expected INTERP_START");
    
    // a
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Expected IDENTIFIER");
    
    // *
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_STAR, "Expected STAR");
    
    // b
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Expected IDENTIFIER");
    
    // }
    token = lexer_next_token(lexer);
    ASSERT_EQ(token.type, TOKEN_INTERP_END, "Expected INTERP_END");
    
    // " (final)
    token = lexer_continue_string(lexer);
    ASSERT_EQ(token.type, TOKEN_STRING, "Expected STRING");
}

TEST(test_multiple_interpolations) {
    const char* source = "\"Sum: ${a + b}, Product: ${a * b}\"";
    Lexer lexer;
    lexer_init(&lexer, source);
    assert_first_interpolation(&lexer);
    assert_second_interpolation(&lexer);
    Token token;
    // EOF
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_EOF, "Expected EOF");
}

TEST(test_nested_braces) {
    const char* source = "\"Result: ${array[0]}\"";
    
    Lexer lexer;
    lexer_init(&lexer, source);
    
    Token token;
    
    // "Result: "
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_STRING_PART, "Expected STRING_PART");
    
    // ${
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_INTERP_START, "Expected INTERP_START");
    
    // array
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Expected IDENTIFIER");
    
    // [
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_LBRACKET, "Expected LBRACKET");
    
    // 0
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_INTEGER, "Expected INTEGER");
    
    // ]
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_RBRACKET, "Expected RBRACKET");
    
    // }
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_INTERP_END, "Expected INTERP_END");
    
    // " (final)
    token = lexer_continue_string(&lexer);
    ASSERT_EQ(token.type, TOKEN_STRING, "Expected STRING");
    
    // EOF
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_EOF, "Expected EOF");
}

int main(void) {
    TEST_SUITE_BEGIN("String Interpolation Lexer Tests");
    RUN_TEST(test_basic_interpolation);
    RUN_TEST(test_multiple_interpolations);
    RUN_TEST(test_nested_braces);
    TEST_SUITE_END();
}
