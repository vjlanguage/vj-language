/**
 * @file test_token_stream.cpp
 * @brief Unit tests for token stream
 */

#include "vj/token.hpp"
#include "vj/preprocessor.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/token_stream.hpp"
#include "vj/lexer.hpp"
}
#include "vj/parser/token_stream_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// Test helper macros
#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running test_%s...", #name); \
    test_##name(); \
    printf(" PASSED\n"); \
} while(0)

#define ASSERT(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "\nAssertion failed: %s\n", #condition); \
        fprintf(stderr, "  File: %s:%d\n", __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(expected, actual) do { \
    if ((expected) != (actual)) { \
        fprintf(stderr, "\nAssertion failed: expected %ld, got %ld\n", \
                (long)(expected), (long)(actual)); \
        fprintf(stderr, "  File: %s:%d\n", __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

// ============================================================================
// Tests
// ============================================================================

TEST(create_and_destroy) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    ASSERT(vj::parser::token_stream_lexer_impl(stream) == &lexer);
    ASSERT(stream->position == 0);
    ASSERT(token_stream_size(stream) == 0);
    
    token_stream_destroy(stream);
    arena_destroy_contents(&arena);
}

TEST(basic_lookahead) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    
    // LA(1) should be 'let'
    Token const* t1 = token_stream_LA(stream, 1);
    ASSERT(t1 != nullptr);
    ASSERT_EQ(TOKEN_KW_LET, t1->type);
    
    // LA(2) should be 'x'
    Token const* t2 = token_stream_LA(stream, 2);
    ASSERT(t2 != nullptr);
    ASSERT_EQ(TOKEN_IDENTIFIER, t2->type);
    
    // LA(3) should be '='
    Token const* t3 = token_stream_LA(stream, 3);
    ASSERT(t3 != nullptr);
    ASSERT_EQ(TOKEN_ASSIGN, t3->type);
    
    // Current should still be LA(1)
    Token const* current = token_stream_current(stream);
    ASSERT(current == t1);
    
    arena_destroy_contents(&arena);
}

TEST(consume) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    
    // Current should be 'let'
    Token const* t1 = token_stream_current(stream);
    ASSERT_EQ(TOKEN_KW_LET, t1->type);
    
    // Consume
    token_stream_consume(stream);
    
    // Current should now be 'x'
    Token const* t2 = token_stream_current(stream);
    ASSERT_EQ(TOKEN_IDENTIFIER, t2->type);
    
    // Consume again
    token_stream_consume(stream);
    
    // Current should now be '='
    Token const* t3 = token_stream_current(stream);
    ASSERT_EQ(TOKEN_ASSIGN, t3->type);
    
    arena_destroy_contents(&arena);
}

TEST(mark_and_rewind) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    
    // Current is 'let'
    ASSERT_EQ(TOKEN_KW_LET, token_stream_current(stream)->type);
    
    // Mark position
    int const marker = token_stream_mark(stream);
    ASSERT(marker >= 0);
    
    // Consume a few tokens
    token_stream_consume(stream);  // Now at 'x'
    token_stream_consume(stream);  // Now at '='
    ASSERT_EQ(TOKEN_ASSIGN, token_stream_current(stream)->type);
    
    // Rewind
    token_stream_rewind(stream, marker);
    
    // Should be back at 'let'
    ASSERT_EQ(TOKEN_KW_LET, token_stream_current(stream)->type);
    
    arena_destroy_contents(&arena);
}

TEST(mark_and_release) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    
    // Mark position
    int const marker = token_stream_mark(stream);
    ASSERT(marker >= 0);
    
    // Consume a few tokens
    token_stream_consume(stream);
    token_stream_consume(stream);
    Token const* current = token_stream_current(stream);
    if (current->type != TOKEN_ASSIGN) {
        fprintf(stderr, "Expected TOKEN_ASSIGN (%d) but got %d\n", 
                TOKEN_ASSIGN, current->type);
    }
    ASSERT_EQ(TOKEN_ASSIGN, current->type);
    
    // Release (don't rewind)
    token_stream_release(stream, marker);
    
    // Should still be at '='
    ASSERT_EQ(TOKEN_ASSIGN, token_stream_current(stream)->type);
    
    arena_destroy_contents(&arena);
}

