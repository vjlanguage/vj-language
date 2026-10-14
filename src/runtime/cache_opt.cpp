/**
 * @file cache_opt.cpp
 * @brief Cache Optimization Implementation
 */

#include "vj/runtime/cache_opt_impl.hpp"

#include "../utils/vj_alloc.hpp"


#include <algorithm>
#include <cstdlib>
#include <stdlib.h>
#include <cstdint>
#include <type_traits>

#include "runtime_callbacks.hpp"

static_assert(std::is_same_v<decltype(std::declval<VjCacheHashTable>().hash_fn), vj::runtime::CacheHashFn*>);
static_assert(std::is_same_v<decltype(std::declval<VjCacheHashTable>().eq_fn), vj::runtime::CacheEqualityFn*>);
#include <cstring>
#include <cstdio>

namespace vj::runtime {

// ============================================================================
// Cache-Aligned Allocation
// ============================================================================

void* cache_alloc_impl(size_t size) {
    void* ptr = nullptr;
#ifdef _WIN32
    ptr = _aligned_malloc(size, VJ_CACHE_LINE_SIZE);
#else
    // POSIX allocation API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    if (posix_memalign(&ptr, VJ_CACHE_LINE_SIZE, size) != 0) {
        return nullptr;
    }
#endif
    return ptr;
}

void* cache_calloc_impl(size_t size) {
    void* ptr = cache_alloc_impl(size);
    if (ptr) {
        memset(ptr, 0, size);
    }
    return ptr;
}

void cache_free_impl(void* ptr) {
    if (!ptr) return;
#ifdef _WIN32
    _aligned_free(ptr);
#else
    vj_heap_free(ptr);
#endif
}

void* cache_realloc_impl(void* ptr, size_t new_size) {
    if (!ptr) {
        return cache_alloc_impl(new_size);
    }
    
    // Unfortunately, there's no aligned realloc, so we need to alloc + copy
    void* new_ptr = cache_alloc_impl(new_size);
    if (!new_ptr) return nullptr;
    
    // Note: This copies new_size bytes, which may be more than the old allocation
    // In production, we'd need to track the old size
    memcpy(new_ptr, ptr, new_size);
    cache_free_impl(ptr);
    
    return new_ptr;
}

// ============================================================================
// Cache-Friendly Array
// ============================================================================

bool cache_array_init_impl(VjCacheArray* array, size_t elem_size,
                         size_t initial_capacity) {
    if (!array || elem_size == 0) return false;
    
    // Round up capacity to cache line multiple
    size_t elems_per_line = VJ_CACHE_LINE_SIZE / elem_size;
    if (elems_per_line == 0) elems_per_line = 1;
    
    size_t capacity = initial_capacity;
    capacity = std::max(capacity, elems_per_line);

    // Round up to multiple of elements per line
    capacity = ((capacity + elems_per_line - 1) / elems_per_line) * elems_per_line;
    
    array->data = cache_alloc_impl(capacity * elem_size);
    if (!array->data) return false;
    
    array->count = 0;
    array->capacity = capacity;
    array->elem_size = elem_size;
    array->elems_per_line = elems_per_line;
    
    return true;
}

void cache_array_destroy_impl(VjCacheArray* array) {
    if (!array) return;
    cache_free_impl(array->data);
    memset(array, 0, sizeof(*array));
}

static bool cache_array_grow(VjCacheArray* array) // NOLINT(misc-use-anonymous-namespace)
{
    size_t const new_cap = array->capacity * 2;

    void* new_data = cache_alloc_impl(new_cap * array->elem_size);
    if (!new_data) return false;
    
    memcpy(new_data, array->data, array->count * array->elem_size);
    cache_free_impl(array->data);
    
    array->data = new_data;
    array->capacity = new_cap;
    
    return true;
}

bool cache_array_push_impl(VjCacheArray* array, const void* elem) {
    if (!array || !elem) return false;
    
    if (array->count >= array->capacity) {
        if (!cache_array_grow(array)) return false;
    }

    char* dest = (char*)array->data + (array->count * array->elem_size);
    memcpy(dest, elem, array->elem_size);
    array->count++;
    
    return true;
}

