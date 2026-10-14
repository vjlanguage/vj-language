// Specialized Runtime Data Structures for VJ Language
// High-performance collections for interpreter and JIT runtime

#ifndef VJ_RUNTIME_DS_HPP
#define VJ_RUNTIME_DS_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Small Map (Optimized for < 8 entries)
// ============================================================================

// Uses linear search for small sizes, transitions to hash for larger
#define SMALL_MAP_INLINE_SIZE 8

struct SmallMap {
    uint64_t keys[SMALL_MAP_INLINE_SIZE];
    uint64_t values[SMALL_MAP_INLINE_SIZE];
    uint8_t count;
    bool is_hash;    // True if transitioned to hash table
    void* hash_data; // Hash table data (when is_hash is true)
};

// Initialize a small map
void small_map_init(SmallMap* map);

// Destroy a small map
void small_map_destroy(SmallMap* map);

// Get value by key (returns false if not found)
bool small_map_get(const SmallMap* map, uint64_t key, uint64_t* out_value);

// Set value for key
void small_map_set(SmallMap* map, uint64_t key, uint64_t value);

// Delete key (returns true if key existed)
bool small_map_delete(SmallMap* map, uint64_t key);

// Check if key exists
bool small_map_has(const SmallMap* map, uint64_t key);

// Get count of entries
size_t small_map_count(const SmallMap* map);

// Clear all entries
void small_map_clear(SmallMap* map);

// ============================================================================
// Compact Array (Cache-friendly dynamic array)
// ============================================================================

struct CompactArray {
    uint64_t* data;
    uint32_t length;
    uint32_t capacity;
};

// Initialize a compact array
void compact_array_init(CompactArray* array);

// Initialize with capacity
void compact_array_init_capacity(CompactArray* array, size_t capacity);

// Destroy a compact array
void compact_array_destroy(CompactArray* array);

// Get element at index
uint64_t compact_array_get(const CompactArray* array, size_t index);

// Set element at index
void compact_array_set(CompactArray* array, size_t index, uint64_t value);

// Push element to end
void compact_array_push(CompactArray* array, uint64_t value);

// Pop element from end
uint64_t compact_array_pop(CompactArray* array);

// Insert at index
void compact_array_insert(CompactArray* array, size_t index, uint64_t value);

// Remove at index
void compact_array_remove(CompactArray* array, size_t index);

// Get length
size_t compact_array_length(const CompactArray* array);

// Clear array
void compact_array_clear(CompactArray* array);

// Reserve capacity
void compact_array_reserve(CompactArray* array, size_t capacity);

// Shrink to fit
void compact_array_shrink(CompactArray* array);

// ============================================================================
// Rope String (Efficient string concatenation)
// ============================================================================

struct RopeNode;

enum RopeNodeType {
    ROPE_LEAF,
    ROPE_CONCAT,
};

struct RopeLeafData {
    const char* data;
    bool owned;
};

struct RopeConcatData {
    RopeNode* left;
    RopeNode* right;
};

struct RopeNode {
    RopeNodeType type;
    size_t length;          // Total length of this node
    size_t weight;          // Length of left subtree
    uint32_t ref_count;     // Reference count
    union {
        RopeLeafData leaf;
        RopeConcatData concat;
    } u;
};

struct RopeString {
    RopeNode* root;
};

// Create an empty rope
void rope_init(RopeString* rope);

// Create a rope from a C string
void rope_from_cstring(RopeString* rope, const char* str);

// Create a rope from a substring
void rope_from_substring(RopeString* rope, const char* str, size_t start, size_t len);

// Destroy a rope
void rope_destroy(RopeString* rope);

// Get length
size_t rope_length(const RopeString* rope);

// Concatenate two ropes (creates new rope)
void rope_concat(RopeString* result, const RopeString* left, const RopeString* right);

// Append string to rope
void rope_append(RopeString* rope, const char* str);

// Append another rope
void rope_append_rope(RopeString* rope, const RopeString* other);

// Get character at index
char rope_char_at(const RopeString* rope, size_t index);

// Extract substring
void rope_substring(RopeString* result, const RopeString* rope, size_t start, size_t len);

// Convert to C string (caller must free)
char* rope_to_cstring(const RopeString* rope);

// Compare ropes
int rope_compare(const RopeString* a, const RopeString* b);

// Check equality
bool rope_equals(const RopeString* a, const RopeString* b);

// ============================================================================
// Bit Vector
// ============================================================================

struct RuntimeBitVector {
    uint64_t* bits;
    size_t bit_count;
    size_t word_count;
};

// Initialize a bit vector
void rt_bitvec_init(RuntimeBitVector* bv, size_t bit_count);

// Destroy a bit vector
void rt_bitvec_destroy(RuntimeBitVector* bv);

// Set a bit
static inline void rt_bitvec_set(RuntimeBitVector* bv, size_t index) {
    bv->bits[index / 64] |= (1ULL << (index % 64));
}

// Clear a bit
static inline void rt_bitvec_clear(RuntimeBitVector* bv, size_t index) {
    bv->bits[index / 64] &= ~(1ULL << (index % 64));
}

// Test a bit
static inline bool rt_bitvec_test(const RuntimeBitVector* bv, size_t index) {
    return (bv->bits[index / 64] & (1ULL << (index % 64))) != 0;
}

