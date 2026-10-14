/**
 * @file dce.h
 * @brief Dead Code Elimination (DCE) for VJ Language IR
 * 
 * This module implements dead code elimination, which removes instructions
 * whose results are never used and removes unreachable basic blocks.
 * 
 * Two types of DCE are provided:
 * 1. Simple DCE - Removes instructions with unused results
 * 2. Aggressive DCE - Uses mark-sweep to find live instructions
 * 
 * Example:
 *   Before DCE:
 *     %x = add 1, 2    ; dead - never used
 *     %y = mul 3, 4    ; live - used in return
 *     ret %y
 *   
 *   After DCE:
 *     %y = mul 3, 4
 *     ret %y
 */

#ifndef VJ_DCE_HPP
#define VJ_DCE_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Configuration
// ============================================================================

/**
 * DCE configuration options
 */
struct DCEConfig {
    bool remove_unreachable_blocks;  ///< Remove unreachable basic blocks
    bool remove_dead_stores;         ///< Remove stores to dead memory (aggressive)
    bool remove_dead_branches;       ///< Simplify branches to unreachable blocks
    bool preserve_side_effects;      ///< Keep instructions with side effects
    bool aggressive_mode;            ///< Use aggressive mark-sweep DCE
};

/**
 * DCE statistics
 */
struct DCEStats {
    size_t instructions_removed;     ///< Number of dead instructions removed
    size_t blocks_removed;           ///< Number of unreachable blocks removed
    size_t branches_simplified;      ///< Number of branches simplified
    size_t phi_operands_removed;     ///< Number of dead phi operands removed
};

/**
 * @brief Get default DCE configuration
 * @return Default configuration with conservative settings
 */
DCEConfig dce_default_config(void);

/**
 * @brief Get aggressive DCE configuration
 * @return Aggressive configuration for maximum dead code removal
 */
DCEConfig dce_aggressive_config(void);

// ============================================================================
// Liveness Analysis
// ============================================================================

/**
 * Liveness information for a value
 */
struct LivenessInfo {
    IRValue** live_values;           ///< Array of live values
    size_t live_count;               ///< Number of live values
    size_t capacity;                 ///< Capacity of live values array
    
    bool* block_reachable;           ///< Reachability of each block
    size_t block_count;              ///< Number of blocks tracked
};

/**
 * @brief Create liveness information for a function
 * @param func The function to analyze
 * @return New liveness info or NULL on failure
 */
LivenessInfo* liveness_create(IRFunction* func);

/**
 * @brief Destroy liveness information
 * @param info The liveness info to destroy
 */
void liveness_destroy(LivenessInfo* info);

/**
 * @brief Check if a value is live
 * @param info The liveness information
 * @param value The value to check
 * @return true if the value is live
 */
bool liveness_is_live(LivenessInfo* info, IRValue* value);

/**
 * @brief Mark a value as live
 * @param info The liveness information
 * @param value The value to mark live
 */
void liveness_mark_live(LivenessInfo* info, IRValue* value);

/**
 * @brief Check if a block is reachable
 * @param info The liveness information
 * @param block The block to check
 * @return true if the block is reachable
 */
bool liveness_is_reachable(LivenessInfo* info, IRBasicBlock* block);

/**
 * @brief Mark a block as reachable
 * @param info The liveness information
 * @param block The block to mark reachable
 */
void liveness_mark_reachable(LivenessInfo* info, IRBasicBlock* block);

// ============================================================================
// Instruction Properties
// ============================================================================

/**
 * @brief Check if an instruction has side effects
 * @param inst The instruction to check
 * @return true if the instruction has side effects
 */
bool dce_has_side_effects(IRInstruction* inst);

/**
 * @brief Check if an instruction is a terminator
 * @param inst The instruction to check
 * @return true if the instruction is a terminator
 */
bool dce_is_terminator(IRInstruction* inst);

/**
 * @brief Check if an instruction is critical (always live)
 * @param inst The instruction to check
 * @return true if the instruction is critical
 */
bool dce_is_critical(IRInstruction* inst);

/**
 * @brief Check if an instruction's result is used
 * @param inst The instruction to check
 * @param func The containing function
 * @return true if the instruction's result is used
 */
bool dce_result_is_used(IRInstruction* inst, IRFunction* func);

// ============================================================================
// Simple DCE
// ============================================================================

/**
 * @brief Run simple dead code elimination on a function
 * 
 * Simple DCE removes instructions whose results are not used.
 * It iterates until no more dead code is found.
 * 
 * @param func The function to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool dce_simple(IRFunction* func, const DCEConfig* config, DCEStats* stats_out);

/**
 * @brief Run simple DCE on all functions in a module
 * @param module The module to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool dce_simple_module(IRModule* module, const DCEConfig* config, DCEStats* stats_out);

// ============================================================================
// Aggressive DCE (Mark-Sweep)
// ============================================================================

/**
 * @brief Run aggressive dead code elimination on a function
 * 
 * Aggressive DCE uses a mark-sweep algorithm:
 * 1. Mark all critical instructions as live
 * 2. Propagate liveness through operands
 * 3. Remove all unmarked instructions
 * 
 * @param func The function to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool dce_aggressive(IRFunction* func, const DCEConfig* config, DCEStats* stats_out);

/**
 * @brief Run aggressive DCE on all functions in a module
 * @param module The module to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool dce_aggressive_module(IRModule* module, const DCEConfig* config, DCEStats* stats_out);

// ============================================================================
// Unreachable Code Elimination
// ============================================================================

/**
 * @brief Compute reachable blocks from entry
 * @param func The function to analyze
 * @param info Output liveness info with reachability
 */
void dce_compute_reachable(IRFunction* func, LivenessInfo* info);

/**
 * @brief Remove unreachable blocks from a function
 * @param func The function to optimize
 * @param stats_out Optional output statistics
 * @return Number of blocks removed
 */
size_t dce_remove_unreachable_blocks(IRFunction* func, DCEStats* stats_out);

/**
 * @brief Simplify branches to unreachable blocks
 * @param func The function to optimize
 * @param info Liveness info with reachability
 * @param stats_out Optional output statistics
 * @return Number of branches simplified
 */
size_t dce_simplify_unreachable_branches(IRFunction* func, LivenessInfo* info,
                                          DCEStats* stats_out);

// ============================================================================
// Main API
// ============================================================================

/**
 * @brief Run dead code elimination on a function
 * 
 * This is the main entry point that runs either simple or aggressive DCE
 * based on configuration.
 * 
 * @param func The function to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool dce_function(IRFunction* func, const DCEConfig* config, DCEStats* stats_out);

/**
 * @brief Run dead code elimination on a module
 * @param module The module to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool dce_module(IRModule* module, const DCEConfig* config, DCEStats* stats_out);

// ============================================================================
// Debugging
// ============================================================================

/**
 * @brief Print DCE statistics
 * @param stats The statistics to print
 */
void dce_print_stats(const DCEStats* stats);

/**
 * @brief Print liveness information
 * @param info The liveness info to print
 */
void dce_print_liveness(const LivenessInfo* info);

#endif // VJ_DCE_H
