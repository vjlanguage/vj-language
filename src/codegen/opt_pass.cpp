/**
 * VJ Language Optimization Pass Manager Implementation
 */

#include <cstdint>
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/dce.hpp"
#include "vj/opt_pass.hpp"
#include "vj/constant_fold.hpp"
#include "vj/const_prop.hpp"
#include "vj/cse.hpp"
#include "vj/copy_prop.hpp"
#include "vj/algebraic.hpp"
#include "vj/strength_reduce.hpp"
#include "vj/opt_pass_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>
#include <vector>
#define opt_pass_config_for_level opt_pass_config_for_level_impl
#define pass_manager_create pass_manager_create_impl
#define pass_manager_create_with_config pass_manager_create_with_config_impl
#define pass_manager_destroy pass_manager_destroy_impl
#define opt_pass_create opt_pass_create_impl
#define opt_pass_destroy opt_pass_destroy_impl
#define opt_pass_set_module_fn opt_pass_set_module_fn_impl
#define opt_pass_set_function_fn opt_pass_set_function_fn_impl
#define opt_pass_set_block_fn opt_pass_set_block_fn_impl
#define opt_pass_set_instruction_fn opt_pass_set_instruction_fn_impl
#define opt_pass_add_dependency opt_pass_add_dependency_impl
#define pass_manager_register pass_manager_register_impl
#define pass_manager_register_standard_passes pass_manager_register_standard_passes_impl
#define pass_manager_unregister pass_manager_unregister_impl
#define pass_manager_find_pass pass_manager_find_pass_impl
#define pass_manager_set_pass_enabled pass_manager_set_pass_enabled_impl
#define pass_manager_run pass_manager_run_impl
#define pass_manager_run_pass pass_manager_run_pass_impl
#define pass_manager_run_level pass_manager_run_level_impl
#define pass_manager_run_iteration pass_manager_run_iteration_impl
#define pass_manager_get_stats pass_manager_get_stats_impl
#define pass_manager_reset_stats pass_manager_reset_stats_impl
#define pass_manager_print_stats pass_manager_print_stats_impl
#define opt_pass_print_info opt_pass_print_info_impl
#define pass_manager_print_passes pass_manager_print_passes_impl
#define opt_pass_get_name opt_pass_get_name_impl
#define opt_level_get_name opt_level_get_name_impl
#define opt_pass_enabled_for_level opt_pass_enabled_for_level_impl
#define opt_pass_verify_module opt_pass_verify_module_impl

