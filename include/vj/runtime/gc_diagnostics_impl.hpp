#pragma once
/**
 * @file gc_diagnostics_impl.hpp
 * @brief C++20 GC diagnostics implementation hooks.
 *
 * Backing implementation in `src/runtime/gc_diagnostics.cpp`; C callers use
 * `gc_diagnostics_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "vj/gc_diagnostics.hpp"

struct GC;
struct VjVM;

namespace vj::runtime {

void gc_diagnostics_note_alloc_impl(size_t bytes);
void gc_diagnostics_note_free_impl(size_t bytes);
void gc_diagnostics_set_collecting_impl(bool collecting);
void gc_diagnostics_note_gc_cycle_impl(uint64_t duration_us);
void gc_diagnostics_note_finalizer_impl(void);
void gc_diagnostics_fill_from_vm_impl(VjVM* vm, VjGcDiagnosticSnapshot* out);
void gc_diagnostics_fill_from_gc_impl(const GC* gc, VjGcDiagnosticSnapshot* out);
int64_t gc_diagnostics_metric_impl(const VjGcDiagnosticSnapshot* snap, int64_t metric_id);

}  // namespace vj::runtime
