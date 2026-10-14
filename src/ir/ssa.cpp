
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/ssa.hpp"
#include "vj/cfg.hpp"
#include "vj/ssa_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <vector>

#define ssa_compute_dominance_frontier ssa_compute_dominance_frontier_impl
#define ssa_compute_dominance_frontiers ssa_compute_dominance_frontiers_impl
#define ssa_get_variable_defs ssa_get_variable_defs_impl
#define ssa_get_block_definitions ssa_get_block_definitions_impl
#define ssa_insert_phi_functions ssa_insert_phi_functions_impl
#define ssa_create_phi ssa_create_phi_impl
#define ssa_rename_variables ssa_rename_variables_impl
#define ssa_construct ssa_construct_impl
#define ssa_verify ssa_verify_impl
#define ssa_destruct ssa_destruct_impl
#define ssa_replace_phi_with_copies ssa_replace_phi_with_copies_impl
#define ssa_get_value_uses ssa_get_value_uses_impl
#define ssa_get_block_phis ssa_get_block_phis_impl
#define ssa_is_phi ssa_is_phi_impl
#define ssa_create_value_name ssa_create_value_name_impl
#define ssa_print_function ssa_print_function_impl
#define ssa_print_dominance_frontier ssa_print_dominance_frontier_impl
#define ssa_print_block_phis ssa_print_block_phis_impl

namespace vj::ir {


// ============================================================================
// Helper Structures
// ============================================================================

struct ValueStack {
    std::vector<IRValue*> items;
};

struct RenameContext {
    std::vector<IRValue*> variables;
    std::vector<ValueStack> value_stacks;
    size_t var_count;
};

// ============================================================================
// Dominance Frontier Computation
// ============================================================================

SSADominanceFrontier* ssa_compute_dominance_frontier(IRBasicBlock* block) {
    if (!block) {
        return nullptr;
    }

    SSADominanceFrontier* df =
        static_cast<SSADominanceFrontier*>(vj_heap_alloc(sizeof(SSADominanceFrontier)));
    if (!df) {
        return nullptr;
    }

    df->blocks = static_cast<IRBasicBlock**>(vj_heap_alloc(sizeof(IRBasicBlock*) * block->pred_count * 2));
    if (!df->blocks) {
        vj_heap_free(df);
        return nullptr;
    }

    df->count = 0;

    // For each predecessor of block
    for (size_t i = 0; i < block->pred_count; i++) {
        IRBasicBlock* pred = block->predecessors[i];

        // Walk up dominator tree from predecessor
        while (pred && !cfg_strictly_dominates(pred, block)) {
            // Check if this block is already in frontier
            bool found = false;
            for (size_t j = 0; j < df->count; j++) {
                if (df->blocks[j] == block) {
                    found = true;
                    break;
                }
            }

            if (!found) {
                df->blocks[df->count++] = block;
            }

            pred = pred->idom;
        }
    }

    return df;
}

void ssa_compute_dominance_frontiers(IRFunction* func, SSADominanceFrontier* df_out) {
    if (!func || !df_out) {
        return;
    }

    // Compute for each block
    IRBasicBlock* block = func->first_block;
    size_t block_idx = 0;

    while (block && block_idx < func->block_count) {
        SSADominanceFrontier* computed = ssa_compute_dominance_frontier(block);
        if (!computed) {
            df_out[block_idx].blocks = nullptr;
            df_out[block_idx].count = 0;
            return;
        }
        df_out[block_idx] = *computed;
        // Transfer the blocks allocation to df_out, but release the temporary
        // frontier descriptor created by the public helper.
        vj_heap_free(computed);
        block = block->next;
        block_idx++;
    }
}

// ============================================================================
// Variable Definition Analysis
// ============================================================================

SSAVariableInfo* ssa_get_variable_defs(IRFunction* func, IRValue* var) {
    if (!func || !var) {
        return nullptr;
    }

    SSAVariableInfo* info = static_cast<SSAVariableInfo*>(vj_heap_alloc(sizeof(SSAVariableInfo)));
    if (!info) {
        return nullptr;
    }

    info->variable = var;
    info->def_blocks =
        static_cast<IRBasicBlock**>(vj_heap_alloc(sizeof(IRBasicBlock*) * func->block_count));
    if (!info->def_blocks) {
        vj_heap_free(info);
        return nullptr;
    }

    info->def_count = 0;

    // Scan all blocks for definitions of this variable
    IRBasicBlock* block = func->first_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            if (inst->result && inst->result == var) {
                info->def_blocks[info->def_count++] = block;
                break;  // One definition per block
            }
            inst = inst->next;
        }
        block = block->next;
    }

    return info;
}

