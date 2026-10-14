/**
 * @file optimizer.hpp
 * @brief Unified Optimizer Interface for VJ Language
 * 
 * This module provides a unified interface to all optimization passes,
 * coordinating IR-level and bytecode-level optimizations.
 * 
 * Optimization Passes Available:
 * - Constant folding (constant_fold.h)
 * - Constant propagation (const_prop.hpp)
 * - Dead code elimination (dce.h)
 * - Common subexpression elimination (cse.h)
 * - Copy propagation (copy_prop.h)
 * - Algebraic simplification (algebraic.h)
 * - Strength reduction (strength_reduce.h)
 * - Bytecode peephole (bc_peephole.h)
 */

#ifndef VJ_OPTIMIZER_HPP
#define VJ_OPTIMIZER_HPP

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "vj/ir.hpp"
#include "vj/bytecode.hpp"

// ============================================================================
// Optimization Levels
// ============================================================================

/**
 * @brief Optimization level presets
 */
enum VjOptLevel {
    VJ_OPT_O0 = 0,  // No optimization
    VJ_OPT_O1,      // Basic optimizations
    VJ_OPT_O2,      // Default optimizations
    VJ_OPT_O3,      // Aggressive optimizations
    VJ_OPT_OS,      // Optimize for size
    VJ_OPT_OZ,      // Optimize aggressively for size
};

// ============================================================================
// Individual Optimization Passes
// ============================================================================

/**
 * @brief Available optimization passes
 */
enum VjOptPass {
    // IR-level passes
    VJ_PASS_CONSTANT_FOLD = 0,
    VJ_PASS_CONSTANT_PROP,
    VJ_PASS_DEAD_CODE_ELIM,
    VJ_PASS_COMMON_SUBEXPR_ELIM,
    VJ_PASS_COPY_PROP,
    VJ_PASS_ALGEBRAIC_SIMP,
    VJ_PASS_STRENGTH_REDUCE,
    VJ_PASS_INLINE,
    VJ_PASS_LOOP_INVARIANT,
    VJ_PASS_LOOP_UNROLL,
    VJ_PASS_TAIL_CALL,
    VJ_PASS_ESCAPE_ANALYSIS,
    VJ_PASS_DEVIRTUALIZE,
    VJ_PASS_PARTIAL_EVAL,
    VJ_PASS_MEM2REG,
    
    // Bytecode-level passes
    VJ_PASS_BC_PEEPHOLE,
    VJ_PASS_BC_JUMP_OPT,
    VJ_PASS_BC_CONST_POOL,
    
    VJ_PASS_COUNT
};

/**
 * @brief Get the name of an optimization pass
 */
const char* vj_opt_pass_name(VjOptPass pass);

/**
 * @brief Check if a pass is an IR-level pass
 */
bool vj_opt_pass_is_ir(VjOptPass pass);

/**
 * @brief Check if a pass is a bytecode-level pass
 */
bool vj_opt_pass_is_bytecode(VjOptPass pass);

// ============================================================================
// Optimizer Configuration
// ============================================================================

/**
 * @brief Configuration for individual passes
 */
struct VjPassConfig {
    bool enabled;
    uint32_t max_iterations;    // For iterative passes
    uint32_t threshold;         // Pass-specific threshold
};

/**
 * @brief Main optimizer configuration
 */
struct VjOptimizerConfig {
    VjOptLevel level;
    
    // Per-pass configuration
    VjPassConfig passes[VJ_PASS_COUNT];
    
    // Global options
    bool verify_ir;             // Verify IR after each pass
    bool print_passes;          // Print pass execution
    bool print_ir_before;       // Print IR before optimization
    bool print_ir_after;        // Print IR after optimization
    bool time_passes;           // Time each pass
    
    // Limits
    uint32_t max_total_iterations;  // Total optimization iterations
    uint32_t max_inline_size;       // Max function size for inlining
    uint32_t max_unroll_count;      // Max loop unroll factor
    
