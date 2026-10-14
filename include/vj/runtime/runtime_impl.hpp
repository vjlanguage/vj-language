#pragma once
/**
 * @file runtime_impl.hpp
 * @brief C++20 runtime shell implementation hooks.
 *
 * Backing implementation in `src/runtime/runtime.cpp`; C callers use
 * `runtime_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stdbool.h>
#include <stddef.h>

#include "vj/runtime.hpp"

struct VjRuntime;

namespace vj::runtime {

VjRuntime* runtime_init_impl(const VjRuntimeConfig* config);
void runtime_shutdown_impl(VjRuntime* runtime);
VjRuntime* runtime_get_impl(void);
VjVM* runtime_get_vm_impl(VjRuntime* runtime);
GC* runtime_get_gc_impl(VjRuntime* runtime);
bool runtime_is_initialized_impl(VjRuntime* runtime);
const char* runtime_version_impl(void);
void runtime_get_stats_impl(VjRuntime* runtime, VjRuntimeStats* stats);

}  // namespace vj::runtime
