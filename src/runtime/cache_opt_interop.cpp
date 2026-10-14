/**
 * @file cache_opt_interop.cpp
 * @brief C ABI bridge for the C++20 cache-optimization implementation.
 */

#include "vj/runtime/cache_opt_impl.hpp"

#include "vj/cache_opt.hpp"

void* vj_cache_alloc(size_t size) {
    return vj::runtime::cache_alloc_impl(size);
}

void* vj_cache_calloc(size_t size) {
    return vj::runtime::cache_calloc_impl(size);
}

void vj_cache_free(void* ptr) {
    vj::runtime::cache_free_impl(ptr);
}

void* vj_cache_realloc(void* ptr, size_t new_size) {
    return vj::runtime::cache_realloc_impl(ptr, new_size);
}

bool vj_cache_array_init(VjCacheArray* array, size_t elem_size, size_t initial_capacity) {
    return vj::runtime::cache_array_init_impl(array, elem_size, initial_capacity);
}

void vj_cache_array_destroy(VjCacheArray* array) {
    vj::runtime::cache_array_destroy_impl(array);
}

bool vj_cache_array_push(VjCacheArray* array, const void* elem) {
    return vj::runtime::cache_array_push_impl(array, elem);
}

void* vj_cache_array_get(VjCacheArray* array, size_t index) {
    return vj::runtime::cache_array_get_impl(array, index);
}

void vj_cache_array_prefetch(VjCacheArray* array, size_t start_index, size_t count) {
    vj::runtime::cache_array_prefetch_impl(array, start_index, count);
}

void vj_cache_array_clear(VjCacheArray* array) {
    vj::runtime::cache_array_clear_impl(array);
}

bool vj_cache_hash_init(VjCacheHashTable* table, size_t initial_capacity,
                        uint64_t (*hash_fn)(const void*),
                        bool (*eq_fn)(const void*, const void*)) {
    return vj::runtime::cache_hash_init_impl(table, initial_capacity, hash_fn, eq_fn);
}

void vj_cache_hash_destroy(VjCacheHashTable* table) {
    vj::runtime::cache_hash_destroy_impl(table);
}

bool vj_cache_hash_put(VjCacheHashTable* table, void* key, void* value) {
    return vj::runtime::cache_hash_put_impl(table, key, value);
}

void* vj_cache_hash_get(VjCacheHashTable* table, const void* key) {
    return vj::runtime::cache_hash_get_impl(table, key);
}

bool vj_cache_hash_remove(VjCacheHashTable* table, const void* key) {
    return vj::runtime::cache_hash_remove_impl(table, key);
}

bool vj_cache_hash_contains(VjCacheHashTable* table, const void* key) {
    return vj::runtime::cache_hash_contains_impl(table, key);
}

void vj_cache_hash_clear(VjCacheHashTable* table) {
    vj::runtime::cache_hash_clear_impl(table);
}

VjHotColdPair* vj_hotcold_create(size_t hot_size, size_t cold_size) {
    return vj::runtime::hotcold_create_impl(hot_size, cold_size);
}

void vj_hotcold_destroy(VjHotColdPair* pair) {
    vj::runtime::hotcold_destroy_impl(pair);
}

bool vj_soa_init(VjSoAStorage* soa, size_t column_count, const size_t* elem_sizes,
                 size_t initial_rows) {
    return vj::runtime::soa_init_impl(soa, column_count, elem_sizes, initial_rows);
}

void vj_soa_destroy(VjSoAStorage* soa) {
    vj::runtime::soa_destroy_impl(soa);
}

size_t vj_soa_add_row(VjSoAStorage* soa, const void** columns) {
    return vj::runtime::soa_add_row_impl(soa, columns);
}

void* vj_soa_get(VjSoAStorage* soa, size_t column, size_t row) {
    return vj::runtime::soa_get_impl(soa, column, row);
}

void vj_soa_prefetch_column(VjSoAStorage* soa, size_t column, size_t start_row,
                            size_t count) {
    vj::runtime::soa_prefetch_column_impl(soa, column, start_row, count);
}

void vj_cache_analyze_sequential(size_t data_size, size_t elem_size, size_t access_count,
                                 VjCacheStats* stats) {
    vj::runtime::cache_analyze_sequential_impl(data_size, elem_size, access_count, stats);
}

void vj_cache_analyze_random(size_t data_size, size_t elem_size, size_t access_count,
                             VjCacheStats* stats) {
    vj::runtime::cache_analyze_random_impl(data_size, elem_size, access_count, stats);
}

size_t vj_cache_block_size(size_t elem_size, int cache_level) {
    return vj::runtime::cache_block_size_impl(elem_size, cache_level);
}

void vj_cache_print_stats(const VjCacheStats* stats) {
    vj::runtime::cache_print_stats_impl(stats);
}
