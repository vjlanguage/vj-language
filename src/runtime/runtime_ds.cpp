// Specialized Runtime Data Structures implementation for VJ Language
// High-performance collections for interpreter and JIT runtime

#include "vj/runtime/runtime_ds_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/runtime_ds.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cassert>

namespace vj::runtime::detail {

void rt_deque_init_capacity_state(RuntimeDeque* deque, size_t capacity);

// ============================================================================
// Small Map
// ============================================================================

void small_map_init_state(SmallMap* map) {
    memset(map, 0, sizeof(SmallMap));
}

void small_map_destroy_state(SmallMap* map) {
    if (map->is_hash && map->hash_data) {
        // Would free hash table here
        vj_heap_free(map->hash_data);
    }
    memset(map, 0, sizeof(SmallMap));
}

bool small_map_get_state(const SmallMap* map, uint64_t key, uint64_t* out_value) {
    if (map->is_hash) {
        // Hash table lookup - simplified
        return false;
    }
    
    // Linear search for inline storage
    for (uint8_t i = 0; i < map->count; i++) {
        if (map->keys[i] == key) {
            *out_value = map->values[i];
            return true;
        }
    }
    return false;
}

void small_map_set_state(SmallMap* map, uint64_t key, uint64_t value) {
    if (map->is_hash) {
        // Hash table insert - simplified
        return;
    }
    
    // Check if key already exists
    for (uint8_t i = 0; i < map->count; i++) {
        if (map->keys[i] == key) {
            map->values[i] = value;
            return;
        }
    }
    
    // Add new entry
    if (map->count < SMALL_MAP_INLINE_SIZE) {
        map->keys[map->count] = key;
        map->values[map->count] = value;
        map->count++;
    } else {
        // Transition to hash table
        map->is_hash = true;
        // Would allocate and populate hash table here
    }
}

bool small_map_delete_state(SmallMap* map, uint64_t key) {
    if (map->is_hash) {
        return false;
    }
    
    for (uint8_t i = 0; i < map->count; i++) {
        if (map->keys[i] == key) {
            // Shift remaining elements
            for (uint8_t j = i; j < map->count - 1; j++) {
                map->keys[j] = map->keys[j + 1];
                map->values[j] = map->values[j + 1];
            }
            map->count--;
            return true;
        }
    }
    return false;
}

bool small_map_has_state(const SmallMap* map, uint64_t key) {
    uint64_t unused;
    return small_map_get_state(map, key, &unused);
}

size_t small_map_count_state(const SmallMap* map) {
    return map->count;
}

void small_map_clear_state(SmallMap* map) {
    if (map->is_hash && map->hash_data) {
        vj_heap_free(map->hash_data);
        map->hash_data = nullptr;
        map->is_hash = false;
    }
    map->count = 0;
}

// ============================================================================
// Compact Array
// ============================================================================

#define COMPACT_ARRAY_INITIAL_CAP 8

void compact_array_init_state(CompactArray* array) {
    array->data = nullptr;
    array->length = 0;
    array->capacity = 0;
}

void compact_array_init_capacity_state(CompactArray* array, size_t capacity) {
    array->data = (uint64_t*)vj_heap_alloc(capacity * sizeof(uint64_t));
    array->length = 0;
    array->capacity = capacity > 0 ? (uint32_t)capacity : 0;
}

void compact_array_destroy_state(CompactArray* array) {
    vj_heap_free(array->data);
    array->data = nullptr;
    array->length = 0;
    array->capacity = 0;
}

static void compact_array_grow(CompactArray* array, size_t min_cap) {
    size_t new_cap = array->capacity == 0 ? COMPACT_ARRAY_INITIAL_CAP : array->capacity * 2;
    new_cap = std::max(new_cap, min_cap);

    array->data = (uint64_t*)vj_heap_realloc(array->data, new_cap * sizeof(uint64_t));
    array->capacity = (uint32_t)new_cap;
}

uint64_t compact_array_get_state(const CompactArray* array, size_t index) {
    assert(index < array->length);
    return array->data[index];
}

void compact_array_set_state(CompactArray* array, size_t index, uint64_t value) {
    assert(index < array->length);
    array->data[index] = value;
}

void compact_array_push_state(CompactArray* array, uint64_t value) {
    if (array->length >= array->capacity) {
        compact_array_grow(array, array->length + 1);
    }
    array->data[array->length++] = value;
}

uint64_t compact_array_pop_state(CompactArray* array) {
    assert(array->length > 0);
    return array->data[--array->length];
}

void compact_array_insert_state(CompactArray* array, size_t index, uint64_t value) {
    assert(index <= array->length);
    
    if (array->length >= array->capacity) {
        compact_array_grow(array, array->length + 1);
    }
    
    // Shift elements
    memmove(&array->data[index + 1], &array->data[index],
            (array->length - index) * sizeof(uint64_t));
    array->data[index] = value;
    array->length++;
}

void compact_array_remove_state(CompactArray* array, size_t index) {
    assert(index < array->length);
    
    // Shift elements
    memmove(&array->data[index], &array->data[index + 1],
            (array->length - index - 1) * sizeof(uint64_t));
    array->length--;
}

size_t compact_array_length_state(const CompactArray* array) {
    return array->length;
}

void compact_array_clear_state(CompactArray* array) {
    array->length = 0;
}

void compact_array_reserve_state(CompactArray* array, size_t capacity) {
    if (capacity > array->capacity) {
        compact_array_grow(array, capacity);
    }
}

void compact_array_shrink_state(CompactArray* array) {
    if (array->length < array->capacity) {
        if (array->length == 0) {
            vj_heap_free(array->data);
            array->data = nullptr;
            array->capacity = 0;
        } else {
            array->data = (uint64_t*)vj_heap_realloc(array->data, 
                                              array->length * sizeof(uint64_t));
            array->capacity = array->length;
        }
    }
}

// ============================================================================
// Rope String
// ============================================================================

static RopeNode* rope_node_create_leaf(const char* data, size_t len, bool copy) {
    RopeNode* node = (RopeNode*)vj_heap_alloc(sizeof(RopeNode));
    if (!node) return nullptr;
    
    node->type = ROPE_LEAF;
    node->length = len;
    node->weight = len;
    node->ref_count = 1;
    
    if (copy) {
        char* copy_data = (char*)vj_heap_alloc(len + 1);
        if (!copy_data) {
            vj_heap_free(node);
            return nullptr;
        }
        memcpy(copy_data, data, len);
        copy_data[len] = '\0';
        node->u.leaf.data = copy_data;
        node->u.leaf.owned = true;
    } else {
        node->u.leaf.data = data;
        node->u.leaf.owned = false;
    }
    
    return node;
}

static RopeNode* rope_node_create_concat(RopeNode* left, RopeNode* right) {
    RopeNode* node = (RopeNode*)vj_heap_alloc(sizeof(RopeNode));
    if (!node) return nullptr;
    
    node->type = ROPE_CONCAT;
    node->length = left->length + right->length;
    node->weight = left->length;
    node->ref_count = 1;
    node->u.concat.left = left;
    node->u.concat.right = right;
    
    left->ref_count++;
    right->ref_count++;
    
    return node;
}

static void rope_node_release(RopeNode* node) {
    if (!node) return;
    
    node->ref_count--;
    if (node->ref_count > 0) return;
    
    if (node->type == ROPE_LEAF) {
        if (node->u.leaf.owned) {
            vj_heap_free((void*)node->u.leaf.data);
        }
    } else {
        rope_node_release(node->u.concat.left);
        rope_node_release(node->u.concat.right);
    }
    
    vj_heap_free(node);
}

void rope_init_state(RopeString* rope) {
    rope->root = nullptr;
}

void rope_from_cstring_state(RopeString* rope, const char* str) {
    if (!str || *str == '\0') {
        rope->root = nullptr;
        return;
    }
    rope->root = rope_node_create_leaf(str, strlen(str), true);
}

void rope_from_substring_state(RopeString* rope, const char* str, size_t start, size_t len) {
    rope->root = rope_node_create_leaf(str + start, len, true);
}

void rope_destroy_state(RopeString* rope) {
    rope_node_release(rope->root);
    rope->root = nullptr;
}

size_t rope_length_state(const RopeString* rope) {
    return rope->root ? rope->root->length : 0;
}

void rope_concat_state(RopeString* result, const RopeString* left, const RopeString* right) {
    if (!left->root) {
        result->root = right->root;
        if (result->root) result->root->ref_count++;
        return;
    }
    if (!right->root) {
        result->root = left->root;
        if (result->root) result->root->ref_count++;
        return;
    }
    
    result->root = rope_node_create_concat(left->root, right->root);
}

void rope_append_state(RopeString* rope, const char* str) {
    if (!str || *str == '\0') return;
    
    RopeNode* new_node = rope_node_create_leaf(str, strlen(str), true);
    if (!new_node) return;
    
    if (!rope->root) {
        rope->root = new_node;
    } else {
        RopeNode* concat = rope_node_create_concat(rope->root, new_node);
        rope_node_release(new_node);  // Concat incremented refcount
        rope_node_release(rope->root);
        rope->root = concat;
    }
}

void rope_append_rope_state(RopeString* rope, const RopeString* other) {
    if (!other->root) return;
    
    if (!rope->root) {
        rope->root = other->root;
        rope->root->ref_count++;
    } else {
        RopeNode* concat = rope_node_create_concat(rope->root, other->root);
        rope_node_release(rope->root);
        rope->root = concat;
    }
}

static char rope_node_char_at(const RopeNode* node, size_t index) {
    if (node->type == ROPE_LEAF) {
        return node->u.leaf.data[index];
    }
    
    if (index < node->weight) {
        return rope_node_char_at(node->u.concat.left, index);
    }
    return rope_node_char_at(node->u.concat.right, index - node->weight);
}

char rope_char_at_state(const RopeString* rope, size_t index) {
    if (!rope->root || index >= rope->root->length) return '\0';
    return rope_node_char_at(rope->root, index);
}

static void rope_node_to_cstring(const RopeNode* node, char* buffer, size_t* offset) {
    if (node->type == ROPE_LEAF) {
        memcpy(buffer + *offset, node->u.leaf.data, node->length);
        *offset += node->length;
    } else {
        rope_node_to_cstring(node->u.concat.left, buffer, offset);
        rope_node_to_cstring(node->u.concat.right, buffer, offset);
    }
}

char* rope_to_cstring_state(const RopeString* rope) {
    if (!rope->root) {
        char* empty = (char*)vj_heap_alloc(1);
        if (empty) empty[0] = '\0';
        return empty;
    }

    size_t const len = rope->root->length;
    char* buffer = (char*)vj_heap_alloc(len + 1);
    if (!buffer) return nullptr;
    
    size_t offset = 0;
    rope_node_to_cstring(rope->root, buffer, &offset);
    buffer[len] = '\0';
    
    return buffer;
}

bool rope_equals_state(const RopeString* a, const RopeString* b) {
    if (rope_length_state(a) != rope_length_state(b)) return false;
    
    // Simple character-by-character comparison
    // Could be optimized with leaf-to-leaf comparison
    size_t const len = rope_length_state(a);
    for (size_t i = 0; i < len; i++) {
        if (rope_char_at_state(a, i) != rope_char_at_state(b, i)) {
            return false;
        }
    }
    return true;
}

// ============================================================================
// Bit Vector
// ============================================================================

void rt_bitvec_init_state(RuntimeBitVector* bv, size_t bit_count) {
    bv->bit_count = bit_count;
    bv->word_count = (bit_count + 63) / 64;
    bv->bits = (uint64_t*)vj_heap_calloc(bv->word_count, sizeof(uint64_t));
}

void rt_bitvec_destroy_state(RuntimeBitVector* bv) {
    vj_heap_free(bv->bits);
    bv->bits = nullptr;
    bv->bit_count = 0;
    bv->word_count = 0;
}

void rt_bitvec_clear_all_state(RuntimeBitVector* bv) {
    memset(bv->bits, 0, bv->word_count * sizeof(uint64_t));
}

void rt_bitvec_set_all_state(RuntimeBitVector* bv) {
    memset(bv->bits, 0xFF, bv->word_count * sizeof(uint64_t));
    
    // Clear excess bits in last word
    size_t const excess = (bv->word_count * 64) - bv->bit_count;
    if (excess > 0) {
        bv->bits[bv->word_count - 1] &= (1ULL << (64 - excess)) - 1;
    }
}

size_t rt_bitvec_popcount_state(const RuntimeBitVector* bv) {
    size_t count = 0;
    for (size_t i = 0; i < bv->word_count; i++) {
        count += __builtin_popcountll(bv->bits[i]);
    }
    return count;
}

int64_t rt_bitvec_find_first_set_state(const RuntimeBitVector* bv) {
    for (size_t i = 0; i < bv->word_count; i++) {
        if (bv->bits[i] != 0) {
            int const bit = __builtin_ctzll(bv->bits[i]);
            size_t const result = (i * 64) + bit;
            return result < bv->bit_count ? (int64_t)result : -1;
        }
    }
    return -1;
}

int64_t rt_bitvec_find_next_set_state(const RuntimeBitVector* bv, size_t after) {
    if (after + 1 >= bv->bit_count) return -1;

    size_t const start_idx = after + 1;
    size_t word_idx = start_idx / 64;
    size_t const bit_idx = start_idx % 64;

    // Check remaining bits in first word
    if (bit_idx > 0) {
        uint64_t const masked = bv->bits[word_idx] & ~((1ULL << bit_idx) - 1);
        if (masked != 0) {
            size_t const result = (word_idx * 64) + __builtin_ctzll(masked);
            return result < bv->bit_count ? (int64_t)result : -1;
        }
        word_idx++;
    }
    
    // Check remaining words
    for (; word_idx < bv->word_count; word_idx++) {
        if (bv->bits[word_idx] != 0) {
            size_t const result = (word_idx * 64) + __builtin_ctzll(bv->bits[word_idx]);
            return result < bv->bit_count ? (int64_t)result : -1;
        }
    }
    
    return -1;
}

// ============================================================================
// Sparse Set
// ============================================================================

void sparse_set_init_state(SparseSet* set, size_t max_value) {
    set->dense = (uint32_t*)vj_heap_alloc(max_value * sizeof(uint32_t));
    set->sparse = (uint32_t*)vj_heap_alloc(max_value * sizeof(uint32_t));
    set->count = 0;
    set->capacity = max_value;
}

void sparse_set_destroy_state(SparseSet* set) {
    vj_heap_free(set->dense);
    vj_heap_free(set->sparse);
    set->dense = nullptr;
    set->sparse = nullptr;
    set->count = 0;
    set->capacity = 0;
}

void sparse_set_add_state(SparseSet* set, uint32_t value) {
    if (value >= set->capacity) return;
    if (sparse_set_contains(set, value)) return;
    
    set->sparse[value] = (uint32_t)set->count;
    set->dense[set->count] = value;
    set->count++;
}

void sparse_set_remove_state(SparseSet* set, uint32_t value) {
    if (!sparse_set_contains(set, value)) return;
    
    // Swap with last element
    uint32_t const idx = set->sparse[value];
    uint32_t const last = set->dense[set->count - 1];

    set->dense[idx] = last;
    set->sparse[last] = idx;
    set->count--;
}

void sparse_set_clear_state(SparseSet* set) {
    set->count = 0;
}

size_t sparse_set_count_state(const SparseSet* set) {
    return set->count;
}

void sparse_set_foreach_state(const SparseSet* set, SparseSetIterator* fn, void* user_data) {
    for (size_t i = 0; i < set->count; i++) {
        fn(set->dense[i], user_data);
    }
}

// ============================================================================
// Deque
// ============================================================================

#define DEQUE_INITIAL_CAP 16

static size_t next_power_of_2(size_t n) {
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    n |= n >> 8;
    n |= n >> 16;
    n |= n >> 32;
    return n + 1;
}

void rt_deque_init_state(RuntimeDeque* deque) {
    rt_deque_init_capacity_state(deque, DEQUE_INITIAL_CAP);
}

void rt_deque_init_capacity_state(RuntimeDeque* deque, size_t capacity) {
    capacity = next_power_of_2(capacity);
    deque->data = (uint64_t*)vj_heap_alloc(capacity * sizeof(uint64_t));
    deque->capacity = capacity;
    deque->head = 0;
    deque->tail = 0;
    deque->count = 0;
}

void rt_deque_destroy_state(RuntimeDeque* deque) {
    vj_heap_free(deque->data);
    deque->data = nullptr;
    deque->capacity = 0;
    deque->count = 0;
}

static bool rt_deque_grow(RuntimeDeque* deque) {
    if (!deque || !deque->data || deque->capacity == 0 || deque->count > deque->capacity) {
        return false;
    }
    size_t const new_cap = deque->capacity * 2;
    uint64_t* new_data = (uint64_t*)vj_heap_alloc(new_cap * sizeof(uint64_t));
    if (!new_data) return false;
    
    // Copy elements in order
    for (size_t i = 0; i < deque->count; i++) {
        new_data[i] = deque->data[(deque->head + i) % deque->capacity]; // NOLINT(clang-analyzer-security.ArrayBound): count is bounded by the allocated ring capacity.
    }
    
    vj_heap_free(deque->data);
    deque->data = new_data;
    deque->capacity = new_cap;
    deque->head = 0;
    deque->tail = deque->count;
    return true;
}

void rt_deque_push_front_state(RuntimeDeque* deque, uint64_t value) {
    if (deque->count >= deque->capacity) {
        if (!rt_deque_grow(deque)) return;
    }
    if (deque->capacity == 0) return;
    
    deque->head = (deque->head - 1 + deque->capacity) % deque->capacity;
    deque->data[deque->head] = value;
    deque->count++;
}

void rt_deque_push_back_state(RuntimeDeque* deque, uint64_t value) {
    if (deque->count >= deque->capacity) {
        if (!rt_deque_grow(deque)) return;
    }
    if (deque->capacity == 0) return;
    
    deque->data[deque->tail] = value;
    deque->tail = (deque->tail + 1) % deque->capacity;
    deque->count++;
}

uint64_t rt_deque_pop_front_state(RuntimeDeque* deque) {
    assert(deque->count > 0);

    uint64_t const value = deque->data[deque->head];
    deque->head = (deque->head + 1) % deque->capacity;
    deque->count--;
    
    return value;
}

uint64_t rt_deque_pop_back_state(RuntimeDeque* deque) {
    assert(deque->count > 0);
    
    deque->tail = (deque->tail - 1 + deque->capacity) % deque->capacity;
    deque->count--;
    
    return deque->data[deque->tail];
}

uint64_t rt_deque_peek_front_state(const RuntimeDeque* deque) {
    assert(deque->count > 0);
    return deque->data[deque->head];
}

uint64_t rt_deque_peek_back_state(const RuntimeDeque* deque) {
    assert(deque->count > 0);
    size_t const idx = (deque->tail - 1 + deque->capacity) % deque->capacity;
    return deque->data[idx];
}

uint64_t rt_deque_get_state(const RuntimeDeque* deque, size_t index) {
    assert(index < deque->count);
    return deque->data[(deque->head + index) % deque->capacity];
}

size_t rt_deque_count_state(const RuntimeDeque* deque) {
    return deque->count;
}

bool rt_deque_is_empty_state(const RuntimeDeque* deque) {
    return deque->count == 0;
}

void rt_deque_clear_state(RuntimeDeque* deque) {
    deque->head = 0;
    deque->tail = 0;
    deque->count = 0;
}

// ============================================================================
// Ring Buffer
// ============================================================================

void ring_init_state(RingBuffer* ring, size_t capacity) {
    capacity = next_power_of_2(capacity);
    ring->data = (uint64_t*)vj_heap_alloc(capacity * sizeof(uint64_t));
    ring->capacity = capacity;
    ring->mask = capacity - 1;
    ring->head = 0;
    ring->tail = 0;
}

void ring_destroy_state(RingBuffer* ring) {
    vj_heap_free(ring->data);
    ring->data = nullptr;
    ring->capacity = 0;
}

bool ring_try_push_state(RingBuffer* ring, uint64_t value) {
    size_t const next = (ring->head + 1) & ring->mask;
    if (next == ring->tail) {
        return false;  // Full
    }
    
    ring->data[ring->head] = value;
    ring->head = next;
    return true;
}

bool ring_try_pop_state(RingBuffer* ring, uint64_t* out_value) {
    if (ring->tail == ring->head) {
        return false;  // Empty
    }
    
    *out_value = ring->data[ring->tail];
    ring->tail = (ring->tail + 1) & ring->mask;
    return true;
}

bool ring_is_empty_state(const RingBuffer* ring) {
    return ring->head == ring->tail;
}

bool ring_is_full_state(const RingBuffer* ring) {
    return ((ring->head + 1) & ring->mask) == ring->tail;
}

size_t ring_count_state(const RingBuffer* ring) {
    if (ring->head >= ring->tail) {
        return ring->head - ring->tail;
    }
    return ring->capacity - ring->tail + ring->head;
}

// ============================================================================
// IC Cache Pool
// ============================================================================

void ic_pool_init_state(ICCachePool* pool, size_t capacity) {
    pool->entries = (ICCacheEntry*)vj_heap_calloc(capacity, sizeof(ICCacheEntry));
    pool->count = 0;
    pool->capacity = capacity;
    pool->generation = 1;
}

void ic_pool_destroy_state(ICCachePool* pool) {
    vj_heap_free(pool->entries);
    pool->entries = nullptr;
    pool->count = 0;
    pool->capacity = 0;
}

ICCacheEntry* ic_pool_alloc_state(ICCachePool* pool) {
    if (pool->count >= pool->capacity) {
        return nullptr;
    }
    
    ICCacheEntry* entry = &pool->entries[pool->count++];
    entry->shape = nullptr;
    entry->offset = 0;
    entry->hit_count = 0;
    entry->generation = pool->generation;
    
    return entry;
}

void ic_pool_free_state(ICCachePool* pool, ICCacheEntry* entry) {
    (void)pool;
    // Mark as invalid by setting generation to 0
    entry->generation = 0;
    entry->shape = nullptr;
}

void ic_pool_invalidate_state(ICCachePool* pool) {
    // Bump generation to invalidate all entries
    pool->generation++;
    if (pool->generation == 0) pool->generation = 1;  // Avoid 0
}

void ic_pool_stats_state(const ICCachePool* pool, size_t* active, size_t* total) {
    *total = pool->count;
    *active = 0;
    
    for (size_t i = 0; i < pool->count; i++) {
        if (pool->entries[i].generation == pool->generation) {
            (*active)++;
        }
    }
}

}  // namespace vj::runtime::detail

