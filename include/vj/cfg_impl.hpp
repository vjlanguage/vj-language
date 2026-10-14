#pragma once

#include "vj/cfg.hpp"
#include <functional>

namespace vj::ir {

using CFGVisitor = std::function<bool(IRBasicBlock*)>;

bool cfg_build_impl(IRFunction* func);
bool cfg_verify_impl(IRFunction* func);
bool cfg_block_is_empty_impl(IRBasicBlock* block);
bool cfg_block_has_terminator_impl(IRBasicBlock* block);
IRInstruction* cfg_block_get_terminator_impl(IRBasicBlock* block);
bool cfg_block_is_reachable_impl(IRBasicBlock* block);
void cfg_compute_dominators_impl(IRFunction* func);
void cfg_build_dominator_tree_impl(IRFunction* func);
bool cfg_dominates_impl(IRBasicBlock* a, IRBasicBlock* b);
bool cfg_strictly_dominates_impl(IRBasicBlock* a, IRBasicBlock* b);
void cfg_compute_dominance_frontier_impl(IRBasicBlock* block, IRBasicBlock*** frontier, size_t* count);
void cfg_compute_post_dominators_impl(IRFunction* func);
bool cfg_post_dominates_impl(IRBasicBlock* a, IRBasicBlock* b);
void cfg_detect_loops_impl(IRFunction* func, CFGLoop*** loops, size_t* count);
bool cfg_block_in_loop_impl(IRBasicBlock* block, CFGLoop* loop);
int cfg_get_loop_depth_impl(IRBasicBlock* block, CFGLoop** loops, size_t loop_count);
void cfg_free_loops_impl(CFGLoop** loops, size_t count);
void cfg_compute_reachability_impl(IRFunction* func, bool** reachable);
size_t cfg_remove_unreachable_blocks_impl(IRFunction* func);
void cfg_traverse_dfs_impl(IRFunction* func, const CFGVisitor& visitor);
void cfg_traverse_bfs_impl(IRFunction* func, const CFGVisitor& visitor);
void cfg_get_reverse_post_order_impl(IRFunction* func, IRBasicBlock*** blocks, size_t* count);
void cfg_get_post_order_impl(IRFunction* func, IRBasicBlock*** blocks, size_t* count);
IRBasicBlock* cfg_split_block_impl(IRBasicBlock* block, IRInstruction* at_inst);
bool cfg_merge_blocks_impl(IRBasicBlock* a, IRBasicBlock* b);
void cfg_remove_edge_impl(IRBasicBlock* from, IRBasicBlock* to);
void cfg_add_edge_impl(IRBasicBlock* from, IRBasicBlock* to);
bool cfg_export_dot_impl(IRFunction* func, const char* filename);
void cfg_print_stats_impl(IRFunction* func);
void cfg_find_critical_edges_impl(IRFunction* func, IRBasicBlock*** edges, size_t* count);
size_t cfg_split_critical_edges_impl(IRFunction* func);

}  // namespace vj::ir
