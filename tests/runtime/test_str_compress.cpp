/**
 * @file test_str_compress.cpp
 * @brief Tests for string compression module
 */

#include "vj/str_compress.hpp"
#include "vj/str_compress_view.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// ============================================================================
// Test Framework
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST_BEGIN() do { tests_run = 0; tests_passed = 0; } while(0)
#define TEST_END() do { \
    printf("\n%d/%d tests passed\n", tests_passed, tests_run); \
    return tests_passed == tests_run ? 0 : 1; \
} while(0)

#define TEST_RUN(test) do { \
    printf("Running %s... ", #test); \
    tests_run++; \
    test(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define TEST_ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::abort(); \
    } \
} while(0)

// ============================================================================
// RLE Tests
// ============================================================================

static void test_rle_simple(void) {
    const char* input = "aaabbbccc";
    vj::RleStringGuard rle(vj_rle_encode(input, strlen(input)));
    TEST_ASSERT(rle);
    TEST_ASSERT(vj::RleStringView(rle.get()).decoded_length() == 9);
    
    size_t out_len;
    char* decoded = vj_rle_decode(rle.get(), &out_len);
    TEST_ASSERT(decoded != nullptr);
    TEST_ASSERT(out_len == 9);
    TEST_ASSERT(strcmp(decoded, input) == 0);
    
    free(decoded);
}

static void test_rle_no_runs(void) {
    const char* input = "abcdef";
    VjRLEString* rle = vj_rle_encode(input, strlen(input));
    TEST_ASSERT(rle != nullptr);
    TEST_ASSERT(rle->decoded_len == 6);
    
    size_t out_len;
    char* decoded = vj_rle_decode(rle, &out_len);
    TEST_ASSERT(decoded != nullptr);
    TEST_ASSERT(strcmp(decoded, input) == 0);
    
    free(decoded);
    vj_rle_destroy(rle);
}

static void test_rle_long_run(void) {
    // Create string with long run
    char input[300];
    memset(input, 'x', 200);
    input[200] = '\0';
    
    VjRLEString* rle = vj_rle_encode(input, 200);
    TEST_ASSERT(rle != nullptr);
    TEST_ASSERT(rle->decoded_len == 200);
    
    // Should be compressed
    TEST_ASSERT(rle->size < 200);
    
    size_t out_len;
    char* decoded = vj_rle_decode(rle, &out_len);
    TEST_ASSERT(decoded != nullptr);
    TEST_ASSERT(out_len == 200);
    TEST_ASSERT(strcmp(decoded, input) == 0);
    
    free(decoded);
    vj_rle_destroy(rle);
}

static void test_rle_char_at(void) {
    const char* input = "aaabbbccc";
    VjRLEString* rle = vj_rle_encode(input, strlen(input));
    TEST_ASSERT(rle != nullptr);
    
    TEST_ASSERT(vj_rle_char_at(rle, 0) == 'a');
    TEST_ASSERT(vj_rle_char_at(rle, 2) == 'a');
    TEST_ASSERT(vj_rle_char_at(rle, 3) == 'b');
    TEST_ASSERT(vj_rle_char_at(rle, 6) == 'c');
    TEST_ASSERT(vj_rle_char_at(rle, 8) == 'c');
    TEST_ASSERT(vj_rle_char_at(rle, 9) == -1);  // Out of bounds
    
    vj_rle_destroy(rle);
}

static void test_rle_ratio(void) {
    // String with good compression potential
    char input[100];
    memset(input, 'a', 50);
    memset(input + 50, 'b', 49);
    input[99] = '\0';
    
    VjRLEString* rle = vj_rle_encode(input, 99);
    TEST_ASSERT(rle != nullptr);

    float const ratio = vj_rle_ratio(rle);
    TEST_ASSERT(ratio < 1.0F);  // Should compress well

    vj_rle_destroy(rle);
}

static void test_rle_empty(void) {
    VjRLEString const* rle = vj_rle_encode("", 0);
    TEST_ASSERT(rle == nullptr);
    
    rle = vj_rle_encode(nullptr, 10);
    TEST_ASSERT(rle == nullptr);
}

// ============================================================================
// Rope Tests
// ============================================================================

