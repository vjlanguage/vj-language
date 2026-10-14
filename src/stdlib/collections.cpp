/**
 * @file collections.cpp
 * @brief Collections library implementation (List, Set, Map)
 */

#include "../utils/vj_alloc.hpp"
#include "vj/collections.hpp"
#include "vj/value.hpp"
#include "vj/collections_stdlib_impl.hpp"
#include "vj/collections_impl.hpp"
#include "collection_hash_core.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#define vj_value_hash vj_value_hash_impl
#define vj_list_new vj_list_new_impl
#define vj_list_free vj_list_free_impl
#define vj_list_count vj_list_count_impl
#define vj_list_is_empty vj_list_is_empty_impl
#define vj_list_get vj_list_get_impl
#define vj_list_set vj_list_set_impl
#define vj_list_push vj_list_push_impl
#define vj_list_pop vj_list_pop_impl
#define vj_list_unshift vj_list_unshift_impl
#define vj_list_shift vj_list_shift_impl
#define vj_list_insert vj_list_insert_impl
#define vj_list_remove vj_list_remove_impl
#define vj_list_index_of vj_list_index_of_impl
#define vj_list_contains vj_list_contains_impl
#define vj_list_reverse vj_list_reverse_impl
#define vj_list_clear vj_list_clear_impl
#define vj_list_clone vj_list_clone_impl
#define vj_list_concat vj_list_concat_impl
#define vj_list_slice vj_list_slice_impl
#define vj_set_new vj_set_new_impl
#define vj_set_free vj_set_free_impl
#define vj_set_count vj_set_count_impl
#define vj_set_is_empty vj_set_is_empty_impl
#define vj_set_add vj_set_add_impl
#define vj_set_remove vj_set_remove_impl
#define vj_set_contains vj_set_contains_impl
#define vj_set_clear vj_set_clear_impl
#define vj_set_union vj_set_union_impl
#define vj_set_intersection vj_set_intersection_impl
#define vj_set_difference vj_set_difference_impl
#define vj_set_to_list vj_set_to_list_impl
#define vj_map_new vj_map_new_impl
#define vj_map_free vj_map_free_impl
#define vj_map_count vj_map_count_impl
#define vj_map_is_empty vj_map_is_empty_impl
#define vj_map_set vj_map_set_impl
#define vj_map_get vj_map_get_impl
#define vj_map_has vj_map_has_impl
#define vj_map_delete vj_map_delete_impl
#define vj_map_clear vj_map_clear_impl
#define vj_map_keys vj_map_keys_impl
#define vj_map_values vj_map_values_impl
#define vj_map_entries vj_map_entries_impl

