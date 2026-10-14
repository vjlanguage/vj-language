#pragma once
/**
 * @file ownership.hpp
 * @brief Utility container ownership contract for the B2 C++20 migration.
 *
 * These policies describe how `Buffer`, `Vector`, `HashTable`, and `Arena`
 * handles and the views they expose must be treated by project-owned C++ code.
 * The public C entry points in `include/vj/{buffer,vector,hashtable,arena}.h`
 * remain the compatibility surface until B2-ABI-01 removes them.
 *
 * @namespace vj::utils::ownership
 */

#include "vj/utils/arena_lifetime.hpp"

namespace vj::utils::ownership {

/** Who destroys a utility container returned from `*_create`. */
enum class ContainerHandle : unsigned char {
    /** `*_destroy` is mandatory and is the sole public destruction path. */
    CallerOwned,
};

/** Lifetime of pointers or views returned from utility APIs. */
enum class StorageView : unsigned char {
    /** Valid only while the owning container remains alive and un-reset. */
    Borrowed,
    /** Heap block transferred to the caller; release with `vj_heap_free`. */
    CallerTransferred,
};

struct BufferOwnership {
    static constexpr ContainerHandle handle = ContainerHandle::CallerOwned;
    static constexpr StorageView cstr_view = StorageView::Borrowed;
    static constexpr StorageView to_string_result = StorageView::CallerTransferred;
};

struct VectorOwnership {
    static constexpr ContainerHandle handle = ContainerHandle::CallerOwned;
    /** `void*` elements are non-owning; the vector never frees pointees. */
    static constexpr StorageView elements = StorageView::Borrowed;
};

struct HashTableOwnership {
    static constexpr ContainerHandle handle = ContainerHandle::CallerOwned;
    /** Keys are copied into table storage; original C strings stay caller-owned. */
    static constexpr StorageView key_argument = StorageView::Borrowed;
    /** Values are non-owning; the table never frees pointees. */
    static constexpr StorageView values = StorageView::Borrowed;
};

struct ArenaOwnership {
    static constexpr ContainerHandle handle = ContainerHandle::CallerOwned;
    /** Bump allocations are invalidated by `arena_reset` or `arena_destroy`. */
    static constexpr StorageView allocations = StorageView::Borrowed;
    /** Arena block memory uses the utility heap (`vj_heap_*`), not GC. */
    static constexpr lifetime::MemoryDomain backing_domain = lifetime::MemoryDomain::UtilityHeap;
    static constexpr lifetime::MemoryDomain bump_domain = lifetime::MemoryDomain::ArenaBump;
};

}  // namespace vj::utils::ownership
