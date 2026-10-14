/**
 * @file str_compress_interop.cpp
 * @brief C ABI bridge for the C++20 string compression implementation.
 */
#include "vj/runtime/str_compress_impl.hpp"

#include "vj/str_compress.hpp"

VjRLEString* vj_rle_encode(const char* src, size_t len) {
    return vj::runtime::rle_encode_impl(src, len);
}

char* vj_rle_decode(const VjRLEString* rle, size_t* out_len) {
    return vj::runtime::rle_decode_impl(rle, out_len);
}

int vj_rle_char_at(const VjRLEString* rle, size_t pos) {
    return vj::runtime::rle_char_at_impl(rle, pos);
}

float vj_rle_ratio(const VjRLEString* rle) {
    return vj::runtime::rle_ratio_impl(rle);
}

void vj_rle_destroy(VjRLEString* rle) {
    vj::runtime::rle_destroy_impl(rle);
}

VjRope* vj_rope_create(const char* str, size_t len) {
    return vj::runtime::rope_create_impl(str, len);
}

VjRope* vj_rope_create_empty(void) {
    return vj::runtime::rope_create_empty_impl();
}

VjRope* vj_rope_concat(VjRope* left, VjRope* right) {
    return vj::runtime::rope_concat_impl(left, right);
}

VjRope* vj_rope_append(VjRope* rope, const char* str, size_t len) {
    return vj::runtime::rope_append_impl(rope, str, len);
}

VjRope* vj_rope_substring(const VjRope* rope, size_t start, size_t len) {
    return vj::runtime::rope_substring_impl(rope, start, len);
}

int vj_rope_char_at(const VjRope* rope, size_t pos) {
    return vj::runtime::rope_char_at_impl(rope, pos);
}

char* vj_rope_to_string(const VjRope* rope, size_t* out_len) {
    return vj::runtime::rope_to_string_impl(rope, out_len);
}

void vj_rope_rebalance(VjRope* rope) {
    vj::runtime::rope_rebalance_impl(rope);
}

void vj_rope_destroy(VjRope* rope) {
    vj::runtime::rope_destroy_impl(rope);
}

VjStringDedup* vj_dedup_create(size_t initial_capacity) {
    return vj::runtime::dedup_create_impl(initial_capacity);
}

const char* vj_dedup_string(VjStringDedup* dedup, const char* str, size_t len) {
    return vj::runtime::dedup_string_impl(dedup, str, len);
}

bool vj_dedup_contains(const VjStringDedup* dedup, const char* str, size_t len) {
    return vj::runtime::dedup_contains_impl(dedup, str, len);
}

void vj_dedup_stats(const VjStringDedup* dedup, size_t* total_strings, size_t* unique_strings, size_t* bytes_saved) {
    vj::runtime::dedup_stats_impl(dedup, total_strings, unique_strings, bytes_saved);
}

void vj_dedup_destroy(VjStringDedup* dedup) {
    vj::runtime::dedup_destroy_impl(dedup);
}

VjCompressedString* vj_cstr_create(const char* str, size_t len) {
    return vj::runtime::cstr_create_impl(str, len);
}

VjCompressedString* vj_cstr_create_with_method(const char* str, size_t len, VjStrCompressMethod method) {
    return vj::runtime::cstr_create_with_method_impl(str, len, method);
}

size_t vj_cstr_length(const VjCompressedString* cstr) {
    return vj::runtime::cstr_length_impl(cstr);
}

int vj_cstr_char_at(const VjCompressedString* cstr, size_t pos) {
    return vj::runtime::cstr_char_at_impl(cstr, pos);
}

const char* vj_cstr_data(const VjCompressedString* cstr, size_t* out_len) {
    return vj::runtime::cstr_data_impl(cstr, out_len);
}

VjCompressedString* vj_cstr_concat(const VjCompressedString* a, const VjCompressedString* b) {
    return vj::runtime::cstr_concat_impl(a, b);
}

int vj_cstr_compare(const VjCompressedString* a, const VjCompressedString* b) {
    return vj::runtime::cstr_compare_impl(a, b);
}

uint32_t vj_cstr_hash(const VjCompressedString* cstr) {
    return vj::runtime::cstr_hash_impl(cstr);
}

void vj_cstr_destroy(VjCompressedString* cstr) {
    vj::runtime::cstr_destroy_impl(cstr);
}
