#pragma once
/**
 * @file arena_lifetime.hpp
 * @brief Explicit arena vs heap vs GC lifetime boundaries for B2 utilities.
 *
 * Utility code uses three non-interchangeable memory domains:
 *
 * 1. **Arena bump** (`arena_alloc*`) — compiler-phase scratch storage. Pointers
 *    are borrowed until `arena_reset` or `arena_destroy`.
 * 2. **Utility heap** (`vj_heap_*`) — backing blocks for arenas, vectors,
 *    buffers, and other utility containers. Released only through the owning
 *    container or `vj_heap_free`.
 * 3. **Runtime / GC** (`vj/memory.hpp`, `gc.h`) — VM and runtime objects. Utility
 *    modules must not allocate GC-managed objects or store arena slices inside
 *    GC headers during B2.
 *
 * @namespace vj::utils::lifetime
 * @see ownership.hpp
 * @see arena_guard.hpp
 */

namespace vj::utils::lifetime {

/** Non-interchangeable allocation domains visible to utility code. */
enum class MemoryDomain : unsigned char {
    /** Bump slices from `include/vj/arena.hpp`; never individually freed. */
    ArenaBump,
    /** Raw heap blocks from `src/utils/vj_alloc.hpp`. */
    UtilityHeap,
    /** Tracked runtime allocations from `include/vj/memory.hpp` (B3+). */
    RuntimeTracked,
    /** GC-managed VM objects from `include/vj/gc.hpp` (B3+). */
    GcManaged,
};

/** Invalidation events that end arena-bump pointer lifetimes. */
enum class ArenaInvalidation : unsigned char {
    Reset,
    Destroy,
};

struct ArenaLifetimeRules {
    static constexpr MemoryDomain allocation_domain = MemoryDomain::ArenaBump;
    static constexpr MemoryDomain backing_block_domain = MemoryDomain::UtilityHeap;

    /** Arena block memory is acquired/released exclusively via `vj_heap_*`. */
    static constexpr bool backing_uses_utility_heap = true;
    /** Individual bump slices must never be passed to `vj_heap_free` or GC APIs. */
    static constexpr bool bump_slices_are_individually_freed = false;
};

struct UtilityGcBoundary {
    /** Utility containers store non-owning `void*` or copied bytes, not `GCObject*`. */
    static constexpr bool utility_allocates_gc_objects = false;
    /** GC must not take ownership of arena bump slices without a deep copy. */
    static constexpr bool gc_adopts_arena_slices = false;
    /** Promoting utility memory into GC ownership requires an explicit B3 bridge. */
    static constexpr bool promotion_requires_runtime_bridge = true;
};

static_assert(ArenaLifetimeRules::allocation_domain == MemoryDomain::ArenaBump);
static_assert(ArenaLifetimeRules::backing_block_domain == MemoryDomain::UtilityHeap);
static_assert(ArenaLifetimeRules::bump_slices_are_individually_freed == false);
static_assert(UtilityGcBoundary::utility_allocates_gc_objects == false);
static_assert(UtilityGcBoundary::gc_adopts_arena_slices == false);

}  // namespace vj::utils::lifetime
