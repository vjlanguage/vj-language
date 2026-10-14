/**
 * @file test_obj_size.cpp
 * @brief Tests for object size optimization utilities
 */

#include <cstdint>
#include <cstdio>
#include "../test.h"
#include "vj/obj_size.hpp"

#include <cstring>
#include <cstdlib>


// ============================================================================
// Size Category Tests
// ============================================================================

static void test_size_categorize(void) {
    TEST_ASSERT(vj_size_categorize(8) == VJ_SIZE_TINY, "8 bytes is tiny");
    TEST_ASSERT(vj_size_categorize(16) == VJ_SIZE_TINY, "16 bytes is tiny");
    TEST_ASSERT(vj_size_categorize(17) == VJ_SIZE_SMALL, "17 bytes is small");
    TEST_ASSERT(vj_size_categorize(64) == VJ_SIZE_SMALL, "64 bytes is small");
    TEST_ASSERT(vj_size_categorize(65) == VJ_SIZE_MEDIUM, "65 bytes is medium");
    TEST_ASSERT(vj_size_categorize(256) == VJ_SIZE_MEDIUM, "256 bytes is medium");
    TEST_ASSERT(vj_size_categorize(257) == VJ_SIZE_LARGE, "257 bytes is large");
    TEST_ASSERT(vj_size_categorize(4096) == VJ_SIZE_LARGE, "4096 bytes is large");
    TEST_ASSERT(vj_size_categorize(4097) == VJ_SIZE_HUGE, "4097 bytes is huge");
}

// ============================================================================
// Size Analysis Tests
// ============================================================================

static void test_size_analyze(void) {
    VjSizeInfo const info = vj_size_analyze("TestType", 24, 20);

    TEST_ASSERT(strcmp(info.type_name, "TestType") == 0, "type name");
    TEST_ASSERT(info.struct_size == 24, "struct size");
    TEST_ASSERT(info.aligned_size == 24, "aligned size");
    TEST_ASSERT(info.useful_bytes == 20, "useful bytes");
    TEST_ASSERT(info.padding_bytes == 4, "padding bytes");
    TEST_ASSERT(info.category == VJ_SIZE_SMALL, "category small");
    TEST_ASSERT(info.efficiency > 0.8F, "efficiency > 80%");
}

// ============================================================================
// Tagged Pointer Tests
// ============================================================================

static void test_tagged_pointers(void) {
    // Create an aligned pointer
    int* ptr = (int*)malloc(sizeof(int) * 4);
    TEST_ASSERT(ptr != nullptr, "malloc should succeed");
    
    // Ensure pointer is aligned
    void* aligned = vj_align_ptr(ptr, VJ_PTR_ALIGN);
    
    // Tag the pointer
    uintptr_t const tagged = vj_tag_ptr(aligned, VJ_PTR_TAG_OBJECT);

    // Verify tag extraction
    TEST_ASSERT(vj_get_ptr_tag(tagged) == VJ_PTR_TAG_OBJECT, "tag extraction");
    
    // Verify pointer extraction
    TEST_ASSERT(vj_untag_ptr(tagged) == aligned, "pointer extraction");
    
    free(ptr);
}

static void test_tagged_integers(void) {
    // Test small integer tagging
    int32_t const values[] = {0, 1, -1, 100, -100, 1000000, -1000000};

    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        int32_t const val = values[i];
        uintptr_t const tagged = vj_tag_int(val);

        TEST_ASSERT(vj_is_tagged_int(tagged), "should be tagged int");
        TEST_ASSERT(vj_untag_int(tagged) == val, "value should round-trip");
    }
}

// ============================================================================
// Alignment Utility Tests
// ============================================================================

static void test_align_up(void) {
    TEST_ASSERT(vj_align_up(0, 8) == 0, "align 0 to 8");
    TEST_ASSERT(vj_align_up(1, 8) == 8, "align 1 to 8");
    TEST_ASSERT(vj_align_up(7, 8) == 8, "align 7 to 8");
    TEST_ASSERT(vj_align_up(8, 8) == 8, "align 8 to 8");
    TEST_ASSERT(vj_align_up(9, 8) == 16, "align 9 to 8");
    TEST_ASSERT(vj_align_up(15, 16) == 16, "align 15 to 16");
    TEST_ASSERT(vj_align_up(17, 16) == 32, "align 17 to 16");
}

