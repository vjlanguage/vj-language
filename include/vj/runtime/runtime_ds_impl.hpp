#pragma once
/** @file runtime_ds_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/runtime_ds.hpp"
namespace vj::runtime {
void small_map_init_impl(SmallMap* map);
void small_map_destroy_impl(SmallMap* map);
bool small_map_get_impl(const SmallMap* map, uint64_t key, uint64_t* out_value);
void small_map_set_impl(SmallMap* map, uint64_t key, uint64_t value);
bool small_map_delete_impl(SmallMap* map, uint64_t key);
bool small_map_has_impl(const SmallMap* map, uint64_t key);
size_t small_map_count_impl(const SmallMap* map);
void small_map_clear_impl(SmallMap* map);
void compact_array_init_impl(CompactArray* array);
void compact_array_init_capacity_impl(CompactArray* array, size_t capacity);
void compact_array_destroy_impl(CompactArray* array);
uint64_t compact_array_get_impl(const CompactArray* array, size_t index);
void compact_array_set_impl(CompactArray* array, size_t index, uint64_t value);
void compact_array_push_impl(CompactArray* array, uint64_t value);
uint64_t compact_array_pop_impl(CompactArray* array);
void compact_array_insert_impl(CompactArray* array, size_t index, uint64_t value);
void compact_array_remove_impl(CompactArray* array, size_t index);
size_t compact_array_length_impl(const CompactArray* array);
void compact_array_clear_impl(CompactArray* array);
void compact_array_reserve_impl(CompactArray* array, size_t capacity);
void compact_array_shrink_impl(CompactArray* array);
void rope_init_impl(RopeString* rope);
void rope_from_cstring_impl(RopeString* rope, const char* str);
void rope_from_substring_impl(RopeString* rope, const char* str, size_t start, size_t len);
void rope_destroy_impl(RopeString* rope);
size_t rope_length_impl(const RopeString* rope);
void rope_concat_impl(RopeString* result, const RopeString* left, const RopeString* right);
void rope_append_impl(RopeString* rope, const char* str);
void rope_append_rope_impl(RopeString* rope, const RopeString* other);
char rope_char_at_impl(const RopeString* rope, size_t index);
char* rope_to_cstring_impl(const RopeString* rope);
bool rope_equals_impl(const RopeString* a, const RopeString* b);
void rt_bitvec_init_impl(RuntimeBitVector* bv, size_t bit_count);
void rt_bitvec_destroy_impl(RuntimeBitVector* bv);
void rt_bitvec_clear_all_impl(RuntimeBitVector* bv);
void rt_bitvec_set_all_impl(RuntimeBitVector* bv);
size_t rt_bitvec_popcount_impl(const RuntimeBitVector* bv);
int64_t rt_bitvec_find_first_set_impl(const RuntimeBitVector* bv);
int64_t rt_bitvec_find_next_set_impl(const RuntimeBitVector* bv, size_t after);
void sparse_set_init_impl(SparseSet* set, size_t max_value);
void sparse_set_destroy_impl(SparseSet* set);
void sparse_set_add_impl(SparseSet* set, uint32_t value);
void sparse_set_remove_impl(SparseSet* set, uint32_t value);
void sparse_set_clear_impl(SparseSet* set);
size_t sparse_set_count_impl(const SparseSet* set);
void sparse_set_foreach_impl(const SparseSet* set, SparseSetIterator* fn, void* user_data);
void rt_deque_init_impl(RuntimeDeque* deque);
void rt_deque_init_capacity_impl(RuntimeDeque* deque, size_t capacity);
void rt_deque_destroy_impl(RuntimeDeque* deque);
void rt_deque_push_front_impl(RuntimeDeque* deque, uint64_t value);
void rt_deque_push_back_impl(RuntimeDeque* deque, uint64_t value);
uint64_t rt_deque_pop_front_impl(RuntimeDeque* deque);
uint64_t rt_deque_pop_back_impl(RuntimeDeque* deque);
uint64_t rt_deque_peek_front_impl(const RuntimeDeque* deque);
uint64_t rt_deque_peek_back_impl(const RuntimeDeque* deque);
uint64_t rt_deque_get_impl(const RuntimeDeque* deque, size_t index);
size_t rt_deque_count_impl(const RuntimeDeque* deque);
bool rt_deque_is_empty_impl(const RuntimeDeque* deque);
void rt_deque_clear_impl(RuntimeDeque* deque);
void ring_init_impl(RingBuffer* ring, size_t capacity);
void ring_destroy_impl(RingBuffer* ring);
bool ring_try_push_impl(RingBuffer* ring, uint64_t value);
bool ring_try_pop_impl(RingBuffer* ring, uint64_t* out_value);
bool ring_is_empty_impl(const RingBuffer* ring);
bool ring_is_full_impl(const RingBuffer* ring);
size_t ring_count_impl(const RingBuffer* ring);
void ic_pool_init_impl(ICCachePool* pool, size_t capacity);
void ic_pool_destroy_impl(ICCachePool* pool);
ICCacheEntry* ic_pool_alloc_impl(ICCachePool* pool);
void ic_pool_free_impl(ICCachePool* pool, ICCacheEntry* entry);
void ic_pool_invalidate_impl(ICCachePool* pool);
void ic_pool_stats_impl(const ICCachePool* pool, size_t* active, size_t* total);
}  // namespace vj::runtime
