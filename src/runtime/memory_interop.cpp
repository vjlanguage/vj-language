/**
 * @file memory_interop.cpp
 * @brief C ABI bridge for the C++20 memory management implementation.
 */
#include "vj/runtime/memory_impl.hpp"

#include "vj/memory.hpp"

VjAllocator* vj_allocator_default(void) {
    return vj::runtime::allocator_default_impl();
}

void vj_allocator_set_global(VjAllocator* allocator) {
    vj::runtime::allocator_set_global_impl(allocator);
}

VjAllocator* vj_allocator_get_global(void) {
    return vj::runtime::allocator_get_global_impl();
}

void* vj_alloc(size_t size) {
    return vj::runtime::alloc_impl(size);
}

void* vj_calloc(size_t count, size_t size) {
    return vj::runtime::calloc_impl(count, size);
}

void* vj_realloc(void* ptr, size_t old_size, size_t new_size) {
    return vj::runtime::realloc_impl(ptr, old_size, new_size);
}

void vj_free(void* ptr, size_t size) {
    vj::runtime::free_impl(ptr, size);
}

VjMemoryPool* vj_pool_create(size_t block_size, size_t initial_blocks) {
    return vj::runtime::pool_create_impl(block_size, initial_blocks);
}

void vj_pool_destroy(VjMemoryPool* pool) {
    vj::runtime::pool_destroy_impl(pool);
}

void* vj_pool_alloc(VjMemoryPool* pool) {
    return vj::runtime::pool_alloc_impl(pool);
}

void vj_pool_free(VjMemoryPool* pool, void* ptr) {
    vj::runtime::pool_free_impl(pool, ptr);
}

VjArena* vj_arena_create(size_t initial_size) {
    return vj::runtime::arena_create_impl(initial_size);
}

void vj_arena_destroy(VjArena* arena) {
    vj::runtime::arena_destroy_impl(arena);
}

void* vj_arena_alloc(VjArena* arena, size_t size) {
    return vj::runtime::arena_alloc_impl(arena, size);
}

void vj_arena_reset(VjArena* arena) {
    vj::runtime::arena_reset_impl(arena);
}

const char* vj_intern_string(const char* str, size_t len) {
    return vj::runtime::intern_string_impl(str, len);
}

bool vj_is_interned(const char* str) {
    return vj::runtime::is_interned_impl(str);
}

size_t vj_intern_count(void) {
    return vj::runtime::intern_count_impl();
}

void vj_intern_clear(void) {
    vj::runtime::intern_clear_impl();
}

void vj_memory_get_stats(VjMemoryStats* stats) {
    vj::runtime::memory_get_stats_impl(stats);
}

void vj_memory_reset_stats(void) {
    vj::runtime::memory_reset_stats_impl();
}

void vj_memory_set_limit(size_t limit_bytes) {
    vj::runtime::memory_set_limit_impl(limit_bytes);
}

size_t vj_memory_get_limit(void) {
    return vj::runtime::memory_get_limit_impl();
}

size_t vj_memory_get_rss(void) {
    return vj::runtime::memory_get_rss_impl();
}

void vj_memory_check_limit(void) {
    vj::runtime::memory_check_limit_impl();
}
