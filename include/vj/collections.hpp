/**
 * @file collections.h
 * @brief Collections library for VJ language (List, Set, Map)
 * 
 * Provides generic collection types with efficient operations:
 * - VjList: Dynamic array with O(1) append, O(n) insert/delete
 * - VjSet: Hash-based set with O(1) average lookup/insert/delete
 * - VjMap: Hash-based map with O(1) average lookup/insert/delete
 */

#ifndef VJ_COLLECTIONS_HPP
#define VJ_COLLECTIONS_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// ============================================================================
// VjList - Dynamic Array
// ============================================================================

/**
 * Dynamic list (growable array) structure.
 */
struct VjList {
    VjObj obj;              /**< Object header for GC */
    VjValue* items;         /**< Array of values */
    size_t count;           /**< Number of elements */
    size_t capacity;        /**< Allocated capacity */
};

/**
 * Create a new empty list.
 * @param initial_capacity Initial capacity (0 for default)
 * @return New list or NULL on failure
 */
VjList* vj_list_new(size_t initial_capacity);

/**
 * Free a list and its contents.
 */
void vj_list_free(VjList* list);

/**
 * Get the number of elements in the list.
 */
size_t vj_list_count(const VjList* list);

/**
 * Check if list is empty.
 */
bool vj_list_is_empty(const VjList* list);

/**
 * Get element at index.
 * @param list The list
 * @param index Index (negative counts from end)
 * @return Value at index or null if out of bounds
 */
VjValue vj_list_get(const VjList* list, int64_t index);

/**
 * Set element at index.
 * @return true if successful, false if out of bounds
 */
bool vj_list_set(VjList* list, int64_t index, VjValue value);

/**
 * Append element to end of list.
 */
void vj_list_push(VjList* list, VjValue value);

/**
 * Remove and return last element.
 */
VjValue vj_list_pop(VjList* list);

/**
 * Insert element at front of list.
 */
void vj_list_unshift(VjList* list, VjValue value);

/**
 * Remove and return first element.
 */
VjValue vj_list_shift(VjList* list);

/**
 * Insert element at index.
 */
bool vj_list_insert(VjList* list, size_t index, VjValue value);

/**
 * Remove element at index.
 */
VjValue vj_list_remove(VjList* list, size_t index);

/**
 * Find index of value (-1 if not found).
 */
int64_t vj_list_index_of(const VjList* list, VjValue value);

/**
 * Check if list contains value.
 */
bool vj_list_contains(const VjList* list, VjValue value);

/**
 * Reverse list in place.
 */
void vj_list_reverse(VjList* list);

/**
 * Clear all elements from list.
 */
void vj_list_clear(VjList* list);

/**
 * Create a shallow copy of the list.
 */
VjList* vj_list_clone(const VjList* list);

/**
 * Concatenate two lists into a new list.
 */
VjList* vj_list_concat(const VjList* a, const VjList* b);

/**
 * Create a slice of the list.
 * @param start Start index (inclusive)
 * @param end End index (exclusive, -1 for end)
 */
VjList* vj_list_slice(const VjList* list, int64_t start, int64_t end);

// ============================================================================
// VjSet - Hash Set
// ============================================================================

/**
 * Hash set entry.
 */
struct VjSetEntry {
    VjValue key;            /**< Key value */
    uint32_t hash;          /**< Cached hash */
    bool occupied;          /**< Entry is occupied */
    bool deleted;           /**< Entry was deleted (tombstone) */
};

/**
 * Hash set structure.
 */
struct VjSet {
    VjObj obj;              /**< Object header for GC */
    VjSetEntry* entries;    /**< Hash table entries */
    size_t count;           /**< Number of elements */
    size_t capacity;        /**< Table capacity */
    size_t tombstones;      /**< Number of tombstones */
    VjValue* insertion_order; /**< Values in first-insertion order */
    size_t insertion_count;  /**< Number of recorded insertions */
    size_t insertion_capacity; /**< Capacity of insertion_order */
};

/**
 * Create a new empty set.
 */
VjSet* vj_set_new(void);

/**
 * Free a set.
 */
void vj_set_free(VjSet* set);

/**
 * Get number of elements in set.
 */
size_t vj_set_count(const VjSet* set);

/**
 * Check if set is empty.
 */
bool vj_set_is_empty(const VjSet* set);

/**
 * Add element to set.
 * @return true if added (was not present), false if already present
 */
bool vj_set_add(VjSet* set, VjValue value);

/**
 * Remove element from set.
 * @return true if removed, false if not found
 */
bool vj_set_remove(VjSet* set, VjValue value);

/**
 * Check if set contains value.
 */
bool vj_set_contains(const VjSet* set, VjValue value);

/**
 * Clear all elements from set.
 */
void vj_set_clear(VjSet* set);

/**
 * Create union of two sets.
 */
VjSet* vj_set_union(const VjSet* a, const VjSet* b);

/**
 * Create intersection of two sets.
 */