TEST(multiple_markers) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    
    // Mark at 'let'
    int const marker1 = token_stream_mark(stream);
    token_stream_consume(stream);
    
    // Mark at 'x'
    int const marker2 = token_stream_mark(stream);
    token_stream_consume(stream);
    
    // Now at '='
    ASSERT_EQ(TOKEN_ASSIGN, token_stream_current(stream)->type);
    
    // Rewind to marker2 ('x')
    token_stream_rewind(stream, marker2);
    ASSERT_EQ(TOKEN_IDENTIFIER, token_stream_current(stream)->type);
    
    // Rewind to marker1 ('let')
    token_stream_rewind(stream, marker1);
    ASSERT_EQ(TOKEN_KW_LET, token_stream_current(stream)->type);
    
    arena_destroy_contents(&arena);
}

TEST(eof_handling) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "x");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    
    // LA(1) should be 'x'
    ASSERT_EQ(TOKEN_IDENTIFIER, token_stream_LA(stream, 1)->type);
    
    // LA(2) should be EOF
    ASSERT_EQ(TOKEN_EOF, token_stream_LA(stream, 2)->type);
    
    // LA(3) should still be EOF (stay at EOF)
    ASSERT_EQ(TOKEN_EOF, token_stream_LA(stream, 3)->type);
    
    // is_eof should be false (current is 'x')
    ASSERT(!token_stream_is_eof(stream));
    
    // Consume 'x'
    token_stream_consume(stream);
    
    // Now is_eof should be true
    ASSERT(token_stream_is_eof(stream));
    
    arena_destroy_contents(&arena);
}

TEST(position_tracking) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    
    ASSERT_EQ(0, token_stream_position(stream));
    
    token_stream_consume(stream);
    ASSERT_EQ(1, token_stream_position(stream));
    
    token_stream_consume(stream);
    ASSERT_EQ(2, token_stream_position(stream));
    
    // Seek back to position 0
    ASSERT(token_stream_seek(stream, 0));
    ASSERT_EQ(0, token_stream_position(stream));
    ASSERT_EQ(TOKEN_KW_LET, token_stream_current(stream)->type);
    
    arena_destroy_contents(&arena);
}

TEST(large_lookahead) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    Lexer lexer;
    lexer_init(&lexer, "let x = 42 + 10 * 5;");
    
    TokenStream* stream = token_stream_create(&lexer, &arena);
    ASSERT(stream != nullptr);
    
    // Look ahead 10 tokens
    Token const* t10 = token_stream_LA(stream, 10);
    ASSERT(t10 != nullptr);
    
    // Current should still be 'let'
    ASSERT_EQ(TOKEN_KW_LET, token_stream_current(stream)->type);
    
    arena_destroy_contents(&arena);
}

TEST(preprocessor_object_macro) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "#define FLAG true\nlet enabled = FLAG;");

    Preprocessor* pp = preprocessor_create(&arena);
    ASSERT(pp != nullptr);

    TokenStream* stream = token_stream_create_with_preprocessor(&lexer, &arena, pp);
    ASSERT(stream != nullptr);

    ASSERT_EQ(TOKEN_KW_LET, token_stream_LA(stream, 1)->type);
    ASSERT_EQ(TOKEN_IDENTIFIER, token_stream_LA(stream, 2)->type);
    ASSERT_EQ(TOKEN_ASSIGN, token_stream_LA(stream, 3)->type);
    ASSERT_EQ(TOKEN_KW_TRUE, token_stream_LA(stream, 4)->type);

    arena_destroy_contents(&arena);
}