void* cache_array_get_impl(VjCacheArray* array, size_t index) {
    if (!array || index >= array->count) return nullptr;
    return (char*)array->data + (index * array->elem_size);
}

void cache_array_prefetch_impl(VjCacheArray* array, size_t start_index,
                             size_t count) {
    if (!array) return;

    size_t end_index = start_index + count;
    end_index = std::min(end_index, array->count);

    // Prefetch cache lines
    for (size_t i = start_index; i < end_index; i += array->elems_per_line) {
        char const* ptr = (char*)array->data + (i * array->elem_size);
        VJ_PREFETCH_READ(ptr);
    }
}

void cache_array_clear_impl(VjCacheArray* array) {
    if (array) array->count = 0;
}

// ============================================================================
// Cache-Friendly Hash Table
// ============================================================================

static size_t next_power_of_2(size_t n) // NOLINT(misc-use-anonymous-namespace)
{
    if (n == 0) return 1;
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    n |= n >> 8;
    n |= n >> 16;
    n |= n >> 32;
    return n + 1;
}

bool cache_hash_init_impl(VjCacheHashTable* table, size_t initial_capacity,
                        vj::runtime::CacheHashFn* hash_fn,
                        vj::runtime::CacheEqualityFn* eq_fn) {
    if (!table || !hash_fn || !eq_fn) return false;

    size_t capacity = next_power_of_2(initial_capacity);
    capacity = std::max<size_t>(capacity, 16);

    table->entries = static_cast<VjCacheHashEntry*>(cache_calloc_impl(capacity * sizeof(VjCacheHashEntry)));
    if (!table->entries) return false;
    
    table->capacity = capacity;
    table->count = 0;
    table->mask = capacity - 1;
    table->max_distance = 0;
    table->hash_fn = hash_fn;
    table->eq_fn = eq_fn;
    
    return true;
}

void cache_hash_destroy_impl(VjCacheHashTable* table) {
    if (!table) return;
    cache_free_impl(table->entries);
    memset(table, 0, sizeof(*table));
}

static bool cache_hash_grow(VjCacheHashTable* table) // NOLINT(misc-use-anonymous-namespace)
{
    size_t const new_cap = table->capacity * 2;

    VjCacheHashEntry* old_entries = table->entries;
    size_t const old_cap = table->capacity;

    table->entries = static_cast<VjCacheHashEntry*>(cache_calloc_impl(new_cap * sizeof(VjCacheHashEntry)));
    if (!table->entries) {
        table->entries = old_entries;
        return false;
    }
    
    table->capacity = new_cap;
    table->mask = new_cap - 1;
    table->count = 0;
    table->max_distance = 0;
    
    // Reinsert all entries
    for (size_t i = 0; i < old_cap; i++) {
        if (old_entries[i].occupied) {
            cache_hash_put_impl(table, old_entries[i].key, old_entries[i].value);
        }
    }
    
    cache_free_impl(old_entries);
    return true;
}

bool cache_hash_put_impl(VjCacheHashTable* table, void* key, void* value) {
    if (!table) return false;
    
    // Check load factor
    if (table->count * 4 >= table->capacity * 3) {
        if (!cache_hash_grow(table)) return false;
    }

    uint64_t const hash = table->hash_fn(key);
    size_t index = hash & table->mask;
    uint8_t distance = 0;
    
    VjCacheHashEntry entry = {
        .hash = hash,
        .key = key,
        .value = value,
        .occupied = 1,
        .distance = 0,
        ._pad = {},
    };
    
    // Robin Hood insertion
    while (true) {
        // Prefetch next cache line
        if (distance < 8) {
            VJ_PREFETCH_WRITE(&table->entries[(index + 1) & table->mask]);
        }
        
        VjCacheHashEntry* slot = &table->entries[index];
        
        if (!slot->occupied) {
            // Empty slot
            entry.distance = distance;
            *slot = entry;
            table->count++;
            table->max_distance = std::max<size_t>(distance, table->max_distance);
            return true;
        }
        
        // Check for update
        if (slot->hash == hash && table->eq_fn(slot->key, key)) {
            slot->value = value;
            return true;
        }
        
        // Robin Hood: steal from rich (lower distance)
        if (slot->distance < distance) {
            entry.distance = distance;
            VjCacheHashEntry const tmp = *slot;
            *slot = entry;
            entry = tmp;
            distance = tmp.distance;
        }
        
        index = (index + 1) & table->mask;
        distance++;
        
        if (distance > 64) {
            // Too many probes, need to grow
            if (!cache_hash_grow(table)) return false;
            return cache_hash_put_impl(table, key, value);
        }
    }
}

