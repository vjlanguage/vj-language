/**
 * @file loop_opt.h
 * @brief Loop Optimizations for VJ Language
 * 
 * Implements various loop optimizations:
 * - Loop invariant code motion (LICM)
 * - Loop unrolling
 * - Induction variable optimization
 * - Loop strength reduction
 * - Loop fusion
 */

#ifndef VJ_LOOP_OPT_HPP
#define VJ_LOOP_OPT_HPP

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "vj/ir.hpp"

// ============================================================================
// Loop Structure
// ============================================================================

/**
 * @brief Represents a natural loop in the CFG
 */
struct LoopInfo {
    IRBasicBlock* header;           // Loop header block
    IRBasicBlock* preheader;        // Block before loop (for LICM)
    IRBasicBlock* latch;            // Back-edge source
    IRBasicBlock** body_blocks;     // Blocks in loop body
    size_t body_count;         // Number of body blocks
    
    IRValue* induction_var;    // Primary induction variable
    IRValue* init_value;       // Initial value
    IRValue* step_value;       // Step value
    IRValue* bound_value;      // Loop bound
    
    uint32_t trip_count;       // Number of iterations (0 if unknown)
    bool is_countable;         // Can we count iterations?
    bool has_calls;            // Contains function calls
    bool has_side_effects;     // Contains side effects
    
    struct LoopInfo* parent;   // Parent loop (if nested)
    struct LoopInfo* child;    // First child loop
    struct LoopInfo* sibling;  // Next sibling loop
};

// ============================================================================
// Configuration
// ============================================================================

/**
 * @brief Loop optimization configuration
 */
struct LoopOptConfig {
    // Loop Invariant Code Motion
    bool enable_licm;           // Enable LICM
    bool hoist_loads;           // Hoist loop-invariant loads
    bool hoist_stores;          // Hoist stores (requires alias analysis)
    
    // Loop Unrolling
    bool enable_unroll;         // Enable loop unrolling
    uint32_t unroll_threshold;  // Max instructions to unroll
    uint32_t max_unroll_factor; // Maximum unroll factor
    bool unroll_small_loops;    // Fully unroll small loops
    
    // Induction Variables
    bool enable_iv_opt;         // Enable IV optimization
    bool reduce_strength;       // Apply strength reduction to IVs
    
    // Other
    bool analyze_aliasing;      // Perform alias analysis for safety
};

/**
 * @brief Statistics from loop optimization
 */
struct LoopOptStats {
    uint32_t loops_found;           // Total loops found
    uint32_t loops_optimized;       // Loops that were optimized
    uint32_t invariants_hoisted;    // Instructions hoisted by LICM
    uint32_t loops_unrolled;        // Loops unrolled
    uint32_t total_unroll_factor;   // Sum of unroll factors
    uint32_t ivs_optimized;         // Induction variables optimized
};

// ============================================================================
// Configuration Functions
// ============================================================================

/**
 * @brief Get default loop optimization configuration
 */
LoopOptConfig loop_opt_default_config(void);

/**
 * @brief Get aggressive loop optimization configuration
 */
LoopOptConfig loop_opt_aggressive_config(void);

/**
 * @brief Get configuration optimized for code size
 */
LoopOptConfig loop_opt_size_config(void);

// ============================================================================
// Loop Analysis
// ============================================================================

/**
 * @brief Find all natural loops in a function
 * 
 * @param func Function to analyze
 * @param out_loops Output array for loop info
 * @param max_loops Maximum loops to find
 * @return Number of loops found
 */
size_t loop_find_all(IRFunction* func, LoopInfo** out_loops, size_t max_loops);

/**
 * @brief Free loop info structure
 */
void loop_info_free(LoopInfo* loop);

/**
 * @brief Check if a block is inside a loop
 */
bool loop_contains_block(LoopInfo* loop, IRBasicBlock* block);

/**
 * @brief Check if an instruction is loop-invariant
 */
bool loop_is_invariant(LoopInfo* loop, IRInstruction* instr);

/**
 * @brief Get the loop's induction variable info
 */
bool loop_get_induction_var(LoopInfo* loop, IRValue** var, 
                            IRValue** init, IRValue** step);

/**
 * @brief Compute the trip count if possible
 */
bool loop_compute_trip_count(LoopInfo* loop, uint32_t* count);

// ============================================================================
// Loop Invariant Code Motion
// ============================================================================

/**
 * @brief Move loop-invariant code out of the loop
 * 
 * @param func Function containing the loop
 * @param loop Loop to optimize
 * @param config Configuration
 * @param stats Output statistics
 * @return true if any code was moved
 */
bool loop_hoist_invariants(IRFunction* func, LoopInfo* loop,
                           const LoopOptConfig* config, LoopOptStats* stats);

// ============================================================================
// Loop Unrolling
// ============================================================================

/**
 * @brief Unroll a loop by a given factor
 * 
 * @param func Function containing the loop
 * @param loop Loop to unroll
 * @param factor Unroll factor (2, 4, 8, etc.)
 * @param config Configuration
 * @return true if unrolling was performed
 */
bool loop_unroll(IRFunction* func, LoopInfo* loop, uint32_t factor,
                 const LoopOptConfig* config);

/**
 * @brief Fully unroll a loop with known trip count
 */
bool loop_unroll_fully(IRFunction* func, LoopInfo* loop);

/**
 * @brief Decide the best unroll factor for a loop
 */
uint32_t loop_decide_unroll_factor(LoopInfo* loop, const LoopOptConfig* config);

// ============================================================================
// Induction Variable Optimization
// ============================================================================

/**
 * @brief Optimize induction variables in a loop
 * 
 * Applies strength reduction (multiply -> add) and
 * eliminates redundant IVs.
 */
bool loop_optimize_ivs(IRFunction* func, LoopInfo* loop,
                       const LoopOptConfig* config, LoopOptStats* stats);

// ============================================================================
// Main Optimization Entry Points
// ============================================================================

/**
 * @brief Run all loop optimizations on a function
 */
bool loop_optimize(IRFunction* func, const LoopOptConfig* config,
                   LoopOptStats* stats);

/**
 * @brief Convenience wrapper for the optimization pass
 */
bool loop_opt_function(IRFunction* func, const LoopOptConfig* config,
                       LoopOptStats* stats);

/**
 * @brief Run loop invariant code motion pass
 */
bool loop_invariant_motion(IRFunction* func, const LoopOptConfig* config,
                           LoopOptStats* stats);

/**
 * @brief Run loop unrolling pass
 */
bool loop_unroll_pass(IRFunction* func, const LoopOptConfig* config,
                      LoopOptStats* stats);

#endif /* VJ_LOOP_OPT_H */
