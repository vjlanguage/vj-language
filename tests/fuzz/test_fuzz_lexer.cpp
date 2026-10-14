/**
 * VJ Language Lexer Fuzz Test
 * 
 * Standalone fuzz harness for the lexer.
 * Build with: zig build test-fuzz-lexer
 */

#include "../fuzz/fuzz.h"
#include "../test.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// ============================================================================
// Seed Corpus
// ============================================================================

static void add_seed_corpus(void) {
    // Valid VJ programs
    fuzz_corpus_add((const uint8_t*)"func main() {}", 12);
    fuzz_corpus_add((const uint8_t*)"let x = 42;", 11);
    fuzz_corpus_add((const uint8_t*)"const PI = 3.14159;", 19);
    fuzz_corpus_add((const uint8_t*)"func add(a: int, b: int) -> int { return a + b; }", 47);
    fuzz_corpus_add((const uint8_t*)"struct Point { x: float, y: float }", 31);
    fuzz_corpus_add((const uint8_t*)"enum Color { Red, Green, Blue }", 31);
    fuzz_corpus_add((const uint8_t*)"if x > 0 { print(x); } else { print(-x); }", 42);
    fuzz_corpus_add((const uint8_t*)"while i < 10 { i = i + 1; }", 27);
    fuzz_corpus_add((const uint8_t*)"for i in 0..10 { sum += i; }", 28);
    fuzz_corpus_add((const uint8_t*)"import std.io;", 14);
    fuzz_corpus_add((const uint8_t*)"// This is a comment\nlet x = 1;", 31);
    fuzz_corpus_add((const uint8_t*)"/* multi\nline\ncomment */", 24);
    fuzz_corpus_add((const uint8_t*)"\"string literal\"", 16);
    fuzz_corpus_add((const uint8_t*)"'c'", 3);  // Char literal
    fuzz_corpus_add((const uint8_t*)"0x1234_5678", 11);
    fuzz_corpus_add((const uint8_t*)"0b1010_1010", 11);
    fuzz_corpus_add((const uint8_t*)"0o755", 5);
    fuzz_corpus_add((const uint8_t*)"1_000_000", 9);
    fuzz_corpus_add((const uint8_t*)"1.0e-10", 7);
    
    // Edge cases - malformed inputs
    fuzz_corpus_add((const uint8_t*)"\"unterminated string", 20);
    fuzz_corpus_add((const uint8_t*)"/* unclosed comment", 19);
    fuzz_corpus_add((const uint8_t*)"@#$%^&*", 7);
    fuzz_corpus_add((const uint8_t*)"\x00\x01\x02\x03", 4);
    fuzz_corpus_add((const uint8_t*)"\xff\xfe\xfd", 3);
    fuzz_corpus_add((const uint8_t*)"fn\n\t\r ", 6);
    
    // Unicode
    fuzz_corpus_add((const uint8_t*)"let π = 3.14;", 15);
    fuzz_corpus_add((const uint8_t*)"\"Hello, 世界\"", 15);
    
    // Long identifiers
    char long_id[300];
    memset(long_id, 'a', 256);
    long_id[256] = '\0';
    fuzz_corpus_add((const uint8_t*)long_id, 256);
    
    // Deep nesting
    fuzz_corpus_add((const uint8_t*)"((((((((((1))))))))))", 21);
    fuzz_corpus_add((const uint8_t*)"{{{{{{{{{{1}}}}}}}}}}", 21);
    fuzz_corpus_add((const uint8_t*)"[[[[[[[[[[1]]]]]]]]]]", 21);
    
    printf("Added %zu seed corpus entries\n", fuzz_corpus_size());
}

// ============================================================================
// Dictionary
// ============================================================================

