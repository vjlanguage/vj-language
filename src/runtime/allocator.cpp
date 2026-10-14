// Fast Allocator implementation for VJ Language Runtime
// Size-class segregated allocator with TLAB and object pooling

#include "../utils/vj_alloc.hpp"
#include "vj/runtime/allocator_impl.hpp"

#include "vj/allocator.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cassert>
#include <memory>
#include <cstdint>

const size_t SIZE_CLASS_BOUNDS[ALLOC_SIZE_CLASSES] = {
    16, 24, 32, 48, 64, 96, 128, 192,
    256, 384, 512, 768, 1024, 2048, 4096, SIZE_MAX
};

namespace vj::runtime {

namespace {


// ============================================================================
// Constants
// ============================================================================



#define TLAB_DEFAULT_SIZE    (static_cast<size_t>(32) * 1024)  // 32KB TLAB
#define MAX_EMPTY_SLABS      4            // Cache up to 4 empty slabs per class
#define POOL_INITIAL_SIZE    64           // Initial objects in pool
#define POOL_MAX_SIZE        1024         // Max objects in pool
#define POOL_GROW_SIZE       32           // Objects to add when growing

// Default pool configurations
static const PoolConfig CALL_FRAME_POOL_CONFIG = {
    .object_size = 128,
    .initial_count = POOL_INITIAL_SIZE,
    .max_count = POOL_MAX_SIZE,
    .grow_count = POOL_GROW_SIZE
};

static const PoolConfig UPVALUE_POOL_CONFIG = {
    .object_size = 32,
    .initial_count = POOL_INITIAL_SIZE,
    .max_count = POOL_MAX_SIZE,
    .grow_count = POOL_GROW_SIZE
};

static const PoolConfig CLOSURE_POOL_CONFIG = {
    .object_size = 64,
    .initial_count = POOL_INITIAL_SIZE,
    .max_count = POOL_MAX_SIZE,
    .grow_count = POOL_GROW_SIZE
};

// ============================================================================
// Size Class Utilities
// ============================================================================

}  // namespace

SizeClass fast_alloc_size_class_impl(size_t size) {
    // Binary search would be faster for many classes, but linear is fine for 16
    for (int i = 0; i < ALLOC_SIZE_CLASSES - 1; i++) {
        if (size <= SIZE_CLASS_BOUNDS[i]) {
            return (SizeClass)i;
        }
    }
    return SIZE_CLASS_LARGE;
}

size_t fast_alloc_class_size_impl(SizeClass size_class) {
    if (static_cast<int>(size_class) >= ALLOC_SIZE_CLASSES) return 0;
    return SIZE_CLASS_BOUNDS[size_class];
}

size_t fast_alloc_round_size_impl(size_t size) {
    // Round up to next 8-byte boundary minimum
    if (size < 16) return 16;

    SizeClass const size_class = fast_alloc_size_class_impl(size);
    if (size_class == SIZE_CLASS_LARGE) {
        return (size + 15) & ~15;  // 16-byte align for large
    }
    return SIZE_CLASS_BOUNDS[size_class];
}

// ============================================================================
// Slab Management
// ============================================================================

static Slab* slab_create(size_t object_size) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    Slab* slab = (Slab*)vj_heap_alloc(sizeof(Slab));
    if (!slab) return nullptr;
    
    // Allocate slab memory
    slab->memory = vj_heap_alloc(ALLOC_SLAB_SIZE);
    if (!slab->memory) {
        vj_heap_free(slab);
        return nullptr;
    }
    
    slab->object_size = object_size;
    slab->capacity = ALLOC_SLAB_SIZE / object_size;
    slab->used = 0;
    slab->is_full = false;
    slab->next = nullptr;
    
    // Build free list
    slab->free_list = nullptr;
    char* ptr = (char*)slab->memory;
    for (size_t i = 0; i < slab->capacity; i++) {
        FreeBlock* block = (FreeBlock*)ptr;
        block->next = slab->free_list;
        slab->free_list = block;
        ptr += object_size;
    }
    
    return slab;
}

