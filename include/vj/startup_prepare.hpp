#pragma once

#include "vj/startup_image.hpp"
#include "vj/startup_state.hpp"
#include "vj/vm.hpp"

// Build-time preparation is deliberately opt-in. A null initializer policy
// rejects every initializer; callers must identify pure, side-effect-free
// initializers explicitly and choose which application-owned globals to save.
using VjStartupInitializerPolicy = bool (*)(const char* name, void* context);

struct VjStartupPrepareConfig {
    VjVMNativeSymbolResolver native_symbol_resolver;
    void* native_symbol_resolver_context;
    uint64_t stdlib_capabilities;
    VjStartupInitializerPolicy initializer_policy;
    void* initializer_policy_context;
    VjStartupStateGlobalSelector state_selector;
    void* state_selector_context;
};

VjStartupPrepareConfig vj_startup_prepare_default_config(void);

// Execute only policy-approved pure initializers in an isolated temporary VM,
// serialize only policy-approved relocatable globals, and write a target-
// qualified v3 prepared image. No listener or process-local resource may be
// started by the default configuration.
VjStartupImageStatus vj_startup_image_prepare_module(
    const BCModule* module,
    const VjStartupPrepareConfig* config,
    const char* image_path);
