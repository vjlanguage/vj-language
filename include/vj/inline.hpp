/**
 * @file inline.h
 * @brief Function Inlining Optimization
 * 
 * Provides function inlining with heuristics for size/speed tradeoffs.
 */

#ifndef VJ_INLINE_HPP
#define VJ_INLINE_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Inlining Decision
// ============================================================================

/**
 * Decision for whether to inline a call
 */
enum InlineDecision {
    INLINE_NO,              // Do not inline
    INLINE_YES,             // Inline the call
    INLINE_ALWAYS,          // Always inline (e.g., marked inline)
    INLINE_PARTIAL,         // Partially inline (clone and simplify)
};

/**
 * Reason for inline decision
 */
enum InlineReason {
    INLINE_REASON_TOO_LARGE,
    INLINE_REASON_TOO_DEEP,
    INLINE_REASON_RECURSIVE,
    INLINE_REASON_INDIRECT,
    INLINE_REASON_VARARGS,
    INLINE_REASON_NO_BODY,
    INLINE_REASON_SINGLE_CALLER,
    INLINE_REASON_HOT_PATH,
    INLINE_REASON_SMALL,
    INLINE_REASON_ALWAYS_HINT,
    INLINE_REASON_NEVER_HINT,
    INLINE_REASON_BUDGET_EXCEEDED,
    INLINE_REASON_HEURISTIC,
};

// ============================================================================
// Inlining Configuration
// ============================================================================

/**
 * Configuration for function inlining
 */
struct InlineConfig {
    // Size thresholds
    uint32_t small_func_threshold;  // Always inline functions smaller than this
    uint32_t inline_threshold;      // Max instructions to inline
    uint32_t hot_threshold;         // Threshold for hot call sites
    
    // Depth limits
    uint32_t max_depth;             // Max inline depth (to prevent explosion)
    uint32_t max_recursion;         // Max recursive inlines
    
    // Budget
    int32_t inline_budget;          // Total inlining budget
    
    // Feature flags
    bool respect_hints;             // Respect inline/noinline hints
    bool inline_cold;               // Inline in cold paths
    bool inline_recursive;          // Inline recursive functions
    bool inline_indirect;           // Inline through function pointers
    bool partial_inlining;          // Enable partial inlining
    
    // Cost adjustments
    int32_t call_cost;              // Cost of a call (negative = bonus for inlining)
    int32_t arg_bonus;              // Bonus per constant argument
    int32_t single_caller_bonus;    // Bonus if only one call site
};

/**
 * Statistics for inlining
 */
struct InlineStats {
    uint32_t calls_analyzed;
    uint32_t calls_inlined;
    uint32_t calls_skipped;
    uint32_t instructions_added;
    uint32_t functions_deleted;
    int32_t budget_remaining;
    InlineReason last_skip_reason;
};

/**
 * Information about an inline candidate
 */
struct InlineCandidate {
    IRInstruction* call_site;       // The call instruction
    IRFunction* callee;             // The function to inline
    IRFunction* caller;             // The calling function
    
    uint32_t callee_size;           // Size of callee in instructions
    uint32_t call_count;            // Number of call sites
    uint32_t depth;                 // Current inline depth
    
    int32_t cost;                   // Computed cost (lower = better)
    InlineDecision decision;
    InlineReason reason;
    
    bool is_recursive;
    bool is_indirect;
    bool is_hot;
    bool has_inline_hint;
    bool has_noinline_hint;
};

// ============================================================================
// Configuration Functions
// ============================================================================

/**
 * Get default inlining configuration
 */
InlineConfig inline_default_config(void);

/**
 * Get aggressive inlining configuration (for -O3)
 */
InlineConfig inline_aggressive_config(void);

/**
 * Get size-focused configuration (for -Os)
 */
InlineConfig inline_size_config(void);

// ============================================================================
// Call Analysis
// ============================================================================

/**
 * Count call sites to a function
 */
uint32_t inline_count_call_sites(IRModule* module, IRFunction* func);

/**
 * Get the size of a function in IR instructions
 */
uint32_t inline_get_function_size(IRFunction* func);

/**
 * Check if a call is recursive
 */
bool inline_is_recursive(IRFunction* caller, IRFunction* callee);

/**
 * Check if a call is through a function pointer
 */
bool inline_is_indirect(IRInstruction* call);

// ============================================================================
// Inlining Decisions
// ============================================================================

/**
 * Analyze a call site for inlining
 */
void inline_analyze_call(InlineCandidate* candidate, const InlineConfig* config);

/**
 * Compute cost of inlining a call
 * Lower cost = more likely to inline
 */
int32_t inline_compute_cost(InlineCandidate* candidate, const InlineConfig* config);

/**
 * Decide whether to inline a specific call
 */
InlineDecision inline_should_inline(InlineCandidate* candidate, 
                                    const InlineConfig* config);

// ============================================================================
// Inlining Transformation
// ============================================================================

/**
 * Inline a function call
 * Replaces the call with the callee's body
 * 
 * @param call The call instruction to inline
 * @param callee The function being called
 * @return true if inlining succeeded
 */
bool inline_call(IRInstruction* call, IRFunction* callee);

/**
 * Inline all calls to a function (if eligible)
 */
bool inline_function_calls(IRModule* module, IRFunction* func,
                           const InlineConfig* config, InlineStats* stats);

// ============================================================================
// Main Entry Points
// ============================================================================

/**
 * Run inlining pass on a function
 */
bool inline_optimize_function(IRFunction* func, IRModule* module,
                              const InlineConfig* config, InlineStats* stats);

/**
 * Run inlining pass on entire module
 */
bool inline_optimize_module(IRModule* module, const InlineConfig* config,
                            InlineStats* stats);

/**
 * Delete dead functions after inlining
 */
uint32_t inline_delete_dead_functions(IRModule* module);

#endif // VJ_INLINE_H