static void add_dictionary(void) {
    // Keywords
    fuzz_dict_add((const uint8_t*)"fn", 2);
    fuzz_dict_add((const uint8_t*)"let", 3);
    fuzz_dict_add((const uint8_t*)"const", 5);
    fuzz_dict_add((const uint8_t*)"mut", 3);
    fuzz_dict_add((const uint8_t*)"if", 2);
    fuzz_dict_add((const uint8_t*)"else", 4);
    fuzz_dict_add((const uint8_t*)"elif", 4);
    fuzz_dict_add((const uint8_t*)"while", 5);
    fuzz_dict_add((const uint8_t*)"for", 3);
    fuzz_dict_add((const uint8_t*)"in", 2);
    fuzz_dict_add((const uint8_t*)"return", 6);
    fuzz_dict_add((const uint8_t*)"break", 5);
    fuzz_dict_add((const uint8_t*)"continue", 8);
    fuzz_dict_add((const uint8_t*)"struct", 6);
    fuzz_dict_add((const uint8_t*)"enum", 4);
    fuzz_dict_add((const uint8_t*)"interface", 9);
    fuzz_dict_add((const uint8_t*)"type", 4);
    fuzz_dict_add((const uint8_t*)"import", 6);
    fuzz_dict_add((const uint8_t*)"export", 6);
    fuzz_dict_add((const uint8_t*)"from", 4);
    fuzz_dict_add((const uint8_t*)"as", 2);
    fuzz_dict_add((const uint8_t*)"true", 4);
    fuzz_dict_add((const uint8_t*)"false", 5);
    fuzz_dict_add((const uint8_t*)"null", 4);
    fuzz_dict_add((const uint8_t*)"undefined", 9);
    fuzz_dict_add((const uint8_t*)"this", 4);
    fuzz_dict_add((const uint8_t*)"super", 5);
    fuzz_dict_add((const uint8_t*)"try", 3);
    fuzz_dict_add((const uint8_t*)"catch", 5);
    fuzz_dict_add((const uint8_t*)"finally", 7);
    fuzz_dict_add((const uint8_t*)"throw", 5);
    fuzz_dict_add((const uint8_t*)"new", 3);
    fuzz_dict_add((const uint8_t*)"delete", 6);
    fuzz_dict_add((const uint8_t*)"typeof", 6);
    fuzz_dict_add((const uint8_t*)"instanceof", 10);
    
    // Types (VJ built-in types per grammar.md)
    fuzz_dict_add((const uint8_t*)"int", 3);
    fuzz_dict_add((const uint8_t*)"float", 5);
    fuzz_dict_add((const uint8_t*)"string", 6);
    fuzz_dict_add((const uint8_t*)"bool", 4);
    fuzz_dict_add((const uint8_t*)"void", 4);
    fuzz_dict_add((const uint8_t*)"any", 3);
    
    // Operators
    fuzz_dict_add((const uint8_t*)"->", 2);
    fuzz_dict_add((const uint8_t*)"=>", 2);
    fuzz_dict_add((const uint8_t*)"::", 2);
    fuzz_dict_add((const uint8_t*)"..", 2);
    fuzz_dict_add((const uint8_t*)"..=", 3);
    fuzz_dict_add((const uint8_t*)"==", 2);
    fuzz_dict_add((const uint8_t*)"!=", 2);
    fuzz_dict_add((const uint8_t*)"<=", 2);
    fuzz_dict_add((const uint8_t*)">=", 2);
    fuzz_dict_add((const uint8_t*)"&&", 2);
    fuzz_dict_add((const uint8_t*)"||", 2);
    fuzz_dict_add((const uint8_t*)"<<", 2);
    fuzz_dict_add((const uint8_t*)">>", 2);
    fuzz_dict_add((const uint8_t*)"+=", 2);
    fuzz_dict_add((const uint8_t*)"-=", 2);
    fuzz_dict_add((const uint8_t*)"*=", 2);
    fuzz_dict_add((const uint8_t*)"/=", 2);
    
    printf("Added dictionary entries\n");
}

// ============================================================================
// Tests
// ============================================================================

