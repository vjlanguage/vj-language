/**
 * @file test_obj_size.cpp
 * @brief Tests for object size optimization utilities
 */

#include <cstdint>
#include <cstdio>
#include "doctest/doctest.h"
#include "vj/obj_size.hpp"

#include <cstring>
#include <cstdlib>


// ============================================================================
// Size Category Tests
// ============================================================================

TEST_CASE("size_categorize") {
    REQUIRE(vj_size_categorize(8) == VJ_SIZE_TINY);
    REQUIRE(vj_size_categorize(16) == VJ_SIZE_TINY);
    REQUIRE(vj_size_categorize(17) == VJ_SIZE_SMALL);
    REQUIRE(vj_size_categorize(64) == VJ_SIZE_SMALL);
    REQUIRE(vj_size_categorize(65) == VJ_SIZE_MEDIUM);
    REQUIRE(vj_size_categorize(256) == VJ_SIZE_MEDIUM);
    REQUIRE(vj_size_categorize(257) == VJ_SIZE_LARGE);
    REQUIRE(vj_size_categorize(4096) == VJ_SIZE_LARGE);
    REQUIRE(vj_size_categorize(4097) == VJ_SIZE_HUGE);
}

// ============================================================================
// Size Analysis Tests
// ============================================================================

TEST_CASE("size_analyze") {
    VjSizeInfo const info = vj_size_analyze("TestType", 24, 20);

    REQUIRE(strcmp(info.type_name, "TestType") == 0);
    REQUIRE(info.struct_size == 24);
    REQUIRE(info.aligned_size == 24);
    REQUIRE(info.useful_bytes == 20);
    REQUIRE(info.padding_bytes == 4);
    REQUIRE(info.category == VJ_SIZE_SMALL);
    REQUIRE(info.efficiency > 0.8F);
}

// ============================================================================
// Tagged Pointer Tests
// ============================================================================

TEST_CASE("tagged_pointers") {
    // Create an aligned pointer
    int* ptr = (int*)malloc(sizeof(int) * 4);
    REQUIRE(ptr != nullptr);
    
    // Ensure pointer is aligned
    void* aligned = vj_align_ptr(ptr, VJ_PTR_ALIGN);
    
    // Tag the pointer
    uintptr_t const tagged = vj_tag_ptr(aligned, VJ_PTR_TAG_OBJECT);

    // Verify tag extraction
    REQUIRE(vj_get_ptr_tag(tagged) == VJ_PTR_TAG_OBJECT);
    
    // Verify pointer extraction
    REQUIRE(vj_untag_ptr(tagged) == aligned);
    
    free(ptr);
}

TEST_CASE("tagged_integers") {
    // Test small integer tagging
    int32_t const values[] = {0, 1, -1, 100, -100, 1000000, -1000000};

    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        int32_t const val = values[i];
        uintptr_t const tagged = vj_tag_int(val);

        REQUIRE(vj_is_tagged_int(tagged));
        REQUIRE(vj_untag_int(tagged) == val);
    }
}

// ============================================================================
// Alignment Utility Tests
// ============================================================================

TEST_CASE("align_up") {
    REQUIRE(vj_align_up(0, 8) == 0);
    REQUIRE(vj_align_up(1, 8) == 8);
    REQUIRE(vj_align_up(7, 8) == 8);
    REQUIRE(vj_align_up(8, 8) == 8);
    REQUIRE(vj_align_up(9, 8) == 16);
    REQUIRE(vj_align_up(15, 16) == 16);
    REQUIRE(vj_align_up(17, 16) == 32);
}

TEST_CASE("is_power_of_2") {
    REQUIRE(!vj_obj_size_detail::is_power_of_2(0));
    REQUIRE(vj_obj_size_detail::is_power_of_2(1));
    REQUIRE(vj_obj_size_detail::is_power_of_2(2));
    REQUIRE(!vj_obj_size_detail::is_power_of_2(3));
    REQUIRE(vj_obj_size_detail::is_power_of_2(4));
    REQUIRE(!vj_obj_size_detail::is_power_of_2(5));
    REQUIRE(vj_obj_size_detail::is_power_of_2(8));
    REQUIRE(vj_obj_size_detail::is_power_of_2(1024));
}

TEST_CASE("next_power_of_2") {
    REQUIRE(vj_obj_size_detail::next_power_of_2(0) == 1);
    REQUIRE(vj_obj_size_detail::next_power_of_2(1) == 1);
    REQUIRE(vj_obj_size_detail::next_power_of_2(2) == 2);
    REQUIRE(vj_obj_size_detail::next_power_of_2(3) == 4);
    REQUIRE(vj_obj_size_detail::next_power_of_2(5) == 8);
    REQUIRE(vj_obj_size_detail::next_power_of_2(7) == 8);
    REQUIRE(vj_obj_size_detail::next_power_of_2(9) == 16);
    REQUIRE(vj_obj_size_detail::next_power_of_2(1000) == 1024);
}

// ============================================================================
// Cache-Aligned Allocation Tests
// ============================================================================