static void slab_destroy(Slab* slab) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    if (!slab) return;
    vj_heap_free(slab->memory);
    vj_heap_free(slab);
}

static void* slab_alloc(Slab* slab) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    if (!slab->free_list) {
        slab->is_full = true;
        return nullptr;
    }

    FreeBlock* block = slab->free_list; // NOLINT(misc-const-correctness): returned through the allocator's void* API.
    slab->free_list = block->next;
    slab->used++;
    
    if (!slab->free_list) {
        slab->is_full = true;
    }
    
    return block;
}

static void slab_free(Slab* slab, void* ptr) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    FreeBlock* block = (FreeBlock*)ptr;
    block->next = slab->free_list;
    slab->free_list = block;
    slab->used--;
    slab->is_full = false;
}

static bool slab_contains(const Slab* slab, const void* ptr) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    return ptr >= slab->memory && 
           ptr < (char*)slab->memory + ALLOC_SLAB_SIZE;
}

// ============================================================================
// Size Class Allocator
// ============================================================================

static void size_class_init(SizeClassAllocator* sca, size_t object_size) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    memset(sca, 0, sizeof(SizeClassAllocator));
    sca->object_size = object_size;
    sca->slab_capacity = ALLOC_SLAB_SIZE / object_size;
    sca->max_empty_slabs = MAX_EMPTY_SLABS;
}

static void size_class_destroy(SizeClassAllocator* sca) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    // Free all slabs
    Slab* slab = sca->partial_slabs;
    while (slab) {
        Slab* next = slab->next;
        slab_destroy(slab);
        slab = next;
    }
    
    slab = sca->full_slabs;
    while (slab) {
        Slab* next = slab->next;
        slab_destroy(slab);
        slab = next;
    }
    
    slab = sca->empty_slabs;
    while (slab) {
        Slab* next = slab->next;
        slab_destroy(slab);
        slab = next;
    }
}

static void* size_class_alloc(SizeClassAllocator* sca) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    // Try partial slabs first
    if (sca->partial_slabs) {
        void* ptr = slab_alloc(sca->partial_slabs);
        if (ptr) {
            sca->total_allocated += sca->object_size;
            
            // Move to full list if now full
            if (sca->partial_slabs->is_full) {
                Slab* full = sca->partial_slabs;
                sca->partial_slabs = full->next;
                full->next = sca->full_slabs;
                sca->full_slabs = full;
            }
            
            return ptr;
        }
    }
    
    // Try to reuse an empty slab
    Slab* new_slab = nullptr;
    if (sca->empty_slabs) {
        new_slab = sca->empty_slabs;
        sca->empty_slabs = new_slab->next;
        sca->empty_slab_count--;
    } else {
        // Allocate new slab
        new_slab = slab_create(sca->object_size);
        if (!new_slab) return nullptr;
        sca->total_slabs++;
    }
    
    // Add to partial list
    new_slab->next = sca->partial_slabs;
    sca->partial_slabs = new_slab;
    
    // Allocate from new slab
    void* ptr = slab_alloc(new_slab);
    sca->total_allocated += sca->object_size;
    return ptr;
}

static void size_class_free(SizeClassAllocator* sca, void* ptr) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    // Find the slab containing this pointer
    // Check partial slabs first (most likely)
    for (Slab* slab = sca->partial_slabs; slab; slab = slab->next) {
        if (slab_contains(slab, ptr)) {
            slab_free(slab, ptr);
            return;
        }
    }
    
    // Check full slabs
    Slab** prev = &sca->full_slabs;
    for (Slab* slab = sca->full_slabs; slab; slab = slab->next) {
        if (slab_contains(slab, ptr)) {
            slab_free(slab, ptr);
            
            // Move to partial list
            *prev = slab->next;
            slab->next = sca->partial_slabs;
            sca->partial_slabs = slab;
            return;
        }
        prev = &slab->next;
    }
    
    // Pointer not found - error
    assert(false && "Attempted to free pointer not from this allocator");
}

// ============================================================================
// Object Pool
// ============================================================================

