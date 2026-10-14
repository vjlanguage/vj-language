#ifndef VJ_CFG_HPP
#define VJ_CFG_HPP

#include "vj/ir.hpp"
#include <stdbool.h>

// ============================================================================
// Control Flow Graph (CFG) Analysis
// ============================================================================

// CFG construction and analysis utilities for IR functions

// ============================================================================
// CFG Construction
// ============================================================================

/**
 * Build control flow graph edges for a function.
 * Analyzes all terminator instructions and connects basic blocks.
 *
 * @param func The function to build CFG for
 * @return true on success, false on error
 */
bool cfg_build(IRFunction* func);

/**
 * Verify CFG integrity.
 * Checks that all blocks are reachable, terminators are correct, etc.
 *
 * @param func The function to verify
 * @return true if CFG is valid, false otherwise
 */
bool cfg_verify(IRFunction* func);

// ============================================================================
// Basic Block Analysis
// ============================================================================

/**
 * Check if a basic block is empty (no instructions).
 */
bool cfg_block_is_empty(IRBasicBlock* block);

/**
 * Check if a basic block has a terminator instruction.
 */
bool cfg_block_has_terminator(IRBasicBlock* block);

/**
 * Get the terminator instruction of a basic block.
 *
 * @return The terminator instruction, or NULL if none
 */
IRInstruction* cfg_block_get_terminator(IRBasicBlock* block);

/**
 * Check if a basic block is reachable from entry.
 */
bool cfg_block_is_reachable(IRBasicBlock* block);

// ============================================================================
// Dominance Analysis
// ============================================================================

/**
 * Compute immediate dominators for all blocks in a function.
 * Uses the iterative algorithm by Cooper, Harvey, and Kennedy.
 *
 * Sets the 'idom' field in each basic block.
 *
 * @param func The function to compute dominators for
 */
void cfg_compute_dominators(IRFunction* func);

/**
 * Build dominator tree from immediate dominator information.
 * Populates dom_children arrays for each block.
 *
 * @param func The function to build dominator tree for
 */
void cfg_build_dominator_tree(IRFunction* func);

/**
 * Check if block 'a' dominates block 'b'.
 *
 * @param a The potential dominator
 * @param b The block being checked
 * @return true if 'a' dominates 'b'
 */
bool cfg_dominates(IRBasicBlock* a, IRBasicBlock* b);

/**
 * Check if block 'a' strictly dominates block 'b'.
 * (dominates but is not equal to)
 *
 * @param a The potential dominator
 * @param b The block being checked
 * @return true if 'a' strictly dominates 'b'
 */
bool cfg_strictly_dominates(IRBasicBlock* a, IRBasicBlock* b);

/**
 * Get the dominator frontier for a basic block.
 * The dominator frontier is the set of blocks where dominance ends.
 *
 * @param block The block to compute frontier for
 * @param frontier Output array of blocks in the frontier
 * @param count Output parameter for frontier size
 */
void cfg_compute_dominance_frontier(IRBasicBlock* block,
                                    IRBasicBlock*** frontier,
                                    size_t* count);

// ============================================================================
// Post-Dominance Analysis
// ============================================================================

/**
 * Compute post-dominators for all blocks in a function.
 * Post-dominator: block A post-dominates B if all paths from B to exit go through A.
 *
 * @param func The function to compute post-dominators for
 */
void cfg_compute_post_dominators(IRFunction* func);

/**
 * Check if block 'a' post-dominates block 'b'.
 */
bool cfg_post_dominates(IRBasicBlock* a, IRBasicBlock* b);

// ============================================================================
// Loop Analysis
// ============================================================================

/**
 * Information about a natural loop in the CFG.
 */
struct CFGLoop {
    IRBasicBlock* header;           // Loop header (dominates all blocks in loop)
    IRBasicBlock** blocks;          // Blocks in the loop
    size_t block_count;

    IRBasicBlock** back_edges;      // Blocks with back edges to header
    size_t back_edge_count;

    struct CFGLoop* parent;         // Parent loop (for nested loops)
    struct CFGLoop** children;      // Child loops
    size_t child_count;

    int depth;                      // Nesting depth
};

/**
 * Detect all natural loops in a function.
 * Returns an array of loop structures.
 *
 * @param func The function to analyze
 * @param loops Output array of detected loops
 * @param count Output parameter for loop count
 */
void cfg_detect_loops(IRFunction* func, CFGLoop*** loops, size_t* count);

/**
 * Check if a basic block is in a loop.
 */
bool cfg_block_in_loop(IRBasicBlock* block, CFGLoop* loop);

