/**
 * @file runtime.cpp
 * @brief Runtime initialization and management implementation
 */

#include "../utils/vj_alloc.hpp"
#include "vj/runtime/destruction_order.hpp"
#include "vj/runtime/runtime_impl.hpp"

#include "vj/gc.hpp"
#include "vj/memory.hpp"
#include "vj/vm.hpp"

#include <cstdlib>
#include <cstring>

static_assert(vj::runtime::destruction::RuntimeTeardown::vm_destroy ==
              vj::runtime::destruction::RuntimePhase::VmDestroy);

struct VjRuntime {
    VjRuntimeConfig config;
    VjVM* vm;
    GC* gc;
    bool initialized;
    VjRuntimeStats stats;
};

namespace vj::runtime {
namespace {

VjRuntime* g_runtime = nullptr;

constexpr VjRuntimeConfig default_config = {
    .initial_heap_size = static_cast<size_t>(1024) * 1024,
    .max_heap_size = 0,
    .memory_limit = static_cast<size_t>(100) * 1024 * 1024,
    .stack_size = static_cast<size_t>(256) * 1024,
    .enable_gc = true,
    .debug_mode = false,
    .stdlib_path = nullptr,
};

}  // namespace

VjRuntime* runtime_init_impl(const VjRuntimeConfig* config) {
    if (g_runtime != nullptr) {
        return g_runtime;
    }

    VjRuntime* runtime = static_cast<VjRuntime*>(vj_heap_calloc(1, sizeof(VjRuntime)));
    if (!runtime) return nullptr;

    if (config) {
        runtime->config = *config;
    } else {
        runtime->config = default_config;
    }

    vj_memory_set_limit(runtime->config.memory_limit);

    if (runtime->config.enable_gc) {
        GCConfig gc_config = GC_DEFAULT_CONFIG;
        gc_config.gc_threshold = runtime->config.initial_heap_size / 2;
        gc_config.max_heap_size = runtime->config.max_heap_size;
        runtime->gc = gc_create(&gc_config);
        if (!runtime->gc) {
            vj_heap_free(runtime);
            return nullptr;
        }
    }

    VjVMConfig vm_config = vj_vm_default_config();
    vm_config.stack_size = runtime->config.stack_size;
    runtime->vm = vj_vm_create_with_config(&vm_config);
    if (!runtime->vm) {
        if (runtime->gc) gc_destroy(runtime->gc);
        vj_heap_free(runtime);
        return nullptr;
    }

    runtime->initialized = true;
    g_runtime = runtime;

    return runtime;
}

void runtime_shutdown_impl(VjRuntime* runtime) {
    if (!runtime) return;

    if (runtime->vm) {
        vj_vm_destroy(runtime->vm);
        runtime->vm = nullptr;
    }

    if (runtime->gc) {
        gc_destroy(runtime->gc);
        runtime->gc = nullptr;
    }

    runtime->initialized = false;

    if (g_runtime == runtime) {
        g_runtime = nullptr;
    }

    vj_heap_free(runtime);
}

VjRuntime* runtime_get_impl(void) {
    return g_runtime;
}

VjVM* runtime_get_vm_impl(VjRuntime* runtime) {
    return runtime ? runtime->vm : nullptr;
}

GC* runtime_get_gc_impl(VjRuntime* runtime) {
    return runtime ? runtime->gc : nullptr;
}

bool runtime_is_initialized_impl(VjRuntime* runtime) {
    return (runtime != nullptr) && runtime->initialized;
}

const char* runtime_version_impl(void) {
    return "0.1.0";
}

void runtime_get_stats_impl(VjRuntime* runtime, VjRuntimeStats* stats) {
    if (!runtime || !stats) return;

    *stats = runtime->stats;

    if (runtime->gc) {
        GCStats const gc_stats = gc_get_stats(runtime->gc);
        stats->gc_collections = gc_stats.gc_count;
        stats->current_memory_usage = gc_stats.current_heap_size;
        stats->peak_memory_usage = gc_stats.peak_heap_size;
    }
}

}  // namespace vj::runtime
