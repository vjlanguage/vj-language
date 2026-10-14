#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "vj/allocator.hpp"
namespace vj::runtime {
FastAllocator* fast_alloc_create_impl(void);
void fast_alloc_destroy_impl(FastAllocator* alloc);
void fast_alloc_reset_impl(FastAllocator* alloc);
void* fast_alloc_impl(FastAllocator* alloc, size_t size);
void* fast_alloc_zero_impl(FastAllocator* alloc, size_t size);
void* fast_alloc_aligned_impl(FastAllocator* alloc, size_t size, size_t alignment);
void fast_free_impl(FastAllocator* alloc, void* ptr, size_t size);
void* fast_realloc_impl(FastAllocator* alloc, void* ptr, size_t old_size, size_t new_size);
bool tlab_refill_impl(FastAllocator* alloc, size_t min_size);
void tlab_get_stats_impl(const TLAB* tlab, size_t* used, size_t* available);
ObjectPool* pool_create_impl(const PoolConfig* config);
void pool_destroy_impl(ObjectPool* pool);
void* pool_alloc_impl(ObjectPool* pool);
void pool_free_impl(ObjectPool* pool, void* ptr);
void pool_get_stats_impl(const ObjectPool* pool, size_t* available, size_t* total, size_t* allocs, size_t* frees);
void* fast_alloc_call_frame_impl(FastAllocator* alloc, size_t size);
void fast_free_call_frame_impl(FastAllocator* alloc, void* frame);
void* fast_alloc_upvalue_impl(FastAllocator* alloc, size_t size);
void fast_free_upvalue_impl(FastAllocator* alloc, void* upvalue);
void* fast_alloc_closure_impl(FastAllocator* alloc, size_t size);
void fast_free_closure_impl(FastAllocator* alloc, void* closure);
SizeClass fast_alloc_size_class_impl(size_t size);
size_t fast_alloc_class_size_impl(SizeClass size_class);
size_t fast_alloc_round_size_impl(size_t size);
AllocatorStats fast_alloc_get_stats_impl(const FastAllocator* alloc);
void fast_alloc_print_stats_impl(const FastAllocator* alloc);
void fast_alloc_dump_impl(const FastAllocator* alloc);
bool fast_alloc_verify_impl(const FastAllocator* alloc);
}  // namespace vj::runtime
