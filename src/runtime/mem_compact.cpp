/**
 * @file mem_compact.cpp
 * @brief Memory Compaction Implementation
 */

#include "vj/runtime/mem_compact_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/mem_compact.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cassert>


#ifdef _WIN32
#include <windows.h>
#else
#include <sys/time.h>
#endif
namespace vj::runtime::detail {

// ============================================================================
// Internal Structures
// ============================================================================

/**
 * Compaction state for incremental compaction.
 */
struct CompactState {
    VjMemRegion* current_region;  // Region being compacted
    void* scan_ptr;               // Current scan position
    void* compact_ptr;            // Current compaction destination
    size_t objects_moved;         // Objects moved this cycle
    size_t bytes_moved;           // Bytes moved this cycle
    bool in_progress;             // Incremental compaction active
};

/**
 * Memory compactor structure.
 */
struct CompactorState {
    VjCompactConfig config;       // Configuration
    VjCompactStats stats;         // Statistics
    CompactState state;         // Incremental compaction state
    
    VjForwardingTable* forwarding; // Forwarding pointers
    VjMemRegion* regions;         // List of memory regions
    size_t region_count;          // Number of regions
    
    bool is_compacting;           // Currently compacting
    uint64_t compact_start_time;  // Compaction start timestamp
};

// Forward declarations for internal cross-calls
CompactorState* compactor_create_with_config_state(const VjCompactConfig* config);
void compactor_forward_state(CompactorState* compactor, void* old_addr, void* new_addr);
float compactor_fragmentation_state(CompactorState* compactor, VjHeap* heap);
size_t compactor_compact_region_state(CompactorState* compactor, VjMemRegion* region);
bool compactor_compact_full_state(CompactorState* compactor, VjHeap* heap);
void* forwarding_lookup_state(const VjForwardingTable* table, void* old_addr);
bool forwarding_add_state(VjForwardingTable* table, void* old_addr, void* new_addr);
void forwarding_clear_state(VjForwardingTable* table);
void* compactor_resolve_state(CompactorState* compactor, void* addr);
VjForwardingTable* forwarding_create_state(size_t initial_capacity);
void forwarding_destroy_state(VjForwardingTable* table);
VjCompactConfig compactor_default_config_state(void);

// ============================================================================
// Timing Utilities
// ============================================================================

static uint64_t get_time_us(void) // NOLINT(misc-use-anonymous-namespace)
{
#ifdef _WIN32
    LARGE_INTEGER freq, count;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&count);
    return (uint64_t)(count.QuadPart * 1000000 / freq.QuadPart);
#else
    // timeval is the platform time-value type used by this legacy API.
    // NOLINTNEXTLINE(misc-include-cleaner)
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return ((uint64_t)tv.tv_sec * 1000000) + (uint64_t)tv.tv_usec;
#endif
}

// ============================================================================
// Forwarding Table
// ============================================================================

VjForwardingTable* forwarding_create_state(size_t initial_capacity) {
    VjForwardingTable* table = static_cast<VjForwardingTable*>(vj_heap_calloc(1, sizeof(VjForwardingTable)));
    if (!table) return nullptr;
    
    if (initial_capacity > 0) {
        table->entries = static_cast<decltype(table->entries)>(vj_heap_calloc(initial_capacity, sizeof(VjForwardingPtr)));
        if (!table->entries) {
            vj_heap_free(table);
            return nullptr;
        }
        table->capacity = initial_capacity;
    }
    
    return table;
}

void forwarding_destroy_state(VjForwardingTable* table) {
    if (!table) return;
    vj_heap_free(table->entries);
    vj_heap_free(table);
}

static bool forwarding_grow(VjForwardingTable* table) // NOLINT(misc-use-anonymous-namespace)
{
    size_t const new_capacity = table->capacity == 0 ? 64 : table->capacity * 2;
    VjForwardingPtr* new_entries = static_cast<VjForwardingPtr*>(vj_heap_realloc(table->entries, 
                                            new_capacity * sizeof(VjForwardingPtr)));
    if (!new_entries) return false;
    
    table->entries = new_entries;
    table->capacity = new_capacity;
    return true;
}

bool forwarding_add_state(VjForwardingTable* table, void* old_addr, void* new_addr) {
    if (table->count >= table->capacity) {
        if (!forwarding_grow(table)) return false;
    }
    
    table->entries[table->count].old_address = old_addr;
    table->entries[table->count].new_address = new_addr;
    table->count++;
    return true;
}