size_t ssa_get_block_definitions(IRBasicBlock* block, IRValue** vars_out, size_t max_vars) {
    if (!block || !vars_out) {
        return 0;
    }

    size_t count = 0;
    IRInstruction const* inst = block->first_inst;

    while (inst && count < max_vars) {
        if (inst->result && inst->opcode != IR_PHI) {
            // Check if not already in list
            bool found = false;
            for (size_t i = 0; i < count; i++) {
                if (vars_out[i] == inst->result) {
                    found = true;
                    break;
                }
            }

            if (!found) {
                vars_out[count++] = inst->result;
            }
        }
        inst = inst->next;
    }

    return count;
}

// ============================================================================
// Phi Function Insertion
// ============================================================================

bool ssa_insert_phi_functions(IRFunction* func, SSADominanceFrontier* df) {
    if (!func || !df) {
        return false;
    }

    // For each block, get variables defined there
    IRBasicBlock* block = func->first_block;
    size_t block_idx = 0;

    while (block && block_idx < func->block_count) {
        IRValue* defs[256];
        size_t const def_count = ssa_get_block_definitions(block, defs, 256);

        // For each defined variable, insert phi functions in DF(block)
        for (size_t i = 0; i < def_count; i++) {
            SSADominanceFrontier const* df_block = &df[block_idx];

            for (size_t j = 0; j < df_block->count; j++) {
                IRBasicBlock* phi_block = df_block->blocks[j];

                // Create phi instruction
                IRInstruction* phi = ir_inst_create(IR_PHI, defs[i]->type);
                if (!phi) {
                    return false;
                }

                // Allocate space for incoming edges
                phi->phi.values =
                    static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*) * phi_block->pred_count));
                phi->phi.blocks = static_cast<IRBasicBlock**>(
                    vj_heap_alloc(sizeof(IRBasicBlock*) * phi_block->pred_count));
                phi->phi.incoming_count = 0;

                if (!phi->phi.values || !phi->phi.blocks) {
                    vj_heap_free(reinterpret_cast<void*>(phi->phi.values));
                    vj_heap_free(reinterpret_cast<void*>(phi->phi.blocks));
                    vj_heap_free(phi);
                    return false;
                }

                // Initialize with undef values for now
                for (size_t k = 0; k < phi_block->pred_count; k++) {
                    phi->phi.values[k] = ir_value_create_undef(defs[i]->type);
                    phi->phi.blocks[k] = phi_block->predecessors[k];
                    phi->phi.incoming_count++;
                }

                // Create result value for phi
                char* phi_name = static_cast<char*>(vj_heap_alloc(strlen(defs[i]->name) + 16));
                if (phi_name) {
                    snprintf(phi_name, strlen(defs[i]->name) + 16, "%s.phi", defs[i]->name);
                    phi->result = ir_value_create_register(defs[i]->type, phi_name);
                    vj_heap_free(phi_name);
                }

                // Insert phi at beginning of block
                if (phi_block->first_inst == nullptr) {
                    phi_block->first_inst = phi;
                    phi_block->last_inst = phi;
                } else {
                    phi->next = phi_block->first_inst;
                    phi_block->first_inst->prev = phi;
                    phi_block->first_inst = phi;
                }

                phi->parent = phi_block;
                phi_block->inst_count++;
            }
        }

        block = block->next;
        block_idx++;
    }

    return true;
}

