/**
 * @file loop_opt.cpp
 * @brief Loop Optimization Implementation
 * 
 * Implements loop invariant code motion, loop unrolling,
 * and induction variable optimization.
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/loop_opt.hpp"
#include "vj/loop_opt_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#define loop_opt_default_config loop_opt_default_config_impl
#define loop_opt_aggressive_config loop_opt_aggressive_config_impl
#define loop_opt_size_config loop_opt_size_config_impl
#define loop_info_free loop_info_free_impl
#define loop_find_all loop_find_all_impl
#define loop_contains_block loop_contains_block_impl
#define loop_is_invariant loop_is_invariant_impl
#define loop_get_induction_var loop_get_induction_var_impl
#define loop_compute_trip_count loop_compute_trip_count_impl
#define loop_hoist_invariants loop_hoist_invariants_impl
#define loop_unroll loop_unroll_impl
#define loop_unroll_fully loop_unroll_fully_impl
#define loop_decide_unroll_factor loop_decide_unroll_factor_impl
#define loop_optimize_ivs loop_optimize_ivs_impl
#define loop_optimize loop_optimize_impl
#define loop_opt_function loop_opt_function_impl
#define loop_invariant_motion loop_invariant_motion_impl
#define loop_unroll_pass loop_unroll_pass_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

LoopOptConfig loop_opt_default_config(void) {
    return LoopOptConfig{
        .enable_licm = true,
        .hoist_loads = true,
        .hoist_stores = false,  // Requires alias analysis
        .enable_unroll = true,
        .unroll_threshold = 100,  // Max instructions to unroll
        .max_unroll_factor = 4,
        .unroll_small_loops = true,
        .enable_iv_opt = true,
        .reduce_strength = true,
        .analyze_aliasing = false,
    };
}

LoopOptConfig loop_opt_aggressive_config(void) {
    return LoopOptConfig{
        .enable_licm = true,
        .hoist_loads = true,
        .hoist_stores = true,
        .enable_unroll = true,
        .unroll_threshold = 400,
        .max_unroll_factor = 8,
        .unroll_small_loops = true,
        .enable_iv_opt = true,
        .reduce_strength = true,
        .analyze_aliasing = true,
    };
}

LoopOptConfig loop_opt_size_config(void) {
    return LoopOptConfig{
        .enable_licm = true,
        .hoist_loads = true,
        .hoist_stores = false,
        .enable_unroll = false,  // Unrolling increases size
        .unroll_threshold = 0,
        .max_unroll_factor = 1,
        .unroll_small_loops = false,
        .enable_iv_opt = true,
        .reduce_strength = true,
        .analyze_aliasing = false,
    };
}

// ============================================================================
// Loop Info Management
// ============================================================================

static LoopInfo* loop_info_create(void) {
    LoopInfo* loop = static_cast<LoopInfo*>(vj_heap_calloc(1, sizeof(LoopInfo)));
    return loop;
}

void loop_info_free(LoopInfo* loop) {
    if (!loop) return;
    
    // Free child loops
    LoopInfo* child = loop->child;
    while (child) {
        LoopInfo* next = child->sibling;
        loop_info_free(child);
        child = next;
    }
    
    // Free body blocks array
    if (loop->body_blocks) {
        vj_heap_free(loop->body_blocks);
    }
    
    vj_heap_free(loop);
}

// ============================================================================
// Dominance and Loop Detection
// ============================================================================

/**
 * Check if block A dominates block B
 * Simple O(n) walk up dominator tree
 */
static bool dominates(IRBasicBlock* a, IRBasicBlock* b) {
    if (!a || !b) return false;
    if (a == b) return true;
    
    // Walk up the dominator tree from B
    IRBasicBlock const* dom = b->idom;
    while (dom) {
        if (dom == a) return true;
        if (dom == dom->idom) break;  // Prevent infinite loop
        dom = dom->idom;
    }
    
    return false;
}

/**
 * Find back edges in the CFG
 * A back edge is an edge from node B to node A where A dominates B
 */
struct BackEdge {
    IRBasicBlock* source;
    IRBasicBlock* target;
};

static size_t find_back_edges(IRFunction* func, BackEdge* edges, size_t max) {
    if (!func || !edges) return 0;
    
    size_t count = 0;
    
    for (vj::IRBlockView block_view = vj::IRFunctionView{func}.first_block();
         block_view && count < max; block_view = block_view.next()) {
        IRBasicBlock* block = const_cast<IRBasicBlock*>(block_view.raw());
        // Check each successor
        for (size_t i = 0; i < block->succ_count && count < max; i++) {
            IRBasicBlock* succ = block->successors[i];
            if (dominates(succ, block)) {
                edges[count].source = block;
                edges[count].target = succ;
                count++;
            }
        }
    }
    
    return count;
}

/**
 * Collect all blocks in a natural loop
 * Natural loop = header + all blocks that can reach the latch without
 * going through the header
 */
