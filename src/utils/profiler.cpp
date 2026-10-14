/**
 * vjlanguage Profiler Implementation
 * 
 * Lightweight profiling for performance measurement.
 */


#include "vj_alloc.hpp"
#include "../debug/diagnostics_profile_events.hpp"
#include "../debug/diagnostics_abi.hpp"
#include "../debug/diagnostics_profile_report.hpp"
#include "vj/utils/profiler.hpp"
#include "vj/utils/raii_guards.hpp"
#include "vj/types.hpp"
#include "vj/platform.hpp"

#include <algorithm>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>


#ifdef __APPLE__
#include <mach/mach_time.h>
#elif defined(_WIN32)
#include <windows.h>
#else
#include <ctime>
#endif
namespace vj::utils {


// ============================================================================
// Internal Helpers
// ============================================================================

static uint64_t get_time_ns(void) {
#ifdef __APPLE__
    static mach_timebase_info_data_t timebase = {};
    if (timebase.denom == 0) {
        mach_timebase_info(&timebase);
    }
    return mach_absolute_time() * timebase.numer / timebase.denom;
#elif defined(_WIN32)
    static LARGE_INTEGER freq = {};
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (uint64_t)(counter.QuadPart * 1000000000ULL / freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

static size_t find_or_create_entry(VJProfiler* profiler, const char* name) {
    if (!profiler || !name) return (size_t)-1;
    
    // Search for existing entry
    for (size_t i = 0; i < profiler->entry_count; i++) {
        if (strcmp(profiler->entries[i].name, name) == 0) {
            return i;
        }
    }
    
    // Create new entry if space available
    if (profiler->entry_count >= VJ_PROFILER_MAX_ENTRIES) {
        return (size_t)-1;
    }

    size_t const index = profiler->entry_count++;
    VJProfileEntry* entry = &profiler->entries[index];
    memset(entry, 0, sizeof(*entry));
    strncpy(entry->name, name, VJ_PROFILER_NAME_LENGTH - 1);
    entry->name[VJ_PROFILER_NAME_LENGTH - 1] = '\0';
    entry->min_time_ns = UINT64_MAX;
    
    return index;
}

static void emit_profile_event(VJProfiler* profiler, VjDiagnosticsProfileEventKind kind,
                               uint64_t timestamp_ns, uint64_t duration_ns,
                               uint64_t bytes, const char* name) {
    if (!vj_diagnostics_profile_events_enabled()) return;
    VjDiagnosticsProfileEvent event = {};
    event.struct_size = sizeof(event);
    event.kind = kind;
    event.source_id = vj_diagnostics_profile_source_id(profiler);
    event.timestamp_ns = timestamp_ns;
    event.duration_ns = duration_ns;
    event.bytes = bytes;
    event.name = name;
    event.name_length = name ? static_cast<uint32_t>(strlen(name)) : 0;
    vj_diagnostics_profile_emit(&event);
}

// ============================================================================
// Global Profiler
// ============================================================================

static VJProfiler* g_profiler = nullptr;

VJProfiler* vj_profiler_global_impl(void) {
    if (!g_profiler) {
        g_profiler = vj_profiler_create_impl();
    }
    return g_profiler;
}

void vj_profiler_global_reset_impl(void) {
    if (g_profiler) {
        vj_profiler_reset_impl(g_profiler);
    }
}

void vj_profiler_global_report_impl(FILE* output, VJProfileFormat format) {
    if (g_profiler) {
        vj_profiler_report_impl(g_profiler, output, format);
    }
}

bool vj_diagnostics_profile_capture_global_impl(VjDiagnosticsProfileSnapshot** out_snapshot) {
    if (!out_snapshot || !g_profiler) return false;
    *out_snapshot = nullptr;
    auto* snapshot = static_cast<VjDiagnosticsProfileSnapshot*>(
        vj_heap_calloc(1, sizeof(VjDiagnosticsProfileSnapshot)));
    if (!snapshot) return false;
    const size_t count = g_profiler->entry_count;
    auto* records = count ? static_cast<VjDiagnosticsProfileRecord*>(
        vj_heap_calloc(count, sizeof(VjDiagnosticsProfileRecord))) : nullptr;
    if (count && !records) {
        vj_heap_free(snapshot);
        return false;
    }
    for (size_t index = 0; index < count; ++index) {
        const VJProfileEntry& entry = g_profiler->entries[index];
        VjDiagnosticsProfileRecord& record = records[index];
        memcpy(record.name, entry.name, sizeof(record.name));
        record.call_count = entry.call_count;
        record.total_time_ns = entry.total_time_ns;
        record.min_time_ns = entry.min_time_ns == UINT64_MAX ? 0 : entry.min_time_ns;
        record.max_time_ns = entry.max_time_ns;
        record.self_time_ns = entry.self_time_ns;
        record.memory_allocated = entry.memory_allocated;
        record.memory_freed = entry.memory_freed;
        record.peak_memory = entry.peak_memory;
        const VjFunctionInfo* descriptor = vj_function_find_runtime_name(entry.name);
        if (!descriptor) descriptor = vj_function_find_public(entry.name);
        record.function_id = descriptor ? descriptor->id : 0;
        record.reserved_function = 0;
        record.artifact_identity = descriptor ? descriptor->artifact_identity : 0;
    }
    snapshot->struct_size = sizeof(*snapshot);
    snapshot->record_count = static_cast<uint32_t>(count);
    snapshot->start_time_ns = g_profiler->start_time_ns;
    snapshot->current_memory = g_profiler->current_memory;
    snapshot->peak_memory = g_profiler->peak_memory;
    snapshot->total_allocations = g_profiler->total_allocations;
    snapshot->total_frees = g_profiler->total_frees;
    snapshot->records = records;
    *out_snapshot = snapshot;
    return true;
}

void vj_diagnostics_profile_release_snapshot_impl(VjDiagnosticsProfileSnapshot* snapshot) {
    if (!snapshot) return;
    vj_heap_free(const_cast<VjDiagnosticsProfileRecord*>(snapshot->records));
    vj_heap_free(snapshot);
}

// ============================================================================
// Profiler Lifecycle
// ============================================================================

VJProfiler* vj_profiler_create_impl(void) {
    VJProfiler* profiler = (VJProfiler*)vj_heap_calloc(1, sizeof(VJProfiler));
    if (profiler) {
        profiler->enabled = true;
        profiler->track_memory = false;
        profiler->start_time_ns = get_time_ns();
    }
    return profiler;
}

void vj_profiler_destroy_impl(VJProfiler* profiler) {
    if (profiler) {
        // Don't free global profiler through this
        if (profiler == g_profiler) {
            g_profiler = nullptr;
        }
        vj_diagnostics_profile_source_release(profiler);
        vj_heap_free(profiler);
    }
}

void vj_profiler_reset_impl(VJProfiler* profiler) {
    if (!profiler) return;
    
    profiler->entry_count = 0;
    profiler->scope_depth = 0;
    profiler->current_memory = 0;
    profiler->peak_memory = 0;
    profiler->total_allocations = 0;
    profiler->total_frees = 0;
    profiler->start_time_ns = get_time_ns();
}

void vj_profiler_set_enabled_impl(VJProfiler* profiler, bool enabled) {
    if (profiler) {
        profiler->enabled = enabled;
    }
}

void vj_profiler_set_memory_tracking_impl(VJProfiler* profiler, bool enabled) {
    if (profiler) {
        profiler->track_memory = enabled;
    }
}

// ============================================================================
// Timing Functions
// ============================================================================

void vj_profiler_start_impl(VJProfiler* profiler, const char* name) {
    if (!profiler || !profiler->enabled || !name) return;

    size_t const index = find_or_create_entry(profiler, name);
    if (index == (size_t)-1) return;
    
    // Push to scope stack
    if (profiler->scope_depth < VJ_PROFILER_MAX_DEPTH) {
        VJProfileScope* scope = &profiler->scope_stack[profiler->scope_depth++];
        scope->name = name;
        scope->start_time_ns = get_time_ns();
        scope->entry_index = index;
        emit_profile_event(profiler, VJ_DIAGNOSTICS_PROFILE_SCOPE_ENTER,
                           scope->start_time_ns, 0, 0, name);
    }
}

void vj_profiler_stop_impl(VJProfiler* profiler, const char* name) {
    if (!profiler || !profiler->enabled || !name) return;
    if (profiler->scope_depth == 0) return;

    uint64_t const end_time = get_time_ns();

    // Find matching scope on stack
    for (size_t i = profiler->scope_depth; i > 0; i--) {
        VJProfileScope const* scope = &profiler->scope_stack[i - 1];
        if (strcmp(scope->name, name) == 0) {
            uint64_t const elapsed = end_time - scope->start_time_ns;
            VJProfileEntry* entry = &profiler->entries[scope->entry_index];
            
            entry->call_count++;
            entry->total_time_ns += elapsed;
            entry->min_time_ns = std::min(elapsed, entry->min_time_ns);
            entry->max_time_ns = std::max(elapsed, entry->max_time_ns);

            // Calculate self time (exclude child scopes)
            entry->self_time_ns += elapsed;
            
            // Pop from stack
            profiler->scope_depth = i - 1;
            
            // Subtract elapsed from parent's self time
            if (profiler->scope_depth > 0) {
                VJProfileScope const* parent = &profiler->scope_stack[profiler->scope_depth - 1];
                profiler->entries[parent->entry_index].self_time_ns -= elapsed;
            }
            emit_profile_event(profiler, VJ_DIAGNOSTICS_PROFILE_SCOPE_EXIT,
                               end_time, elapsed, 0, name);
            return;
        }
    }
}

size_t vj_profiler_scope_enter_impl(VJProfiler* profiler, const char* name) {
    if (!profiler || !profiler->enabled || !name) return (size_t)-1;

    size_t const index = find_or_create_entry(profiler, name);
    if (index == (size_t)-1) return index;
    
    if (profiler->scope_depth < VJ_PROFILER_MAX_DEPTH) {
        VJProfileScope* scope = &profiler->scope_stack[profiler->scope_depth++];
        scope->name = name;
        scope->start_time_ns = get_time_ns();
        scope->entry_index = index;
        emit_profile_event(profiler, VJ_DIAGNOSTICS_PROFILE_SCOPE_ENTER,
                           scope->start_time_ns, 0, 0, name);
    }
    
    return index;
}

void vj_profiler_scope_exit_impl(VJProfiler* profiler) {
    if (!profiler || !profiler->enabled || profiler->scope_depth == 0) return;

    uint64_t const end_time = get_time_ns();
    VJProfileScope const* scope = &profiler->scope_stack[--profiler->scope_depth];

    uint64_t const elapsed = end_time - scope->start_time_ns;
    VJProfileEntry* entry = &profiler->entries[scope->entry_index];
    
    entry->call_count++;
    entry->total_time_ns += elapsed;
    entry->min_time_ns = std::min(elapsed, entry->min_time_ns);
    entry->max_time_ns = std::max(elapsed, entry->max_time_ns);
    entry->self_time_ns += elapsed;
    
    // Subtract from parent's self time
    if (profiler->scope_depth > 0) {
        VJProfileScope const* parent = &profiler->scope_stack[profiler->scope_depth - 1];
        profiler->entries[parent->entry_index].self_time_ns -= elapsed;
    }
    emit_profile_event(profiler, VJ_DIAGNOSTICS_PROFILE_SCOPE_EXIT,
                       end_time, elapsed, 0, scope->name);
}

uint64_t vj_profiler_timestamp_ns_impl(void) {
    return get_time_ns();
}

// ============================================================================
// Memory Tracking
// ============================================================================

void vj_profiler_alloc_impl(VJProfiler* profiler, size_t size) {
    if (!profiler || !profiler->track_memory) return;
    
    profiler->current_memory += size;
    profiler->total_allocations++;

    profiler->peak_memory = std::max(profiler->current_memory, profiler->peak_memory);

    // Track in current scope
    if (profiler->scope_depth > 0) {
        VJProfileScope const* scope = &profiler->scope_stack[profiler->scope_depth - 1];
        VJProfileEntry* entry = &profiler->entries[scope->entry_index];
        entry->memory_allocated += size;
        entry->peak_memory =
            std::max(entry->memory_allocated - entry->memory_freed, entry->peak_memory);
    }
    emit_profile_event(profiler, VJ_DIAGNOSTICS_PROFILE_MEMORY_ALLOC,
                       get_time_ns(), 0, size, nullptr);
}

void vj_profiler_free_impl(VJProfiler* profiler, size_t size) {
    if (!profiler || !profiler->track_memory) return;
    
    if (size <= profiler->current_memory) {
        profiler->current_memory -= size;
    } else {
        profiler->current_memory = 0;
    }
    profiler->total_frees++;
    
    // Track in current scope
    if (profiler->scope_depth > 0) {
        VJProfileScope const* scope = &profiler->scope_stack[profiler->scope_depth - 1];
        profiler->entries[scope->entry_index].memory_freed += size;
    }
    emit_profile_event(profiler, VJ_DIAGNOSTICS_PROFILE_MEMORY_FREE,
                       get_time_ns(), 0, size, nullptr);
}

// ============================================================================
// Utility Functions
// ============================================================================

const char* vj_profiler_format_time_impl(uint64_t ns, char* buffer, size_t size) {
    if (!buffer || size == 0) return "";
    
    if (ns < 1000) {
        snprintf(buffer, size, "%llu ns", (unsigned long long)ns);
    } else if (ns < 1000000) {
        snprintf(buffer, size, "%.2f µs", static_cast<double>(ns) / 1000.0);
    } else if (ns < 1000000000) {
        snprintf(buffer, size, "%.2f ms", static_cast<double>(ns) / 1000000.0);
    } else {
        snprintf(buffer, size, "%.2f s", static_cast<double>(ns) / 1000000000.0);
    }
    return buffer;
}

const char* vj_profiler_format_memory_impl(size_t bytes, char* buffer, size_t size) {
    if (!buffer || size == 0) return "";
    
    if (bytes < 1024) {
        snprintf(buffer, size, "%zu B", bytes);
    } else if (bytes < size_t{1024} * 1024) {
        snprintf(buffer, size, "%.2f KB", static_cast<double>(bytes) / 1024.0);
    } else if (bytes < size_t{1024} * 1024 * 1024) {
        snprintf(buffer, size, "%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else {
        snprintf(buffer, size, "%.2f GB", static_cast<double>(bytes) /
                                             (1024.0 * 1024.0 * 1024.0));
    }
    return buffer;
}

// ============================================================================
// Reporting
// ============================================================================

static int compare_by_total_time(const void* a, const void* b) {
    const VJProfileEntry* ea = (const VJProfileEntry*)a;
    const VJProfileEntry* eb = (const VJProfileEntry*)b;
    if (eb->total_time_ns > ea->total_time_ns) return 1;
    if (eb->total_time_ns < ea->total_time_ns) return -1;
    return 0;
}

static int compare_by_calls(const void* a, const void* b) {
    const VJProfileEntry* ea = (const VJProfileEntry*)a;
    const VJProfileEntry* eb = (const VJProfileEntry*)b;
    if (eb->call_count > ea->call_count) return 1;
    if (eb->call_count < ea->call_count) return -1;
    return 0;
}

static int compare_by_self_time(const void* a, const void* b) {
    const VJProfileEntry* ea = (const VJProfileEntry*)a;
    const VJProfileEntry* eb = (const VJProfileEntry*)b;
    if (eb->self_time_ns > ea->self_time_ns) return 1;
    if (eb->self_time_ns < ea->self_time_ns) return -1;
    return 0;
}

static int compare_by_name(const void* a, const void* b) {
    const VJProfileEntry* ea = (const VJProfileEntry*)a;
    const VJProfileEntry* eb = (const VJProfileEntry*)b;
    return strcmp(ea->name, eb->name);
}

static int compare_by_avg_time(const void* a, const void* b) {
    const VJProfileEntry* ea = (const VJProfileEntry*)a;
    const VJProfileEntry* eb = (const VJProfileEntry*)b;
    uint64_t const avg_a = ea->call_count > 0 ? ea->total_time_ns / ea->call_count : 0;
    uint64_t const avg_b = eb->call_count > 0 ? eb->total_time_ns / eb->call_count : 0;
    if (avg_b > avg_a) return 1;
    if (avg_b < avg_a) return -1;
    return 0;
}

static int compare_by_max_time(const void* a, const void* b) {
    const VJProfileEntry* ea = (const VJProfileEntry*)a;
    const VJProfileEntry* eb = (const VJProfileEntry*)b;
    if (eb->max_time_ns > ea->max_time_ns) return 1;
    if (eb->max_time_ns < ea->max_time_ns) return -1;
    return 0;
}

static void report_text(VJProfiler* profiler, FILE* output) {
    char time_buf[64];
    char mem_buf[64];

    uint64_t const total_time = get_time_ns() - profiler->start_time_ns;

    fprintf(output, "\n");
    fprintf(output, "╔══════════════════════════════════════════════════════════════════════════════╗\n");
    fprintf(output, "║                           VJ PROFILER REPORT                                 ║\n");
    fprintf(output, "╠══════════════════════════════════════════════════════════════════════════════╣\n");
    fprintf(output, "║ Total Time: %-65s║\n", vj_profiler_format_time_impl(total_time, time_buf, sizeof(time_buf)));
    fprintf(output, "║ Peak Memory: %-64s║\n", vj_profiler_format_memory_impl(profiler->peak_memory, mem_buf, sizeof(mem_buf)));
    fprintf(output, "║ Total Allocations: %-58zu║\n", profiler->total_allocations);
    fprintf(output, "╠══════════════════════════════════════════════════════════════════════════════╣\n");
    fprintf(output, "║ %-30s %8s %12s %12s %12s ║\n", "Name", "Calls", "Total", "Self", "Avg");
    fprintf(output, "╠══════════════════════════════════════════════════════════════════════════════╣\n");
    
    for (size_t i = 0; i < profiler->entry_count; i++) {
        VJProfileEntry* e = &profiler->entries[i];
        char total_buf[32];
        char self_buf[32];
        char avg_buf[32];
        uint64_t const avg = e->call_count > 0 ? e->total_time_ns / e->call_count : 0;

        // Truncate name if too long
        char name[31];
        strncpy(name, e->name, 30);
        name[30] = '\0';
        
        fprintf(output, "║ %-30s %8llu %12s %12s %12s ║\n",
                name,
                (unsigned long long)e->call_count,
                vj_profiler_format_time_impl(e->total_time_ns, total_buf, sizeof(total_buf)),
                vj_profiler_format_time_impl(e->self_time_ns, self_buf, sizeof(self_buf)),
                vj_profiler_format_time_impl(avg, avg_buf, sizeof(avg_buf)));
    }
    
    fprintf(output, "╚══════════════════════════════════════════════════════════════════════════════╝\n");
}

static void report_csv(VJProfiler* profiler, FILE* output) {
    fprintf(output, "name,calls,total_ns,self_ns,avg_ns,min_ns,max_ns,mem_alloc,mem_free\n");
    
    for (size_t i = 0; i < profiler->entry_count; i++) {
        VJProfileEntry* e = &profiler->entries[i];
        uint64_t const avg = e->call_count > 0 ? e->total_time_ns / e->call_count : 0;
        uint64_t const min = e->min_time_ns == UINT64_MAX ? 0 : e->min_time_ns;

        fprintf(output, "\"%s\",%llu,%llu,%llu,%llu,%llu,%llu,%zu,%zu\n",
                e->name,
                (unsigned long long)e->call_count,
                (unsigned long long)e->total_time_ns,
                (unsigned long long)e->self_time_ns,
                (unsigned long long)avg,
                (unsigned long long)min,
                (unsigned long long)e->max_time_ns,
                e->memory_allocated,
                e->memory_freed);
    }
}

static void report_json(VJProfiler* profiler, FILE* output) {
    uint64_t const total_time = get_time_ns() - profiler->start_time_ns;

    fprintf(output, "{\n");
    fprintf(output, "  \"total_time_ns\": %llu,\n", (unsigned long long)total_time);
    fprintf(output, "  \"peak_memory\": %zu,\n", profiler->peak_memory);
    fprintf(output, "  \"total_allocations\": %zu,\n", profiler->total_allocations);
    fprintf(output, "  \"entries\": [\n");
    
    for (size_t i = 0; i < profiler->entry_count; i++) {
        VJProfileEntry* e = &profiler->entries[i];
        uint64_t const avg = e->call_count > 0 ? e->total_time_ns / e->call_count : 0;
        uint64_t const min = e->min_time_ns == UINT64_MAX ? 0 : e->min_time_ns;

        fprintf(output, "    {\n");
        fprintf(output, "      \"name\": \"%s\",\n", e->name);
        fprintf(output, "      \"calls\": %llu,\n", (unsigned long long)e->call_count);
        fprintf(output, "      \"total_ns\": %llu,\n", (unsigned long long)e->total_time_ns);
        fprintf(output, "      \"self_ns\": %llu,\n", (unsigned long long)e->self_time_ns);
        fprintf(output, "      \"avg_ns\": %llu,\n", (unsigned long long)avg);
        fprintf(output, "      \"min_ns\": %llu,\n", (unsigned long long)min);
        fprintf(output, "      \"max_ns\": %llu,\n", (unsigned long long)e->max_time_ns);
        fprintf(output, "      \"memory_allocated\": %zu,\n", e->memory_allocated);
        fprintf(output, "      \"memory_freed\": %zu\n", e->memory_freed);
        fprintf(output, "    }%s\n", (i < profiler->entry_count - 1) ? "," : "");
    }
    
    fprintf(output, "  ]\n");
    fprintf(output, "}\n");
}

static void report_flamegraph(VJProfiler* profiler, FILE* output) {
    // Output folded stacks format for flamegraph.pl
    for (size_t i = 0; i < profiler->entry_count; i++) {
        VJProfileEntry* e = &profiler->entries[i];
        // Each line: stack;frame count
        fprintf(output, "%s %llu\n", e->name, (unsigned long long)(e->self_time_ns / 1000));
    }
}

void vj_profiler_report_impl(VJProfiler* profiler, FILE* output, VJProfileFormat format) {
    if (!profiler || !output) return;
    
    switch (format) {
        case VJProfileFormat::VJ_PROFILE_FORMAT_TEXT:
            report_text(profiler, output);
            break;
        case VJProfileFormat::VJ_PROFILE_FORMAT_CSV:
            report_csv(profiler, output);
            break;
        case VJProfileFormat::VJ_PROFILE_FORMAT_JSON:
            report_json(profiler, output);
            break;
        case VJProfileFormat::VJ_PROFILE_FORMAT_FLAMEGRAPH:
            report_flamegraph(profiler, output);
            break;
    }
}

void vj_profiler_report_sorted_impl(VJProfiler* profiler, FILE* output, 
                                VJProfileFormat format, VJProfileSortOrder sort_order) {
    if (!profiler || !output) return;
    
    // Make a copy for sorting
    VJProfileEntry* sorted = (VJProfileEntry*)vj_heap_alloc(profiler->entry_count * sizeof(VJProfileEntry));
    if (!sorted) {
        vj_profiler_report_impl(profiler, output, format);
        return;
    }
    
    memcpy(sorted, profiler->entries, profiler->entry_count * sizeof(VJProfileEntry));
    
    int (*compare_func)(const void*, const void*) = nullptr;
    switch (sort_order) {
        case VJProfileSortOrder::VJ_PROFILE_SORT_NAME:       compare_func = compare_by_name; break;
        case VJProfileSortOrder::VJ_PROFILE_SORT_CALLS:      compare_func = compare_by_calls; break;
        case VJProfileSortOrder::VJ_PROFILE_SORT_TOTAL_TIME: compare_func = compare_by_total_time; break;
        case VJProfileSortOrder::VJ_PROFILE_SORT_SELF_TIME:  compare_func = compare_by_self_time; break;
        case VJProfileSortOrder::VJ_PROFILE_SORT_AVG_TIME:   compare_func = compare_by_avg_time; break;
        case VJProfileSortOrder::VJ_PROFILE_SORT_MAX_TIME:   compare_func = compare_by_max_time; break;
        default:                         compare_func = compare_by_total_time; break;
    }
    
    qsort(sorted, profiler->entry_count, sizeof(VJProfileEntry), compare_func);
    
    // Temporarily swap entries for reporting
    VJProfileEntry const* original = profiler->entries;
    memcpy(profiler->entries, sorted, profiler->entry_count * sizeof(VJProfileEntry));
    
    vj_profiler_report_impl(profiler, output, format);
    
    memcpy(profiler->entries, original, profiler->entry_count * sizeof(VJProfileEntry));
    vj_heap_free(sorted);
}

bool vj_profiler_report_to_file_impl(VJProfiler* profiler, const char* path, 
                                 VJProfileFormat format) {
    if (!profiler || !path) return false;

    vj::utils::FileHandle file(path, "w");
    if (!file) return false;

    vj_profiler_report_impl(profiler, file.get(), format);
    return true;
}

const VJProfileEntry* vj_profiler_get_entry_impl(VJProfiler* profiler, const char* name) {
    if (!profiler || !name) return nullptr;
    
    for (size_t i = 0; i < profiler->entry_count; i++) {
        if (strcmp(profiler->entries[i].name, name) == 0) {
            return &profiler->entries[i];
        }
    }
    return nullptr;
}

const VJProfileEntry* vj_profiler_get_entry_at_impl(VJProfiler* profiler, size_t index) {
    if (!profiler || index >= profiler->entry_count) return nullptr;
    return &profiler->entries[index];
}

size_t vj_profiler_entry_count_impl(VJProfiler* profiler) {
    return profiler ? profiler->entry_count : 0;
}

// ============================================================================
// External Tool Integration
// ============================================================================

bool vj_profiler_external_detected_impl(void) {
    // Check for common profiler environment variables
    if (vj_platform_getenv("DYLD_INSERT_LIBRARIES")) return true;  // macOS instrumentation
    if (vj_platform_getenv("LD_PRELOAD")) return true;             // Linux preload (valgrind, etc.)
    if (vj_platform_getenv("PERF_BUILDID_DIR")) return true;       // perf
    if (vj_platform_getenv("INSTRUMENTS_PAUSED")) return true;     // Xcode Instruments
    return false;
}

const char* vj_profiler_external_name_impl(void) {
    if (vj_platform_getenv("INSTRUMENTS_PAUSED")) return "Instruments";
    if (vj_platform_getenv("PERF_BUILDID_DIR")) return "perf";
    if (vj_platform_getenv("DYLD_INSERT_LIBRARIES")) return "dyld-instrumentation";
    if (vj_platform_getenv("LD_PRELOAD")) return "ld-preload";
    return nullptr;
}

void vj_profiler_marker_impl(const char* name) {
    // This is a no-op that external profilers can hook into
    // Using volatile to prevent optimization
    volatile const char* marker_name = name;
    (void)marker_name;
}

}  // namespace vj::utils