static void test_is_power_of_2(void) {
    TEST_ASSERT(!vj_obj_size_detail::is_power_of_2(0), "0 is not power of 2");
    TEST_ASSERT(vj_obj_size_detail::is_power_of_2(1), "1 is power of 2");
    TEST_ASSERT(vj_obj_size_detail::is_power_of_2(2), "2 is power of 2");
    TEST_ASSERT(!vj_obj_size_detail::is_power_of_2(3), "3 is not power of 2");
    TEST_ASSERT(vj_obj_size_detail::is_power_of_2(4), "4 is power of 2");
    TEST_ASSERT(!vj_obj_size_detail::is_power_of_2(5), "5 is not power of 2");
    TEST_ASSERT(vj_obj_size_detail::is_power_of_2(8), "8 is power of 2");
    TEST_ASSERT(vj_obj_size_detail::is_power_of_2(1024), "1024 is power of 2");
}

static void test_next_power_of_2(void) {
    TEST_ASSERT(vj_obj_size_detail::next_power_of_2(0) == 1, "next_pow2(0) = 1");
    TEST_ASSERT(vj_obj_size_detail::next_power_of_2(1) == 1, "next_pow2(1) = 1");
    TEST_ASSERT(vj_obj_size_detail::next_power_of_2(2) == 2, "next_pow2(2) = 2");
    TEST_ASSERT(vj_obj_size_detail::next_power_of_2(3) == 4, "next_pow2(3) = 4");
    TEST_ASSERT(vj_obj_size_detail::next_power_of_2(5) == 8, "next_pow2(5) = 8");
    TEST_ASSERT(vj_obj_size_detail::next_power_of_2(7) == 8, "next_pow2(7) = 8");
    TEST_ASSERT(vj_obj_size_detail::next_power_of_2(9) == 16, "next_pow2(9) = 16");
    TEST_ASSERT(vj_obj_size_detail::next_power_of_2(1000) == 1024, "next_pow2(1000) = 1024");
}

// ============================================================================
// Cache-Aligned Allocation Tests
// ============================================================================

static void test_cache_aligned_alloc(void) {
    void* ptr = vj_cache_aligned_alloc(100);
    TEST_ASSERT(ptr != nullptr, "allocation should succeed");
    TEST_ASSERT(((uintptr_t)ptr % VJ_CACHE_LINE_SIZE) == 0, "should be cache-aligned");
    
    // Write and read to ensure memory is usable
    memset(ptr, 0xAB, 100);
    
    vj_cache_aligned_free(ptr);
}

static void test_cache_aligned_alloc_large(void) {
    void* ptr = vj_cache_aligned_alloc(4096);
    TEST_ASSERT(ptr != nullptr, "large allocation should succeed");
    TEST_ASSERT(((uintptr_t)ptr % VJ_CACHE_LINE_SIZE) == 0, "should be cache-aligned");
    
    memset(ptr, 0xCD, 4096);
    
    vj_cache_aligned_free(ptr);
}

// ============================================================================
// Compact Header Tests
// ============================================================================

static void test_compact_header_size(void) {
    TEST_ASSERT(sizeof(VjCompactHeader) == 8, "compact header should be 8 bytes");
}

static void test_compact_header_fields(void) {
    VjCompactHeader hdr = {};
    
    hdr.type = 15;  // 4 bits max
    hdr.marked = 1;
    hdr.color = 2;  // 2 bits
    hdr.pinned = 1;
    hdr.flags = 0xFF;  // 8 bits
    hdr.size_cls = 15;  // 4 bits max
    hdr.hash = 0x12345678;
    
    TEST_ASSERT(hdr.type == 15, "type field");
    TEST_ASSERT(hdr.marked == 1, "marked field");
    TEST_ASSERT(hdr.color == 2, "color field");
    TEST_ASSERT(hdr.pinned == 1, "pinned field");
    TEST_ASSERT(hdr.flags == 0xFF, "flags field");
    TEST_ASSERT(hdr.size_cls == 15, "size_cls field");
    TEST_ASSERT(hdr.hash == 0x12345678, "hash field");
}

// ============================================================================
// Optimized String Tests
// ============================================================================

void vj_opt_string_init(VjOptString* s, const char* data, size_t length);
void vj_opt_string_destroy(VjOptString* s);
bool vj_opt_string_equals(const VjOptString* a, const VjOptString* b);

static void test_opt_string_small(void) {
    VjOptString s;
    vj_opt_string_init(&s, "hello", 5);
    
    TEST_ASSERT(vj_str_is_small(&s), "short string should use SSO");
    TEST_ASSERT(vj_str_length(&s) == 5, "length should be 5");
    TEST_ASSERT(strcmp(vj_str_data(&s), "hello") == 0, "data should match");
    
    vj_opt_string_destroy(&s);
}

