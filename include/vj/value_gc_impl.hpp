#pragma once

#include "vj/value.hpp"

struct VjVM;

namespace vj::vm {

constexpr size_t k_vj_gc_heap_object_type_count = VJ_OBJ_CANCELLATION_TOKEN + 1;

struct VjGCHeapStats {
    size_t page_count;
    size_t reserved_bytes;
    size_t used_page_bytes;
    size_t live_objects;
    size_t live_object_bytes;
    size_t live_objects_by_type[k_vj_gc_heap_object_type_count];
    size_t live_bytes_by_type[k_vj_gc_heap_object_type_count];
    uint64_t page_acquisitions;
    uint64_t bump_allocations;
    uint64_t direct_allocations;
    uint64_t hash_registrations;
    uint64_t sweep_objects_examined_total;
    uint64_t sweep_objects_reclaimed_total;
    uint64_t sweep_bytes_reclaimed_total;
    uint64_t last_sweep_objects_examined;
    uint64_t last_sweep_objects_reclaimed;
    uint64_t last_sweep_bytes_reclaimed;
};

void* vj_gc_heap_create_impl(VjVM* owner);
void vj_gc_heap_destroy_impl(void* heap);
bool vj_gc_heap_stats_impl(const VjVM* owner, VjGCHeapStats* stats);
// Reads live managed-value bytes and object count from the requested VM heap.
// This is independent of thread-local current-VM state and is owner-thread only.
bool vj_gc_heap_live_stats_impl(const VjVM* owner, size_t* bytes, size_t* objects);
// Snapshot live managed objects across active VM heaps and the null-owner heap.
// This is diagnostic state; the result is best effort across concurrent heaps.
bool vj_gc_heap_process_live_object_count_impl(size_t* objects);
// Returns true only when the requested VM has its own valid GC heap. Its
// private object list contains only objects registered to that owner.
bool vj_gc_heap_matches_owner_impl(const VjVM* owner);
// Validate and detach unreachable owner nodes under one registry lock, then
// release their storage outside that lock. The VM must be on its owner thread.
void vj_gc_sweep_unmarked_impl(VjVM* owner);
void vj_gc_register_allocated_object_impl(VjObj* obj, size_t size);
bool vj_gc_is_registered_object_impl(const VjObj* obj, VjObjType expected_type);
bool vj_gc_is_registered_object_any_impl(const VjObj* obj);
bool vj_gc_object_owned_by_impl(const VjObj* obj, const VjVM* owner);
void vj_gc_free_objects_owned_by_impl(const VjVM* owner);

} // namespace vj::vm