static bool pool_grow(ObjectPool* pool) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    if (pool->count >= pool->max_count) {
        return false;  // At max capacity
    }
    
    size_t grow_count = pool->max_count - pool->count;
    if (grow_count > POOL_GROW_SIZE) grow_count = POOL_GROW_SIZE;
    if (grow_count == 0) return false;
    
    // Allocate a new chunk
    size_t const chunk_size = pool->object_size * grow_count;
    void* chunk = vj_heap_alloc(chunk_size);
    if (!chunk) return false;
    
    // Build free list from chunk
    char* ptr = (char*)chunk;
    for (size_t i = 0; i < grow_count; i++) {
        FreeBlock* block = (FreeBlock*)ptr;
        block->next = pool->free_list;
        pool->free_list = block;
        ptr += pool->object_size;
    }
    
    pool->count += grow_count;
    pool->available += grow_count;
    pool->chunk_count++;
    
    return true;
}

ObjectPool* pool_create_impl(const PoolConfig* config) {
    ObjectPool* pool = (ObjectPool*)vj_heap_calloc(1, sizeof(ObjectPool));
    if (!pool) return nullptr;
    
    pool->object_size = config->object_size;
    pool->object_size = std::max(pool->object_size, sizeof(FreeBlock));
    pool->max_count = config->max_count;
    
    // Allocate initial objects
    if (config->initial_count > 0) {
        size_t initial = config->initial_count;
        initial = std::min(initial, config->max_count);

        size_t const chunk_size = pool->object_size * initial;
        void* chunk = vj_heap_alloc(chunk_size);
        if (!chunk) {
            vj_heap_free(pool);
            return nullptr;
        }
        
        // Build free list
        char* ptr = (char*)chunk;
        for (size_t i = 0; i < initial; i++) {
            FreeBlock* block = (FreeBlock*)ptr;
            block->next = pool->free_list; // NOLINT(clang-analyzer-security.ArrayBound): chunk_size is initial * object_size and object_size covers FreeBlock.
            pool->free_list = block;
            ptr += pool->object_size;
        }
        
        pool->chunks = chunk;
        pool->chunk_count = 1;
        pool->count = initial;
        pool->available = initial;
    }
    
    return pool;
}

void pool_destroy_impl(ObjectPool* pool) {
    if (!pool) return;
    
    // Note: We only track one chunk pointer for simplicity
    // In production, would track all chunks in a list
    vj_heap_free(pool->chunks);
    vj_heap_free(pool);
}

void* pool_alloc_impl(ObjectPool* pool) {
    if (!pool->free_list) {
        if (!pool_grow(pool)) {
            return nullptr;  // Pool exhausted
        }
        if (!pool->free_list) {
            return nullptr;  // Growth succeeded without a usable block
        }
    }

    FreeBlock* block = pool->free_list; // NOLINT(misc-const-correctness): returned through the allocator's void* API.
    pool->free_list = block->next;
    pool->available--;
    pool->alloc_count++;
    
    return block;
}

void pool_free_impl(ObjectPool* pool, void* ptr) {
    if (!ptr) return;
    
    FreeBlock* block = (FreeBlock*)ptr;
    block->next = pool->free_list;
    pool->free_list = block;
    pool->available++;
    pool->free_count++;
}

void pool_get_stats_impl(const ObjectPool* pool, size_t* available,
                    size_t* total, size_t* allocs, size_t* frees) {
    if (available) *available = pool->available;
    if (total) *total = pool->count;
    if (allocs) *allocs = pool->alloc_count;
    if (frees) *frees = pool->free_count;
}

// ============================================================================
// TLAB
// ============================================================================

static bool tlab_init(TLAB* tlab, size_t size) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    tlab->start = vj_heap_alloc(size);
    if (!tlab->start) return false;
    
    tlab->end = (char*)tlab->start + size;
    tlab->top = tlab->start;
    tlab->size = size;
    tlab->wasted = 0;
    
    return true;
}

