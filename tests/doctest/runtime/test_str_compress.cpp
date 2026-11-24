/**
 * @file test_str_compress.cpp
 * @brief Tests for string compression module
 */

#include "doctest/doctest.h"
#include "vj/str_compress.hpp"
#include "vj/str_compress_view.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// ============================================================================
// ============================================================================
// RLE Tests
// ============================================================================

static void test_rle_simple(void) {
    const char* input = "aaabbbccc";
    vj::RleStringGuard rle(vj_rle_encode(input, strlen(input)));
    REQUIRE((rle));
    REQUIRE((vj::RleStringView(rle.get()).decoded_length() == 9));
    
    size_t out_len;
    char* decoded = vj_rle_decode(rle.get(), &out_len);
    REQUIRE((decoded != nullptr));
    REQUIRE((out_len == 9));
    REQUIRE((strcmp(decoded, input) == 0));
    
    free(decoded);
}

static void test_rle_no_runs(void) {
    const char* input = "abcdef";
    VjRLEString* rle = vj_rle_encode(input, strlen(input));
    REQUIRE((rle != nullptr));
    REQUIRE((rle->decoded_len == 6));
    
    size_t out_len;
    char* decoded = vj_rle_decode(rle, &out_len);
    REQUIRE((decoded != nullptr));
    REQUIRE((strcmp(decoded, input) == 0));
    
    free(decoded);
    vj_rle_destroy(rle);
}

static void test_rle_long_run(void) {
    // Create string with long run
    char input[300];
    memset(input, 'x', 200);
    input[200] = '\0';
    
    VjRLEString* rle = vj_rle_encode(input, 200);
    REQUIRE((rle != nullptr));
    REQUIRE((rle->decoded_len == 200));
    
    // Should be compressed
    REQUIRE((rle->size < 200));
    
    size_t out_len;
    char* decoded = vj_rle_decode(rle, &out_len);
    REQUIRE((decoded != nullptr));
    REQUIRE((out_len == 200));
    REQUIRE((strcmp(decoded, input) == 0));
    
    free(decoded);
    vj_rle_destroy(rle);
}

static void test_rle_char_at(void) {
    const char* input = "aaabbbccc";
    VjRLEString* rle = vj_rle_encode(input, strlen(input));
    REQUIRE((rle != nullptr));
    
    REQUIRE((vj_rle_char_at(rle, 0) == 'a'));
    REQUIRE((vj_rle_char_at(rle, 2) == 'a'));
    REQUIRE((vj_rle_char_at(rle, 3) == 'b'));
    REQUIRE((vj_rle_char_at(rle, 6) == 'c'));
    REQUIRE((vj_rle_char_at(rle, 8) == 'c'));
    REQUIRE((vj_rle_char_at(rle, 9) == -1));  // Out of bounds
    
    vj_rle_destroy(rle);
}

static void test_rle_ratio(void) {
    // String with good compression potential
    char input[100];
    memset(input, 'a', 50);
    memset(input + 50, 'b', 49);
    input[99] = '\0';
    
    VjRLEString* rle = vj_rle_encode(input, 99);
    REQUIRE((rle != nullptr));

    float const ratio = vj_rle_ratio(rle);
    REQUIRE((ratio < 1.0F));  // Should compress well

    vj_rle_destroy(rle);
}

static void test_rle_empty(void) {
    VjRLEString const* rle = vj_rle_encode("", 0);
    REQUIRE((rle == nullptr));
    
    rle = vj_rle_encode(nullptr, 10);
    REQUIRE((rle == nullptr));
}

// ============================================================================
// Rope Tests
// ============================================================================

static void test_rope_create(void) {
    VjRope* rope = vj_rope_create("hello", 5);
    REQUIRE((rope != nullptr));
    REQUIRE((vj_rope_length(rope) == 5));
    REQUIRE((rope->node_count == 1));
    REQUIRE((rope->depth == 1));
    
    vj_rope_destroy(rope);
}

static void test_rope_empty(void) {
    VjRope* rope = vj_rope_create_empty();
    REQUIRE((rope != nullptr));
    REQUIRE((vj_rope_length(rope) == 0));
    
    vj_rope_destroy(rope);
}

static void test_rope_char_at(void) {
    VjRope* rope = vj_rope_create("hello", 5);
    REQUIRE((rope != nullptr));
    
    REQUIRE((vj_rope_char_at(rope, 0) == 'h'));
    REQUIRE((vj_rope_char_at(rope, 1) == 'e'));
    REQUIRE((vj_rope_char_at(rope, 4) == 'o'));
    REQUIRE((vj_rope_char_at(rope, 5) == -1));  // Out of bounds
    
    vj_rope_destroy(rope);
}