TEST_CASE("cache_aligned_alloc") {
    void* ptr = vj_cache_aligned_alloc(100);
    REQUIRE(ptr != nullptr);
    REQUIRE(((uintptr_t)ptr % VJ_CACHE_LINE_SIZE) == 0);
    
    // Write and read to ensure memory is usable
    memset(ptr, 0xAB, 100);
    
    vj_cache_aligned_free(ptr);
}

TEST_CASE("cache_aligned_alloc_large") {
    void* ptr = vj_cache_aligned_alloc(4096);
    REQUIRE(ptr != nullptr);
    REQUIRE(((uintptr_t)ptr % VJ_CACHE_LINE_SIZE) == 0);
    
    memset(ptr, 0xCD, 4096);
    
    vj_cache_aligned_free(ptr);
}

// ============================================================================
// Compact Header Tests
// ============================================================================

TEST_CASE("compact_header_size") {
    REQUIRE(sizeof(VjCompactHeader) == 8);
}

TEST_CASE("compact_header_fields") {
    VjCompactHeader hdr = {};
    
    hdr.type = 15;  // 4 bits max
    hdr.marked = 1;
    hdr.color = 2;  // 2 bits
    hdr.pinned = 1;
    hdr.flags = 0xFF;  // 8 bits
    hdr.size_cls = 15;  // 4 bits max
    hdr.hash = 0x12345678;
    
    REQUIRE(static_cast<uint32_t>(hdr.type) == 15);
    REQUIRE(static_cast<uint32_t>(hdr.marked) == 1);
    REQUIRE(static_cast<uint32_t>(hdr.color) == 2);
    REQUIRE(static_cast<uint32_t>(hdr.pinned) == 1);
    REQUIRE(static_cast<uint32_t>(hdr.flags) == 0xFF);
    REQUIRE(static_cast<uint32_t>(hdr.size_cls) == 15);
    REQUIRE(hdr.hash == 0x12345678);
}

// ============================================================================
// Optimized String Tests
// ============================================================================

void vj_opt_string_init(VjOptString* s, const char* data, size_t length);
void vj_opt_string_destroy(VjOptString* s);
bool vj_opt_string_equals(const VjOptString* a, const VjOptString* b);

TEST_CASE("opt_string_small") {
    VjOptString s;
    vj_opt_string_init(&s, "hello", 5);
    
    REQUIRE(vj_str_is_small(&s));
    REQUIRE(vj_str_length(&s) == 5);
    REQUIRE(strcmp(vj_str_data(&s), "hello") == 0);
    
    vj_opt_string_destroy(&s);
}

TEST_CASE("opt_string_large") {
    const char* long_str = "This is a very long string that exceeds the SSO capacity";
    size_t const len = strlen(long_str);

    VjOptString s;
    vj_opt_string_init(&s, long_str, len);
    
    REQUIRE(!vj_str_is_small(&s));
    REQUIRE(vj_str_length(&s) == len);
    REQUIRE(strcmp(vj_str_data(&s), long_str) == 0);
    
    vj_opt_string_destroy(&s);
}

TEST_CASE("opt_string_equals") {
    VjOptString a;
    VjOptString b;
    VjOptString c;
    vj_opt_string_init(&a, "hello", 5);
    vj_opt_string_init(&b, "hello", 5);
    vj_opt_string_init(&c, "world", 5);
    
    REQUIRE(vj_opt_string_equals(&a, &b));
    REQUIRE(!vj_opt_string_equals(&a, &c));
    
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

TEST_CASE("opt_array_small") {
    VjOptArray a;
    vj_opt_array_init(&a);
    
    REQUIRE(vj_arr_is_small(&a));
    REQUIRE(vj_arr_length(&a) == 0);

    int v1 = 1;
    int v2 = 2;
    int v3 = 3;
    REQUIRE(vj_opt_array_push(&a, &v1));
    REQUIRE(vj_opt_array_push(&a, &v2));
    REQUIRE(vj_opt_array_push(&a, &v3));
    
    REQUIRE(vj_arr_is_small(&a));
    REQUIRE(vj_arr_length(&a) == 3);
    
    REQUIRE(vj_opt_array_get(&a, 0) == &v1);
    REQUIRE(vj_opt_array_get(&a, 1) == &v2);
    REQUIRE(vj_opt_array_get(&a, 2) == &v3);
    
    vj_opt_array_destroy(&a);
}

TEST_CASE("opt_array_grow") {
    VjOptArray a;
    vj_opt_array_init(&a);
    
    int values[10];
    for (int i = 0; i < 10; i++) {
        values[i] = i;
        REQUIRE(vj_opt_array_push(&a, &values[i]));
    }
    
    REQUIRE(!vj_arr_is_small(&a));
    REQUIRE(vj_arr_length(&a) == 10);
    
    for (int i = 0; i < 10; i++) {
        REQUIRE(vj_opt_array_get(&a, (uint32_t)i) == &values[i]);
    }
    
    vj_opt_array_destroy(&a);
}

