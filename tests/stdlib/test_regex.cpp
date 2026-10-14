/**
 * @file test_regex.cpp
 * @brief Tests for regex library
 */

#include "test.h"
#include "vj/regex.hpp"
#include "vj/regex_view.hpp"
#include "vj/value.hpp"


#include <cstdio>
#include <cstring>
#include <cstdlib>


// ============================================================================
// Compilation Tests
// ============================================================================

static void test_regex_compile(void) {
    vj::RegexGuard regex(vj_regex_compile("hello", 0));
    vj::RegexView const view(regex.get());
    TEST_ASSERT(regex, "Regex compilation should succeed");
    TEST_ASSERT(view.error() == nullptr, "No error expected");
    TEST_ASSERT(strcmp(view.pattern(), "hello") == 0, "Pattern should be retained");
}

static void test_regex_compile_with_flags(void) {
    VjRegex* regex = vj_regex_compile("test", VJ_REGEX_IGNORE_CASE);
    TEST_ASSERT(regex != nullptr, "Regex with flags should compile");
    vj_regex_free(regex);
    
    regex = vj_regex_compile("multi", VJ_REGEX_MULTILINE | VJ_REGEX_DOTALL);
    TEST_ASSERT(regex != nullptr, "Regex with multiple flags should compile");
    vj_regex_free(regex);
}

// ============================================================================
// Simple Matching Tests
// ============================================================================

static void test_regex_test_literal(void) {
    vj::RegexGuard regex(vj_regex_compile("hello", 0));
    TEST_ASSERT(regex, "Regex compilation should succeed");
    
    TEST_ASSERT(vj_regex_test(regex.get(), "hello"), "Should match exact string");
    TEST_ASSERT(vj_regex_test(regex.get(), "say hello world"), "Should match substring");
    TEST_ASSERT(!vj_regex_test(regex.get(), "goodbye"), "Should not match different string");
    TEST_ASSERT(!vj_regex_test(regex.get(), "HELLO"), "Case sensitive by default");
}

static void test_regex_test_case_insensitive(void) {
    VjRegex* regex = vj_regex_compile("hello", VJ_REGEX_IGNORE_CASE);
    
    TEST_ASSERT(vj_regex_test(regex, "hello"), "Should match lowercase");
    TEST_ASSERT(vj_regex_test(regex, "HELLO"), "Should match uppercase");
    TEST_ASSERT(vj_regex_test(regex, "HeLLo"), "Should match mixed case");
    TEST_ASSERT(!vj_regex_test(regex, "goodbye"), "Should not match different");
    
    vj_regex_free(regex);
}

static void test_regex_test_dot(void) {
    VjRegex* regex = vj_regex_compile("a.c", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "abc"), "Dot should match letter");
    TEST_ASSERT(vj_regex_test(regex, "a1c"), "Dot should match digit");
    TEST_ASSERT(vj_regex_test(regex, "a c"), "Dot should match space");
    TEST_ASSERT(!vj_regex_test(regex, "ac"), "Dot must match one char");
    
    vj_regex_free(regex);
}

// ============================================================================
// Character Class Tests
// ============================================================================

static void test_regex_char_class(void) {
    VjRegex* regex = vj_regex_compile("[abc]", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "a"), "Should match 'a'");
    TEST_ASSERT(vj_regex_test(regex, "b"), "Should match 'b'");
    TEST_ASSERT(vj_regex_test(regex, "c"), "Should match 'c'");
    TEST_ASSERT(!vj_regex_test(regex, "d"), "Should not match 'd'");
    TEST_ASSERT(vj_regex_test(regex, "xay"), "Should match in substring");
    
    vj_regex_free(regex);
}

static void test_regex_char_range(void) {
    VjRegex* regex = vj_regex_compile("[a-z]", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "m"), "Should match middle letter");
    TEST_ASSERT(vj_regex_test(regex, "a"), "Should match start of range");
    TEST_ASSERT(vj_regex_test(regex, "z"), "Should match end of range");
    TEST_ASSERT(!vj_regex_test(regex, "A"), "Should not match uppercase");
    TEST_ASSERT(!vj_regex_test(regex, "5"), "Should not match digit");
    
    vj_regex_free(regex);
}

static void test_regex_negated_class(void) {
    VjRegex* regex = vj_regex_compile("[^0-9]", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "a"), "Should match letter");
    TEST_ASSERT(vj_regex_test(regex, " "), "Should match space");
    TEST_ASSERT(!vj_regex_test(regex, "5"), "Should not match digit");
    TEST_ASSERT(!vj_regex_test(regex, "123"), "Should not match all digits");
    
    vj_regex_free(regex);
}

// ============================================================================
// Predefined Classes Tests
// ============================================================================