static void collect_loop_blocks(LoopInfo* loop, IRBasicBlock* header, IRBasicBlock* latch) {
    if (!loop || !header || !latch) return;
    
    // Simple BFS/DFS to find all blocks that can reach latch
    // without going through header
    
    // For simplicity, collect all blocks dominated by header
    // that can reach latch
    
    // Allocate temporary array
    IRBasicBlock* blocks[256];
    size_t count = 0;
    
    // Start from latch, work backwards
    IRBasicBlock* worklist[256];
    size_t worklist_size = 0;
    
    // Add header and latch
    blocks[count++] = header;
    if (latch != header) {
        blocks[count++] = latch;
    }
    
    worklist[worklist_size++] = latch;
    
    while (worklist_size > 0 && count < 256) {
        IRBasicBlock const* block = worklist[--worklist_size];

        // Check predecessors
        for (size_t i = 0; i < block->pred_count; i++) {
            IRBasicBlock* pred = block->predecessors[i];
            
            // Skip if already visited or is the header
            if (pred == header) continue;
            
            // Check if already in blocks
            bool found = false;
            for (size_t j = 0; j < count; j++) {
                if (blocks[j] == pred) {
                    found = true;
                    break;
                }
            }
            
            if (!found) {
                blocks[count++] = pred;
                worklist[worklist_size++] = pred;
            }
        }
    }
    
    // Copy to loop info
    loop->body_blocks = static_cast<decltype(loop->body_blocks)>(vj_heap_alloc(count * sizeof(IRBasicBlock*)));
    if (loop->body_blocks) {
        memcpy(reinterpret_cast<void*>(loop->body_blocks), reinterpret_cast<const void*>(blocks),
               count * sizeof(IRBasicBlock*));
        loop->body_count = count;
    }
}

size_t loop_find_all(IRFunction* func, LoopInfo** out_loops, size_t max_loops) {
    if (!func || !out_loops || max_loops == 0) return 0;
    
    // Find all back edges
    BackEdge edges[64];
    size_t const num_edges = find_back_edges(func, edges, 64);

    size_t loop_count = 0;
    
    for (size_t i = 0; i < num_edges && loop_count < max_loops; i++) {
        LoopInfo* loop = loop_info_create();
        if (!loop) continue;
        
        loop->header = edges[i].target;
        loop->latch = edges[i].source;
        
        // Collect loop body blocks
        collect_loop_blocks(loop, loop->header, loop->latch);
        
        // Try to find preheader (single predecessor of header not in loop)
        if (loop->header->pred_count > 0) {
            for (size_t j = 0; j < loop->header->pred_count; j++) {
                IRBasicBlock* pred = loop->header->predecessors[j];
                if (!loop_contains_block(loop, pred)) {
                    loop->preheader = pred;
                    break;
                }
            }
        }
        
        // Analyze loop for trip count
        loop_compute_trip_count(loop, &loop->trip_count);
        
        out_loops[loop_count++] = loop;
    }
    
    return loop_count;
}

bool loop_contains_block(LoopInfo* loop, IRBasicBlock* block) {
    if (!loop || !block) return false;
    
    for (size_t i = 0; i < loop->body_count; i++) {
        if (loop->body_blocks[i] == block) {
            return true;
        }
    }
    
    return false;
}

// ============================================================================
// Invariant Analysis
// ============================================================================

/**
 * Check if a value is defined outside the loop
 */
static bool is_defined_outside_loop(LoopInfo* loop, IRValue* value) {
    if (!loop || !value) return true;  // Assume external if unknown
    
    vj::IRValueView const value_view{value};
    if (value_view.kind() == vj::IRValueKindEnum::Constant) return true;
    if (value_view.kind() == vj::IRValueKindEnum::Argument) return true;
    if (value_view.kind() == vj::IRValueKindEnum::Global) return true;
    
    // Check if the defining instruction is outside the loop
    IRInstruction const* def = value_view.definition().raw();
    if (!def || !def->parent) return true;
    
    return !loop_contains_block(loop, def->parent);
}

bool loop_is_invariant(LoopInfo* loop, IRInstruction* instr) {
    if (!loop || !instr) return false;
    
    // Instructions with side effects are not invariant
    switch (static_cast<IROpcode>(vj::IRInstructionView{instr}.opcode())) {
        case IR_CALL:
        case IR_STORE:
            return false;
        
        case IR_LOAD:
            // Loads might be invariant if the address is invariant
            // and there are no stores in the loop
            if (loop->has_side_effects) return false;
            break;
            
        case IR_PHI:
            // PHI nodes are loop-carried dependencies
            return false;
            
        default:
            break;
    }
    
    // All operands must be loop-invariant
    auto const operands = vj::IRInstructionView{instr}.operands();
    for (IRValue* operand : operands) {
        if (!is_defined_outside_loop(loop, operand)) {
            // Check if the defining instruction is also invariant
            IRInstruction* def = const_cast<IRInstruction*>(vj::IRValueView{operand}.definition().raw());
            if (def && loop_contains_block(loop, def->parent)) {
                // Recursively check (with memoization in production)
                if (!loop_is_invariant(loop, def)) {
                    return false;
                }
            }
        }
    }
    
    return true;
}

// ============================================================================
// Induction Variable Analysis
// ============================================================================

