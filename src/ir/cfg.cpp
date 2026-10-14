
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/cfg.hpp"
#include "vj/cfg_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>

#include <algorithm>
#include <vector>

#define cfg_build cfg_build_impl
#define cfg_verify cfg_verify_impl
#define cfg_block_is_empty cfg_block_is_empty_impl
#define cfg_block_has_terminator cfg_block_has_terminator_impl
#define cfg_block_get_terminator cfg_block_get_terminator_impl
#define cfg_block_is_reachable cfg_block_is_reachable_impl
#define cfg_compute_dominators cfg_compute_dominators_impl
#define cfg_build_dominator_tree cfg_build_dominator_tree_impl
#define cfg_dominates cfg_dominates_impl
#define cfg_strictly_dominates cfg_strictly_dominates_impl
#define cfg_compute_dominance_frontier cfg_compute_dominance_frontier_impl
#define cfg_compute_post_dominators cfg_compute_post_dominators_impl
#define cfg_post_dominates cfg_post_dominates_impl
#define cfg_detect_loops cfg_detect_loops_impl
#define cfg_block_in_loop cfg_block_in_loop_impl
#define cfg_get_loop_depth cfg_get_loop_depth_impl
#define cfg_free_loops cfg_free_loops_impl
#define cfg_compute_reachability cfg_compute_reachability_impl
#define cfg_remove_unreachable_blocks cfg_remove_unreachable_blocks_impl
#define cfg_traverse_dfs cfg_traverse_dfs_impl
#define cfg_traverse_bfs cfg_traverse_bfs_impl
#define cfg_get_reverse_post_order cfg_get_reverse_post_order_impl
#define cfg_get_post_order cfg_get_post_order_impl
#define cfg_split_block cfg_split_block_impl
#define cfg_merge_blocks cfg_merge_blocks_impl
#define cfg_remove_edge cfg_remove_edge_impl
#define cfg_add_edge cfg_add_edge_impl
#define cfg_export_dot cfg_export_dot_impl
#define cfg_print_stats cfg_print_stats_impl
#define cfg_find_critical_edges cfg_find_critical_edges_impl
#define cfg_split_critical_edges cfg_split_critical_edges_impl

