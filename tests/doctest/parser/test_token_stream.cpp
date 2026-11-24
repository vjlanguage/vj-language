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

#include "doctest/doctest.h"

// ============================================================================
// Tests
// ============================================================================

TEST_CASE("create_and_destroy") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);
    REQUIRE(vj::parser::token_stream_lexer_impl(stream) == &lexer);
    REQUIRE(stream->position == 0);
    REQUIRE(token_stream_size(stream) == 0);

    token_stream_destroy(stream);
    arena_destroy_contents(&arena);
}

TEST_CASE("basic_lookahead") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);

    // LA(1) should be 'let'
    Token const* t1 = token_stream_LA(stream, 1);
    REQUIRE(t1 != nullptr);
    REQUIRE(TOKEN_KW_LET == t1->type);

    // LA(2) should be 'x'
    Token const* t2 = token_stream_LA(stream, 2);
    REQUIRE(t2 != nullptr);
    REQUIRE(TOKEN_IDENTIFIER == t2->type);

    // LA(3) should be '='
    Token const* t3 = token_stream_LA(stream, 3);
    REQUIRE(t3 != nullptr);
    REQUIRE(TOKEN_ASSIGN == t3->type);

    // Current should still be LA(1)
    Token const* current = token_stream_current(stream);
    REQUIRE(current == t1);

    arena_destroy_contents(&arena);
}

TEST_CASE("consume") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);

    // Current should be 'let'
    Token const* t1 = token_stream_current(stream);
    REQUIRE(TOKEN_KW_LET == t1->type);

    // Consume
    token_stream_consume(stream);

    // Current should now be 'x'
    Token const* t2 = token_stream_current(stream);
    REQUIRE(TOKEN_IDENTIFIER == t2->type);

    // Consume again
    token_stream_consume(stream);

    // Current should now be '='
    Token const* t3 = token_stream_current(stream);
    REQUIRE(TOKEN_ASSIGN == t3->type);

    arena_destroy_contents(&arena);
}

TEST_CASE("mark_and_rewind") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);

    // Current is 'let'
    REQUIRE(TOKEN_KW_LET == token_stream_current(stream)->type);

    // Mark position
    int const marker = token_stream_mark(stream);
    REQUIRE(marker >= 0);

    // Consume a few tokens
    token_stream_consume(stream);  // Now at 'x'
    token_stream_consume(stream);  // Now at '='
    REQUIRE(TOKEN_ASSIGN == token_stream_current(stream)->type);

    // Rewind
    token_stream_rewind(stream, marker);

    // Should be back at 'let'
    REQUIRE(TOKEN_KW_LET == token_stream_current(stream)->type);

    arena_destroy_contents(&arena);
}

TEST_CASE("mark_and_release") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);

    // Mark position
    int const marker = token_stream_mark(stream);
    REQUIRE(marker >= 0);

    // Consume a few tokens
    token_stream_consume(stream);
    token_stream_consume(stream);
    Token const* current = token_stream_current(stream);
    if (current->type != TOKEN_ASSIGN) {
        fprintf(stderr, "Expected TOKEN_ASSIGN (%d) but got %d\n",
                TOKEN_ASSIGN, current->type);
    }
    REQUIRE(TOKEN_ASSIGN == current->type);

    // Release (don't rewind)
    token_stream_release(stream, marker);

    // Should still be at '='
    REQUIRE(TOKEN_ASSIGN == token_stream_current(stream)->type);

    arena_destroy_contents(&arena);
}

TEST_CASE("multiple_markers") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);

    // Mark at 'let'
    int const marker1 = token_stream_mark(stream);
    token_stream_consume(stream);

    // Mark at 'x'
    int const marker2 = token_stream_mark(stream);
    token_stream_consume(stream);

    // Now at '='
    REQUIRE(TOKEN_ASSIGN == token_stream_current(stream)->type);

    // Rewind to marker2 ('x')
    token_stream_rewind(stream, marker2);
    REQUIRE(TOKEN_IDENTIFIER == token_stream_current(stream)->type);

    // Rewind to marker1 ('let')
    token_stream_rewind(stream, marker1);
    REQUIRE(TOKEN_KW_LET == token_stream_current(stream)->type);

    arena_destroy_contents(&arena);
}

TEST_CASE("eof_handling") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "x");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);

    // LA(1) should be 'x'
    REQUIRE(TOKEN_IDENTIFIER == token_stream_LA(stream, 1)->type);

    // LA(2) should be EOF
    REQUIRE(TOKEN_EOF == token_stream_LA(stream, 2)->type);

    // LA(3) should still be EOF (stay at EOF)
    REQUIRE(TOKEN_EOF == token_stream_LA(stream, 3)->type);

    // is_eof should be false (current is 'x')
    REQUIRE(!token_stream_is_eof(stream));

    // Consume 'x'
    token_stream_consume(stream);

    // Now is_eof should be true
    REQUIRE(token_stream_is_eof(stream));

    arena_destroy_contents(&arena);
}

