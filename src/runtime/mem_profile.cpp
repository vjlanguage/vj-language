/**
 * @file mem_profile.cpp
 * @brief Memory Usage Profiling Implementation
 */

#include "vj/runtime/mem_profile_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "../debug/diagnostics_profile_events.hpp"
#include "../debug/diagnostics_abi.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <stdint.h>
#include <time.h>

namespace vj::runtime {

// ============================================================================
// Default Profiler
// ============================================================================

// ============================================================================
// Timing Utilities
// ============================================================================

// This file's public surface uses C linkage; preserve explicit internal
// linkage for implementation helpers.
// NOLINTBEGIN(misc-use-anonymous-namespace)

static uint64_t get_time_ns(void) {
    struct timespec ts;
    // POSIX monotonic clock API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ((uint64_t)ts.tv_sec * 1000000000ULL) + (uint64_t)ts.tv_nsec;
}

static double ns_to_ms(uint64_t ns) {
    return (double)ns / 1000000.0;
}

static void emit_memory_event(VjMemProfiler* profiler, VjDiagnosticsProfileEventKind kind,
                              uint64_t timestamp_ns, uint64_t bytes,
                              const char* function) {
    if (!vj_diagnostics_profile_events_enabled()) return;
    VjDiagnosticsProfileEvent event = {};
    event.struct_size = sizeof(event);
    event.kind = kind;
    event.source_id = vj_diagnostics_profile_source_id(profiler);
    event.timestamp_ns = timestamp_ns;
    event.bytes = bytes;
    event.name = function;
    event.name_length = function ? static_cast<uint32_t>(strlen(function)) : 0;
    vj_diagnostics_profile_emit(&event);
}

// ============================================================================
// Size Bucket Utilities
// ============================================================================

static void init_histogram(VjSizeHistogram* hist) {
    memset(hist, 0, sizeof(*hist));
    hist->bucket_thresholds[0] = VJ_PROFILE_BUCKET_0;
    hist->bucket_thresholds[1] = VJ_PROFILE_BUCKET_1;
    hist->bucket_thresholds[2] = VJ_PROFILE_BUCKET_2;
    hist->bucket_thresholds[3] = VJ_PROFILE_BUCKET_3;
    hist->bucket_thresholds[4] = VJ_PROFILE_BUCKET_4;
    hist->bucket_thresholds[5] = VJ_PROFILE_BUCKET_5;
    hist->bucket_thresholds[6] = VJ_PROFILE_BUCKET_6;
    hist->bucket_thresholds[7] = VJ_PROFILE_BUCKET_7;
    hist->bucket_thresholds[8] = VJ_PROFILE_BUCKET_8;
    hist->bucket_thresholds[9] = VJ_PROFILE_BUCKET_9;
    hist->bucket_thresholds[10] = VJ_PROFILE_BUCKET_10;
    hist->bucket_thresholds[11] = VJ_PROFILE_BUCKET_11;
    hist->bucket_thresholds[12] = VJ_PROFILE_BUCKET_12;
    hist->bucket_thresholds[13] = VJ_PROFILE_BUCKET_13;
    hist->bucket_thresholds[14] = VJ_PROFILE_BUCKET_14;
    hist->bucket_thresholds[15] = (size_t)-1;  // Overflow bucket
}

static size_t size_to_bucket(const VjSizeHistogram* hist, size_t size) {
    for (size_t i = 0; i < VJ_PROFILE_SIZE_BUCKETS; i++) {
        if (size <= hist->bucket_thresholds[i]) {
            return i;
        }
    }
    return VJ_PROFILE_SIZE_BUCKETS - 1;
}

// ============================================================================
// Allocation Tracker
// ============================================================================

static bool tracker_init(VjAllocTracker* tracker, size_t bucket_count) {
    tracker->bucket_count = bucket_count;
    tracker->buckets = static_cast<decltype(tracker->buckets)>(vj_heap_calloc(bucket_count, sizeof(VjTrackedAlloc*)));
    if (!tracker->buckets) return false;
    tracker->alloc_count = 0;
    return true;
}

static void tracker_destroy(VjAllocTracker* tracker) {
    for (size_t i = 0; i < tracker->bucket_count; i++) {
        VjTrackedAlloc* entry = tracker->buckets[i];
        while (entry) {
            VjTrackedAlloc* next = entry->next;
            vj_heap_free(entry);
            entry = next;
        }
    }
    vj_heap_free(reinterpret_cast<void*>(tracker->buckets));
}

static size_t ptr_hash(void* ptr, size_t bucket_count) {
    return ((uintptr_t)ptr >> 4) % bucket_count;
}

static void tracker_add(VjAllocTracker* tracker, void* ptr, size_t size,
                       uint64_t time_ns, const VjAllocSite* site) {
    size_t const bucket = ptr_hash(ptr, tracker->bucket_count);

    VjTrackedAlloc* entry = static_cast<VjTrackedAlloc*>(vj_heap_alloc(sizeof(VjTrackedAlloc)));
    if (!entry) return;
    
    entry->ptr = ptr;
    entry->size = size;
    entry->alloc_time_ns = time_ns;
    entry->site = site ? *site : VjAllocSite{nullptr, 0, nullptr};
    entry->next = tracker->buckets[bucket];
    tracker->buckets[bucket] = entry;
    tracker->alloc_count++;
}


static VjTrackedAlloc tracker_remove(VjAllocTracker* tracker, void* ptr) {
    size_t const bucket = ptr_hash(ptr, tracker->bucket_count);
    VjTrackedAlloc result = {};
    
    VjTrackedAlloc** prev = &tracker->buckets[bucket];
    for (VjTrackedAlloc* entry = *prev; entry; prev = &entry->next, entry = *prev) {
        if (entry->ptr == ptr) {
            result = *entry;
            *prev = entry->next;
            vj_heap_free(entry);
            tracker->alloc_count--;
            return result;
        }
    }
    
    return result;
}

// ============================================================================
// Site Management
// ============================================================================

static int site_compare(const VjAllocSite* a, const VjAllocSite* b) {
    if (a->file != b->file) {
        if (!a->file) return -1;
        if (!b->file) return 1;
        int const cmp = strcmp(a->file, b->file);
        if (cmp != 0) return cmp;
    }
    int const line_compare = a->line - b->line;
    if (line_compare != 0) return line_compare;
    if (a->function != b->function) {
        if (!a->function) return -1;
        if (!b->function) return 1;
        return strcmp(a->function, b->function);
    }
    return 0;
}

static VjAllocSiteStats* find_or_create_site(VjMemProfiler* profiler,
                                             const VjAllocSite* site) {
    // Linear search (could use hash for larger counts)
    for (size_t i = 0; i < profiler->site_count; i++) {
        if (site_compare(&profiler->sites[i].site, site) == 0) {
            return &profiler->sites[i];
        }
    }
    
    // Create new site
    if (profiler->site_count >= profiler->site_capacity) {
        size_t new_cap = profiler->site_capacity * 2;
        new_cap = std::max<size_t>(new_cap, 64);
        if (new_cap > VJ_PROFILE_MAX_SITES) new_cap = VJ_PROFILE_MAX_SITES;
        if (profiler->site_count >= new_cap) return nullptr;
        
        VjAllocSiteStats* new_sites = static_cast<VjAllocSiteStats*>(vj_heap_realloc(profiler->sites,
                                              new_cap * sizeof(VjAllocSiteStats)));
        if (!new_sites) return nullptr;
        
        profiler->sites = new_sites;
        profiler->site_capacity = new_cap;
    }
    
    VjAllocSiteStats* stats = &profiler->sites[profiler->site_count++]; // NOLINT(clang-analyzer-security.ArrayBound): site_capacity is the exact allocation count maintained above.
    memset(stats, 0, sizeof(*stats));
    stats->site = *site;
    stats->min_size = (size_t)-1;
    
    return stats;
}

// ============================================================================
// Timeline
// ============================================================================

static bool timeline_init(VjMemTimeline* timeline, size_t capacity) {
    timeline->events = static_cast<decltype(timeline->events)>(vj_heap_alloc(capacity * sizeof(VjMemEvent)));
    if (!timeline->events) return false;
    
    timeline->capacity = capacity;
    timeline->count = 0;
    timeline->write_pos = 0;
    timeline->wrapped = false;
    
    return true;
}

static void timeline_destroy(VjMemTimeline* timeline) {
    vj_heap_free(timeline->events);
}

static void timeline_record(VjMemTimeline* timeline, const VjMemEvent* event) {
    timeline->events[timeline->write_pos] = *event;
    timeline->write_pos++;
    
    if (timeline->write_pos >= timeline->capacity) {
        timeline->write_pos = 0;
        timeline->wrapped = true;
    }
    
    if (!timeline->wrapped) {
        timeline->count++;
    }
}

// NOLINTEND(misc-use-anonymous-namespace)

// ============================================================================
// Profiler Lifecycle
// ============================================================================

VjMemProfiler* mem_profiler_create_impl(void) {
    VjProfileConfig const config = {
        .track_sites = true,
        .track_timeline = true,
        .track_sizes = true,
        .track_leaks = true,
        .timeline_capacity = 10000,
        .tracker_buckets = 4096,
    };
    return mem_profiler_create_with_config_impl(&config);
}

VjMemProfiler* mem_profiler_create_with_config_impl(const VjProfileConfig* config) {
    VjMemProfiler* profiler = static_cast<VjMemProfiler*>(vj_heap_calloc(1, sizeof(VjMemProfiler)));
    if (!profiler) return nullptr;
    
    profiler->config = *config;
    profiler->stats.start_time_ns = get_time_ns();
    
    // Initialize sites
    if (config->track_sites) {
        profiler->sites = static_cast<decltype(profiler->sites)>(vj_heap_alloc(64 * sizeof(VjAllocSiteStats)));
        if (!profiler->sites) {
            vj_heap_free(profiler);
            return nullptr;
        }
        profiler->site_capacity = 64;
    }
    
    // Initialize histogram
    if (config->track_sizes) {
        init_histogram(&profiler->histogram);
    }
    
    // Initialize timeline
    if (config->track_timeline) {
        if (!timeline_init(&profiler->timeline, config->timeline_capacity)) {
            vj_heap_free(profiler->sites);
            vj_heap_free(profiler);
            return nullptr;
        }
    }
    
    // Initialize tracker
    if (config->track_leaks) {
        if (!tracker_init(&profiler->tracker, config->tracker_buckets)) {
            timeline_destroy(&profiler->timeline);
            vj_heap_free(profiler->sites);
            vj_heap_free(profiler);
            return nullptr;
        }
    }
    
    profiler->enabled = true;
    
    return profiler;
}

void mem_profiler_destroy_impl(VjMemProfiler* profiler) {
    if (!profiler) return;
    vj_diagnostics_profile_source_release(profiler);
    
    if (profiler->config.track_timeline) {
        timeline_destroy(&profiler->timeline);
    }
    
    if (profiler->config.track_leaks) {
        tracker_destroy(&profiler->tracker);
    }
    
    vj_heap_free(profiler->sites);
    vj_heap_free(profiler);
}

void mem_profiler_enable_impl(VjMemProfiler* profiler) {
    if (profiler) profiler->enabled = true;
}

void mem_profiler_disable_impl(VjMemProfiler* profiler) {
    if (profiler) profiler->enabled = false;
}

void mem_profiler_pause_impl(VjMemProfiler* profiler) {
    if (profiler) profiler->paused = true;
}

void mem_profiler_resume_impl(VjMemProfiler* profiler) {
    if (profiler) profiler->paused = false;
}

void mem_profiler_reset_impl(VjMemProfiler* profiler) {
    if (!profiler) return;
    
    // Reset stats
    memset(&profiler->stats, 0, sizeof(profiler->stats));
    profiler->stats.start_time_ns = get_time_ns();
    
    // Reset sites
    profiler->site_count = 0;
    
    // Reset histogram
    if (profiler->config.track_sizes) {
        init_histogram(&profiler->histogram);
    }
    
    // Reset timeline
    if (profiler->config.track_timeline) {
        profiler->timeline.count = 0;
        profiler->timeline.write_pos = 0;
        profiler->timeline.wrapped = false;
    }
    
    // Reset tracker
    if (profiler->config.track_leaks) {
        tracker_destroy(&profiler->tracker);
        tracker_init(&profiler->tracker, profiler->config.tracker_buckets);
    }
}

// ============================================================================
// Event Recording
// ============================================================================

void mem_profiler_alloc_impl(VjMemProfiler* profiler, void* ptr, size_t size,
                       const char* file, int line, const char* function) {
    if (!profiler || !profiler->enabled || profiler->paused || !ptr) return;

    uint64_t const now = get_time_ns();

    // Update global stats
    profiler->stats.total_allocs++;
    profiler->stats.current_allocs++;
    profiler->stats.total_bytes += size;
    profiler->stats.current_bytes += size;
    profiler->stats.last_event_ns = now;

    profiler->stats.peak_bytes =
        std::max(profiler->stats.current_bytes, profiler->stats.peak_bytes);

    VjAllocSite const site = {file, line, function};

    // Update site stats
    if (profiler->config.track_sites) {
        VjAllocSiteStats* stats = find_or_create_site(profiler, &site);
        if (stats) {
            stats->total_allocs++;
            stats->current_allocs++;
            stats->total_bytes += size;
            stats->current_bytes += size;

            stats->peak_allocs = std::max(stats->current_allocs, stats->peak_allocs);
            stats->peak_bytes = std::max(stats->current_bytes, stats->peak_bytes);

            stats->min_size = std::min(size, stats->min_size);
            stats->max_size = std::max(size, stats->max_size);

            stats->avg_size = (double)stats->total_bytes / (double)stats->total_allocs;
        }
    }
    
    // Update histogram
    if (profiler->config.track_sizes) {
        size_t const bucket = size_to_bucket(&profiler->histogram, size);
        profiler->histogram.buckets[bucket]++;
        profiler->histogram.bytes[bucket] += size;
    }
    
    // Track allocation
    if (profiler->config.track_leaks) {
        tracker_add(&profiler->tracker, ptr, size, now, &site);
    }
    
    // Record timeline event
    if (profiler->config.track_timeline) {
        VjMemEvent const event = {
            .type = VjMemEventType::Alloc,
            .timestamp_ns = now,
            .address = ptr,
            .size = size,
            .total_used = profiler->stats.current_bytes,
            .total_allocs = profiler->stats.current_allocs,
            .site = site,
        };
        timeline_record(&profiler->timeline, &event);
    }
    vj_diagnostics_profile_record_allocation(profiler, ptr, size);
    emit_memory_event(profiler, VJ_DIAGNOSTICS_PROFILE_MEMORY_ALLOC, now, size, function);
}

void mem_profiler_free_impl(VjMemProfiler* profiler, void* ptr) {
    if (!profiler || !profiler->enabled || profiler->paused || !ptr) return;

    uint64_t const now = get_time_ns();

    // Find tracked allocation
    VjTrackedAlloc alloc = {};
    if (profiler->config.track_leaks) {
        alloc = tracker_remove(&profiler->tracker, ptr);
    }

    size_t const size = alloc.size;

    // Update global stats
    profiler->stats.total_frees++;
    profiler->stats.current_allocs--;
    profiler->stats.freed_bytes += size;
    profiler->stats.current_bytes -= size;
    profiler->stats.last_event_ns = now;
    
    // Update site stats
    if (profiler->config.track_sites && alloc.site.file) {
        VjAllocSiteStats* stats = find_or_create_site(profiler, &alloc.site);
        if (stats) {
            stats->total_frees++;
            stats->current_allocs--;
            stats->freed_bytes += size;
            stats->current_bytes -= size;
            
            // Update average lifetime
            double const lifetime_ms = ns_to_ms(now - alloc.alloc_time_ns);
            stats->avg_lifetime_ms =
                ((stats->avg_lifetime_ms * static_cast<double>(stats->total_frees - 1)) +
                 lifetime_ms) /
                static_cast<double>(stats->total_frees);
        }
    }
    
    // Record timeline event
    if (profiler->config.track_timeline) {
        VjMemEvent const event = {
            .type = VjMemEventType::Free,
            .timestamp_ns = now,
            .address = ptr,
            .size = size,
            .total_used = profiler->stats.current_bytes,
            .total_allocs = profiler->stats.current_allocs,
            .site = {},
        };
        timeline_record(&profiler->timeline, &event);
    }
    const uint64_t event_size = vj_diagnostics_profile_take_allocation(profiler, ptr);
    emit_memory_event(profiler, VJ_DIAGNOSTICS_PROFILE_MEMORY_FREE, now,
                      event_size ? event_size : size, nullptr);
}

void mem_profiler_realloc_impl(VjMemProfiler* profiler, void* old_ptr, void* new_ptr,
                         size_t new_size, const char* file, int line,
                         const char* function) {
    if (!profiler || !profiler->enabled || profiler->paused) return;
    
    // Handle as free + alloc
    if (old_ptr) {
        mem_profiler_free_impl(profiler, old_ptr);
    }
    if (new_ptr) {
        mem_profiler_alloc_impl(profiler, new_ptr, new_size, file, line, function);
    }
}

void mem_profiler_gc_start_impl(VjMemProfiler* profiler) {
    if (!profiler || !profiler->enabled) return;

    uint64_t const now = get_time_ns();

    if (profiler->config.track_timeline) {
        VjMemEvent const event = {
            .type = VjMemEventType::GcStart,
            .timestamp_ns = now,
            .address = nullptr,
            .size = 0,
            .total_used = profiler->stats.current_bytes,
            .total_allocs = profiler->stats.current_allocs,
            .site = {},
        };
        timeline_record(&profiler->timeline, &event);
    }
    emit_memory_event(profiler, VJ_DIAGNOSTICS_PROFILE_GC_START, now, 0, nullptr);
}

void mem_profiler_gc_end_impl(VjMemProfiler* profiler, size_t freed_bytes) {
    if (!profiler || !profiler->enabled) return;

    uint64_t const now = get_time_ns();

    profiler->stats.gc_cycles++;
    profiler->stats.gc_freed_bytes += freed_bytes;
    
    if (profiler->config.track_timeline) {
        VjMemEvent const event = {
            .type = VjMemEventType::GcEnd,
            .timestamp_ns = now,
            .address = nullptr,
            .size = freed_bytes,
            .total_used = profiler->stats.current_bytes,
            .total_allocs = profiler->stats.current_allocs,
            .site = {},
        };
        timeline_record(&profiler->timeline, &event);
    }
    emit_memory_event(profiler, VJ_DIAGNOSTICS_PROFILE_GC_END, now, freed_bytes, nullptr);
}

// ============================================================================
// Statistics Access
// ============================================================================

const VjProfileStats* mem_profiler_stats_impl(const VjMemProfiler* profiler) {
    return profiler ? &profiler->stats : nullptr;
}

const VjAllocSiteStats* mem_profiler_sites_impl(const VjMemProfiler* profiler,
                                          size_t* count) {
    if (!profiler) {
        if (count) *count = 0;
        return nullptr;
    }
    
    if (count) *count = profiler->site_count;
    return profiler->sites;
}

// C-linkage helper group; retain explicit internal linkage.
// NOLINTBEGIN(misc-use-anonymous-namespace)
static int compare_sites_by_bytes(const void* a, const void* b) {
    const VjAllocSiteStats* sa = static_cast<const VjAllocSiteStats*>(a);
    const VjAllocSiteStats* sb = static_cast<const VjAllocSiteStats*>(b);
    if (sb->current_bytes > sa->current_bytes) return 1;
    if (sb->current_bytes < sa->current_bytes) return -1;
    return 0;
}

static int compare_sites_by_count(const void* a, const void* b) {
    const VjAllocSiteStats* sa = static_cast<const VjAllocSiteStats*>(a);
    const VjAllocSiteStats* sb = static_cast<const VjAllocSiteStats*>(b);
    if (sb->current_allocs > sa->current_allocs) return 1;
    if (sb->current_allocs < sa->current_allocs) return -1;
    return 0;
}

// NOLINTEND(misc-use-anonymous-namespace)

size_t mem_profiler_top_sites_by_bytes_impl(const VjMemProfiler* profiler, size_t n,
                                      VjAllocSiteStats* out) {
    if (!profiler || !out || n == 0 || profiler->site_count == 0 || !profiler->sites) return 0;

    size_t const count = profiler->site_count < n ? profiler->site_count : n;

    // Copy and sort
    VjAllocSiteStats* sorted = static_cast<VjAllocSiteStats*>(vj_heap_alloc(profiler->site_count * sizeof(VjAllocSiteStats)));
    if (!sorted) return 0;
    
    memcpy(sorted, profiler->sites, profiler->site_count * sizeof(VjAllocSiteStats));
    qsort(sorted, profiler->site_count, sizeof(VjAllocSiteStats), compare_sites_by_bytes);
    
    memcpy(out, sorted, count * sizeof(VjAllocSiteStats));
    vj_heap_free(sorted);
    
    return count;
}

size_t mem_profiler_top_sites_by_count_impl(const VjMemProfiler* profiler, size_t n,
                                      VjAllocSiteStats* out) {
    if (!profiler || !out || n == 0 || profiler->site_count == 0 || !profiler->sites) return 0;

    size_t const count = profiler->site_count < n ? profiler->site_count : n;

    VjAllocSiteStats* sorted = static_cast<VjAllocSiteStats*>(vj_heap_alloc(profiler->site_count * sizeof(VjAllocSiteStats)));
    if (!sorted) return 0;
    
    memcpy(sorted, profiler->sites, profiler->site_count * sizeof(VjAllocSiteStats));
    qsort(sorted, profiler->site_count, sizeof(VjAllocSiteStats), compare_sites_by_count);
    
    memcpy(out, sorted, count * sizeof(VjAllocSiteStats));
    vj_heap_free(sorted);
    
    return count;
}

const VjSizeHistogram* mem_profiler_histogram_impl(const VjMemProfiler* profiler) {
    return profiler ? &profiler->histogram : nullptr;
}

const VjMemTimeline* mem_profiler_timeline_impl(const VjMemProfiler* profiler) {
    return profiler ? &profiler->timeline : nullptr;
}

// ============================================================================
// Analysis
// ============================================================================

double mem_profiler_fragmentation_impl(const VjMemProfiler* profiler) {
    if (!profiler) return 0.0;
    
    // Estimate fragmentation as ratio of free operations to current usage
    // This is a rough approximation
    if (profiler->stats.peak_bytes == 0) return 0.0;

    double const live_ratio =
        (double)profiler->stats.current_bytes / (double)profiler->stats.peak_bytes;

    // If using much less than peak, likely fragmented
    return 1.0 - live_ratio;
}

size_t mem_profiler_find_leaks_impl(const VjMemProfiler* profiler,
                              double threshold_ms,
                              VjTrackedAlloc* out, size_t max_count) {
    if (!profiler || !out || !profiler->config.track_leaks) return 0;

    uint64_t const now = get_time_ns();
    uint64_t const threshold_ns = (uint64_t)(threshold_ms * 1000000.0);
    size_t found = 0;
    
    for (size_t i = 0; i < profiler->tracker.bucket_count && found < max_count; i++) {
        for (VjTrackedAlloc const* entry = profiler->tracker.buckets[i]; entry && found < max_count;
             entry = entry->next) {
            if (now - entry->alloc_time_ns > threshold_ns) {
                out[found++] = *entry;
            }
        }
    }
    
    return found;
}

size_t mem_profiler_bytes_by_type_impl(const VjMemProfiler* profiler,
                                 const char* type_keyword) {
    if (!profiler || !type_keyword) return 0;
    
    size_t total = 0;
    
    for (size_t i = 0; i < profiler->site_count; i++) {
        const VjAllocSiteStats* site = &profiler->sites[i];
        if (site->site.function && strstr(site->site.function, type_keyword)) {
            total += site->current_bytes;
        }
    }
    
    return total;
}

// ============================================================================
// Reporting
// ============================================================================

size_t mem_profiler_report_impl(const VjMemProfiler* profiler,
                          VjReportFormat format,
                          char* buffer, size_t buffer_size) {
    if (!profiler || !buffer || buffer_size == 0) return 0;
    
    int written = 0;
    
    switch (format) {
        case VJ_REPORT_JSON:
            written = snprintf(buffer, buffer_size,
                "{"
                "\"total_allocs\":%zu,"
                "\"current_allocs\":%zu,"
                "\"total_bytes\":%zu,"
                "\"current_bytes\":%zu,"
                "\"peak_bytes\":%zu,"
                "\"gc_cycles\":%zu,"
                "\"sites\":%zu"
                "}",
                profiler->stats.total_allocs,
                profiler->stats.current_allocs,
                profiler->stats.total_bytes,
                profiler->stats.current_bytes,
                profiler->stats.peak_bytes,
                profiler->stats.gc_cycles,
                profiler->site_count);
            break;
            
        case VJ_REPORT_CSV:
            written = snprintf(buffer, buffer_size,
                "metric,value\n"
                "total_allocs,%zu\n"
                "current_allocs,%zu\n"
                "total_bytes,%zu\n"
                "current_bytes,%zu\n"
                "peak_bytes,%zu\n"
                "gc_cycles,%zu\n"
                "sites,%zu\n",
                profiler->stats.total_allocs,
                profiler->stats.current_allocs,
                profiler->stats.total_bytes,
                profiler->stats.current_bytes,
                profiler->stats.peak_bytes,
                profiler->stats.gc_cycles,
                profiler->site_count);
            break;
            
        case VJ_REPORT_TEXT:
        default:
            written = snprintf(buffer, buffer_size,
                "=== Memory Profile ===\n"
                "Total Allocations: %zu\n"
                "Current Allocations: %zu\n"
                "Total Bytes: %zu\n"
                "Current Bytes: %zu\n"
                "Peak Bytes: %zu\n"
                "GC Cycles: %zu\n"
                "Allocation Sites: %zu\n",
                profiler->stats.total_allocs,
                profiler->stats.current_allocs,
                profiler->stats.total_bytes,
                profiler->stats.current_bytes,
                profiler->stats.peak_bytes,
                profiler->stats.gc_cycles,
                profiler->site_count);
            break;
    }
    
    return written > 0 ? (size_t)written : 0;
}

void mem_profiler_print_summary_impl(const VjMemProfiler* profiler) {
    if (!profiler) return;
    
    printf("\n=== Memory Profile Summary ===\n");
    printf("Total Allocations:   %zu\n", profiler->stats.total_allocs);
    printf("Current Allocations: %zu\n", profiler->stats.current_allocs);
    printf("Total Frees:         %zu\n", profiler->stats.total_frees);
    printf("\n");
    printf("Total Bytes:         %zu\n", profiler->stats.total_bytes);
    printf("Current Bytes:       %zu\n", profiler->stats.current_bytes);
    printf("Peak Bytes:          %zu\n", profiler->stats.peak_bytes);
    printf("Freed Bytes:         %zu\n", profiler->stats.freed_bytes);
    printf("\n");
    printf("GC Cycles:           %zu\n", profiler->stats.gc_cycles);
    printf("GC Freed Bytes:      %zu\n", profiler->stats.gc_freed_bytes);
    printf("Allocation Sites:    %zu\n", profiler->site_count);
    printf("Fragmentation:       %.1f%%\n", mem_profiler_fragmentation_impl(profiler) * 100.0);
    printf("\n");
}

void mem_profiler_print_histogram_impl(const VjMemProfiler* profiler) {
    if (!profiler) return;
    
    printf("\n=== Size Distribution ===\n");
    printf("%-12s %12s %12s\n", "Size Range", "Count", "Bytes");
    printf("%-12s %12s %12s\n", "----------", "-----", "-----");
    
    const VjSizeHistogram* hist = &profiler->histogram;
    size_t prev_threshold = 0;
    
    for (size_t i = 0; i < VJ_PROFILE_SIZE_BUCKETS; i++) {
        if (hist->buckets[i] > 0) {
            if (i == VJ_PROFILE_SIZE_BUCKETS - 1) {
                printf(">%-11zu %12zu %12zu\n",
                       prev_threshold, hist->buckets[i], hist->bytes[i]);
            } else {
                printf("%-4zu - %-5zu %12zu %12zu\n",
                       prev_threshold, hist->bucket_thresholds[i],
                       hist->buckets[i], hist->bytes[i]);
            }
        }
        prev_threshold = hist->bucket_thresholds[i] + 1;
    }
    printf("\n");
}

void mem_profiler_print_top_sites_impl(const VjMemProfiler* profiler, size_t n) {
    if (!profiler || n == 0) return;
    
    VjAllocSiteStats* top = static_cast<VjAllocSiteStats*>(
        vj_heap_calloc(n, sizeof(VjAllocSiteStats)));
    if (!top) return;

    size_t const count = mem_profiler_top_sites_by_bytes_impl(profiler, n, top);

    printf("\n=== Top %zu Allocation Sites ===\n", count);
    printf("%-30s %8s %12s %12s\n", "Location", "Allocs", "Bytes", "Peak");
    printf("%-30s %8s %12s %12s\n", "--------", "------", "-----", "----");
    
    for (size_t i = 0; i < count; i++) {
        const VjAllocSiteStats* site = &top[i];
        char loc[32];
        snprintf(loc, sizeof(loc), "%s:%d",
                 site->site.file ? site->site.file : "?",
                 site->site.line);
        printf("%-30s %8zu %12zu %12zu\n",
               loc, site->current_allocs, site->current_bytes, site->peak_bytes);
    }
    printf("\n");
    
    vj_heap_free(top);
}

}  // namespace vj::runtime