VjSet* vj_set_intersection(const VjSet* a, const VjSet* b);

/**
 * Create difference of two sets (a - b).
 */
VjSet* vj_set_difference(const VjSet* a, const VjSet* b);

/**
 * Convert set to list.
 */
VjList* vj_set_to_list(const VjSet* set);

// ============================================================================
// VjMap - Hash Map
// ============================================================================

/**
 * Hash map entry.
 */
struct VjMapEntry {
    VjValue key;            /**< Key value */
    VjValue value;          /**< Associated value */
    uint32_t hash;          /**< Cached hash */
    bool occupied;          /**< Entry is occupied */
    bool deleted;           /**< Entry was deleted (tombstone) */
};

/**
 * Hash map structure.
 */
struct VjMap {
    VjObj obj;              /**< Object header for GC */
    VjMapEntry* entries;    /**< Hash table entries */
    size_t count;           /**< Number of key-value pairs */
    size_t capacity;        /**< Table capacity */
    size_t tombstones;      /**< Number of tombstones */
    VjValue* insertion_order; /**< Keys in first-insertion order */
    size_t insertion_count;  /**< Number of recorded insertions */
    size_t insertion_capacity; /**< Capacity of insertion_order */
};

/**
 * Create a new empty map.
 */
VjMap* vj_map_new(void);

/**
 * Free a map.
 */
void vj_map_free(VjMap* map);

/**
 * Get number of key-value pairs in map.
 */
size_t vj_map_count(const VjMap* map);

/**
 * Check if map is empty.
 */
bool vj_map_is_empty(const VjMap* map);

/**
 * Set key-value pair in map.
 * @return true if key was new, false if updated existing
 */
bool vj_map_set(VjMap* map, VjValue key, VjValue value);

/**
 * Get value for key.
 * @param found Set to true if found, false otherwise
 * @return Value or null if not found
 */
VjValue vj_map_get(const VjMap* map, VjValue key, bool* found);

/**
 * Check if map contains key.
 */
bool vj_map_has(const VjMap* map, VjValue key);

/**
 * Remove key-value pair.
 * @return true if removed, false if not found
 */
bool vj_map_delete(VjMap* map, VjValue key);

/**
 * Clear all entries from map.
 */
void vj_map_clear(VjMap* map);

/**
 * Get list of all keys.
 */
VjList* vj_map_keys(const VjMap* map);

/**
 * Get list of all values.
 */
VjList* vj_map_values(const VjMap* map);

/**
 * Get list of [key, value] pairs.
 */
VjList* vj_map_entries(const VjMap* map);

// ============================================================================
// Hash Function
// ============================================================================

/**
 * Compute hash for a VjValue.
 */
uint32_t vj_value_hash(VjValue value);

// ============================================================================
// Stdlib Functions (for use with VjNativeDesc)
// ============================================================================

// List functions
VjValue vj_stdlib_list_new(int arg_count, VjValue* args);
VjValue vj_stdlib_list_push(int arg_count, VjValue* args);
VjValue vj_stdlib_list_pop(int arg_count, VjValue* args);
VjValue vj_stdlib_list_get(int arg_count, VjValue* args);
VjValue vj_stdlib_list_set(int arg_count, VjValue* args);
VjValue vj_stdlib_list_length(int arg_count, VjValue* args);
VjValue vj_stdlib_list_contains(int arg_count, VjValue* args);
VjValue vj_stdlib_list_index_of(int arg_count, VjValue* args);
VjValue vj_stdlib_list_reverse(int arg_count, VjValue* args);
VjValue vj_stdlib_list_slice(int arg_count, VjValue* args);

// Set functions
VjValue vj_stdlib_set_new(int arg_count, VjValue* args);
VjValue vj_stdlib_set_add(int arg_count, VjValue* args);
VjValue vj_stdlib_set_remove(int arg_count, VjValue* args);
VjValue vj_stdlib_set_contains(int arg_count, VjValue* args);
VjValue vj_stdlib_set_size(int arg_count, VjValue* args);
VjValue vj_stdlib_set_union(int arg_count, VjValue* args);
VjValue vj_stdlib_set_intersection(int arg_count, VjValue* args);
VjValue vj_stdlib_set_difference(int arg_count, VjValue* args);

// Map functions
VjValue vj_stdlib_map_new(int arg_count, VjValue* args);
VjValue vj_stdlib_map_set(int arg_count, VjValue* args);
VjValue vj_stdlib_map_get(int arg_count, VjValue* args);
VjValue vj_stdlib_map_has(int arg_count, VjValue* args);
VjValue vj_stdlib_map_delete(int arg_count, VjValue* args);
VjValue vj_stdlib_map_size(int arg_count, VjValue* args);
VjValue vj_stdlib_map_keys(int arg_count, VjValue* args);
VjValue vj_stdlib_map_values(int arg_count, VjValue* args);
VjValue vj_stdlib_map_entries(int arg_count, VjValue* args);

#endif /* VJ_COLLECTIONS_H */
