/**
 * VJ Language Register Allocation - Algorithms
 *
 * This file implements:
 * - Linear scan register allocation
 * - Graph coloring register allocation
 * - Liveness analysis
 * - Interference graph construction
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/regalloc.hpp"

#include "vj/regalloc_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>

#include <algorithm>

#define ig_init ig_init_impl
#define ig_destroy ig_destroy_impl
#define ig_add_node ig_add_node_impl
#define ig_get_node ig_get_node_impl
#define ig_add_edge ig_add_edge_impl
#define ig_add_move_edge ig_add_move_edge_impl
#define ig_interferes ig_interferes_impl
#define ig_print_dot ig_print_dot_impl
#define regalloc_create regalloc_create_impl
#define regalloc_destroy regalloc_destroy_impl
#define regalloc_set_options regalloc_set_options_impl
#define regalloc_run regalloc_run_impl
#define regalloc_get_result regalloc_get_result_impl
#define regalloc_get_preg regalloc_get_preg_impl
#define regalloc_is_spilled regalloc_is_spilled_impl
#define regalloc_get_spill_slot regalloc_get_spill_slot_impl
#define regalloc_compute_liveness regalloc_compute_liveness_impl
#define regalloc_build_interference_graph regalloc_build_interference_graph_impl
#define regalloc_linear_scan regalloc_linear_scan_impl
#define regalloc_expire_old_intervals regalloc_expire_old_intervals_impl
#define regalloc_spill_at_interval regalloc_spill_at_interval_impl
#define regalloc_graph_coloring regalloc_graph_coloring_impl
#define regalloc_simplify regalloc_simplify_impl
#define regalloc_coalesce regalloc_coalesce_impl
#define regalloc_freeze regalloc_freeze_impl
#define regalloc_select_spill regalloc_select_spill_impl
#define regalloc_assign_colors regalloc_assign_colors_impl
#define regalloc_print_result regalloc_print_result_impl
#define regalloc_print_stats regalloc_print_stats_impl

namespace vj::ir {


// ============================================================================
// Interference Graph Implementation
// ============================================================================

void ig_init(InterferenceGraph* ig, size_t vreg_count) {
    ig->capacity = vreg_count > 0 ? vreg_count : 64;
    ig->nodes = static_cast<IGNode*>(vj_heap_calloc(ig->capacity, sizeof(IGNode)));
    ig->count = 0;

    ig->vreg_to_node_size = vreg_count > 0 ? vreg_count : 256;
    ig->vreg_to_node = static_cast<int32_t*>(vj_heap_alloc(ig->vreg_to_node_size * sizeof(int32_t)));
    for (size_t i = 0; i < ig->vreg_to_node_size; i++) {
        ig->vreg_to_node[i] = -1;
    }
}

void ig_destroy(InterferenceGraph* ig) {
    for (size_t i = 0; i < ig->count; i++) {
        if (ig->nodes[i].neighbors) {
            vj_heap_free(ig->nodes[i].neighbors);
        }
        if (ig->nodes[i].move_neighbors) {
            vj_heap_free(ig->nodes[i].move_neighbors);
        }
    }
    if (ig->nodes) {
        vj_heap_free(ig->nodes);
        ig->nodes = nullptr;
    }
    if (ig->vreg_to_node) {
        vj_heap_free(ig->vreg_to_node);
        ig->vreg_to_node = nullptr;
    }
    ig->count = 0;
    ig->capacity = 0;
}

static void ig_grow(InterferenceGraph* ig) {
    size_t const new_capacity = ig->capacity * 2;
    IGNode* new_nodes = static_cast<IGNode*>(vj_heap_realloc(ig->nodes, new_capacity * sizeof(IGNode)));
    if (new_nodes) {
        ig->nodes = new_nodes;
        ig->capacity = new_capacity;
    }
}

IGNode* ig_add_node(InterferenceGraph* ig, uint16_t vreg) {
    // Check if already exists
    if (vreg < ig->vreg_to_node_size && ig->vreg_to_node[vreg] >= 0) {
        return &ig->nodes[ig->vreg_to_node[vreg]];
    }

    if (ig->count >= ig->capacity) {
        ig_grow(ig);
    }

    // Expand vreg mapping if needed
    if (vreg >= ig->vreg_to_node_size) {
        size_t const new_size = vreg + 64;
        int32_t* new_map =
            static_cast<int32_t*>(vj_heap_realloc(ig->vreg_to_node, new_size * sizeof(int32_t)));
        if (new_map) {
            for (size_t i = ig->vreg_to_node_size; i < new_size; i++) {
                new_map[i] = -1;
            }
            ig->vreg_to_node = new_map;
            ig->vreg_to_node_size = new_size;
        }
    }

    size_t const idx = ig->count++;
    IGNode* node = &ig->nodes[idx];
    memset(node, 0, sizeof(IGNode));

    node->vreg = vreg;
    node->neighbor_capacity = 8;
    node->neighbors = static_cast<uint16_t*>(vj_heap_calloc(node->neighbor_capacity, sizeof(uint16_t)));
    node->move_neighbors = nullptr;
    node->move_neighbor_count = 0;
    node->color = -1;

    ig->vreg_to_node[vreg] = (int32_t)idx;

    return node;
}

IGNode* ig_get_node(InterferenceGraph* ig, uint16_t vreg) {
    if (vreg < ig->vreg_to_node_size && ig->vreg_to_node[vreg] >= 0) {
        return &ig->nodes[ig->vreg_to_node[vreg]];
    }
    return nullptr;
}

static void ig_node_add_neighbor(IGNode* node, uint16_t neighbor) {
    // Check if already a neighbor
    for (size_t i = 0; i < node->neighbor_count; i++) {
        if (node->neighbors[i] == neighbor) {
            return;
        }
    }

    // Add new neighbor
    if (node->neighbor_count >= node->neighbor_capacity) {
        node->neighbor_capacity *= 2;
        node->neighbors = static_cast<uint16_t*>(
            vj_heap_realloc(node->neighbors, node->neighbor_capacity * sizeof(uint16_t)));
    }

    node->neighbors[node->neighbor_count++] = neighbor;
    node->degree++;
}

void ig_add_edge(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2) {
    if (vreg1 == vreg2) {
        return;
    }

    IGNode* node1 = ig_get_node(ig, vreg1);
    IGNode* node2 = ig_get_node(ig, vreg2);

    if (!node1) {
        node1 = ig_add_node(ig, vreg1);
    }
    if (!node2) {
        node2 = ig_add_node(ig, vreg2);
    }

    ig_node_add_neighbor(node1, vreg2);
    ig_node_add_neighbor(node2, vreg1);
}

void ig_add_move_edge(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2) {
    if (vreg1 == vreg2) {
        return;
    }

    IGNode* node1 = ig_get_node(ig, vreg1);
    IGNode* node2 = ig_get_node(ig, vreg2);

    if (!node1) {
        node1 = ig_add_node(ig, vreg1);
    }
    if (!node2) {
        node2 = ig_add_node(ig, vreg2);
    }

    // Add move neighbor to node1
    if (!node1->move_neighbors) {
        node1->move_neighbors = static_cast<uint16_t*>(vj_heap_calloc(8, sizeof(uint16_t)));
    }
    bool found = false;
    for (size_t i = 0; i < node1->move_neighbor_count; i++) {
        if (node1->move_neighbors[i] == vreg2) {
            found = true;
            break;
        }
    }
    if (!found) {
        node1->move_neighbors[node1->move_neighbor_count++] = vreg2;
    }

    // Add move neighbor to node2
    if (!node2->move_neighbors) {
        node2->move_neighbors = static_cast<uint16_t*>(vj_heap_calloc(8, sizeof(uint16_t)));
    }
    found = false;
    for (size_t i = 0; i < node2->move_neighbor_count; i++) {
        if (node2->move_neighbors[i] == vreg1) {
            found = true;
            break;
        }
    }
    if (!found) {
        node2->move_neighbors[node2->move_neighbor_count++] = vreg1;
    }
}

bool ig_interferes(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2) {
    IGNode const* node = ig_get_node(ig, vreg1);
    if (!node) {
        return false;
    }

    for (size_t i = 0; i < node->neighbor_count; i++) {
        if (node->neighbors[i] == vreg2) {
            return true;
        }
    }
    return false;
}

void ig_print_dot(const InterferenceGraph* ig, const VRegFile* vregs) {
    printf("graph interference {\n");
    printf("  node [shape=circle];\n");

    // Print nodes
    for (size_t i = 0; i < ig->count; i++) {
        const IGNode* node = &ig->nodes[i];
        const VReg* vreg = vregs ? vreg_get((VRegFile*)vregs, node->vreg) : nullptr;

        if (vreg && vreg->name) {
            printf("  v%u [label=\"%s\"];\n", node->vreg, vreg->name);
        } else {
            printf("  v%u;\n", node->vreg);
        }
    }

    // Print edges (only once per pair)
    for (size_t i = 0; i < ig->count; i++) {
        const IGNode* node = &ig->nodes[i];
        for (size_t j = 0; j < node->neighbor_count; j++) {
            if (node->neighbors[j] > node->vreg) {
                printf("  v%u -- v%u;\n", node->vreg, node->neighbors[j]);
            }
        }
    }

    // Print move edges (dashed)
    for (size_t i = 0; i < ig->count; i++) {
        const IGNode* node = &ig->nodes[i];
        for (size_t j = 0; j < node->move_neighbor_count; j++) {
            if (node->move_neighbors[j] > node->vreg) {
                printf("  v%u -- v%u [style=dashed, color=blue];\n", node->vreg,
                       node->move_neighbors[j]);
            }
        }
    }

    printf("}\n");
}

// ============================================================================
// Register Allocator Context
// ============================================================================

RegAllocContext* regalloc_create(IRFunction* function, const PRegFile* pregs) {
    RegAllocContext* ctx = static_cast<RegAllocContext*>(vj_heap_calloc(1, sizeof(RegAllocContext)));
    if (!ctx) {
        return nullptr;
    }

    ctx->function = function;
    ctx->pregs = pregs;

    // Default options
    ctx->options.algorithm = REG_ALLOC_LINEAR_SCAN;
    ctx->options.enable_coalescing = true;
    ctx->options.enable_splitting = true;
    ctx->options.minimize_spills = false;
    ctx->options.optimize_for_size = false;
    ctx->options.max_iterations = 10;

    // Initialize subsystems
    vreg_file_init(&ctx->vregs);
    live_intervals_init(&ctx->intervals);
    spill_slots_init(&ctx->spills);

    // Initialize register availability
    if (pregs) {
        ctx->reg_available = static_cast<bool*>(vj_heap_calloc(pregs->count, sizeof(bool)));
        for (size_t i = 0; i < pregs->allocatable_count; i++) {
            ctx->reg_available[pregs->allocatable[i]] = true;
        }
    }

    // Initialize result
    ctx->result.success = false;
    ctx->result.error_msg = nullptr;

    return ctx;
}

void regalloc_destroy(RegAllocContext* ctx) {
    if (!ctx) {
        return;
    }

    vreg_file_destroy(&ctx->vregs);
    live_intervals_destroy(&ctx->intervals);
    ig_destroy(&ctx->ig);
    spill_slots_destroy(&ctx->spills);

    if (ctx->active) {
        vj_heap_free(ctx->active);
    }
    if (ctx->reg_available) {
        vj_heap_free(ctx->reg_available);
    }
    if (ctx->result.vreg_to_preg) {
        vj_heap_free(ctx->result.vreg_to_preg);
    }
    if (ctx->result.vreg_to_slot) {
        vj_heap_free(ctx->result.vreg_to_slot);
    }

    vj_heap_free(ctx);
}

void regalloc_set_options(RegAllocContext* ctx, const RegAllocOptions* options) {
    ctx->options = *options;
}

const RegAllocResult* regalloc_get_result(const RegAllocContext* ctx) {
    return &ctx->result;
}

uint16_t regalloc_get_preg(const RegAllocContext* ctx, uint16_t vreg) {
    if (vreg < ctx->result.vreg_count && ctx->result.vreg_to_preg) {
        return ctx->result.vreg_to_preg[vreg];
    }
    return REG_INVALID;
}

bool regalloc_is_spilled(const RegAllocContext* ctx, uint16_t vreg) {
    if (vreg < ctx->result.vreg_count && ctx->result.vreg_to_slot) {
        return ctx->result.vreg_to_slot[vreg] >= 0;
    }
    return false;
}

int32_t regalloc_get_spill_slot(const RegAllocContext* ctx, uint16_t vreg) {
    if (vreg < ctx->result.vreg_count && ctx->result.vreg_to_slot) {
        return ctx->result.vreg_to_slot[vreg];
    }
    return -1;
}

// ============================================================================
// Liveness Analysis (Simplified - for demonstration)
// ============================================================================

bool regalloc_compute_liveness(RegAllocContext* ctx) {
    // Note: Full liveness analysis requires IR integration
    // This is a simplified version for testing

    // For each virtual register, create a live interval
    for (size_t i = 0; i < ctx->vregs.count; i++) {
        VReg const* vreg = &ctx->vregs.regs[i];
        LiveInterval* interval = live_interval_add(&ctx->intervals, vreg->id);

        // Add a default segment (would be computed from IR in real implementation)
        if (interval) {
            interval->spill_weight = live_interval_compute_weight(interval);
        }
    }

    return true;
}

bool regalloc_build_interference_graph(RegAllocContext* ctx) {
    ig_init(&ctx->ig, ctx->vregs.count);

    // Add all virtual registers as nodes
    for (size_t i = 0; i < ctx->vregs.count; i++) {
        ig_add_node(&ctx->ig, ctx->vregs.regs[i].id);
    }

    // Build interference edges from live interval overlaps
    for (size_t i = 0; i < ctx->intervals.count; i++) {
        for (size_t j = i + 1; j < ctx->intervals.count; j++) {
            if (live_interval_interferes(&ctx->intervals.intervals[i],
                                         &ctx->intervals.intervals[j])) {
                ig_add_edge(&ctx->ig, ctx->intervals.intervals[i].vreg,
                            ctx->intervals.intervals[j].vreg);
            }
        }
    }

    return true;
}

// ============================================================================
// Linear Scan Register Allocation
// ============================================================================

// Compare intervals by start position (for sorting)
static int compare_intervals_by_start(const void* a, const void* b) {
    const LiveInterval* ia = (const LiveInterval*)a;
    const LiveInterval* ib = (const LiveInterval*)b;

    uint32_t const start_a = ia->segment_count > 0 ? ia->segments[0].start : UINT32_MAX;
    uint32_t const start_b = ib->segment_count > 0 ? ib->segments[0].start : UINT32_MAX;

    if (start_a < start_b) {
        return -1;
    }
    if (start_a > start_b) {
        return 1;
    }
    return 0;
}

// Compare intervals by end position (for active list)

static uint32_t interval_end(const LiveInterval* interval) {
    uint32_t end = 0;
    for (size_t i = 0; i < interval->segment_count; i++) {
        end = std::max(interval->segments[i].end, end);
    }
    return end;
}

static uint32_t interval_start(const LiveInterval* interval) {
    if (interval->segment_count == 0) {
        return UINT32_MAX;
    }
    uint32_t start = UINT32_MAX;
    for (size_t i = 0; i < interval->segment_count; i++) {
        start = std::min(interval->segments[i].start, start);
    }
    return start;
}

void regalloc_expire_old_intervals(RegAllocContext* ctx, uint32_t position) {
    size_t write_idx = 0;

    for (size_t i = 0; i < ctx->active_count; i++) {
        LiveInterval const* interval = live_interval_get(&ctx->intervals, ctx->active[i]);
        if (!interval) {
            continue;
        }

        if (interval_end(interval) > position) {
            // Still active, keep it
            ctx->active[write_idx++] = ctx->active[i];
        } else {
            // Expired, free the register
            if (interval->assigned_reg != REG_INVALID &&
                interval->assigned_reg < ctx->pregs->count) {
                ctx->reg_available[interval->assigned_reg] = true;
            }
        }
    }

    ctx->active_count = write_idx;
}

void regalloc_spill_at_interval(RegAllocContext* ctx, LiveInterval* interval) {
    // Find the interval with the latest end point to spill
    LiveInterval* spill_candidate = interval;
    uint32_t latest_end = interval_end(interval);

    for (size_t i = 0; i < ctx->active_count; i++) {
        LiveInterval* active = live_interval_get(&ctx->intervals, ctx->active[i]);
        if (!active || active->assigned_reg == REG_INVALID) {
            continue;
        }

        uint32_t const end = interval_end(active);
        if (end > latest_end) {
            // Check if this register is compatible
            VReg const* vreg = vreg_get(&ctx->vregs, interval->vreg);
            VReg const* active_vreg = vreg_get(&ctx->vregs, active->vreg);

            if (vreg && active_vreg && vreg->reg_class == active_vreg->reg_class) {
                spill_candidate = active;
                latest_end = end;
            }
        }
    }

    if (spill_candidate == interval) {
        // Spill the current interval
        VReg const* vreg = vreg_get(&ctx->vregs, interval->vreg);
        uint8_t const size = vreg ? vreg->size : 8;
        interval->spill_slot = spill_slot_alloc(&ctx->spills, size, interval->vreg);
        interval->assigned_reg = REG_SPILLED;
        ctx->result.stats.spills++;
    } else {
        // Steal register from spill_candidate
        uint16_t const stolen_reg = spill_candidate->assigned_reg;

        // Spill the candidate
        VReg const* vreg = vreg_get(&ctx->vregs, spill_candidate->vreg);
        uint8_t const size = vreg ? vreg->size : 8;
        spill_candidate->spill_slot = spill_slot_alloc(&ctx->spills, size, spill_candidate->vreg);
        spill_candidate->assigned_reg = REG_SPILLED;
        ctx->result.stats.spills++;

        // Assign stolen register to current interval
        interval->assigned_reg = stolen_reg;

        // Remove spill_candidate from active (it's now spilled)
        for (size_t i = 0; i < ctx->active_count; i++) {
            if (ctx->active[i] == spill_candidate->vreg) {
                ctx->active[i] = ctx->active[--ctx->active_count];
                break;
            }
        }
    }
}

bool regalloc_linear_scan(RegAllocContext* ctx) {
    // Sort intervals by start position
    qsort(ctx->intervals.intervals, ctx->intervals.count, sizeof(LiveInterval),
          compare_intervals_by_start);

    // Initialize active list
    ctx->active_capacity = ctx->intervals.count;
    ctx->active = static_cast<uint16_t*>(vj_heap_calloc(ctx->active_capacity, sizeof(uint16_t)));
    ctx->active_count = 0;

    // Reset register availability
    for (size_t i = 0; i < ctx->pregs->count; i++) {
        ctx->reg_available[i] = preg_is_allocatable(ctx->pregs, (uint16_t)i);
    }

    // Process each interval
    for (size_t i = 0; i < ctx->intervals.count; i++) {
        LiveInterval* interval = &ctx->intervals.intervals[i];
        uint32_t const start = interval_start(interval);

        // Skip empty intervals
        if (start == UINT32_MAX) {
            continue;
        }

        // Expire old intervals
        regalloc_expire_old_intervals(ctx, start);

        // Get required register class
        VReg const* vreg = vreg_get(&ctx->vregs, interval->vreg);
        RegClass const reg_class = vreg ? vreg->reg_class : REG_CLASS_GPR;

        // Handle fixed registers
        if (vreg && vreg->is_fixed) {
            interval->assigned_reg = vreg->fixed_preg;
            ctx->reg_available[vreg->fixed_preg] = false;
            ctx->active[ctx->active_count++] = interval->vreg;
            continue;
        }

        // Try to find a free register
        uint16_t assigned = REG_INVALID;
        for (size_t j = 0; j < ctx->pregs->allocatable_count; j++) {
            uint16_t const preg = ctx->pregs->allocatable[j];
            if (ctx->reg_available[preg] && ctx->pregs->regs[preg].reg_class == reg_class) {
                assigned = preg;
                break;
            }
        }

        if (assigned != REG_INVALID) {
            // Assign the register
            interval->assigned_reg = assigned;
            ctx->reg_available[assigned] = false;
            ctx->active[ctx->active_count++] = interval->vreg;
        } else {
            // No free register, need to spill
            regalloc_spill_at_interval(ctx, interval);
        }
    }

    // Build result mapping
    ctx->result.vreg_count = ctx->vregs.next_id;
    ctx->result.vreg_to_preg =
        static_cast<uint16_t*>(vj_heap_calloc(ctx->result.vreg_count, sizeof(uint16_t)));
    ctx->result.vreg_to_slot =
        static_cast<int32_t*>(vj_heap_calloc(ctx->result.vreg_count, sizeof(int32_t)));

    for (size_t i = 0; i < ctx->result.vreg_count; i++) {
        ctx->result.vreg_to_preg[i] = REG_INVALID;
        ctx->result.vreg_to_slot[i] = -1;
    }

    for (size_t i = 0; i < ctx->intervals.count; i++) {
        LiveInterval const* interval = &ctx->intervals.intervals[i];
        if (interval->vreg < ctx->result.vreg_count) {
            if (interval->assigned_reg != REG_SPILLED) {
                ctx->result.vreg_to_preg[interval->vreg] = interval->assigned_reg;
            }
            ctx->result.vreg_to_slot[interval->vreg] = interval->spill_slot;
        }
    }

    // Update statistics
    ctx->result.stats.virtual_regs = ctx->vregs.count;
    ctx->result.stats.spill_slot_bytes = ctx->spills.total_size;

    size_t regs_used = 0;
    for (size_t i = 0; i < ctx->pregs->count; i++) {
        if (!ctx->reg_available[i] && preg_is_allocatable(ctx->pregs, (uint16_t)i)) {
            regs_used++;
        }
    }
    ctx->result.stats.physical_regs_used = regs_used;

    ctx->result.success = true;
    return true;
}

// ============================================================================
// Graph Coloring Register Allocation
// ============================================================================

// Node worklists for graph coloring
struct ColorWorklists {
    uint16_t* simplify_worklist;  // Low-degree non-move-related
    size_t simplify_count;

    uint16_t* freeze_worklist;  // Low-degree move-related
    size_t freeze_count;

    uint16_t* spill_worklist;  // High-degree nodes
    size_t spill_count;

    uint16_t* spilled_nodes;  // Marked for spilling
    size_t spilled_count;

    uint16_t* coalesced_nodes;  // Coalesced away
    size_t coalesced_count;

    uint16_t* colored_nodes;  // Successfully colored
    size_t colored_count;

    uint16_t* select_stack;  // Stack for coloring order
    size_t select_count;

    size_t capacity;
};



static size_t get_num_colors(RegAllocContext* ctx, RegClass reg_class) {
    size_t count = 0;
    for (size_t i = 0; i < ctx->pregs->allocatable_count; i++) {
        uint16_t const preg = ctx->pregs->allocatable[i];
        if (ctx->pregs->regs[preg].reg_class == reg_class) {
            count++;
        }
    }
    return count;
}

void regalloc_simplify(RegAllocContext* ctx) {
    (void)ctx;
    // Simplify phase: remove low-degree non-move-related nodes
    // (This is part of the main loop in graph coloring)
}

bool regalloc_coalesce(RegAllocContext* ctx) {
    if (!ctx->options.enable_coalescing) {
        return false;
    }

    bool changed = false;

    // Try to coalesce move-related nodes
    for (size_t i = 0; i < ctx->ig.count; i++) {
        IGNode const* node = &ctx->ig.nodes[i];
        if (node->is_spilled || node->color >= 0) {
            continue;
        }

        for (size_t j = 0; j < node->move_neighbor_count; j++) {
            uint16_t const other_vreg = node->move_neighbors[j];
            IGNode* other = ig_get_node(&ctx->ig, other_vreg);
            if (!other || other->is_spilled) {
                continue;
            }

            // Check if they interfere
            if (ig_interferes(&ctx->ig, node->vreg, other_vreg)) {
                continue;  // Can't coalesce
            }

            // Check Briggs criterion: combined degree < K
            VReg const* vreg = vreg_get(&ctx->vregs, node->vreg);
            RegClass const reg_class = vreg ? vreg->reg_class : REG_CLASS_GPR;
            size_t const k = get_num_colors(ctx, reg_class);

            if (node->degree + other->degree < k) {
                // Safe to coalesce
                // Merge other into node
                for (size_t n = 0; n < other->neighbor_count; n++) {
                    ig_add_edge(&ctx->ig, node->vreg, other->neighbors[n]);
                }

                other->is_spilled = true;  // Mark as coalesced (removed)
                ctx->result.stats.moves_coalesced++;
                changed = true;
            }
        }
    }

    return changed;
}

void regalloc_freeze(RegAllocContext* ctx) {
    (void)ctx;
    // Freeze phase: give up on coalescing some moves
    // Mark move-related nodes as non-move-related
}

void regalloc_select_spill(RegAllocContext* ctx) {
    (void)ctx;
    // Select a high-degree node to potentially spill
    // Use spill weight heuristic
}

bool regalloc_assign_colors(RegAllocContext* ctx) {
    // Pop from select stack and assign colors

    // Get allocatable registers by class
    uint16_t gpr_regs[32];
    size_t const gpr_count = preg_get_allocatable(ctx->pregs, REG_CLASS_GPR, gpr_regs, 32);

    uint16_t fpr_regs[32];
    size_t const fpr_count = preg_get_allocatable(ctx->pregs, REG_CLASS_FPR, fpr_regs, 32);

    // Color each node
    for (size_t i = 0; i < ctx->ig.count; i++) {
        IGNode* node = &ctx->ig.nodes[i];

        // Skip already processed nodes
        if (node->color >= 0 || node->is_spilled) {
            continue;
        }

        // Handle precolored nodes
        VReg const* vreg = vreg_get(&ctx->vregs, node->vreg);
        if (vreg && vreg->is_fixed) {
            node->is_precolored = true;
            node->color = static_cast<int16_t>(vreg->fixed_preg);
            continue;
        }

        // Determine register class
        RegClass const reg_class = vreg ? vreg->reg_class : REG_CLASS_GPR;
        uint16_t const* regs = (reg_class == REG_CLASS_FPR) ? fpr_regs : gpr_regs;
        size_t const reg_count = (reg_class == REG_CLASS_FPR) ? fpr_count : gpr_count;

        // Find available colors
        bool* color_used = static_cast<bool*>(vj_heap_calloc(ctx->pregs->count, sizeof(bool)));

        for (size_t j = 0; j < node->neighbor_count; j++) {
            IGNode const* neighbor = ig_get_node(&ctx->ig, node->neighbors[j]);
            if (neighbor && neighbor->color >= 0) {
                color_used[neighbor->color] = true;
            }
        }

        // Find first available color
        int16_t color = -1;
        for (size_t j = 0; j < reg_count; j++) {
            if (!color_used[regs[j]]) {
                color = static_cast<int16_t>(regs[j]);
                break;
            }
        }

        vj_heap_free(color_used);

        if (color >= 0) {
            node->color = color;
        } else {
            // Need to spill
            node->is_spilled = true;
            uint8_t const size = vreg ? vreg->size : 8;

            LiveInterval* interval = live_interval_get(&ctx->intervals, node->vreg);
            if (interval) {
                interval->spill_slot = spill_slot_alloc(&ctx->spills, size, node->vreg);
                interval->assigned_reg = REG_SPILLED;
            }
            ctx->result.stats.spills++;
        }
    }

    // Copy results to intervals
    for (size_t i = 0; i < ctx->ig.count; i++) {
        IGNode const* node = &ctx->ig.nodes[i];
        LiveInterval* interval = live_interval_get(&ctx->intervals, node->vreg);

        if (interval && node->color >= 0 && !node->is_spilled) {
            interval->assigned_reg = (uint16_t)node->color;
        }
    }

    return true;
}

bool regalloc_graph_coloring(RegAllocContext* ctx) {
    // Build interference graph
    if (!regalloc_build_interference_graph(ctx)) {
        ctx->result.error_msg = "Failed to build interference graph";
        return false;
    }

    // Iterated coalescing
    for (uint32_t iter = 0; iter < ctx->options.max_iterations; iter++) {
        bool const changed = regalloc_coalesce(ctx);
        if (!changed) {
            break;
        }
    }

    // Assign colors
    if (!regalloc_assign_colors(ctx)) {
        ctx->result.error_msg = "Failed to assign colors";
        return false;
    }

    // Build result mapping
    ctx->result.vreg_count = ctx->vregs.next_id;
    ctx->result.vreg_to_preg =
        static_cast<uint16_t*>(vj_heap_calloc(ctx->result.vreg_count, sizeof(uint16_t)));
    ctx->result.vreg_to_slot =
        static_cast<int32_t*>(vj_heap_calloc(ctx->result.vreg_count, sizeof(int32_t)));

    for (size_t i = 0; i < ctx->result.vreg_count; i++) {
        ctx->result.vreg_to_preg[i] = REG_INVALID;
        ctx->result.vreg_to_slot[i] = -1;
    }

    for (size_t i = 0; i < ctx->intervals.count; i++) {
        LiveInterval const* interval = &ctx->intervals.intervals[i];
        if (interval->vreg < ctx->result.vreg_count) {
            if (interval->assigned_reg != REG_SPILLED && interval->assigned_reg != REG_INVALID) {
                ctx->result.vreg_to_preg[interval->vreg] = interval->assigned_reg;
            }
            ctx->result.vreg_to_slot[interval->vreg] = interval->spill_slot;
        }
    }

    // Update statistics
    ctx->result.stats.virtual_regs = ctx->vregs.count;
    ctx->result.stats.spill_slot_bytes = ctx->spills.total_size;

    ctx->result.success = true;
    return true;
}

// ============================================================================
// Main Allocation Entry Point
// ============================================================================

bool regalloc_run(RegAllocContext* ctx) {
    // Compute liveness
    if (!regalloc_compute_liveness(ctx)) {
        ctx->result.error_msg = "Liveness analysis failed";
        return false;
    }

    // Run selected algorithm
    bool success = false;
    switch (ctx->options.algorithm) {
        case REG_ALLOC_LINEAR_SCAN:
            success = regalloc_linear_scan(ctx);
            break;
        case REG_ALLOC_GRAPH_COLORING:
            success = regalloc_graph_coloring(ctx);
            break;
        case REG_ALLOC_SIMPLE:
            // Simple allocation: each vreg gets its own physical register (may fail)
            success = regalloc_linear_scan(ctx);
            break;
        default:
            ctx->result.error_msg = "Unknown allocation algorithm";
            return false;
    }

    return success;
}

// ============================================================================
// Debug Output
// ============================================================================

void regalloc_print_result(const RegAllocContext* ctx) {
    printf("Register Allocation Result:\n");
    printf("  Success: %s\n", ctx->result.success ? "yes" : "no");

    if (!ctx->result.success && ctx->result.error_msg) {
        printf("  Error: %s\n", ctx->result.error_msg);
        return;
    }

    printf("  Assignments:\n");
    for (size_t i = 0; i < ctx->result.vreg_count; i++) {
        uint16_t const preg = ctx->result.vreg_to_preg[i];
        int32_t const slot = ctx->result.vreg_to_slot[i];

        if (preg != REG_INVALID) {
            const PReg* reg = preg_get(ctx->pregs, preg);
            printf("    v%zu -> %s\n", i, reg ? reg->name : "?");
        } else if (slot >= 0) {
            printf("    v%zu -> spill[%d]\n", i, slot);
        }
    }

    regalloc_print_stats(&ctx->result.stats);
}

void regalloc_print_stats(const RegAllocStats* stats) {
    printf("  Statistics:\n");
    printf("    Virtual registers: %zu\n", stats->virtual_regs);
    printf("    Physical registers used: %zu\n", stats->physical_regs_used);
    printf("    Spills: %zu\n", stats->spills);
    printf("    Reloads: %zu\n", stats->reloads);
    printf("    Moves inserted: %zu\n", stats->moves_inserted);
    printf("    Moves coalesced: %zu\n", stats->moves_coalesced);
    printf("    Live range splits: %zu\n", stats->splits);
    printf("    Spill slot bytes: %zu\n", stats->spill_slot_bytes);
}

}  // namespace vj::ir
