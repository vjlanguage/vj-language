/**
 * @file gc_diagnostics.cpp
 * @brief Shared GC diagnostic counters and snapshot fill (VJLANG-LT-023.3).
 */

#include "vj/runtime/gc_diagnostics_impl.hpp"

#include "vj/gc_diagnostics.hpp"
#include "vj/gc.hpp"
#include "vj/value.hpp"
#include "vj/value_gc_impl.hpp"
#include "vj/vm.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>

#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak)) size_t vj_get_bytes_allocated(void) {
    return 0;
}
__attribute__((weak)) bool vj_gc_is_registered_object_any(const VjObj*) {
    return false;
}
#endif

namespace vj::vm {
#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak)) bool vj_gc_heap_live_stats_impl(const VjVM*, size_t*, size_t*) {
    return false;
}
__attribute__((weak)) bool vj_gc_heap_process_live_object_count_impl(size_t*) {
    return false;
}
#endif
}  // namespace vj::vm

namespace vj::runtime {

namespace {

std::atomic<size_t> g_total_allocated_bytes{0};
std::atomic<size_t> g_total_freed_bytes{0};
std::atomic<size_t> g_objects_allocated{0};
std::atomic<size_t> g_objects_freed{0};
std::atomic<size_t> g_peak_heap_bytes{0};
std::atomic<size_t> g_gc_cycles{0};
std::atomic<uint64_t> g_total_gc_time_us{0};
std::atomic<uint64_t> g_last_gc_time_us{0};
std::atomic<size_t> g_finalizers_invoked{0};
std::atomic<bool> g_collecting{false};
std::atomic<uint64_t> g_start_us{0};

uint64_t now_us(void) {
    using clock = std::chrono::steady_clock;
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                     clock::now().time_since_epoch())
                                     .count());
}

void ensure_start(void) {
    if (g_start_us.load(std::memory_order_relaxed) != 0) {
        return;
    }
    uint64_t expected = 0;
    g_start_us.compare_exchange_strong(expected, now_us(), std::memory_order_relaxed);
}

void update_peak_heap_bytes(size_t current) {
    size_t peak = g_peak_heap_bytes.load(std::memory_order_relaxed);
    while (peak < current &&
           !g_peak_heap_bytes.compare_exchange_weak(
               peak, current, std::memory_order_relaxed, std::memory_order_relaxed)) {
    }
}

size_t current_heap_bytes(void) {
    return vj_get_bytes_allocated();
}

size_t process_live_object_count_snapshot(void) {
    size_t count = 0;
    return vj::vm::vj_gc_heap_process_live_object_count_impl(&count) ? count : 0;
}

size_t allocation_rate(size_t total_allocated) {
    ensure_start();
    uint64_t const elapsed = now_us() - g_start_us.load(std::memory_order_relaxed);
    if (elapsed == 0) {
        return 0;
    }
    return static_cast<size_t>((total_allocated * 1000000ULL) / elapsed);
}

}  // namespace

void gc_diagnostics_note_alloc_impl(size_t bytes) {
    ensure_start();
    g_total_allocated_bytes.fetch_add(bytes, std::memory_order_relaxed);
    g_objects_allocated.fetch_add(1, std::memory_order_relaxed);
    update_peak_heap_bytes(current_heap_bytes());
}

void gc_diagnostics_note_free_impl(size_t bytes) {
    g_total_freed_bytes.fetch_add(bytes, std::memory_order_relaxed);
    g_objects_freed.fetch_add(1, std::memory_order_relaxed);
}

void gc_diagnostics_set_collecting_impl(bool collecting) {
    g_collecting.store(collecting, std::memory_order_relaxed);
}

void gc_diagnostics_note_gc_cycle_impl(uint64_t duration_us) {
    g_gc_cycles.fetch_add(1, std::memory_order_relaxed);
    g_last_gc_time_us.store(duration_us, std::memory_order_relaxed);
    g_total_gc_time_us.fetch_add(duration_us, std::memory_order_relaxed);
}

