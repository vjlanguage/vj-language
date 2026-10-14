// Stage 9 ownership warning: this is a non-canonical C ABI bridge. Check the
// VJ Language C++ source-layer root cause in src/utils/arena.cpp and arena.hpp first;
// only edit this file when the exported bridge contract itself is broken.
// Compatibility-maintained only: keep this bridge synchronized with the
// canonical owner when ABI forwarding changes, but do not land primary
// behavior fixes here.

#include "vj/utils/arena.hpp"
#include "vj/arena.hpp"
#include <cstddef>

bool arena_init(Arena* arena, size_t block_size) {
    return vj::utils::arena_init_impl(arena, block_size);
}

void arena_destroy_contents(Arena* arena) {
    vj::utils::arena_destroy_contents_impl(arena);
}

Arena* arena_create(size_t block_size) {
    return vj::utils::arena_create_impl(block_size);
}

void arena_destroy(Arena* arena) {
    vj::utils::arena_destroy_impl(arena);
}

void* arena_alloc(Arena* arena, size_t size) {
    return vj::utils::arena_alloc_impl(arena, size);
}

void* arena_alloc_aligned(Arena* arena, size_t size, size_t alignment) {
    return vj::utils::arena_alloc_aligned_impl(arena, size, alignment);
}

void arena_reset(Arena* arena) {
    vj::utils::arena_reset_impl(arena);
}

size_t arena_total_allocated(const Arena* arena) {
    return vj::utils::arena_total_allocated_impl(arena);
}

size_t arena_total_used(const Arena* arena) {
    return vj::utils::arena_total_used_impl(arena);
}