static void tlab_destroy(TLAB* tlab) // NOLINT(misc-use-anonymous-namespace,readability-static-definition-in-anonymous-namespace)
{
    vj_heap_free(tlab->start);
    tlab->start = nullptr;
    tlab->end = nullptr;
    tlab->top = nullptr;
}

bool tlab_refill_impl(FastAllocator* alloc, [[maybe_unused]] size_t min_size) {
    TLAB* tlab = &alloc->tlab;
    
    // Account for wasted space
    if (tlab->top && tlab->end && tlab->top < tlab->end) {
        tlab->wasted += (char*)tlab->end - (char*)tlab->top;
    }
    
    // Reset TLAB
    tlab->top = tlab->start;
    
    return true;
}

void tlab_get_stats_impl(const TLAB* tlab, size_t* used, size_t* available) {
    if (used) *used = (char*)tlab->top - (char*)tlab->start;
    if (available) *available = (char*)tlab->end - (char*)tlab->top;
}

// ============================================================================
// Fast Allocator
// ============================================================================

FastAllocator* fast_alloc_create_impl(void) {
    FastAllocator* alloc = (FastAllocator*)vj_heap_calloc(1, sizeof(FastAllocator));
    if (!alloc) return nullptr;
    
    // Initialize size class allocators
    for (int i = 0; i < ALLOC_SIZE_CLASSES - 1; i++) {
        size_class_init(&alloc->size_classes[i], SIZE_CLASS_BOUNDS[i]);
    }
    
    // Initialize TLAB
    if (!tlab_init(&alloc->tlab, TLAB_DEFAULT_SIZE)) {
        vj_heap_free(alloc);
        return nullptr;
    }
    
    // Create object pools
    alloc->call_frame_pool = pool_create_impl(&CALL_FRAME_POOL_CONFIG);
    alloc->upvalue_pool = pool_create_impl(&UPVALUE_POOL_CONFIG);
    alloc->closure_pool = pool_create_impl(&CLOSURE_POOL_CONFIG);
    
    return alloc;
}

void fast_alloc_destroy_impl(FastAllocator* alloc) {
    if (!alloc) return;
    
    // Destroy size class allocators
    for (int i = 0; i < ALLOC_SIZE_CLASSES - 1; i++) {
        size_class_destroy(&alloc->size_classes[i]);
    }
    
    // Destroy large objects
    LargeAlloc* large = alloc->large_objects;
    while (large) {
        LargeAlloc* next = large->next;
        vj_heap_free(large);
        large = next;
    }
    
    // Destroy TLAB
    tlab_destroy(&alloc->tlab);
    
    // Destroy pools
    pool_destroy_impl(alloc->call_frame_pool);
    pool_destroy_impl(alloc->upvalue_pool);
    pool_destroy_impl(alloc->closure_pool);
    pool_destroy_impl(alloc->string_pool);
    
    vj_heap_free(alloc);
}

void fast_alloc_reset_impl(FastAllocator* alloc) {
    // Reset TLAB
    alloc->tlab.top = alloc->tlab.start;
    
    // Reset statistics
    alloc->current_usage = 0;
}

// ============================================================================
// Allocation API
// ============================================================================