namespace vj::ir {


// ============================================================================
// Internal Utilities
// ============================================================================

struct BlockList {
    std::vector<IRBasicBlock*> items;
};

static BlockList* block_list_create(void) {
    return new BlockList();
}

static void block_list_add(BlockList* list, IRBasicBlock* block) {
    if (list) list->items.push_back(block);
}

static bool block_list_contains(BlockList* list, IRBasicBlock* block) {
    return list && std::find(list->items.begin(), list->items.end(), block) != list->items.end();
}

static void block_list_destroy(BlockList* list) {
    delete list;
}

static IRBasicBlock** block_list_release(BlockList* list) {
    if (!list || list->items.empty()) return nullptr;
    auto* result = static_cast<IRBasicBlock**>(
        vj_heap_alloc(sizeof(IRBasicBlock*) * list->items.size()));
    if (!result) return nullptr;
    std::copy(list->items.begin(), list->items.end(), result);
    return result;
}

// ============================================================================
// CFG Construction
// ============================================================================

bool cfg_build(IRFunction* func) {
    if (!func) {
        return false;
    }

    // Clear existing CFG edges
    IRBasicBlock* block = func->first_block;
    while (block) {
        vj_heap_free(block->successors);
        vj_heap_free(block->predecessors);
        block->successors = nullptr;
        block->predecessors = nullptr;
        block->succ_count = 0;
        block->pred_count = 0;
        block = block->next;
    }

    // Build edges from terminator instructions
    block = func->first_block;
    while (block) {
        IRInstruction const* term = cfg_block_get_terminator(block);

        if (term) {
            const auto term_view = vj::IRInstructionView{term};
            switch (static_cast<IROpcode>(term_view.opcode())) {
                case IR_JUMP:
                    // Unconditional jump to single target
                    if (term_view.operand_count() > 0 && term_view.operand(0).basic_block()) {
                        ir_block_add_successor(
                            block, const_cast<IRBasicBlock*>(term_view.operand(0).basic_block().raw()));
                    }
                    break;

                case IR_BRANCH:
                    // Conditional branch to two targets
                    if (term_view.branch_true_block()) {
                        ir_block_add_successor(
                            block, const_cast<IRBasicBlock*>(term_view.branch_true_block().raw()));
                    }
                    if (term_view.branch_false_block()) {
                        ir_block_add_successor(
                            block, const_cast<IRBasicBlock*>(term_view.branch_false_block().raw()));
                    }
                    break;

                case IR_RET: // NOLINT(bugprone-branch-clone): both return terminators have no successors.
                case IR_RET_VOID:
                    // No successors (returns from function)
                    break;

                default:
                    break;
            }
        } else if (block->next) {
            // No explicit terminator, fall through to next block
            ir_block_add_successor(block, block->next);
        }

        block = block->next;
    }

    return true;
}

bool cfg_verify(IRFunction* func) {
    if (!func) {
        return false;
    }

    IRBasicBlock* block = func->first_block;
    while (block) {
        // Check that non-exit blocks have terminators
        if (block->succ_count > 0 || block != func->last_block) {
            if (!cfg_block_has_terminator(block)) {
                fprintf(stderr, "Block %u missing terminator\n", block->id);
                return false;
            }
        }

        // Verify successor/predecessor consistency
        for (size_t i = 0; i < block->succ_count; i++) {
            IRBasicBlock const* succ = block->successors[i];
            bool found = false;
            for (size_t j = 0; j < succ->pred_count; j++) {
                if (succ->predecessors[j] == block) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                fprintf(stderr, "CFG inconsistency: successor edge not matched\n");
                return false;
            }
        }

        block = block->next;
    }

    return true;
}

// ============================================================================
// Basic Block Analysis
// ============================================================================

bool cfg_block_is_empty(IRBasicBlock* block) {
    return (block != nullptr) && block->inst_count == 0;
}

bool cfg_block_has_terminator(IRBasicBlock* block) {
    return cfg_block_get_terminator(block) != nullptr;
}

IRInstruction* cfg_block_get_terminator(IRBasicBlock* block) {
    if (!block || !block->last_inst) {
        return nullptr;
    }

    if (ir_is_terminator(block->last_inst)) {
        return block->last_inst;
    }

    return nullptr;
}

bool cfg_block_is_reachable(IRBasicBlock* block) {
    if (!block || !block->parent) {
        return false;
    }

    // Entry block is always reachable
    if (block == block->parent->entry_block) {
        return true;
    }

    // Block is reachable if it has any predecessors
    return block->pred_count > 0;
}

// ============================================================================
// Dominance Analysis
// ============================================================================

static IRBasicBlock* intersect(IRBasicBlock* b1, IRBasicBlock* b2, IRBasicBlock** idoms,
                               IRBasicBlock** rpo, const size_t* indices) {
    IRBasicBlock* finger1 = b1;
    IRBasicBlock const* finger2 = b2;
    (void)rpo; /* unused, kept for API compatibility */

    while (finger1 != finger2) {
        // Safety checks
        if (!finger1 || !finger2) {
            return nullptr;
        }

        // Traverse up the dominator tree from the deeper node
        while (indices[finger1->id] < indices[finger2->id]) {
            finger2 = idoms[finger2->id];
            if (!finger2) {
                return nullptr;
            }
        }

        while (indices[finger2->id] < indices[finger1->id]) {
            finger1 = idoms[finger1->id];
            if (!finger1) {
                return nullptr;
            }
        }
    }

    return finger1;
}

void cfg_compute_dominators(IRFunction* func) {
    if (!func || !func->first_block) {
        return;
    }

    // Predecessors of reachable blocks can themselves be unreachable (for
    // example an exceptional path). Index storage must cover the whole
    // function, while only reachable blocks acquire an immediate dominator.
    size_t max_id = 0;
    for (IRBasicBlock* block = func->first_block; block; block = block->next) {
        max_id = std::max<size_t>(block->id, max_id);
        block->idom = nullptr;
    }

    // Get reverse post-order
    IRBasicBlock** rpo = nullptr;
    size_t rpo_count = 0;
    cfg_get_reverse_post_order(func, &rpo, &rpo_count);

    if (rpo_count == 0) {
        vj_heap_free(rpo);
        return;
    }

    // Create index mapping. Unreachable predecessor slots stay unprocessed.
    size_t* indices = static_cast<size_t*>(vj_heap_calloc(max_id + 1, sizeof(size_t)));
    IRBasicBlock** idoms = static_cast<IRBasicBlock**>(vj_heap_calloc(max_id + 1, sizeof(IRBasicBlock*)));
    if (!indices || !idoms) {
        vj_heap_free(indices);
        vj_heap_free(idoms);
        vj_heap_free(rpo);
        return;
    }

    for (size_t i = 0; i < rpo_count; i++) {
        indices[rpo[i]->id] = i;
    }

    // Entry block dominates itself
    IRBasicBlock* entry = func->entry_block;
    idoms[entry->id] = entry;

    // Iterative algorithm
    bool changed = true;
    while (changed) {
        changed = false;

        for (size_t i = 1; i < rpo_count; i++) {  // Skip entry
            IRBasicBlock* b = rpo[i];

            // Find first processed predecessor
            IRBasicBlock* new_idom = nullptr;
            for (size_t j = 0; j < b->pred_count; j++) {
                IRBasicBlock* pred = b->predecessors[j];
                if (idoms[pred->id] != nullptr) {
                    new_idom = pred;
                    break;
                }
            }

            if (!new_idom) {
                continue;
            }

            // Intersect with all other processed predecessors
            for (size_t j = 0; j < b->pred_count; j++) {
                IRBasicBlock* pred = b->predecessors[j];
                if (pred != new_idom && idoms[pred->id] != nullptr) {
                    new_idom = intersect(pred, new_idom, idoms, rpo, indices);
                    if (!new_idom) {
                        break;  // Safety check for infinite loop
                    }
                }
            }

            if (new_idom && idoms[b->id] != new_idom) {
                idoms[b->id] = new_idom;
                b->idom = new_idom;
                changed = true;
            }
        }
    }

    // Set idom fields
    for (size_t i = 0; i < rpo_count; i++) {
        rpo[i]->idom = idoms[rpo[i]->id];
    }

    vj_heap_free(indices);
    vj_heap_free(idoms);
    vj_heap_free(rpo);
}

void cfg_build_dominator_tree(IRFunction* func) {
    if (!func) {
        return;
    }

    // Clear existing dominator tree
    IRBasicBlock* block = func->first_block;
    while (block) {
        vj_heap_free(block->dom_children);
        block->dom_children = nullptr;
        block->dom_children_count = 0;
        block = block->next;
    }

    // Build tree from idom relationships
    block = func->first_block;
    while (block) {
        if (block->idom && block->idom != block) {
            IRBasicBlock* parent = block->idom;
            parent->dom_children = static_cast<IRBasicBlock**>(vj_heap_realloc(
                parent->dom_children, sizeof(IRBasicBlock*) * (parent->dom_children_count + 1)));
            parent->dom_children[parent->dom_children_count++] = block;
        }
        block = block->next;
    }
}

bool cfg_dominates(IRBasicBlock* a, IRBasicBlock* b) {
    if (!a || !b) {
        return false;
    }
    if (a == b) {
        return true;
    }

    // Walk up dominator tree from b
    IRBasicBlock const* current = b->idom;
    while (current) {
        if (current == a) {
            return true;
        }
        if (current == current->idom) {
            break;  // Reached entry
        }
        current = current->idom;
    }

    return false;
}

bool cfg_strictly_dominates(IRBasicBlock* a, IRBasicBlock* b) {
    return a != b && cfg_dominates(a, b);
}

void cfg_compute_dominance_frontier(IRBasicBlock* block, IRBasicBlock*** frontier, size_t* count) {
    if (!block || !frontier || !count) {
        return;
    }

    BlockList* df = block_list_create();

    // For each successor of blocks in dom tree
    IRBasicBlock* runner = block->parent->first_block;
    while (runner) {
        for (size_t i = 0; i < runner->succ_count; i++) {
            IRBasicBlock* succ = runner->successors[i];

            // If block dominates runner but not succ, succ is in frontier
            if (cfg_dominates(block, runner) && !cfg_strictly_dominates(block, succ)) {
                if (!block_list_contains(df, succ)) {
                    block_list_add(df, succ);
                }
            }
        }
        runner = runner->next;
    }

    *frontier = block_list_release(df);
    *count = df->items.size();
    block_list_destroy(df);
}

// ============================================================================
// Post-Dominance Analysis
// ============================================================================

void cfg_compute_post_dominators(IRFunction* func) {
    if (!func || !func->first_block) {
        return;
    }

    // Find all exit blocks (blocks with no successors or containing return)
    BlockList* exit_blocks = block_list_create();
    IRBasicBlock* block = func->first_block;
    while (block) {
        if (block->succ_count == 0) {
            block_list_add(exit_blocks, block);
        } else {
            // Check for return instructions
            IRInstruction const* term = block->last_inst;
            if (term && (term->opcode == IR_RET || term->opcode == IR_RET_VOID)) {
                block_list_add(exit_blocks, block);
            }
        }
        block = block->next;
    }

    if (exit_blocks->items.empty()) {
        block_list_destroy(exit_blocks);
        return;
    }

    // Get max block ID
    size_t max_id = 0;
    block = func->first_block;
    while (block) {
        max_id = std::max<size_t>(block->id, max_id);
        block = block->next;
    }

    // Allocate post-dominator info (stored in a parallel array)
    // We use idom field for regular dominators, so we'd need a separate field
    // For now, we compute and store temporarily
    IRBasicBlock** post_idoms =
        static_cast<IRBasicBlock**>(vj_heap_calloc(max_id + 1, sizeof(IRBasicBlock*)));
    bool* in_post_dom_set = static_cast<bool*>(vj_heap_calloc(max_id + 1, sizeof(bool)));

    // Initialize: exit blocks post-dominate themselves
    for (size_t i = 0; i < exit_blocks->items.size(); i++) {
        post_idoms[exit_blocks->items[i]->id] = exit_blocks->items[i];
    }

    // Iterative algorithm working backwards from exits
    bool changed = true;
    while (changed) {
        changed = false;

        block = func->first_block;
        while (block) {
            if (block_list_contains(exit_blocks, block)) {
                block = block->next;
                continue;
            }

            // Find intersection of post-dominators of all successors
            IRBasicBlock* new_pdom = nullptr;
            for (size_t i = 0; i < block->succ_count; i++) {
                IRBasicBlock const* succ = block->successors[i];
                if (post_idoms[succ->id]) {
                    if (!new_pdom) {
                        new_pdom = post_idoms[succ->id];
                    } else {
                        // Intersect: walk up post-dom tree to find common ancestor
                        IRBasicBlock* p1 = new_pdom;
                        IRBasicBlock* p2 = post_idoms[succ->id];
                        while (p1 != p2 && p1 && p2) {
                            if (p1->id > p2->id) {
                                p1 = post_idoms[p1->id];
                            } else {
                                p2 = post_idoms[p2->id];
                            }
                        }
                        new_pdom = p1 ? p1 : p2;
                    }
                }
            }

            if (new_pdom && post_idoms[block->id] != new_pdom) {
                post_idoms[block->id] = new_pdom;
                changed = true;
            }

            block = block->next;
        }
    }

    // Store results (using a workaround since we don't have post_idom field)
    // In practice, you'd add a post_idom field to IRBasicBlock

    vj_heap_free(post_idoms);
    vj_heap_free(in_post_dom_set);
    block_list_destroy(exit_blocks);
}

bool cfg_post_dominates(IRBasicBlock* a, IRBasicBlock* b) {
    if (!a || !b) {
        return false;
    }
    if (a == b) {
        return true;
    }

    // A post-dominates B if all paths from B to exit go through A
    // This requires post-dominator tree to be computed
    // For now, use a DFS-based check

    if (!a->parent || !b->parent || a->parent != b->parent) {
        return false;
    }

    IRFunction const* func = a->parent;

    // Find max block ID
    size_t max_id = 0;
    IRBasicBlock const* block = func->first_block;
    while (block) {
        max_id = std::max<size_t>(block->id, max_id);
        block = block->next;
    }

    // DFS from B to find paths to exit
    // If all paths go through A, then A post-dominates B
    bool* visited = static_cast<bool*>(vj_heap_calloc(max_id + 1, sizeof(bool)));
    bool* can_reach_exit_without_a = static_cast<bool*>(vj_heap_calloc(max_id + 1, sizeof(bool)));

    // Simple stack-based DFS
    IRBasicBlock** stack =
        static_cast<IRBasicBlock**>(vj_heap_alloc((max_id + 1) * sizeof(IRBasicBlock*)));
    size_t stack_size = 0;

    stack[stack_size++] = b;
    visited[b->id] = true;

    bool found_exit_without_a = false;

    while (stack_size > 0 && !found_exit_without_a) {
        IRBasicBlock const* curr = stack[--stack_size];

        // Skip if we hit A (this path goes through A)
        if (curr == a) {
            continue;
        }

        // Check if this is an exit block
        if (curr->succ_count == 0) {
            found_exit_without_a = true;
            break;
        }

        IRInstruction const* term = curr->last_inst;
        if (term && (term->opcode == IR_RET || term->opcode == IR_RET_VOID)) {
            found_exit_without_a = true;
            break;
        }

        // Continue DFS
        for (size_t i = 0; i < curr->succ_count; i++) {
            IRBasicBlock* succ = curr->successors[i];
            if (!visited[succ->id]) {
                visited[succ->id] = true;
                stack[stack_size++] = succ;
            }
        }
    }

    vj_heap_free(stack);
    vj_heap_free(visited);
    vj_heap_free(can_reach_exit_without_a);

    // A post-dominates B if we cannot reach exit without going through A
    return !found_exit_without_a;
}

// ============================================================================
// Loop Analysis
// ============================================================================

void cfg_detect_loops(IRFunction* func, CFGLoop*** loops, size_t* count) {
    if (!func || !loops || !count) {
        return;
    }

    *loops = nullptr;
    *count = 0;

    // Ensure dominators are computed
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);

