#include "vj/utils/arena.hpp"
#include "vj_alloc.hpp"
#include <assert.h>
#include <cstddef>
#include <cstdint>

namespace {

constexpr size_t ARENA_DEFAULT_BLOCK_SIZE = size_t{64} * 1024;  // 64 KB
constexpr size_t ARENA_ALIGNMENT = 8;

// NOLINTNEXTLINE(misc-include-cleaner) -- ArenaBlock is declared by the C ABI header.
ArenaBlock* create_block(size_t size) {
    ArenaBlock* block = static_cast<ArenaBlock*>(vj_heap_alloc(sizeof(ArenaBlock)));
    if (!block) {
        return nullptr;
    }

    block->memory = vj_heap_aligned_alloc(alignof(std::max_align_t), size);
    if (!block->memory) {
        vj_heap_free(block);
        return nullptr;
    }

    block->size = size;
    block->used = 0;
    block->next = nullptr;

    return block;
}

}  // anonymous namespace

namespace vj::utils {

// NOLINTNEXTLINE(misc-include-cleaner) -- Arena is declared by the C ABI header.
bool arena_init_impl(Arena* arena, size_t block_size) {
    if (!arena) {
        return false;
    }

    if (block_size == 0) {
        block_size = ARENA_DEFAULT_BLOCK_SIZE;
    }

    arena->current = create_block(block_size);
    if (!arena->current) {
        return false;
    }

    arena->block_size = block_size;
    return true;
}

void arena_destroy_contents_impl(Arena* arena) {
    if (!arena) {
        return;
    }

    ArenaBlock* block = arena->current;
    while (block) {
        ArenaBlock* next = block->next;
        vj_heap_aligned_free(block->memory);
        vj_heap_free(block);
        block = next;
    }

    arena->current = nullptr;
}

Arena* arena_create_impl(size_t block_size) {
    if (block_size == 0) {
        block_size = ARENA_DEFAULT_BLOCK_SIZE;
    }

    Arena* arena = static_cast<Arena*>(vj_heap_alloc(sizeof(Arena)));
    if (!arena) {
        return nullptr;
    }

    arena->current = create_block(block_size);
    if (!arena->current) {
        vj_heap_free(arena);
        return nullptr;
    }

    arena->block_size = block_size;

    return arena;
}

void arena_destroy_impl(Arena* arena) {
    if (!arena) {
        return;
    }

    ArenaBlock* block = arena->current;
    while (block) {
        ArenaBlock* next = block->next;
        vj_heap_aligned_free(block->memory);
        vj_heap_free(block);
        block = next;
    }

    vj_heap_free(arena);
}

void* arena_alloc_impl(Arena* arena, size_t size) {
    return arena_alloc_aligned_impl(arena, size, ARENA_ALIGNMENT);
}

void* arena_alloc_aligned_impl(Arena* arena, size_t size, size_t alignment) {
    assert(arena != nullptr);
    assert(size > 0);
    assert((alignment & (alignment - 1)) == 0);  // Power of 2

    ArenaBlock* block = arena->current;

    // Align the absolute address: the block base only guarantees max_align_t.
    std::uintptr_t const base = reinterpret_cast<std::uintptr_t>(block->memory);
    std::uintptr_t const current = base + block->used;
    std::uintptr_t const aligned = (current + alignment - 1) & ~(alignment - 1);
    size_t aligned_used = static_cast<size_t>(aligned - base);
    size_t const required = aligned_used + size;

    // Check if current block has enough space
    if (required > block->size) {
        // Need a new block
        size_t new_block_size = arena->block_size;
        if (size > static_cast<size_t>(-1) - (alignment - 1)) return nullptr;
        if (size + alignment - 1 > new_block_size) {
            new_block_size = size + alignment - 1;  // Ensure it fits
        }

        ArenaBlock* new_block = create_block(new_block_size);
        if (!new_block) {
            return nullptr;
        }

        // Insert at the beginning (most recently allocated)
        new_block->next = arena->current;
        arena->current = new_block;

        block = new_block;
        const std::uintptr_t new_base = reinterpret_cast<std::uintptr_t>(block->memory);
        const std::uintptr_t new_aligned = (new_base + alignment - 1) & ~(alignment - 1);
        aligned_used = static_cast<size_t>(new_aligned - new_base);
    }

    void* ptr = static_cast<char*>(block->memory) + aligned_used;
    block->used = aligned_used + size;

    return ptr;
}

void arena_reset_impl(Arena* arena) {
    if (!arena) {
        return;
    }

    ArenaBlock* block = arena->current;
    while (block) {
        block->used = 0;
        block = block->next;
    }
}

size_t arena_total_allocated_impl(const Arena* arena) {
    if (!arena) {
        return 0;
    }

    size_t total = 0;
    ArenaBlock const* block = arena->current;

    while (block) {
        total += block->size;
        block = block->next;
    }

    return total;
}

size_t arena_total_used_impl(const Arena* arena) {
    if (!arena) {
        return 0;
    }

    size_t total = 0;
    ArenaBlock const* block = arena->current;

    while (block) {
        total += block->used;
        block = block->next;
    }

    return total;
}

}  // namespace vj::utils
