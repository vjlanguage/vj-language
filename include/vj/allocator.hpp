// Fast Allocator for VJ Language Runtime
// Size-class segregated allocator with thread-local allocation buffers

#ifndef VJ_ALLOCATOR_HPP
#define VJ_ALLOCATOR_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Constants
// ============================================================================

#define ALLOC_SIZE_CLASSES      16          // Number of size classes
#define ALLOC_LARGE_THRESHOLD   4096        // Objects > 4KB use large allocator
#define ALLOC_PAGE_SIZE         ((size_t)64 * 1024) // 64KB pages
#define ALLOC_SLAB_SIZE         ((size_t)16 * 1024) // 16KB slabs
#define ALLOC_CACHE_LINE        64          // Cache line size

// ============================================================================
// Size Classes
// ============================================================================

// Size class boundaries (powers of 2 with intermediate sizes)
enum SizeClass {
    SIZE_CLASS_16 = 0,    // 1-16 bytes
    SIZE_CLASS_24,        // 17-24 bytes
    SIZE_CLASS_32,        // 25-32 bytes
    SIZE_CLASS_48,        // 33-48 bytes
    SIZE_CLASS_64,        // 49-64 bytes
    SIZE_CLASS_96,        // 65-96 bytes
    SIZE_CLASS_128,       // 97-128 bytes
    SIZE_CLASS_192,       // 129-192 bytes
    SIZE_CLASS_256,       // 193-256 bytes
    SIZE_CLASS_384,       // 257-384 bytes
    SIZE_CLASS_512,       // 385-512 bytes
    SIZE_CLASS_768,       // 513-768 bytes
    SIZE_CLASS_1024,      // 769-1024 bytes
    SIZE_CLASS_2048,      // 1025-2048 bytes
    SIZE_CLASS_4096,      // 2049-4096 bytes
    SIZE_CLASS_LARGE      // > 4096 bytes
};

// Size class bounds (upper limit for each class)
extern const size_t SIZE_CLASS_BOUNDS[ALLOC_SIZE_CLASSES];

// ============================================================================
// Free List
// ============================================================================

// Free block header (embedded in free memory)
struct FreeBlock {
    struct FreeBlock* next;
};

// ============================================================================
// Slab Allocator
// ============================================================================

// A slab is a contiguous memory region for same-sized objects
struct Slab {
    struct Slab* next;           // Next slab in list
    void* memory;                // Base memory address
    FreeBlock* free_list;        // List of free blocks
    size_t object_size;          // Size of each object
    size_t capacity;             // Total objects in slab
    size_t used;                 // Currently allocated objects
    bool is_full;                // True if no free blocks
};

// ============================================================================
// Size Class Allocator
// ============================================================================

// Per-size-class allocator
struct SizeClassAllocator {
    Slab* partial_slabs;         // Slabs with free space
    Slab* full_slabs;            // Completely full slabs
    Slab* empty_slabs;           // Completely empty slabs (cached)
    size_t object_size;          // Size for this class
    size_t slab_capacity;        // Objects per slab
    size_t total_allocated;      // Total bytes allocated
    size_t total_slabs;          // Number of slabs
    size_t empty_slab_count;     // Number of cached empty slabs
    size_t max_empty_slabs;      // Max cached empty slabs
};

// ============================================================================
// Large Object Allocator
// ============================================================================

// Large object header
struct LargeAlloc {
    struct LargeAlloc* next;     // Next in list
    struct LargeAlloc* prev;     // Previous in list
    size_t size;                 // Allocated size
    // Object data follows
};

// ============================================================================
// Object Pool (for frequently allocated types)
// ============================================================================

// Object pool configuration
struct PoolConfig {
    size_t object_size;          // Size of pooled objects
    size_t initial_count;        // Initial pool size
    size_t max_count;            // Maximum pool size
    size_t grow_count;           // Objects to add when growing
};

// Object pool
struct ObjectPool {
    FreeBlock* free_list;        // Free objects
    void* chunks;                // Allocated memory chunks
    size_t chunk_count;          // Number of chunks
    size_t object_size;          // Size of each object
    size_t count;                // Total objects in pool
    size_t available;            // Available (free) objects
    size_t max_count;            // Maximum pool size
    size_t alloc_count;          // Total allocations
    size_t free_count;           // Total frees
};

// ============================================================================
// Thread-Local Allocation Buffer (TLAB)
// ============================================================================

struct TLAB {
    void* start;                 // Start of TLAB
    void* end;                   // End of TLAB
    void* top;                   // Current allocation point
    size_t size;                 // TLAB size
    size_t wasted;               // Bytes wasted (on TLAB refill)
};

// ============================================================================
// Fast Allocator
// ============================================================================

struct FastAllocator {
    // Size class allocators
    SizeClassAllocator size_classes[ALLOC_SIZE_CLASSES];
    