    // 1. Identify back edges (where target dominates source)
    BlockList* loop_headers = block_list_create();
    BlockList* back_edge_sources = block_list_create();

    IRBasicBlock* block = func->first_block;
    while (block) {
        for (size_t i = 0; i < block->succ_count; i++) {
            IRBasicBlock* succ = block->successors[i];
            // Back edge: source -> target where target dominates source
            if (cfg_dominates(succ, block)) {
                block_list_add(loop_headers, succ);
                block_list_add(back_edge_sources, block);
            }
        }
        block = block->next;
    }

    if (loop_headers->items.empty()) {
        block_list_destroy(loop_headers);
        block_list_destroy(back_edge_sources);
        return;
    }

    // 2. For each back edge, find loop body
    *loops = static_cast<CFGLoop**>(vj_heap_alloc(loop_headers->items.size() * sizeof(CFGLoop*)));
    *count = 0;

    for (size_t i = 0; i < loop_headers->items.size(); i++) {
        IRBasicBlock* header = loop_headers->items[i];
        IRBasicBlock* tail = back_edge_sources->items[i];

        CFGLoop* loop = static_cast<CFGLoop*>(vj_heap_calloc(1, sizeof(CFGLoop)));
        loop->header = header;
        loop->depth = 1;  // Will update for nested loops

        // Collect back edges to this header
        loop->back_edges = static_cast<IRBasicBlock**>(vj_heap_alloc(sizeof(IRBasicBlock*)));
        ;
        loop->back_edges[0] = tail;
        loop->back_edge_count = 1;

        // Find all blocks in the loop using reverse DFS from tail
        BlockList* body = block_list_create();
        block_list_add(body, header);

        if (tail != header) {
            // Stack-based reverse traversal
            IRBasicBlock** stack =
                static_cast<IRBasicBlock**>(vj_heap_alloc(func->block_count * sizeof(IRBasicBlock*)));
            size_t stack_size = 0;

            block_list_add(body, tail);
            stack[stack_size++] = tail;

            while (stack_size > 0) {
                IRBasicBlock const* curr = stack[--stack_size];

                for (size_t j = 0; j < curr->pred_count; j++) {
                    IRBasicBlock* pred = curr->predecessors[j];
                    if (!block_list_contains(body, pred)) {
                        block_list_add(body, pred);
                        stack[stack_size++] = pred;
                    }
                }
            }

            vj_heap_free(stack);
        }

        loop->blocks = block_list_release(body);
        loop->block_count = body->items.size();
        block_list_destroy(body);

        (*loops)[(*count)++] = loop;
    }

