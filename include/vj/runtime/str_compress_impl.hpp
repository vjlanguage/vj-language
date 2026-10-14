#pragma once
/** @file str_compress_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/str_compress.hpp"
namespace vj::runtime {
VjRLEString* rle_encode_impl(const char* src, size_t len);
char* rle_decode_impl(const VjRLEString* rle, size_t* out_len);
int rle_char_at_impl(const VjRLEString* rle, size_t pos);
float rle_ratio_impl(const VjRLEString* rle);
void rle_destroy_impl(VjRLEString* rle);
VjRope* rope_create_impl(const char* str, size_t len);
VjRope* rope_create_empty_impl(void);
VjRope* rope_concat_impl(VjRope* left, VjRope* right);
VjRope* rope_append_impl(VjRope* rope, const char* str, size_t len);
VjRope* rope_substring_impl(const VjRope* rope, size_t start, size_t len);
int rope_char_at_impl(const VjRope* rope, size_t pos);
char* rope_to_string_impl(const VjRope* rope, size_t* out_len);
void rope_rebalance_impl(VjRope* rope);
void rope_destroy_impl(VjRope* rope);
VjStringDedup* dedup_create_impl(size_t initial_capacity);
const char* dedup_string_impl(VjStringDedup* dedup, const char* str, size_t len);
bool dedup_contains_impl(const VjStringDedup* dedup, const char* str, size_t len);
void dedup_stats_impl(const VjStringDedup* dedup, size_t* total_strings, size_t* unique_strings, size_t* bytes_saved);
void dedup_destroy_impl(VjStringDedup* dedup);
VjCompressedString* cstr_create_impl(const char* str, size_t len);
VjCompressedString* cstr_create_with_method_impl(const char* str, size_t len, VjStrCompressMethod method);
size_t cstr_length_impl(const VjCompressedString* cstr);
int cstr_char_at_impl(const VjCompressedString* cstr, size_t pos);
const char* cstr_data_impl(const VjCompressedString* cstr, size_t* out_len);
VjCompressedString* cstr_concat_impl(const VjCompressedString* a, const VjCompressedString* b);
int cstr_compare_impl(const VjCompressedString* a, const VjCompressedString* b);
uint32_t cstr_hash_impl(const VjCompressedString* cstr);
void cstr_destroy_impl(VjCompressedString* cstr);
}  // namespace vj::runtime
