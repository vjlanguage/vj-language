/**
 * @file lambda_opt.h
 * @brief Lambda-Specific Optimization Pass
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * Implements optimizations specific to lambda expressions:
 * - Lambda inlining (aggressive inlining of small lambdas)
 * - Capture optimization (eliminate unnecessary captures)
 * - Lambda lifting (convert closures to top-level functions)
 */

#ifndef VJ_LAMBDA_OPT_HPP
#define VJ_LAMBDA_OPT_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Configuration
// ============================================================================

/**
 * @brief Lambda optimization configuration
 */
struct LambdaOptConfig {
    // Inlining
    bool enable_lambda_inline;        // Enable lambda inlining
    size_t inline_size_threshold;     // Max lambda size for inlining
    bool inline_hot_lambdas;          // Inline frequently-called lambdas
    bool inline_once_lambdas;         // Inline lambdas called once

    // Capture optimization
    bool enable_capture_opt;          // Enable capture optimization
    bool eliminate_dead_captures;     // Remove unused captures
    bool promote_captures_to_params;  // Convert captures to parameters
    bool share_captures;              // Share captures across lambdas

    // Lambda lifting
    bool enable_lambda_lifting;       // Enable lambda lifting
    bool lift_non_capturing;          // Lift non-capturing lambdas
    bool lift_single_capture;         // Lift lambdas with single capture
    size_t max_captures_for_lifting;  // Max captures to lift

    // Analysis
    bool analyze_escape;              // Use escape analysis
    bool analyze_call_graph;          // Build call graph

    // Heuristics
    size_t small_lambda_size;         // Size of "small" lambda (instructions)
    size_t hot_call_threshold;        // Calls needed to be "hot"
    size_t max_inline_depth;          // Max lambda inlining depth
    size_t max_lifted_params;         // Max params after lifting
};

/**
 * @brief Get default lambda optimization config
 * @return Default configuration
 */
LambdaOptConfig lambda_opt_default_config(void);

/**
 * @brief Get aggressive lambda optimization config (O3)
 * @return Aggressive configuration
 */
LambdaOptConfig lambda_opt_aggressive_config(void);

/**
 * @brief Get size-optimized lambda config (Os)
 * @return Size-optimized configuration
 */
LambdaOptConfig lambda_opt_size_config(void);

// ============================================================================
// Lambda Analysis
// ============================================================================

/**
 * @brief Lambda metadata for optimization
 */
struct LambdaInfo {
    IRFunction* lambda_func;          // Lambda function
    const char* name;                 // Lambda name
    size_t instruction_count;         // Number of instructions
    size_t capture_count;             // Number of captures
    size_t call_count;                // Number of call sites
    bool is_hot;                      // Called frequently?
    bool is_pure;                     // Has no side effects?
    bool escapes;                     // Escapes to heap?
    bool recursive;                   // Recursive lambda?
    size_t* dead_captures;            // Indices of unused captures
    size_t dead_capture_count;        // Number of dead captures
    struct LambdaInfo* next;          // Linked list
};

/**
 * @brief Lambda optimization context
 */
struct LambdaOptContext {
    IRModule* module;                 // Module being optimized
    LambdaOptConfig config;           // Configuration
    LambdaInfo* lambdas;              // Linked list of lambda info
    size_t lambda_count;              // Total lambdas
    size_t inlined_count;             // Lambdas inlined
    size_t lifted_count;              // Lambdas lifted
    size_t captures_eliminated;       // Captures removed
    size_t current_inline_depth;      // Current inline depth (for recursion limit)
};

/**
 * @brief Initialize lambda optimization context
 * @param ctx Context to initialize
 * @param module IR module
 * @param config Configuration (NULL for default)
 */
void lambda_opt_context_init(LambdaOptContext* ctx, IRModule* module,
                              const LambdaOptConfig* config);

/**
 * @brief Free lambda optimization context
 * @param ctx Context to free
 */
void lambda_opt_context_free(LambdaOptContext* ctx);

