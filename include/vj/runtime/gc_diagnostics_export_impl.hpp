#pragma once
/**
 * @file gc_diagnostics_export_impl.hpp
 * @brief C++20 GC diagnostics JSON export hooks.
 */

#include <stddef.h>

struct VjGcDiagnosticSnapshot;

namespace vj::runtime {

size_t gc_diagnostics_format_json_impl(const VjGcDiagnosticSnapshot* snap, char* buf, size_t buf_size);

}  // namespace vj::runtime