namespace vj::codegen {

struct OptPassStorage {
    std::vector<OptPassId> dependencies;
};

struct PassManagerStorage {
    std::vector<OptPass*> passes;
};

namespace {

OptPassStorage* opt_pass_storage(OptPass* pass) {
    return reinterpret_cast<OptPassStorage*>(pass + 1);
}

void sync_opt_pass_dependency_view(OptPass* pass) {
    OptPassStorage* storage = opt_pass_storage(pass);
    pass->dependencies = storage->dependencies.empty() ? nullptr : storage->dependencies.data();
    pass->dependency_count = storage->dependencies.size();
}

PassManagerStorage* pass_manager_storage(PassManager* manager) {
    return reinterpret_cast<PassManagerStorage*>(manager + 1);
}

const PassManagerStorage* pass_manager_storage(const PassManager* manager) {
    return reinterpret_cast<const PassManagerStorage*>(manager + 1);
}

void sync_pass_manager_legacy_view(PassManager* manager) {
    PassManagerStorage* storage = pass_manager_storage(manager);
    for (size_t i = 0; i < storage->passes.size(); ++i) {
        storage->passes[i]->next =
            i + 1 < storage->passes.size() ? storage->passes[i + 1] : nullptr;
    }
    manager->passes = storage->passes.empty() ? nullptr : storage->passes.front();
    manager->pass_count = storage->passes.size();
}

}  // namespace


// ============================================================================
// Pass Name Table
// ============================================================================

static const char* pass_names[] = {
    [OPT_PASS_NONE] = "none",
    [OPT_PASS_DCE] = "dce",
    [OPT_PASS_CSE] = "cse",
    [OPT_PASS_COPY_PROP] = "copy-prop",
    [OPT_PASS_CONST_FOLD] = "const-fold",
    [OPT_PASS_CONST_PROP] = "const-prop",
    [OPT_PASS_ALGEBRAIC] = "algebraic",
    [OPT_PASS_STRENGTH_REDUCE] = "strength-reduce",
    [OPT_PASS_MEM2REG] = "mem2reg",
    [OPT_PASS_INLINE] = "inline",
    [OPT_PASS_LOOP_OPT] = "loop-opt",
    [OPT_PASS_CUSTOM] = "custom"
};

static const char* level_names[] = {
    [OPT_LEVEL_O0] = "O0",
    [OPT_LEVEL_O1] = "O1",
    [OPT_LEVEL_O2] = "O2",
    [OPT_LEVEL_O3] = "O3",
    [OPT_LEVEL_Os] = "Os",
    [OPT_LEVEL_Oz] = "Oz"
};

// ============================================================================
// Configuration
// ============================================================================

PassManagerConfig opt_pass_config_for_level(OptLevel level) {
    PassManagerConfig config = {
        .level = level,
        .verify_after_pass = false,
        .print_stats = false,
        .debug_output = false,
        .max_iterations = 10,
        .max_passes = 100,
        .run_dce = false,
        .run_cse = false,
        .run_copy_prop = false,
        .run_const_fold = false,
        .run_const_prop = false,
        .run_algebraic = false,
        .run_strength = false
    };
    
    switch (level) {
        case OPT_LEVEL_O0:
            // No optimizations
            break;
            
        case OPT_LEVEL_O1:
            // Basic optimizations
            config.run_dce = true;
            config.run_const_fold = true;
            config.run_copy_prop = true;
            break;
            
        case OPT_LEVEL_O2:
            // Standard optimizations
            config.run_dce = true;
            config.run_cse = true;
            config.run_copy_prop = true;
            config.run_const_fold = true;
            config.run_const_prop = true;
            config.run_algebraic = true;
            config.run_strength = true;
            break;
            
        case OPT_LEVEL_O3:
            // Aggressive optimizations
            config.run_dce = true;
            config.run_cse = true;
            config.run_copy_prop = true;
            config.run_const_fold = true;
            config.run_const_prop = true;
            config.run_algebraic = true;
            config.run_strength = true;
            config.max_iterations = 20;
            break;
            
        case OPT_LEVEL_Os:
        case OPT_LEVEL_Oz:
            // Size optimizations - similar to O2
            config.run_dce = true;
            config.run_cse = true;
            config.run_copy_prop = true;
            config.run_const_fold = true;
            config.run_const_prop = true;
            config.run_algebraic = true;
            config.run_strength = true;
            break;
    }
    
    return config;
}

// ============================================================================
// Pass Manager Lifecycle
// ============================================================================

PassManager* pass_manager_create(void) {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O2);
    return pass_manager_create_with_config(&config);
}

PassManager* pass_manager_create_with_config(const PassManagerConfig* config) {
    if (!config) return nullptr;
    
    void* raw = vj_heap_calloc(1, sizeof(PassManager) + sizeof(PassManagerStorage));
    PassManager* pm = static_cast<PassManager*>(raw);
    if (!pm) return nullptr;

    new (pass_manager_storage(pm)) PassManagerStorage{};
    
    pm->config = *config;
    sync_pass_manager_legacy_view(pm);
    memset(&pm->stats, 0, sizeof(pm->stats));
    pm->initialized = true;
    
    return pm;
}

void pass_manager_destroy(PassManager* pm) {
    if (!pm) return;
    
    PassManagerStorage* storage = pass_manager_storage(pm);
    for (OptPass* pass : storage->passes) {
        opt_pass_destroy(pass);
    }
    storage->~PassManagerStorage();
    vj_heap_free(pm);
}