    // 3. Build loop hierarchy (identify parent/child relationships)
    for (size_t i = 0; i < *count; i++) {
        for (size_t j = 0; j < *count; j++) {
            if (i == j) {
                continue;
            }

            CFGLoop* outer = (*loops)[i];
            CFGLoop* inner = (*loops)[j];

            // Check if inner's header is in outer's body (but not the same)
            if (inner->header != outer->header && cfg_block_in_loop(inner->header, outer)) {
                // inner is nested in outer
                inner->parent = outer;
                inner->depth = outer->depth + 1;

                // Add to parent's children
                outer->children = static_cast<CFGLoop**>(
                    vj_heap_realloc(outer->children, (outer->child_count + 1) * sizeof(CFGLoop*)));
                outer->children[outer->child_count++] = inner;
            }
        }
    }

    block_list_destroy(loop_headers);
    block_list_destroy(back_edge_sources);
}

bool cfg_block_in_loop(IRBasicBlock* block, CFGLoop* loop) {
    if (!block || !loop) {
        return false;
    }

    for (size_t i = 0; i < loop->block_count; i++) {
        if (loop->blocks[i] == block) {
            return true;
        }
    }
    return false;
}

int cfg_get_loop_depth(IRBasicBlock* block, CFGLoop** loops, size_t loop_count) {
    int depth = 0;

    for (size_t i = 0; i < loop_count; i++) {
        if (cfg_block_in_loop(block, loops[i])) {
            depth = std::max(loops[i]->depth, depth);
        }
    }

    return depth;
}