static void test_rope_concat(void) {
    VjRope* left = vj_rope_create("hello", 5);
    VjRope* right = vj_rope_create(" world", 6);
    REQUIRE((left != nullptr));
    REQUIRE((right != nullptr));
    
    VjRope* concat = vj_rope_concat(left, right);
    REQUIRE((concat != nullptr));
    REQUIRE((vj_rope_length(concat) == 11));
    
    size_t len;
    char* str = vj_rope_to_string(concat, &len);
    REQUIRE((str != nullptr));
    REQUIRE((len == 11));
    REQUIRE((strcmp(str, "hello world") == 0));
    
    free(str);
    vj_rope_destroy(concat);
}

static void test_rope_append(void) {
    VjRope* rope = vj_rope_create("hello", 5);
    REQUIRE((rope != nullptr));
    
    rope = vj_rope_append(rope, " world", 6);
    REQUIRE((rope != nullptr));
    REQUIRE((vj_rope_length(rope) == 11));
    
    size_t len;
    char* str = vj_rope_to_string(rope, &len);
    REQUIRE((strcmp(str, "hello world") == 0));
    
    free(str);
    vj_rope_destroy(rope);
}

static void test_rope_substring(void) {
    VjRope* rope = vj_rope_create("hello world", 11);
    REQUIRE((rope != nullptr));
    
    VjRope* sub = vj_rope_substring(rope, 0, 5);
    REQUIRE((sub != nullptr));
    REQUIRE((vj_rope_length(sub) == 5));
    
    size_t len;
    char* str = vj_rope_to_string(sub, &len);
    REQUIRE((strcmp(str, "hello") == 0));
    
    free(str);
    vj_rope_destroy(sub);
    vj_rope_destroy(rope);
}

static void test_rope_to_string(void) {
    VjRope* rope = vj_rope_create("test", 4);
    REQUIRE((rope != nullptr));
    
    size_t len;
    char* str = vj_rope_to_string(rope, &len);
    REQUIRE((str != nullptr));
    REQUIRE((len == 4));
    REQUIRE((strcmp(str, "test") == 0));
    
    free(str);
    vj_rope_destroy(rope);
}

static void test_rope_multiple_concat(void) {
    VjRope* rope = vj_rope_create("a", 1);
    
    for (int i = 0; i < 10; i++) {
        rope = vj_rope_append(rope, "b", 1);
    }
    
    REQUIRE((rope != nullptr));
    REQUIRE((vj_rope_length(rope) == 11));
    
    size_t len;
    char* str = vj_rope_to_string(rope, &len);
    REQUIRE((strcmp(str, "abbbbbbbbbb") == 0));
    
    free(str);
    vj_rope_destroy(rope);
}

// ============================================================================
// String Deduplication Tests
// ============================================================================

static void test_dedup_create(void) {
    VjStringDedup* dedup = vj_dedup_create(16);
    REQUIRE((dedup != nullptr));

    size_t total = 0;
    size_t unique = 0;
    size_t saved = 0;
    vj_dedup_stats(dedup, &total, &unique, &saved);
    REQUIRE((total == 0));
    REQUIRE((unique == 0));
    
    vj_dedup_destroy(dedup);
}

static void test_dedup_string(void) {
    VjStringDedup* dedup = vj_dedup_create(16);
    REQUIRE((dedup != nullptr));
    
    const char* s1 = vj_dedup_string(dedup, "hello", 5);
    const char* s2 = vj_dedup_string(dedup, "hello", 5);
    const char* s3 = vj_dedup_string(dedup, "world", 5);
    
    REQUIRE((s1 != nullptr));
    REQUIRE((s2 != nullptr));
    REQUIRE((s3 != nullptr));
    
    // Same string should return same pointer
    REQUIRE((s1 == s2));
    // Different string should return different pointer
    REQUIRE((s1 != s3));
    
    vj_dedup_destroy(dedup);
}

static void test_dedup_contains(void) {
    VjStringDedup* dedup = vj_dedup_create(16);
    REQUIRE((dedup != nullptr));
    
    vj_dedup_string(dedup, "hello", 5);
    
    REQUIRE((vj_dedup_contains(dedup, "hello", 5) == true));
    REQUIRE((vj_dedup_contains(dedup, "world", 5) == false));
    
    vj_dedup_destroy(dedup);
}

static void test_dedup_stats(void) {
    VjStringDedup* dedup = vj_dedup_create(16);
    REQUIRE((dedup != nullptr));
    
    vj_dedup_string(dedup, "hello", 5);
    vj_dedup_string(dedup, "hello", 5);
    vj_dedup_string(dedup, "hello", 5);
    vj_dedup_string(dedup, "world", 5);

    size_t total;
    size_t unique;
    size_t saved;
    vj_dedup_stats(dedup, &total, &unique, &saved);
    
    REQUIRE((total == 4));
    REQUIRE((unique == 2));
    REQUIRE((saved > 0));  // Should save some bytes
    
    vj_dedup_destroy(dedup);
}

// ============================================================================
// Compressed String Tests
// ============================================================================