namespace vj::collections {


// ============================================================================
// Constants
// ============================================================================

#define LIST_INITIAL_CAPACITY 8
#define SET_INITIAL_CAPACITY 16
#define MAP_INITIAL_CAPACITY 16

static void* hash_heap_calloc(void*, size_t count, size_t size) {
    return vj_heap_calloc(count, size);
}

static void* hash_heap_realloc(void*, void* ptr, size_t size) {
    return vj_heap_realloc(ptr, size);
}

static void hash_heap_free(void*, void* ptr) {
    vj_heap_free(ptr);
}

static const detail::HashAllocator kHashHeapAllocator{
    nullptr, hash_heap_calloc, hash_heap_realloc, hash_heap_free};

static detail::HashStorageView<VjSetEntry> hash_storage(VjSet* set) {
    return {&set->entries, &set->count, &set->capacity, &set->tombstones,
            &set->insertion_order, &set->insertion_count,
            &set->insertion_capacity};
}

static detail::HashStorageView<VjMapEntry> hash_storage(VjMap* map) {
    return {&map->entries, &map->count, &map->capacity, &map->tombstones,
            &map->insertion_order, &map->insertion_count,
            &map->insertion_capacity};
}

static detail::HashLookupView<VjSetEntry> hash_lookup_storage(
    const VjSet* set) {
    return {set->entries, &set->count, &set->capacity};
}

static detail::HashLookupView<VjMapEntry> hash_lookup_storage(
    const VjMap* map) {
    return {map->entries, &map->count, &map->capacity};
}

// ============================================================================
// Hash Function
// ============================================================================

static uint32_t hash_uint64(uint64_t x) {
    // FNV-1a style mixing
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return (uint32_t)x;
}

uint32_t vj_value_hash(VjValue value) {
    if (vj_is_null(value)) {
        return 0;
    }
    if (vj_is_bool(value)) {
        return vj_as_bool(value) ? 1 : 0;
    }
    if (vj_is_int(value)) {
        return hash_uint64((uint64_t)vj_as_int(value));
    }
    if (vj_is_double(value)) {
        uint64_t bits = 0;
        const double number = vj_as_double(value);
        static_assert(sizeof(bits) == sizeof(number));
        std::memcpy(&bits, &number, sizeof(bits));
        return hash_uint64(bits);
    }
    if (vj_is_string(value)) {
        VjString const* str = vj_as_string(value);
        return str ? str->hash : 0;
    }
    // For objects, use pointer as hash.
    return hash_uint64((uint64_t)(uintptr_t)vj_as_obj(value));
}

// ============================================================================
// VjList Implementation
// ============================================================================

VjList* vj_list_new(size_t initial_capacity) {
    VjList* list = static_cast<VjList*>(vj_heap_alloc(sizeof(VjList)));
    if (!list) return nullptr;
    
    if (initial_capacity == 0) {
        initial_capacity = LIST_INITIAL_CAPACITY;
    }
    
    list->items = static_cast<decltype(list->items)>(vj_heap_alloc(sizeof(VjValue) * initial_capacity));
    if (!list->items) {
        vj_heap_free(list);
        return nullptr;
    }
    
    list->obj.type = VJ_OBJ_ARRAY;  // Use array type for GC compatibility
    list->obj.is_marked = false;
    list->obj.next = nullptr;
    list->count = 0;
    list->capacity = initial_capacity;
    
    return list;
}

void vj_list_free(VjList* list) {
    if (!list) return;
    vj_heap_free(list->items);
    vj_heap_free(list);
}

size_t vj_list_count(const VjList* list) {
    return list ? list->count : 0;
}

bool vj_list_is_empty(const VjList* list) {
    return (list == nullptr) || list->count == 0;
}

static bool vj_list_grow(VjList* list) {
    size_t const new_capacity = list->capacity * 2;
    VjValue* new_items = static_cast<VjValue*>(vj_heap_realloc(list->items, sizeof(VjValue) * new_capacity));
    if (!new_items) return false;
    
    list->items = new_items;
    list->capacity = new_capacity;
    return true;
}

static int64_t normalize_index(const VjList* list, int64_t index) {
    if (index < 0) {
        index = (int64_t)list->count + index;
    }
    return index;
}

VjValue vj_list_get(const VjList* list, int64_t index) {
    if (!list) return vj_null_value();
    
    index = normalize_index(list, index);
    if (index < 0 || (size_t)index >= list->count) {
        return vj_null_value();
    }
    
    return list->items[index];
}

bool vj_list_set(VjList* list, int64_t index, VjValue value) {
    if (!list) return false;
    
    index = normalize_index(list, index);
    if (index < 0 || (size_t)index >= list->count) {
        return false;
    }
    
    list->items[index] = value;
    return true;
}

void vj_list_push(VjList* list, VjValue value) {
    if (!list) return;
    
    if (list->count >= list->capacity) {
        if (!vj_list_grow(list)) return;
    }
    
    list->items[list->count++] = value;
}

VjValue vj_list_pop(VjList* list) {
    if (!list || list->count == 0) {
        return vj_null_value();
    }
    
    return list->items[--list->count];
}

void vj_list_unshift(VjList* list, VjValue value) {
    if (!list) return;
    
    if (list->count >= list->capacity) {
        if (!vj_list_grow(list)) return;
    }
    
    // Shift all elements right
    memmove(&list->items[1], &list->items[0], sizeof(VjValue) * list->count);
    list->items[0] = value;
    list->count++;
}

VjValue vj_list_shift(VjList* list) {
    if (!list || list->count == 0) {
        return vj_null_value();
    }
    
    VjValue result = list->items[0];
    
    // Shift all elements left
    list->count--;
    memmove(&list->items[0], &list->items[1], sizeof(VjValue) * list->count);
    
    return result;
}

bool vj_list_insert(VjList* list, size_t index, VjValue value) {
    if (!list || index > list->count) return false;
    
    if (list->count >= list->capacity) {
        if (!vj_list_grow(list)) return false;
    }
    
    // Shift elements right from index
    if (index < list->count) {
        memmove(&list->items[index + 1], &list->items[index], 
                sizeof(VjValue) * (list->count - index));
    }
    
    list->items[index] = value;
    list->count++;
    return true;
}

VjValue vj_list_remove(VjList* list, size_t index) {
    if (!list || index >= list->count) {
        return vj_null_value();
    }
    
    VjValue result = list->items[index];
    
    // Shift elements left
    list->count--;
    if (index < list->count) {
        memmove(&list->items[index], &list->items[index + 1],
                sizeof(VjValue) * (list->count - index));
    }
    
    return result;
}

int64_t vj_list_index_of(const VjList* list, VjValue value) {
    if (!list) return -1;
    
    for (size_t i = 0; i < list->count; i++) {
        if (vj_value_equal(list->items[i], value)) {
            return (int64_t)i;
        }
    }
    
    return -1;
}

bool vj_list_contains(const VjList* list, VjValue value) {
    return vj_list_index_of(list, value) >= 0;
}

void vj_list_reverse(VjList* list) {
    if (!list || list->count < 2) return;
    
    size_t left = 0;
    size_t right = list->count - 1;
    
    while (left < right) {
        VjValue const temp = list->items[left];
        list->items[left] = list->items[right];
        list->items[right] = temp;
        left++;
        right--;
    }
}

void vj_list_clear(VjList* list) {
    if (list) {
        list->count = 0;
    }
}

VjList* vj_list_clone(const VjList* list) {
    if (!list) return nullptr;
    
    VjList* clone = vj_list_new(list->capacity);
    if (!clone) return nullptr;
    
    memcpy(clone->items, list->items, sizeof(VjValue) * list->count);
    clone->count = list->count;
    
    return clone;
}

VjList* vj_list_concat(const VjList* a, const VjList* b) {
    size_t const total = (a ? a->count : 0) + (b ? b->count : 0);
    VjList* result = vj_list_new(total > 0 ? total : LIST_INITIAL_CAPACITY);
    if (!result) return nullptr;
    
    if (a) {
        memcpy(result->items, a->items, sizeof(VjValue) * a->count);
        result->count = a->count;
    }
    
    if (b) {
        memcpy(&result->items[result->count], b->items, sizeof(VjValue) * b->count);
        result->count += b->count;
    }
    
    return result;
}

VjList* vj_list_slice(const VjList* list, int64_t start, int64_t end) {
    if (!list) return vj_list_new(0);
    
    start = normalize_index(list, start);
    if (end < 0) {
        end = (int64_t)list->count;
    } else {
        end = normalize_index(list, end);
    }

    start = std::max<int64_t>(start, 0);
    end = std::min(end, (int64_t)list->count);
    if (start >= end) return vj_list_new(0);

    size_t const len = (size_t)(end - start);
    VjList* result = vj_list_new(len);
    if (!result) return nullptr;
    
    memcpy(result->items, &list->items[start], sizeof(VjValue) * len);
    result->count = len;
    
    return result;
}

// ============================================================================
// VjSet Implementation
// ============================================================================

VjSet* vj_set_new(void) {
    VjSet* set = static_cast<VjSet*>(vj_heap_alloc(sizeof(VjSet)));
    if (!set) return nullptr;
    
    set->entries = static_cast<decltype(set->entries)>(vj_heap_calloc(SET_INITIAL_CAPACITY, sizeof(VjSetEntry)));
    if (!set->entries) {
        vj_heap_free(set);
        return nullptr;
    }
    
    set->obj.type = VJ_OBJ_OBJECT;
    set->obj.is_marked = false;
    set->obj.next = nullptr;
    set->count = 0;
    set->capacity = SET_INITIAL_CAPACITY;
    set->tombstones = 0;
    set->insertion_order = static_cast<VjValue*>(
        vj_heap_alloc(sizeof(VjValue) * SET_INITIAL_CAPACITY));
    set->insertion_count = 0;
    set->insertion_capacity = set->insertion_order ? SET_INITIAL_CAPACITY : 0;
    if (!set->insertion_order) {
        vj_heap_free(set->entries);
        vj_heap_free(set);
        return nullptr;
    }
    
    return set;
}

void vj_set_free(VjSet* set) {
    if (!set) return;
    vj_heap_free(set->entries);
    vj_heap_free(set->insertion_order);
    vj_heap_free(set);
}

size_t vj_set_count(const VjSet* set) {
    return set ? set->count : 0;
}

bool vj_set_is_empty(const VjSet* set) {
    return (set == nullptr) || set->count == 0;
}

bool vj_set_add(VjSet* set, VjValue value) {
    if (!set) return false;
    detail::HashMutationResult const result =
        detail::insert_or_assign<VjSetEntry, detail::SetEntryPolicy>(
            hash_storage(set), kHashHeapAllocator, SET_INITIAL_CAPACITY,
            value, vj_null_value(), vj_value_hash(value));
    return result == detail::HashMutationResult::Inserted;
}

bool vj_set_remove(VjSet* set, VjValue value) {
    if (!set || set->count == 0) return false;

    return detail::remove<VjSetEntry, detail::SetEntryPolicy>(
        hash_storage(set), value, vj_value_hash(value));
}

bool vj_set_contains(const VjSet* set, VjValue value) {
    if (!set || set->count == 0) return false;

    return detail::lookup<VjSetEntry, detail::SetEntryPolicy>(
               hash_lookup_storage(set), value,
               vj_value_hash(value)) != nullptr;
}

void vj_set_clear(VjSet* set) {
    if (!set) return;
    
    detail::clear(hash_storage(set));
}

VjSet* vj_set_union(const VjSet* a, const VjSet* b) {
    VjSet* result = vj_set_new();
    if (!result) return nullptr;
    
    if (a) {
        for (size_t i = 0; i < a->capacity; i++) {
            if (a->entries[i].occupied) {
                vj_set_add(result, a->entries[i].key);
            }
        }
    }
    
    if (b) {
        for (size_t i = 0; i < b->capacity; i++) {
            if (b->entries[i].occupied) {
                vj_set_add(result, b->entries[i].key);
            }
        }
    }
    
    return result;
}

VjSet* vj_set_intersection(const VjSet* a, const VjSet* b) {
    VjSet* result = vj_set_new();
    if (!result || !a || !b) return result;
    
    // Iterate over smaller set for efficiency
    const VjSet* smaller = a->count <= b->count ? a : b;
    const VjSet* larger = a->count <= b->count ? b : a;
    
    for (size_t i = 0; i < smaller->capacity; i++) {
        if (smaller->entries[i].occupied) {
            if (vj_set_contains(larger, smaller->entries[i].key)) {
                vj_set_add(result, smaller->entries[i].key);
            }
        }
    }
    
    return result;
}

VjSet* vj_set_difference(const VjSet* a, const VjSet* b) {
    VjSet* result = vj_set_new();
    if (!result || !a) return result;
    
    for (size_t i = 0; i < a->capacity; i++) {
        if (a->entries[i].occupied) {
            if (!b || !vj_set_contains(b, a->entries[i].key)) {
                vj_set_add(result, a->entries[i].key);
            }
        }
    }
    
    return result;
}

VjList* vj_set_to_list(const VjSet* set) {
    if (!set) return vj_list_new(0);
    
    VjList* list = vj_list_new(set->count);
    if (!list) return nullptr;
    
    for (size_t i = 0; i < set->insertion_count; i++) {
        if (vj_set_contains(set, set->insertion_order[i])) {
            vj_list_push(list, set->insertion_order[i]);
        }
    }
    
    return list;
}

// ============================================================================
// VjMap Implementation
// ============================================================================

VjMap* vj_map_new(void) {
    VjMap* map = static_cast<VjMap*>(vj_heap_alloc(sizeof(VjMap)));
    if (!map) return nullptr;
    
    map->entries = static_cast<decltype(map->entries)>(vj_heap_calloc(MAP_INITIAL_CAPACITY, sizeof(VjMapEntry)));
    if (!map->entries) {
        vj_heap_free(map);
        return nullptr;
    }
    
    map->obj.type = VJ_OBJ_OBJECT;
    map->obj.is_marked = false;
    map->obj.next = nullptr;
    map->count = 0;
    map->capacity = MAP_INITIAL_CAPACITY;
    map->tombstones = 0;
    map->insertion_order = static_cast<VjValue*>(
        vj_heap_alloc(sizeof(VjValue) * MAP_INITIAL_CAPACITY));
    map->insertion_count = 0;
    map->insertion_capacity = map->insertion_order ? MAP_INITIAL_CAPACITY : 0;
    if (!map->insertion_order) {
        vj_heap_free(map->entries);
        vj_heap_free(map);
        return nullptr;
    }
    
    return map;
}

void vj_map_free(VjMap* map) {
    if (!map) return;
    vj_heap_free(map->entries);
    vj_heap_free(map->insertion_order);
    vj_heap_free(map);
}

size_t vj_map_count(const VjMap* map) {
    return map ? map->count : 0;
}

bool vj_map_is_empty(const VjMap* map) {
    return (map == nullptr) || map->count == 0;
}

bool vj_map_set(VjMap* map, VjValue key, VjValue value) {
    if (!map) return false;
    detail::HashMutationResult const result =
        detail::insert_or_assign<VjMapEntry, detail::MapEntryPolicy>(
            hash_storage(map), kHashHeapAllocator, MAP_INITIAL_CAPACITY, key,
            value, vj_value_hash(key));
    return result == detail::HashMutationResult::Inserted;
}

VjValue vj_map_get(const VjMap* map, VjValue key, bool* found) {
    if (!map || map->count == 0) {
        if (found) *found = false;
        return vj_null_value();
    }

    VjMapEntry const* const entry =
        detail::lookup<VjMapEntry, detail::MapEntryPolicy>(
            hash_lookup_storage(map), key, vj_value_hash(key));
    if (!entry) {
        if (found) *found = false;
        return vj_null_value();
    }
    
    if (found) *found = true;
    return entry->value;
}

bool vj_map_has(const VjMap* map, VjValue key) {
    if (!map || map->count == 0) return false;

    return detail::lookup<VjMapEntry, detail::MapEntryPolicy>(
               hash_lookup_storage(map), key,
               vj_value_hash(key)) != nullptr;
}

bool vj_map_delete(VjMap* map, VjValue key) {
    if (!map || map->count == 0) return false;

    return detail::remove<VjMapEntry, detail::MapEntryPolicy>(
        hash_storage(map), key, vj_value_hash(key));
}

void vj_map_clear(VjMap* map) {
    if (!map) return;
    
    detail::clear(hash_storage(map));
}

VjList* vj_map_keys(const VjMap* map) {
    if (!map) return vj_list_new(0);
    
    VjList* list = vj_list_new(map->count);
    if (!list) return nullptr;
    
    for (size_t i = 0; i < map->insertion_count; i++) {
        if (vj_map_has(map, map->insertion_order[i])) {
            vj_list_push(list, map->insertion_order[i]);
        }
    }
    
    return list;
}

VjList* vj_map_values(const VjMap* map) {
    if (!map) return vj_list_new(0);
    
    VjList* list = vj_list_new(map->count);
    if (!list) return nullptr;
    
    for (size_t i = 0; i < map->insertion_count; i++) {
        bool found = false;
        VjValue const value = vj_map_get(map, map->insertion_order[i], &found);
        if (found) {
            vj_list_push(list, value);
        }
    }
    
    return list;
}

VjList* vj_map_entries(const VjMap* map) {
    if (!map) return vj_list_new(0);
    
    VjList* list = vj_list_new(map->count);
    if (!list) return nullptr;
    
    // Each entry is a 2-element list [key, value]
    for (size_t i = 0; i < map->capacity; i++) {
        if (map->entries[i].occupied) {
            // The public VjValue ABI cannot represent a nested VjList without
            // transferring an object wrapper; entries currently expose keys.
            vj_list_push(list, map->entries[i].key);
        }
    }
    
    return list;
}

// ============================================================================
// Stdlib Functions Implementation
// ============================================================================

// We need to track lists/sets/maps in a way accessible from VjValue
// For now, use a simple approach with object pointers stored in value

static VjValue wrap_list(VjList* list) {
    if (!list) return vj_null_value();
    return vj_value_obj((VjObj*)list);
}

static VjList* unwrap_list(VjValue value) {
    if (!vj_is_obj(value)) return nullptr;
    VjObj* obj = vj_as_obj(value);
    // Simple type check - in production, use proper type tags
    return (VjList*)obj;
}

static VjValue wrap_set(VjSet* set) {
    if (!set) return vj_null_value();
    return vj_value_obj((VjObj*)set);
}

static VjSet* unwrap_set(VjValue value) {
    if (!vj_is_obj(value)) return nullptr;
    return (VjSet*)vj_as_obj(value);
}

static VjValue wrap_map(VjMap* map) {
    if (!map) return vj_null_value();
    return vj_value_obj((VjObj*)map);
}

static VjMap* unwrap_map(VjValue value) {
    if (!vj_is_obj(value)) return nullptr;
    return (VjMap*)vj_as_obj(value);
}

// List stdlib functions
} // namespace vj::collections

