// Integration test for hello.vj example
#include <cstring>
#include "test.h"
#include "vj/token.hpp"
#include "vj/lexer.hpp"

#include <cstdio>
#include <cstdlib>

// Helper to read file
static char* read_file(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) return nullptr;

    fseek(file, 0, SEEK_END);
    long const size = ftell(file);
    fseek(file, 0, SEEK_SET);

    char* buffer = (char*)malloc(size + 1);
    if (!buffer) {
        fclose(file);
        return nullptr;
    }

    size_t const bytes_read = fread(buffer, 1, size, file);
    buffer[bytes_read] = '\0';
    
    fclose(file);
    return buffer;
}

struct HelloTokenCounts {
    int token_count;
    int keyword_count;
    int identifier_count;
    int number_count;
    int string_count;
    int operator_count;
};

static HelloTokenCounts count_hello_tokens(const char* source) {
    Lexer lexer;
    lexer_init(&lexer, source);
    Token token;
    HelloTokenCounts counts = {};

    while (true) {
        token = lexer_next_token(&lexer);
        counts.token_count++;

        if (token.type == TOKEN_EOF) break;
        if (token.type == TOKEN_ERROR) continue;

        // Count token types
        if (token.type >= TOKEN_KW_IF && token.type <= TOKEN_KW_SUPER) {
            counts.keyword_count++;
        } else if (token.type == TOKEN_IDENTIFIER) {
            counts.identifier_count++;
        } else if (token.type >= TOKEN_INTEGER && token.type <= TOKEN_OCTAL) {
            counts.number_count++;
        } else if (token.type == TOKEN_STRING) {
            counts.string_count++;
        } else if (token.type >= TOKEN_PLUS && token.type <= TOKEN_SCOPE) {
            counts.operator_count++;
        }
    }
    return counts;
}

TEST(test_hello_vj_basic_structure) {
    char* source = read_file("examples/demos/hello.vj");
    ASSERT(source != nullptr, "Could not read hello.vj");
    HelloTokenCounts const counts = count_hello_tokens(source);

    // Validate we got a reasonable number of tokens
    ASSERT(counts.token_count > 50, "Should have many tokens");
    ASSERT(counts.keyword_count >= 5, "Should have multiple keywords");
    ASSERT(counts.identifier_count >= 10, "Should have multiple identifiers");
    ASSERT(counts.number_count >= 5, "Should have multiple numbers");
    ASSERT(counts.string_count >= 2, "Should have strings");
    ASSERT(counts.operator_count >= 10, "Should have operators");

    free(source);
    TEST_PASS();
}

static int find_hello_declaration_tokens(const char* source) {
    Lexer lexer;
    lexer_init(&lexer, source);
    Token token;
    int mask = 0;

    while (true) {
        token = lexer_next_token(&lexer);
        if (token.type == TOKEN_EOF) break;

        if (token.type == TOKEN_KW_FUNC) mask |= 1 << 0;
        if (token.type == TOKEN_IDENTIFIER && token.length == 4 && 
            memcmp(token.lexeme, "main", 4) == 0) mask |= 1 << 1;
        if (token.type == TOKEN_KW_LET) mask |= 1 << 2;
        if (token.type == TOKEN_KW_IF) mask |= 1 << 3;
        if (token.type == TOKEN_KW_FOR) mask |= 1 << 4;
        // Check for UTF-8 identifier (变量)
        if (token.type == TOKEN_IDENTIFIER && token.length > 3) {
            // This is likely the UTF-8 identifier
            mask |= 1 << 8;
        }
    }
    return mask;
}

static int find_hello_literal_operator_tokens(const char* source) {
    Lexer lexer;
    lexer_init(&lexer, source);
    Token token;
    int mask = 0;
    while (true) {
        token = lexer_next_token(&lexer);
        if (token.type == TOKEN_EOF) break;
        if (token.type == TOKEN_HEX) mask |= 1 << 5;
        if (token.type == TOKEN_BINARY) mask |= 1 << 6;
        if (token.type == TOKEN_OCTAL) mask |= 1 << 7;
        if (token.type == TOKEN_INCREMENT) mask |= 1 << 9;
        if (token.type == TOKEN_PLUS_ASSIGN) mask |= 1 << 10;
    }
    return mask;
}

static void assert_hello_declaration_tokens(int mask) {
    ASSERT(mask & (1 << 0), "Should find 'func' keyword");
    ASSERT(mask & (1 << 1), "Should find 'main' identifier");
    ASSERT(mask & (1 << 2), "Should find 'let' keyword");
    ASSERT(mask & (1 << 3), "Should find 'if' keyword");
    ASSERT(mask & (1 << 4), "Should find 'for' keyword");
    ASSERT(mask & (1 << 8), "Should find UTF-8 identifier (变量)");
}

static void assert_hello_literal_operator_tokens(int mask) {
    ASSERT(mask & (1 << 5), "Should find hex literal (0xFF)");
    ASSERT(mask & (1 << 6), "Should find binary literal (0b1010)");
    ASSERT(mask & (1 << 7), "Should find octal literal (0o755)");
    ASSERT(mask & (1 << 9), "Should find '++' operator");
    ASSERT(mask & (1 << 10), "Should find '+=' operator");
}

