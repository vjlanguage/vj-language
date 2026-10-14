/**
 * @file escape.h
 * @brief Escape Analysis for VJ Compiler
 * 
 * Determines which allocations can be moved to the stack
 * instead of the heap (stack allocation).
 */

#ifndef VJ_ESCAPE_HPP
#define VJ_ESCAPE_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// ============================================================================
// Escape States
// ============================================================================

/**
 * Escape state of a value
 */
enum EscapeState {
    ESCAPE_UNKNOWN,     // Not yet analyzed
    ESCAPE_NO,          // Does not escape - can be stack allocated
    ESCAPE_ARG,         // Escapes via argument (may not escape if callee is analyzed)
    ESCAPE_RETURN,      // Returned from function - escapes
    ESCAPE_GLOBAL,      // Stored to global - escapes
    ESCAPE_HEAP,        // Stored to heap - escapes
    ESCAPE_YES,         // Definitely escapes
};

// ============================================================================
// Configuration
// ============================================================================

/**
 * Configuration for escape analysis
 */
struct EscapeConfig {
    bool analyze_arguments;     // Analyze argument escape
    bool interprocedural;       // Analyze across functions
    bool enable_stack_alloc;    // Convert non-escaping allocs to stack
    bool enable_scalar_repl;    // Replace aggregates with scalars
    uint32_t max_alloc_size;    // Max size for stack allocation (bytes)
    uint32_t max_depth;         // Max analysis depth
};

/**
 * Statistics for escape analysis
 */
struct EscapeStats {
    uint32_t values_analyzed;
    uint32_t escaping;
    uint32_t non_escaping;
    uint32_t stack_promoted;
    uint32_t scalars_replaced;
    uint32_t bytes_saved;
};

// ============================================================================
// Escape Info
// ============================================================================

/**
 * Information about an allocation site
 */
struct AllocInfo {
    IRInstruction* alloc;       // The allocation instruction
    EscapeState state;          // Current escape state
    uint32_t size;              // Allocation size (if known)
    bool is_array;              // Is this an array allocation
    bool can_stack_allocate;    // Can be converted to stack alloc
    bool can_scalar_replace;    // Can be replaced with scalars
    
    // Usage tracking
    uint32_t load_count;
    uint32_t store_count;
    uint32_t escape_points;
    
    struct AllocInfo* next;
};

/**
 * Escape analysis context for a function
 */
struct EscapeContext {
    IRFunction* function;
    AllocInfo* allocations;
    size_t alloc_count;
    EscapeConfig config;
    
    // Value -> EscapeState mapping (simplified)
    IRValue** tracked_values;
    EscapeState* value_states;
    size_t value_count;
    size_t value_capacity;
};

// ============================================================================
// Configuration Functions
// ============================================================================

/**
 * Get default escape analysis configuration
 */
EscapeConfig escape_default_config(void);

/**
 * Get aggressive configuration (more stack allocations)
 */
EscapeConfig escape_aggressive_config(void);

// ============================================================================
// Context Management
// ============================================================================

/**
 * Initialize escape context for a function
 */
void escape_context_init(EscapeContext* ctx, IRFunction* func,
                         const EscapeConfig* config);

/**
 * Free escape context
 */
void escape_context_free(EscapeContext* ctx);

// ============================================================================
// Escape Analysis
// ============================================================================

/**
 * Analyze escape state of a value
 */
EscapeState escape_analyze_value(EscapeContext* ctx, IRValue* value);

/**
 * Analyze all allocations in a function
 */
void escape_analyze_function(EscapeContext* ctx);

/**
 * Check if a value escapes
 */
bool escape_does_escape(EscapeContext* ctx, IRValue* value);

/**
 * Get escape state for an allocation
 */
EscapeState escape_get_state(EscapeContext* ctx, IRInstruction* alloc);

// ============================================================================
// Optimization
// ============================================================================

/**
 * Promote non-escaping heap allocations to stack
 */
bool escape_promote_to_stack(IRFunction* func, EscapeContext* ctx,
                             EscapeStats* stats);

/**
 * Replace aggregate allocations with scalar values
 */
bool escape_scalar_replacement(IRFunction* func, EscapeContext* ctx,
                               EscapeStats* stats);

// ============================================================================
// Main Entry Points
// ============================================================================

/**
 * Run escape analysis and optimizations on a function
 */
bool escape_optimize(IRFunction* func, const EscapeConfig* config,
                     EscapeStats* stats);

/**
 * Run escape analysis and optimizations on a module
 */
bool escape_optimize_module(IRModule* module, const EscapeConfig* config,
                            EscapeStats* stats);

/**
 * Just analyze (don't optimize) - useful for debugging
 */
void escape_analyze_only(IRFunction* func, const EscapeConfig* config,
                         EscapeStats* stats);

/**
 * Print escape analysis results (for debugging)
 */
void escape_print_results(EscapeContext* ctx, FILE* out);

#endif // VJ_ESCAPE_H
