/**
 * @file memory.cpp
 * @brief Memory allocation and management implementation
 */

#include "vj/runtime/memory_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/memory.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <cstdio>
#include <cstdint>

// Platform-specific includes for RSS tracking
#if defined(__APPLE__) || defined(__MACH__)
#include <mach/kern_return.h>
#include <mach/mach_init.h>
#include <mach/message.h>
#include <mach/task.h>
#include <mach/task_info.h>
#elif defined(__linux__)
// Linux uses /proc/self/statm, no additional includes needed
#elif defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#include <psapi.h>
#endif

namespace vj::runtime::detail {

void memory_check_limit_state(void);

// ============================================================================
// Memory Statistics
// ============================================================================

namespace {

VjMemoryStats g_memory_stats = {};

} // namespace

// ============================================================================
// Default Allocator
// ============================================================================

// Check memory limit every N allocations to reduce overhead
#define MEMORY_CHECK_INTERVAL 10
namespace {

size_t g_alloc_counter = 0;

void* default_alloc(VjAllocator* self, size_t size) {
    (void)self;
    void* ptr = vj_heap_alloc(size);
    if (ptr) {
        g_memory_stats.total_allocated += size;
        g_memory_stats.current_usage += size;
        g_memory_stats.allocation_count++;
        g_memory_stats.peak_usage =
            std::max(g_memory_stats.current_usage, g_memory_stats.peak_usage);

        // Periodically check memory limit
        if (++g_alloc_counter >= MEMORY_CHECK_INTERVAL) {
            g_alloc_counter = 0;
            memory_check_limit_state();
        }
    }
    return ptr;
}

void* default_realloc(VjAllocator* self, void* ptr, size_t old_size, size_t new_size) {
    (void)self;
    void* new_ptr = vj_heap_realloc(ptr, new_size);
    if (new_ptr) {
        g_memory_stats.current_usage = g_memory_stats.current_usage - old_size + new_size;
        if (new_size > old_size) {
            g_memory_stats.total_allocated += (new_size - old_size);
        } else {
            g_memory_stats.total_freed += (old_size - new_size);
        }
        g_memory_stats.peak_usage =
            std::max(g_memory_stats.current_usage, g_memory_stats.peak_usage);

        // Periodically check memory limit
        if (++g_alloc_counter >= MEMORY_CHECK_INTERVAL) {
            g_alloc_counter = 0;
            memory_check_limit_state();
        }
    }
    return new_ptr;
}

void default_free(VjAllocator* self, void* ptr, size_t size) {
    (void)self;
    if (ptr) {
        vj_heap_free(ptr);
        g_memory_stats.total_freed += size;
        g_memory_stats.current_usage -= size;
        g_memory_stats.deallocation_count++;
    }
}

VjAllocator g_default_allocator = {
    .alloc = default_alloc,
    .realloc = default_realloc,
    .free = default_free,
    .user_data = nullptr,
};

VjAllocator* g_global_allocator = &g_default_allocator;

} // namespace

VjAllocator* allocator_default_state(void) {
    return &g_default_allocator;
}

void allocator_set_global_state(VjAllocator* allocator) {
    g_global_allocator = allocator ? allocator : &g_default_allocator;
}

VjAllocator* allocator_get_global_state(void) {
    return g_global_allocator;
}

// ============================================================================
// Memory Allocation Functions
// ============================================================================

void* alloc_state(size_t size) {
    return g_global_allocator->alloc(g_global_allocator, size);
}

void* calloc_state(size_t count, size_t size) {
    size_t const total = count * size;
    void* ptr = alloc_state(total);
    if (ptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void* realloc_state(void* ptr, size_t old_size, size_t new_size) {
    return g_global_allocator->realloc(g_global_allocator, ptr, old_size, new_size);
}

void free_state(void* ptr, size_t size) {
    g_global_allocator->free(g_global_allocator, ptr, size);
}

// ============================================================================
// Memory Pool
// ============================================================================

struct PoolBlock {
    struct PoolBlock* next;
};

struct MemoryPoolState {
    size_t block_size;
    size_t total_blocks;
    size_t free_blocks;
    PoolBlock* free_list;
    void* memory;
    size_t memory_size;
};

MemoryPoolState* pool_create_state(size_t block_size, size_t initial_blocks) {
    // Ensure minimum block size for free list pointer
    block_size = std::max(block_size, sizeof(PoolBlock));

    MemoryPoolState* pool = (MemoryPoolState*)alloc_state(sizeof(MemoryPoolState));
    if (!pool) return nullptr;
    
    pool->block_size = block_size;
    pool->total_blocks = initial_blocks;
    pool->free_blocks = initial_blocks;
    pool->memory_size = block_size * initial_blocks;
    
    pool->memory = alloc_state(pool->memory_size);
    if (!pool->memory) {
        free_state(pool, sizeof(MemoryPoolState));
        return nullptr;
    }
    
    // Initialize free list
    pool->free_list = nullptr;
    char* ptr = (char*)pool->memory;
    for (size_t i = 0; i < initial_blocks; i++) {
        PoolBlock* block = (PoolBlock*)ptr;
        block->next = pool->free_list;
        pool->free_list = block;
        ptr += block_size;
    }
    
    return pool;
}

void pool_destroy_state(MemoryPoolState* pool) {
    if (!pool) return;
    
    if (pool->memory) {
        free_state(pool->memory, pool->memory_size);
    }
    free_state(pool, sizeof(MemoryPoolState));
}

void* pool_alloc_state(MemoryPoolState* pool) {
    if (!pool || !pool->free_list) return nullptr;

    PoolBlock* block = pool->free_list; // NOLINT(misc-const-correctness): returned through the pool's void* API.
    pool->free_list = block->next;
    pool->free_blocks--;
    
    return block;
}

void pool_free_state(MemoryPoolState* pool, void* ptr) {
    if (!pool || !ptr) return;
    
    PoolBlock* block = (PoolBlock*)ptr;
    block->next = pool->free_list;
    pool->free_list = block;
    pool->free_blocks++;
}

// ============================================================================
// Arena Allocator
// ============================================================================

struct ArenaChunk {
    struct ArenaChunk* next;
    size_t size;
    size_t used;
    char data[1];
};

struct ArenaState {
    ArenaChunk* current;
    ArenaChunk* first;
    size_t default_size;
};

namespace {

ArenaChunk* arena_new_chunk(size_t size) {
    ArenaChunk* chunk = (ArenaChunk*)alloc_state(sizeof(ArenaChunk) + size);
    if (!chunk) return nullptr;
    
    chunk->next = nullptr;
    chunk->size = size;
    chunk->used = 0;
    
    return chunk;
}

} // namespace

ArenaState* arena_create_state(size_t initial_size) {
    ArenaState* arena = (ArenaState*)alloc_state(sizeof(ArenaState));
    if (!arena) return nullptr;
    
    arena->default_size = initial_size > 0 ? initial_size : 4096;
    arena->first = arena_new_chunk(arena->default_size);
    arena->current = arena->first;
    
    if (!arena->first) {
        free_state(arena, sizeof(ArenaState));
        return nullptr;
    }
    
    return arena;
}

void arena_destroy_state(ArenaState* arena) {
    if (!arena) return;
    
    ArenaChunk* chunk = arena->first;
    while (chunk) {
        ArenaChunk* next = chunk->next;
        free_state(chunk, sizeof(ArenaChunk) + chunk->size);
        chunk = next;
    }
    
    free_state(arena, sizeof(ArenaState));
}

void* arena_alloc_state(ArenaState* arena, size_t size) {
    if (!arena) return nullptr;
    
    // Align to 8 bytes
    size = (size + 7) & ~7;
    
    // Check if current chunk has space
    if (arena->current->used + size > arena->current->size) {
        // Need new chunk
        size_t const chunk_size = size > arena->default_size ? size : arena->default_size;
        ArenaChunk* chunk = arena_new_chunk(chunk_size);
        if (!chunk) return nullptr;
        
        arena->current->next = chunk;
        arena->current = chunk;
    }
    
    void* ptr = arena->current->data + arena->current->used;
    arena->current->used += size;
    
    return ptr;
}

void arena_reset_state(ArenaState* arena) {
    if (!arena) return;
    
    // Reset all chunks
    ArenaChunk* chunk = arena->first;
    while (chunk) {
        chunk->used = 0;
        chunk = chunk->next;
    }
    
    arena->current = arena->first;
}

// ============================================================================
// String Interning
// ============================================================================

#define INTERN_TABLE_SIZE 1024

struct InternEntry {
    const char* str;
    size_t len;
    uint32_t hash;
    struct InternEntry* next;
};

namespace {

InternEntry* g_intern_table[INTERN_TABLE_SIZE] = {};
size_t g_intern_count = 0;

static uint32_t hash_string(const char* str, size_t len) // NOLINT(readability-static-definition-in-anonymous-namespace)
{
    uint32_t hash = 2166136261U;
    for (size_t i = 0; i < len; i++) {
        hash ^= (uint8_t)str[i];
        hash *= 16777619;
    }
    return hash;
}

} // namespace

const char* intern_string_state(const char* str, size_t len) {
    if (!str) return nullptr;

    uint32_t const hash = hash_string(str, len);
    size_t const index = hash % INTERN_TABLE_SIZE;

    // Look for existing
    InternEntry* entry = g_intern_table[index];
    while (entry) {
        if (entry->hash == hash && entry->len == len &&
            memcmp(entry->str, str, len) == 0) {
            return entry->str;
        }
        entry = entry->next;
    }
    
    // Create new entry
    char* interned = (char*)alloc_state(len + 1);
    if (!interned) return nullptr;
    
    memcpy(interned, str, len);
    interned[len] = '\0';
    
    entry = (InternEntry*)alloc_state(sizeof(InternEntry));
    if (!entry) {
        free_state(interned, len + 1);
        return nullptr;
    }
    
    entry->str = interned;
    entry->len = len;
    entry->hash = hash;
    entry->next = g_intern_table[index];
    g_intern_table[index] = entry;
    g_intern_count++;
    
    return interned;
}

bool is_interned_state(const char* str) {
    if (!str) return false;

    size_t const len = strlen(str);
    uint32_t const hash = hash_string(str, len);
    size_t const index = hash % INTERN_TABLE_SIZE;

    InternEntry const* entry = g_intern_table[index];
    while (entry) {
        if (entry->str == str) return true;
        entry = entry->next;
    }
    
    return false;
}

size_t intern_count_state(void) {
    return g_intern_count;
}

void intern_clear_state(void) {
    for (size_t i = 0; i < INTERN_TABLE_SIZE; i++) {
        InternEntry* entry = g_intern_table[i];
        while (entry) {
            InternEntry* next = entry->next;
            free_state((void*)entry->str, entry->len + 1);
            free_state(entry, sizeof(InternEntry));
            entry = next;
        }
        g_intern_table[i] = nullptr;
    }
    g_intern_count = 0;
}

// ============================================================================
// Memory Statistics
// ============================================================================

void memory_get_stats_state(VjMemoryStats* stats) {
    if (stats) {
        *stats = g_memory_stats;
    }
}

void memory_reset_stats_state(void) {
    memset(&g_memory_stats, 0, sizeof(g_memory_stats));
}

// ============================================================================
// Memory Limit Enforcement
// ============================================================================

namespace {

size_t g_memory_limit = 0;  // 0 = unlimited

} // namespace

void memory_set_limit_state(size_t limit_bytes) {
    g_memory_limit = limit_bytes;
}

size_t memory_get_limit_state(void) {
    return g_memory_limit;
}

size_t memory_get_rss_state(void) {
#if defined(__APPLE__) || defined(__MACH__)
    // macOS/Darwin
    struct mach_task_basic_info info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, 
                  (task_info_t)&info, &count) == KERN_SUCCESS) {
        return (size_t)info.resident_size;
    }
    return 0;
    
#elif defined(__linux__)
    // Linux
    FILE* fp = fopen("/proc/self/statm", "r");
    if (!fp) return 0;
    
    unsigned long rss_pages = 0;
    if (fscanf(fp, "%*u %lu", &rss_pages) == 1) {
        fclose(fp);
        return rss_pages * 4096;  // Typically 4KB pages
    }
    fclose(fp);
    return 0;
    
#elif defined(_WIN32) || defined(_WIN64)
    // Windows
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return (size_t)pmc.WorkingSetSize;
    }
    return 0;
    
#else
    // Unsupported platform
    return 0;
#endif
}