static void test_cstr_create_uncompressed(void) {
    VjCompressedString* cstr = vj_cstr_create("hello", 5);
    REQUIRE((cstr != nullptr));
    REQUIRE((vj_cstr_length(cstr) == 5));
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_create_rle(void) {
    // String with runs should use RLE
    VjCompressedString* cstr = vj_cstr_create_with_method("aaabbbccc", 9, VJ_STR_COMPRESS_RLE);
    REQUIRE((cstr != nullptr));
    REQUIRE((cstr->method == VJ_STR_COMPRESS_RLE));
    REQUIRE((vj_cstr_length(cstr) == 9));
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_create_rope(void) {
    VjCompressedString* cstr = vj_cstr_create_with_method("hello", 5, VJ_STR_COMPRESS_ROPE);
    REQUIRE((cstr != nullptr));
    REQUIRE((cstr->method == VJ_STR_COMPRESS_ROPE));
    REQUIRE((vj_cstr_length(cstr) == 5));
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_char_at(void) {
    VjCompressedString* cstr = vj_cstr_create("hello", 5);
    REQUIRE((cstr != nullptr));
    
    REQUIRE((vj_cstr_char_at(cstr, 0) == 'h'));
    REQUIRE((vj_cstr_char_at(cstr, 4) == 'o'));
    REQUIRE((vj_cstr_char_at(cstr, 5) == -1));
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_data(void) {
    VjCompressedString* cstr = vj_cstr_create("hello", 5);
    REQUIRE((cstr != nullptr));
    
    size_t len;
    const char* data = vj_cstr_data(cstr, &len);
    REQUIRE((data != nullptr));
    REQUIRE((len == 5));
    REQUIRE((strcmp(data, "hello") == 0));
    
    vj_cstr_destroy(cstr);
}

static void test_cstr_concat(void) {
    VjCompressedString* a = vj_cstr_create("hello", 5);
    VjCompressedString* b = vj_cstr_create(" world", 6);
    REQUIRE((a != nullptr));
    REQUIRE((b != nullptr));
    
    VjCompressedString* c = vj_cstr_concat(a, b);
    REQUIRE((c != nullptr));
    REQUIRE((vj_cstr_length(c) == 11));
    
    size_t len;
    const char* data = vj_cstr_data(c, &len);
    REQUIRE((strcmp(data, "hello world") == 0));
    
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
    
    REQUIRE((vj_cstr_compare(a, b) == 0));
    REQUIRE((vj_cstr_compare(a, c) < 0));
    REQUIRE((vj_cstr_compare(c, a) > 0));
    
    vj_cstr_destroy(a);
    vj_cstr_destroy(b);
    vj_cstr_destroy(c);
}

static void test_cstr_hash(void) {
    VjCompressedString* a = vj_cstr_create("hello", 5);
    VjCompressedString* b = vj_cstr_create("hello", 5);
    VjCompressedString* c = vj_cstr_create("world", 5);
    
    REQUIRE((vj_cstr_hash(a) == vj_cstr_hash(b)));
    REQUIRE((vj_cstr_hash(a) != vj_cstr_hash(c)));
    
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
    REQUIRE((cstr != nullptr));
    // Should auto-detect and use RLE
    REQUIRE((cstr->method == VJ_STR_COMPRESS_RLE));
    
    vj_cstr_destroy(cstr);
}

// ============================================================================

TEST_CASE("rle simple") {
    test_rle_simple();
}

TEST_CASE("rle no runs") {
    test_rle_no_runs();
}

TEST_CASE("rle long run") {
    test_rle_long_run();
}

TEST_CASE("rle char at") {
    test_rle_char_at();
}

TEST_CASE("rle ratio") {
    test_rle_ratio();
}

TEST_CASE("rle empty") {
    test_rle_empty();
}

TEST_CASE("rope create") {
    test_rope_create();
}

TEST_CASE("rope empty") {
    test_rope_empty();
}

TEST_CASE("rope char at") {
    test_rope_char_at();
}

TEST_CASE("rope concat") {
    test_rope_concat();
}

TEST_CASE("rope append") {
    test_rope_append();
}

TEST_CASE("rope substring") {
    test_rope_substring();
}

TEST_CASE("rope to string") {
    test_rope_to_string();
}

TEST_CASE("rope multiple concat") {
    test_rope_multiple_concat();
}

TEST_CASE("dedup create") {
    test_dedup_create();
}

TEST_CASE("dedup string") {
    test_dedup_string();
}

TEST_CASE("dedup contains") {
    test_dedup_contains();
}

TEST_CASE("dedup stats") {
    test_dedup_stats();
}

TEST_CASE("cstr create uncompressed") {
    test_cstr_create_uncompressed();
}

TEST_CASE("cstr create rle") {
    test_cstr_create_rle();
}

TEST_CASE("cstr create rope") {
    test_cstr_create_rope();
}

TEST_CASE("cstr char at") {
    test_cstr_char_at();
}

TEST_CASE("cstr data") {
    test_cstr_data();
}

TEST_CASE("cstr concat") {
    test_cstr_concat();
}

TEST_CASE("cstr compare") {
    test_cstr_compare();
}

TEST_CASE("cstr hash") {
    test_cstr_hash();
}

TEST_CASE("cstr auto compress") {
    test_cstr_auto_compress();
}

