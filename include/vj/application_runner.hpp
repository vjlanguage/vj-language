#pragma once

#include "vj/vm.hpp"

// The production application host deliberately accepts only linked bytecode.
// Source compilation, cache materialization, watch mode, profiling, and
// workflow lowering belong to the development CLI, not to this runtime seam.
struct VjApplicationRunConfig {
    VjVMNativeSymbolResolver native_symbol_resolver;
    void* native_symbol_resolver_context;
    // Optional owner-thread compiler-input provider for delayed native tier-up.
    // It is not invoked during artifact load or startup.
    VjVMNativeIRProvider native_ir_provider;
    void* native_ir_provider_context;
    bool wait_for_active_servers;
    uint64_t stdlib_capabilities;
};

struct VjApplicationRunMetrics {
    double artifact_load_ms;
    double vm_create_ms;
    double module_initialize_ms;
    double top_level_run_ms;
    double listener_lifetime_ms;
};

VjApplicationRunConfig vj_application_run_default_config(void);

// Publishes the immutable module/type identity carried by a linked bytecode
// module before VM execution.  Source-cache and linked-image loaders share
// this boundary so a restored VM cannot execute with an empty metadata
// registry.
bool vj_application_register_linked_artifact_metadata(const BCModule* module);

// Retains authenticated dependency metadata for demand-driven public-type
// materialization. No descriptor graph is constructed at this boundary.
bool vj_application_defer_linked_artifact_metadata(const BCModule* module);

// Runs one self-contained, linked .vjbc application. The runner owns the
// bytecode module and VM for the duration of this call.
int vj_application_run_linked_artifact(const char* artifact_path,
                                       const VjApplicationRunConfig* config,
                                       VjApplicationRunMetrics* metrics);

// Execute an adjacent startup image after the launcher has accepted its
// source/compiler/runtime manifest. This internal handoff retains structural
// validation but avoids rescanning immutable payload bytes across exec.
int vj_application_run_trusted_local_image(
    const char* artifact_path, const VjApplicationRunConfig* config,
    VjApplicationRunMetrics* metrics);

// Runs an already validated artifact selected by the CLI. Ownership of
// `module` and `prepared_state` transfers to this call, including on error.
// This handoff keeps adjacent-artifact selection from deserializing the same
// immutable payload again inside the application runner.
int vj_application_run_loaded_artifact(const char* artifact_path,
                                       BCModule* module,
                                       bool has_prepared_state,
                                       uint8_t* prepared_state,
                                       size_t prepared_state_size,
                                       const VjApplicationRunConfig* config,
                                       VjApplicationRunMetrics* metrics);
