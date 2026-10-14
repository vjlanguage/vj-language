#include "vj/cfg.hpp"
#include "vj/cfg_impl.hpp"

bool cfg_build(IRFunction* func) { return vj::ir::cfg_build_impl(func); }
bool cfg_verify(IRFunction* func) { return vj::ir::cfg_verify_impl(func); }
bool cfg_block_is_empty(IRBasicBlock* block) { return vj::ir::cfg_block_is_empty_impl(block); }
bool cfg_block_has_terminator(IRBasicBlock* block) { return vj::ir::cfg_block_has_terminator_impl(block); }
IRInstruction* cfg_block_get_terminator(IRBasicBlock* block) { return vj::ir::cfg_block_get_terminator_impl(block); }
bool cfg_block_is_reachable(IRBasicBlock* block) { return vj::ir::cfg_block_is_reachable_impl(block); }
void cfg_compute_dominators(IRFunction* func) { vj::ir::cfg_compute_dominators_impl(func); }
void cfg_build_dominator_tree(IRFunction* func) { vj::ir::cfg_build_dominator_tree_impl(func); }
bool cfg_dominates(IRBasicBlock* a, IRBasicBlock* b) { return vj::ir::cfg_dominates_impl(a, b); }
bool cfg_strictly_dominates(IRBasicBlock* a, IRBasicBlock* b) { return vj::ir::cfg_strictly_dominates_impl(a, b); }
void cfg_compute_dominance_frontier(IRBasicBlock* block, IRBasicBlock*** frontier, size_t* count) { vj::ir::cfg_compute_dominance_frontier_impl(block, frontier, count); }
void cfg_compute_post_dominators(IRFunction* func) { vj::ir::cfg_compute_post_dominators_impl(func); }
bool cfg_post_dominates(IRBasicBlock* a, IRBasicBlock* b) { return vj::ir::cfg_post_dominates_impl(a, b); }
void cfg_detect_loops(IRFunction* func, CFGLoop*** loops, size_t* count) { vj::ir::cfg_detect_loops_impl(func, loops, count); }
bool cfg_block_in_loop(IRBasicBlock* block, CFGLoop* loop) { return vj::ir::cfg_block_in_loop_impl(block, loop); }
int cfg_get_loop_depth(IRBasicBlock* block, CFGLoop** loops, size_t loop_count) { return vj::ir::cfg_get_loop_depth_impl(block, loops, loop_count); }
void cfg_free_loops(CFGLoop** loops, size_t count) { vj::ir::cfg_free_loops_impl(loops, count); }
void cfg_compute_reachability(IRFunction* func, bool** reachable) { vj::ir::cfg_compute_reachability_impl(func, reachable); }
size_t cfg_remove_unreachable_blocks(IRFunction* func) { return vj::ir::cfg_remove_unreachable_blocks_impl(func); }
void cfg_traverse_dfs(IRFunction* func, CFGBlockVisitor* visitor, void* user_data) {
    if (!visitor) return;
    vj::ir::cfg_traverse_dfs_impl(func, [visitor, user_data](IRBasicBlock* block) {
        return visitor(block, user_data);
    });
}
void cfg_traverse_bfs(IRFunction* func, CFGBlockVisitor* visitor, void* user_data) {
    if (!visitor) return;
    vj::ir::cfg_traverse_bfs_impl(func, [visitor, user_data](IRBasicBlock* block) {
        return visitor(block, user_data);
    });
}
void cfg_get_reverse_post_order(IRFunction* func, IRBasicBlock*** blocks, size_t* count) { vj::ir::cfg_get_reverse_post_order_impl(func, blocks, count); }
void cfg_get_post_order(IRFunction* func, IRBasicBlock*** blocks, size_t* count) { vj::ir::cfg_get_post_order_impl(func, blocks, count); }
IRBasicBlock* cfg_split_block(IRBasicBlock* block, IRInstruction* at_inst) { return vj::ir::cfg_split_block_impl(block, at_inst); }
bool cfg_merge_blocks(IRBasicBlock* a, IRBasicBlock* b) { return vj::ir::cfg_merge_blocks_impl(a, b); }
void cfg_remove_edge(IRBasicBlock* from, IRBasicBlock* to) { vj::ir::cfg_remove_edge_impl(from, to); }
void cfg_add_edge(IRBasicBlock* from, IRBasicBlock* to) { vj::ir::cfg_add_edge_impl(from, to); }
bool cfg_export_dot(IRFunction* func, const char* filename) { return vj::ir::cfg_export_dot_impl(func, filename); }
void cfg_print_stats(IRFunction* func) { vj::ir::cfg_print_stats_impl(func); }
void cfg_find_critical_edges(IRFunction* func, IRBasicBlock*** edges, size_t* count) { vj::ir::cfg_find_critical_edges_impl(func, edges, count); }
size_t cfg_split_critical_edges(IRFunction* func) { return vj::ir::cfg_split_critical_edges_impl(func); }