bool loop_get_induction_var(LoopInfo* loop, IRValue** var, 
                            IRValue** init, IRValue** step) {
    if (!loop || !loop->header) return false;
    
    // Look for PHI nodes in header with one external input
    // and one loop-carried input that's an ADD

    for (vj::IRInstructionView instr = vj::IRBlockView{loop->header}.first_instruction();
         instr; instr = instr.next()) {
        if (instr.opcode() != vj::IROpcodeEnum::Phi) continue;
        auto const phi_values = instr.phi_values();
        auto const phi_blocks = instr.phi_blocks();
        if (phi_values.size() < 2) continue;
        
        // Find the external value and loop value
        IRValue* ext_val = nullptr;
        IRValue const* loop_val = nullptr;

        for (size_t i = 0; i < phi_values.size(); i++) {
            IRValue* val = phi_values[i];
            IRBasicBlock* block = phi_blocks[i];
            
            if (loop_contains_block(loop, block)) {
                loop_val = val;
            } else {
                ext_val = val;
            }
        }
        
        if (!ext_val || !loop_val) continue;
        
        // Check if loop_val is an ADD of the PHI and a constant
        IRInstruction const* loop_def = vj::IRValueView{loop_val}.definition().raw();
        if (!loop_def) continue;
        if (vj::IRInstructionView{loop_def}.opcode() != vj::IROpcodeEnum::Add) continue;
        
        // Check operands
        bool found_self = false;
        IRValue* step_val = nullptr;
        
        vj::IRValueView const phi_result = instr.result();
        for (IRValue* operand : vj::IRInstructionView{loop_def}.operands()) {
            if (operand == phi_result.raw()) {
                found_self = true;
            } else if (vj::IRValueView{operand}.kind() == vj::IRValueKindEnum::Constant) {
                step_val = operand;
            }
        }
        
        if (found_self && step_val) {
            // Found an induction variable!
            if (var) *var = const_cast<IRValue*>(phi_result.raw());
            if (init) *init = ext_val;
            if (step) *step = step_val;
            
            loop->induction_var = const_cast<IRValue*>(phi_result.raw());
            loop->init_value = ext_val;
            loop->step_value = step_val;
            
            return true;
        }
    }

    return false;
}

bool loop_compute_trip_count(LoopInfo* loop, uint32_t* count) {
    if (!loop || !count) return false;
    
    *count = 0;
    loop->is_countable = false;
    
    // Need induction variable info
    IRValue* iv = nullptr;
    IRValue* init = nullptr;
    IRValue* step = nullptr;
    
    if (!loop_get_induction_var(loop, &iv, &init, &step)) {
        return false;
    }
    
    // Find the loop exit condition
    IRBasicBlock const* latch = loop->latch;
    if (!latch || !latch->last_inst) return false;

    IRInstruction const* branch = latch->last_inst;
    vj::IRInstructionView const branch_view{branch};
    if (branch_view.opcode() != vj::IROpcodeEnum::Branch) return false;
    
    // Look for comparison with IV
    IRValueView const condition = branch_view.branch_condition();
    IRInstruction const* cmp = condition ? condition.definition().raw() : nullptr;
    if (!cmp) return false;
    
    switch (vj::IRInstructionView{cmp}.opcode()) {
        case vj::IROpcodeEnum::CmpLt:
        case vj::IROpcodeEnum::CmpLe:
        case vj::IROpcodeEnum::CmpGt:
        case vj::IROpcodeEnum::CmpGe:
        case vj::IROpcodeEnum::CmpNe:
        case vj::IROpcodeEnum::CmpEq:
            break;
        default:
        return false;
    }
    
    // Find the bound
    IRValue* bound = nullptr;
    for (IRValue* operand : vj::IRInstructionView{cmp}.operands()) {
        if (operand != iv && vj::IRValueView{operand}.kind() == vj::IRValueKindEnum::Constant) {
            bound = operand;
            break;
        }
    }
    
    if (!bound) return false;
    
    // Compute trip count if all values are constants
    if (vj::IRValueView{init}.is_constant() && vj::IRValueView{step}.is_constant() &&
        vj::IRValueView{bound}.is_constant()) {
        int64_t const init_val = vj::IRValueView{init}.constant_int();
        int64_t const step_val = vj::IRValueView{step}.constant_int();
        int64_t const bound_val = vj::IRValueView{bound}.constant_int();

        if (step_val == 0) return false;
        
        // Simple calculation for i = init; i < bound; i += step
        if (step_val > 0) {
            *count = (uint32_t)((bound_val - init_val + step_val - 1) / step_val);
        } else {
            *count = (uint32_t)((init_val - bound_val - step_val - 1) / (-step_val));
        }
        
        loop->is_countable = true;
        loop->bound_value = bound;
        return true;
    }
    
    return false;
}

// ============================================================================
// Loop Invariant Code Motion
// ============================================================================

/**
 * Create a preheader block for the loop if one doesn't exist
 * A preheader is a single block that precedes the loop header
 */