void* forwarding_lookup_state(const VjForwardingTable* table, void* old_addr) {
    // Linear search - could be optimized with hash table for large tables
    for (size_t i = 0; i < table->count; i++) {
        if (table->entries[i].old_address == old_addr) {
            return table->entries[i].new_address;
        }
    }
    return nullptr;
}

void forwarding_clear_state(VjForwardingTable* table) {
    table->count = 0;
}

// ============================================================================
// Compactor Lifecycle
// ============================================================================

VjCompactConfig compactor_default_config_state(void) {
    return VjCompactConfig{
        .mode = VjCompactMode::VJ_COMPACT_INCREMENTAL,
        .strategy = VjCompactStrategy::VJ_COMPACT_STRATEGY_SLIDING,
        .fragmentation_threshold = VJ_COMPACT_DEFAULT_THRESHOLD,
        .min_free_space = VJ_COMPACT_DEFAULT_MIN_FREE,
        .incremental_batch = VJ_COMPACT_DEFAULT_BATCH,
        .enable_parallel = false,
        .update_remembered_set = true
    };
}

CompactorState* compactor_create_state(void) {
    VjCompactConfig const config = compactor_default_config_state();
    return compactor_create_with_config_state(&config);
}

CompactorState* compactor_create_with_config_state(const VjCompactConfig* config) {
    CompactorState* compactor = static_cast<CompactorState*>(vj_heap_calloc(1, sizeof(CompactorState)));
    if (!compactor) return nullptr;
    
    compactor->config = *config;
    
    compactor->forwarding = forwarding_create_state(1024);
    if (!compactor->forwarding) {
        vj_heap_free(compactor);
        return nullptr;
    }
    
    return compactor;
}

void compactor_destroy_state(CompactorState* compactor) {
    if (!compactor) return;
    
    forwarding_destroy_state(compactor->forwarding);
    vj_heap_free(compactor);
}

VjCompactConfig compactor_get_config_state(const CompactorState* compactor) {
    return compactor->config;
}

void compactor_set_config_state(CompactorState* compactor, const VjCompactConfig* config) {
    compactor->config = *config;
}

// ============================================================================
// Fragmentation Analysis
// ============================================================================

float compactor_fragmentation_state(CompactorState* compactor, VjHeap* heap) {
    (void)heap;  // Would analyze actual heap in full implementation

    if (!compactor->regions) {
        return 0.0F;
    }

    size_t total_capacity = 0;
    size_t total_gaps = 0;

    for (VjMemRegion const* region = compactor->regions; region; region = region->next) {
        total_capacity += region->capacity;
        // Estimate gaps (simplistic - real implementation would scan objects)
        if (region->used < region->capacity) {
            // Calculate expected contiguous usage vs actual
            size_t const expected_free_ptr = (size_t)region->start + region->used;
            size_t const actual_free_ptr = (size_t)region->free_ptr;

            if (actual_free_ptr > expected_free_ptr) {
                total_gaps += actual_free_ptr - expected_free_ptr;
            }
        }
    }

    if (total_capacity == 0) {
        return 0.0F;
    }

    // Fragmentation = (gaps / total_capacity)
    return (float)total_gaps / (float)total_capacity;
}

bool compactor_should_compact_state(CompactorState* compactor, VjHeap* heap) {
    if (compactor->config.mode == VjCompactMode::VJ_COMPACT_NONE) return false;

    float const frag = compactor_fragmentation_state(compactor, heap);
    if (frag >= compactor->config.fragmentation_threshold) {
        return true;
    }
    
    // Also check minimum free space
    size_t total_free = 0;
    for (VjMemRegion const* region = compactor->regions; region; region = region->next) {
        total_free += region->capacity - region->used;
    }

    return total_free < compactor->config.min_free_space;
}

// ============================================================================
// Object Relocation
// ============================================================================

void* compactor_get_destination_state(CompactorState* compactor, void* object, size_t size) {
    (void)size;
    
    // Check forwarding table first
    void* forwarded = forwarding_lookup_state(compactor->forwarding, object);
    if (forwarded) return forwarded;
    
    // Object hasn't been assigned a destination yet
    return nullptr;
}