#undef vj_value_hash
#undef vj_list_new
#undef vj_list_free
#undef vj_list_count
#undef vj_list_is_empty
#undef vj_list_get
#undef vj_list_set
#undef vj_list_push
#undef vj_list_pop
#undef vj_list_unshift
#undef vj_list_shift
#undef vj_list_insert
#undef vj_list_remove
#undef vj_list_index_of
#undef vj_list_contains
#undef vj_list_reverse
#undef vj_list_clear
#undef vj_list_clone
#undef vj_list_concat
#undef vj_list_slice
#undef vj_set_new
#undef vj_set_free
#undef vj_set_count
#undef vj_set_is_empty
#undef vj_set_add
#undef vj_set_remove
#undef vj_set_contains
#undef vj_set_clear
#undef vj_set_union
#undef vj_set_intersection
#undef vj_set_difference
#undef vj_set_to_list
#undef vj_map_new
#undef vj_map_free
#undef vj_map_count
#undef vj_map_is_empty
#undef vj_map_set
#undef vj_map_get
#undef vj_map_has
#undef vj_map_delete
#undef vj_map_clear
#undef vj_map_keys
#undef vj_map_values
#undef vj_map_entries

namespace vj::stdlib {
using vj::collections::unwrap_list;
using vj::collections::unwrap_map;
using vj::collections::unwrap_set;
using vj::collections::wrap_list;
using vj::collections::wrap_map;
using vj::collections::wrap_set;
}