void gc_diagnostics_note_finalizer_impl(void) {
    g_finalizers_invoked.fetch_add(1, std::memory_order_relaxed);
}

void gc_diagnostics_fill_from_vm_impl(VjVM* vm, VjGcDiagnosticSnapshot* out) {
    if (!out) {
        return;
    }
    std::memset(out, 0, sizeof(*out));
    size_t owner_heap_bytes = 0;
    size_t owner_live_objects = 0;
    const bool has_owner_heap_stats =
        vm && vj::vm::vj_gc_heap_live_stats_impl(vm, &owner_heap_bytes, &owner_live_objects);
    out->heap_bytes = has_owner_heap_stats ? owner_heap_bytes : current_heap_bytes();
    out->peak_heap_bytes = g_peak_heap_bytes.load(std::memory_order_relaxed);
    out->peak_heap_bytes = std::max(out->heap_bytes, out->peak_heap_bytes);
    out->live_objects = has_owner_heap_stats
        ? owner_live_objects : process_live_object_count_snapshot();
    out->total_allocated_bytes = g_total_allocated_bytes.load(std::memory_order_relaxed);
    out->total_freed_bytes = g_total_freed_bytes.load(std::memory_order_relaxed);
    out->objects_allocated = g_objects_allocated.load(std::memory_order_relaxed);
    out->objects_freed = g_objects_freed.load(std::memory_order_relaxed);
    out->gc_cycles = vm ? vm->gc_collections : g_gc_cycles.load(std::memory_order_relaxed);
    out->gc_cycles = std::max(g_gc_cycles.load(std::memory_order_relaxed), out->gc_cycles);
    out->total_gc_time_us = g_total_gc_time_us.load(std::memory_order_relaxed);
    out->last_gc_time_us = g_last_gc_time_us.load(std::memory_order_relaxed);
    out->incremental_steps = 0;
    out->incremental_cycles = 0;
    out->total_incremental_time_us = 0;
    out->is_collecting = g_collecting.load(std::memory_order_relaxed);
    out->allocation_rate_bytes_per_sec = allocation_rate(out->total_allocated_bytes);
    out->finalizers_invoked = g_finalizers_invoked.load(std::memory_order_relaxed);

    if (!vm) {
        return;
    }

    size_t stack_roots = 0;
    for (VjValue const* slot = vm->stack.value_stack.values; slot < vm->stack.value_stack.top;
         slot++) {
        if (vj_is_obj(*slot)) {
            ++stack_roots;
        }
    }
    size_t global_roots = 0;
    for (size_t i = 0; i < vm->globals.capacity; i++) {
        VjGlobal const* g = &vm->globals.entries[i];
        if (g->name && g->cell && vj_is_obj(*g->cell)) {
            ++global_roots;
        }
    }
    size_t returned_roots = 0;
    for (size_t i = 0; i < vm->returned_root_count; ++i) {
        if (vj_is_obj(vm->returned_roots[i])) {
            ++returned_roots;
        }
    }
    out->root_stack = stack_roots;
    out->root_global = global_roots;
    out->root_temp = 0;
    out->root_returned = returned_roots;
    out->root_count = stack_roots + global_roots + returned_roots;
}