// ============================================================================
// Pass Creation
// ============================================================================

OptPass* opt_pass_create(OptPassId id, const char* name, PassType type) {
    void* raw = vj_heap_calloc(1, sizeof(OptPass) + sizeof(OptPassStorage));
    OptPass* pass = static_cast<OptPass*>(raw);
    if (!pass) return nullptr;

    new (opt_pass_storage(pass)) OptPassStorage{};
    
    pass->id = id;
    pass->name = name ? name : pass_names[id];
    pass->description = nullptr;
    pass->type = type;
    pass->run.module_fn = nullptr;
    pass->analysis = nullptr;
    pass->cleanup = nullptr;
    pass->context = nullptr;
    pass->enabled = true;
    pass->priority = 100;  // Default priority
    pass->max_iterations = 1;
    sync_opt_pass_dependency_view(pass);
    pass->run_count = 0;
    pass->change_count = 0;
    pass->total_time_us = 0;
    pass->next = nullptr;
    
    return pass;
}

void opt_pass_destroy(OptPass* pass) {
    if (!pass) return;
    opt_pass_storage(pass)->~OptPassStorage();
    vj_heap_free(pass);
}

void opt_pass_set_module_fn(OptPass* pass, ModulePassFn* fn) {
    if (pass && pass->type == PASS_TYPE_MODULE) {
        pass->run.module_fn = fn;
    }
}

void opt_pass_set_function_fn(OptPass* pass, FunctionPassFn* fn) {
    if (pass && pass->type == PASS_TYPE_FUNCTION) {
        pass->run.function_fn = fn;
    }
}

void opt_pass_set_block_fn(OptPass* pass, BlockPassFn* fn) {
    if (pass && pass->type == PASS_TYPE_BLOCK) {
        pass->run.block_fn = fn;
    }
}

void opt_pass_set_instruction_fn(OptPass* pass, InstructionPassFn* fn) {
    if (pass && pass->type == PASS_TYPE_INSTRUCTION) {
        pass->run.inst_fn = fn;
    }
}

void opt_pass_add_dependency(OptPass* pass, OptPassId dependency) {
    if (!pass) return;

    opt_pass_storage(pass)->dependencies.push_back(dependency);
    sync_opt_pass_dependency_view(pass);
}

// ============================================================================
// Pass Registration
// ============================================================================

bool pass_manager_register(PassManager* pm, OptPass* pass) {
    if (!pm || !pass) return false;
    
    // Check for duplicate ID
    OptPass const* existing = pass_manager_find_pass(pm, pass->id);
    if (existing) return false;
    
    // Insert in priority order, keeping registration order for equal priority.
    PassManagerStorage* storage = pass_manager_storage(pm);
    auto insertion = storage->passes.begin();
    while (insertion != storage->passes.end() &&
           (*insertion)->priority <= pass->priority) {
        ++insertion;
    }

    storage->passes.insert(insertion, pass);
    sync_pass_manager_legacy_view(pm);
    return true;
}

static bool register_standard_pass(PassManager* pm, OptPass* pass) {
    if (pass_manager_register(pm, pass)) return true;
    if (pass) {
        opt_pass_destroy(pass);
    }
    return false;
}

// Standard pass wrapper functions
static bool run_dce_pass(IRModule* module, void* context) {
    (void)context;
    if (!module) return false;

    DCEConfig const config = {.remove_unreachable_blocks = true,
                              .remove_dead_stores = false,
                              .remove_dead_branches = true,
                              .preserve_side_effects = true,
                              .aggressive_mode = false};

    DCEStats stats;
    return dce_module(module, &config, &stats);
}

static bool run_cse_pass(IRModule* module, void* context) {
    (void)context;
    if (!module) return false;

    CSEConfig const config = {
        .local_only = false, .handle_loads = true, .handle_calls = false, .max_expressions = 256};

    CSEStats stats;
    return cse_module(module, &config, &stats);
}