void cfg_free_loops(CFGLoop** loops, size_t count) {
    for (size_t i = 0; i < count; i++) {
        vj_heap_free(loops[i]->blocks);
        vj_heap_free(loops[i]->back_edges);
        vj_heap_free(loops[i]->children);
        vj_heap_free(loops[i]);
    }
    vj_heap_free(loops);
}

// ============================================================================
// Reachability Analysis
// ============================================================================

static void mark_reachable_recursive(IRBasicBlock* block, bool* visited) {
    if (!block || visited[block->id]) {
        return;
    }

    visited[block->id] = true;

    for (size_t i = 0; i < block->succ_count; i++) {
        mark_reachable_recursive(block->successors[i], visited);
    }
}

void cfg_compute_reachability(IRFunction* func, bool** reachable) {
    if (!func || !reachable) {
        return;
    }

    // Find max block ID
    size_t max_id = 0;
    IRBasicBlock const* block = func->first_block;
    while (block) {
        max_id = std::max<size_t>(block->id, max_id);
        block = block->next;
    }

    *reachable = static_cast<bool*>(vj_heap_calloc(max_id + 1, sizeof(bool)));

    if (func->entry_block) {
        mark_reachable_recursive(func->entry_block, *reachable);
    }
}

size_t cfg_remove_unreachable_blocks(IRFunction* func) {
    if (!func) {
        return 0;
    }

    bool* reachable = nullptr;
    cfg_compute_reachability(func, &reachable);

    size_t removed = 0;
    IRBasicBlock* block = func->first_block;

    while (block) {
        IRBasicBlock* next = block->next;

        if (!reachable[block->id]) {
            // Remove this block
            if (block->prev) {
                block->prev->next = block->next;
            } else {
                func->first_block = block->next;
            }

            if (block->next) {
                block->next->prev = block->prev;
            } else {
                func->last_block = block->prev;
            }

            func->block_count--;
            removed++;

            // Free block resources
            // Free instructions in the block
            IRInstruction* inst = block->first_inst;
            while (inst) {
                IRInstruction* next_inst = inst->next;
                // Free instruction operands if owned
                if (inst->call.args) {
                    vj_heap_free(inst->call.args);
                }
                if (inst->phi.values) {
                    vj_heap_free(inst->phi.values);
                }
                if (inst->phi.blocks) {
                    vj_heap_free(inst->phi.blocks);
                }
                vj_heap_free(inst);
                inst = next_inst;
            }

            // Free successors/predecessors arrays
            vj_heap_free(block->successors);
            vj_heap_free(block->predecessors);

            // Free dominator tree info
            vj_heap_free(block->dom_children);

            // Free block name
            vj_heap_free(block->name);

            // Free the block itself
            vj_heap_free(block);
        }

        block = next;
    }

    vj_heap_free(reachable);
    return removed;
}