#define vj_stdlib_list_new vj_stdlib_list_new_impl
#define vj_stdlib_list_push vj_stdlib_list_push_impl
#define vj_stdlib_list_pop vj_stdlib_list_pop_impl
#define vj_stdlib_list_get vj_stdlib_list_get_impl
#define vj_stdlib_list_set vj_stdlib_list_set_impl
#define vj_stdlib_list_length vj_stdlib_list_length_impl
#define vj_stdlib_list_contains vj_stdlib_list_contains_impl
#define vj_stdlib_list_index_of vj_stdlib_list_index_of_impl
#define vj_stdlib_list_reverse vj_stdlib_list_reverse_impl
#define vj_stdlib_list_slice vj_stdlib_list_slice_impl
#define vj_stdlib_set_new vj_stdlib_set_new_impl
#define vj_stdlib_set_add vj_stdlib_set_add_impl
#define vj_stdlib_set_remove vj_stdlib_set_remove_impl
#define vj_stdlib_set_contains vj_stdlib_set_contains_impl
#define vj_stdlib_set_size vj_stdlib_set_size_impl
#define vj_stdlib_set_union vj_stdlib_set_union_impl
#define vj_stdlib_set_intersection vj_stdlib_set_intersection_impl
#define vj_stdlib_set_difference vj_stdlib_set_difference_impl
#define vj_stdlib_map_new vj_stdlib_map_new_impl
#define vj_stdlib_map_set vj_stdlib_map_set_impl
#define vj_stdlib_map_get vj_stdlib_map_get_impl
#define vj_stdlib_map_has vj_stdlib_map_has_impl
#define vj_stdlib_map_delete vj_stdlib_map_delete_impl
#define vj_stdlib_map_size vj_stdlib_map_size_impl
#define vj_stdlib_map_keys vj_stdlib_map_keys_impl
#define vj_stdlib_map_values vj_stdlib_map_values_impl
#define vj_stdlib_map_entries vj_stdlib_map_entries_impl