void* cache_hash_get_impl(VjCacheHashTable* table, const void* key) {
    if (!table || table->count == 0) return nullptr;

    uint64_t const hash = table->hash_fn(key);
    size_t index = hash & table->mask;
    
    for (size_t distance = 0; distance <= table->max_distance; distance++) {
        // Prefetch next cache line
        if (distance < 8) {
            VJ_PREFETCH_READ(&table->entries[(index + 1) & table->mask]);
        }

        VjCacheHashEntry const* slot = &table->entries[index];

        if (!slot->occupied) {
            return nullptr;
        }
        
        if (slot->hash == hash && table->eq_fn(slot->key, key)) {
            return slot->value;
        }
        
        // Robin Hood: can stop if our probe distance exceeds slot's
        if (slot->distance < distance) {
            return nullptr;
        }
        
        index = (index + 1) & table->mask;
    }
    
    return nullptr;
}

bool cache_hash_remove_impl(VjCacheHashTable* table, const void* key) {
    if (!table || table->count == 0) return false;

    uint64_t const hash = table->hash_fn(key);
    size_t index = hash & table->mask;
    
    for (size_t distance = 0; distance <= table->max_distance; distance++) {
        VjCacheHashEntry* slot = &table->entries[index];
        
        if (!slot->occupied) {
            return false;
        }
        
        if (slot->hash == hash && table->eq_fn(slot->key, key)) {
            // Found - backward shift delete
            slot->occupied = 0;
            table->count--;
            
            // Shift subsequent entries back
            size_t next = (index + 1) & table->mask;
            while (table->entries[next].occupied &&
                   table->entries[next].distance > 0) {
                table->entries[index] = table->entries[next];
                table->entries[index].distance--;
                table->entries[next].occupied = 0;
                index = next;
                next = (next + 1) & table->mask;
            }
            
            return true;
        }
        
        if (slot->distance < distance) {
            return false;
        }
        
        index = (index + 1) & table->mask;
    }
    
    return false;
}

bool cache_hash_contains_impl(VjCacheHashTable* table, const void* key) {
    return cache_hash_get_impl(table, key) != nullptr;
}

void cache_hash_clear_impl(VjCacheHashTable* table) {
    if (!table) return;
    memset(table->entries, 0, table->capacity * sizeof(VjCacheHashEntry));
    table->count = 0;
    table->max_distance = 0;
}

// ============================================================================
// Hot/Cold Data Separation
// ============================================================================

VjHotColdPair* hotcold_create_impl(size_t hot_size, size_t cold_size) {
    VjHotColdPair* pair = static_cast<VjHotColdPair*>(cache_alloc_impl(sizeof(VjHotColdPair)));
    if (!pair) return nullptr;
    
    memset(pair, 0, sizeof(*pair));
    
    // Allocate hot data (cache-aligned)
    if (hot_size > 0) {
        pair->hot.data = cache_alloc_impl(hot_size);
        if (!pair->hot.data) {
            cache_free_impl(pair);
            return nullptr;
        }
        pair->hot.size = hot_size;
    }
    
    // Allocate cold data (not cache-aligned)
    if (cold_size > 0) {
        pair->cold = static_cast<decltype(pair->cold)>(vj_heap_alloc(sizeof(VjColdData)));
        if (!pair->cold) {
            cache_free_impl(pair->hot.data);
            cache_free_impl(pair);
            return nullptr;
        }
        pair->cold->data = vj_heap_alloc(cold_size);
        if (!pair->cold->data) {
            vj_heap_free(pair->cold);
            cache_free_impl(pair->hot.data);
            cache_free_impl(pair);
            return nullptr;
        }
        pair->cold->size = cold_size;
    }
    
    return pair;
}