static void test_rope_create(void) {
    VjRope* rope = vj_rope_create("hello", 5);
    TEST_ASSERT(rope != nullptr);
    TEST_ASSERT(vj_rope_length(rope) == 5);
    TEST_ASSERT(rope->node_count == 1);
    TEST_ASSERT(rope->depth == 1);
    
    vj_rope_destroy(rope);
}

static void test_rope_empty(void) {
    VjRope* rope = vj_rope_create_empty();
    TEST_ASSERT(rope != nullptr);
    TEST_ASSERT(vj_rope_length(rope) == 0);
    
    vj_rope_destroy(rope);
}

static void test_rope_char_at(void) {
    VjRope* rope = vj_rope_create("hello", 5);
    TEST_ASSERT(rope != nullptr);
    
    TEST_ASSERT(vj_rope_char_at(rope, 0) == 'h');
    TEST_ASSERT(vj_rope_char_at(rope, 1) == 'e');
    TEST_ASSERT(vj_rope_char_at(rope, 4) == 'o');
    TEST_ASSERT(vj_rope_char_at(rope, 5) == -1);  // Out of bounds
    
    vj_rope_destroy(rope);
}

static void test_rope_concat(void) {
    VjRope* left = vj_rope_create("hello", 5);
    VjRope* right = vj_rope_create(" world", 6);
    TEST_ASSERT(left != nullptr);
    TEST_ASSERT(right != nullptr);
    
    VjRope* concat = vj_rope_concat(left, right);
    TEST_ASSERT(concat != nullptr);
    TEST_ASSERT(vj_rope_length(concat) == 11);
    
    size_t len;
    char* str = vj_rope_to_string(concat, &len);
    TEST_ASSERT(str != nullptr);
    TEST_ASSERT(len == 11);
    TEST_ASSERT(strcmp(str, "hello world") == 0);
    
    free(str);
    vj_rope_destroy(concat);
}

static void test_rope_append(void) {
    VjRope* rope = vj_rope_create("hello", 5);
    TEST_ASSERT(rope != nullptr);
    
    rope = vj_rope_append(rope, " world", 6);
    TEST_ASSERT(rope != nullptr);
    TEST_ASSERT(vj_rope_length(rope) == 11);
    
    size_t len;
    char* str = vj_rope_to_string(rope, &len);
    TEST_ASSERT(strcmp(str, "hello world") == 0);
    
    free(str);
    vj_rope_destroy(rope);
}

static void test_rope_substring(void) {
    VjRope* rope = vj_rope_create("hello world", 11);
    TEST_ASSERT(rope != nullptr);
    
    VjRope* sub = vj_rope_substring(rope, 0, 5);
    TEST_ASSERT(sub != nullptr);
    TEST_ASSERT(vj_rope_length(sub) == 5);
    
    size_t len;
    char* str = vj_rope_to_string(sub, &len);
    TEST_ASSERT(strcmp(str, "hello") == 0);
    
    free(str);
    vj_rope_destroy(sub);
    vj_rope_destroy(rope);
}

static void test_rope_to_string(void) {
    VjRope* rope = vj_rope_create("test", 4);
    TEST_ASSERT(rope != nullptr);
    
    size_t len;
    char* str = vj_rope_to_string(rope, &len);
    TEST_ASSERT(str != nullptr);
    TEST_ASSERT(len == 4);
    TEST_ASSERT(strcmp(str, "test") == 0);
    
    free(str);
    vj_rope_destroy(rope);
}

static void test_rope_multiple_concat(void) {
    VjRope* rope = vj_rope_create("a", 1);
    
    for (int i = 0; i < 10; i++) {
        rope = vj_rope_append(rope, "b", 1);
    }
    
    TEST_ASSERT(rope != nullptr);
    TEST_ASSERT(vj_rope_length(rope) == 11);
    
    size_t len;
    char* str = vj_rope_to_string(rope, &len);
    TEST_ASSERT(strcmp(str, "abbbbbbbbbb") == 0);
    
    free(str);
    vj_rope_destroy(rope);
}

// ============================================================================
// String Deduplication Tests
// ============================================================================

static void test_dedup_create(void) {
    VjStringDedup* dedup = vj_dedup_create(16);
    TEST_ASSERT(dedup != nullptr);

    size_t total = 0;
    size_t unique = 0;
    size_t saved = 0;
    vj_dedup_stats(dedup, &total, &unique, &saved);
    TEST_ASSERT(total == 0);
    TEST_ASSERT(unique == 0);
    
    vj_dedup_destroy(dedup);
}

