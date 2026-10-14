/**
 * @file runtime_ds_interop.cpp
 * @brief C ABI bridge for runtime data-structure implementations.
 */
#include "vj/runtime/runtime_ds_impl.hpp"

#include "vj/runtime_ds.hpp"

void small_map_init(SmallMap* map) {
    vj::runtime::small_map_init_impl(map);
}

void small_map_destroy(SmallMap* map) {
    vj::runtime::small_map_destroy_impl(map);
}

bool small_map_get(const SmallMap* map, uint64_t key, uint64_t* out_value) {
    return vj::runtime::small_map_get_impl(map, key, out_value);
}

void small_map_set(SmallMap* map, uint64_t key, uint64_t value) {
    vj::runtime::small_map_set_impl(map, key, value);
}

bool small_map_delete(SmallMap* map, uint64_t key) {
    return vj::runtime::small_map_delete_impl(map, key);
}

bool small_map_has(const SmallMap* map, uint64_t key) {
    return vj::runtime::small_map_has_impl(map, key);
}

size_t small_map_count(const SmallMap* map) {
    return vj::runtime::small_map_count_impl(map);
}

void small_map_clear(SmallMap* map) {
    vj::runtime::small_map_clear_impl(map);
}

void compact_array_init(CompactArray* array) {
    vj::runtime::compact_array_init_impl(array);
}

void compact_array_init_capacity(CompactArray* array, size_t capacity) {
    vj::runtime::compact_array_init_capacity_impl(array, capacity);
}

void compact_array_destroy(CompactArray* array) {
    vj::runtime::compact_array_destroy_impl(array);
}

uint64_t compact_array_get(const CompactArray* array, size_t index) {
    return vj::runtime::compact_array_get_impl(array, index);
}

void compact_array_set(CompactArray* array, size_t index, uint64_t value) {
    vj::runtime::compact_array_set_impl(array, index, value);
}

void compact_array_push(CompactArray* array, uint64_t value) {
    vj::runtime::compact_array_push_impl(array, value);
}

uint64_t compact_array_pop(CompactArray* array) {
    return vj::runtime::compact_array_pop_impl(array);
}

void compact_array_insert(CompactArray* array, size_t index, uint64_t value) {
    vj::runtime::compact_array_insert_impl(array, index, value);
}

void compact_array_remove(CompactArray* array, size_t index) {
    vj::runtime::compact_array_remove_impl(array, index);
}

size_t compact_array_length(const CompactArray* array) {
    return vj::runtime::compact_array_length_impl(array);
}

void compact_array_clear(CompactArray* array) {
    vj::runtime::compact_array_clear_impl(array);
}

void compact_array_reserve(CompactArray* array, size_t capacity) {
    vj::runtime::compact_array_reserve_impl(array, capacity);
}

void compact_array_shrink(CompactArray* array) {
    vj::runtime::compact_array_shrink_impl(array);
}

void rope_init(RopeString* rope) {
    vj::runtime::rope_init_impl(rope);
}

void rope_from_cstring(RopeString* rope, const char* str) {
    vj::runtime::rope_from_cstring_impl(rope, str);
}

void rope_from_substring(RopeString* rope, const char* str, size_t start, size_t len) {
    vj::runtime::rope_from_substring_impl(rope, str, start, len);
}

void rope_destroy(RopeString* rope) {
    vj::runtime::rope_destroy_impl(rope);
}

size_t rope_length(const RopeString* rope) {
    return vj::runtime::rope_length_impl(rope);
}

void rope_concat(RopeString* result, const RopeString* left, const RopeString* right) {
    vj::runtime::rope_concat_impl(result, left, right);
}

void rope_append(RopeString* rope, const char* str) {
    vj::runtime::rope_append_impl(rope, str);
}

void rope_append_rope(RopeString* rope, const RopeString* other) {
    vj::runtime::rope_append_rope_impl(rope, other);
}

char rope_char_at(const RopeString* rope, size_t index) {
    return vj::runtime::rope_char_at_impl(rope, index);
}

char* rope_to_cstring(const RopeString* rope) {
    return vj::runtime::rope_to_cstring_impl(rope);
}

bool rope_equals(const RopeString* a, const RopeString* b) {
    return vj::runtime::rope_equals_impl(a, b);
}

void rt_bitvec_init(RuntimeBitVector* bv, size_t bit_count) {
    vj::runtime::rt_bitvec_init_impl(bv, bit_count);
}

void rt_bitvec_destroy(RuntimeBitVector* bv) {
    vj::runtime::rt_bitvec_destroy_impl(bv);
}

void rt_bitvec_clear_all(RuntimeBitVector* bv) {
    vj::runtime::rt_bitvec_clear_all_impl(bv);
}

void rt_bitvec_set_all(RuntimeBitVector* bv) {
    vj::runtime::rt_bitvec_set_all_impl(bv);
}

size_t rt_bitvec_popcount(const RuntimeBitVector* bv) {
    return vj::runtime::rt_bitvec_popcount_impl(bv);
}