/**
 * @brief Analyze lambdas in module
 * @param ctx Lambda optimization context
 * @return true on success
 */
bool lambda_opt_analyze(LambdaOptContext* ctx);

// ============================================================================
// Lambda Inlining
// ============================================================================

/**
 * @brief Check if lambda should be inlined
 * @param ctx Optimization context
 * @param info Lambda information
 * @return true if should inline
 */
bool lambda_opt_should_inline(const LambdaOptContext* ctx, const LambdaInfo* info);

/**
 * @brief Inline all eligible lambdas
 * @param ctx Optimization context
 * @return Number of lambdas inlined
 */
size_t lambda_opt_inline_lambdas(LambdaOptContext* ctx);

/**
 * @brief Inline a specific lambda at call site
 * @param ctx Optimization context
 * @param lambda Lambda to inline
 * @param call_instr Call instruction
 * @return true on success
 */
bool lambda_opt_inline_at_site(LambdaOptContext* ctx, IRFunction* lambda,
                                IRInstruction* call_instr);

// ============================================================================
// Capture Optimization
// ============================================================================

/**
 * @brief Optimize captures in lambda
 * @param ctx Optimization context
 * @param info Lambda information
 * @return Number of captures eliminated
 */
size_t lambda_opt_optimize_captures(LambdaOptContext* ctx, LambdaInfo* info);

/**
 * @brief Find dead (unused) captures
 * @param ctx Optimization context
 * @param info Lambda information
 * @return true if dead captures found
 */
bool lambda_opt_find_dead_captures(LambdaOptContext* ctx, LambdaInfo* info);

/**
 * @brief Remove dead captures from lambda
 * @param ctx Optimization context
 * @param lambda Lambda function
 * @param dead_captures Array of capture indices to remove
 * @param count Number of dead captures
 * @return true on success
 */
bool lambda_opt_remove_dead_captures(LambdaOptContext* ctx, IRFunction* lambda,
                                      const size_t* dead_captures, size_t count);

/**
 * @brief Convert captures to parameters
 * @param ctx Optimization context
 * @param lambda Lambda function
 * @return true on success
 */
bool lambda_opt_captures_to_params(LambdaOptContext* ctx, IRFunction* lambda);

// ============================================================================
// Lambda Lifting
// ============================================================================

/**
 * @brief Check if lambda can be lifted
 * @param ctx Optimization context
 * @param info Lambda information
 * @return true if can lift
 */
bool lambda_opt_can_lift(const LambdaOptContext* ctx, const LambdaInfo* info);

/**
 * @brief Lift lambda to top-level function
 * @param ctx Optimization context
 * @param lambda Lambda to lift
 * @return Lifted function (or NULL on failure)
 */
IRFunction* lambda_opt_lift_lambda(LambdaOptContext* ctx, IRFunction* lambda);

/**
 * @brief Lift all eligible lambdas in module
 * @param ctx Optimization context
 * @return Number of lambdas lifted
 */
size_t lambda_opt_lift_all(LambdaOptContext* ctx);

// ============================================================================
// Main Optimization Entry Point
// ============================================================================

/**
 * @brief Run lambda optimization pass on module
 * @param module IR module to optimize
 * @param config Configuration (NULL for default)
 * @return true on success
 */
bool lambda_optimize_module(IRModule* module, const LambdaOptConfig* config);

/**
 * @brief Run lambda optimization pass on function
 * @param func Function to optimize
 * @param config Configuration (NULL for default)
 * @return true on success
 */
bool lambda_optimize_function(IRFunction* func, const LambdaOptConfig* config);

/**
 * @brief Lower captured closures for native (LLVM) codegen.
 *
 * Promotes lambda capture slots to extra parameters and inserts per-site bind
 * wrappers so IR_CLOSURE sites become zero-capture function pointers.
 *
 * @param module IR module to transform in-place
 * @return true on success
 */
bool native_closure_bind_lower(IRModule* module);

#endif // VJ_LAMBDA_OPT_H