IRInstruction* ssa_create_phi(IRBasicBlock* block, IRValue* var, IRValue** incoming_vals,
                              IRBasicBlock** incoming_blocks, size_t incoming_count) {
    if (!block || !var || !incoming_vals || !incoming_blocks) {
        return nullptr;
    }

    IRInstruction* phi = ir_inst_create(IR_PHI, var->type);
    if (!phi) {
        return nullptr;
    }

    phi->result = var;

    phi->phi.values = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*) * incoming_count));
    phi->phi.blocks = static_cast<IRBasicBlock**>(vj_heap_alloc(sizeof(IRBasicBlock*) * incoming_count));

    if (!phi->phi.values || !phi->phi.blocks) {
        vj_heap_free(reinterpret_cast<void*>(phi->phi.values));
        vj_heap_free(reinterpret_cast<void*>(phi->phi.blocks));
        vj_heap_free(phi);
        return nullptr;
    }

    memcpy(reinterpret_cast<void*>(phi->phi.values), reinterpret_cast<const void*>(incoming_vals),
           sizeof(IRValue*) * incoming_count);
    memcpy(reinterpret_cast<void*>(phi->phi.blocks), reinterpret_cast<const void*>(incoming_blocks),
           sizeof(IRBasicBlock*) * incoming_count);
    phi->phi.incoming_count = incoming_count;

    phi->parent = block;
    return phi;
}

// ============================================================================
// Variable Renaming
// ============================================================================

static void rename_values_recursive(IRBasicBlock* block, RenameContext* ctx) {
    if (!block || !ctx) {
        return;
    }

    // Rename phi function results
    IRInstruction const* inst = block->first_inst;
    while (inst && inst->opcode == IR_PHI) {
        if (inst->result) {
            // Find variable index
            for (size_t i = 0; i < ctx->var_count; i++) {
                if (strcmp(ctx->variables[i]->name, inst->result->name) == 0) {
                    // Push new value on stack for this variable
                    ValueStack* stack = &ctx->value_stacks[i];
                    stack->items.push_back(inst->result);
                    break;
                }
            }
        }
        inst = inst->next;
    }

    // Rename non-phi instructions
    while (inst) {
        // Rename uses
        for (size_t i = 0; i < inst->operand_count; i++) {
            if (inst->operands[i] &&
                vj::IRValueView{inst->operands[i]}.kind() == vj::IRValueKindEnum::Register) {
                // Replace with current SSA value
                for (size_t j = 0; j < ctx->var_count; j++) {
                    if (ctx->variables[j] == inst->operands[i]) {
                        ValueStack const* stack = &ctx->value_stacks[j];
                        if (!stack->items.empty()) {
                            inst->operands[i] = stack->items.back();
                        }
                        break;
                    }
                }
            }
        }

        // Rename definition
        if (inst->result &&
            vj::IRValueView{inst->result}.kind() == vj::IRValueKindEnum::Register) {
            for (size_t i = 0; i < ctx->var_count; i++) {
                if (ctx->variables[i] == inst->result) {
                    // Push new value on stack
                    ValueStack* stack = &ctx->value_stacks[i];
                    stack->items.push_back(inst->result);
                    break;
                }
            }
        }

        inst = inst->next;
    }

    // Fill in phi function operands for successors
    for (size_t i = 0; i < block->succ_count; i++) {
        IRBasicBlock const* succ = block->successors[i];

        // Find phi functions in successor
        IRInstruction const* phi = succ->first_inst;
        while (phi && phi->opcode == IR_PHI) {
            // Find which predecessor we are
            for (size_t j = 0; j < phi->phi.incoming_count; j++) {
                if (phi->phi.blocks[j] == block) {
                    // Find SSA value for this variable
                    for (size_t k = 0; k < ctx->var_count; k++) {
                        if (ctx->variables[k]->type == phi->result->type) {
                            ValueStack const* stack = &ctx->value_stacks[k];
                            if (!stack->items.empty()) {
                                phi->phi.values[j] = stack->items.back();
                            }
                        }
                    }
                    break;
                }
            }
            phi = phi->next;
        }
    }

    // Process dominated blocks
    for (size_t i = 0; i < block->dom_children_count; i++) {
        rename_values_recursive(block->dom_children[i], ctx);
    }

    // Pop stacks (undo renames for sibling blocks)
    inst = block->first_inst;
    while (inst) {
        for (size_t i = 0; i < ctx->var_count; i++) {
            ValueStack* stack = &ctx->value_stacks[i];
            if (!stack->items.empty()) {
                stack->items.pop_back();
            }
        }
        inst = inst->next;
    }
}

