#pragma once
/** @file memory_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/memory.hpp"
namespace vj::runtime {
VjAllocator* allocator_default_impl(void);
void allocator_set_global_impl(VjAllocator* allocator);
VjAllocator* allocator_get_global_impl(void);
void* alloc_impl(size_t size);
void* calloc_impl(size_t count, size_t size);
void* realloc_impl(void* ptr, size_t old_size, size_t new_size);
void free_impl(void* ptr, size_t size);
VjMemoryPool* pool_create_impl(size_t block_size, size_t initial_blocks);
void pool_destroy_impl(VjMemoryPool* pool);
void* pool_alloc_impl(VjMemoryPool* pool);
void pool_free_impl(VjMemoryPool* pool, void* ptr);
VjArena* arena_create_impl(size_t initial_size);
void arena_destroy_impl(VjArena* arena);
void* arena_alloc_impl(VjArena* arena, size_t size);
void arena_reset_impl(VjArena* arena);
const char* intern_string_impl(const char* str, size_t len);
bool is_interned_impl(const char* str);
size_t intern_count_impl(void);
void intern_clear_impl(void);
void memory_get_stats_impl(VjMemoryStats* stats);
void memory_reset_stats_impl(void);
void memory_set_limit_impl(size_t limit_bytes);
size_t memory_get_limit_impl(void);
size_t memory_get_rss_impl(void);
void memory_check_limit_impl(void);
}  // namespace vj::runtime