/**
 * Get the loop depth of a basic block (0 if not in any loop).
 */
int cfg_get_loop_depth(IRBasicBlock* block, CFGLoop** loops, size_t loop_count);

/**
 * Free loop analysis results.
 */
void cfg_free_loops(CFGLoop** loops, size_t count);

// ============================================================================
// Reachability Analysis
// ============================================================================

/**
 * Mark all reachable blocks from entry.
 * Sets a flag or populates a list.
 *
 * @param func The function to analyze
 * @param reachable Output array of booleans (indexed by block id)
 */
void cfg_compute_reachability(IRFunction* func, bool** reachable);

/**
 * Remove unreachable basic blocks from a function.
 *
 * @param func The function to clean up
 * @return Number of blocks removed
 */
size_t cfg_remove_unreachable_blocks(IRFunction* func);

// ============================================================================
// Traversal Utilities
// ============================================================================

/**
 * Callback function for block traversal.
 * Return false to stop traversal.
 */
using CFGBlockVisitor = bool(IRBasicBlock* block, void* user_data);

/**
 * Perform depth-first traversal of CFG.
 *
 * @param func The function to traverse
 * @param visitor Callback function for each block
 * @param user_data User data passed to callback
 */
void cfg_traverse_dfs(IRFunction* func, CFGBlockVisitor* visitor, void* user_data);

/**
 * Perform breadth-first traversal of CFG.
 */
void cfg_traverse_bfs(IRFunction* func, CFGBlockVisitor* visitor, void* user_data);

/**
 * Get reverse post-order traversal of CFG.
 * Common ordering for forward dataflow analysis.
 *
 * @param func The function to traverse
 * @param blocks Output array of blocks in RPO order
 * @param count Output parameter for block count
 */
void cfg_get_reverse_post_order(IRFunction* func, IRBasicBlock*** blocks, size_t* count);

/**
 * Get post-order traversal of CFG.
 * Common ordering for backward dataflow analysis.
 *
 * @param func The function to traverse
 * @param blocks Output array of blocks in post-order
 * @param count Output parameter for block count
 */
void cfg_get_post_order(IRFunction* func, IRBasicBlock*** blocks, size_t* count);

// ============================================================================
// CFG Manipulation
// ============================================================================

/**
 * Split a basic block at the given instruction.
 * Creates a new block with instructions from split point onwards.
 *
 * @param block The block to split
 * @param at_inst The instruction to split at (becomes first in new block)
 * @return The new basic block
 */
IRBasicBlock* cfg_split_block(IRBasicBlock* block, IRInstruction* at_inst);

/**
 * Merge two consecutive basic blocks.
 * Block 'b' must be the only successor of 'a' and only predecessor of 'b'.
 *
 * @param a The first block
 * @param b The second block (will be removed)
 * @return true on success, false if blocks cannot be merged
 */
bool cfg_merge_blocks(IRBasicBlock* a, IRBasicBlock* b);

/**
 * Remove an edge between two basic blocks.
 * Updates successor/predecessor lists and phi nodes.
 *
 * @param from Source block
 * @param to Destination block
 */
void cfg_remove_edge(IRBasicBlock* from, IRBasicBlock* to);

/**
 * Add an edge between two basic blocks.
 * Updates successor/predecessor lists.
 *
 * @param from Source block
 * @param to Destination block
 */
void cfg_add_edge(IRBasicBlock* from, IRBasicBlock* to);

// ============================================================================
// CFG Visualization
// ============================================================================

/**
 * Export CFG to DOT format for visualization with Graphviz.
 *
 * @param func The function to visualize
 * @param filename Output filename
 * @return true on success, false on error
 */
bool cfg_export_dot(IRFunction* func, const char* filename);

/**
 * Print CFG statistics to stdout.
 * Shows block count, edge count, loop info, etc.
 */
void cfg_print_stats(IRFunction* func);

// ============================================================================
// Critical Path Analysis
// ============================================================================

/**
 * Find critical edges in the CFG.
 * A critical edge is an edge from a block with multiple successors
 * to a block with multiple predecessors.
 *
 * @param func The function to analyze
 * @param edges Output array of critical edge pairs (from, to)
 * @param count Output parameter for edge count
 */
void cfg_find_critical_edges(IRFunction* func,
                             IRBasicBlock*** edges,
                             size_t* count);

/**
 * Split critical edges by inserting empty blocks.
 * This simplifies certain optimizations and SSA construction.
 *
 * @param func The function to modify
 * @return Number of edges split
 */
size_t cfg_split_critical_edges(IRFunction* func);

#endif // VJ_CFG_H