static void test_dedup_string(void) {
    VjStringDedup* dedup = vj_dedup_create(16);
    TEST_ASSERT(dedup != nullptr);
    
    const char* s1 = vj_dedup_string(dedup, "hello", 5);
    const char* s2 = vj_dedup_string(dedup, "hello", 5);
    const char* s3 = vj_dedup_string(dedup, "world", 5);
    
    TEST_ASSERT(s1 != nullptr);
    TEST_ASSERT(s2 != nullptr);
    TEST_ASSERT(s3 != nullptr);
    
    // Same string should return same pointer
    TEST_ASSERT(s1 == s2);
    // Different string should return different pointer
    TEST_ASSERT(s1 != s3);
    
    vj_dedup_destroy(dedup);
}

static void test_dedup_contains(void) {
    VjStringDedup* dedup = vj_dedup_create(16);
    TEST_ASSERT(dedup != nullptr);
    
    vj_dedup_string(dedup, "hello", 5);
    
    TEST_ASSERT(vj_dedup_contains(dedup, "hello", 5) == true);
    TEST_ASSERT(vj_dedup_contains(dedup, "world", 5) == false);
    
    vj_dedup_destroy(dedup);
}

static void test_dedup_stats(void) {
    VjStringDedup* dedup = vj_dedup_create(16);
    TEST_ASSERT(dedup != nullptr);
    
    vj_dedup_string(dedup, "hello", 5);
    vj_dedup_string(dedup, "hello", 5);
    vj_dedup_string(dedup, "hello", 5);
    vj_dedup_string(dedup, "world", 5);

    size_t total;
    size_t unique;
    size_t saved;
    vj_dedup_stats(dedup, &total, &unique, &saved);
    
    TEST_ASSERT(total == 4);
    TEST_ASSERT(unique == 2);
    TEST_ASSERT(saved > 0);  // Should save some bytes
    
    vj_dedup_destroy(dedup);
}

// ============================================================================
// Compressed String Tests
// ============================================================================