void hotcold_destroy_impl(VjHotColdPair* pair) {
    if (!pair) return;
    
    cache_free_impl(pair->hot.data);
    
    if (pair->cold) {
        vj_heap_free(pair->cold->data);
        vj_heap_free(pair->cold);
    }
    
    cache_free_impl(pair);
}

// ============================================================================
// Structure of Arrays (SoA)
// ============================================================================

bool soa_init_impl(VjSoAStorage* soa, size_t column_count,
                 const size_t* elem_sizes, size_t initial_rows) {
    if (!soa || column_count == 0 || !elem_sizes) return false;
    
    soa->arrays = static_cast<decltype(soa->arrays)>(vj_heap_calloc(column_count, sizeof(void*)));
    soa->elem_sizes = static_cast<decltype(soa->elem_sizes)>(vj_heap_alloc(column_count * sizeof(size_t)));
    
    if (!soa->arrays || !soa->elem_sizes) {
        vj_heap_free(reinterpret_cast<void*>(soa->arrays));
        vj_heap_free(soa->elem_sizes);
        return false;
    }
    
    soa->column_count = column_count;
    soa->row_count = 0;
    soa->row_capacity = initial_rows;
    
    // Allocate each column
    for (size_t i = 0; i < column_count; i++) {
        soa->elem_sizes[i] = elem_sizes[i];
        soa->arrays[i] = cache_alloc_impl(initial_rows * elem_sizes[i]);
        if (!soa->arrays[i]) {
            // Cleanup
            for (size_t j = 0; j < i; j++) {
                cache_free_impl(soa->arrays[j]);
            }
            vj_heap_free(reinterpret_cast<void*>(soa->arrays));
            vj_heap_free(soa->elem_sizes);
            return false;
        }
    }
    
    return true;
}

void soa_destroy_impl(VjSoAStorage* soa) {
    if (!soa) return;
    
    for (size_t i = 0; i < soa->column_count; i++) {
        cache_free_impl(soa->arrays[i]);
    }
    
    vj_heap_free(reinterpret_cast<void*>(soa->arrays));
    vj_heap_free(soa->elem_sizes);
    memset(soa, 0, sizeof(*soa));
}

static bool soa_grow(VjSoAStorage* soa) // NOLINT(misc-use-anonymous-namespace)
{
    size_t const new_cap = soa->row_capacity * 2;

    for (size_t i = 0; i < soa->column_count; i++) {
        void* new_data = cache_alloc_impl(new_cap * soa->elem_sizes[i]);
        if (!new_data) return false;
        
        memcpy(new_data, soa->arrays[i], soa->row_count * soa->elem_sizes[i]);
        cache_free_impl(soa->arrays[i]);
        soa->arrays[i] = new_data;
    }
    
    soa->row_capacity = new_cap;
    return true;
}

size_t soa_add_row_impl(VjSoAStorage* soa, const void** columns) {
    if (!soa || !columns) return (size_t)-1;
    
    if (soa->row_count >= soa->row_capacity) {
        if (!soa_grow(soa)) return (size_t)-1;
    }

    size_t const row = soa->row_count;

    for (size_t i = 0; i < soa->column_count; i++) {
        char* dest = (char*)soa->arrays[i] + (row * soa->elem_sizes[i]);
        memcpy(dest, columns[i], soa->elem_sizes[i]);
    }
    
    soa->row_count++;
    return row;
}

void* soa_get_impl(VjSoAStorage* soa, size_t column, size_t row) {
    if (!soa || column >= soa->column_count || row >= soa->row_count) {
        return nullptr;
    }
    return (char*)soa->arrays[column] + (row * soa->elem_sizes[column]);
}

void soa_prefetch_column_impl(VjSoAStorage* soa, size_t column,
                            size_t start_row, size_t count) {
    if (!soa || column >= soa->column_count) return;

    size_t const elem_size = soa->elem_sizes[column];
    size_t elems_per_line = VJ_CACHE_LINE_SIZE / elem_size;
    if (elems_per_line == 0) elems_per_line = 1;

    size_t end_row = start_row + count;
    end_row = std::min(end_row, soa->row_count);

    for (size_t i = start_row; i < end_row; i += elems_per_line) {
        char const* ptr = (char*)soa->arrays[column] + (i * elem_size);
        VJ_PREFETCH_READ(ptr);
    }
}