bool ssa_rename_variables(IRFunction* func) {
    if (!func || !func->entry_block) {
        return false;
    }

    // Collect all variables
    RenameContext ctx;
    ctx.variables.reserve(func->local_count);
    for (size_t i = 0; i < func->local_count; i++) {
        ctx.variables.push_back(func->locals[i]);
    }
    ctx.var_count = ctx.variables.size();
    ctx.value_stacks.resize(ctx.var_count);

    // Start renaming from entry block
    rename_values_recursive(func->entry_block, &ctx);

    return true;
}

// ============================================================================
// Complete SSA Construction
// ============================================================================

bool ssa_construct(IRFunction* func) {
    if (!func) {
        return false;
    }

    // Ensure CFG and dominance info is available
    if (!cfg_build(func)) {
        return false;
    }
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);

    // Compute dominance frontier
    SSADominanceFrontier* df = static_cast<SSADominanceFrontier*>(
        vj_heap_calloc(func->block_count, sizeof(SSADominanceFrontier)));
    if (!df) {
        return false;
    }

    ssa_compute_dominance_frontiers(func, df);

    // Insert phi functions
    if (!ssa_insert_phi_functions(func, df)) {
        vj_heap_free(df);
        return false;
    }

    // Rename variables
    if (!ssa_rename_variables(func)) {
        vj_heap_free(df);
        return false;
    }

    // Cleanup
    for (size_t i = 0; i < func->block_count; i++) {
        vj_heap_free(reinterpret_cast<void*>(df[i].blocks));
    }
    vj_heap_free(df);

    return true;
}

// ============================================================================
// SSA Verification
// ============================================================================

bool ssa_verify(IRFunction* func) {
    if (!func) {
        return false;
    }

    // Check that each register value is defined exactly once
    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            if (inst->result &&
                vj::IRValueView{inst->result}.kind() == vj::IRValueKindEnum::Register) {
                // Count definitions of this value
                int def_count = 0;
                IRBasicBlock const* b = func->first_block;
                while (b) {
                    IRInstruction const* i = b->first_inst;
                    while (i) {
                        if (i->result == inst->result) {
                            def_count++;
                        }
                        i = i->next;
                    }
                    b = b->next;
                }

                if (def_count != 1) {
                    return false;
                }
            }
            inst = inst->next;
        }
        block = block->next;
    }

    return true;
}

// ============================================================================
// SSA Destruction
// ============================================================================

bool ssa_destruct(IRFunction* func) {
    if (!func) {
        return false;
    }

    // Replace phi functions with copy instructions
    IRBasicBlock* block = func->first_block;
    while (block) {
        if (!ssa_replace_phi_with_copies(block)) {
            return false;
        }
        block = block->next;
    }

    return true;
}

bool ssa_replace_phi_with_copies(IRBasicBlock* block) {
    if (!block) {
        return false;
    }

    IRInstruction* inst = block->first_inst;
    IRInstruction* next = nullptr;

    while (inst) {
        next = inst->next;

        if (inst->opcode == IR_PHI) {
            // For each incoming edge, insert copy in predecessor
            for (size_t i = 0; i < inst->phi.incoming_count; i++) {
                IRBasicBlock* pred = inst->phi.blocks[i];
                IRValue* value = inst->phi.values[i];

                // Create copy instruction
                IRInstruction* copy = ir_inst_create(IR_COPY, inst->result->type);
                if (!copy) {
                    return false;
                }

                ir_inst_add_operand(copy, value);
                copy->result = inst->result;

                // Insert at end of predecessor block
                if (pred->last_inst) {
                    pred->last_inst->next = copy;
                    copy->prev = pred->last_inst;
                    pred->last_inst = copy;
                } else {
                    pred->first_inst = copy;
                    pred->last_inst = copy;
                }

                copy->parent = pred;
                pred->inst_count++;
            }

            // Remove phi instruction
            if (inst->prev) {
                inst->prev->next = inst->next;
            } else {
                block->first_inst = inst->next;
            }

            if (inst->next) {
                inst->next->prev = inst->prev;
            } else {
                block->last_inst = inst->prev;
            }

            block->inst_count--;
            vj_heap_free(reinterpret_cast<void*>(inst->phi.values));
            vj_heap_free(reinterpret_cast<void*>(inst->phi.blocks));
            vj_heap_free(inst);
        }

        inst = next;
    }

    return true;
}

