/**
 * VJ Language Optimization Pass Manager
 * 
 * This module provides a flexible pass manager for running optimization passes
 * on IR modules, functions, and blocks. It supports:
 * - Multiple optimization passes with dependencies
 * - Pass ordering and prioritization
 * - Fixed-point iteration until convergence
 * - Pass statistics collection
 * - Configurable optimization levels
 */

#ifndef VJ_OPT_PASS_HPP
#define VJ_OPT_PASS_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * Pass types - the granularity at which the pass operates
 */
enum PassType {
    PASS_TYPE_MODULE,      // Operates on entire module
    PASS_TYPE_FUNCTION,    // Operates on individual functions
    PASS_TYPE_BLOCK,       // Operates on individual blocks
    PASS_TYPE_INSTRUCTION  // Operates on individual instructions
};

/**
 * Standard optimization passes
 */
enum OptPassId {
    OPT_PASS_NONE = 0,
    OPT_PASS_DCE,              // Dead code elimination
    OPT_PASS_CSE,              // Common subexpression elimination  
    OPT_PASS_COPY_PROP,        // Copy propagation
    OPT_PASS_CONST_FOLD,       // Constant folding
    OPT_PASS_CONST_PROP,       // Constant propagation
    OPT_PASS_ALGEBRAIC,        // Algebraic simplification
    OPT_PASS_STRENGTH_REDUCE,  // Strength reduction
    OPT_PASS_MEM2REG,          // Memory to register promotion
    OPT_PASS_INLINE,           // Function inlining
    OPT_PASS_LOOP_OPT,         // Loop optimizations
    OPT_PASS_CUSTOM,           // User-defined custom pass
    OPT_PASS_COUNT             // Number of standard passes
};

/**
 * Optimization levels
 */
enum OptLevel {
    OPT_LEVEL_O0 = 0,  // No optimization
    OPT_LEVEL_O1,      // Basic optimizations
    OPT_LEVEL_O2,      // Standard optimizations
    OPT_LEVEL_O3,      // Aggressive optimizations
    OPT_LEVEL_Os,      // Optimize for size
    OPT_LEVEL_Oz       // Optimize for minimum size
};

/**
 * Pass function signatures
 */
using ModulePassFn = bool(IRModule* module, void* context);
using FunctionPassFn = bool(IRFunction* function, void* context);
using BlockPassFn = bool(IRBasicBlock* block, void* context);
using InstructionPassFn = bool(IRInstruction* inst, void* context);

/**
 * Pass analysis function - runs before the pass
 */
using PassAnalysisFn = void(IRModule* module, void* context);

/**
 * Pass cleanup function - runs after the pass
 */
using PassCleanupFn = void(void* context);

/**
 * Single optimization pass descriptor
 */
struct OptPass {
    OptPassId id;              // Pass identifier
    const char* name;          // Human-readable pass name
    const char* description;   // Pass description
    PassType type;             // Pass granularity
    
    // Pass functions (use appropriate one based on type)
    union {
        ModulePassFn* module_fn;
        FunctionPassFn* function_fn;
        BlockPassFn* block_fn;
        InstructionPassFn* inst_fn;
    } run;
    
    PassAnalysisFn* analysis;   // Optional analysis function
    PassCleanupFn* cleanup;     // Optional cleanup function
    void* context;             // Pass-specific context
    
    // Pass configuration
    bool enabled;              // Whether pass is enabled
    uint32_t priority;         // Execution priority (lower = earlier)
    uint32_t max_iterations;   // Max iterations for fixed-point
    
    // Pass dependencies (passes that must run before this one)
    OptPassId* dependencies;
    size_t dependency_count;
    
    // Pass statistics
    uint64_t run_count;        // Number of times run
    uint64_t change_count;     // Number of changes made
    uint64_t total_time_us;    // Total time in microseconds
    
    struct OptPass* next;      // Linked list for manager
};

/**
 * Pass manager statistics
 */
struct PassManagerStats {
    uint64_t total_passes_run;
    uint64_t total_changes;
    uint64_t total_iterations;
    uint64_t total_time_us;
    uint64_t passes_per_level[OPT_PASS_COUNT];
};

/**
 * Pass manager configuration
 */
