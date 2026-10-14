/**
 * @file compiler_worker.hpp
 * @brief Thread-safe compiler job scheduling and immutable result ownership.
 *
 * This API deliberately stops at the compiler boundary. Worker callbacks may
 * parse and lower source, but they must not mutate the VM, network servers, or
 * the shared module loader. The main thread owns publication of results.
 */

#ifndef VJ_COMPILER_WORKER_HPP
#define VJ_COMPILER_WORKER_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct VjCompiledModuleArtifact;
struct VjCompilerWorkerPool;

/**
 * Stable lifecycle state for a compiler worker pool.
 *
 * The pool handle remains valid only until vj_compiler_worker_pool_destroy;
 * callers must use Invalid for a null handle and must not query a destroyed
 * handle. New states are appended so the integer values remain ABI-stable.
 */
enum class VjCompilerWorkerState : int {
    VJ_COMPILER_WORKER_IDLE = 0,
    VJ_COMPILER_WORKER_RUNNING = 1,
    VJ_COMPILER_WORKER_INVALID = 2,
};

enum class VjCompiledModuleStatus : int {
    VJ_COMPILED_MODULE_SUCCESS = 0,
    VJ_COMPILED_MODULE_FAILED = 1,
    VJ_COMPILED_MODULE_CANCELLED = 2
};

using VjCompilerPayloadDestroyFn = void(void* payload);

/** Return false when compilation failed. The callback borrows input until it returns. */
using VjCompilerWorkerExecuteFn = bool(VjCompiledModuleArtifact* artifact,
                                       void* input);
using VjCompilerWorkerInputDestroyFn = void(void* input);

struct VjCompilerWorkerConfig {
    uint32_t worker_count;  // 0 selects hardware_concurrency, with a minimum of 1.
    uint32_t queue_capacity; // 0 selects the default bounded queue size.
    size_t worker_stack_size; // 0 selects the platform-safe compiler stack size.
};

struct VjCompilerWorkerStats {
    size_t queued_jobs;
    size_t active_jobs;
    size_t queued_results;
};

struct VjCompilerArtifactTiming {
    uint64_t queue_us;
    uint64_t worker_us;
    uint64_t parse_us;
    uint64_t semantic_us;
    uint64_t ir_us;
    uint64_t bytecode_us;
};

void vj_compiler_worker_default_config(VjCompilerWorkerConfig* config);
VjCompilerWorkerPool* vj_compiler_worker_pool_create(const VjCompilerWorkerConfig* config);
void vj_compiler_worker_pool_destroy(VjCompilerWorkerPool* pool);

/**
 * Submit takes ownership of input, including when the queue is full. The
 * worker callback borrows that input until it returns. On a rejected
 * submission input_destroy is called before returning false; on admission the
 * queue/job owner calls it exactly once after execution or cancellation.
 */
bool vj_compiler_worker_submit(VjCompilerWorkerPool* pool,
                               uint64_t generation,
                               const char* canonical_path,
                               VjCompilerWorkerExecuteFn* execute,
                               void* input,
                               VjCompilerWorkerInputDestroyFn* input_destroy);

/** Mark queued and subsequently completed work for a generation as cancelled. */
void vj_compiler_worker_cancel_generation(VjCompilerWorkerPool* pool,
                                          uint64_t generation);

/** Wait until no queued or active work remains. timeout_ms=0 waits indefinitely. */
bool vj_compiler_worker_wait_idle(VjCompilerWorkerPool* pool, uint32_t timeout_ms);
void vj_compiler_worker_get_stats(const VjCompilerWorkerPool* pool,
                                  VjCompilerWorkerStats* stats);
VjCompilerWorkerState vj_compiler_worker_state(const VjCompilerWorkerPool* pool);

/**
 * Return the next result, or NULL when no result is currently available.
 * Successful polling transfers the artifact's sole release obligation to the
 * caller, which must destroy it or move it into CompilerArtifactGuard.
 */
VjCompiledModuleArtifact* vj_compiler_worker_poll_result(VjCompilerWorkerPool* pool);
void vj_compiled_module_artifact_destroy(VjCompiledModuleArtifact* artifact);

uint64_t vj_compiled_module_artifact_generation(const VjCompiledModuleArtifact* artifact);
VjCompiledModuleStatus vj_compiled_module_artifact_status(
    const VjCompiledModuleArtifact* artifact);
const char* vj_compiled_module_artifact_path(const VjCompiledModuleArtifact* artifact);
const char* vj_compiled_module_artifact_error(const VjCompiledModuleArtifact* artifact);
void* vj_compiled_module_artifact_payload(const VjCompiledModuleArtifact* artifact);

/** Transfer payload ownership to the caller without destroying it. A second
 * take returns NULL; artifact destruction then cannot release that payload. */
void* vj_compiled_module_artifact_take_payload(VjCompiledModuleArtifact* artifact);
void vj_compiled_module_artifact_set_timing(VjCompiledModuleArtifact* artifact,
                                            const VjCompilerArtifactTiming* timing);
bool vj_compiled_module_artifact_get_timing(const VjCompiledModuleArtifact* artifact,
                                            VjCompilerArtifactTiming* timing);

void vj_compiled_module_artifact_set_error(VjCompiledModuleArtifact* artifact,
                                           const char* message);
void vj_compiled_module_artifact_set_payload(VjCompiledModuleArtifact* artifact,
                                             void* payload,
                                             VjCompilerPayloadDestroyFn* destroy);

#endif