static IRBasicBlock* create_preheader(IRFunction* func, LoopInfo* loop) { // NOLINT(readability-function-size): preheader CFG rewiring and ownership cleanup are one structural transformation.
    if (!func || !loop || !loop->header) return nullptr;
    
    // Allocate new block
    IRBasicBlock* preheader = static_cast<IRBasicBlock*>(vj_heap_calloc(1, sizeof(IRBasicBlock)));
    if (!preheader) return nullptr;
    
    // Set up the preheader
    static uint32_t preheader_id = 10000;
    preheader->id = preheader_id++;
    preheader->name = vj_heap_strdup("loop_preheader");
    
    // Create unconditional jump to header
    IRInstruction* jump = ir_inst_create(IR_JUMP, nullptr);
    if (jump) {
        jump->branch.true_block = loop->header;
        jump->branch.false_block = nullptr;
        jump->branch.condition = nullptr;
        jump->parent = preheader;
        preheader->first_inst = jump;
        preheader->last_inst = jump;
    }
    
    // Set up successors
    preheader->successors = static_cast<decltype(preheader->successors)>(vj_heap_alloc(sizeof(IRBasicBlock*)));
    if (preheader->successors) {
        preheader->successors[0] = loop->header;
        preheader->succ_count = 1;
    }
    
    // Redirect non-loop predecessors of header to preheader
    for (size_t i = 0; i < loop->header->pred_count; i++) {
        IRBasicBlock* pred = loop->header->predecessors[i];
        if (loop_contains_block(loop, pred)) continue;  // Skip backedge
        
        // Redirect pred's branch to point to preheader instead of header
        if (pred->last_inst) {
            IRInstruction* term = pred->last_inst;
            if (vj::IRInstructionView{term}.opcode() == vj::IROpcodeEnum::Jump) {
                if (term->branch.true_block == loop->header) {
                    term->branch.true_block = preheader;
                }
            } else if (vj::IRInstructionView{term}.opcode() == vj::IROpcodeEnum::Branch) {
                if (term->branch.true_block == loop->header) {
                    term->branch.true_block = preheader;
                }
                if (term->branch.false_block == loop->header) {
                    term->branch.false_block = preheader;
                }
            }
            
            // Update successor list of pred
            for (size_t j = 0; j < pred->succ_count; j++) {
                if (pred->successors[j] == loop->header) {
                    pred->successors[j] = preheader;
                }
            }
        }
    }
    
    // Set up preheader's predecessor list (all non-loop preds of header)
    size_t preheader_pred_count = 0;
    for (size_t i = 0; i < loop->header->pred_count; i++) {
        if (!loop_contains_block(loop, loop->header->predecessors[i])) {
            preheader_pred_count++;
        }
    }
    
    if (preheader_pred_count > 0) {
        preheader->predecessors = static_cast<decltype(preheader->predecessors)>(vj_heap_alloc(preheader_pred_count * sizeof(IRBasicBlock*)));
        if (preheader->predecessors) {
            size_t idx = 0;
            for (size_t i = 0; i < loop->header->pred_count; i++) {
                if (!loop_contains_block(loop, loop->header->predecessors[i])) {
                    preheader->predecessors[idx++] = loop->header->predecessors[i];
                }
            }
            preheader->pred_count = preheader_pred_count;
        }
    }
    
    // Update header's predecessor list - replace non-loop preds with preheader
    size_t new_header_pred_count = 0;
    for (size_t i = 0; i < loop->header->pred_count; i++) {
        if (loop_contains_block(loop, loop->header->predecessors[i])) {
            new_header_pred_count++;  // Keep loop preds
        }
    }
    new_header_pred_count++;  // Add preheader
    
    IRBasicBlock** new_preds = static_cast<IRBasicBlock**>(vj_heap_alloc(new_header_pred_count * sizeof(IRBasicBlock*)));
    if (new_preds) {
        size_t idx = 0;
        new_preds[idx++] = preheader;  // Preheader is now a pred
        for (size_t i = 0; i < loop->header->pred_count; i++) {
            if (loop_contains_block(loop, loop->header->predecessors[i])) {
                new_preds[idx++] = loop->header->predecessors[i];
            }
        }
        vj_heap_free(loop->header->predecessors);
        loop->header->predecessors = new_preds;
        loop->header->pred_count = new_header_pred_count;
    }
    
    // Insert preheader into function's block list before header
    // Find block before header
    IRBasicBlock* prev_block = nullptr;
    for (IRBasicBlock* b = func->first_block; b; b = b->next) {
        if (b->next == loop->header) {
            prev_block = b;
            break;
        }
    }
    
    if (prev_block) {
        preheader->next = loop->header;
        prev_block->next = preheader;
    } else if (func->first_block == loop->header) {
        preheader->next = loop->header;
        func->first_block = preheader;
    }
    
    loop->preheader = preheader;
    return preheader;
}

bool loop_hoist_invariants(IRFunction* func, LoopInfo* loop,
                           const LoopOptConfig* config, LoopOptStats* stats) {
    if (!func || !loop) return false;
    if (!config || !config->enable_licm) return false;
    
    // Need a preheader to hoist to
    if (!loop->preheader) {
        // Create preheader if needed
        if (!create_preheader(func, loop)) {
            return false;
        }
    }
    
    bool changed = false;
    IRInstruction* to_hoist[256];
    size_t hoist_count = 0;
    
    // Find invariant instructions
    for (size_t b = 0; b < loop->body_count && hoist_count < 256; b++) {
        IRBasicBlock const* block = loop->body_blocks[b];

        for (IRInstruction* instr = const_cast<IRInstruction*>(
                 vj::IRBlockView{block}.first_instruction().raw());
             instr; instr = instr->next) {
            // Skip certain instructions
            vj::IROpcodeEnum const opcode = vj::IRInstructionView{instr}.opcode();
            if (opcode == vj::IROpcodeEnum::Phi) continue;
            if (opcode == vj::IROpcodeEnum::Jump) continue;
            if (opcode == vj::IROpcodeEnum::Branch) continue;
            if (opcode == vj::IROpcodeEnum::Ret) continue;
            
            // Skip loads unless configured
            if (opcode == vj::IROpcodeEnum::Load && !config->hoist_loads) continue;
            
            // Check if invariant
            if (loop_is_invariant(loop, instr)) {
                to_hoist[hoist_count++] = instr;
            }
        }
    }
    
    // Move invariant instructions to preheader
    for (size_t i = 0; i < hoist_count; i++) {
        IRInstruction* instr = to_hoist[i];
        IRBasicBlock* old_block = instr->parent;
        
        // Unlink from current block
        if (instr->prev) {
            instr->prev->next = instr->next;
        } else {
            old_block->first_inst = instr->next;
        }

        if (instr->next) {
            instr->next->prev = instr->prev;
        } else {
            old_block->last_inst = instr->prev;
        }

        // Insert at end of preheader (before terminator)
        IRInstruction* term = loop->preheader->last_inst;
        if (term && (vj::IRInstructionView{term}.opcode() == vj::IROpcodeEnum::Jump ||
                     vj::IRInstructionView{term}.opcode() == vj::IROpcodeEnum::Branch)) {
            // Insert before terminator
            instr->next = term;
            instr->prev = term->prev;
            if (term->prev) {
                term->prev->next = instr;
            } else {
                loop->preheader->first_inst = instr;
            }
            term->prev = instr;
        } else {
            // Append at end
            instr->prev = loop->preheader->last_inst;
            instr->next = nullptr;
            if (loop->preheader->last_inst) {
                loop->preheader->last_inst->next = instr;
            } else {
                loop->preheader->first_inst = instr;
            }
            loop->preheader->last_inst = instr;
        }
        
        instr->parent = loop->preheader;
        changed = true;
        
        if (stats) stats->invariants_hoisted++;
    }
    
    return changed;
}