// ============================================================================
// Traversal Utilities
// ============================================================================

static void dfs_visit(IRBasicBlock* block, bool* visited, const CFGVisitor& visitor) {
    if (!block || visited[block->id]) {
        return;
    }

    visited[block->id] = true;

    if (visitor && !visitor(block)) {
        return;
    }

    for (size_t i = 0; i < block->succ_count; i++) {
        dfs_visit(block->successors[i], visited, visitor);
    }
}

void cfg_traverse_dfs(IRFunction* func, const CFGVisitor& visitor) {
    if (!func || !func->entry_block) {
        return;
    }

    // Find max block ID
    size_t max_id = 0;
    IRBasicBlock const* block = func->first_block;
    while (block) {
        max_id = std::max<size_t>(block->id, max_id);
        block = block->next;
    }

    bool* visited = static_cast<bool*>(vj_heap_calloc(max_id + 1, sizeof(bool)));
    dfs_visit(func->entry_block, visited, visitor);
    vj_heap_free(visited);
}

void cfg_traverse_bfs(IRFunction* func, const CFGVisitor& visitor) {
    if (!func || !func->entry_block) {
        return;
    }

    size_t max_id = 0;
    IRBasicBlock const* block = func->first_block;
    while (block) {
        max_id = std::max<size_t>(block->id, max_id);
        block = block->next;
    }

    bool* visited = static_cast<bool*>(vj_heap_calloc(max_id + 1, sizeof(bool)));
    BlockList* queue = block_list_create();

    block_list_add(queue, func->entry_block);
    visited[func->entry_block->id] = true;

    size_t pos = 0;
    while (pos < queue->items.size()) {
        IRBasicBlock* current = queue->items[pos++];

        if (visitor && !visitor(current)) {
            break;
        }

        for (size_t i = 0; i < current->succ_count; i++) {
            IRBasicBlock* succ = current->successors[i];
            if (!visited[succ->id]) {
                visited[succ->id] = true;
                block_list_add(queue, succ);
            }
        }
    }

    vj_heap_free(visited);
    block_list_destroy(queue);
}

static void post_order_visit(IRBasicBlock* block, bool* visited, BlockList* result) {
    if (!block || visited[block->id]) {
        return;
    }

    visited[block->id] = true;

    for (size_t i = 0; i < block->succ_count; i++) {
        post_order_visit(block->successors[i], visited, result);
    }

    block_list_add(result, block);
}

void cfg_get_reverse_post_order(IRFunction* func, IRBasicBlock*** blocks, size_t* count) {
    if (!func || !blocks || !count) {
        return;
    }

    BlockList* po = block_list_create();

    size_t max_id = 0;
    IRBasicBlock const* block = func->first_block;
    while (block) {
        max_id = std::max<size_t>(block->id, max_id);
        block = block->next;
    }

    bool* visited = static_cast<bool*>(vj_heap_calloc(max_id + 1, sizeof(bool)));

    if (func->entry_block) {
        post_order_visit(func->entry_block, visited, po);
    }

    // Reverse the post-order
    *count = po->items.size();
    *blocks = static_cast<IRBasicBlock**>(vj_heap_alloc(sizeof(IRBasicBlock*) * po->items.size()));
    for (size_t i = 0; i < po->items.size(); i++) {
        (*blocks)[i] = po->items[po->items.size() - 1 - i];
    }

    vj_heap_free(visited);
    block_list_destroy(po);
}

void cfg_get_post_order(IRFunction* func, IRBasicBlock*** blocks, size_t* count) {
    if (!func || !blocks || !count) {
        return;
    }

    BlockList* po = block_list_create();

    size_t max_id = 0;
    IRBasicBlock const* block = func->first_block;
    while (block) {
        max_id = std::max<size_t>(block->id, max_id);
        block = block->next;
    }

    bool* visited = static_cast<bool*>(vj_heap_calloc(max_id + 1, sizeof(bool)));

    if (func->entry_block) {
        post_order_visit(func->entry_block, visited, po);
    }

    *blocks = block_list_release(po);
    *count = po->items.size();
    block_list_destroy(po);

    vj_heap_free(visited);
    vj_heap_free(po);  // Don't destroy items
}

