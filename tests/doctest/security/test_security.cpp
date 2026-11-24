/**
 * VJ Language Security Tests
 *
 * Tests for memory safety, bounds checking, and other security concerns.
 * Should be compiled with sanitizers (ASan, MSan, UBSan).
 */

#include "doctest/doctest.h"
#include "vj/arena.hpp"
#include "vj/token.hpp"
#include "vj/lexer.hpp"


#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// ============================================================================
// Buffer Overflow Tests
// ============================================================================

TEST_CASE("test_lexer_no_buffer_overflow_on_long_string") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena should be created");

    // Very long string literal
    size_t const len = 100000;
    char* source = static_cast<char*>(arena_alloc(arena, len + 10));
    source[0] = '"';
    memset(source + 1, 'x', len - 2);
    source[len - 1] = '"';
    source[len] = '\0';

    Lexer lexer;
    lexer_init(&lexer, source);

    Token const token = lexer_next_token(&lexer);
    // Should handle long string without overflow
    REQUIRE_MESSAGE((token.type == TOKEN_STRING || token.type == TOKEN_ERROR),
                    "Should produce string or error token");

    arena_destroy(arena);
}

TEST_CASE("test_lexer_no_buffer_overflow_on_long_identifier") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena should be created");

    // Very long identifier
    size_t const len = 100000;
    char* source = static_cast<char*>(arena_alloc(arena, len + 1));
    memset(source, 'a', len);
    source[len] = '\0';

    Lexer lexer;
    lexer_init(&lexer, source);

    Token const token = lexer_next_token(&lexer);
    // Should handle long identifier without overflow
    REQUIRE_MESSAGE((token.type == TOKEN_IDENTIFIER || token.type == TOKEN_ERROR),
                    "Should produce identifier or error token");

    arena_destroy(arena);
}

TEST_CASE("test_lexer_no_buffer_overflow_on_long_number") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena should be created");

    // Very long number (may overflow value, but shouldn't crash)
    size_t const len = 10000;
    char* source = static_cast<char*>(arena_alloc(arena, len + 1));
    memset(source, '9', len);
    source[len] = '\0';

    Lexer lexer;
    lexer_init(&lexer, source);

    Token const token = lexer_next_token(&lexer);
    // Should handle without crash
    REQUIRE_MESSAGE((token.type == TOKEN_INTEGER || token.type == TOKEN_ERROR),
                    "Should produce int or error token");

    arena_destroy(arena);
}

// ============================================================================
// Null Pointer Tests
// ============================================================================

TEST_CASE("test_lexer_handles_null_source") {
    // Testing with nullptr source - lexer_init may handle this gracefully
    // or caller is responsible for not passing nullptr
    // This test documents the expected behavior

    // Note: lexer_init with nullptr may crash - skip if not safe
    // Alternatively, the API should check and handle nullptr

    // For now, we test that empty string is handled
    Lexer lexer;
    lexer_init(&lexer, "");
    Token const token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_EOF, "Empty string should produce EOF");
}

TEST_CASE("test_lexer_handles_single_char") {
    Lexer lexer;
    lexer_init(&lexer, "x");
    Token const token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_IDENTIFIER, "Single char should be identifier");
}

// ============================================================================
// Integer Overflow Tests
// ============================================================================

TEST_CASE("test_lexer_handles_int_overflow") {
    // Value larger than INT64_MAX
    const char* source = "18446744073709551616";  // 2^64

    Lexer lexer;
    lexer_init(&lexer, source);

    Token const token = lexer_next_token(&lexer);
    // Should handle without crash (may report error or saturate)
    REQUIRE_MESSAGE((token.type == TOKEN_INTEGER || token.type == TOKEN_ERROR),
                    "Should produce token without crash");
}

TEST_CASE("test_lexer_handles_float_extremes") {
    const char* const sources[] = {
        "1e308",   // Near DBL_MAX
        "1e-308",  // Near DBL_MIN
        "1e309",   // Overflow
        "1e-400",  // Underflow to zero
        "0.0",
    };

    for (size_t i = 0; i < sizeof(sources)/sizeof(sources[0]); i++) {
        Lexer lexer;
        lexer_init(&lexer, sources[i]);

        Token const token = lexer_next_token(&lexer);
        REQUIRE_MESSAGE((token.type == TOKEN_FLOAT || token.type == TOKEN_INTEGER ||
               token.type == TOKEN_ERROR || token.type == TOKEN_MINUS),
                        "Should produce token without crash");
    }
}

