/**
 * @file tail_call.h
 * @brief Tail Call Optimization for VJ Language
 * 
 * Implements tail call optimization (TCO) to convert tail-recursive
 * calls into jumps, eliminating stack frame overhead.
 * 
 * Features:
 * - Self-recursion detection and optimization
 * - Mutual recursion handling
 * - Tail position analysis
 * - Stack frame reuse
 */

#ifndef VJ_TAIL_CALL_HPP
#define VJ_TAIL_CALL_HPP

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "vj/ir.hpp"

// ============================================================================
// Configuration
// ============================================================================

/**
 * @brief Tail call optimization configuration
 */
struct TailCallConfig {
    bool optimize_self_recursion;    // Optimize direct self-calls
    bool optimize_mutual_recursion;  // Optimize mutual recursion (A->B->A)
    bool verify_tail_position;       // Strict tail position checking
    uint32_t max_mutual_depth;       // Max depth for mutual recursion analysis
};

/**
 * @brief Statistics from tail call optimization
 */
struct TailCallStats {
    uint32_t self_tail_calls;       // Self-recursive tail calls optimized
    uint32_t mutual_tail_calls;     // Mutual recursive tail calls optimized
    uint32_t non_tail_calls;        // Calls in non-tail position (skipped)
    uint32_t frames_eliminated;     // Stack frames eliminated
};

// ============================================================================
// Configuration Functions
// ============================================================================

/**
 * @brief Get default tail call optimization configuration
 */
TailCallConfig tail_call_default_config(void);

/**
 * @brief Get aggressive tail call configuration
 */
TailCallConfig tail_call_aggressive_config(void);

// ============================================================================
// Tail Position Analysis
// ============================================================================

/**
 * @brief Check if an instruction is in tail position
 * 
 * A call is in tail position if:
 * 1. It's immediately followed by a return
 * 2. The return uses only the call's result
 * 3. There are no other operations between call and return
 * 
 * @param func Function to analyze
 * @param call_instr The call instruction to check
 * @return true if the call is in tail position
 */
bool tail_call_is_tail_position(IRFunction* func, IRInstruction* call_instr);

/**
 * @brief Check if a call is self-recursive (calls same function)
 */
bool tail_call_is_self_recursive(IRFunction* func, IRInstruction* call_instr);

/**
 * @brief Find all tail calls in a function
 * 
 * @param func Function to analyze
 * @param out_calls Output array for tail call instructions
 * @param max_calls Maximum number of calls to find
 * @return Number of tail calls found
 */
size_t tail_call_find_all(IRFunction* func, IRInstruction** out_calls, 
                          size_t max_calls);

// ============================================================================
// Optimization Functions
// ============================================================================

/**
 * @brief Optimize tail calls in a function
 * 
 * Converts tail calls to jumps back to function entry,
 * reusing the current stack frame.
 * 
 * @param func Function to optimize
 * @param config Configuration (NULL for defaults)
 * @param stats Output statistics (can be NULL)
 * @return true if any optimization was performed
 */
bool tail_call_optimize(IRFunction* func, const TailCallConfig* config,
                        TailCallStats* stats);

/**
 * @brief Optimize a single tail call
 */
bool tail_call_optimize_single(IRFunction* func, IRInstruction* call_instr);

/**
 * @brief Convenience wrapper for the optimization pass
 */
bool tail_call_function(IRFunction* func, const TailCallConfig* config,
                        TailCallStats* stats);

#endif /* VJ_TAIL_CALL_H */