// ============================================================================
// Loop Unrolling
// ============================================================================

uint32_t loop_decide_unroll_factor(LoopInfo* loop, const LoopOptConfig* config) {
    if (!loop || !config) return 1;
    if (!config->enable_unroll) return 1;
    
    // Count instructions in loop body
    size_t instr_count = 0;
    for (size_t b = 0; b < loop->body_count; b++) {
        IRBasicBlock const* block = loop->body_blocks[b];
        for (vj::IRInstructionView i = vj::IRBlockView{block}.first_instruction(); i; i = i.next()) {
            instr_count++;
        }
    }
    
    // If we know the trip count and it's small, fully unroll
    if (loop->is_countable && loop->trip_count > 0) {
        if (loop->trip_count * instr_count <= config->unroll_threshold) {
            if (config->unroll_small_loops) {
                return loop->trip_count;  // Full unroll
            }
        }
    }
    
    // Decide based on size
    if (instr_count * config->max_unroll_factor <= config->unroll_threshold) {
        return config->max_unroll_factor;
    }
    
    // Find largest factor that fits
    for (uint32_t f = config->max_unroll_factor; f > 1; f--) {
        if (instr_count * f <= config->unroll_threshold) {
            return f;
        }
    }
    
    return 1;  // No unrolling
}

/**
 * Clone an instruction for loop unrolling
 */
static IRInstruction* clone_loop_instruction(IRInstruction* orig,
                                             IRValue** value_map, size_t map_size,
                                             int64_t unused_index, IRValue* unused_context) {
    (void)unused_index;
    (void)unused_context;
    if (!orig) return nullptr;
    
    vj::IRInstructionView const orig_view{orig};
    IRInstruction* clone = ir_inst_create(static_cast<IROpcode>(orig_view.opcode()),
                                           const_cast<IRType*>(orig_view.type().raw()));
    if (!clone) return nullptr;
    
    // Clone operands with value mapping
    auto const orig_operands = orig_view.operands();
    clone->operand_count = orig_operands.size();
    for (size_t i = 0; i < orig_operands.size() && i < 4; i++) {
        IRValue* operand = orig_operands[i];
        if (!operand) {
            clone->operands[i] = nullptr;
        } else if (vj::IRValueView{operand}.id() < map_size &&
                   value_map[vj::IRValueView{operand}.id()]) {
            clone->operands[i] = value_map[vj::IRValueView{operand}.id()];
        } else {
            clone->operands[i] = operand;
        }
    }
    
    // Clone result and add to map
    vj::IRValueView const orig_result = orig_view.result();
    if (orig_result) {
        clone->result = ir_value_create_register(const_cast<IRType*>(orig_result.type().raw()), nullptr);
        if (clone->result) {
            clone->result->reg.def = clone;
            if (orig_result.id() < map_size) {
                value_map[orig_result.id()] = clone->result;
            }
        }
    }
    
    return clone;
}