    // Large object allocator
    LargeAlloc* large_objects;
    size_t large_object_count;
    size_t large_object_bytes;
    
    // Object pools for common types
    ObjectPool* call_frame_pool;   // CallFrame objects
    ObjectPool* upvalue_pool;      // Upvalue objects
    ObjectPool* closure_pool;      // Closure objects
    ObjectPool* string_pool;       // Small string objects
    
    // Thread-local allocation buffer
    TLAB tlab;
    
    // Statistics
    size_t total_allocated;
    size_t total_freed;
    size_t peak_usage;
    size_t current_usage;
    size_t allocation_count;
    size_t deallocation_count;
    size_t slab_allocations;
    size_t large_allocations;
    size_t pool_allocations;
    size_t tlab_allocations;
    
    // Cache hit statistics
    size_t cache_hits;
    size_t cache_misses;
};

// ============================================================================
// Allocator Lifecycle
// ============================================================================

// Create a fast allocator
FastAllocator* fast_alloc_create(void);

// Destroy allocator and free all memory
void fast_alloc_destroy(FastAllocator* alloc);

// Reset allocator (free all memory but keep structure)
void fast_alloc_reset(FastAllocator* alloc);

// ============================================================================
// Allocation API
// ============================================================================

// Allocate memory (size-class or large)
void* fast_alloc(FastAllocator* alloc, size_t size);

// Allocate zeroed memory
void* fast_alloc_zero(FastAllocator* alloc, size_t size);

// Allocate aligned memory
void* fast_alloc_aligned(FastAllocator* alloc, size_t size, size_t alignment);

// Free memory
void fast_free(FastAllocator* alloc, void* ptr, size_t size);

// Reallocate memory
void* fast_realloc(FastAllocator* alloc, void* ptr, size_t old_size, size_t new_size);

// ============================================================================
// TLAB API
// ============================================================================

// Allocate from TLAB (very fast path)
static inline void* tlab_alloc(TLAB* tlab, size_t size) {
    // Align to 8 bytes
    size = (size + 7) & ~7;
    
    char* result = (char*)tlab->top;
    char* new_top = result + size;
    
    if (new_top <= (char*)tlab->end) {
        tlab->top = new_top;
        return result;
    }
    
    return NULL;  // TLAB exhausted
}

// Refill TLAB
bool tlab_refill(FastAllocator* alloc, size_t min_size);

// Get TLAB statistics
void tlab_get_stats(const TLAB* tlab, size_t* used, size_t* available);

// ============================================================================
// Object Pool API
// ============================================================================

// Create an object pool
ObjectPool* pool_create(const PoolConfig* config);

// Destroy an object pool
void pool_destroy(ObjectPool* pool);

// Allocate from pool
void* pool_alloc(ObjectPool* pool);

// Return to pool
void pool_free(ObjectPool* pool, void* ptr);

// Get pool statistics
void pool_get_stats(const ObjectPool* pool, size_t* available, 
                    size_t* total, size_t* allocs, size_t* frees);

// ============================================================================
// Specialized Pool Allocations
// ============================================================================

// Allocate a call frame
void* fast_alloc_call_frame(FastAllocator* alloc, size_t size);
void fast_free_call_frame(FastAllocator* alloc, void* frame);

// Allocate an upvalue
void* fast_alloc_upvalue(FastAllocator* alloc, size_t size);
void fast_free_upvalue(FastAllocator* alloc, void* upvalue);

// Allocate a closure
void* fast_alloc_closure(FastAllocator* alloc, size_t size);
void fast_free_closure(FastAllocator* alloc, void* closure);

// ============================================================================
// Size Class Utilities
// ============================================================================

// Get size class for a given size
SizeClass fast_alloc_size_class(size_t size);

// Get actual size for a size class
size_t fast_alloc_class_size(SizeClass size_class);

// Round size to allocation boundary
size_t fast_alloc_round_size(size_t size);

// ============================================================================
// Statistics and Debugging
// ============================================================================

// Get allocator statistics
struct AllocatorStats {
    size_t total_allocated;
    size_t total_freed;
    size_t current_usage;
    size_t peak_usage;
    size_t allocation_count;
    size_t deallocation_count;
    size_t slab_allocations;
    size_t large_allocations;
    size_t pool_allocations;
    size_t tlab_allocations;
    size_t cache_hit_rate;       // Percentage (0-100)
    size_t fragmentation;        // Estimated fragmentation percentage
};

AllocatorStats fast_alloc_get_stats(const FastAllocator* alloc);

// Print statistics
void fast_alloc_print_stats(const FastAllocator* alloc);

// Dump allocator state
void fast_alloc_dump(const FastAllocator* alloc);

// Verify allocator integrity
bool fast_alloc_verify(const FastAllocator* alloc);

#endif // VJ_ALLOCATOR_H