static bool run_copy_prop_pass(IRModule* module, void* context) {
    (void)context;
    if (!module) return false;

    CopyPropConfig const config = {
        .propagate_through_phi = true, .propagate_constants = true, .max_iterations = 10};

    CopyPropStats stats;
    return copy_prop_module(module, &config, &stats);
}

static bool run_const_fold_pass(IRModule* module, void* context) {
    (void)context;
    if (!module) return false;

    ConstFoldConfig const config = {.fold_integer_arithmetic = true,
                                    .fold_float_arithmetic = true,
                                    .fold_bitwise_ops = true,
                                    .fold_comparisons = true,
                                    .fold_logical_ops = true,
                                    .fold_type_conversions = true,
                                    .fold_branches = true,
                                    .fold_phi_single_value = true,
                                    .strict_overflow = false,
                                    .strict_div_by_zero = false,
                                    .propagate_through_phi = false};

    ConstFoldStats stats;
    return const_fold_module(module, &config, &stats);
}

static bool run_const_prop_pass(IRModule* module, void* context) {
    (void)context;
    if (!module) return false;

    ConstPropConfig const config = {.propagate_through_memory = false,
                                    .propagate_function_args = false,
                                    .aggressive_unreachable = false,
                                    .fold_conditions = true,
                                    .max_iterations = 10};

    ConstPropStats stats;
    return const_prop_module(module, &config, &stats);
}

static bool run_algebraic_pass(IRModule* module, void* context) {
    (void)context;
    if (!module) return false;

    AlgebraicConfig const config = {.enable_identity = true,
                                    .enable_zero = true,
                                    .enable_strength = true,
                                    .enable_boolean = true,
                                    .enable_comparison = true,
                                    .max_iterations = 10};

    AlgebraicStats stats;
    return algebraic_simplify_module(module, &config, &stats);
}

static bool run_strength_reduce_pass(IRModule* module, void* context) {
    (void)context;
    if (!module) return false;

    StrengthReduceConfig const config = {.reduce_multiply = true,
                                         .reduce_divide = true,
                                         .reduce_modulo = true,
                                         .reduce_induction = false,
                                         .max_shift_sequence = 3,
                                         .max_iterations = 10};

    StrengthReduceStats stats;
    return strength_reduce_module(module, &config, &stats);
}

bool pass_manager_register_standard_passes(PassManager* pm) {
    if (!pm) return false;
    
    // DCE pass
    OptPass* dce = opt_pass_create(OPT_PASS_DCE, "Dead Code Elimination", PASS_TYPE_MODULE);
    if (dce) {
        dce->priority = 200;  // Run after other optimizations
        opt_pass_set_module_fn(dce, run_dce_pass);
        register_standard_pass(pm, dce);
    }
    
    // CSE pass
    OptPass* cse = opt_pass_create(OPT_PASS_CSE, "Common Subexpression Elimination", PASS_TYPE_MODULE);
    if (cse) {
        cse->priority = 100;
        opt_pass_set_module_fn(cse, run_cse_pass);
        register_standard_pass(pm, cse);
    }
    
    // Copy propagation pass
    OptPass* copy_prop = opt_pass_create(OPT_PASS_COPY_PROP, "Copy Propagation", PASS_TYPE_MODULE);
    if (copy_prop) {
        copy_prop->priority = 90;
        opt_pass_set_module_fn(copy_prop, run_copy_prop_pass);
        register_standard_pass(pm, copy_prop);
    }
    
    // Constant folding pass
    OptPass* const_fold = opt_pass_create(OPT_PASS_CONST_FOLD, "Constant Folding", PASS_TYPE_MODULE);
    if (const_fold) {
        const_fold->priority = 50;  // Run early
        opt_pass_set_module_fn(const_fold, run_const_fold_pass);
        register_standard_pass(pm, const_fold);
    }
    
    // Constant propagation pass
    OptPass* const_prop = opt_pass_create(OPT_PASS_CONST_PROP, "Constant Propagation", PASS_TYPE_MODULE);
    if (const_prop) {
        const_prop->priority = 60;
        opt_pass_set_module_fn(const_prop, run_const_prop_pass);
        opt_pass_add_dependency(const_prop, OPT_PASS_CONST_FOLD);
        register_standard_pass(pm, const_prop);
    }
    
    // Algebraic simplification pass
    OptPass* algebraic = opt_pass_create(OPT_PASS_ALGEBRAIC, "Algebraic Simplification", PASS_TYPE_MODULE);
    if (algebraic) {
        algebraic->priority = 70;
        opt_pass_set_module_fn(algebraic, run_algebraic_pass);
        register_standard_pass(pm, algebraic);
    }
    
    // Strength reduction pass
    OptPass* strength = opt_pass_create(OPT_PASS_STRENGTH_REDUCE, "Strength Reduction", PASS_TYPE_MODULE);
    if (strength) {
        strength->priority = 80;
        opt_pass_set_module_fn(strength, run_strength_reduce_pass);
        register_standard_pass(pm, strength);
    }
    
    return true;
}

