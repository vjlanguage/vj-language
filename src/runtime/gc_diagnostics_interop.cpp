/**
 * @file gc_diagnostics_interop.cpp
 * @brief C ABI bridge for the C++20 GC diagnostics implementation.
 */

#include "vj/runtime/gc_diagnostics_impl.hpp"

#include "vj/gc_diagnostics.hpp"

void vj_gc_diagnostics_note_alloc(size_t bytes) {
    vj::runtime::gc_diagnostics_note_alloc_impl(bytes);
}

void vj_gc_diagnostics_note_free(size_t bytes) {
    vj::runtime::gc_diagnostics_note_free_impl(bytes);
}

void vj_gc_diagnostics_set_collecting(bool collecting) {
    vj::runtime::gc_diagnostics_set_collecting_impl(collecting);
}

void vj_gc_diagnostics_note_gc_cycle(uint64_t duration_us) {
    vj::runtime::gc_diagnostics_note_gc_cycle_impl(duration_us);
}

void vj_gc_diagnostics_note_finalizer(void) {
    vj::runtime::gc_diagnostics_note_finalizer_impl();
}

void vj_gc_diagnostics_fill_from_vm(VjVM* vm, VjGcDiagnosticSnapshot* out) {
    vj::runtime::gc_diagnostics_fill_from_vm_impl(vm, out);
}

void vj_gc_diagnostics_fill_from_gc(const GC* gc, VjGcDiagnosticSnapshot* out) {
    vj::runtime::gc_diagnostics_fill_from_gc_impl(gc, out);
}

int64_t vj_gc_diagnostics_metric(const VjGcDiagnosticSnapshot* snap, int64_t metric_id) {
    return vj::runtime::gc_diagnostics_metric_impl(snap, metric_id);
}
