#pragma once
/** @file mem_compact_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/mem_compact.hpp"
namespace vj::runtime {
VjForwardingTable* forwarding_create_impl(size_t initial_capacity);
void forwarding_destroy_impl(VjForwardingTable* table);
bool forwarding_add_impl(VjForwardingTable* table, void* old_addr, void* new_addr);
void* forwarding_lookup_impl(const VjForwardingTable* table, void* old_addr);
void forwarding_clear_impl(VjForwardingTable* table);
VjCompactConfig compactor_default_config_impl(void);
VjCompactor* compactor_create_impl(void);
VjCompactor* compactor_create_with_config_impl(const VjCompactConfig* config);
void compactor_destroy_impl(VjCompactor* compactor);
VjCompactConfig compactor_get_config_impl(const VjCompactor* compactor);
void compactor_set_config_impl(VjCompactor* compactor, const VjCompactConfig* config);
float compactor_fragmentation_impl(VjCompactor* compactor, VjHeap* heap);
bool compactor_should_compact_impl(VjCompactor* compactor, VjHeap* heap);
void* compactor_get_destination_impl(VjCompactor* compactor, void* object, size_t size);
void* compactor_relocate_impl(VjCompactor* compactor, void* object, size_t size);
void compactor_forward_impl(VjCompactor* compactor, void* old_addr, void* new_addr);
void* compactor_resolve_impl(VjCompactor* compactor, void* addr);
void compactor_update_pointer_impl(VjCompactor* compactor, void** ptr_loc);
void compactor_add_region_impl(VjCompactor* compactor, VjMemRegion* region);
void compactor_remove_region_impl(VjCompactor* compactor, VjMemRegion* region);
size_t compactor_compact_region_impl(VjCompactor* compactor, VjMemRegion* region);
bool compactor_compact_incremental_impl(VjCompactor* compactor, VjHeap* heap);
bool compactor_compact_full_impl(VjCompactor* compactor, VjHeap* heap);
bool compactor_compact_emergency_impl(VjCompactor* compactor, VjHeap* heap, size_t needed_bytes);
void compactor_abort_impl(VjCompactor* compactor);
bool compactor_is_compacting_impl(const VjCompactor* compactor);
const VjCompactStats* compactor_get_stats_impl(const VjCompactor* compactor);
void compactor_reset_stats_impl(VjCompactor* compactor);
void compactor_print_stats_impl(const VjCompactor* compactor);
bool compactor_verify_impl(const VjCompactor* compactor);
void compactor_dump_impl(const VjCompactor* compactor);
}  // namespace vj::runtime