void gc_diagnostics_fill_from_gc_impl(const GC* gc, VjGcDiagnosticSnapshot* out) {
    if (!out) {
        return;
    }
    std::memset(out, 0, sizeof(*out));
    if (!gc) {
        return;
    }
    GCStats const stats = gc_get_stats(gc);
    out->heap_bytes = stats.current_heap_size;
    out->peak_heap_bytes = stats.peak_heap_size;
    out->live_objects = stats.live_objects;
    out->total_allocated_bytes = stats.total_allocated;
    out->total_freed_bytes = stats.total_freed;
    out->objects_allocated = stats.objects_allocated;
    out->objects_freed = stats.objects_freed;
    out->gc_cycles = stats.gc_count;
    out->total_gc_time_us = stats.total_gc_time_us;
    out->last_gc_time_us = stats.last_gc_time_us;
    out->incremental_steps = stats.incremental_steps;
    out->incremental_cycles = stats.incremental_cycles;
    out->total_incremental_time_us = stats.total_incremental_time_us;
    out->is_collecting = gc_is_collecting(gc);
    out->allocation_rate_bytes_per_sec = allocation_rate(stats.total_allocated);
    out->finalizers_invoked = g_finalizers_invoked.load(std::memory_order_relaxed);

    size_t stack = 0;
    size_t global = 0;
    size_t temp = 0;
    for (const GCRoot* root = gc->roots; root; root = root->next) {
        if (root->type == GC_ROOT_STACK) {
            ++stack;
        } else if (root->type == GC_ROOT_GLOBAL) {
            ++global;
        } else {
            ++temp;
        }
    }
    out->root_stack = stack;
    out->root_global = global;
    out->root_temp = temp;
    out->root_returned = 0;
    out->root_count = stack + global + temp;
}

int64_t gc_diagnostics_metric_impl(const VjGcDiagnosticSnapshot* snap, int64_t metric_id) {
    if (!snap) {
        return -1;
    }
    switch (metric_id) {
        case VJ_GC_METRIC_HEAP_BYTES:
            return static_cast<int64_t>(snap->heap_bytes);
        case VJ_GC_METRIC_PEAK_HEAP_BYTES:
            return static_cast<int64_t>(snap->peak_heap_bytes);
        case VJ_GC_METRIC_LIVE_OBJECTS:
            return static_cast<int64_t>(snap->live_objects);
        case VJ_GC_METRIC_TOTAL_ALLOCATED_BYTES:
            return static_cast<int64_t>(snap->total_allocated_bytes);
        case VJ_GC_METRIC_TOTAL_FREED_BYTES:
            return static_cast<int64_t>(snap->total_freed_bytes);
        case VJ_GC_METRIC_OBJECTS_ALLOCATED:
            return static_cast<int64_t>(snap->objects_allocated);
        case VJ_GC_METRIC_OBJECTS_FREED:
            return static_cast<int64_t>(snap->objects_freed);
        case VJ_GC_METRIC_GC_CYCLES:
            return static_cast<int64_t>(snap->gc_cycles);
        case VJ_GC_METRIC_TOTAL_GC_TIME_US:
            return static_cast<int64_t>(snap->total_gc_time_us);
        case VJ_GC_METRIC_LAST_GC_TIME_US:
            return static_cast<int64_t>(snap->last_gc_time_us);
        case VJ_GC_METRIC_INCREMENTAL_STEPS:
            return static_cast<int64_t>(snap->incremental_steps);
        case VJ_GC_METRIC_INCREMENTAL_CYCLES:
            return static_cast<int64_t>(snap->incremental_cycles);
        case VJ_GC_METRIC_TOTAL_INCREMENTAL_TIME_US:
            return static_cast<int64_t>(snap->total_incremental_time_us);
        case VJ_GC_METRIC_IS_COLLECTING:
            return snap->is_collecting ? 1 : 0;
        case VJ_GC_METRIC_ALLOCATION_RATE_BYTES_PER_SEC:
            return static_cast<int64_t>(snap->allocation_rate_bytes_per_sec);
        case VJ_GC_METRIC_ROOT_COUNT:
            return static_cast<int64_t>(snap->root_count);
        case VJ_GC_METRIC_ROOT_STACK:
            return static_cast<int64_t>(snap->root_stack);
        case VJ_GC_METRIC_ROOT_GLOBAL:
            return static_cast<int64_t>(snap->root_global);
        case VJ_GC_METRIC_ROOT_TEMP:
            return static_cast<int64_t>(snap->root_temp);
        case VJ_GC_METRIC_ROOT_RETURNED:
            return static_cast<int64_t>(snap->root_returned);
        case VJ_GC_METRIC_FINALIZERS_INVOKED:
            return static_cast<int64_t>(snap->finalizers_invoked);
        default:
            return -1;
    }
}

}  // namespace vj::runtime