void* compactor_relocate_state(CompactorState* compactor, void* object, size_t size) {
    if (!compactor->state.in_progress) return nullptr;

    VjMemRegion const* region = compactor->state.current_region;
    if (!region) return nullptr;
    
    void* dest = compactor->state.compact_ptr;
    
    // Check if destination has room
    if ((char*)dest + size > (char*)region->end) {
        return nullptr;  // No room in current region
    }
    
    // Copy object to new location
    memmove(dest, object, size);
    
    // Install forwarding pointer
    compactor_forward_state(compactor, object, dest);
    
    // Update compaction pointer
    compactor->state.compact_ptr = (char*)dest + size;
    compactor->state.objects_moved++;
    compactor->state.bytes_moved += size;
    
    // Update stats
    compactor->stats.objects_moved++;
    compactor->stats.bytes_moved += size;
    
    return dest;
}

void compactor_forward_state(CompactorState* compactor, void* old_addr, void* new_addr) {
    forwarding_add_state(compactor->forwarding, old_addr, new_addr);
}

void* compactor_resolve_state(CompactorState* compactor, void* addr) {
    void* forwarded = forwarding_lookup_state(compactor->forwarding, addr);
    return forwarded ? forwarded : addr;
}

void compactor_update_pointer_state(CompactorState* compactor, void** ptr_loc) {
    if (!ptr_loc || !*ptr_loc) return;
    
    void* resolved = compactor_resolve_state(compactor, *ptr_loc);
    if (resolved != *ptr_loc) {
        *ptr_loc = resolved;
        compactor->stats.pointers_updated++;
    }
}

// ============================================================================
// Region Management
// ============================================================================

void compactor_add_region_state(CompactorState* compactor, VjMemRegion* region) {
    region->next = compactor->regions;
    compactor->regions = region;
    compactor->region_count++;
}

void compactor_remove_region_state(CompactorState* compactor, VjMemRegion* region) {
    VjMemRegion** prev = &compactor->regions;
    for (VjMemRegion* r = compactor->regions; r; r = r->next) {
        if (r == region) {
            *prev = r->next;
            compactor->region_count--;
            return;
        }
        prev = &r->next;
    }
}

size_t compactor_compact_region_state([[maybe_unused]] CompactorState* compactor,
                                   VjMemRegion* region) {
    if (!region || region->used == 0) return 0;
    
    region->is_compacting = true;
    
    // For sliding compaction, we move objects towards the start of the region
    void const* scan = region->start;
    void const* dest = region->start;
    size_t bytes_freed = 0;
    
    // This is a simplified compaction that assumes we can identify object
    // boundaries. In a real implementation, this would use object headers
    // or a bitmap to find objects.
    
    // For now, we just reset the free pointer if there are gaps
    size_t const actual_used = (size_t)region->free_ptr - (size_t)region->start;
    if (actual_used > region->used) {
        bytes_freed = actual_used - region->used;
    }
    
    // Reset free pointer to match actual usage
    region->free_ptr = (char*)region->start + region->used;
    
    region->is_compacting = false;
    
    (void)scan;
    (void)dest;
    
    return bytes_freed;
}

// ============================================================================
// Compaction Operations
// ============================================================================

bool compactor_compact_incremental_state(CompactorState* compactor, VjHeap* heap) {
    (void)heap;
    
    if (!compactor->state.in_progress) {
        // Start new incremental compaction
        compactor->state.in_progress = true;
        compactor->state.current_region = compactor->regions;
        compactor->state.objects_moved = 0;
        compactor->state.bytes_moved = 0;
        compactor->compact_start_time = get_time_us();
        compactor->is_compacting = true;
        
        if (compactor->state.current_region) {
            compactor->state.scan_ptr = compactor->state.current_region->start;
            compactor->state.compact_ptr = compactor->state.current_region->start;
        }
        
        // Record fragmentation before
        compactor->stats.fragmentation_before = compactor_fragmentation_state(compactor, heap);
    }
    
    if (!compactor->state.current_region) {
        // No more regions to compact
        uint64_t const duration = get_time_us() - compactor->compact_start_time;
        compactor->stats.total_time_us += duration;
        compactor->stats.last_pause_us = duration;
        compactor->stats.max_pause_us = std::max(duration, compactor->stats.max_pause_us);
        compactor->stats.incremental_compactions++;
        compactor->stats.total_compactions++;
        compactor->stats.fragmentation_after = compactor_fragmentation_state(compactor, heap);
        
        compactor->state.in_progress = false;
        compactor->is_compacting = false;
        forwarding_clear_state(compactor->forwarding);
        return false;  // Done
    }
    
    // Compact current region (simplified - would iterate objects in real impl)
    VjMemRegion* region = compactor->state.current_region;
    size_t const freed = compactor_compact_region_state(compactor, region);

    // Calculate free space
    size_t const region_free = region->capacity - region->used;
    compactor->stats.free_space_after += region_free;
    (void)freed;
    
    // Move to next region
    compactor->state.current_region = region->next;
    if (compactor->state.current_region) {
        compactor->state.scan_ptr = compactor->state.current_region->start;
        compactor->state.compact_ptr = compactor->state.current_region->start;
    }
    
    return compactor->state.current_region != nullptr;  // More work?
}