void* fast_alloc_impl(FastAllocator* alloc, size_t size) {
    if (size == 0) return nullptr;
    
    alloc->allocation_count++;
    
    // Try TLAB first for small allocations
    if (size <= 256) {
        void* ptr = tlab_alloc(&alloc->tlab, size);
        if (ptr) {
            alloc->total_allocated += size;
            alloc->current_usage += size;
            alloc->tlab_allocations++;
            alloc->cache_hits++;

            alloc->peak_usage = std::max(alloc->current_usage, alloc->peak_usage);
            return ptr;
        }
        alloc->cache_misses++;
        
        // Refill TLAB
        tlab_refill_impl(alloc, size);
        ptr = tlab_alloc(&alloc->tlab, size);
        if (ptr) {
            alloc->total_allocated += size;
            alloc->current_usage += size;
            alloc->tlab_allocations++;
            return ptr;
        }
    }
    
    // Get size class
    SizeClass const size_class = fast_alloc_size_class_impl(size);

    if (size_class == SIZE_CLASS_LARGE) {
        // Large object allocation
        size_t const total = sizeof(LargeAlloc) + size;
        LargeAlloc* large = (LargeAlloc*)vj_heap_alloc(total);
        if (!large) return nullptr;
        
        large->size = size;
        large->prev = nullptr;
        large->next = alloc->large_objects;
        if (alloc->large_objects) {
            alloc->large_objects->prev = large;
        }
        alloc->large_objects = large;
        
        alloc->large_object_count++;
        alloc->large_object_bytes += size;
        alloc->large_allocations++;
        alloc->total_allocated += size;
        alloc->current_usage += size;

        alloc->peak_usage = std::max(alloc->current_usage, alloc->peak_usage);

        return (char*)large + sizeof(LargeAlloc);
    }
    
    // Size class allocation
    void* ptr = size_class_alloc(&alloc->size_classes[size_class]);
    if (ptr) {
        size_t const actual = SIZE_CLASS_BOUNDS[size_class];
        alloc->total_allocated += actual;
        alloc->current_usage += actual;
        alloc->slab_allocations++;

        alloc->peak_usage = std::max(alloc->current_usage, alloc->peak_usage);
    }
    
    return ptr;
}

void* fast_alloc_zero_impl(FastAllocator* alloc, size_t size) {
    void* ptr = fast_alloc_impl(alloc, size);
    if (ptr) {
        memset(ptr, 0, size);
    }
    return ptr;
}

void* fast_alloc_aligned_impl(FastAllocator* alloc, size_t size, size_t alignment) {
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) return nullptr;
    // Simple approach: allocate extra and align
    size_t const total = size + alignment - 1;
    void* ptr = fast_alloc_impl(alloc, total);
    if (!ptr) return nullptr;

    size_t space = total;
    void* aligned = ptr;
    return std::align(alignment, size, aligned, space) ? aligned : nullptr;
}

void fast_free_impl(FastAllocator* alloc, void* ptr, size_t size) {
    if (!ptr) return;
    
    alloc->deallocation_count++;
    
    // Can't free TLAB allocations individually
    // They're freed when TLAB is reset
    if (alloc->tlab.start &&
        (char*)ptr >= (char*)alloc->tlab.start &&
        (char*)ptr < (char*)alloc->tlab.end) {
        alloc->total_freed += size;
        alloc->current_usage -= size;
        return;
    }

    SizeClass const size_class = fast_alloc_size_class_impl(size);

    if (size_class == SIZE_CLASS_LARGE) {
        // Large object free
        LargeAlloc* large = (LargeAlloc*)((char*)ptr - sizeof(LargeAlloc));
        
        if (large->prev) {
            large->prev->next = large->next;
        } else {
            alloc->large_objects = large->next;
        }
        if (large->next) {
            large->next->prev = large->prev;
        }
        
        alloc->large_object_count--;
        alloc->large_object_bytes -= large->size;
        alloc->total_freed += large->size;
        alloc->current_usage -= large->size;
        
        vj_heap_free(large);
        return;
    }
    
    // Size class free
    size_t const actual = SIZE_CLASS_BOUNDS[size_class];
    size_class_free(&alloc->size_classes[size_class], ptr);
    alloc->total_freed += actual;
    alloc->current_usage -= actual;
}

void* fast_realloc_impl(FastAllocator* alloc, void* ptr, size_t old_size, size_t new_size) {
    if (!ptr) {
        return fast_alloc_impl(alloc, new_size);
    }
    
    if (new_size == 0) {
        fast_free_impl(alloc, ptr, old_size);
        return nullptr;
    }
    
    // Check if same size class
    SizeClass const old_class = fast_alloc_size_class_impl(old_size);
    SizeClass const new_class = fast_alloc_size_class_impl(new_size);

    if (old_class == new_class && old_class != SIZE_CLASS_LARGE) {
        // Same size class, no reallocation needed
        return ptr;
    }
    
    // Allocate new and copy
    void* new_ptr = fast_alloc_impl(alloc, new_size);
    if (!new_ptr) return nullptr;

    size_t const copy_size = old_size < new_size ? old_size : new_size;
    memcpy(new_ptr, ptr, copy_size);
    
    fast_free_impl(alloc, ptr, old_size);
    
    return new_ptr;
}