bool pass_manager_unregister(PassManager* pm, OptPassId id) {
    if (!pm) return false;

    PassManagerStorage* storage = pass_manager_storage(pm);
    for (auto it = storage->passes.begin(); it != storage->passes.end(); ++it) {
        if ((*it)->id == id) {
            opt_pass_destroy(*it);
            storage->passes.erase(it);
            sync_pass_manager_legacy_view(pm);
            return true;
        }
    }
    
    return false;
}

OptPass* pass_manager_find_pass(PassManager* pm, OptPassId id) {
    if (!pm) return nullptr;

    for (OptPass* pass : pass_manager_storage(pm)->passes) {
        if (pass->id == id) return pass;
    }
    
    return nullptr;
}

void pass_manager_set_pass_enabled(PassManager* pm, OptPassId id, bool enabled) {
    OptPass* pass = pass_manager_find_pass(pm, id);
    if (pass) {
        pass->enabled = enabled;
    }
}

// ============================================================================
// Running Passes
// ============================================================================

static bool should_run_pass(PassManager* pm, OptPass* pass) {
    if (!pass->enabled) return false;
    
    // Check based on config
    switch (pass->id) {
        case OPT_PASS_DCE:
            return pm->config.run_dce;
        case OPT_PASS_CSE:
            return pm->config.run_cse;
        case OPT_PASS_COPY_PROP:
            return pm->config.run_copy_prop;
        case OPT_PASS_CONST_FOLD:
            return pm->config.run_const_fold;
        case OPT_PASS_CONST_PROP:
            return pm->config.run_const_prop;
        case OPT_PASS_ALGEBRAIC:
            return pm->config.run_algebraic;
        case OPT_PASS_STRENGTH_REDUCE:
            return pm->config.run_strength;
        default:
            return pass->enabled;
    }
}