// ============================================================================
// CFG Manipulation
// ============================================================================

IRBasicBlock* cfg_split_block(IRBasicBlock* block, IRInstruction* at_inst) {
    if (!block || !at_inst || at_inst->parent != block) {
        return nullptr;
    }

    IRBasicBlock* new_block = ir_block_create(block->parent, nullptr);
    if (!new_block) return nullptr;

    IRBasicBlock** const new_predecessors =
        static_cast<IRBasicBlock**>(vj_heap_alloc(sizeof(IRBasicBlock*)));
    IRBasicBlock** const old_successors = block->successors;
    IRBasicBlock** const new_successors =
        static_cast<IRBasicBlock**>(vj_heap_alloc(sizeof(IRBasicBlock*)));
    IRInstruction* const jump = ir_inst_create(IR_JUMP, nullptr);
    IRValue* const target = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!new_predecessors || !new_successors || !jump || !target) {
        vj_heap_free(new_predecessors);
        vj_heap_free(new_successors);
        vj_heap_free(target);
        return nullptr;
    }

    // Move instructions from at_inst onwards to new block
    new_block->first_inst = at_inst;
    new_block->last_inst = block->last_inst;

    size_t moved_count = 0;
    for (IRInstruction* inst = at_inst; inst; inst = inst->next) ++moved_count;
    new_block->inst_count = moved_count;
    block->inst_count -= moved_count;

    if (at_inst->prev) {
        at_inst->prev->next = nullptr;
        block->last_inst = at_inst->prev;
    } else {
        block->first_inst = nullptr;
        block->last_inst = nullptr;
    }

    at_inst->prev = nullptr;

    // Update instruction parents
    IRInstruction* inst = new_block->first_inst;
    while (inst) {
        inst->parent = new_block;
        inst = inst->next;
    }

    // Transfer the old outgoing edges to the new block. The original block
    // now has one explicit edge to the split block, and every old successor
    // must name the new block as its predecessor. Without this rewrite the
    // CFG and PHI predecessor contracts disagree after a continuation split.
    new_block->successors = old_successors;
    new_block->succ_count = block->succ_count;
    block->successors = new_successors;
    block->successors[0] = new_block;
    block->succ_count = 1;

    new_block->predecessors = new_predecessors;
    new_block->predecessors[0] = block;
    new_block->pred_count = 1;

    for (size_t index = 0; index < new_block->succ_count; ++index) {
        IRBasicBlock* const successor = new_block->successors[index];
        if (!successor) continue;
        for (size_t pred = 0; pred < successor->pred_count; ++pred) {
            if (successor->predecessors[pred] == block) {
                successor->predecessors[pred] = new_block;
            }
        }
        for (IRInstruction* inst = successor->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_PHI) break;
            for (size_t incoming = 0; incoming < inst->phi.incoming_count; ++incoming) {
                if (inst->phi.blocks[incoming] == block) {
                    inst->phi.blocks[incoming] = new_block;
                }
            }
        }
    }

    target->kind = IR_VALUE_BASIC_BLOCK;
    target->bb.block = new_block;
    ir_inst_add_operand(jump, target);
    jump->branch.true_block = new_block;
    jump->branch.false_block = nullptr;
    jump->branch.condition = nullptr;
    ir_block_append_inst(block, jump);

    return new_block;
}

bool cfg_merge_blocks(IRBasicBlock* a, IRBasicBlock* b) {
    if (!a || !b) {
        return false;
    }
    if (a->succ_count != 1 || a->successors[0] != b) {
        return false;
    }
    if (b->pred_count != 1) {
        return false;
    }

    // Remove terminator from a
    if (a->last_inst && ir_is_terminator(a->last_inst)) {
        if (a->last_inst->prev) {
            a->last_inst->prev->next = nullptr;
        } else {
            a->first_inst = nullptr;
        }
        a->last_inst = a->last_inst->prev;
    }

    // Append b's instructions to a
    if (b->first_inst) {
        if (a->last_inst) {
            a->last_inst->next = b->first_inst;
            b->first_inst->prev = a->last_inst;
        } else {
            a->first_inst = b->first_inst;
        }
        a->last_inst = b->last_inst;
    }

    // Update instruction parents
    IRInstruction* inst = b->first_inst;
    while (inst) {
        inst->parent = a;
        inst = inst->next;
    }

    // Transfer successors
    vj_heap_free(a->successors);
    a->successors = b->successors;
    a->succ_count = b->succ_count;

    // Update predecessor references
    for (size_t i = 0; i < a->succ_count; i++) {
        IRBasicBlock const* succ = a->successors[i];
        for (size_t j = 0; j < succ->pred_count; j++) {
            if (succ->predecessors[j] == b) {
                succ->predecessors[j] = a;
            }
        }
    }

    // Remove b from function
    if (b->prev) {
        b->prev->next = b->next;
    }
    if (b->next) {
        b->next->prev = b->prev;
    }
    if (b->parent->first_block == b) {
        b->parent->first_block = b->next;
    }
    if (b->parent->last_block == b) {
        b->parent->last_block = b->prev;
    }
    b->parent->block_count--;

    return true;
}