TEST(preprocessor_function_macro) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "#define DOUBLE(x) ((x) * 2)\nlet value = DOUBLE(21);");

    Preprocessor* pp = preprocessor_create(&arena);
    ASSERT(pp != nullptr);

    TokenStream* stream = token_stream_create_with_preprocessor(&lexer, &arena, pp);
    ASSERT(stream != nullptr);

    ASSERT_EQ(TOKEN_KW_LET, token_stream_LA(stream, 1)->type);
    ASSERT_EQ(TOKEN_IDENTIFIER, token_stream_LA(stream, 2)->type);
    ASSERT_EQ(TOKEN_ASSIGN, token_stream_LA(stream, 3)->type);
    ASSERT_EQ(TOKEN_LPAREN, token_stream_LA(stream, 4)->type);
    ASSERT_EQ(TOKEN_LPAREN, token_stream_LA(stream, 5)->type);
    ASSERT_EQ(TOKEN_INTEGER, token_stream_LA(stream, 6)->type);

    arena_destroy_contents(&arena);
}

TEST(preprocessor_conditional) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer,
               "#define DEBUG 1\n"
               "#if DEBUG\n"
               "let mode = 1;\n"
               "#else\n"
               "let mode = 0;\n"
               "#endif\n");

    Preprocessor* pp = preprocessor_create(&arena);
    ASSERT(pp != nullptr);

    TokenStream* stream = token_stream_create_with_preprocessor(&lexer, &arena, pp);
    ASSERT(stream != nullptr);

    ASSERT_EQ(TOKEN_KW_LET, token_stream_LA(stream, 1)->type);
    ASSERT_EQ(TOKEN_IDENTIFIER, token_stream_LA(stream, 2)->type);
    ASSERT_EQ(TOKEN_ASSIGN, token_stream_LA(stream, 3)->type);
    ASSERT_EQ(TOKEN_INTEGER, token_stream_LA(stream, 4)->type);
    ASSERT(strncmp(token_stream_LA(stream, 4)->lexeme, "1", 1) == 0);

    arena_destroy_contents(&arena);
}

TEST(preprocessor_preserves_language_macro_name_slots) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer,
               "#define twice 99\n"
               "macro twice(value) { value + value }\n"
               "let result = @twice(21);\n");

    Preprocessor* pp = preprocessor_create(&arena);
    ASSERT(pp != nullptr);
    TokenStream* stream = token_stream_create_with_preprocessor(&lexer, &arena, pp);
    ASSERT(stream != nullptr);

    ASSERT_EQ(TOKEN_KW_MACRO, token_stream_LA(stream, 1)->type);
    ASSERT_EQ(TOKEN_IDENTIFIER, token_stream_LA(stream, 2)->type);
    ASSERT(strncmp(token_stream_LA(stream, 2)->lexeme, "twice", 5) == 0);

    bool found_at = false;
    while (token_stream_current(stream)->type != TOKEN_EOF) {
        if (token_stream_current(stream)->type == TOKEN_AT) {
            found_at = true;
            token_stream_consume(stream);
            ASSERT_EQ(TOKEN_IDENTIFIER, token_stream_current(stream)->type);
            ASSERT(strncmp(token_stream_current(stream)->lexeme, "twice", 5) == 0);
            break;
        }
        token_stream_consume(stream);
    }
    ASSERT(found_at);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("Running token stream tests...\n\n");
    
    RUN_TEST(create_and_destroy);
    RUN_TEST(basic_lookahead);
    RUN_TEST(consume);
    RUN_TEST(mark_and_rewind);
    RUN_TEST(mark_and_release);
    RUN_TEST(multiple_markers);
    RUN_TEST(eof_handling);
    RUN_TEST(position_tracking);
    RUN_TEST(large_lookahead);
    RUN_TEST(preprocessor_object_macro);
    RUN_TEST(preprocessor_function_macro);
    RUN_TEST(preprocessor_conditional);
    RUN_TEST(preprocessor_preserves_language_macro_name_slots);
    
    printf("\nAll tests passed! ✓\n");
    return 0;
}