// ============================================================================
// Specialized Pool Allocations
// ============================================================================

void* fast_alloc_call_frame_impl(FastAllocator* alloc, size_t size) {
    (void)size;  // Pool objects are fixed size
    if (alloc->call_frame_pool) {
        void* ptr = pool_alloc_impl(alloc->call_frame_pool);
        if (ptr) {
            alloc->pool_allocations++;
            return ptr;
        }
    }
    return fast_alloc_impl(alloc, size);
}

void fast_free_call_frame_impl(FastAllocator* alloc, void* frame) {
    if (alloc->call_frame_pool) {
        pool_free_impl(alloc->call_frame_pool, frame);
    }
}

void* fast_alloc_upvalue_impl(FastAllocator* alloc, size_t size) {
    (void)size;
    if (alloc->upvalue_pool) {
        void* ptr = pool_alloc_impl(alloc->upvalue_pool);
        if (ptr) {
            alloc->pool_allocations++;
            return ptr;
        }
    }
    return fast_alloc_impl(alloc, size);
}

void fast_free_upvalue_impl(FastAllocator* alloc, void* upvalue) {
    if (alloc->upvalue_pool) {
        pool_free_impl(alloc->upvalue_pool, upvalue);
    }
}

void* fast_alloc_closure_impl(FastAllocator* alloc, size_t size) {
    (void)size;
    if (alloc->closure_pool) {
        void* ptr = pool_alloc_impl(alloc->closure_pool);
        if (ptr) {
            alloc->pool_allocations++;
            return ptr;
        }
    }
    return fast_alloc_impl(alloc, size);
}

void fast_free_closure_impl(FastAllocator* alloc, void* closure) {
    if (alloc->closure_pool) {
        pool_free_impl(alloc->closure_pool, closure);
    }
}

// ============================================================================
// Statistics
// ============================================================================

AllocatorStats fast_alloc_get_stats_impl(const FastAllocator* alloc) {
    AllocatorStats stats = {
        .total_allocated = alloc->total_allocated,
        .total_freed = alloc->total_freed,
        .current_usage = alloc->current_usage,
        .peak_usage = alloc->peak_usage,
        .allocation_count = alloc->allocation_count,
        .deallocation_count = alloc->deallocation_count,
        .slab_allocations = alloc->slab_allocations,
        .large_allocations = alloc->large_allocations,
        .pool_allocations = alloc->pool_allocations,
        .tlab_allocations = alloc->tlab_allocations,
        .cache_hit_rate = 0,
        .fragmentation = 0
    };
    
    if (alloc->cache_hits + alloc->cache_misses > 0) {
        stats.cache_hit_rate = (alloc->cache_hits * 100) / 
                               (alloc->cache_hits + alloc->cache_misses);
    }
    
    // Estimate fragmentation
    if (alloc->total_allocated > 0) {
        size_t wasted = 0;
        for (int i = 0; i < ALLOC_SIZE_CLASSES - 1; i++) {
            // Count unused space in slabs
            for (Slab const* slab = alloc->size_classes[i].partial_slabs; slab; slab = slab->next) {
                wasted += (slab->capacity - slab->used) * slab->object_size;
            }
        }
        wasted += alloc->tlab.wasted;
        
        stats.fragmentation = (wasted * 100) / alloc->total_allocated;
    }
    
    return stats;
}