bool loop_unroll(IRFunction* func, LoopInfo* loop, uint32_t factor, // NOLINT(readability-function-size): loop cloning and CFG repair are one ordered transformation.
                 const LoopOptConfig* config) {
    if (!func || !loop || factor <= 1) return false;
    (void)config;  // May be nullptr for full unrolling
    
    // Unroll the loop by duplicating the body 'factor' times
    // This is a simplified implementation that handles simple loops
    
    // Get induction variable info
    IRValue* iv = loop->induction_var;
    IRValue* step = loop->step_value;
    
    if (!iv || !step) {
        // Try to find IV
        loop_get_induction_var(loop, &iv, nullptr, &step);
    }
    
    // For full unrolling of small countable loops
    if (loop->is_countable && factor == loop->trip_count && loop->trip_count <= 32) {
        // Full unroll: remove the loop structure entirely
        // Replace with straight-line code

        IRBasicBlock const* header = loop->header;
        if (!header) return false;
        
        // Value map for unrolled copies
        size_t const map_size = 1024;
        IRValue** value_map = static_cast<IRValue**>(vj_heap_calloc(map_size, sizeof(IRValue*)));
        if (!value_map) return false;
        
        // Clone loop body for each iteration
        for (uint32_t iter = 0; iter < factor; iter++) {
            // Clone instructions from each body block
            for (size_t b = 0; b < loop->body_count; b++) {
                IRBasicBlock const* block = loop->body_blocks[b];

                for (IRInstruction* orig = const_cast<IRInstruction*>(
                         vj::IRBlockView{block}.first_instruction().raw());
                     orig; orig = orig->next) {
                    vj::IROpcodeEnum const opcode = vj::IRInstructionView{orig}.opcode();
                    // Skip PHI nodes and terminators for unrolled copies
                    if (opcode == vj::IROpcodeEnum::Phi) continue;
                    if (opcode == vj::IROpcodeEnum::Jump) continue;
                    if (opcode == vj::IROpcodeEnum::Branch) continue;
                    
                    // Skip if this is IV increment (handle separately)
                    bool is_iv_update = false;
                    if (opcode == vj::IROpcodeEnum::Add && iv) {
                        for (IRValue* operand : vj::IRInstructionView{orig}.operands()) {
                            if (operand == iv) {
                                is_iv_update = true;
                                break;
                            }
                        }
                    }
                    if (is_iv_update) continue;
                    
                    IRInstruction* clone = clone_loop_instruction(
                        orig, value_map, map_size, (int64_t)iter, iv);
                    
                    if (clone && loop->preheader) {
                        // Insert before the jump in preheader
                        IRInstruction* term = loop->preheader->last_inst;
                        if (term && vj::IRInstructionView{term}.opcode() == vj::IROpcodeEnum::Jump) {
                            clone->next = term;
                            clone->prev = term->prev;
                            if (term->prev) {
                                term->prev->next = clone;
                            } else {
                                loop->preheader->first_inst = clone;
                            }
                            term->prev = clone;
                        }
                        clone->parent = loop->preheader;
                    }
                }
            }
            
            // Clear value map for next iteration (except constants)
            for (size_t i = 0; i < map_size; i++) {
                if (value_map[i] && vj::IRValueView{value_map[i]}.kind() != vj::IRValueKindEnum::Constant) {
                    value_map[i] = nullptr;
                }
            }
        }
        
        // Remove the original loop - redirect preheader to exit
        // Find the exit block (successor of header that's not in loop)
        IRBasicBlock* exit_block = nullptr;
        if (header->succ_count > 0) {
            for (size_t i = 0; i < header->succ_count; i++) {
                if (!loop_contains_block(loop, header->successors[i])) {
                    exit_block = header->successors[i];
                    break;
                }
            }
        }
        
        if (exit_block && loop->preheader && loop->preheader->last_inst) {
            // Redirect preheader jump to exit
            IRInstruction* jump = loop->preheader->last_inst;
            if (vj::IRInstructionView{jump}.opcode() == vj::IROpcodeEnum::Jump) {
                jump->branch.true_block = exit_block;
            }
        }
        
        vj_heap_free(value_map);
        return true;
    }
    
    // Partial unrolling: duplicate loop body 'factor' times within the loop
    // This keeps the loop structure but reduces iteration count
    
    // Value map for cloned values
    size_t const map_size = 1024;
    IRValue** value_map = static_cast<IRValue**>(vj_heap_calloc(map_size, sizeof(IRValue*)));
    if (!value_map) return false;
    
    // For each body block, duplicate its instructions factor-1 times
    for (size_t b = 0; b < loop->body_count; b++) {
        IRBasicBlock* block = loop->body_blocks[b];
        if (block == loop->header) continue;  // Handle header separately
        
        // Collect original instructions
        IRInstruction* orig_instrs[256];
        size_t orig_count = 0;
        for (IRInstruction* inst = const_cast<IRInstruction*>(
                 vj::IRBlockView{block}.first_instruction().raw());
             inst && orig_count < 256; inst = inst->next) {
            vj::IROpcodeEnum const opcode = vj::IRInstructionView{inst}.opcode();
            if (opcode != vj::IROpcodeEnum::Phi && opcode != vj::IROpcodeEnum::Jump &&
                opcode != vj::IROpcodeEnum::Branch) {
                orig_instrs[orig_count++] = inst;
            }
        }
        
        // Clone instructions factor-1 times
        for (uint32_t copy = 1; copy < factor; copy++) {
            for (size_t i = 0; i < orig_count; i++) {
                IRInstruction* clone = clone_loop_instruction(
                    orig_instrs[i], value_map, map_size, (int64_t)copy, iv);
                
                if (clone) {
                    // Insert after original instruction sequence
                    IRInstruction* last = block->last_inst;
                    if (last && (vj::IRInstructionView{last}.opcode() == vj::IROpcodeEnum::Jump ||
                                 vj::IRInstructionView{last}.opcode() == vj::IROpcodeEnum::Branch)) {
                        // Insert before terminator
                        clone->next = last;
                        clone->prev = last->prev;
                        if (last->prev) last->prev->next = clone;
                        last->prev = clone;
                    } else {
                        // Append at end
                        if (block->last_inst) {
                            block->last_inst->next = clone;
                            clone->prev = block->last_inst;
                        }
                        block->last_inst = clone;
                    }
                    clone->parent = block;
                }
            }
        }
    }
    
    // Adjust induction variable step (multiply by factor)
    // Find the IV update instruction and modify it
    if (iv && step && vj::IRValueView{step}.is_constant()) {
        for (size_t b = 0; b < loop->body_count; b++) {
            IRBasicBlock const* block = loop->body_blocks[b];
            for (vj::IRInstructionView inst = vj::IRBlockView{block}.first_instruction();
                 inst; inst = inst.next()) {
                if (inst.opcode() == vj::IROpcodeEnum::Add && inst.result().raw() == iv) {
                    // Found IV update - create new step value
                    int64_t const new_step = vj::IRValueView{step}.constant_int() *
                                             static_cast<int64_t>(factor);
                    IRValue* new_step_val = ir_value_create_const_int(new_step, IR_TYPE_I64);
                    
                    // Replace step operand
                    auto const update_operands = inst.operands();
                    for (size_t i = 0; i < update_operands.size(); i++) {
                        if (update_operands[i] == step) {
                            const_cast<IRInstruction*>(inst.raw())->operands[i] = new_step_val;
                            break;
                        }
                    }
                    loop->step_value = new_step_val;
                    break;
                }
            }
        }
    }
    
    vj_heap_free(value_map);
    return true;
}

