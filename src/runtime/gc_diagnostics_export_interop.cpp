/**
 * @file gc_diagnostics_export_interop.cpp
 * @brief C ABI bridge for GC diagnostics JSON export.
 */

#include "vj/runtime/gc_diagnostics_export_impl.hpp"
#include "vj/gc_diagnostics.hpp"

size_t vj_gc_diagnostics_format_json(const VjGcDiagnosticSnapshot* snap, char* buf, size_t buf_size) {
    return vj::runtime::gc_diagnostics_format_json_impl(snap, buf, buf_size);
}
