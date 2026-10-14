/**
 * @file optimizer.cpp
 * @brief Unified Optimizer Implementation for VJ Language
 *
 * This module coordinates all optimization passes and provides
 * a unified interface for IR and bytecode optimization.
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/bytecode.hpp"
#include "vj/escape.hpp"
#include "vj/dce.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/constant_fold.hpp"
#include "vj/const_prop.hpp"
#include "vj/cse.hpp"
#include "vj/copy_prop.hpp"
#include "vj/algebraic.hpp"
#include "vj/strength_reduce.hpp"
#include "vj/loop_opt.hpp"
#include "vj/bc_peephole.hpp"
#include "vj/bc_peephole_impl.hpp"
#include "vj/tail_call.hpp"
#include "vj/inline.hpp"
#include "vj/devirt.hpp"
#include "vj/optimizer.hpp"
#include "vj/optimizer_impl.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __APPLE__
#include <mach/mach_time.h>
#endif
#ifdef _WIN32
#include <windows.h>
#endif
#define vj_opt_pass_name vj_opt_pass_name_impl
#define vj_opt_pass_is_ir vj_opt_pass_is_ir_impl
#define vj_opt_pass_is_bytecode vj_opt_pass_is_bytecode_impl
#define vj_optimizer_default_config vj_optimizer_default_config_impl
#define vj_optimizer_config_for_level vj_optimizer_config_for_level_impl
#define vj_optimizer_enable_pass vj_optimizer_enable_pass_impl
#define vj_optimizer_disable_pass vj_optimizer_disable_pass_impl
#define vj_optimizer_create vj_optimizer_create_impl
#define vj_optimizer_destroy vj_optimizer_destroy_impl
#define vj_optimizer_reset vj_optimizer_reset_impl
#define vj_optimizer_run_ir vj_optimizer_run_ir_impl
#define vj_optimizer_run_ir_module vj_optimizer_run_ir_module_impl
#define vj_optimizer_run_ir_pass vj_optimizer_run_ir_pass_impl
#define vj_optimizer_run_bytecode vj_optimizer_run_bytecode_impl
#define vj_optimizer_run_bytecode_pass vj_optimizer_run_bytecode_pass_impl
#define vj_optimize_constant_fold vj_optimize_constant_fold_impl
#define vj_optimize_constant_prop vj_optimize_constant_prop_impl
#define vj_optimize_dead_code_elim vj_optimize_dead_code_elim_impl
#define vj_optimize_common_subexpr_elim vj_optimize_common_subexpr_elim_impl
#define vj_optimize_copy_prop vj_optimize_copy_prop_impl
#define vj_optimize_algebraic vj_optimize_algebraic_impl
#define vj_optimize_strength_reduce vj_optimize_strength_reduce_impl
#define vj_optimize_bc_peephole vj_optimize_bc_peephole_impl
#define vj_optimizer_get_stats vj_optimizer_get_stats_impl
#define vj_optimizer_print_stats vj_optimizer_print_stats_impl
#define vj_optimizer_reset_stats vj_optimizer_reset_stats_impl
#define vj_optimizer_has_error vj_optimizer_has_error_impl
#define vj_optimizer_get_error vj_optimizer_get_error_impl
#define vj_optimizer_clear_error vj_optimizer_clear_error_impl
#define vj_optimizer_estimate_code_size vj_optimizer_estimate_code_size_impl
#define vj_optimizer_estimate_bytecode_size vj_optimizer_estimate_bytecode_size_impl
#define vj_optimizer_should_inline vj_optimizer_should_inline_impl

namespace vj::codegen {


// ============================================================================
// Pass Names
// ============================================================================

static const char* pass_names[VJ_PASS_COUNT] = {
    "constant-fold",
    "constant-prop",
    "dce",
    "cse",
    "copy-prop",
    "algebraic",
    "strength-reduce",
    "inline",
    "loop-invariant",
    "loop-unroll",
    "tail-call",
    "escape-analysis",
    "devirtualize",
    "partial-eval",
    "mem2reg",
    "bc-peephole",
    "bc-jump-opt",
    "bc-const-pool",
};

const char* vj_opt_pass_name(VjOptPass pass) {
    if (pass >= VJ_PASS_COUNT) {
        return "unknown";
    }
    return pass_names[pass];
}

bool vj_opt_pass_is_ir(VjOptPass pass) {
    return pass < VJ_PASS_BC_PEEPHOLE;
}

bool vj_opt_pass_is_bytecode(VjOptPass pass) {
    return pass >= VJ_PASS_BC_PEEPHOLE && pass < VJ_PASS_COUNT;
}

// ============================================================================
// Default Pass Order
// ============================================================================

static VjOptPass default_o0_passes[] = {
    (VjOptPass)0  // No passes at O0 — placeholder for zero-length compatibility
};

static VjOptPass default_o1_passes[] = {
    VJ_PASS_CONSTANT_FOLD,
    VJ_PASS_DEAD_CODE_ELIM,
    VJ_PASS_BC_PEEPHOLE,
};

static VjOptPass default_o2_passes[] = {
    VJ_PASS_CONSTANT_FOLD,   VJ_PASS_CONSTANT_PROP,       VJ_PASS_COPY_PROP,
    VJ_PASS_DEAD_CODE_ELIM,  VJ_PASS_COMMON_SUBEXPR_ELIM, VJ_PASS_ALGEBRAIC_SIMP,
    VJ_PASS_STRENGTH_REDUCE, VJ_PASS_INLINE,               VJ_PASS_BC_PEEPHOLE,
};

static VjOptPass default_o3_passes[] = {
    VJ_PASS_CONSTANT_FOLD,   VJ_PASS_CONSTANT_PROP,
    VJ_PASS_COPY_PROP,       VJ_PASS_DEAD_CODE_ELIM, VJ_PASS_COMMON_SUBEXPR_ELIM,
    VJ_PASS_ESCAPE_ANALYSIS,
    VJ_PASS_INLINE,
    VJ_PASS_LOOP_INVARIANT,  VJ_PASS_LOOP_UNROLL,    VJ_PASS_ALGEBRAIC_SIMP,
    VJ_PASS_STRENGTH_REDUCE, VJ_PASS_TAIL_CALL,      VJ_PASS_BC_PEEPHOLE,
};

static VjOptPass default_os_passes[] = {
    VJ_PASS_CONSTANT_FOLD,
    VJ_PASS_DEAD_CODE_ELIM,
    VJ_PASS_BC_PEEPHOLE,
};

// ============================================================================
// Configuration
// ============================================================================

VjOptimizerConfig vj_optimizer_default_config(void) {
    VjOptimizerConfig config = {};
    config.level = VJ_OPT_O2;
    config.verify_ir = false;
    config.print_passes = false;
    config.print_ir_before = false;
    config.print_ir_after = false;
    config.time_passes = false;
    config.max_total_iterations = 10;
    // O2 must admit small straight-line value-returning producers whose
    // lowered form includes boxing and managed-boundary preparation.  A
    // 50-instruction ceiling rejects those producers before the LLVM backend
    // can fuse their consumer; keep the explicit size policy below O3's
    // broader budget while allowing the common 80-instruction shape.
    config.max_inline_size = 100;
    config.max_unroll_count = 4;
    config.size_speed_tradeoff = 0.5F;

    // Enable default passes for O2
    for (int i = 0; i < VJ_PASS_COUNT; i++) {
        config.passes[i].enabled = false;
        config.passes[i].max_iterations = 3;
        config.passes[i].threshold = 0;
    }

    // Enable O2 passes
    for (size_t i = 0; i < sizeof(default_o2_passes) / sizeof(default_o2_passes[0]); i++) {
        config.passes[default_o2_passes[i]].enabled = true;
    }

    return config;
}

VjOptimizerConfig vj_optimizer_config_for_level(VjOptLevel level) {
    VjOptimizerConfig config = vj_optimizer_default_config();
    config.level = level;

    // Disable all passes first
    for (int i = 0; i < VJ_PASS_COUNT; i++) {
        config.passes[i].enabled = false;
    }

    // Enable passes based on level
    VjOptPass const* passes = nullptr;
    size_t count = 0;

    switch (level) {
        case VJ_OPT_O0:
            passes = default_o0_passes;
            count = 0;
            break;
        case VJ_OPT_O1:
            passes = default_o1_passes;
            count = sizeof(default_o1_passes) / sizeof(default_o1_passes[0]);
            break;
        case VJ_OPT_O2:
            passes = default_o2_passes;
            count = sizeof(default_o2_passes) / sizeof(default_o2_passes[0]);
            break;
        case VJ_OPT_O3:
            passes = default_o3_passes;
            count = sizeof(default_o3_passes) / sizeof(default_o3_passes[0]);
            config.max_inline_size = 100;
            config.max_unroll_count = 8;
            break;
        case VJ_OPT_OS:
        case VJ_OPT_OZ:
            passes = default_os_passes;
            count = sizeof(default_os_passes) / sizeof(default_os_passes[0]);
            config.max_inline_size = 20;
            config.max_unroll_count = 2;
            config.size_speed_tradeoff = 0.0F;
            break;
    }

    for (size_t i = 0; i < count; i++) {
        config.passes[passes[i]].enabled = true;
    }

    return config;
}

void vj_optimizer_enable_pass(VjOptimizerConfig* config, VjOptPass pass) {
    if (!config || pass >= VJ_PASS_COUNT) {
        return;
    }
    config->passes[pass].enabled = true;
}

void vj_optimizer_disable_pass(VjOptimizerConfig* config, VjOptPass pass) {
    if (!config || pass >= VJ_PASS_COUNT) {
        return;
    }
    config->passes[pass].enabled = false;
}

// ============================================================================
// Optimizer Lifecycle
// ============================================================================

VjOptimizer* vj_optimizer_create(const VjOptimizerConfig* config) {
    VjOptimizer* opt = static_cast<VjOptimizer*>(vj_heap_calloc(1, sizeof(VjOptimizer)));
    if (!opt) {
        return nullptr;
    }

    if (config) {
        opt->config = *config;
    } else {
        opt->config = vj_optimizer_default_config();
    }

    // Build pass order based on enabled passes
    opt->pass_order = static_cast<VjOptPass*>(vj_heap_calloc(VJ_PASS_COUNT, sizeof(VjOptPass)));
    if (!opt->pass_order) {
        vj_heap_free(opt);
        return nullptr;
    }

    opt->pass_count = 0;
    for (int i = 0; i < VJ_PASS_COUNT; i++) {
        if (opt->config.passes[i].enabled) {
            opt->pass_order[opt->pass_count++] = (VjOptPass)i;
        }
    }

    // Initialize stats
    for (int i = 0; i < VJ_PASS_COUNT; i++) {
        opt->stats.pass_stats[i].name = pass_names[i];
    }

    return opt;
}

void vj_optimizer_destroy(VjOptimizer* opt) {
    if (!opt) {
        return;
    }
    vj_heap_free(opt->pass_order);
    vj_heap_free(opt);
}

void vj_optimizer_reset(VjOptimizer* opt) {
    if (!opt) {
        return;
    }
    vj_optimizer_reset_stats(opt);
    opt->has_error = false;
    opt->error_message[0] = '\0';
}

// ============================================================================
// Time Utilities
// ============================================================================

static uint64_t get_time_ns(void) {
#ifdef __APPLE__
    static mach_timebase_info_data_t info{};
    if (info.denom == 0) {
        mach_timebase_info(&info);
    }
    return mach_absolute_time() * info.numer / info.denom;
#elif defined(_WIN32)
    LARGE_INTEGER freq, count;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&count);
    return (uint64_t)(count.QuadPart * 1000000000ULL / freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
#endif
}

// ============================================================================
// IR Optimization
// ============================================================================

bool vj_optimizer_run_ir_pass(VjOptimizer* opt, IRFunction* func, VjOptPass pass) {
    if (!opt || !func) {
        return false;
    }

    if (!vj_opt_pass_is_ir(pass)) {
        snprintf(opt->error_message, sizeof(opt->error_message), "Pass %s is not an IR pass",
                 vj_opt_pass_name(pass));
        opt->has_error = true;
        return false;
    }

    uint64_t const start_time = opt->config.time_passes ? get_time_ns() : 0;
    bool changed = false;

    if (opt->config.print_passes) {
        printf("Running pass: %s\n", vj_opt_pass_name(pass));
    }

    // Run the appropriate pass
    switch (pass) {
        case VJ_PASS_CONSTANT_FOLD:
            changed = vj_optimize_constant_fold(func);
            break;
        case VJ_PASS_CONSTANT_PROP:
            changed = vj_optimize_constant_prop(func);
            break;
        case VJ_PASS_DEAD_CODE_ELIM:
            changed = vj_optimize_dead_code_elim(func);
            break;
        case VJ_PASS_COMMON_SUBEXPR_ELIM:
            changed = vj_optimize_common_subexpr_elim(func);
            break;
        case VJ_PASS_COPY_PROP:
            changed = vj_optimize_copy_prop(func);
            break;
        case VJ_PASS_ALGEBRAIC_SIMP:
            changed = vj_optimize_algebraic(func);
            break;
        case VJ_PASS_STRENGTH_REDUCE:
            changed = vj_optimize_strength_reduce(func);
            break;
        case VJ_PASS_TAIL_CALL:
            changed = tail_call_function(func, nullptr, nullptr);
            break;
        case VJ_PASS_LOOP_INVARIANT:
            changed = loop_invariant_motion(func, nullptr, nullptr);
            break;
        case VJ_PASS_LOOP_UNROLL:
            changed = loop_unroll_pass(func, nullptr, nullptr);
            break;
        case VJ_PASS_ESCAPE_ANALYSIS:
            changed = escape_optimize(func, nullptr, nullptr);
            break;
        case VJ_PASS_INLINE: {
            InlineConfig inline_config = inline_default_config();
            inline_config.inline_threshold = opt->config.max_inline_size;
            inline_config.inline_budget = static_cast<int32_t>(opt->config.max_inline_size) * 10;
            inline_config.inline_indirect = false;
            inline_config.inline_recursive = false;
            InlineStats inline_stats{};
            changed = inline_optimize_function(func, func->parent, &inline_config,
                                                &inline_stats);
            break;
        }
        case VJ_PASS_DEVIRTUALIZE: {
            DevirtContext* devirt = devirt_context_create(nullptr);
            if (!devirt) {
                snprintf(opt->error_message, sizeof(opt->error_message),
                         "Failed to create devirtualization context");
                opt->has_error = true;
                return false;
            }
            if (func->parent) {
                devirt_build_hierarchy(devirt, func->parent);
            }
            changed = devirt_optimize_function(devirt, func) > 0;
            devirt_context_destroy(devirt);
            break;
        }
        default:
            snprintf(opt->error_message, sizeof(opt->error_message),
                     "Pass %s is not available in the unified optimizer pipeline",
                     vj_opt_pass_name(pass));
            opt->has_error = true;
            return false;
    }

    // Update statistics
    VjPassStats* stats = &opt->stats.pass_stats[pass];
    stats->run_count++;
    stats->changed = changed;
    if (changed) {
        stats->transformations++;
        opt->stats.total_transformations++;
    }

    if (opt->config.time_passes) {
        stats->time_ns += get_time_ns() - start_time;
    }

    opt->stats.total_passes_run++;

    return true;
}

bool vj_optimizer_run_ir(VjOptimizer* opt, IRFunction* func) {
    if (!opt || !func) {
        return false;
    }

    if (opt->config.print_ir_before) {
        printf("=== IR Before Optimization ===\n");
        ir_print_function(func);
        printf("\n");
    }

    bool any_changed = true;
    uint32_t iterations = 0;

    while (any_changed && iterations < opt->config.max_total_iterations) {
        any_changed = false;

        for (size_t i = 0; i < opt->pass_count; i++) {
            VjOptPass const pass = opt->pass_order[i];
            if (!vj_opt_pass_is_ir(pass)) {
                continue;
            }

            if (!vj_optimizer_run_ir_pass(opt, func, pass)) {
                return false;
            }

            if (opt->stats.pass_stats[pass].changed) {
                any_changed = true;
            }
        }

        iterations++;
    }

    if (opt->config.print_ir_after) {
        printf("=== IR After Optimization ===\n");
        ir_print_function(func);
        printf("\n");
    }

    return true;
}

bool vj_optimizer_run_ir_module(VjOptimizer* opt, IRModule* module) {
    if (!opt || !module) {
        return false;
    }

    // Iterate over all functions in module and optimize each
    size_t optimized_count = 0;

    for (auto function_view = vj::IRModuleView{module}.first_function(); function_view;
         function_view = function_view.next()) {
        // Skip declarations and external functions
        if (!function_view.is_declaration() && !function_view.is_external()) {
            IRFunction* func = const_cast<IRFunction*>(function_view.raw());
            if (!vj_optimizer_run_ir(opt, func)) {
                return false;
            }
            optimized_count++;
        }
    }

    // Function-local execution preserves the historical pass API, but inline
    // is a module property: its decision depends on the complete caller graph
    // and must not depend on the order in which functions happen to be
    // linked into the module.  Run one module-level convergence pass after
    // the local pipeline so backend analyses see the same expanded call graph
    // for every caller/callee ordering.
    if (opt->config.passes[VJ_PASS_INLINE].enabled) {
        InlineConfig inline_config = inline_default_config();
        inline_config.inline_threshold = opt->config.max_inline_size;
        inline_config.inline_budget = static_cast<int32_t>(opt->config.max_inline_size) * 10;
        inline_config.inline_indirect = false;
        inline_config.inline_recursive = false;
        InlineStats inline_stats{};
        bool const module_inline_changed = inline_optimize_module(
            module, &inline_config, &inline_stats);
        if (module_inline_changed) {
            opt->stats.total_transformations++;
            opt->stats.pass_stats[VJ_PASS_INLINE].transformations++;
            opt->stats.pass_stats[VJ_PASS_INLINE].changed = true;
        }
    }

    if (opt->config.print_passes) {
        printf("Optimized %zu functions in module\n", optimized_count);
    }

    return true;
}

// ============================================================================
// Bytecode Optimization
// ============================================================================

bool vj_optimizer_run_bytecode_pass(VjOptimizer* opt, BCModule* chunk, VjOptPass pass) {
    if (!opt || !chunk) {
        return false;
    }

    if (!vj_opt_pass_is_bytecode(pass)) {
        snprintf(opt->error_message, sizeof(opt->error_message), "Pass %s is not a bytecode pass",
                 vj_opt_pass_name(pass));
        opt->has_error = true;
        return false;
    }

    uint64_t const start_time = opt->config.time_passes ? get_time_ns() : 0;
    bool changed = false;

    if (opt->config.print_passes) {
        printf("Running pass: %s\n", vj_opt_pass_name(pass));
    }

    switch (pass) {
        case VJ_PASS_BC_PEEPHOLE:
            changed = vj_optimize_bc_peephole(chunk);
            break;
        default:
            snprintf(opt->error_message, sizeof(opt->error_message),
                     "Pass %s is not available in the unified optimizer pipeline",
                     vj_opt_pass_name(pass));
            opt->has_error = true;
            return false;
    }

    // Update statistics
    VjPassStats* stats = &opt->stats.pass_stats[pass];
    stats->run_count++;
    stats->changed = changed;
    if (changed) {
        stats->transformations++;
        opt->stats.total_transformations++;
    }

    if (opt->config.time_passes) {
        stats->time_ns += get_time_ns() - start_time;
    }

    opt->stats.total_passes_run++;

    return true;
}

bool vj_optimizer_run_bytecode(VjOptimizer* opt, BCModule* chunk) {
    if (!opt || !chunk) {
        return false;
    }

    opt->stats.bytecode_before = (uint32_t)chunk->code_size;

    bool any_changed = true;
    uint32_t iterations = 0;

    while (any_changed && iterations < opt->config.max_total_iterations) {
        any_changed = false;

        for (size_t i = 0; i < opt->pass_count; i++) {
            VjOptPass const pass = opt->pass_order[i];
            if (!vj_opt_pass_is_bytecode(pass)) {
                continue;
            }

            if (!vj_optimizer_run_bytecode_pass(opt, chunk, pass)) {
                return false;
            }

            if (opt->stats.pass_stats[pass].changed) {
                any_changed = true;
            }
        }

        iterations++;
    }

    opt->stats.bytecode_after = (uint32_t)chunk->code_size;

    return true;
}

// ============================================================================
// Convenience Wrappers
// ============================================================================

bool vj_optimize_constant_fold(IRFunction* func) {
    if (!func) {
        return false;
    }
    // Delegate to actual implementation
    return const_fold_function(func, nullptr, nullptr);
}

bool vj_optimize_constant_prop(IRFunction* func) {
    if (!func) {
        return false;
    }
    return const_prop_function(func, nullptr, nullptr);
}

bool vj_optimize_dead_code_elim(IRFunction* func) {
    if (!func) {
        return false;
    }
    return dce_function(func, nullptr, nullptr);
}

bool vj_optimize_common_subexpr_elim(IRFunction* func) {
    if (!func) {
        return false;
    }
    return cse_function(func, nullptr, nullptr);
}

bool vj_optimize_copy_prop(IRFunction* func) {
    if (!func) {
        return false;
    }
    return copy_prop_function(func, nullptr, nullptr);
}

bool vj_optimize_algebraic(IRFunction* func) {
    if (!func) {
        return false;
    }
    return algebraic_simplify_function(func, nullptr, nullptr);
}

bool vj_optimize_strength_reduce(IRFunction* func) {
    if (!func) {
        return false;
    }
    return strength_reduce_function(func, nullptr, nullptr);
}

bool vj_optimize_bc_peephole(BCModule* chunk) {
    if (!chunk || !chunk->code) {
        return false;
    }
    return bc_peephole_optimize_impl(chunk->code, &chunk->code_size, nullptr, nullptr);
}

// ============================================================================
// Statistics
// ============================================================================

VjOptimizerStats* vj_optimizer_get_stats(VjOptimizer* opt) {
    if (!opt) {
        return nullptr;
    }
    return &opt->stats;
}

void vj_optimizer_print_stats(VjOptimizer* opt) {
    if (!opt) {
        return;
    }

    printf("\n=== Optimizer Statistics ===\n");
    printf("Optimization Level: O%d\n", opt->config.level);
    printf("Total passes run: %u\n", opt->stats.total_passes_run);
    printf("Total transformations: %u\n", opt->stats.total_transformations);

    printf("\nPass Statistics:\n");
    for (int i = 0; i < VJ_PASS_COUNT; i++) {
        VjPassStats const* ps = &opt->stats.pass_stats[i];
        if (ps->run_count > 0) {
            printf("  %-20s: runs=%u, transforms=%u", ps->name, ps->run_count, ps->transformations);
            if (opt->config.time_passes) {
                printf(", time=%.3fms",
                       static_cast<double>(ps->time_ns) / 1e6);
            }
            printf("\n");
        }
    }

    if (opt->stats.instructions_before > 0) {
        printf("\nIR Size:\n");
        printf("  Before: %u instructions, %u blocks\n", opt->stats.instructions_before,
               opt->stats.basic_blocks_before);
        printf("  After:  %u instructions, %u blocks\n", opt->stats.instructions_after,
               opt->stats.basic_blocks_after);
        printf("  Reduction: %.1f%%\n", 100.0 * (1.0 - ((double)opt->stats.instructions_after /
                                                        opt->stats.instructions_before)));
    }

    if (opt->stats.bytecode_before > 0) {
        printf("\nBytecode Size:\n");
        printf("  Before: %u bytes\n", opt->stats.bytecode_before);
        printf("  After:  %u bytes\n", opt->stats.bytecode_after);
        printf("  Reduction: %.1f%%\n",
               100.0 * (1.0 - ((double)opt->stats.bytecode_after / opt->stats.bytecode_before)));
    }

    printf("==============================\n");
}

void vj_optimizer_reset_stats(VjOptimizer* opt) {
    if (!opt) {
        return;
    }
    memset(&opt->stats, 0, sizeof(opt->stats));

    // Restore pass names
    for (int i = 0; i < VJ_PASS_COUNT; i++) {
        opt->stats.pass_stats[i].name = pass_names[i];
    }
}

// ============================================================================
// Error Handling
// ============================================================================

bool vj_optimizer_has_error(VjOptimizer* opt) {
    return (opt != nullptr) && opt->has_error;
}

const char* vj_optimizer_get_error(VjOptimizer* opt) {
    if (!opt) {
        return "NULL optimizer";
    }
    return opt->error_message;
}

void vj_optimizer_clear_error(VjOptimizer* opt) {
    if (!opt) {
        return;
    }
    opt->has_error = false;
    opt->error_message[0] = '\0';
}

// ============================================================================
// Utility Functions
// ============================================================================

static size_t count_instructions(IRFunction* func) {
    if (!func) {
        return 0;
    }
    size_t count = 0;
    auto block = vj::IRFunctionView{func}.first_block();
    while (block) {
        auto inst = block.first_instruction();
        while (inst) {
            count++;
            inst = inst.next();
        }
        block = block.next();
    }
    return count;
}

size_t vj_optimizer_estimate_code_size(IRFunction* func) {
    if (!func) {
        return 0;
    }
    // Rough estimate: 8 bytes per IR instruction on average
    return count_instructions(func) * 8;
}

size_t vj_optimizer_estimate_bytecode_size(BCModule* chunk) {
    if (!chunk) {
        return 0;
    }
    return chunk->code_size;
}

bool vj_optimizer_should_inline(IRFunction* caller, IRFunction* callee,
                                const VjOptimizerConfig* config) {
    if (!caller || !callee || !config) {
        return false;
    }

    size_t const callee_size = count_instructions(callee);

    // Don't inline if callee is too large
    if (callee_size > config->max_inline_size) {
        return false;
    }

    // Don't inline recursive functions
    if (caller == callee) {
        return false;
    }

    // Inline small functions
    if (callee_size < 10) {
        return true;
    }

    // Consider size/speed tradeoff
    // Higher tradeoff = prefer speed = more inlining
    float const threshold = static_cast<float>(config->max_inline_size) *
                            config->size_speed_tradeoff;
    return static_cast<float>(callee_size) < threshold;
}

}  // namespace vj::codegen