bool loop_unroll_fully(IRFunction* func, LoopInfo* loop) {
    if (!func || !loop || !loop->is_countable) return false;
    if (loop->trip_count == 0) return false;
    
    return loop_unroll(func, loop, loop->trip_count, nullptr);
}

// ============================================================================
// Induction Variable Optimization
// ============================================================================

/**
 * Strength reduction: replace expensive operations (mul) with cheaper ones (add)
 * For expressions like iv * c, create a derived IV that adds c*step each iteration
 */
struct DerivedIV {
    IRInstruction* mul_instr;    // The original multiply instruction
    IRValue* constant;           // The constant multiplier
    IRValue* derived_iv;         // The new derived induction variable
    IRInstruction* phi;          // PHI node for derived IV
    IRInstruction* add;          // Add instruction for derived IV update
};

static bool create_derived_iv(IRFunction* func, LoopInfo* loop, // NOLINT(readability-function-size): derived induction-variable construction updates one coupled SSA pattern.
                              IRInstruction* mul_instr, IRValue* constant) {
    if (!func || !loop || !mul_instr || !constant) return false;
    if (!loop->header || !loop->preheader) return false;
    if (!loop->induction_var || !loop->step_value || !loop->init_value) return false;
    
    // Calculate initial value: init * constant
    int64_t init_val = 0;
    int64_t const const_val = vj::IRValueView{constant}.constant_int();
    int64_t const step_val = vj::IRValueView{loop->step_value}.constant_int();

    if (vj::IRValueView{loop->init_value}.is_constant()) {
        init_val = vj::IRValueView{loop->init_value}.constant_int() * const_val;
    }
    
    // Calculate step for derived IV: step * constant
    int64_t const derived_step = step_val * const_val;

    // Create PHI node for derived IV in loop header
    IRType* const derived_type = const_cast<IRType*>(vj::IRInstructionView{mul_instr}.type().raw());
    IRInstruction* phi = ir_inst_create(IR_PHI, derived_type);
    if (!phi) return false;
    
    phi->result = ir_value_create_register(derived_type, nullptr);
    if (!phi->result) {
        vj_heap_free(phi);
        return false;
    }
    phi->result->reg.def = phi;
    
    // PHI has two incoming values: initial from preheader, updated from latch
    phi->phi.incoming_count = 2;
    phi->phi.values = static_cast<decltype(phi->phi.values)>(vj_heap_alloc(2 * sizeof(IRValue*)));
    phi->phi.blocks = static_cast<decltype(phi->phi.blocks)>(vj_heap_alloc(2 * sizeof(IRBasicBlock*)));
    if (!phi->phi.values || !phi->phi.blocks) {
        vj_heap_free(phi->phi.values);
        vj_heap_free(phi->phi.blocks);
        vj_heap_free(phi);
        return false;
    }
    
    // Initial value from preheader
    IRValue* init_const = ir_value_create_const_int(init_val, IR_TYPE_I64);
    phi->phi.values[0] = init_const;
    phi->phi.blocks[0] = loop->preheader;
    
    // Create add instruction for derived IV update: derived_iv + derived_step
    IRInstruction* add = ir_inst_create(IR_ADD, derived_type);
    if (!add) {
        vj_heap_free(phi->phi.values);
        vj_heap_free(phi->phi.blocks);
        vj_heap_free(phi);
        return false;
    }
    
    add->result = ir_value_create_register(derived_type, nullptr);
    if (!add->result) {
        vj_heap_free(add);
        vj_heap_free(phi->phi.values);
        vj_heap_free(phi->phi.blocks);
        vj_heap_free(phi);
        return false;
    }
    add->result->reg.def = add;
    
    IRValue* step_const = ir_value_create_const_int(derived_step, IR_TYPE_I64);
    add->operands[0] = phi->result;
    add->operands[1] = step_const;
    add->operand_count = 2;
    
    // PHI's second incoming value is the add result from latch
    phi->phi.values[1] = add->result;
    phi->phi.blocks[1] = loop->latch;
    
    // Insert PHI at beginning of header
    phi->parent = loop->header;
    phi->next = loop->header->first_inst;
    if (loop->header->first_inst) {
        loop->header->first_inst->prev = phi;
    }
    loop->header->first_inst = phi;
    if (!loop->header->last_inst) {
        loop->header->last_inst = phi;
    }
    
    // Insert add before the terminator in latch
    if (loop->latch && loop->latch->last_inst) {
        IRInstruction* term = loop->latch->last_inst;
        add->parent = loop->latch;
        add->next = term;
        add->prev = term->prev;
        if (term->prev) {
            term->prev->next = add;
        } else {
            loop->latch->first_inst = add;
        }
        term->prev = add;
    }
    
    // Replace all uses of mul result with derived IV (PHI result)
    IRValue const* old_result = vj::IRInstructionView{mul_instr}.result().raw();
    if (old_result) {
        for (size_t b = 0; b < loop->body_count; b++) {
            IRBasicBlock const* block = loop->body_blocks[b];
            for (IRInstruction const* use = block->first_inst; use; use = use->next) {
                if (use == mul_instr) continue;
                if (use == phi) continue;
                
                auto const use_operands = vj::IRInstructionView{use}.operands();
                for (size_t i = 0; i < use_operands.size(); i++) {
                    if (use_operands[i] == old_result) {
                        const_cast<IRInstruction*>(use)->operands[i] = phi->result;
                    }
                }
                
                // Also check call arguments
                if (vj::IRInstructionView{use}.opcode() == vj::IROpcodeEnum::Call) {
                    auto const call_args = vj::IRInstructionView{use}.call_arguments();
                    for (size_t i = 0; i < call_args.size(); i++) {
                        if (call_args[i] == old_result) {
                            const_cast<IRInstruction*>(use)->call.args[i] = phi->result;
                        }
                    }
                }
            }
        }
    }
    
    // Remove the original multiply instruction
    IRBasicBlock* mul_block = mul_instr->parent;
    if (mul_block) {
        if (mul_instr->prev) {
            mul_instr->prev->next = mul_instr->next;
        } else {
            mul_block->first_inst = mul_instr->next;
        }
        if (mul_instr->next) {
            mul_instr->next->prev = mul_instr->prev;
        } else {
            mul_block->last_inst = mul_instr->prev;
        }
    }
    
    return true;
}