void memory_check_limit_state(void) {
    if (g_memory_limit == 0) {
        return;  // No limit set
    }

    size_t const current_rss = memory_get_rss_state();
    if (current_rss > g_memory_limit) {
        fprintf(stderr, "\n[VJ Runtime] Memory limit exceeded: %zu bytes (limit: %zu bytes)\n",
                current_rss, g_memory_limit);
        fprintf(stderr, "[VJ Runtime] Terminating process to prevent system instability.\n");
        fflush(stderr);
        
        // Terminate immediately
        _Exit(137);  // Exit code 137 = 128 + 9 (SIGKILL)
    }
}


}  // namespace vj::runtime::detail

namespace vj::runtime {
VjAllocator* allocator_default_impl(void) {
    return detail::allocator_default_state();
}

void allocator_set_global_impl(VjAllocator* allocator) {
    detail::allocator_set_global_state(allocator);
}

VjAllocator* allocator_get_global_impl(void) {
    return detail::allocator_get_global_state();
}

void* alloc_impl(size_t size) {
    return detail::alloc_state(size);
}

void* calloc_impl(size_t count, size_t size) {
    return detail::calloc_state(count, size);
}

void* realloc_impl(void* ptr, size_t old_size, size_t new_size) {
    return detail::realloc_state(ptr, old_size, new_size);
}

void free_impl(void* ptr, size_t size) {
    detail::free_state(ptr, size);
}

VjMemoryPool* pool_create_impl(size_t block_size, size_t initial_blocks) {
    return reinterpret_cast<VjMemoryPool*>(detail::pool_create_state(block_size, initial_blocks));
}

void pool_destroy_impl(VjMemoryPool* pool) {
    detail::pool_destroy_state(reinterpret_cast<detail::MemoryPoolState*>(pool));
}

void* pool_alloc_impl(VjMemoryPool* pool) {
    return detail::pool_alloc_state(reinterpret_cast<detail::MemoryPoolState*>(pool));
}

void pool_free_impl(VjMemoryPool* pool, void* ptr) {
    detail::pool_free_state(reinterpret_cast<detail::MemoryPoolState*>(pool), ptr);
}

VjArena* arena_create_impl(size_t initial_size) {
    return reinterpret_cast<VjArena*>(detail::arena_create_state(initial_size));
}

void arena_destroy_impl(VjArena* arena) {
    detail::arena_destroy_state(reinterpret_cast<detail::ArenaState*>(arena));
}

void* arena_alloc_impl(VjArena* arena, size_t size) {
    return detail::arena_alloc_state(reinterpret_cast<detail::ArenaState*>(arena), size);
}

void arena_reset_impl(VjArena* arena) {
    detail::arena_reset_state(reinterpret_cast<detail::ArenaState*>(arena));
}

const char* intern_string_impl(const char* str, size_t len) {
    return detail::intern_string_state(str, len);
}

bool is_interned_impl(const char* str) {
    return detail::is_interned_state(str);
}

size_t intern_count_impl(void) {
    return detail::intern_count_state();
}

void intern_clear_impl(void) {
    detail::intern_clear_state();
}

void memory_get_stats_impl(VjMemoryStats* stats) {
    detail::memory_get_stats_state(stats);
}

void memory_reset_stats_impl(void) {
    detail::memory_reset_stats_state();
}

void memory_set_limit_impl(size_t limit_bytes) {
    detail::memory_set_limit_state(limit_bytes);
}

size_t memory_get_limit_impl(void) {
    return detail::memory_get_limit_state();
}

size_t memory_get_rss_impl(void) {
    return detail::memory_get_rss_state();
}

void memory_check_limit_impl(void) {
    detail::memory_check_limit_state();
}

}  // namespace vj::runtime