// Toggle a bit
static inline void rt_bitvec_toggle(RuntimeBitVector* bv, size_t index) {
    bv->bits[index / 64] ^= (1ULL << (index % 64));
}

// Clear all bits
void rt_bitvec_clear_all(RuntimeBitVector* bv);

// Set all bits
void rt_bitvec_set_all(RuntimeBitVector* bv);

// Count set bits
size_t rt_bitvec_popcount(const RuntimeBitVector* bv);

// Find first set bit (-1 if none)
int64_t rt_bitvec_find_first_set(const RuntimeBitVector* bv);

// Find next set bit after index (-1 if none)
int64_t rt_bitvec_find_next_set(const RuntimeBitVector* bv, size_t after);

// ============================================================================
// Sparse Set (Fast set with O(1) operations)
// ============================================================================

struct SparseSet {
    uint32_t* dense;     // Dense array of values
    uint32_t* sparse;    // Sparse array of indices
    size_t count;        // Number of elements
    size_t capacity;     // Maximum value + 1
};

// Initialize a sparse set
void sparse_set_init(SparseSet* set, size_t max_value);

// Destroy a sparse set
void sparse_set_destroy(SparseSet* set);

// Check if value is in set
static inline bool sparse_set_contains(const SparseSet* set, uint32_t value) {
    if (value >= set->capacity) return false;
    uint32_t idx = set->sparse[value];
    return idx < set->count && set->dense[idx] == value;
}

// Add value to set
void sparse_set_add(SparseSet* set, uint32_t value);

// Remove value from set
void sparse_set_remove(SparseSet* set, uint32_t value);

// Clear all elements
void sparse_set_clear(SparseSet* set);

// Get count
size_t sparse_set_count(const SparseSet* set);

// Iterate over elements
using SparseSetIterator = void(uint32_t value, void* user_data);
void sparse_set_foreach(const SparseSet* set, SparseSetIterator* fn, void* user_data);

// ============================================================================
// Double-Ended Queue (Deque)
// ============================================================================

struct RuntimeDeque {
    uint64_t* data;
    size_t head;        // Index of first element
    size_t tail;        // Index after last element
    size_t capacity;    // Must be power of 2
    size_t count;       // Number of elements
};

// Initialize a deque
void rt_deque_init(RuntimeDeque* deque);

// Initialize with capacity
void rt_deque_init_capacity(RuntimeDeque* deque, size_t capacity);

// Destroy a deque
void rt_deque_destroy(RuntimeDeque* deque);

// Push to front
void rt_deque_push_front(RuntimeDeque* deque, uint64_t value);

// Push to back
void rt_deque_push_back(RuntimeDeque* deque, uint64_t value);

// Pop from front
uint64_t rt_deque_pop_front(RuntimeDeque* deque);

// Pop from back
uint64_t rt_deque_pop_back(RuntimeDeque* deque);

// Peek front
uint64_t rt_deque_peek_front(const RuntimeDeque* deque);

// Peek back
uint64_t rt_deque_peek_back(const RuntimeDeque* deque);

// Get element at index
uint64_t rt_deque_get(const RuntimeDeque* deque, size_t index);

// Get count
size_t rt_deque_count(const RuntimeDeque* deque);

// Check if empty
bool rt_deque_is_empty(const RuntimeDeque* deque);

// Clear all elements
void rt_deque_clear(RuntimeDeque* deque);

// ============================================================================
// Ring Buffer (Lock-free SPSC)
// ============================================================================

struct RingBuffer {
    uint64_t* data;
    size_t capacity;      // Must be power of 2
    size_t mask;          // capacity - 1
    volatile size_t head; // Write position
    volatile size_t tail; // Read position
};

// Initialize a ring buffer
void ring_init(RingBuffer* ring, size_t capacity);

// Destroy a ring buffer
void ring_destroy(RingBuffer* ring);

// Try to push (returns false if full)
bool ring_try_push(RingBuffer* ring, uint64_t value);

// Try to pop (returns false if empty)
bool ring_try_pop(RingBuffer* ring, uint64_t* out_value);

// Check if empty
bool ring_is_empty(const RingBuffer* ring);

// Check if full
bool ring_is_full(const RingBuffer* ring);

// Get count
size_t ring_count(const RingBuffer* ring);

// ============================================================================
// Inline Cache Entry Pool
// ============================================================================

struct ICCacheEntry {
    void* shape;           // Cached shape pointer
    uint16_t offset;       // Property offset
    uint8_t hit_count;     // Cache hit count
    uint8_t generation;    // Cache generation (for invalidation)
};

struct ICCachePool {
    ICCacheEntry* entries; // Array of cache entries
    size_t count;          // Number of entries
    size_t capacity;       // Capacity
    uint8_t generation;    // Current generation
};

// Initialize IC cache pool
void ic_pool_init(ICCachePool* pool, size_t capacity);

// Destroy IC cache pool
void ic_pool_destroy(ICCachePool* pool);

// Allocate an IC entry
ICCacheEntry* ic_pool_alloc(ICCachePool* pool);

// Free an IC entry
void ic_pool_free(ICCachePool* pool, ICCacheEntry* entry);

// Invalidate all entries (bump generation)
void ic_pool_invalidate(ICCachePool* pool);

// Get cache statistics
void ic_pool_stats(const ICCachePool* pool, size_t* active, size_t* total);

#endif // VJ_RUNTIME_DS_H
