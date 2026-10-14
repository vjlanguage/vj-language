#pragma once
/**
 * @file arena.hpp
 * @brief C++20 arena allocator implementation hooks.
 *
 * Declarations for `src/utils/arena.cpp` and `arena_interop.cpp`. The public C
 * API remains `include/vj/arena.hpp`; these functions are not called directly from
 * user code.
 *
 * @namespace vj::utils
 * @see arena_interop.cpp
 */

#include "vj/arena.hpp"

namespace vj::utils {

bool arena_init_impl(Arena* arena, size_t block_size);
void arena_destroy_contents_impl(Arena* arena);
Arena* arena_create_impl(size_t block_size);
void arena_destroy_impl(Arena* arena);
void* arena_alloc_impl(Arena* arena, size_t size);
void* arena_alloc_aligned_impl(Arena* arena, size_t size, size_t alignment);
void arena_reset_impl(Arena* arena);
size_t arena_total_allocated_impl(const Arena* arena);
size_t arena_total_used_impl(const Arena* arena);

}  // namespace vj::utils