void fast_alloc_print_stats_impl(const FastAllocator* alloc) {
    AllocatorStats const stats = fast_alloc_get_stats_impl(alloc);

    printf("=== Fast Allocator Statistics ===\n");
    printf("Memory:\n");
    printf("  Total allocated:   %zu bytes\n", stats.total_allocated);
    printf("  Total freed:       %zu bytes\n", stats.total_freed);
    printf("  Current usage:     %zu bytes\n", stats.current_usage);
    printf("  Peak usage:        %zu bytes\n", stats.peak_usage);
    printf("\nOperations:\n");
    printf("  Allocations:       %zu\n", stats.allocation_count);
    printf("  Deallocations:     %zu\n", stats.deallocation_count);
    printf("\nAllocation Sources:\n");
    printf("  TLAB:              %zu\n", stats.tlab_allocations);
    printf("  Slab:              %zu\n", stats.slab_allocations);
    printf("  Pool:              %zu\n", stats.pool_allocations);
    printf("  Large:             %zu\n", stats.large_allocations);
    printf("\nEfficiency:\n");
    printf("  Cache hit rate:    %zu%%\n", stats.cache_hit_rate);
    printf("  Fragmentation:     %zu%%\n", stats.fragmentation);
    
    // Pool stats
    if (alloc->call_frame_pool) {
        size_t avail;
        size_t total;
        size_t allocs;
        size_t frees;
        pool_get_stats_impl(alloc->call_frame_pool, &avail, &total, &allocs, &frees);
        printf("\nCall Frame Pool: %zu/%zu available, %zu allocs, %zu frees\n",
               avail, total, allocs, frees);
    }
    if (alloc->upvalue_pool) {
        size_t avail;
        size_t total;
        size_t allocs;
        size_t frees;
        pool_get_stats_impl(alloc->upvalue_pool, &avail, &total, &allocs, &frees);
        printf("Upvalue Pool:    %zu/%zu available, %zu allocs, %zu frees\n",
               avail, total, allocs, frees);
    }
    if (alloc->closure_pool) {
        size_t avail;
        size_t total;
        size_t allocs;
        size_t frees;
        pool_get_stats_impl(alloc->closure_pool, &avail, &total, &allocs, &frees);
        printf("Closure Pool:    %zu/%zu available, %zu allocs, %zu frees\n",
               avail, total, allocs, frees);
    }
    
    printf("=================================\n");
}

void fast_alloc_dump_impl(const FastAllocator* alloc) {
    printf("=== Fast Allocator Dump ===\n");
    
    printf("\nSize Classes:\n");
    for (int i = 0; i < ALLOC_SIZE_CLASSES - 1; i++) {
        const SizeClassAllocator* sca = &alloc->size_classes[i];
        if (sca->total_slabs > 0) {
            printf("  [%zu bytes]: %zu slabs, %zu bytes allocated\n",
                   sca->object_size, sca->total_slabs, sca->total_allocated);
        }
    }
    
    printf("\nLarge Objects: %zu objects, %zu bytes\n",
           alloc->large_object_count, alloc->large_object_bytes);
    
    printf("\nTLAB:\n");
    size_t used;
    size_t available;
    tlab_get_stats_impl(&alloc->tlab, &used, &available);
    printf("  Used: %zu bytes, Available: %zu bytes, Wasted: %zu bytes\n",
           used, available, alloc->tlab.wasted);
    
    printf("===========================\n");
}

bool fast_alloc_verify_impl(const FastAllocator* alloc) {
    // Verify size class allocators
    for (int i = 0; i < ALLOC_SIZE_CLASSES - 1; i++) {
        const SizeClassAllocator* sca = &alloc->size_classes[i];
        
        // Count slabs
        size_t slab_count = 0;
        for (Slab const* s = sca->partial_slabs; s; s = s->next) {
            slab_count++;
        }
        for (Slab const* s = sca->full_slabs; s; s = s->next) {
            slab_count++;
        }
        for (Slab const* s = sca->empty_slabs; s; s = s->next) {
            slab_count++;
        }

        if (slab_count != sca->total_slabs) {
            printf("ERROR: Size class %d slab count mismatch\n", i);
            return false;
        }
    }
    
    // Verify TLAB
    if (alloc->tlab.top < alloc->tlab.start || 
        alloc->tlab.top > alloc->tlab.end) {
        printf("ERROR: TLAB pointer out of bounds\n");
        return false;
    }
    
    printf("Allocator verification passed\n");
    return true;
}

}  // namespace vj::runtime