    // Size vs speed tradeoff (0.0 = size, 1.0 = speed)
    float size_speed_tradeoff;
};

// ============================================================================
// Optimizer Statistics
// ============================================================================

/**
 * @brief Statistics for a single pass
 */
struct VjPassStats {
    const char* name;
    uint32_t run_count;
    uint32_t transformations;
    uint64_t time_ns;
    bool changed;
};

/**
 * @brief Overall optimizer statistics
 */
struct VjOptimizerStats {
    VjPassStats pass_stats[VJ_PASS_COUNT];
    
    // Overall metrics
    uint32_t total_passes_run;
    uint32_t total_transformations;
    uint64_t total_time_ns;
    
    // IR metrics
    uint32_t instructions_before;
    uint32_t instructions_after;
    uint32_t basic_blocks_before;
    uint32_t basic_blocks_after;
    
    // Bytecode metrics
    uint32_t bytecode_before;
    uint32_t bytecode_after;
};

// ============================================================================
// Optimizer Context
// ============================================================================

/**
 * @brief Main optimizer context
 */
struct VjOptimizer {
    VjOptimizerConfig config;
    VjOptimizerStats stats;
    
    // Pass ordering
    VjOptPass* pass_order;
    size_t pass_count;
    
    // Error state
    char error_message[256];
    bool has_error;
};

// ============================================================================
// API Functions
// ============================================================================

// Configuration
VjOptimizerConfig vj_optimizer_default_config(void);
VjOptimizerConfig vj_optimizer_config_for_level(VjOptLevel level);
void vj_optimizer_enable_pass(VjOptimizerConfig* config, VjOptPass pass);
void vj_optimizer_disable_pass(VjOptimizerConfig* config, VjOptPass pass);

// Optimizer lifecycle
VjOptimizer* vj_optimizer_create(const VjOptimizerConfig* config);
void vj_optimizer_destroy(VjOptimizer* opt);
void vj_optimizer_reset(VjOptimizer* opt);

// IR optimization
bool vj_optimizer_run_ir(VjOptimizer* opt, IRFunction* func);
bool vj_optimizer_run_ir_module(VjOptimizer* opt, IRModule* module);
bool vj_optimizer_run_ir_pass(VjOptimizer* opt, IRFunction* func, VjOptPass pass);

// Bytecode optimization
bool vj_optimizer_run_bytecode(VjOptimizer* opt, BCModule* chunk);
bool vj_optimizer_run_bytecode_pass(VjOptimizer* opt, BCModule* chunk, VjOptPass pass);

// Individual pass functions (convenience wrappers)
bool vj_optimize_constant_fold(IRFunction* func);
bool vj_optimize_constant_prop(IRFunction* func);
bool vj_optimize_dead_code_elim(IRFunction* func);
bool vj_optimize_common_subexpr_elim(IRFunction* func);
bool vj_optimize_copy_prop(IRFunction* func);
bool vj_optimize_algebraic(IRFunction* func);
bool vj_optimize_strength_reduce(IRFunction* func);
bool vj_optimize_bc_peephole(BCModule* chunk);

// Statistics
VjOptimizerStats* vj_optimizer_get_stats(VjOptimizer* opt);
void vj_optimizer_print_stats(VjOptimizer* opt);
void vj_optimizer_reset_stats(VjOptimizer* opt);

// Error handling
bool vj_optimizer_has_error(VjOptimizer* opt);
const char* vj_optimizer_get_error(VjOptimizer* opt);
void vj_optimizer_clear_error(VjOptimizer* opt);

// Utility functions
size_t vj_optimizer_estimate_code_size(IRFunction* func);
size_t vj_optimizer_estimate_bytecode_size(BCModule* chunk);
bool vj_optimizer_should_inline(IRFunction* caller, IRFunction* callee, 
                                 const VjOptimizerConfig* config);

#endif // VJ_OPTIMIZER_H