int64_t rt_bitvec_find_first_set(const RuntimeBitVector* bv) {
    return vj::runtime::rt_bitvec_find_first_set_impl(bv);
}

int64_t rt_bitvec_find_next_set(const RuntimeBitVector* bv, size_t after) {
    return vj::runtime::rt_bitvec_find_next_set_impl(bv, after);
}

void sparse_set_init(SparseSet* set, size_t max_value) {
    vj::runtime::sparse_set_init_impl(set, max_value);
}

void sparse_set_destroy(SparseSet* set) {
    vj::runtime::sparse_set_destroy_impl(set);
}

void sparse_set_add(SparseSet* set, uint32_t value) {
    vj::runtime::sparse_set_add_impl(set, value);
}

void sparse_set_remove(SparseSet* set, uint32_t value) {
    vj::runtime::sparse_set_remove_impl(set, value);
}

void sparse_set_clear(SparseSet* set) {
    vj::runtime::sparse_set_clear_impl(set);
}

size_t sparse_set_count(const SparseSet* set) {
    return vj::runtime::sparse_set_count_impl(set);
}

void sparse_set_foreach(const SparseSet* set, SparseSetIterator* fn, void* user_data) {
    vj::runtime::sparse_set_foreach_impl(set, fn, user_data);
}

void rt_deque_init(RuntimeDeque* deque) {
    vj::runtime::rt_deque_init_impl(deque);
}

void rt_deque_init_capacity(RuntimeDeque* deque, size_t capacity) {
    vj::runtime::rt_deque_init_capacity_impl(deque, capacity);
}

void rt_deque_destroy(RuntimeDeque* deque) {
    vj::runtime::rt_deque_destroy_impl(deque);
}

void rt_deque_push_front(RuntimeDeque* deque, uint64_t value) {
    vj::runtime::rt_deque_push_front_impl(deque, value);
}

void rt_deque_push_back(RuntimeDeque* deque, uint64_t value) {
    vj::runtime::rt_deque_push_back_impl(deque, value);
}

uint64_t rt_deque_pop_front(RuntimeDeque* deque) {
    return vj::runtime::rt_deque_pop_front_impl(deque);
}

uint64_t rt_deque_pop_back(RuntimeDeque* deque) {
    return vj::runtime::rt_deque_pop_back_impl(deque);
}

uint64_t rt_deque_peek_front(const RuntimeDeque* deque) {
    return vj::runtime::rt_deque_peek_front_impl(deque);
}

uint64_t rt_deque_peek_back(const RuntimeDeque* deque) {
    return vj::runtime::rt_deque_peek_back_impl(deque);
}

uint64_t rt_deque_get(const RuntimeDeque* deque, size_t index) {
    return vj::runtime::rt_deque_get_impl(deque, index);
}

size_t rt_deque_count(const RuntimeDeque* deque) {
    return vj::runtime::rt_deque_count_impl(deque);
}

bool rt_deque_is_empty(const RuntimeDeque* deque) {
    return vj::runtime::rt_deque_is_empty_impl(deque);
}

void rt_deque_clear(RuntimeDeque* deque) {
    vj::runtime::rt_deque_clear_impl(deque);
}

void ring_init(RingBuffer* ring, size_t capacity) {
    vj::runtime::ring_init_impl(ring, capacity);
}

void ring_destroy(RingBuffer* ring) {
    vj::runtime::ring_destroy_impl(ring);
}

bool ring_try_push(RingBuffer* ring, uint64_t value) {
    return vj::runtime::ring_try_push_impl(ring, value);
}

bool ring_try_pop(RingBuffer* ring, uint64_t* out_value) {
    return vj::runtime::ring_try_pop_impl(ring, out_value);
}

bool ring_is_empty(const RingBuffer* ring) {
    return vj::runtime::ring_is_empty_impl(ring);
}

bool ring_is_full(const RingBuffer* ring) {
    return vj::runtime::ring_is_full_impl(ring);
}

size_t ring_count(const RingBuffer* ring) {
    return vj::runtime::ring_count_impl(ring);
}

void ic_pool_init(ICCachePool* pool, size_t capacity) {
    vj::runtime::ic_pool_init_impl(pool, capacity);
}

void ic_pool_destroy(ICCachePool* pool) {
    vj::runtime::ic_pool_destroy_impl(pool);
}

ICCacheEntry* ic_pool_alloc(ICCachePool* pool) {
    return vj::runtime::ic_pool_alloc_impl(pool);
}

void ic_pool_free(ICCachePool* pool, ICCacheEntry* entry) {
    vj::runtime::ic_pool_free_impl(pool, entry);
}

void ic_pool_invalidate(ICCachePool* pool) {
    vj::runtime::ic_pool_invalidate_impl(pool);
}

void ic_pool_stats(const ICCachePool* pool, size_t* active, size_t* total) {
    vj::runtime::ic_pool_stats_impl(pool, active, total);
}