static void test_regex_digit(void) {
    VjRegex* regex = vj_regex_compile("\\d", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "5"), "Should match digit");
    TEST_ASSERT(vj_regex_test(regex, "a1b"), "Should match digit in string");
    TEST_ASSERT(!vj_regex_test(regex, "abc"), "Should not match letters only");
    
    vj_regex_free(regex);
    
    regex = vj_regex_compile("\\D", 0);
    TEST_ASSERT(vj_regex_test(regex, "a"), "Should match non-digit");
    TEST_ASSERT(!vj_regex_test(regex, "123"), "Should not match all digits");
    vj_regex_free(regex);
}

static void test_regex_word(void) {
    VjRegex* regex = vj_regex_compile("\\w", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "a"), "Should match letter");
    TEST_ASSERT(vj_regex_test(regex, "5"), "Should match digit");
    TEST_ASSERT(vj_regex_test(regex, "_"), "Should match underscore");
    TEST_ASSERT(!vj_regex_test(regex, "!@#"), "Should not match symbols");
    
    vj_regex_free(regex);
}

static void test_regex_space(void) {
    VjRegex* regex = vj_regex_compile("\\s", 0);
    
    TEST_ASSERT(vj_regex_test(regex, " "), "Should match space");
    TEST_ASSERT(vj_regex_test(regex, "\t"), "Should match tab");
    TEST_ASSERT(vj_regex_test(regex, "\n"), "Should match newline");
    TEST_ASSERT(!vj_regex_test(regex, "abc"), "Should not match letters");
    
    vj_regex_free(regex);
}

// ============================================================================
// Quantifier Tests
// ============================================================================

static void test_regex_star(void) {
    VjRegex* regex = vj_regex_compile("ab*c", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "ac"), "Should match zero b's");
    TEST_ASSERT(vj_regex_test(regex, "abc"), "Should match one b");
    TEST_ASSERT(vj_regex_test(regex, "abbc"), "Should match two b's");
    TEST_ASSERT(vj_regex_test(regex, "abbbbbc"), "Should match many b's");
    
    vj_regex_free(regex);
}

static void test_regex_plus(void) {
    VjRegex* regex = vj_regex_compile("ab+c", 0);
    
    TEST_ASSERT(!vj_regex_test(regex, "ac"), "Should not match zero b's");
    TEST_ASSERT(vj_regex_test(regex, "abc"), "Should match one b");
    TEST_ASSERT(vj_regex_test(regex, "abbc"), "Should match two b's");
    TEST_ASSERT(vj_regex_test(regex, "abbbbbc"), "Should match many b's");
    
    vj_regex_free(regex);
}

static void test_regex_question(void) {
    VjRegex* regex = vj_regex_compile("ab?c", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "ac"), "Should match zero b's");
    TEST_ASSERT(vj_regex_test(regex, "abc"), "Should match one b");
    TEST_ASSERT(!vj_regex_test(regex, "abbc"), "Should not match two b's");
    
    vj_regex_free(regex);
}

// ============================================================================
// Alternation Tests
// ============================================================================

static void test_regex_alternation(void) {
    VjRegex* regex = vj_regex_compile("cat|dog", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "cat"), "Should match cat");
    TEST_ASSERT(vj_regex_test(regex, "dog"), "Should match dog");
    TEST_ASSERT(vj_regex_test(regex, "I have a cat"), "Should match cat in string");
    TEST_ASSERT(!vj_regex_test(regex, "bird"), "Should not match bird");
    
    vj_regex_free(regex);
}

// ============================================================================
// Match and Extract Tests
// ============================================================================

static void test_regex_match(void) {
    VjRegex* regex = vj_regex_compile("\\d+", 0);
    VjMatch match;
    
    bool found = vj_regex_match(regex, "value: 12345", &match);
    TEST_ASSERT(found, "Should find match");
    TEST_ASSERT(match.length == 5, "Match length should be 5");
    TEST_ASSERT(strncmp(match.start, "12345", 5) == 0, "Match should be 12345");
    
    found = vj_regex_match(regex, "no digits", &match);
    TEST_ASSERT(!found, "Should not find match");
    
    vj_regex_free(regex);
}

static void test_regex_find_all(void) {
    VjRegex* regex = vj_regex_compile("\\d+", 0);

    VjArray const* matches = vj_regex_find_all(regex, "a1b22c333d");
    TEST_ASSERT(matches != nullptr, "Should return array");
    TEST_ASSERT(matches->count == 3, "Should find 3 matches");
    
    vj_regex_free(regex);
}

// ============================================================================
// Replace Tests
// ============================================================================

static void test_regex_replace(void) {
    VjRegex* regex = vj_regex_compile("world", 0);
    
    char* result = vj_regex_replace(regex, "hello world", "universe");
    TEST_ASSERT(result != nullptr, "Should return result");
    TEST_ASSERT(strcmp(result, "hello universe") == 0, "Should replace correctly");
    free(result);
    
    result = vj_regex_replace(regex, "no match here", "X");
    TEST_ASSERT(strcmp(result, "no match here") == 0, "No match should return original");
    free(result);
    
    vj_regex_free(regex);
}

