/**
 * @file runtime_interop.cpp
 * @brief C ABI bridge for the C++20 runtime shell.
 */

#include "vj/runtime/runtime_impl.hpp"
#include "vj/runtime.hpp"

extern "C" {

const VjRuntimeConfig VJ_RUNTIME_DEFAULT_CONFIG = {
    .initial_heap_size = static_cast<size_t>(1024) * 1024,
    .max_heap_size = 0,
    .memory_limit = static_cast<size_t>(100) * 1024 * 1024,
    .stack_size = static_cast<size_t>(256) * 1024,
    .enable_gc = true,
    .debug_mode = false,
    .stdlib_path = nullptr,
};

VjRuntime* vj_runtime_init(const VjRuntimeConfig* config) {
    return vj::runtime::runtime_init_impl(config);
}

void vj_runtime_shutdown(VjRuntime* runtime) {
    vj::runtime::runtime_shutdown_impl(runtime);
}

VjRuntime* vj_runtime_get(void) {
    return vj::runtime::runtime_get_impl();
}

VjVM* vj_runtime_get_vm(VjRuntime* runtime) {
    return vj::runtime::runtime_get_vm_impl(runtime);
}

GC* vj_runtime_get_gc(VjRuntime* runtime) {
    return vj::runtime::runtime_get_gc_impl(runtime);
}

bool vj_runtime_is_initialized(VjRuntime* runtime) {
    return vj::runtime::runtime_is_initialized_impl(runtime);
}

const char* vj_runtime_version(void) {
    return vj::runtime::runtime_version_impl();
}

void vj_runtime_get_stats(VjRuntime* runtime, VjRuntimeStats* stats) {
    vj::runtime::runtime_get_stats_impl(runtime, stats);
}

}  // extern "C"
