/**
 * @file gc_diagnostics.h
 * @brief Stable GC diagnostic snapshot and metric IDs (VJLANG-LT-023.3).
 *
 * Product tooling may read these scalars. Collector pointer layouts remain
 * internal (VJLANG-LT-023.2). Hard-real-time pause bounds are never implied.
 */

#ifndef VJ_GC_DIAGNOSTICS_HPP
#define VJ_GC_DIAGNOSTICS_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/platform.hpp"

/* Metric IDs for _gc_metric / vj_gc_metric. */
enum {
    VJ_GC_METRIC_HEAP_BYTES = 1,
    VJ_GC_METRIC_PEAK_HEAP_BYTES = 2,
    VJ_GC_METRIC_LIVE_OBJECTS = 3,
    VJ_GC_METRIC_TOTAL_ALLOCATED_BYTES = 4,
    VJ_GC_METRIC_TOTAL_FREED_BYTES = 5,
    VJ_GC_METRIC_OBJECTS_ALLOCATED = 6,
    VJ_GC_METRIC_OBJECTS_FREED = 7,
    VJ_GC_METRIC_GC_CYCLES = 8,
    VJ_GC_METRIC_TOTAL_GC_TIME_US = 9,
    VJ_GC_METRIC_LAST_GC_TIME_US = 10,
    VJ_GC_METRIC_INCREMENTAL_STEPS = 11,
    VJ_GC_METRIC_INCREMENTAL_CYCLES = 12,
    VJ_GC_METRIC_TOTAL_INCREMENTAL_TIME_US = 13,
    VJ_GC_METRIC_IS_COLLECTING = 14,
    VJ_GC_METRIC_ALLOCATION_RATE_BYTES_PER_SEC = 15,
    VJ_GC_METRIC_ROOT_COUNT = 16,
    VJ_GC_METRIC_ROOT_STACK = 17,
    VJ_GC_METRIC_ROOT_GLOBAL = 18,
    VJ_GC_METRIC_ROOT_TEMP = 19,
    VJ_GC_METRIC_ROOT_RETURNED = 20,
    VJ_GC_METRIC_FINALIZERS_INVOKED = 21
};

struct VjGcDiagnosticSnapshot {
    size_t heap_bytes;
    size_t peak_heap_bytes;
    size_t live_objects;
    size_t total_allocated_bytes;
    size_t total_freed_bytes;
    size_t objects_allocated;
    size_t objects_freed;
    size_t gc_cycles;
    uint64_t total_gc_time_us;
    uint64_t last_gc_time_us;
    size_t incremental_steps;
    size_t incremental_cycles;
    uint64_t total_incremental_time_us;
    bool is_collecting;
    size_t allocation_rate_bytes_per_sec; /* lifetime average */
    size_t root_count;
    size_t root_stack;
    size_t root_global;
    size_t root_temp;
    size_t root_returned;
    size_t finalizers_invoked;
};

struct VjVM;
struct GC;

VJ_API void vj_gc_diagnostics_note_alloc(size_t bytes);
VJ_API void vj_gc_diagnostics_note_free(size_t bytes);
VJ_API void vj_gc_diagnostics_set_collecting(bool collecting);
VJ_API void vj_gc_diagnostics_note_gc_cycle(uint64_t duration_us);
VJ_API void vj_gc_diagnostics_note_finalizer(void);

VJ_API void vj_gc_diagnostics_fill_from_vm(struct VjVM* vm, VjGcDiagnosticSnapshot* out);
VJ_API void vj_gc_diagnostics_fill_from_gc(const struct GC* gc, VjGcDiagnosticSnapshot* out);
VJ_API int64_t vj_gc_diagnostics_metric(const VjGcDiagnosticSnapshot* snap, int64_t metric_id);

/* Schema id for structured benchmark/bug-report export (VJLANG-LT-023.4). */
#define VJ_GC_DIAGNOSTIC_SCHEMA "vj.gc.diagnostic.v1"

/**
 * Format a diagnostic snapshot as a single-line JSON object into buf.
 * Returns bytes that would be written excluding NUL (like snprintf).
 * On success with buf_size > needed, buf is NUL-terminated.
 * Pass buf=NULL or buf_size=0 to query required size.
 */
VJ_API size_t vj_gc_diagnostics_format_json(const VjGcDiagnosticSnapshot* snap, char* buf, size_t buf_size);

#endif /* VJ_GC_DIAGNOSTICS_H */