static void test_regex_replace_all(void) {
    VjRegex* regex = vj_regex_compile("o", 0);
    
    char* result = vj_regex_replace_all(regex, "hello world", "0");
    TEST_ASSERT(result != nullptr, "Should return result");
    TEST_ASSERT(strcmp(result, "hell0 w0rld") == 0, "Should replace all");
    free(result);
    
    vj_regex_free(regex);
}

// ============================================================================
// Split Tests
// ============================================================================

static void test_regex_split(void) {
    VjRegex* regex = vj_regex_compile(",\\s*", 0);

    VjArray const* parts = vj_regex_split(regex, "one, two,  three,four");
    TEST_ASSERT(parts != nullptr, "Should return array");
    TEST_ASSERT(parts->count == 4, "Should split into 4 parts");
    
    vj_regex_free(regex);
}

static void test_regex_split_simple(void) {
    VjRegex* regex = vj_regex_compile("-", 0);

    VjArray const* parts = vj_regex_split(regex, "a-b-c");
    TEST_ASSERT(parts != nullptr, "Should return array");
    TEST_ASSERT(parts->count == 3, "Should split into 3 parts");
    
    vj_regex_free(regex);
}

// ============================================================================
// Complex Pattern Tests
// ============================================================================

static void test_regex_email_pattern(void) {
    // Simplified email pattern
    VjRegex* regex = vj_regex_compile("[a-z]+@[a-z]+\\.[a-z]+", VJ_REGEX_IGNORE_CASE);
    
    TEST_ASSERT(vj_regex_test(regex, "test@example.com"), "Should match valid email");
    TEST_ASSERT(vj_regex_test(regex, "USER@DOMAIN.ORG"), "Should match uppercase");
    TEST_ASSERT(!vj_regex_test(regex, "invalid"), "Should not match plain text");
    TEST_ASSERT(!vj_regex_test(regex, "no@dots"), "Should not match without TLD");
    
    vj_regex_free(regex);
}

static void test_regex_phone_pattern(void) {
    // Simple phone pattern: xxx-xxx-xxxx
    VjRegex* regex = vj_regex_compile("\\d\\d\\d-\\d\\d\\d-\\d\\d\\d\\d", 0);
    
    TEST_ASSERT(vj_regex_test(regex, "123-456-7890"), "Should match phone number");
    TEST_ASSERT(vj_regex_test(regex, "Call: 555-123-4567"), "Should match in text");
    TEST_ASSERT(!vj_regex_test(regex, "12-345-6789"), "Should not match short area code");
    
    vj_regex_free(regex);
}

// ============================================================================
// Main
// ============================================================================

static void run_regex_compile_match_tests(void) {
    printf("\n-- Compilation Tests --\n");
    TEST_RUN(test_regex_compile);
    TEST_RUN(test_regex_compile_with_flags);
    
    printf("\n-- Simple Matching Tests --\n");
    TEST_RUN(test_regex_test_literal);
    TEST_RUN(test_regex_test_case_insensitive);
    TEST_RUN(test_regex_test_dot);
}

static void run_regex_character_tests(void) {
    printf("\n-- Character Class Tests --\n");
    TEST_RUN(test_regex_char_class);
    TEST_RUN(test_regex_char_range);
    TEST_RUN(test_regex_negated_class);
}

static void run_regex_class_quantifier_tests(void) {
    printf("\n-- Predefined Class Tests --\n");
    TEST_RUN(test_regex_digit);
    TEST_RUN(test_regex_word);
    TEST_RUN(test_regex_space);
    
    printf("\n-- Quantifier Tests --\n");
    TEST_RUN(test_regex_star);
    TEST_RUN(test_regex_plus);
    TEST_RUN(test_regex_question);
}

static void run_regex_match_replace_tests(void) {
    printf("\n-- Alternation Tests --\n");
    TEST_RUN(test_regex_alternation);
    
    printf("\n-- Match and Extract Tests --\n");
    TEST_RUN(test_regex_match);
    TEST_RUN(test_regex_find_all);
    
    printf("\n-- Replace Tests --\n");
    TEST_RUN(test_regex_replace);
    TEST_RUN(test_regex_replace_all);
}

static void run_regex_split_complex_tests(void) {
    printf("\n-- Split Tests --\n");
    TEST_RUN(test_regex_split);
    TEST_RUN(test_regex_split_simple);
    
    printf("\n-- Complex Pattern Tests --\n");
    TEST_RUN(test_regex_email_pattern);
    TEST_RUN(test_regex_phone_pattern);
}

int main(void) {
    TEST_BEGIN();
    run_regex_compile_match_tests();
    run_regex_character_tests();
    run_regex_class_quantifier_tests();
    run_regex_match_replace_tests();
    run_regex_split_complex_tests();
    
    TEST_END();
}