static void test_cstr_create_uncompressed(void) {
    VjCompressedString* cstr = vj_cstr_create("hello", 5);
    TEST_ASSERT(cstr != nullptr);
    TEST_ASSERT(vj_cstr_length(cstr) == 5);
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_create_rle(void) {
    // String with runs should use RLE
    VjCompressedString* cstr = vj_cstr_create_with_method("aaabbbccc", 9, VJ_STR_COMPRESS_RLE);
    TEST_ASSERT(cstr != nullptr);
    TEST_ASSERT(cstr->method == VJ_STR_COMPRESS_RLE);
    TEST_ASSERT(vj_cstr_length(cstr) == 9);
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_create_rope(void) {
    VjCompressedString* cstr = vj_cstr_create_with_method("hello", 5, VJ_STR_COMPRESS_ROPE);
    TEST_ASSERT(cstr != nullptr);
    TEST_ASSERT(cstr->method == VJ_STR_COMPRESS_ROPE);
    TEST_ASSERT(vj_cstr_length(cstr) == 5);
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_char_at(void) {
    VjCompressedString* cstr = vj_cstr_create("hello", 5);
    TEST_ASSERT(cstr != nullptr);
    
    TEST_ASSERT(vj_cstr_char_at(cstr, 0) == 'h');
    TEST_ASSERT(vj_cstr_char_at(cstr, 4) == 'o');
    TEST_ASSERT(vj_cstr_char_at(cstr, 5) == -1);
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_data(void) {
    VjCompressedString* cstr = vj_cstr_create("hello", 5);
    TEST_ASSERT(cstr != nullptr);
    
    size_t len;
    const char* data = vj_cstr_data(cstr, &len);
    TEST_ASSERT(data != nullptr);
    TEST_ASSERT(len == 5);
    TEST_ASSERT(strcmp(data, "hello") == 0);
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_concat(void) {
    VjCompressedString* a = vj_cstr_create("hello", 5);
    VjCompressedString* b = vj_cstr_create(" world", 6);
    TEST_ASSERT(a != nullptr);
    TEST_ASSERT(b != nullptr);
    
    VjCompressedString* c = vj_cstr_concat(a, b);
    TEST_ASSERT(c != nullptr);
    TEST_ASSERT(vj_cstr_length(c) == 11);
    
    size_t len;
    const char* data = vj_cstr_data(c, &len);
    TEST_ASSERT(strcmp(data, "hello world") == 0);
    
    // For rope method, data is allocated
    if (c->method == VJ_STR_COMPRESS_ROPE) {
        free((void*)data);
    }
    
    vj_cstr_destroy(a);
    vj_cstr_destroy(b);
    vj_cstr_destroy(c);
}

static void test_cstr_compare(void) {
    VjCompressedString* a = vj_cstr_create("abc", 3);
    VjCompressedString* b = vj_cstr_create("abc", 3);
    VjCompressedString* c = vj_cstr_create("def", 3);
    
    TEST_ASSERT(vj_cstr_compare(a, b) == 0);
    TEST_ASSERT(vj_cstr_compare(a, c) < 0);
    TEST_ASSERT(vj_cstr_compare(c, a) > 0);
    
    vj_cstr_destroy(a);
    vj_cstr_destroy(b);
    vj_cstr_destroy(c);
}

static void test_cstr_hash(void) {
    VjCompressedString* a = vj_cstr_create("hello", 5);
    VjCompressedString* b = vj_cstr_create("hello", 5);
    VjCompressedString* c = vj_cstr_create("world", 5);
    
    TEST_ASSERT(vj_cstr_hash(a) == vj_cstr_hash(b));
    TEST_ASSERT(vj_cstr_hash(a) != vj_cstr_hash(c));
    
    vj_cstr_destroy(a);
    vj_cstr_destroy(b);
    vj_cstr_destroy(c);
}

static void test_cstr_auto_compress(void) {
    // Create string with good compression potential
    char input[200];
    memset(input, 'a', 50);
    memset(input + 50, 'b', 50);
    memset(input + 100, 'c', 50);
    memset(input + 150, 'd', 49);
    input[199] = '\0';
    
    VjCompressedString* cstr = vj_cstr_create(input, 199);
    TEST_ASSERT(cstr != nullptr);
    // Should auto-detect and use RLE
    TEST_ASSERT(cstr->method == VJ_STR_COMPRESS_RLE);
    
    vj_cstr_destroy(cstr);
}

// ============================================================================
// Main
// ============================================================================

static void run_rle_tests(void) {
    printf("RLE Tests:\n");
    TEST_RUN(test_rle_simple);
    TEST_RUN(test_rle_no_runs);
    TEST_RUN(test_rle_long_run);
    TEST_RUN(test_rle_char_at);
    TEST_RUN(test_rle_ratio);
    TEST_RUN(test_rle_empty);
}

static void run_rope_tests(void) {
    printf("\nRope Tests:\n");
    TEST_RUN(test_rope_create);
    TEST_RUN(test_rope_empty);
    TEST_RUN(test_rope_char_at);
    TEST_RUN(test_rope_concat);
    TEST_RUN(test_rope_append);
    TEST_RUN(test_rope_substring);
    TEST_RUN(test_rope_to_string);
    TEST_RUN(test_rope_multiple_concat);
}

static void run_dedup_tests(void) {
    printf("\nDeduplication Tests:\n");
    TEST_RUN(test_dedup_create);
    TEST_RUN(test_dedup_string);
    TEST_RUN(test_dedup_contains);
    TEST_RUN(test_dedup_stats);
}

static void run_compressed_string_tests(void) {
    printf("\nCompressed String Tests:\n");
    TEST_RUN(test_cstr_create_uncompressed);
    TEST_RUN(test_cstr_create_rle);
    TEST_RUN(test_cstr_create_rope);
    TEST_RUN(test_cstr_char_at);
    TEST_RUN(test_cstr_data);
    TEST_RUN(test_cstr_concat);
    TEST_RUN(test_cstr_compare);
    TEST_RUN(test_cstr_hash);
    TEST_RUN(test_cstr_auto_compress);
}

int main(void) {
    printf("String Compression Tests\n");
    printf("========================\n\n");
    TEST_BEGIN();
    run_rle_tests();
    run_rope_tests();
    run_dedup_tests();
    run_compressed_string_tests();
    TEST_END();
}
