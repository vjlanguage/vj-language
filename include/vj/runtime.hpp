/**
 * @file runtime.h
 * @brief Runtime initialization and management
 * 
 * Provides the core runtime system initialization, shutdown,
 * and management functions for the VJ language.
 */

#ifndef VJ_RUNTIME_HPP
#define VJ_RUNTIME_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjRuntime;
struct VjVM;
struct GC;

// ============================================================================
// Runtime Configuration
// ============================================================================

/**
 * Runtime configuration options.
 */
struct VjRuntimeConfig {
    size_t initial_heap_size;      /**< Initial heap size in bytes */
    size_t max_heap_size;          /**< Maximum heap size (0 = unlimited) */
    size_t memory_limit;           /**< Process memory limit in bytes (0 = unlimited) */
    size_t stack_size;             /**< Default stack size */
    bool enable_gc;                /**< Enable garbage collection */
    bool debug_mode;               /**< Enable debug mode */
    const char* stdlib_path;       /**< Path to standard library */
};

/**
 * Default runtime configuration.
 */
#ifdef __cplusplus
extern "C" {
#endif

extern const VjRuntimeConfig VJ_RUNTIME_DEFAULT_CONFIG;

// ============================================================================
// Runtime Lifecycle
// ============================================================================

/**
 * Initialize the runtime system.
 * Must be called before any other runtime functions.
 * @param config Runtime configuration (NULL for defaults)
 * @return Runtime instance or NULL on failure
 */
VjRuntime* vj_runtime_init(const VjRuntimeConfig* config);

/**
 * Shutdown the runtime system.
 * Releases all resources.
 * @param runtime Runtime to shutdown
 */
void vj_runtime_shutdown(VjRuntime* runtime);

/**
 * Get the global runtime instance.
 * @return Global runtime or NULL if not initialized
 */
VjRuntime* vj_runtime_get(void);

// ============================================================================
// Runtime Components
// ============================================================================

/**
 * Get the VM from the runtime.
 * @param runtime The runtime
 * @return The VM instance
 */
VjVM* vj_runtime_get_vm(VjRuntime* runtime);

/**
 * Get the GC from the runtime.
 * @param runtime The runtime
 * @return The GC instance
 */
GC* vj_runtime_get_gc(VjRuntime* runtime);

// ============================================================================
// Runtime State
// ============================================================================

/**
 * Check if runtime is initialized.
 * @param runtime The runtime
 * @return true if initialized
 */
bool vj_runtime_is_initialized(VjRuntime* runtime);

/**
 * Get runtime version string.
 * @return Version string (e.g., "0.1.0")
 */
const char* vj_runtime_version(void);

/**
 * Get runtime statistics.
 */
struct VjRuntimeStats {
    uint64_t total_allocations;
    uint64_t total_deallocations;
    size_t current_memory_usage;
    size_t peak_memory_usage;
    uint64_t gc_collections;
    double total_gc_time_ms;
};

/**
 * Get runtime statistics.
 * @param runtime The runtime
 * @param stats Output parameter for stats
 */
void vj_runtime_get_stats(VjRuntime* runtime, VjRuntimeStats* stats);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif /* VJ_RUNTIME_H */