TEST(test_lexer_fuzz_quick) {
    FuzzConfig config = fuzz_config_default(FUZZ_TARGET_LEXER);
    config.max_iterations = 1000;  // Quick test
    config.timeout_ms = 100;
    
    ASSERT(fuzz_init(&config), "Should initialize fuzzer");
    
    add_seed_corpus();
    add_dictionary();

    FuzzStats const stats = fuzz_run();

    printf("Lexer fuzz stats:\n");
    printf("  Total runs: %zu\n", stats.total_runs);
    printf("  Crashes: %zu\n", stats.crashes_found);
    printf("  Timeouts: %zu\n", stats.timeouts);
    
    fuzz_shutdown();
    
    ASSERT(stats.crashes_found == 0, "Should have no crashes");
}

TEST(test_lexer_fuzz_specific_inputs) {
    FuzzConfig const config = fuzz_config_default(FUZZ_TARGET_LEXER);
    ASSERT(fuzz_init(&config), "Should initialize fuzzer");
    
    // Test specific inputs that might cause issues
    
    // Empty input
    ASSERT(fuzz_run_one((const uint8_t*)"", 0) == FUZZ_RESULT_SKIP, "Empty should skip");
    
    // Single character inputs
    for (int c = 0; c < 256; c++) {
        uint8_t const ch = (uint8_t)c;
        FuzzResult const result = fuzz_run_one(&ch, 1);
        ASSERT(result == FUZZ_RESULT_OK || result == FUZZ_RESULT_SKIP,
               "Single char should not crash");
    }
    
    // Very long input
    char* long_input = static_cast<char*>(malloc(100000));
    memset(long_input, 'x', 99999);
    long_input[99999] = '\0';
    ASSERT(fuzz_run_one((const uint8_t*)long_input, 99999) == FUZZ_RESULT_SKIP ||
           fuzz_run_one((const uint8_t*)long_input, 99999) == FUZZ_RESULT_OK,
           "Long input should not crash");
    free(long_input);
    
    fuzz_shutdown();
}

TEST(test_lexer_fuzz_boundary_values) {
    FuzzConfig const config = fuzz_config_default(FUZZ_TARGET_LEXER);
    ASSERT(fuzz_init(&config), "Should initialize fuzzer");
    
    // Boundary value tests
    
    // Max int literals
    FuzzResult r;
    r = fuzz_run_one((const uint8_t*)"9223372036854775807", 19);
    ASSERT(r == FUZZ_RESULT_OK, "Max i64 should not crash");
    
    r = fuzz_run_one((const uint8_t*)"-9223372036854775808", 20);
    ASSERT(r == FUZZ_RESULT_OK, "Min i64 should not crash");
    
    r = fuzz_run_one((const uint8_t*)"18446744073709551615", 20);
    ASSERT(r == FUZZ_RESULT_OK, "Max u64 should not crash");
    
    // Overflow scenarios
    r = fuzz_run_one((const uint8_t*)"99999999999999999999999999999999", 32);
    ASSERT(r == FUZZ_RESULT_OK, "Overflow should not crash");
    
    // Very long string literal
    char str_lit[10000];
    str_lit[0] = '"';
    memset(str_lit + 1, 'x', 9997);
    str_lit[9998] = '"';
    str_lit[9999] = '\0';
    r = fuzz_run_one((const uint8_t*)str_lit, 9999);
    ASSERT(r == FUZZ_RESULT_OK, "Long string should not crash");
    
    fuzz_shutdown();
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    
    printf("VJ Lexer Fuzz Tests\n");
    printf("==================\n\n");
    
    RUN_TEST(test_lexer_fuzz_specific_inputs);
    RUN_TEST(test_lexer_fuzz_boundary_values);
    
    // Only run full fuzz test if requested
    if (argc > 1 && strcmp(argv[1], "--full") == 0) {
        RUN_TEST(test_lexer_fuzz_quick);
    } else {
        printf("\nSkipping full fuzz test. Run with --full to enable.\n");
    }
    
    TEST_SUITE_END();
}
