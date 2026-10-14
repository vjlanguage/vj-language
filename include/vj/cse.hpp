/**
 * @file cse.h
 * @brief Common Subexpression Elimination (CSE) for VJ Language IR
 * 
 * CSE identifies and eliminates redundant computations by replacing
 * repeated expressions with previously computed values.
 * 
 * Example:
 *   Before CSE:
 *     %a = add %x, %y
 *     %b = mul %a, 2
 *     %c = add %x, %y   ; redundant
 *     %d = mul %c, 3
 *   
 *   After CSE:
 *     %a = add %x, %y
 *     %b = mul %a, 2
 *     %d = mul %a, 3    ; uses %a instead of %c
 */

#ifndef VJ_CSE_HPP
#define VJ_CSE_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Configuration
// ============================================================================

/**
 * CSE configuration options
 */
struct CSEConfig {
    bool local_only;           ///< Only do local (within block) CSE
    bool handle_loads;         ///< Track load expressions (memory CSE)
    bool handle_calls;         ///< Track pure function calls
    size_t max_expressions;    ///< Maximum expressions to track
};

/**
 * CSE statistics
 */
struct CSEStats {
    size_t expressions_eliminated;   ///< Number of redundant expressions removed
    size_t instructions_removed;     ///< Number of instructions removed
    size_t memory_ops_eliminated;    ///< Number of memory operations eliminated
};

/**
 * @brief Get default CSE configuration
 * @return Default configuration
 */
CSEConfig cse_default_config(void);

/**
 * @brief Get aggressive CSE configuration
 * @return Aggressive configuration
 */
CSEConfig cse_aggressive_config(void);

// ============================================================================
// Expression Representation
// ============================================================================

/**
 * Expression key for hashing
 */
struct ExprKey {
    IROpcode opcode;           ///< Operation
    IRValue* operands[4];      ///< Operand values
    size_t operand_count;      ///< Number of operands
};

/**
 * Expression entry in the available expressions table
 */
struct ExprEntry {
    ExprKey key;               ///< Expression key
    IRValue* value;            ///< Computed value
    IRInstruction* def;        ///< Defining instruction
    struct ExprEntry* next;    ///< Hash chain
};

/**
 * Available expressions table
 */
struct AvailableExpressions {
    ExprEntry** buckets;       ///< Hash buckets
    size_t bucket_count;       ///< Number of buckets
    size_t entry_count;        ///< Number of entries
};

// ============================================================================
// Expression Table Operations
// ============================================================================

/**
 * @brief Create an available expressions table
 * @param size Number of hash buckets
 * @return New table or NULL on failure
 */
AvailableExpressions* avail_expr_create(size_t size);

/**
 * @brief Destroy an available expressions table
 * @param table The table to destroy
 */
void avail_expr_destroy(AvailableExpressions* table);

/**
 * @brief Clear all entries from the table
 * @param table The table to clear
 */
void avail_expr_clear(AvailableExpressions* table);

/**
 * @brief Hash an expression key
 * @param key The expression key
 * @return Hash value
 */
uint32_t avail_expr_hash(const ExprKey* key);

/**
 * @brief Check if two expression keys are equal
 * @param a First key
 * @param b Second key
 * @return true if keys are equal
 */
bool avail_expr_key_equal(const ExprKey* a, const ExprKey* b);

/**
 * @brief Create expression key from instruction
 * @param inst The instruction
 * @return Expression key
 */
ExprKey avail_expr_make_key(IRInstruction* inst);

/**
 * @brief Look up an expression in the table
 * @param table The table
 * @param key The expression key
 * @return Entry if found, NULL otherwise
 */
ExprEntry* avail_expr_lookup(AvailableExpressions* table, const ExprKey* key);

/**
 * @brief Insert an expression into the table
 * @param table The table
 * @param key The expression key
 * @param value The computed value
 * @param def The defining instruction
 * @return true on success
 */
bool avail_expr_insert(AvailableExpressions* table, const ExprKey* key,
                       IRValue* value, IRInstruction* def);

/**
 * @brief Remove expressions that use a given value
 * @param table The table
 * @param value The value to invalidate
 */
void avail_expr_invalidate(AvailableExpressions* table, IRValue* value);

// ============================================================================
// CSE Analysis
// ============================================================================

/**
 * @brief Check if an instruction is a candidate for CSE
 * @param inst The instruction to check
 * @return true if the instruction can be subject to CSE
 */
bool cse_is_candidate(IRInstruction* inst);

/**
 * @brief Check if an instruction is commutative
 * @param opcode The operation
 * @return true if the operation is commutative
 */
bool cse_is_commutative(IROpcode opcode);

/**
 * @brief Normalize expression key (for commutative ops)
 * @param key The key to normalize (modified in place)
 */
void cse_normalize_key(ExprKey* key);

// ============================================================================
// Local CSE
// ============================================================================

/**
 * @brief Run local CSE on a single basic block
 * @param block The block to optimize
 * @param config Configuration options
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool cse_local_block(IRBasicBlock* block, const CSEConfig* config,
                     CSEStats* stats_out);

/**
 * @brief Run local CSE on all blocks of a function
 * @param func The function to optimize
 * @param config Configuration options
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool cse_local(IRFunction* func, const CSEConfig* config, CSEStats* stats_out);

// ============================================================================
// Global CSE
// ============================================================================

/**
 * @brief Run global CSE on a function
 * 
 * Global CSE considers expressions across basic blocks, using
 * dominator information to ensure correctness.
 * 
 * @param func The function to optimize
 * @param config Configuration options
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool cse_global(IRFunction* func, const CSEConfig* config, CSEStats* stats_out);

// ============================================================================
// Main API
// ============================================================================

/**
 * @brief Run CSE on a function
 * @param func The function to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool cse_function(IRFunction* func, const CSEConfig* config, CSEStats* stats_out);

/**
 * @brief Run CSE on all functions in a module
 * @param module The module to optimize
 * @param config Configuration options (or NULL for defaults)
 * @param stats_out Optional output statistics
 * @return true if any changes were made
 */
bool cse_module(IRModule* module, const CSEConfig* config, CSEStats* stats_out);

// ============================================================================
// Debugging
// ============================================================================

/**
 * @brief Print CSE statistics
 * @param stats The statistics to print
 */
void cse_print_stats(const CSEStats* stats);

/**
 * @brief Print available expressions table
 * @param table The table to print
 */
void cse_print_available(const AvailableExpressions* table);

#endif // VJ_CSE_H