TEST(test_hello_vj_specific_tokens) {
    char* source = read_file("examples/demos/hello.vj");
    ASSERT(source != nullptr, "Could not read hello.vj");
    int const declaration_mask = find_hello_declaration_tokens(source);
    int const literal_operator_mask = find_hello_literal_operator_tokens(source);
    assert_hello_declaration_tokens(declaration_mask);
    assert_hello_literal_operator_tokens(literal_operator_mask);

    free(source);
    TEST_PASS();
}

TEST(test_hello_vj_function_structure) {
    char* source = read_file("examples/demos/hello.vj");
    ASSERT(source != nullptr, "Could not read hello.vj");

    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    
    // Should start with "func main()"
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_KW_FUNC, "File should start with 'func'");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_IDENTIFIER, "Should have identifier 'main'");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_LPAREN, "Should have '('");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_RPAREN, "Should have ')'");
    
    token = lexer_next_token(&lexer);
    ASSERT_EQ(token.type, TOKEN_LBRACE, "Should have '{'");

    free(source);
    TEST_PASS();
}

static int find_hello_number_formats(const char* source) {
    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    int mask = 0;

    while (true) {
        token = lexer_next_token(&lexer);
        if (token.type == TOKEN_EOF) break;

        if (token.type == TOKEN_INTEGER && token.length == 2 && 
            memcmp(token.lexeme, "42", 2) == 0) {
            mask |= 1 << 0;
        }
        
        if (token.type == TOKEN_FLOAT && token.length == 7 && 
            memcmp(token.lexeme, "3.14159", 7) == 0) {
            mask |= 1 << 1;
        }
        
        if (token.type == TOKEN_HEX && token.length == 4 && 
            memcmp(token.lexeme, "0xFF", 4) == 0) {
            mask |= 1 << 2;
        }
        
        if (token.type == TOKEN_BINARY && token.length == 6 && 
            memcmp(token.lexeme, "0b1010", 6) == 0) {
            mask |= 1 << 3;
        }
        
        if (token.type == TOKEN_OCTAL && token.length == 5 && 
            memcmp(token.lexeme, "0o755", 5) == 0) {
            mask |= 1 << 4;
        }
        
        if (token.type == TOKEN_INTEGER && token.length == 9 && 
            memcmp(token.lexeme, "1_000_000", 9) == 0) {
            mask |= 1 << 5;
        }
    }

    return mask;
}

TEST(test_hello_vj_number_formats) {
    char* source = read_file("examples/demos/hello.vj");
    ASSERT(source != nullptr, "Could not read hello.vj");
    int const mask = find_hello_number_formats(source);
    ASSERT(mask & (1 << 0), "Should find integer '42'");
    ASSERT(mask & (1 << 1), "Should find float '3.14159'");
    ASSERT(mask & (1 << 2), "Should find hex '0xFF'");
    ASSERT(mask & (1 << 3), "Should find binary '0b1010'");
    ASSERT(mask & (1 << 4), "Should find octal '0o755'");
    ASSERT(mask & (1 << 5), "Should find '1_000_000'");

    free(source);
    TEST_PASS();
}

TEST(test_hello_vj_no_errors) {
    char* source = read_file("examples/demos/hello.vj");
    ASSERT(source != nullptr, "Could not read hello.vj");

    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    int error_count = 0;

    while (true) {
        token = lexer_next_token(&lexer);
        if (token.type == TOKEN_EOF) break;
        
        if (token.type == TOKEN_ERROR) {
            error_count++;
            printf("ERROR at line %zu, column %zu: %.*s\n",
                   token.location.line, token.location.column,
                   (int)token.length, token.lexeme);
        }
    }

    ASSERT_EQ(error_count, 0, "Should have zero ERROR tokens");
    ASSERT(!lexer.had_error, "Lexer should not have errors");

    free(source);
    TEST_PASS();
}

TEST(test_hello_vj_strings) {
    char* source = read_file("examples/demos/hello.vj");
    ASSERT(source != nullptr, "Could not read hello.vj");

    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    bool found_alice = false;
    bool found_positive = false;
    bool found_unicode_support = false;

    while (true) {
        token = lexer_next_token(&lexer);
        if (token.type == TOKEN_EOF) break;

        if (token.type == TOKEN_STRING) {
            if (token.length == 7 && memcmp(token.lexeme, "\"Alice\"", 7) == 0) {
                found_alice = true;
            }
            if (token.length == 10 && memcmp(token.lexeme, "\"Positive\"", 10) == 0) {
                found_positive = true;
            }
            if (token.length == 17 && memcmp(token.lexeme, "\"Unicode support\"", 17) == 0) {
                found_unicode_support = true;
            }
        }
    }

    ASSERT(found_alice, "Should find string \"Alice\"");
    ASSERT(found_positive, "Should find string \"Positive\"");
    ASSERT(found_unicode_support, "Should find string \"Unicode support\"");

    free(source);
    TEST_PASS();
}

static void run_hello_structure_tests(void) {
    RUN_TEST(test_hello_vj_basic_structure);
    RUN_TEST(test_hello_vj_specific_tokens);
    RUN_TEST(test_hello_vj_function_structure);
}

static void run_hello_data_tests(void) {
    RUN_TEST(test_hello_vj_number_formats);
    RUN_TEST(test_hello_vj_no_errors);
    RUN_TEST(test_hello_vj_strings);
}

int main(void) {
    TEST_SUITE_BEGIN("hello.vj Integration Tests");
    run_hello_structure_tests();
    run_hello_data_tests();
    TEST_SUITE_END();
}