struct PassManagerConfig {
    OptLevel level;            // Optimization level
    bool verify_after_pass;    // Verify IR after each pass
    bool print_stats;          // Print statistics after running
    bool debug_output;         // Print debug information
    uint32_t max_iterations;   // Max fixed-point iterations
    uint32_t max_passes;       // Max total passes to run
    bool run_dce;              // Enable dead code elimination
    bool run_cse;              // Enable common subexpression elimination
    bool run_copy_prop;        // Enable copy propagation
    bool run_const_fold;       // Enable constant folding
    bool run_const_prop;       // Enable constant propagation
    bool run_algebraic;        // Enable algebraic simplification
    bool run_strength;         // Enable strength reduction
};

/**
 * Pass manager structure
 */
struct PassManager {
    PassManagerConfig config;
    OptPass* passes;           // Linked list of registered passes
    size_t pass_count;         // Number of registered passes
    PassManagerStats stats;    // Accumulated statistics
    bool initialized;          // Whether manager is initialized
};

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Pass Manager Lifecycle
// ============================================================================

/**
 * Create a default pass manager configuration for given optimization level
 */
PassManagerConfig opt_pass_config_for_level(OptLevel level);

/**
 * Create a pass manager with default configuration
 */
PassManager* pass_manager_create(void);

/**
 * Create a pass manager with specific configuration
 */
PassManager* pass_manager_create_with_config(const PassManagerConfig* config);

/**
 * Destroy a pass manager and free resources
 */
void pass_manager_destroy(PassManager* pm);

// ============================================================================
// Pass Registration
// ============================================================================

/**
 * Create a new optimization pass
 */
OptPass* opt_pass_create(OptPassId id, const char* name, PassType type);

/** Destroy an unregistered optimization pass and release its dependencies. */
void opt_pass_destroy(OptPass* pass);

/**
 * Set the pass function for a module-level pass
 */
void opt_pass_set_module_fn(OptPass* pass, ModulePassFn* fn);

/**
 * Set the pass function for a function-level pass
 */
void opt_pass_set_function_fn(OptPass* pass, FunctionPassFn* fn);

/**
 * Set the pass function for a block-level pass
 */
void opt_pass_set_block_fn(OptPass* pass, BlockPassFn* fn);

/**
 * Set the pass function for an instruction-level pass
 */
void opt_pass_set_instruction_fn(OptPass* pass, InstructionPassFn* fn);

/**
 * Add a dependency to a pass
 */
void opt_pass_add_dependency(OptPass* pass, OptPassId dependency);

/**
 * Register a pass with the pass manager
 */
bool pass_manager_register(PassManager* pm, OptPass* pass);

/**
 * Register all standard optimization passes
 */
bool pass_manager_register_standard_passes(PassManager* pm);

/**
 * Unregister a pass by ID
 */
bool pass_manager_unregister(PassManager* pm, OptPassId id);

/**
 * Find a pass by ID
 */
OptPass* pass_manager_find_pass(PassManager* pm, OptPassId id);

/**
 * Enable or disable a specific pass
 */
void pass_manager_set_pass_enabled(PassManager* pm, OptPassId id, bool enabled);

// ============================================================================
// Running Passes
// ============================================================================

/**
 * Run all enabled passes on a module until convergence or max iterations
 */
bool pass_manager_run(PassManager* pm, IRModule* module);

/**
 * Run a specific pass on a module
 */
bool pass_manager_run_pass(PassManager* pm, OptPassId id, IRModule* module);

/**
 * Run passes for a specific optimization level
 */
bool pass_manager_run_level(PassManager* pm, OptLevel level, IRModule* module);

/**
 * Run a single iteration of all enabled passes
 */
bool pass_manager_run_iteration(PassManager* pm, IRModule* module);

// ============================================================================
// Statistics and Debugging
// ============================================================================

/**
 * Get pass manager statistics
 */
PassManagerStats pass_manager_get_stats(const PassManager* pm);

/**
 * Reset pass manager statistics
 */
void pass_manager_reset_stats(PassManager* pm);

/**
 * Print pass manager statistics
 */
void pass_manager_print_stats(const PassManager* pm);

/**
 * Print information about a specific pass
 */
void opt_pass_print_info(const OptPass* pass);

/**
 * Print information about all registered passes
 */
void pass_manager_print_passes(const PassManager* pm);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * Get the name of an optimization pass
 */
const char* opt_pass_get_name(OptPassId id);

/**
 * Get the name of an optimization level
 */
const char* opt_level_get_name(OptLevel level);

/**
 * Check if a pass should be enabled for a given level
 */
bool opt_pass_enabled_for_level(OptPassId id, OptLevel level);

/**
 * Verify IR module after transformation
 */
bool opt_pass_verify_module(IRModule* module);

#ifdef __cplusplus
}  // extern "C"
#endif


#endif /* VJ_OPT_PASS_H */
