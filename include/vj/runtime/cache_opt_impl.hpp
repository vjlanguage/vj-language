#pragma once
/**
 * @file cache_opt_impl.hpp
 * @brief C++20 cache-optimization implementation hooks.
 *
 * Backing implementation in `src/runtime/cache_opt.cpp`; C callers use
 * `cache_opt_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "vj/cache_opt.hpp"

namespace vj::runtime {

using CacheHashFn = VjCacheHashFn;
using CacheEqualityFn = VjCacheEqualityFn;

void* cache_alloc_impl(size_t size);
void* cache_calloc_impl(size_t size);
void cache_free_impl(void* ptr);
void* cache_realloc_impl(void* ptr, size_t new_size);

bool cache_array_init_impl(VjCacheArray* array, size_t elem_size, size_t initial_capacity);
void cache_array_destroy_impl(VjCacheArray* array);
bool cache_array_push_impl(VjCacheArray* array, const void* elem);
void* cache_array_get_impl(VjCacheArray* array, size_t index);
void cache_array_prefetch_impl(VjCacheArray* array, size_t start_index, size_t count);
void cache_array_clear_impl(VjCacheArray* array);

bool cache_hash_init_impl(VjCacheHashTable* table, size_t initial_capacity,
                          CacheHashFn* hash_fn,
                          CacheEqualityFn* eq_fn);
void cache_hash_destroy_impl(VjCacheHashTable* table);
bool cache_hash_put_impl(VjCacheHashTable* table, void* key, void* value);
void* cache_hash_get_impl(VjCacheHashTable* table, const void* key);
bool cache_hash_remove_impl(VjCacheHashTable* table, const void* key);
bool cache_hash_contains_impl(VjCacheHashTable* table, const void* key);
void cache_hash_clear_impl(VjCacheHashTable* table);

VjHotColdPair* hotcold_create_impl(size_t hot_size, size_t cold_size);
void hotcold_destroy_impl(VjHotColdPair* pair);

bool soa_init_impl(VjSoAStorage* soa, size_t column_count, const size_t* elem_sizes,
                   size_t initial_rows);
void soa_destroy_impl(VjSoAStorage* soa);
size_t soa_add_row_impl(VjSoAStorage* soa, const void** columns);
void* soa_get_impl(VjSoAStorage* soa, size_t column, size_t row);
void soa_prefetch_column_impl(VjSoAStorage* soa, size_t column, size_t start_row,
                              size_t count);

void cache_analyze_sequential_impl(size_t data_size, size_t elem_size, size_t access_count,
                                   VjCacheStats* stats);
void cache_analyze_random_impl(size_t data_size, size_t elem_size, size_t access_count,
                               VjCacheStats* stats);
size_t cache_block_size_impl(size_t elem_size, int cache_level);
void cache_print_stats_impl(const VjCacheStats* stats);

}  // namespace vj::runtime