namespace vj::runtime {
void small_map_init_impl(SmallMap* map) {
    detail::small_map_init_state(map);
}

void small_map_destroy_impl(SmallMap* map) {
    detail::small_map_destroy_state(map);
}

bool small_map_get_impl(const SmallMap* map, uint64_t key, uint64_t* out_value) {
    return detail::small_map_get_state(map, key, out_value);
}

void small_map_set_impl(SmallMap* map, uint64_t key, uint64_t value) {
    detail::small_map_set_state(map, key, value);
}

bool small_map_delete_impl(SmallMap* map, uint64_t key) {
    return detail::small_map_delete_state(map, key);
}

bool small_map_has_impl(const SmallMap* map, uint64_t key) {
    return detail::small_map_has_state(map, key);
}

size_t small_map_count_impl(const SmallMap* map) {
    return detail::small_map_count_state(map);
}

void small_map_clear_impl(SmallMap* map) {
    detail::small_map_clear_state(map);
}

void compact_array_init_impl(CompactArray* array) {
    detail::compact_array_init_state(array);
}

void compact_array_init_capacity_impl(CompactArray* array, size_t capacity) {
    detail::compact_array_init_capacity_state(array, capacity);
}

void compact_array_destroy_impl(CompactArray* array) {
    detail::compact_array_destroy_state(array);
}

uint64_t compact_array_get_impl(const CompactArray* array, size_t index) {
    return detail::compact_array_get_state(array, index);
}

void compact_array_set_impl(CompactArray* array, size_t index, uint64_t value) {
    detail::compact_array_set_state(array, index, value);
}

void compact_array_push_impl(CompactArray* array, uint64_t value) {
    detail::compact_array_push_state(array, value);
}

uint64_t compact_array_pop_impl(CompactArray* array) {
    return detail::compact_array_pop_state(array);
}

void compact_array_insert_impl(CompactArray* array, size_t index, uint64_t value) {
    detail::compact_array_insert_state(array, index, value);
}

void compact_array_remove_impl(CompactArray* array, size_t index) {
    detail::compact_array_remove_state(array, index);
}

size_t compact_array_length_impl(const CompactArray* array) {
    return detail::compact_array_length_state(array);
}

void compact_array_clear_impl(CompactArray* array) {
    detail::compact_array_clear_state(array);
}

void compact_array_reserve_impl(CompactArray* array, size_t capacity) {
    detail::compact_array_reserve_state(array, capacity);
}

void compact_array_shrink_impl(CompactArray* array) {
    detail::compact_array_shrink_state(array);
}

void rope_init_impl(RopeString* rope) {
    detail::rope_init_state(rope);
}

void rope_from_cstring_impl(RopeString* rope, const char* str) {
    detail::rope_from_cstring_state(rope, str);
}

void rope_from_substring_impl(RopeString* rope, const char* str, size_t start, size_t len) {
    detail::rope_from_substring_state(rope, str, start, len);
}

void rope_destroy_impl(RopeString* rope) {
    detail::rope_destroy_state(rope);
}

size_t rope_length_impl(const RopeString* rope) {
    return detail::rope_length_state(rope);
}

void rope_concat_impl(RopeString* result, const RopeString* left, const RopeString* right) {
    detail::rope_concat_state(result, left, right);
}

void rope_append_impl(RopeString* rope, const char* str) {
    detail::rope_append_state(rope, str);
}

void rope_append_rope_impl(RopeString* rope, const RopeString* other) {
    detail::rope_append_rope_state(rope, other);
}

char rope_char_at_impl(const RopeString* rope, size_t index) {
    return detail::rope_char_at_state(rope, index);
}

char* rope_to_cstring_impl(const RopeString* rope) {
    return detail::rope_to_cstring_state(rope);
}

bool rope_equals_impl(const RopeString* a, const RopeString* b) {
    return detail::rope_equals_state(a, b);
}

void rt_bitvec_init_impl(RuntimeBitVector* bv, size_t bit_count) {
    detail::rt_bitvec_init_state(bv, bit_count);
}

void rt_bitvec_destroy_impl(RuntimeBitVector* bv) {
    detail::rt_bitvec_destroy_state(bv);
}

void rt_bitvec_clear_all_impl(RuntimeBitVector* bv) {
    detail::rt_bitvec_clear_all_state(bv);
}

void rt_bitvec_set_all_impl(RuntimeBitVector* bv) {
    detail::rt_bitvec_set_all_state(bv);
}

size_t rt_bitvec_popcount_impl(const RuntimeBitVector* bv) {
    return detail::rt_bitvec_popcount_state(bv);
}

int64_t rt_bitvec_find_first_set_impl(const RuntimeBitVector* bv) {
    return detail::rt_bitvec_find_first_set_state(bv);
}

int64_t rt_bitvec_find_next_set_impl(const RuntimeBitVector* bv, size_t after) {
    return detail::rt_bitvec_find_next_set_state(bv, after);
}

void sparse_set_init_impl(SparseSet* set, size_t max_value) {
    detail::sparse_set_init_state(set, max_value);
}

void sparse_set_destroy_impl(SparseSet* set) {
    detail::sparse_set_destroy_state(set);
}

void sparse_set_add_impl(SparseSet* set, uint32_t value) {
    detail::sparse_set_add_state(set, value);
}

void sparse_set_remove_impl(SparseSet* set, uint32_t value) {
    detail::sparse_set_remove_state(set, value);
}

void sparse_set_clear_impl(SparseSet* set) {
    detail::sparse_set_clear_state(set);
}

size_t sparse_set_count_impl(const SparseSet* set) {
    return detail::sparse_set_count_state(set);
}

void sparse_set_foreach_impl(const SparseSet* set, SparseSetIterator* fn, void* user_data) {
    detail::sparse_set_foreach_state(set, fn, user_data);
}

void rt_deque_init_impl(RuntimeDeque* deque) {
    detail::rt_deque_init_state(deque);
}

void rt_deque_init_capacity_impl(RuntimeDeque* deque, size_t capacity) {
    detail::rt_deque_init_capacity_state(deque, capacity);
}

void rt_deque_destroy_impl(RuntimeDeque* deque) {
    detail::rt_deque_destroy_state(deque);
}

void rt_deque_push_front_impl(RuntimeDeque* deque, uint64_t value) {
    detail::rt_deque_push_front_state(deque, value);
}

void rt_deque_push_back_impl(RuntimeDeque* deque, uint64_t value) {
    detail::rt_deque_push_back_state(deque, value);
}

uint64_t rt_deque_pop_front_impl(RuntimeDeque* deque) {
    return detail::rt_deque_pop_front_state(deque);
}

uint64_t rt_deque_pop_back_impl(RuntimeDeque* deque) {
    return detail::rt_deque_pop_back_state(deque);
}

uint64_t rt_deque_peek_front_impl(const RuntimeDeque* deque) {
    return detail::rt_deque_peek_front_state(deque);
}

uint64_t rt_deque_peek_back_impl(const RuntimeDeque* deque) {
    return detail::rt_deque_peek_back_state(deque);
}

uint64_t rt_deque_get_impl(const RuntimeDeque* deque, size_t index) {
    return detail::rt_deque_get_state(deque, index);
}

size_t rt_deque_count_impl(const RuntimeDeque* deque) {
    return detail::rt_deque_count_state(deque);
}

bool rt_deque_is_empty_impl(const RuntimeDeque* deque) {
    return detail::rt_deque_is_empty_state(deque);
}

void rt_deque_clear_impl(RuntimeDeque* deque) {
    detail::rt_deque_clear_state(deque);
}

void ring_init_impl(RingBuffer* ring, size_t capacity) {
    detail::ring_init_state(ring, capacity);
}

void ring_destroy_impl(RingBuffer* ring) {
    detail::ring_destroy_state(ring);
}

bool ring_try_push_impl(RingBuffer* ring, uint64_t value) {
    return detail::ring_try_push_state(ring, value);
}

bool ring_try_pop_impl(RingBuffer* ring, uint64_t* out_value) {
    return detail::ring_try_pop_state(ring, out_value);
}

bool ring_is_empty_impl(const RingBuffer* ring) {
    return detail::ring_is_empty_state(ring);
}

bool ring_is_full_impl(const RingBuffer* ring) {
    return detail::ring_is_full_state(ring);
}

size_t ring_count_impl(const RingBuffer* ring) {
    return detail::ring_count_state(ring);
}

void ic_pool_init_impl(ICCachePool* pool, size_t capacity) {
    detail::ic_pool_init_state(pool, capacity);
}

void ic_pool_destroy_impl(ICCachePool* pool) {
    detail::ic_pool_destroy_state(pool);
}

ICCacheEntry* ic_pool_alloc_impl(ICCachePool* pool) {
    return detail::ic_pool_alloc_state(pool);
}

void ic_pool_free_impl(ICCachePool* pool, ICCacheEntry* entry) {
    detail::ic_pool_free_state(pool, entry);
}

void ic_pool_invalidate_impl(ICCachePool* pool) {
    detail::ic_pool_invalidate_state(pool);
}

void ic_pool_stats_impl(const ICCachePool* pool, size_t* active, size_t* total) {
    detail::ic_pool_stats_state(pool, active, total);
}

}  // namespace vj::runtime