bool compactor_compact_full_state(CompactorState* compactor, VjHeap* heap) {
    compactor->compact_start_time = get_time_us();
    compactor->is_compacting = true;
    compactor->stats.fragmentation_before = compactor_fragmentation_state(compactor, heap);
    compactor->stats.free_space_before = 0;
    
    // Calculate free space before
    for (VjMemRegion const* region = compactor->regions; region; region = region->next) {
        compactor->stats.free_space_before += region->capacity - region->used;
    }

    // Compact all regions
    for (VjMemRegion* region = compactor->regions; region; region = region->next) {
        compactor_compact_region_state(compactor, region);
    }
    
    // Calculate free space after
    compactor->stats.free_space_after = 0;
    for (VjMemRegion const* region = compactor->regions; region; region = region->next) {
        compactor->stats.free_space_after += region->capacity - region->used;
    }

    uint64_t const duration = get_time_us() - compactor->compact_start_time;
    compactor->stats.total_time_us += duration;
    compactor->stats.last_pause_us = duration;
    compactor->stats.max_pause_us = std::max(duration, compactor->stats.max_pause_us);
    compactor->stats.full_compactions++;
    compactor->stats.total_compactions++;
    compactor->stats.fragmentation_after = compactor_fragmentation_state(compactor, heap);
    
    compactor->is_compacting = false;
    forwarding_clear_state(compactor->forwarding);
    
    return true;
}

bool compactor_compact_emergency_state(CompactorState* compactor, VjHeap* heap, 
                                     size_t needed_bytes) {
    compactor->compact_start_time = get_time_us();
    compactor->is_compacting = true;
    
    // Do aggressive full compaction
    bool const result = compactor_compact_full_state(compactor, heap);

    compactor->stats.emergency_compactions++;
    
    // Check if we freed enough
    size_t total_free = 0;
    for (VjMemRegion const* region = compactor->regions; region; region = region->next) {
        total_free += region->capacity - region->used;
    }

    return result && total_free >= needed_bytes;
}

void compactor_abort_state(CompactorState* compactor) {
    if (compactor->state.in_progress) {
        compactor->state.in_progress = false;
        compactor->is_compacting = false;
        forwarding_clear_state(compactor->forwarding);
        
        // Restore regions that were being compacted
        for (VjMemRegion* region = compactor->regions; region; region = region->next) {
            region->is_compacting = false;
        }
    }
}

bool compactor_is_compacting_state(const CompactorState* compactor) {
    return compactor->is_compacting;
}

// ============================================================================
// Statistics
// ============================================================================

const VjCompactStats* compactor_get_stats_state(const CompactorState* compactor) {
    return &compactor->stats;
}

void compactor_reset_stats_state(CompactorState* compactor) {
    memset(&compactor->stats, 0, sizeof(VjCompactStats));
}

