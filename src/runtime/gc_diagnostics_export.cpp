/**
 * @file gc_diagnostics_export.cpp
 * @brief Structured JSON export for GC diagnostics (VJLANG-LT-023.4).
 *
 * Kept separate from gc_diagnostics.cpp so native-link archives can include
 * the formatter without pulling VM/GC object-file dependencies.
 */

#include "vj/runtime/gc_diagnostics_export_impl.hpp"
#include "vj/gc_diagnostics.hpp"

#include <cstdio>
#include <cstring>

namespace vj::runtime {

size_t gc_diagnostics_format_json_impl(const VjGcDiagnosticSnapshot* snap, char* buf, size_t buf_size) {
    VjGcDiagnosticSnapshot empty;
    std::memset(&empty, 0, sizeof(empty));
    const VjGcDiagnosticSnapshot* s = snap ? snap : &empty;
    const char* collecting = s->is_collecting ? "true" : "false";
    int const written =
        std::snprintf(buf, buf_size,
                      "{"
                      "\"schema\":\"" VJ_GC_DIAGNOSTIC_SCHEMA
                      "\","
                      "\"heapBytes\":%zu,"
                      "\"peakHeapBytes\":%zu,"
                      "\"liveObjects\":%zu,"
                      "\"totalAllocatedBytes\":%zu,"
                      "\"totalFreedBytes\":%zu,"
                      "\"objectsAllocated\":%zu,"
                      "\"objectsFreed\":%zu,"
                      "\"gcCycles\":%zu,"
                      "\"totalGcTimeUs\":%llu,"
                      "\"lastGcTimeUs\":%llu,"
                      "\"incrementalSteps\":%zu,"
                      "\"incrementalCycles\":%zu,"
                      "\"totalIncrementalTimeUs\":%llu,"
                      "\"isCollecting\":%s,"
                      "\"allocationRateBytesPerSec\":%zu,"
                      "\"rootCount\":%zu,"
                      "\"rootStackCount\":%zu,"
                      "\"rootGlobalCount\":%zu,"
                      "\"rootTempCount\":%zu,"
                      "\"rootReturnedCount\":%zu,"
                      "\"finalizersInvoked\":%zu"
                      "}",
                      s->heap_bytes, s->peak_heap_bytes, s->live_objects, s->total_allocated_bytes,
                      s->total_freed_bytes, s->objects_allocated, s->objects_freed, s->gc_cycles,
                      (unsigned long long)s->total_gc_time_us,
                      (unsigned long long)s->last_gc_time_us, s->incremental_steps,
                      s->incremental_cycles, (unsigned long long)s->total_incremental_time_us,
                      collecting, s->allocation_rate_bytes_per_sec, s->root_count, s->root_stack,
                      s->root_global, s->root_temp, s->root_returned, s->finalizers_invoked);
    if (written < 0) {
        return 0;
    }
    return static_cast<size_t>(written);
}

}  // namespace vj::runtime
