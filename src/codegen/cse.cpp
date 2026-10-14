/**
 * @file cse.cpp
 * @brief Common Subexpression Elimination implementation
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/cse.hpp"
#include "vj/cse_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#define cse_default_config cse_default_config_impl
#define cse_aggressive_config cse_aggressive_config_impl
#define avail_expr_create avail_expr_create_impl
#define avail_expr_destroy avail_expr_destroy_impl
#define avail_expr_clear avail_expr_clear_impl
#define avail_expr_hash avail_expr_hash_impl
#define avail_expr_key_equal avail_expr_key_equal_impl
#define avail_expr_make_key avail_expr_make_key_impl
#define avail_expr_lookup avail_expr_lookup_impl
#define avail_expr_insert avail_expr_insert_impl
#define avail_expr_invalidate avail_expr_invalidate_impl
#define cse_is_candidate cse_is_candidate_impl
#define cse_is_commutative cse_is_commutative_impl
#define cse_normalize_key cse_normalize_key_impl
#define cse_local_block cse_local_block_impl
#define cse_local cse_local_impl
#define cse_global cse_global_impl
#define cse_function cse_function_impl
#define cse_module cse_module_impl
#define cse_print_stats cse_print_stats_impl
#define cse_print_available cse_print_available_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

CSEConfig cse_default_config(void) {
    return CSEConfig{
        .local_only = false,
        .handle_loads = false,
        .handle_calls = false,
        .max_expressions = 256
    };
}

CSEConfig cse_aggressive_config(void) {
    return CSEConfig{
        .local_only = false,
        .handle_loads = true,
        .handle_calls = true,
        .max_expressions = 1024
    };
}

// ============================================================================
// Expression Table Operations
// ============================================================================

AvailableExpressions* avail_expr_create(size_t size) {
    AvailableExpressions* table = static_cast<AvailableExpressions*>(vj_heap_calloc(1, sizeof(AvailableExpressions)));
    if (!table) return nullptr;
    
    table->bucket_count = size > 0 ? size : 64;
    table->buckets = static_cast<decltype(table->buckets)>(vj_heap_calloc(table->bucket_count, sizeof(ExprEntry*)));
    if (!table->buckets) {
        vj_heap_free(table);
        return nullptr;
    }
    
    table->entry_count = 0;
    return table;
}

void avail_expr_destroy(AvailableExpressions* table) {
    if (!table) return;
    
    avail_expr_clear(table);
    vj_heap_free(table->buckets);
    vj_heap_free(table);
}

void avail_expr_clear(AvailableExpressions* table) {
    if (!table) return;
    
    for (size_t i = 0; i < table->bucket_count; i++) {
        ExprEntry* entry = table->buckets[i];
        while (entry) {
            ExprEntry* next = entry->next;
            vj_heap_free(entry);
            entry = next;
        }
        table->buckets[i] = nullptr;
    }
    table->entry_count = 0;
}

uint32_t avail_expr_hash(const ExprKey* key) {
    if (!key) return 0;
    
    uint32_t hash = (uint32_t)key->opcode * 31;
    
    for (size_t i = 0; i < key->operand_count && i < 4; i++) {
        if (key->operands[i]) {
            // Use pointer value as hash component
            hash = (hash * 31) + (uint32_t)(uintptr_t)key->operands[i];
        }
    }
    
    return hash;
}

bool avail_expr_key_equal(const ExprKey* a, const ExprKey* b) {
    if (!a || !b) return false;
    if (a->opcode != b->opcode) return false;
    if (a->operand_count != b->operand_count) return false;
    
    for (size_t i = 0; i < a->operand_count; i++) {
        if (a->operands[i] != b->operands[i]) {
            return false;
        }
    }
    
    return true;
}

ExprKey avail_expr_make_key(IRInstruction* inst) {
    ExprKey key = {};
    if (!inst) return key;

    // Fixed ExprKey only holds 4 operands; closures (and any grown-operand
    // instruction) are not CSE-eligible under that key shape.
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() == vj::IROpcodeEnum::Closure || operands.size() > 4) {
        return key;
    }
    
    key.opcode = static_cast<IROpcode>(inst_view.opcode());
    key.operand_count = operands.size();
    
    for (size_t i = 0; i < operands.size() && i < 4; i++) {
        key.operands[i] = operands[i];
    }
    
    return key;
}

ExprEntry* avail_expr_lookup(AvailableExpressions* table, const ExprKey* key) {
    if (!table || !key) return nullptr;

    uint32_t const hash = avail_expr_hash(key);
    size_t const index = hash % table->bucket_count;

    ExprEntry* entry = table->buckets[index];
    while (entry) {
        if (avail_expr_key_equal(&entry->key, key)) {
            return entry;
        }
        entry = entry->next;
    }
    
    return nullptr;
}

bool avail_expr_insert(AvailableExpressions* table, const ExprKey* key,
                       IRValue* value, IRInstruction* def) {
    if (!table || !key || !value) return false;
    
    // Check if already exists
    if (avail_expr_lookup(table, key)) {
        return true;  // Already present
    }
    
    ExprEntry* entry = static_cast<ExprEntry*>(vj_heap_calloc(1, sizeof(ExprEntry)));
    if (!entry) return false;
    
    entry->key = *key;
    entry->value = value;
    entry->def = def;

    uint32_t const hash = avail_expr_hash(key);
    size_t const index = hash % table->bucket_count;

    entry->next = table->buckets[index];
    table->buckets[index] = entry;
    table->entry_count++;
    
    return true;
}

void avail_expr_invalidate(AvailableExpressions* table, IRValue* value) {
    if (!table || !value) return;
    
    // Remove all entries that use this value as an operand
    for (size_t i = 0; i < table->bucket_count; i++) {
        ExprEntry** ptr = &table->buckets[i];
        while (*ptr) {
            ExprEntry* entry = *ptr;
            bool uses_value = false;
            
            for (size_t j = 0; j < entry->key.operand_count; j++) {
                if (entry->key.operands[j] == value) {
                    uses_value = true;
                    break;
                }
            }
            
            if (uses_value) {
                *ptr = entry->next;
                vj_heap_free(entry);
                table->entry_count--;
            } else {
                ptr = &entry->next;
            }
        }
    }
}

// ============================================================================
// CSE Analysis
// ============================================================================

bool cse_is_candidate(IRInstruction* inst) {
    if (!inst) return false;
    if (!vj::IRInstructionView{inst}.result()) return false;  // Must produce a value
    
    switch (static_cast<IROpcode>(vj::IRInstructionView{inst}.opcode())) {
        // Pure arithmetic, bitwise, comparison, and conversion operations are candidates.
        case IR_ADD:
        case IR_SUB:
        case IR_MUL:
        case IR_DIV:
        case IR_MOD:
        case IR_NEG:
        case IR_AND:
        case IR_OR:
        case IR_XOR:
        case IR_SHL:
        case IR_SHR:
        case IR_NOT:
        case IR_CMP_EQ:
        case IR_CMP_NE:
        case IR_CMP_LT:
        case IR_CMP_LE:
        case IR_CMP_GT:
        case IR_CMP_GE:
        case IR_ZEXT:
        case IR_SEXT:
        case IR_TRUNC:
        case IR_LOAD:
            return true;

        // Not candidates
        case IR_STORE:
        case IR_CALL:
        case IR_ALLOCA:
        case IR_PHI:
        case IR_COPY:
        case IR_RET:
        case IR_JUMP:
        case IR_BRANCH:
        default:
            return false;
    }
}

bool cse_is_commutative(IROpcode opcode) {
    switch (opcode) {
        case IR_ADD:
        case IR_MUL:
        case IR_AND:
        case IR_OR:
        case IR_XOR:
        case IR_CMP_EQ:
        case IR_CMP_NE:
            return true;
        default:
            return false;
    }
}

void cse_normalize_key(ExprKey* key) {
    if (!key) return;
    if (!cse_is_commutative(key->opcode)) return;
    if (key->operand_count < 2) return;
    
    // For commutative ops, sort operands by pointer value
    if (key->operands[0] > key->operands[1]) {
        IRValue* tmp = key->operands[0];
        key->operands[0] = key->operands[1];
        key->operands[1] = tmp;
    }
}

// ============================================================================
// Local CSE
// ============================================================================

static void replace_all_uses(IRValue* old_val, IRValue* new_val, IRBasicBlock* block) {
    if (!old_val || !new_val || !block) return;
    
    IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
    while (inst) {
        auto const inst_view = vj::IRInstructionView{inst};
        // Replace in operands
        auto const operands = inst_view.operands();
        for (size_t i = 0; i < operands.size(); i++) {
            if (operands[i] == old_val) {
                inst->operands[i] = new_val;
            }
        }
        
        // Replace in phi values
        if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
            auto const phi_values = inst_view.phi_values();
            for (size_t i = 0; i < phi_values.size(); i++) {
                if (phi_values[i] == old_val) {
                    inst->phi.values[i] = new_val;
                }
            }
        }
        
        // Replace in branch condition
        if (inst_view.opcode() == vj::IROpcodeEnum::Branch &&
            inst_view.branch_condition().raw() == old_val) {
            inst->branch.condition = new_val;
        }
        
        inst = const_cast<IRInstruction*>(inst_view.next().raw());
    }
}

static void remove_instruction(IRInstruction* inst, IRBasicBlock* block) {
    if (!inst || !block) return;
    
    auto const inst_view = vj::IRInstructionView{inst};
    IRInstruction* const prev = const_cast<IRInstruction*>(inst_view.prev().raw());
    IRInstruction* const next = const_cast<IRInstruction*>(inst_view.next().raw());
    if (prev) {
        prev->next = next;
    } else {
        block->first_inst = next;
    }
    
    if (next) {
        next->prev = prev;
    } else {
        block->last_inst = prev;
    }
    
    block->inst_count--;
    if (block->parent && block->parent->parent) {
        ir_module_register_detached_instruction(block->parent->parent, inst);
    }
}

bool cse_local_block(IRBasicBlock* block, const CSEConfig* config,
                     CSEStats* stats_out) {
    if (!block) return false;

    CSEConfig const cfg = config ? *config : cse_default_config();
    CSEStats stats = {};
    bool changed = false;
    
    AvailableExpressions* avail = avail_expr_create(cfg.max_expressions);
    if (!avail) return false;
    
    IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
    while (inst) {
        auto const inst_view = vj::IRInstructionView{inst};
        IRInstruction* next = const_cast<IRInstruction*>(inst_view.next().raw());
        
        // Check if this is a CSE candidate
        if (cse_is_candidate(inst)) {
            // Skip loads unless configured
            if (inst_view.opcode() == vj::IROpcodeEnum::Load && !cfg.handle_loads) {
                inst = next;
                continue;
            }
            
            ExprKey key = avail_expr_make_key(inst);
            cse_normalize_key(&key);

            ExprEntry const* existing = avail_expr_lookup(avail, &key);

            if (existing && existing->value) {
                // Found a redundant expression - replace uses
                replace_all_uses(const_cast<IRValue*>(inst_view.result().raw()), existing->value, block);
                remove_instruction(inst, block);
                stats.expressions_eliminated++;
                stats.instructions_removed++;
                changed = true;
            } else {
                // New expression - add to available set
                avail_expr_insert(avail, &key, const_cast<IRValue*>(inst_view.result().raw()), inst);
            }
        }
        
        // Invalidate expressions killed by stores
        if (inst_view.opcode() == vj::IROpcodeEnum::Store && cfg.handle_loads) {
            // Conservative: invalidate all loads
            // A more precise analysis would track which loads are affected
            avail_expr_clear(avail);
        }
        
        inst = next;
    }
    
    avail_expr_destroy(avail);
    
    if (stats_out) {
        *stats_out = stats;
    }
    
    return changed;
}

bool cse_local(IRFunction* func, const CSEConfig* config, CSEStats* stats_out) {
    if (!func) return false;
    
    CSEStats total = {};
    bool changed = false;
    
    IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
    while (block) {
        CSEStats block_stats = {};
        if (cse_local_block(block, config, &block_stats)) {
            changed = true;
            total.expressions_eliminated += block_stats.expressions_eliminated;
            total.instructions_removed += block_stats.instructions_removed;
            total.memory_ops_eliminated += block_stats.memory_ops_eliminated;
        }
        block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
    }
    
    if (stats_out) {
        *stats_out = total;
    }
    
    return changed;
}

// ============================================================================
// Global CSE
// ============================================================================

static void replace_all_uses_in_function(IRValue* old_val, IRValue* new_val, 
                                          IRFunction* func) {
    if (!old_val || !new_val || !func) return;
    
    IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
    while (block) {
        replace_all_uses(old_val, new_val, block);
        block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
    }
}

bool cse_global(IRFunction* func, const CSEConfig* config, CSEStats* stats_out) {
    if (!func) return false;

    CSEConfig const cfg = config ? *config : cse_default_config();
    CSEStats stats = {};
    bool changed = false;
    
    // Simple global CSE: iterate over all instruction pairs
    // A more sophisticated version would use dominator-based analysis
    
    AvailableExpressions* avail = avail_expr_create(cfg.max_expressions);
    if (!avail) return false;
    
    // First pass: collect all expressions from all blocks
    IRBasicBlock* block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            if (cse_is_candidate(inst)) {
                if (inst_view.opcode() == vj::IROpcodeEnum::Load && !cfg.handle_loads) {
                    inst = const_cast<IRInstruction*>(inst_view.next().raw());
                    continue;
                }
                
                ExprKey key = avail_expr_make_key(inst);
                cse_normalize_key(&key);
                
                // Only add if not already present
                if (!avail_expr_lookup(avail, &key)) {
                    avail_expr_insert(avail, &key, const_cast<IRValue*>(inst_view.result().raw()), inst);
                }
            }
            inst = const_cast<IRInstruction*>(inst_view.next().raw());
        }
        block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
    }
    
    // Second pass: eliminate redundant expressions
    block = const_cast<IRBasicBlock*>(vj::IRFunctionView{func}.first_block().raw());
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            IRInstruction* next = const_cast<IRInstruction*>(inst_view.next().raw());
            
            if (cse_is_candidate(inst)) {
                if (inst_view.opcode() == vj::IROpcodeEnum::Load && !cfg.handle_loads) {
                    inst = next;
                    continue;
                }
                
                ExprKey key = avail_expr_make_key(inst);
                cse_normalize_key(&key);

                ExprEntry const* existing = avail_expr_lookup(avail, &key);

                // Check if there's a different instruction with same expression
                if (existing && existing->def != inst && existing->value) {
                    // Replace uses and remove
                    replace_all_uses_in_function(const_cast<IRValue*>(inst_view.result().raw()), existing->value, func);
                    remove_instruction(inst, block);
                    stats.expressions_eliminated++;
                    stats.instructions_removed++;
                    changed = true;
                }
            }
            
            inst = next;
        }
        block = const_cast<IRBasicBlock*>(vj::IRBlockView{block}.next().raw());
    }
    
    avail_expr_destroy(avail);
    
    if (stats_out) {
        *stats_out = stats;
    }
    
    return changed;
}

// ============================================================================
// Main API
// ============================================================================

bool cse_function(IRFunction* func, const CSEConfig* config, CSEStats* stats_out) {
    if (!func) return false;

    CSEConfig const cfg = config ? *config : cse_default_config();

    if (cfg.local_only) {
        return cse_local(func, config, stats_out);
    }
    return cse_global(func, config, stats_out);
}

bool cse_module(IRModule* module, const CSEConfig* config, CSEStats* stats_out) {
    if (!module) return false;
    
    CSEStats total = {};
    bool changed = false;
    
    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        CSEStats func_stats = {};
        if (cse_function(func, config, &func_stats)) {
            changed = true;
            total.expressions_eliminated += func_stats.expressions_eliminated;
            total.instructions_removed += func_stats.instructions_removed;
            total.memory_ops_eliminated += func_stats.memory_ops_eliminated;
        }
        func = const_cast<IRFunction*>(vj::IRFunctionView{func}.next().raw());
    }
    
    if (stats_out) {
        *stats_out = total;
    }
    
    return changed;
}

// ============================================================================
// Debugging
// ============================================================================

void cse_print_stats(const CSEStats* stats) {
    if (!stats) {
        printf("CSE Stats: nullptr\n");
        return;
    }
    
    printf("CSE Statistics:\n");
    printf("  Expressions eliminated:  %zu\n", stats->expressions_eliminated);
    printf("  Instructions removed:    %zu\n", stats->instructions_removed);
    printf("  Memory ops eliminated:   %zu\n", stats->memory_ops_eliminated);
}

void cse_print_available(const AvailableExpressions* table) {
    if (!table) {
        printf("Available Expressions: nullptr\n");
        return;
    }
    
    printf("Available Expressions (%zu entries):\n", table->entry_count);
    
    for (size_t i = 0; i < table->bucket_count; i++) {
        ExprEntry const* entry = table->buckets[i];
        while (entry) {
            printf("  [%zu] opcode=%d, ops=%zu", i, entry->key.opcode, 
                   entry->key.operand_count);
            if (entry->value && entry->value->name) {
                printf(" -> %s", entry->value->name);
            }
            printf("\n");
            entry = entry->next;
        }
    }
}

} // namespace vj::codegen