static bool run_single_pass(PassManager* pm, OptPass* pass, IRModule* module) {
    if (!pass || !module) return false;
    
    bool changed = false;

    clock_t const start = clock();
    auto const module_view = vj::IRModuleView{module};

    switch (pass->type) {
        case PASS_TYPE_MODULE:
            if (pass->run.module_fn) {
                changed = pass->run.module_fn(module, pass->context);
            }
            break;
            
        case PASS_TYPE_FUNCTION:
            if (pass->run.function_fn) {
                for (auto function_view = module_view.first_function(); function_view;
                     function_view = function_view.next()) {
                    IRFunction* func = const_cast<IRFunction*>(function_view.raw());
                    if (pass->run.function_fn(func, pass->context)) {
                        changed = true;
                    }
                }
            }
            break;
            
        case PASS_TYPE_BLOCK:
            if (pass->run.block_fn) {
                for (auto function_view = module_view.first_function(); function_view;
                     function_view = function_view.next()) {
                    for (auto block_view = function_view.entry_block(); block_view;
                         block_view = block_view.next()) {
                        IRBasicBlock* block = const_cast<IRBasicBlock*>(block_view.raw());
                        if (pass->run.block_fn(block, pass->context)) {
                            changed = true;
                        }
                    }
                }
            }
            break;
            
        case PASS_TYPE_INSTRUCTION:
            if (pass->run.inst_fn) {
                for (auto function_view = module_view.first_function(); function_view;
                     function_view = function_view.next()) {
                    for (auto block_view = function_view.entry_block(); block_view;
                         block_view = block_view.next()) {
                        for (auto instruction_view = block_view.first_instruction();
                             instruction_view; instruction_view = instruction_view.next()) {
                            IRInstruction* inst =
                                const_cast<IRInstruction*>(instruction_view.raw());
                            if (pass->run.inst_fn(inst, pass->context)) {
                                changed = true;
                            }
                        }
                    }
                }
            }
            break;
    }

    clock_t const end = clock();
    uint64_t const elapsed_us = (uint64_t)((end - start) * 1000000 / CLOCKS_PER_SEC);

    pass->run_count++;
    pass->total_time_us += elapsed_us;
    if (changed) {
        pass->change_count++;
    }
    
    pm->stats.total_passes_run++;
    if (changed) {
        pm->stats.total_changes++;
    }
    pm->stats.total_time_us += elapsed_us;
    
    if (pm->config.debug_output) {
        printf("  Pass '%s': %s\n", pass->name, changed ? "changed" : "no change");
    }
    
    return changed;
}

bool pass_manager_run_iteration(PassManager* pm, IRModule* module) {
    if (!pm || !module) return false;
    
    bool any_changed = false;
    
    for (OptPass* pass : pass_manager_storage(pm)->passes) {
        if (should_run_pass(pm, pass)) {
            if (run_single_pass(pm, pass, module)) {
                any_changed = true;
            }
        }
    }
    
    pm->stats.total_iterations++;
    
    return any_changed;
}

bool pass_manager_run(PassManager* pm, IRModule* module) {
    if (!pm || !module) return false;
    
    if (pm->config.debug_output) {
        printf("Pass Manager: Starting optimization (level %s)\n",
               opt_level_get_name(pm->config.level));
    }
    
    bool any_changed = false;
    uint32_t iteration = 0;
    
    while (iteration < pm->config.max_iterations) {
        if (pm->config.debug_output) {
            printf("Iteration %u:\n", iteration + 1);
        }

        bool const changed = pass_manager_run_iteration(pm, module);
        if (changed) {
            any_changed = true;
        } else {
            // Converged
            break;
        }
        
        iteration++;
    }
    
    if (pm->config.debug_output) {
        printf("Pass Manager: Completed after %u iterations\n", iteration + 1);
    }
    
    if (pm->config.print_stats) {
        pass_manager_print_stats(pm);
    }
    
    return any_changed;
}

bool pass_manager_run_pass(PassManager* pm, OptPassId id, IRModule* module) {
    if (!pm || !module) return false;
    
    OptPass* pass = pass_manager_find_pass(pm, id);
    if (!pass) return false;
    
    return run_single_pass(pm, pass, module);
}

bool pass_manager_run_level(PassManager* pm, OptLevel level, IRModule* module) {
    if (!pm || !module) return false;
    
    // Save current config
    PassManagerConfig const saved = pm->config;

    // Apply level config
    pm->config = opt_pass_config_for_level(level);
    
    // Run passes
    bool const changed = pass_manager_run(pm, module);

    // Restore config
    pm->config = saved;
    
    return changed;
}

// ============================================================================
// Statistics and Debugging
// ============================================================================

PassManagerStats pass_manager_get_stats(const PassManager* pm) {
    if (!pm) {
        PassManagerStats empty = {};
        return empty;
    }
    return pm->stats;
}

void pass_manager_reset_stats(PassManager* pm) {
    if (!pm) return;
    
    memset(&pm->stats, 0, sizeof(pm->stats));
    
    for (OptPass* pass : pass_manager_storage(pm)->passes) {
        pass->run_count = 0;
        pass->change_count = 0;
        pass->total_time_us = 0;
    }
}

