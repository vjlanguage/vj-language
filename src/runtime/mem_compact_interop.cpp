/**
 * @file mem_compact_interop.cpp
 * @brief C ABI bridge for the C++20 memory compaction implementation.
 */
#include "vj/runtime/mem_compact_impl.hpp"

#include "vj/mem_compact.hpp"

VjForwardingTable* vj_forwarding_create(size_t initial_capacity) {
    return vj::runtime::forwarding_create_impl(initial_capacity);
}

void vj_forwarding_destroy(VjForwardingTable* table) {
    vj::runtime::forwarding_destroy_impl(table);
}

bool vj_forwarding_add(VjForwardingTable* table, void* old_addr, void* new_addr) {
    return vj::runtime::forwarding_add_impl(table, old_addr, new_addr);
}

void* vj_forwarding_lookup(const VjForwardingTable* table, void* old_addr) {
    return vj::runtime::forwarding_lookup_impl(table, old_addr);
}

void vj_forwarding_clear(VjForwardingTable* table) {
    vj::runtime::forwarding_clear_impl(table);
}

VjCompactConfig vj_compactor_default_config(void) {
    return vj::runtime::compactor_default_config_impl();
}

VjCompactor* vj_compactor_create(void) {
    return vj::runtime::compactor_create_impl();
}

VjCompactor* vj_compactor_create_with_config(const VjCompactConfig* config) {
    return vj::runtime::compactor_create_with_config_impl(config);
}

void vj_compactor_destroy(VjCompactor* compactor) {
    vj::runtime::compactor_destroy_impl(compactor);
}

VjCompactConfig vj_compactor_get_config(const VjCompactor* compactor) {
    return vj::runtime::compactor_get_config_impl(compactor);
}

void vj_compactor_set_config(VjCompactor* compactor, const VjCompactConfig* config) {
    vj::runtime::compactor_set_config_impl(compactor, config);
}

float vj_compactor_fragmentation(VjCompactor* compactor, VjHeap* heap) {
    return vj::runtime::compactor_fragmentation_impl(compactor, heap);
}

bool vj_compactor_should_compact(VjCompactor* compactor, VjHeap* heap) {
    return vj::runtime::compactor_should_compact_impl(compactor, heap);
}

void* vj_compactor_get_destination(VjCompactor* compactor, void* object, size_t size) {
    return vj::runtime::compactor_get_destination_impl(compactor, object, size);
}

void* vj_compactor_relocate(VjCompactor* compactor, void* object, size_t size) {
    return vj::runtime::compactor_relocate_impl(compactor, object, size);
}

void vj_compactor_forward(VjCompactor* compactor, void* old_addr, void* new_addr) {
    vj::runtime::compactor_forward_impl(compactor, old_addr, new_addr);
}

void* vj_compactor_resolve(VjCompactor* compactor, void* addr) {
    return vj::runtime::compactor_resolve_impl(compactor, addr);
}

void vj_compactor_update_pointer(VjCompactor* compactor, void** ptr_loc) {
    vj::runtime::compactor_update_pointer_impl(compactor, ptr_loc);
}

void vj_compactor_add_region(VjCompactor* compactor, VjMemRegion* region) {
    vj::runtime::compactor_add_region_impl(compactor, region);
}

void vj_compactor_remove_region(VjCompactor* compactor, VjMemRegion* region) {
    vj::runtime::compactor_remove_region_impl(compactor, region);
}

size_t vj_compactor_compact_region(VjCompactor* compactor, VjMemRegion* region) {
    return vj::runtime::compactor_compact_region_impl(compactor, region);
}

bool vj_compactor_compact_incremental(VjCompactor* compactor, VjHeap* heap) {
    return vj::runtime::compactor_compact_incremental_impl(compactor, heap);
}

bool vj_compactor_compact_full(VjCompactor* compactor, VjHeap* heap) {
    return vj::runtime::compactor_compact_full_impl(compactor, heap);
}

bool vj_compactor_compact_emergency(VjCompactor* compactor, VjHeap* heap, size_t needed_bytes) {
    return vj::runtime::compactor_compact_emergency_impl(compactor, heap, needed_bytes);
}

void vj_compactor_abort(VjCompactor* compactor) {
    vj::runtime::compactor_abort_impl(compactor);
}

bool vj_compactor_is_compacting(const VjCompactor* compactor) {
    return vj::runtime::compactor_is_compacting_impl(compactor);
}

const VjCompactStats* vj_compactor_get_stats(const VjCompactor* compactor) {
    return vj::runtime::compactor_get_stats_impl(compactor);
}

void vj_compactor_reset_stats(VjCompactor* compactor) {
    vj::runtime::compactor_reset_stats_impl(compactor);
}

void vj_compactor_print_stats(const VjCompactor* compactor) {
    vj::runtime::compactor_print_stats_impl(compactor);
}

bool vj_compactor_verify(const VjCompactor* compactor) {
    return vj::runtime::compactor_verify_impl(compactor);
}

void vj_compactor_dump(const VjCompactor* compactor) {
    vj::runtime::compactor_dump_impl(compactor);
}