bool loop_optimize_ivs(IRFunction* func, LoopInfo* loop,
                       const LoopOptConfig* config, LoopOptStats* stats) {
    if (!func || !loop) return false;
    if (!config || !config->enable_iv_opt) return false;
    
    bool changed = false;
    
    // Find all induction variables and derived values
    // Apply strength reduction: replace IV * constant with IV + IV * constant_step
    
    // For each instruction in the loop that uses the IV
    if (!loop->induction_var) {
        loop_get_induction_var(loop, nullptr, nullptr, nullptr);
    }
    
    if (!loop->induction_var) return false;
    
    // Ensure we have a preheader for inserting initial values
    if (!loop->preheader) {
        create_preheader(func, loop);
    }
    
    // Collect multiply instructions to transform
    IRInstruction* muls_to_reduce[32];
    IRValue* mul_constants[32];
    size_t mul_count = 0;
    
    for (size_t b = 0; b < loop->body_count && mul_count < 32; b++) {
        IRBasicBlock const* block = loop->body_blocks[b];

        for (IRInstruction* instr = const_cast<IRInstruction*>(
                 vj::IRBlockView{block}.first_instruction().raw());
             instr; instr = instr->next) {
            // Look for multiplications with IV
            if (vj::IRInstructionView{instr}.opcode() != vj::IROpcodeEnum::Mul) continue;

            IRValue const* iv_operand = nullptr;
            IRValue* const_operand = nullptr;
            
            for (IRValue* operand : vj::IRInstructionView{instr}.operands()) {
                if (operand == loop->induction_var) {
                    iv_operand = operand;
                } else if (operand && vj::IRValueView{operand}.kind() == vj::IRValueKindEnum::Constant) {
                    const_operand = operand;
                }
            }
            
            if (iv_operand && const_operand && config->reduce_strength) {
                muls_to_reduce[mul_count] = instr;
                mul_constants[mul_count] = const_operand;
                mul_count++;
            }
        }
    }
    
    // Apply strength reduction to collected multiplies
    for (size_t i = 0; i < mul_count; i++) {
        if (create_derived_iv(func, loop, muls_to_reduce[i], mul_constants[i])) {
            if (stats) stats->ivs_optimized++;
            changed = true;
        }
    }
    
    return changed;
}

// ============================================================================
// Main Entry Points
// ============================================================================

bool loop_optimize(IRFunction* func, const LoopOptConfig* config,
                   LoopOptStats* stats) {
    if (!func) return false;

    LoopOptConfig const cfg = config ? *config : loop_opt_default_config();
    LoopOptStats local_stats = {};
    
    bool changed = false;
    
    // Find all loops
    LoopInfo* loops[32];
    size_t const num_loops = loop_find_all(func, loops, 32);
    local_stats.loops_found = (uint32_t)num_loops;
    
    // Optimize each loop
    for (size_t i = 0; i < num_loops; i++) {
        LoopInfo* loop = loops[i];
        bool loop_changed = false;
        
        // Run LICM
        if (cfg.enable_licm) {
            loop_changed |= loop_hoist_invariants(func, loop, &cfg, &local_stats);
        }
        
        // Run IV optimization
        if (cfg.enable_iv_opt) {
            loop_changed |= loop_optimize_ivs(func, loop, &cfg, &local_stats);
        }
        
        // Run loop unrolling
        if (cfg.enable_unroll) {
            uint32_t const factor = loop_decide_unroll_factor(loop, &cfg);
            if (factor > 1) {
                if (loop_unroll(func, loop, factor, &cfg)) {
                    local_stats.loops_unrolled++;
                    local_stats.total_unroll_factor += factor;
                    loop_changed = true;
                }
            }
        }
        
        if (loop_changed) {
            local_stats.loops_optimized++;
            changed = true;
        }
        
        loop_info_free(loop);
    }
    
    if (stats) *stats = local_stats;
    
    return changed;
}

bool loop_opt_function(IRFunction* func, const LoopOptConfig* config,
                       LoopOptStats* stats) {
    return loop_optimize(func, config, stats);
}

bool loop_invariant_motion(IRFunction* func, const LoopOptConfig* config,
                           LoopOptStats* stats) {
    LoopOptConfig cfg = config ? *config : loop_opt_default_config();
    cfg.enable_unroll = false;
    cfg.enable_iv_opt = false;
    return loop_optimize(func, &cfg, stats);
}

bool loop_unroll_pass(IRFunction* func, const LoopOptConfig* config,
                      LoopOptStats* stats) {
    LoopOptConfig cfg = config ? *config : loop_opt_default_config();
    cfg.enable_licm = false;
    cfg.enable_iv_opt = false;
    return loop_optimize(func, &cfg, stats);
}

} // namespace vj::codegen