void compactor_print_stats_state(const CompactorState* compactor) {
    const VjCompactStats* s = &compactor->stats;
    
    printf("=== Memory Compaction Statistics ===\n");
    printf("Compactions:\n");
    printf("  Total:        %llu\n", (unsigned long long)s->total_compactions);
    printf("  Incremental:  %llu\n", (unsigned long long)s->incremental_compactions);
    printf("  Full:         %llu\n", (unsigned long long)s->full_compactions);
    printf("  Emergency:    %llu\n", (unsigned long long)s->emergency_compactions);
    printf("\nRelocations:\n");
    printf("  Objects:      %llu\n", (unsigned long long)s->objects_moved);
    printf("  Bytes:        %llu\n", (unsigned long long)s->bytes_moved);
    printf("  Pointers:     %llu\n", (unsigned long long)s->pointers_updated);
    printf("\nTiming:\n");
    printf("  Total time:   %llu us\n", (unsigned long long)s->total_time_us);
    printf("  Max pause:    %llu us\n", (unsigned long long)s->max_pause_us);
    printf("  Last pause:   %llu us\n", (unsigned long long)s->last_pause_us);
    printf("\nFragmentation:\n");
    printf("  Before:       %.2f%%\n", s->fragmentation_before * 100.0F);
    printf("  After:        %.2f%%\n", s->fragmentation_after * 100.0F);
    printf("\nFree Space:\n");
    printf("  Before:       %zu bytes\n", s->free_space_before);
    printf("  After:        %zu bytes\n", s->free_space_after);
    printf("====================================\n");
}

// ============================================================================
// Debugging
// ============================================================================

bool compactor_verify_state(const CompactorState* compactor) {
    if (!compactor) return false;
    
    // Verify forwarding table
    if (!compactor->forwarding) {
        printf("ERROR: No forwarding table\n");
        return false;
    }
    
    // Verify regions
    size_t counted = 0;
    for (VjMemRegion const* r = compactor->regions; r; r = r->next) {
        counted++;
        if (r->start >= r->end) {
            printf("ERROR: Invalid region bounds\n");
            return false;
        }
        if (r->used > r->capacity) {
            printf("ERROR: Region used > capacity\n");
            return false;
        }
    }

    if (counted != compactor->region_count) {
        printf("ERROR: Region count mismatch\n");
        return false;
    }
    
    return true;
}

void compactor_dump_state(const CompactorState* compactor) {
    printf("=== Compactor Dump ===\n");
    printf("Config:\n");
    printf("  Mode:        %d\n", compactor->config.mode);
    printf("  Strategy:    %d\n", compactor->config.strategy);
    printf("  Threshold:   %.2f\n", compactor->config.fragmentation_threshold);
    printf("  Min Free:    %zu\n", compactor->config.min_free_space);
    printf("  Batch:       %zu\n", compactor->config.incremental_batch);
    printf("\nState:\n");
    printf("  Compacting:  %s\n", compactor->is_compacting ? "yes" : "no");
    printf("  Regions:     %zu\n", compactor->region_count);
    printf("  Forwarding:  %zu entries\n", compactor->forwarding->count);
    
    printf("\nRegions:\n");
    int i = 0;
    for (VjMemRegion const* r = compactor->regions; r; r = r->next) {
        printf("  [%d] start=%p end=%p used=%zu cap=%zu\n",
               i++, r->start, r->end, r->used, r->capacity);
    }
    printf("======================\n");
}

}  // namespace vj::runtime::detail