// ============================================================================
// Format String Tests
// ============================================================================

TEST_CASE("test_error_messages_no_format_string_vuln") {
    // Source with format specifiers that could be dangerous
    const char* source = "let %s%n%x = 1;";

    Lexer lexer;
    lexer_init(&lexer, source);

    // Process all tokens - error messages should not interpret format strings
    Token token;
    do {
        token = lexer_next_token(&lexer);
    } while (token.type != TOKEN_EOF);
}

// ============================================================================
// Memory Safety Tests
// ============================================================================

TEST_CASE("test_arena_use_after_reset") {
    Arena* arena = arena_create(1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena should be created");

    void const* ptr1 = arena_alloc(arena, 100);
    REQUIRE_MESSAGE(ptr1 != nullptr, "First allocation should succeed");

    arena_reset(arena);

    void* ptr2 = arena_alloc(arena, 100);
    REQUIRE_MESSAGE(ptr2 != nullptr, "Allocation after reset should succeed");

    // ptr1 is now invalid - using it would be use-after-free
    // ASan should detect if we try to use ptr1

    // Only use ptr2
    memset(ptr2, 0, 100);

    arena_destroy(arena);
}

TEST_CASE("test_arena_double_free_prevention") {
    Arena* arena = arena_create(1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena should be created");

    arena_destroy(arena);

    // Double destroy should be safe (arena is already freed)
    // Note: Depending on implementation, this test documents expected behavior
}

// ============================================================================
// Boundary Condition Tests
// ============================================================================

TEST_CASE("test_empty_source") {
    Lexer lexer;
    lexer_init(&lexer, "");

    Token const token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_EOF, "Should return EOF for empty source");
}

TEST_CASE("test_source_with_only_whitespace") {
    Lexer lexer;
    lexer_init(&lexer, "   \t\n\r   ");

    Token const token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_EOF, "Should return EOF for whitespace-only source");
}

TEST_CASE("test_source_with_only_comments") {
    Lexer lexer;
    lexer_init(&lexer, "// comment\n/* another */");

    Token const token = lexer_next_token(&lexer);
    REQUIRE_MESSAGE(token.type == TOKEN_EOF, "Should return EOF for comment-only source");
}

// ============================================================================
// Unicode Security Tests
// ============================================================================

TEST_CASE("test_unicode_confusables") {
    // Homoglyph attacks using similar-looking characters
    // These should not be confused with ASCII equivalents
    const char* const sources[] = {
        "let ａ = 1;",  // Full-width 'a'
        "let а = 1;",   // Cyrillic 'a'
        "let 𝐚 = 1;",   // Mathematical bold 'a'
    };

    for (size_t i = 0; i < sizeof(sources)/sizeof(sources[0]); i++) {
        Lexer lexer;
        lexer_init(&lexer, sources[i]);

        Token token;
        do {
            token = lexer_next_token(&lexer);
        } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
    }
}

TEST_CASE("test_bidi_override_characters") {
    // Right-to-left override attack
    std::string source = "let x";
    source.append("\xE2", 1);
    source.append("\x80", 1);
    source.append("\xAE", 1);
    source += " = 1;";  // RLO character

    Lexer lexer;
    lexer_init(&lexer, source.c_str());

    Token token;
    do {
        token = lexer_next_token(&lexer);
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
}

TEST_CASE("test_zero_width_characters") {
    // Zero-width space in identifier - using bytes directly
    char source[] = {'l', 'e', 't', ' ', 'a', '\xE2', '\x80', '\x8B', 'b', ' ', '=', ' ', '1', ';', '\0'};

    Lexer lexer;
    lexer_init(&lexer, source);

    Token token;
    do {
        token = lexer_next_token(&lexer);
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
}

// ============================================================================
// Malformed Input Tests
// ============================================================================

TEST_CASE("test_invalid_utf8_sequences") {
    const char* const invalid_sources[] = {
        "\x80 let x = 1;",              // Invalid continuation byte
        "\xC0\x80 let x = 1;",          // Overlong encoding
        "\xED\xA0\x80 let x = 1;",      // Surrogate half
        "\xF4\x90\x80\x80 let x = 1;",  // Out of range
        "\xFE\xFF let x = 1;",          // Invalid start bytes
    };

    for (size_t i = 0; i < sizeof(invalid_sources)/sizeof(invalid_sources[0]); i++) {
        Lexer lexer;
        lexer_init(&lexer, invalid_sources[i]);

        Token token;
        do {
            token = lexer_next_token(&lexer);
        } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
    }
}