static void test_opt_string_large(void) {
    const char* long_str = "This is a very long string that exceeds the SSO capacity";
    size_t const len = strlen(long_str);

    VjOptString s;
    vj_opt_string_init(&s, long_str, len);
    
    TEST_ASSERT(!vj_str_is_small(&s), "long string should use heap");
    TEST_ASSERT(vj_str_length(&s) == len, "length should match");
    TEST_ASSERT(strcmp(vj_str_data(&s), long_str) == 0, "data should match");
    
    vj_opt_string_destroy(&s);
}

static void test_opt_string_equals(void) {
    VjOptString a;
    VjOptString b;
    VjOptString c;
    vj_opt_string_init(&a, "hello", 5);
    vj_opt_string_init(&b, "hello", 5);
    vj_opt_string_init(&c, "world", 5);
    
    TEST_ASSERT(vj_opt_string_equals(&a, &b), "equal strings");
    TEST_ASSERT(!vj_opt_string_equals(&a, &c), "different strings");
    
    vj_opt_string_destroy(&a);
    vj_opt_string_destroy(&b);
    vj_opt_string_destroy(&c);
}

// ============================================================================
// Optimized Array Tests
// ============================================================================

void vj_opt_array_init(VjOptArray* a);
bool vj_opt_array_push(VjOptArray* a, void* element);
void* vj_opt_array_get(const VjOptArray* a, uint32_t index);
void vj_opt_array_destroy(VjOptArray* a);

static void test_opt_array_small(void) {
    VjOptArray a;
    vj_opt_array_init(&a);
    
    TEST_ASSERT(vj_arr_is_small(&a), "initial array should be small");
    TEST_ASSERT(vj_arr_length(&a) == 0, "initial length 0");

    int v1 = 1;
    int v2 = 2;
    int v3 = 3;
    TEST_ASSERT(vj_opt_array_push(&a, &v1), "push 1");
    TEST_ASSERT(vj_opt_array_push(&a, &v2), "push 2");
    TEST_ASSERT(vj_opt_array_push(&a, &v3), "push 3");
    
    TEST_ASSERT(vj_arr_is_small(&a), "still small with 3 elements");
    TEST_ASSERT(vj_arr_length(&a) == 3, "length 3");
    
    TEST_ASSERT(vj_opt_array_get(&a, 0) == &v1, "get 0");
    TEST_ASSERT(vj_opt_array_get(&a, 1) == &v2, "get 1");
    TEST_ASSERT(vj_opt_array_get(&a, 2) == &v3, "get 2");
    
    vj_opt_array_destroy(&a);
}

static void test_opt_array_grow(void) {
    VjOptArray a;
    vj_opt_array_init(&a);
    
    int values[10];
    for (int i = 0; i < 10; i++) {
        values[i] = i;
        TEST_ASSERT(vj_opt_array_push(&a, &values[i]), "push should succeed");
    }
    
    TEST_ASSERT(!vj_arr_is_small(&a), "should have grown to heap");
    TEST_ASSERT(vj_arr_length(&a) == 10, "length 10");
    
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT(vj_opt_array_get(&a, (uint32_t)i) == &values[i], "get should work");
    }
    
    vj_opt_array_destroy(&a);
}

// ============================================================================
// Main
// ============================================================================

static void run_size_category_tests(void) {
    TEST_RUN(test_size_categorize);
    TEST_RUN(test_size_analyze);
}

static void run_tagged_pointer_tests(void) {
    TEST_RUN(test_tagged_pointers);
    TEST_RUN(test_tagged_integers);
}

static void run_alignment_tests(void) {
    TEST_RUN(test_align_up);
    TEST_RUN(test_is_power_of_2);
    TEST_RUN(test_next_power_of_2);
}

static void run_cache_aligned_tests(void) {
    TEST_RUN(test_cache_aligned_alloc);
    TEST_RUN(test_cache_aligned_alloc_large);
}

static void run_compact_header_tests(void) {
    TEST_RUN(test_compact_header_size);
    TEST_RUN(test_compact_header_fields);
}

static void run_optimized_string_tests(void) {
    TEST_RUN(test_opt_string_small);
    TEST_RUN(test_opt_string_large);
    TEST_RUN(test_opt_string_equals);
}

static void run_optimized_array_tests(void) {
    TEST_RUN(test_opt_array_small);
    TEST_RUN(test_opt_array_grow);
}

int main(void) {
    printf("\n=== Object Size Optimization Tests ===\n\n");
    TEST_BEGIN();
    run_size_category_tests();
    run_tagged_pointer_tests();
    run_alignment_tests();
    run_cache_aligned_tests();
    run_compact_header_tests();
    run_optimized_string_tests();
    run_optimized_array_tests();
    TEST_END();
}