void cfg_remove_edge(IRBasicBlock* from, IRBasicBlock* to) {
    // Remove from successors
    for (size_t i = 0; i < from->succ_count; i++) {
        if (from->successors[i] == to) {
            memmove(reinterpret_cast<void*>(&from->successors[i]),
                    reinterpret_cast<const void*>(&from->successors[i + 1]),
                    (from->succ_count - i - 1) * sizeof(IRBasicBlock*));
            from->succ_count--;
            break;
        }
    }

    // Remove from predecessors
    for (size_t i = 0; i < to->pred_count; i++) {
        if (to->predecessors[i] == from) {
            memmove(reinterpret_cast<void*>(&to->predecessors[i]),
                    reinterpret_cast<const void*>(&to->predecessors[i + 1]),
                    (to->pred_count - i - 1) * sizeof(IRBasicBlock*));
            to->pred_count--;
            break;
        }
    }
}

void cfg_add_edge(IRBasicBlock* from, IRBasicBlock* to) {
    ir_block_add_successor(from, to);
}

// ============================================================================
// CFG Visualization
// ============================================================================

bool cfg_export_dot(IRFunction* func, const char* filename) {
    if (!func || !filename) {
        return false;
    }

    FILE* file = fopen(filename, "w");
    if (!file) {
        return false;
    }

    fprintf(file, "digraph CFG {\n");
    fprintf(file, "  node [shape=box];\n");

    // Write nodes
    IRBasicBlock const* block = func->first_block;
    while (block) {
        fprintf(file, "  bb%u [label=\"", block->id);
        if (block->name) {
            fprintf(file, "%s\\n", block->name);
        } else {
            fprintf(file, "BB%u\\n", block->id);
        }
        fprintf(file, "%zu instructions\"];\n", block->inst_count);

        block = block->next;
    }

    // Write edges
    block = func->first_block;
    while (block) {
        for (size_t i = 0; i < block->succ_count; i++) {
            fprintf(file, "  bb%u -> bb%u;\n", block->id, block->successors[i]->id);
        }
        block = block->next;
    }

    fprintf(file, "}\n");
    fclose(file);

    return true;
}

void cfg_print_stats(IRFunction* func) {
    if (!func) {
        return;
    }

    printf("CFG Statistics for %s:\n", func->name);
    printf("  Basic blocks: %zu\n", func->block_count);

    size_t edge_count = 0;
    size_t inst_count = 0;
    IRBasicBlock const* block = func->first_block;
    while (block) {
        edge_count += block->succ_count;
        inst_count += block->inst_count;
        block = block->next;
    }

    printf("  Edges: %zu\n", edge_count);
    printf("  Instructions: %zu\n", inst_count);
    printf("  Avg instructions per block: %.2f\n",
           func->block_count > 0
               ? static_cast<double>(inst_count) / static_cast<double>(func->block_count)
               : 0.0);
}

// ============================================================================
// Critical Path Analysis
// ============================================================================

void cfg_find_critical_edges(IRFunction* func, IRBasicBlock*** edges, size_t* count) {
    if (!func || !edges || !count) {
        return;
    }

    BlockList* critical = block_list_create();

    IRBasicBlock* block = func->first_block;
    while (block) {
        if (block->succ_count > 1) {
            for (size_t i = 0; i < block->succ_count; i++) {
                IRBasicBlock* succ = block->successors[i];
                if (succ->pred_count > 1) {
                    block_list_add(critical, block);
                    block_list_add(critical, succ);
                }
            }
        }
        block = block->next;
    }

    *edges = block_list_release(critical);
    *count = critical->items.size() / 2;  // Pairs of blocks
    block_list_destroy(critical);
}

size_t cfg_split_critical_edges(IRFunction* func) {
    if (!func) {
        return 0;
    }

    IRBasicBlock** edges = nullptr;
    size_t count = 0;
    cfg_find_critical_edges(func, &edges, &count);

    size_t split_count = 0;

    for (size_t i = 0; i < count; i++) {
        IRBasicBlock* from = edges[i * 2];
        IRBasicBlock* to = edges[(i * 2) + 1];

        // Create new empty block
        IRBasicBlock* new_block = ir_block_create(func, nullptr);

        // Redirect edge through new block
        cfg_remove_edge(from, to);
        cfg_add_edge(from, new_block);
        cfg_add_edge(new_block, to);

        split_count++;
    }

    vj_heap_free(edges);
    return split_count;
}

}  // namespace vj::ir