// ============================================================================
// Cache Analysis
// ============================================================================

void cache_analyze_sequential_impl(size_t data_size, size_t elem_size,
                                 size_t access_count, VjCacheStats* stats) {
    if (!stats) return;
    (void)elem_size;
    
    size_t const total_elems = data_size / elem_size;
    size_t const cache_lines = (data_size + VJ_CACHE_LINE_SIZE - 1) / VJ_CACHE_LINE_SIZE;

    // Sequential access has excellent spatial locality
    // First pass: 1 miss per cache line
    // Subsequent passes depend on whether data fits in cache
    
    size_t passes = access_count / total_elems;
    if (passes == 0) passes = 1;
    
    size_t misses;
    if (data_size <= VJ_L1_CACHE_SIZE) {
        // Fits in L1: only first pass has misses
        misses = cache_lines;
    } else if (data_size <= VJ_L2_CACHE_SIZE) {
        // Fits in L2: ~10% miss rate after warmup
        misses = cache_lines + ((passes - 1) * cache_lines / 10);
    } else {
        // Doesn't fit: miss every pass
        misses = passes * cache_lines;
    }
    
    stats->accesses = access_count;
    stats->cache_lines = cache_lines;
    stats->estimated_misses = misses;
    stats->hit_ratio = 1.0 - ((double)misses / (double)access_count);
}

void cache_analyze_random_impl(size_t data_size, size_t elem_size,
                            size_t access_count, VjCacheStats* stats) {
    (void)elem_size;
    if (!stats) return;

    size_t const cache_lines = (data_size + VJ_CACHE_LINE_SIZE - 1) / VJ_CACHE_LINE_SIZE;

    // Random access has poor spatial locality
    // Each access potentially touches a new cache line
    
    size_t misses;
    if (data_size <= VJ_L1_CACHE_SIZE) {
        // Fits in L1: warmup misses then hits
        misses = cache_lines < access_count ? cache_lines : access_count;
    } else if (data_size <= VJ_L2_CACHE_SIZE) {
        // Fits in L2: ~20% miss rate
        misses = access_count / 5;
    } else if (data_size <= VJ_L3_CACHE_SIZE) {
        // Fits in L3: ~50% miss rate
        misses = access_count / 2;
    } else {
        // Doesn't fit: most accesses miss
        misses = access_count * 90 / 100;
    }
    
    stats->accesses = access_count;
    stats->cache_lines = cache_lines;
    stats->estimated_misses = misses;
    stats->hit_ratio = 1.0 - ((double)misses / (double)access_count);
}

size_t cache_block_size_impl(size_t elem_size, int cache_level) {
    size_t cache_size;
    
    switch (cache_level) {
        case 1: cache_size = VJ_L1_CACHE_SIZE; break;
        case 2: cache_size = VJ_L2_CACHE_SIZE; break;
        case 3: cache_size = VJ_L3_CACHE_SIZE; break;
        default: cache_size = VJ_L1_CACHE_SIZE; break;
    }
    
    // Use ~50% of cache for blocking to leave room for other data
    size_t const target_size = cache_size / 2;
    size_t block_elems = target_size / elem_size;
    
    // Round down to cache line boundary
    size_t const elems_per_line = VJ_CACHE_LINE_SIZE / elem_size;
    if (elems_per_line > 0) {
        block_elems = (block_elems / elems_per_line) * elems_per_line;
    }
    
    if (block_elems == 0) block_elems = 1;
    
    return block_elems;
}

void cache_print_stats_impl(const VjCacheStats* stats) {
    if (!stats) return;
    
    printf("Cache Analysis:\n");
    printf("  Accesses:        %zu\n", stats->accesses);
    printf("  Cache Lines:     %zu\n", stats->cache_lines);
    printf("  Est. Misses:     %zu\n", stats->estimated_misses);
    printf("  Est. Hit Ratio:  %.1f%%\n", stats->hit_ratio * 100.0);
}

}  // namespace vj::runtime