TEST_CASE("position_tracking") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);

    REQUIRE(0 == token_stream_position(stream));

    token_stream_consume(stream);
    REQUIRE(1 == token_stream_position(stream));

    token_stream_consume(stream);
    REQUIRE(2 == token_stream_position(stream));

    // Seek back to position 0
    REQUIRE(token_stream_seek(stream, 0));
    REQUIRE(0 == token_stream_position(stream));
    REQUIRE(TOKEN_KW_LET == token_stream_current(stream)->type);

    arena_destroy_contents(&arena);
}

TEST_CASE("large_lookahead") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "let x = 42 + 10 * 5;");

    TokenStream* stream = token_stream_create(&lexer, &arena);
    REQUIRE(stream != nullptr);

    // Look ahead 10 tokens
    Token const* t10 = token_stream_LA(stream, 10);
    REQUIRE(t10 != nullptr);

    // Current should still be 'let'
    REQUIRE(TOKEN_KW_LET == token_stream_current(stream)->type);

    arena_destroy_contents(&arena);
}

TEST_CASE("preprocessor_object_macro") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "#define FLAG true\nlet enabled = FLAG;");

    Preprocessor* pp = preprocessor_create(&arena);
    REQUIRE(pp != nullptr);

    TokenStream* stream = token_stream_create_with_preprocessor(&lexer, &arena, pp);
    REQUIRE(stream != nullptr);

    REQUIRE(TOKEN_KW_LET == token_stream_LA(stream, 1)->type);
    REQUIRE(TOKEN_IDENTIFIER == token_stream_LA(stream, 2)->type);
    REQUIRE(TOKEN_ASSIGN == token_stream_LA(stream, 3)->type);
    REQUIRE(TOKEN_KW_TRUE == token_stream_LA(stream, 4)->type);

    arena_destroy_contents(&arena);
}

TEST_CASE("preprocessor_function_macro") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer, "#define DOUBLE(x) ((x) * 2)\nlet value = DOUBLE(21);");

    Preprocessor* pp = preprocessor_create(&arena);
    REQUIRE(pp != nullptr);

    TokenStream* stream = token_stream_create_with_preprocessor(&lexer, &arena, pp);
    REQUIRE(stream != nullptr);

    REQUIRE(TOKEN_KW_LET == token_stream_LA(stream, 1)->type);
    REQUIRE(TOKEN_IDENTIFIER == token_stream_LA(stream, 2)->type);
    REQUIRE(TOKEN_ASSIGN == token_stream_LA(stream, 3)->type);
    REQUIRE(TOKEN_LPAREN == token_stream_LA(stream, 4)->type);
    REQUIRE(TOKEN_LPAREN == token_stream_LA(stream, 5)->type);
    REQUIRE(TOKEN_INTEGER == token_stream_LA(stream, 6)->type);

    arena_destroy_contents(&arena);
}

TEST_CASE("preprocessor_conditional") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer,
               "#define DEBUG 1\n"
               "#if DEBUG\n"
               "let mode = 1;\n"
               "#else\n"
               "let mode = 0;\n"
               "#endif\n");

    Preprocessor* pp = preprocessor_create(&arena);
    REQUIRE(pp != nullptr);

    TokenStream* stream = token_stream_create_with_preprocessor(&lexer, &arena, pp);
    REQUIRE(stream != nullptr);

    REQUIRE(TOKEN_KW_LET == token_stream_LA(stream, 1)->type);
    REQUIRE(TOKEN_IDENTIFIER == token_stream_LA(stream, 2)->type);
    REQUIRE(TOKEN_ASSIGN == token_stream_LA(stream, 3)->type);
    REQUIRE(TOKEN_INTEGER == token_stream_LA(stream, 4)->type);
    REQUIRE(strncmp(token_stream_LA(stream, 4)->lexeme, "1", 1) == 0);

    arena_destroy_contents(&arena);
}

TEST_CASE("preprocessor_preserves_language_macro_name_slots") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    Lexer lexer;
    lexer_init(&lexer,
               "#define twice 99\n"
               "macro twice(value) { value + value }\n"
               "let result = @twice(21);\n");

    Preprocessor* pp = preprocessor_create(&arena);
    REQUIRE(pp != nullptr);
    TokenStream* stream = token_stream_create_with_preprocessor(&lexer, &arena, pp);
    REQUIRE(stream != nullptr);

    REQUIRE(TOKEN_KW_MACRO == token_stream_LA(stream, 1)->type);
    REQUIRE(TOKEN_IDENTIFIER == token_stream_LA(stream, 2)->type);
    REQUIRE(strncmp(token_stream_LA(stream, 2)->lexeme, "twice", 5) == 0);

    bool found_at = false;
    while (token_stream_current(stream)->type != TOKEN_EOF) {
        if (token_stream_current(stream)->type == TOKEN_AT) {
            found_at = true;
            token_stream_consume(stream);
            REQUIRE(TOKEN_IDENTIFIER == token_stream_current(stream)->type);
            REQUIRE(strncmp(token_stream_current(stream)->lexeme, "twice", 5) == 0);
            break;
        }
        token_stream_consume(stream);
    }
    REQUIRE(found_at);
    arena_destroy_contents(&arena);
}