namespace vj::stdlib {

VjValue vj_stdlib_list_new(int arg_count, VjValue* args) {
    size_t capacity = 0;
    if (arg_count > 0 && vj_is_int(args[0])) {
        capacity = (size_t)vj_as_int(args[0]);
    }
    return wrap_list(vj_list_new(capacity));
}

VjValue vj_stdlib_list_push(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_null_value();
    
    VjList* list = unwrap_list(args[0]);
    if (!list) return vj_null_value();
    
    vj_list_push(list, args[1]);
    return args[0];  // Return list for chaining
}

VjValue vj_stdlib_list_pop(int arg_count, VjValue* args) {
    if (arg_count < 1) return vj_null_value();
    
    VjList* list = unwrap_list(args[0]);
    return list ? vj_list_pop(list) : vj_null_value();
}

VjValue vj_stdlib_list_get(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_null_value();

    VjList const* list = unwrap_list(args[0]);
    if (!list || !vj_is_int(args[1])) return vj_null_value();
    
    return vj_list_get(list, vj_as_int(args[1]));
}

VjValue vj_stdlib_list_set(int arg_count, VjValue* args) {
    if (arg_count < 3) return vj_bool_value(false);
    
    VjList* list = unwrap_list(args[0]);
    if (!list || !vj_is_int(args[1])) return vj_bool_value(false);
    
    return vj_bool_value(vj_list_set(list, vj_as_int(args[1]), args[2]));
}

VjValue vj_stdlib_list_length(int arg_count, VjValue* args) {
    if (arg_count < 1) return vj_int_value(0);

    VjList const* list = unwrap_list(args[0]);
    return vj_int_value((int64_t)vj_list_count(list));
}

VjValue vj_stdlib_list_contains(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_bool_value(false);

    VjList const* list = unwrap_list(args[0]);
    return vj_bool_value(list && vj_list_contains(list, args[1]));
}

VjValue vj_stdlib_list_index_of(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_int_value(-1);

    VjList const* list = unwrap_list(args[0]);
    return vj_int_value(list ? vj_list_index_of(list, args[1]) : -1);
}

VjValue vj_stdlib_list_reverse(int arg_count, VjValue* args) {
    if (arg_count < 1) return vj_null_value();
    
    VjList* list = unwrap_list(args[0]);
    if (list) vj_list_reverse(list);
    return args[0];
}

VjValue vj_stdlib_list_slice(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_null_value();

    VjList const* list = unwrap_list(args[0]);
    if (!list || !vj_is_int(args[1])) return vj_null_value();

    int64_t const start = vj_as_int(args[1]);
    int64_t end = -1;
    if (arg_count >= 3 && vj_is_int(args[2])) {
        end = vj_as_int(args[2]);
    }
    
    return wrap_list(vj_list_slice(list, start, end));
}

// Set stdlib functions
VjValue vj_stdlib_set_new(int arg_count, VjValue* args) {
    (void)args;
    (void)arg_count;
    return wrap_set(vj_set_new());
}

VjValue vj_stdlib_set_add(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_bool_value(false);
    
    VjSet* set = unwrap_set(args[0]);
    return vj_bool_value(set && vj_set_add(set, args[1]));
}

VjValue vj_stdlib_set_remove(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_bool_value(false);
    
    VjSet* set = unwrap_set(args[0]);
    return vj_bool_value(set && vj_set_remove(set, args[1]));
}

VjValue vj_stdlib_set_contains(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_bool_value(false);

    VjSet const* set = unwrap_set(args[0]);
    return vj_bool_value(set && vj_set_contains(set, args[1]));
}

VjValue vj_stdlib_set_size(int arg_count, VjValue* args) {
    if (arg_count < 1) return vj_int_value(0);

    VjSet const* set = unwrap_set(args[0]);
    return vj_int_value((int64_t)vj_set_count(set));
}

VjValue vj_stdlib_set_union(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_null_value();

    VjSet const* a = unwrap_set(args[0]);
    VjSet const* b = unwrap_set(args[1]);
    return wrap_set(vj_set_union(a, b));
}

VjValue vj_stdlib_set_intersection(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_null_value();

    VjSet const* a = unwrap_set(args[0]);
    VjSet const* b = unwrap_set(args[1]);
    return wrap_set(vj_set_intersection(a, b));
}

VjValue vj_stdlib_set_difference(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_null_value();

    VjSet const* a = unwrap_set(args[0]);
    VjSet const* b = unwrap_set(args[1]);
    return wrap_set(vj_set_difference(a, b));
}

// Map stdlib functions
VjValue vj_stdlib_map_new(int arg_count, VjValue* args) {
    (void)args;
    (void)arg_count;
    return wrap_map(vj_map_new());
}

VjValue vj_stdlib_map_set(int arg_count, VjValue* args) {
    if (arg_count < 3) return vj_bool_value(false);
    
    VjMap* map = unwrap_map(args[0]);
    return vj_bool_value(map && vj_map_set(map, args[1], args[2]));
}

VjValue vj_stdlib_map_get(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_null_value();

    VjMap const* map = unwrap_map(args[0]);
    if (!map) return vj_null_value();
    
    bool found;
    return vj_map_get(map, args[1], &found);
}

VjValue vj_stdlib_map_has(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_bool_value(false);

    VjMap const* map = unwrap_map(args[0]);
    return vj_bool_value(map && vj_map_has(map, args[1]));
}

VjValue vj_stdlib_map_delete(int arg_count, VjValue* args) {
    if (arg_count < 2) return vj_bool_value(false);
    
    VjMap* map = unwrap_map(args[0]);
    return vj_bool_value(map && vj_map_delete(map, args[1]));
}

VjValue vj_stdlib_map_size(int arg_count, VjValue* args) {
    if (arg_count < 1) return vj_int_value(0);

    VjMap const* map = unwrap_map(args[0]);
    return vj_int_value((int64_t)vj_map_count(map));
}

VjValue vj_stdlib_map_keys(int arg_count, VjValue* args) {
    if (arg_count < 1) return vj_null_value();

    VjMap const* map = unwrap_map(args[0]);
    return wrap_list(vj_map_keys(map));
}

VjValue vj_stdlib_map_values(int arg_count, VjValue* args) {
    if (arg_count < 1) return vj_null_value();

    VjMap const* map = unwrap_map(args[0]);
    return wrap_list(vj_map_values(map));
}

VjValue vj_stdlib_map_entries(int arg_count, VjValue* args) {
    if (arg_count < 1) return vj_null_value();

    VjMap const* map = unwrap_map(args[0]);
    return wrap_list(vj_map_entries(map));
}

} // namespace vj::stdlib

#undef vj_stdlib_list_new
#undef vj_stdlib_list_push
#undef vj_stdlib_list_pop
#undef vj_stdlib_list_get
#undef vj_stdlib_list_set
#undef vj_stdlib_list_length
#undef vj_stdlib_list_contains
#undef vj_stdlib_list_index_of
#undef vj_stdlib_list_reverse
#undef vj_stdlib_list_slice
#undef vj_stdlib_set_new
#undef vj_stdlib_set_add
#undef vj_stdlib_set_remove
#undef vj_stdlib_set_contains
#undef vj_stdlib_set_size
#undef vj_stdlib_set_union
#undef vj_stdlib_set_intersection
#undef vj_stdlib_set_difference
#undef vj_stdlib_map_new
#undef vj_stdlib_map_set
#undef vj_stdlib_map_get
#undef vj_stdlib_map_has
#undef vj_stdlib_map_delete
#undef vj_stdlib_map_size
#undef vj_stdlib_map_keys
#undef vj_stdlib_map_values
#undef vj_stdlib_map_entries
