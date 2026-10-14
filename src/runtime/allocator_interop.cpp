/**
 * @file allocator_interop.cpp
 */
#include "vj/runtime/allocator_impl.hpp"
#include "vj/allocator.hpp"
FastAllocator* fast_alloc_create(void) {
    return vj::runtime::fast_alloc_create_impl();
}

void fast_alloc_destroy(FastAllocator* alloc) {
    vj::runtime::fast_alloc_destroy_impl(alloc);
}

void fast_alloc_reset(FastAllocator* alloc) {
    vj::runtime::fast_alloc_reset_impl(alloc);
}

void* fast_alloc(FastAllocator* alloc, size_t size) {
    return vj::runtime::fast_alloc_impl(alloc, size);
}

void* fast_alloc_zero(FastAllocator* alloc, size_t size) {
    return vj::runtime::fast_alloc_zero_impl(alloc, size);
}

void* fast_alloc_aligned(FastAllocator* alloc, size_t size, size_t alignment) {
    return vj::runtime::fast_alloc_aligned_impl(alloc, size, alignment);
}

void fast_free(FastAllocator* alloc, void* ptr, size_t size) {
    vj::runtime::fast_free_impl(alloc, ptr, size);
}

void* fast_realloc(FastAllocator* alloc, void* ptr, size_t old_size, size_t new_size) {
    return vj::runtime::fast_realloc_impl(alloc, ptr, old_size, new_size);
}

bool tlab_refill(FastAllocator* alloc, size_t min_size) {
    return vj::runtime::tlab_refill_impl(alloc, min_size);
}

void tlab_get_stats(const TLAB* tlab, size_t* used, size_t* available) {
    vj::runtime::tlab_get_stats_impl(tlab, used, available);
}

ObjectPool* pool_create(const PoolConfig* config) {
    return vj::runtime::pool_create_impl(config);
}

void pool_destroy(ObjectPool* pool) {
    vj::runtime::pool_destroy_impl(pool);
}

void* pool_alloc(ObjectPool* pool) {
    return vj::runtime::pool_alloc_impl(pool);
}

void pool_free(ObjectPool* pool, void* ptr) {
    vj::runtime::pool_free_impl(pool, ptr);
}

void pool_get_stats(const ObjectPool* pool, size_t* available, size_t* total, size_t* allocs, size_t* frees) {
    vj::runtime::pool_get_stats_impl(pool, available, total, allocs, frees);
}

void* fast_alloc_call_frame(FastAllocator* alloc, size_t size) {
    return vj::runtime::fast_alloc_call_frame_impl(alloc, size);
}

void fast_free_call_frame(FastAllocator* alloc, void* frame) {
    vj::runtime::fast_free_call_frame_impl(alloc, frame);
}

void* fast_alloc_upvalue(FastAllocator* alloc, size_t size) {
    return vj::runtime::fast_alloc_upvalue_impl(alloc, size);
}

void fast_free_upvalue(FastAllocator* alloc, void* upvalue) {
    vj::runtime::fast_free_upvalue_impl(alloc, upvalue);
}

void* fast_alloc_closure(FastAllocator* alloc, size_t size) {
    return vj::runtime::fast_alloc_closure_impl(alloc, size);
}

void fast_free_closure(FastAllocator* alloc, void* closure) {
    vj::runtime::fast_free_closure_impl(alloc, closure);
}

SizeClass fast_alloc_size_class(size_t size) {
    return vj::runtime::fast_alloc_size_class_impl(size);
}

size_t fast_alloc_class_size(SizeClass size_class) {
    return vj::runtime::fast_alloc_class_size_impl(size_class);
}

size_t fast_alloc_round_size(size_t size) {
    return vj::runtime::fast_alloc_round_size_impl(size);
}

AllocatorStats fast_alloc_get_stats(const FastAllocator* alloc) {
    return vj::runtime::fast_alloc_get_stats_impl(alloc);
}

void fast_alloc_print_stats(const FastAllocator* alloc) {
    vj::runtime::fast_alloc_print_stats_impl(alloc);
}

void fast_alloc_dump(const FastAllocator* alloc) {
    vj::runtime::fast_alloc_dump_impl(alloc);
}

bool fast_alloc_verify(const FastAllocator* alloc) {
    return vj::runtime::fast_alloc_verify_impl(alloc);
}