// ============================================================================
// SSA Utilities
// ============================================================================

bool ssa_is_phi(IRInstruction* inst) {
    return (inst != nullptr) && inst->opcode == IR_PHI;
}

size_t ssa_get_value_uses(IRValue* value, IRInstruction** uses_out, size_t max_uses) {
    (void)max_uses; /* unused, kept for API compatibility */
    if (!value || !uses_out) {
        return 0;
    }

    size_t const count = 0;

    // This is a simplified version - in a real implementation,
    // would need access to the module to scan all blocks
    // For now, return 0

    return count;
}

size_t ssa_get_block_phis(IRBasicBlock* block, IRInstruction** phis_out, size_t max_phis) {
    if (!block || !phis_out) {
        return 0;
    }

    size_t count = 0;
    IRInstruction* inst = block->first_inst;

    while (inst && count < max_phis) {
        if (inst->opcode == IR_PHI) {
            phis_out[count++] = inst;
        } else {
            break;  // Phis must be at beginning of block
        }
        inst = inst->next;
    }

    return count;
}

char* ssa_create_value_name(const char* base, uint32_t version) {
    if (!base) {
        return nullptr;
    }

    size_t const len = strlen(base) + 32;
    char* name = static_cast<char*>(vj_heap_alloc(len));
    if (name) {
        snprintf(name, len, "%s.%u", base, version);
    }

    return name;
}

// ============================================================================
// Debugging and Visualization
// ============================================================================

void ssa_print_function(IRFunction* func) {
    if (!func) {
        return;
    }

    auto const function_view = vj::IRFunctionView{func};
    printf("SSA Form of function: %s\n", function_view.name().data());
    printf("====================================\n");

    auto block_view = function_view.first_block();
    while (block_view) {
        printf("\nBlock %%%s:\n", block_view.name().data());

        auto inst_view = block_view.first_instruction();
        while (inst_view) {
            if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
                printf("  %%");
                auto const result = inst_view.result();
                if (result && !result.name().empty()) {
                    printf("%s", result.name().data());
                }
                printf(" = phi [");

                auto const values = inst_view.phi_values();
                auto const blocks = inst_view.phi_blocks();
                for (size_t i = 0; i < values.size(); i++) {
                    if (i > 0) {
                        printf(", ");
                    }
                    auto const value = vj::IRValueView{values[i]};
                    auto const incoming_block = vj::IRBlockView{blocks[i]};
                    if (value && !value.name().empty()) {
                        printf("%%%s (from %%%s)", value.name().data(),
                               incoming_block.name().data());
                    }
                }
                printf("]\n");
            }
            inst_view = inst_view.next();
        }

        block_view = block_view.next();
    }
}

void ssa_print_dominance_frontier(IRFunction* func, SSADominanceFrontier* df) {
    if (!func || !df) {
        return;
    }

    printf("Dominance Frontiers for %s:\n", func->name);
    printf("====================================\n");

    IRBasicBlock const* block = func->first_block;
    size_t block_idx = 0;

    while (block && block_idx < func->block_count) {
        printf("Block %%%s: DF = {", block->name);

        for (size_t i = 0; i < df[block_idx].count; i++) {
            if (i > 0) {
                printf(", ");
            }
            printf("%%%s", df[block_idx].blocks[i]->name);
        }
        printf("}\n");

        block = block->next;
        block_idx++;
    }
}

void ssa_print_block_phis(IRBasicBlock* block) {
    if (!block) {
        return;
    }

    auto block_view = vj::IRBlockView{block};
    printf("Phi functions in block %%%s:\n", block_view.name().data());

    auto inst_view = block_view.first_instruction();
    while (inst_view && inst_view.opcode() == vj::IROpcodeEnum::Phi) {
        auto const result = inst_view.result();
        if (result && !result.name().empty()) {
            printf("  %%%s = phi [", result.name().data());

            auto const values = inst_view.phi_values();
            for (size_t i = 0; i < values.size(); i++) {
                if (i > 0) {
                    printf(", ");
                }
                auto const value = vj::IRValueView{values[i]};
                if (value && !value.name().empty()) {
                    printf("%%%s", value.name().data());
                }
            }
            printf("]\n");
        }
        inst_view = inst_view.next();
    }
}

}  // namespace vj::ir