void pass_manager_print_stats(const PassManager* pm) {
    if (!pm) {
        printf("Pass Manager Stats: nullptr\n");
        return;
    }
    
    printf("Pass Manager Statistics:\n");
    printf("  Total passes run:    %llu\n", (unsigned long long)pm->stats.total_passes_run);
    printf("  Total changes:       %llu\n", (unsigned long long)pm->stats.total_changes);
    printf("  Total iterations:    %llu\n", (unsigned long long)pm->stats.total_iterations);
    printf("  Total time (us):     %llu\n", (unsigned long long)pm->stats.total_time_us);
    printf("\n");
    
    printf("Per-Pass Statistics:\n");
    for (const OptPass* pass : pass_manager_storage(pm)->passes) {
        if (pass->run_count > 0) {
            printf("  %s:\n", pass->name);
            printf("    Runs:    %llu\n", (unsigned long long)pass->run_count);
            printf("    Changes: %llu\n", (unsigned long long)pass->change_count);
            printf("    Time:    %llu us\n", (unsigned long long)pass->total_time_us);
        }
    }
}

void opt_pass_print_info(const OptPass* pass) {
    if (!pass) {
        printf("Pass: nullptr\n");
        return;
    }
    
    printf("Pass: %s (ID: %d)\n", pass->name, pass->id);
    printf("  Type:        %d\n", pass->type);
    printf("  Enabled:     %s\n", pass->enabled ? "yes" : "no");
    printf("  Priority:    %u\n", pass->priority);
    printf("  Dependencies: %zu\n", pass->dependency_count);
    if (pass->description) {
        printf("  Description: %s\n", pass->description);
    }
}

void pass_manager_print_passes(const PassManager* pm) {
    if (!pm) {
        printf("Pass Manager: nullptr\n");
        return;
    }
    
    printf("Registered Passes (%zu total):\n", pm->pass_count);
    for (const OptPass* pass : pass_manager_storage(pm)->passes) {
        printf("  [%3u] %s (%s)\n", 
               pass->priority, 
               pass->name,
               pass->enabled ? "enabled" : "disabled");
    }
}

// ============================================================================
// Utility Functions
// ============================================================================

const char* opt_pass_get_name(OptPassId id) {
    if (id < 0 || id >= OPT_PASS_COUNT) {
        return "unknown";
    }
    return pass_names[id];
}

const char* opt_level_get_name(OptLevel level) {
    if (level < 0 || level > OPT_LEVEL_Oz) {
        return "unknown";
    }
    return level_names[level];
}

bool opt_pass_enabled_for_level(OptPassId id, OptLevel level) {
    PassManagerConfig const config = opt_pass_config_for_level(level);

    switch (id) {
        case OPT_PASS_DCE:
            return config.run_dce;
        case OPT_PASS_CSE:
            return config.run_cse;
        case OPT_PASS_COPY_PROP:
            return config.run_copy_prop;
        case OPT_PASS_CONST_FOLD:
            return config.run_const_fold;
        case OPT_PASS_CONST_PROP:
            return config.run_const_prop;
        case OPT_PASS_ALGEBRAIC:
            return config.run_algebraic;
        case OPT_PASS_STRENGTH_REDUCE:
            return config.run_strength;
        default:
            return false;
    }
}

bool opt_pass_verify_module(IRModule* module) {
    if (!module) return false;
    
    // Basic verification - check that all functions are valid
    auto const module_view = vj::IRModuleView{module};
    for (auto function_view = module_view.first_function(); function_view;
         function_view = function_view.next()) {
        if (!function_view.entry_block()) {
            continue;  // Empty function is OK
        }
        
        // Check blocks
        for (auto block_view = function_view.entry_block(); block_view;
             block_view = block_view.next()) {
            // Check instructions
            for (auto instruction_view = block_view.first_instruction(); instruction_view;
                 instruction_view = instruction_view.next()) {
                // Basic checks
                if (instruction_view.parent_block().raw() != block_view.raw()) return false;
            }
        }
    }
    
    return true;
}

} // namespace vj::codegen
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