namespace vj::runtime {
VjForwardingTable* forwarding_create_impl(size_t initial_capacity) {
    return detail::forwarding_create_state(initial_capacity);
}

void forwarding_destroy_impl(VjForwardingTable* table) {
    detail::forwarding_destroy_state(table);
}

bool forwarding_add_impl(VjForwardingTable* table, void* old_addr, void* new_addr) {
    return detail::forwarding_add_state(table, old_addr, new_addr);
}

void* forwarding_lookup_impl(const VjForwardingTable* table, void* old_addr) {
    return detail::forwarding_lookup_state(table, old_addr);
}

void forwarding_clear_impl(VjForwardingTable* table) {
    detail::forwarding_clear_state(table);
}

VjCompactConfig compactor_default_config_impl(void) {
    return detail::compactor_default_config_state();
}

VjCompactor* compactor_create_impl(void) {
    return reinterpret_cast<VjCompactor*>(detail::compactor_create_state());
}

VjCompactor* compactor_create_with_config_impl(const VjCompactConfig* config) {
    return reinterpret_cast<VjCompactor*>(detail::compactor_create_with_config_state(config));
}

void compactor_destroy_impl(VjCompactor* compactor) {
    detail::compactor_destroy_state(reinterpret_cast<detail::CompactorState*>(compactor));
}

VjCompactConfig compactor_get_config_impl(const VjCompactor* compactor) {
    return detail::compactor_get_config_state(reinterpret_cast<const detail::CompactorState*>(compactor));
}

void compactor_set_config_impl(VjCompactor* compactor, const VjCompactConfig* config) {
    detail::compactor_set_config_state(reinterpret_cast<detail::CompactorState*>(compactor), config);
}

float compactor_fragmentation_impl(VjCompactor* compactor, VjHeap* heap) {
    return detail::compactor_fragmentation_state(reinterpret_cast<detail::CompactorState*>(compactor), heap);
}

bool compactor_should_compact_impl(VjCompactor* compactor, VjHeap* heap) {
    return detail::compactor_should_compact_state(reinterpret_cast<detail::CompactorState*>(compactor), heap);
}

void* compactor_get_destination_impl(VjCompactor* compactor, void* object, size_t size) {
    return detail::compactor_get_destination_state(reinterpret_cast<detail::CompactorState*>(compactor), object, size);
}

void* compactor_relocate_impl(VjCompactor* compactor, void* object, size_t size) {
    return detail::compactor_relocate_state(reinterpret_cast<detail::CompactorState*>(compactor), object, size);
}

void compactor_forward_impl(VjCompactor* compactor, void* old_addr, void* new_addr) {
    detail::compactor_forward_state(reinterpret_cast<detail::CompactorState*>(compactor), old_addr, new_addr);
}

void* compactor_resolve_impl(VjCompactor* compactor, void* addr) {
    return detail::compactor_resolve_state(reinterpret_cast<detail::CompactorState*>(compactor), addr);
}

void compactor_update_pointer_impl(VjCompactor* compactor, void** ptr_loc) {
    detail::compactor_update_pointer_state(reinterpret_cast<detail::CompactorState*>(compactor), ptr_loc);
}

void compactor_add_region_impl(VjCompactor* compactor, VjMemRegion* region) {
    detail::compactor_add_region_state(reinterpret_cast<detail::CompactorState*>(compactor), region);
}

void compactor_remove_region_impl(VjCompactor* compactor, VjMemRegion* region) {
    detail::compactor_remove_region_state(reinterpret_cast<detail::CompactorState*>(compactor), region);
}

size_t compactor_compact_region_impl(VjCompactor* compactor, VjMemRegion* region) {
    return detail::compactor_compact_region_state(reinterpret_cast<detail::CompactorState*>(compactor), region);
}

bool compactor_compact_incremental_impl(VjCompactor* compactor, VjHeap* heap) {
    return detail::compactor_compact_incremental_state(reinterpret_cast<detail::CompactorState*>(compactor), heap);
}

bool compactor_compact_full_impl(VjCompactor* compactor, VjHeap* heap) {
    return detail::compactor_compact_full_state(reinterpret_cast<detail::CompactorState*>(compactor), heap);
}

bool compactor_compact_emergency_impl(VjCompactor* compactor, VjHeap* heap, size_t needed_bytes) {
    return detail::compactor_compact_emergency_state(reinterpret_cast<detail::CompactorState*>(compactor), heap, needed_bytes);
}

void compactor_abort_impl(VjCompactor* compactor) {
    detail::compactor_abort_state(reinterpret_cast<detail::CompactorState*>(compactor));
}

bool compactor_is_compacting_impl(const VjCompactor* compactor) {
    return detail::compactor_is_compacting_state(reinterpret_cast<const detail::CompactorState*>(compactor));
}

const VjCompactStats* compactor_get_stats_impl(const VjCompactor* compactor) {
    return detail::compactor_get_stats_state(reinterpret_cast<const detail::CompactorState*>(compactor));
}

void compactor_reset_stats_impl(VjCompactor* compactor) {
    detail::compactor_reset_stats_state(reinterpret_cast<detail::CompactorState*>(compactor));
}

void compactor_print_stats_impl(const VjCompactor* compactor) {
    detail::compactor_print_stats_state(reinterpret_cast<const detail::CompactorState*>(compactor));
}

bool compactor_verify_impl(const VjCompactor* compactor) {
    return detail::compactor_verify_state(reinterpret_cast<const detail::CompactorState*>(compactor));
}

void compactor_dump_impl(const VjCompactor* compactor) {
    detail::compactor_dump_state(reinterpret_cast<const detail::CompactorState*>(compactor));
}

}  // namespace vj::runtime
