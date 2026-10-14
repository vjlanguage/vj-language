/**
 * @file copy_prop.c
 * @brief Copy Propagation implementation
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/copy_prop.hpp"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "vj/copy_prop_impl.hpp"

#define copy_prop_default_config copy_prop_default_config_impl
#define copy_prop_aggressive_config copy_prop_aggressive_config_impl
#define copy_table_create copy_table_create_impl
#define copy_table_destroy copy_table_destroy_impl
#define copy_table_clear copy_table_clear_impl
#define copy_table_add copy_table_add_impl
#define copy_table_lookup copy_table_lookup_impl
#define copy_table_get_root copy_table_get_root_impl
#define copy_prop_is_copy copy_prop_is_copy_impl
#define copy_prop_get_source copy_prop_get_source_impl
#define copy_prop_build_table copy_prop_build_table_impl
#define copy_prop_replace_uses copy_prop_replace_uses_impl
#define copy_prop_function copy_prop_function_impl
#define copy_prop_module copy_prop_module_impl
#define copy_prop_print_stats copy_prop_print_stats_impl
#define copy_prop_print_table copy_prop_print_table_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

CopyPropConfig copy_prop_default_config(void) {
    CopyPropConfig cfg{};
    cfg.propagate_through_phi = false;
    cfg.propagate_constants = true;
    cfg.max_iterations = 10;
    return cfg;
}

CopyPropConfig copy_prop_aggressive_config(void) {
    CopyPropConfig cfg{};
    cfg.propagate_through_phi = true;
    cfg.propagate_constants = true;
    cfg.max_iterations = 100;
    return cfg;
}

// ============================================================================
// Copy Table Operations
// ============================================================================

static uint32_t hash_pointer(void* ptr) {
    uintptr_t val = (uintptr_t)ptr;
    val = ((val >> 16) ^ val) * 0x45d9f3b;
    val = ((val >> 16) ^ val) * 0x45d9f3b;
    val = (val >> 16) ^ val;
    return (uint32_t)val;
}

CopyTable* copy_table_create(size_t size) {
    CopyTable* table = static_cast<CopyTable*>(vj_heap_calloc(1, sizeof(CopyTable)));
    if (!table) {
        return nullptr;
    }

    table->bucket_count = size > 0 ? size : 64;
    table->buckets = static_cast<CopyEntry**>(vj_heap_calloc(table->bucket_count, sizeof(CopyEntry*)));
    if (!table->buckets) {
        vj_heap_free(table);
        return nullptr;
    }

    table->entry_count = 0;
    return table;
}

void copy_table_destroy(CopyTable* table) {
    if (!table) {
        return;
    }

    copy_table_clear(table);
    vj_heap_free(table->buckets);
    vj_heap_free(table);
}

void copy_table_clear(CopyTable* table) {
    if (!table) {
        return;
    }

    for (size_t i = 0; i < table->bucket_count; i++) {
        CopyEntry* entry = table->buckets[i];
        while (entry) {
            CopyEntry* next = entry->next;
            vj_heap_free(entry);
            entry = next;
        }
        table->buckets[i] = nullptr;
    }
    table->entry_count = 0;
}

bool copy_table_add(CopyTable* table, IRValue* dest, IRValue* source) {
    if (!table || !dest || !source) {
        return false;
    }

    uint32_t const hash = hash_pointer(dest);
    size_t const index = hash % table->bucket_count;

    // Check if already exists
    CopyEntry* entry = table->buckets[index];
    while (entry) {
        if (entry->dest == dest) {
            entry->source = source;  // Update source
            return true;
        }
        entry = entry->next;
    }

    // Create new entry
    entry = static_cast<CopyEntry*>(vj_heap_calloc(1, sizeof(CopyEntry)));
    if (!entry) {
        return false;
    }

    entry->dest = dest;
    entry->source = source;
    entry->next = table->buckets[index];
    table->buckets[index] = entry;
    table->entry_count++;

    return true;
}

IRValue* copy_table_lookup(CopyTable* table, IRValue* dest) {
    if (!table || !dest) {
        return nullptr;
    }

    uint32_t const hash = hash_pointer(dest);
    size_t const index = hash % table->bucket_count;

    CopyEntry const* entry = table->buckets[index];
    while (entry) {
        if (entry->dest == dest) {
            return entry->source;
        }
        entry = entry->next;
    }

    return nullptr;
}

IRValue* copy_table_get_root(CopyTable* table, IRValue* value) {
    if (!table || !value) {
        return value;
    }

    IRValue* current = value;
    size_t iterations = 0;
    const size_t max_chain = 100;  // Prevent infinite loops

    while (iterations < max_chain) {
        IRValue* source = copy_table_lookup(table, current);
        if (!source || source == current) {
            break;
        }
        current = source;
        iterations++;
    }

    return current;
}

// ============================================================================
// Copy Analysis
// ============================================================================

bool copy_prop_is_copy(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    // Explicit copy instruction
    auto const inst_view = vj::IRInstructionView{inst};
    auto const operands = inst_view.operands();
    if (inst_view.opcode() == vj::IROpcodeEnum::Copy) {
        return !operands.empty() && operands[0] != nullptr;
    }

    return false;
}

IRValue* copy_prop_get_source(IRInstruction* inst) {
    if (!copy_prop_is_copy(inst)) {
        return nullptr;
    }
    return vj::IRInstructionView{inst}.operands()[0];
}

CopyTable* copy_prop_build_table(IRFunction* func) {
    if (!func) {
        return nullptr;
    }

    CopyTable* table = copy_table_create(64);
    if (!table) {
        return nullptr;
    }

    // Scan all blocks for copy instructions
    IRBasicBlock const* block = vj::IRFunctionView{func}.first_block().raw();
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            IRValue* const result = const_cast<IRValue*>(inst_view.result().raw());
            if (copy_prop_is_copy(inst) && result) {
                IRValue* source = copy_prop_get_source(inst);
                if (source) {
                    copy_table_add(table, result, source);
                }
            }
            inst = const_cast<IRInstruction*>(inst_view.next().raw());
        }
        block = vj::IRBlockView{block}.next().raw();
    }

    return table;
}

// ============================================================================
// Copy Propagation
// ============================================================================

size_t copy_prop_replace_uses(IRFunction* func, CopyTable* table, CopyPropStats* stats_out) {
    if (!func || !table) {
        return 0;
    }

    size_t replaced = 0;

    IRBasicBlock const* block = vj::IRFunctionView{func}.first_block().raw();
    while (block) {
        IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
        while (inst) {
            auto const inst_view = vj::IRInstructionView{inst};
            // Replace operands
            auto const operands = inst_view.operands();
            for (size_t i = 0; i < operands.size(); i++) {
                if (operands[i]) {
                    IRValue* root = copy_table_get_root(table, operands[i]);
                    if (root != operands[i]) {
                        inst->operands[i] = root;
                        replaced++;
                    }
                }
            }

            // Replace phi values
            if (inst_view.opcode() == vj::IROpcodeEnum::Phi) {
                auto const phi_values = inst_view.phi_values();
                for (size_t i = 0; i < phi_values.size(); i++) {
                    if (phi_values[i]) {
                        IRValue* root = copy_table_get_root(table, phi_values[i]);
                        if (root != phi_values[i]) {
                            inst->phi.values[i] = root;
                            replaced++;
                            if (stats_out) {
                                stats_out->phi_copies_propagated++;
                            }
                        }
                    }
                }
            }

            // Replace call args
            if (inst_view.opcode() == vj::IROpcodeEnum::Call) {
                auto const call_arguments = inst_view.call_arguments();
                for (size_t i = 0; i < call_arguments.size(); i++) {
                    if (call_arguments[i]) {
                        IRValue* root = copy_table_get_root(table, call_arguments[i]);
                        if (root != call_arguments[i]) {
                            inst->call.args[i] = root;
                            replaced++;
                        }
                    }
                }
            }

            // Replace branch condition
            if (inst_view.opcode() == vj::IROpcodeEnum::Branch && inst_view.branch_condition()) {
                IRValue* const condition = const_cast<IRValue*>(inst_view.branch_condition().raw());
                IRValue* root = copy_table_get_root(table, condition);
                if (root != condition) {
                    inst->branch.condition = root;
                    replaced++;
                }
            }

            inst = const_cast<IRInstruction*>(inst_view.next().raw());
        }
        block = vj::IRBlockView{block}.next().raw();
    }

    if (stats_out) {
        stats_out->copies_propagated += replaced;
    }

    return replaced;
}

bool copy_prop_function(IRFunction* func, const CopyPropConfig* config, CopyPropStats* stats_out) {
    if (!func) {
        return false;
    }

    CopyPropConfig const cfg = config ? *config : copy_prop_default_config();
    CopyPropStats stats{};

    bool changed = false;
    size_t iteration = 0;

    while (iteration < cfg.max_iterations) {
        // Build copy table
        CopyTable* table = copy_prop_build_table(func);
        if (!table) {
            break;
        }

        // Replace uses
        size_t const replaced = copy_prop_replace_uses(func, table, &stats);

        copy_table_destroy(table);

        if (replaced == 0) {
            break;
        }

        changed = true;
        iteration++;
    }

    stats.iterations_used = iteration;

    if (stats_out) {
        *stats_out = stats;
    }

    return changed;
}

bool copy_prop_module(IRModule* module, const CopyPropConfig* config, CopyPropStats* stats_out) {
    if (!module) {
        return false;
    }

    CopyPropStats total{};
    bool changed = false;

    IRFunction* func = const_cast<IRFunction*>(vj::IRModuleView{module}.first_function().raw());
    while (func) {
        CopyPropStats func_stats{};
        if (copy_prop_function(func, config, &func_stats)) {
            changed = true;
            total.copies_propagated += func_stats.copies_propagated;
            total.phi_copies_propagated += func_stats.phi_copies_propagated;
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

void copy_prop_print_stats(const CopyPropStats* stats) {
    if (!stats) {
        printf("Copy Propagation Stats: NULL\n");
        return;
    }

    printf("Copy Propagation Statistics:\n");
    printf("  Copies propagated:       %zu\n", stats->copies_propagated);
    printf("  Phi copies propagated:   %zu\n", stats->phi_copies_propagated);
    printf("  Iterations used:         %zu\n", stats->iterations_used);
}

void copy_prop_print_table(const CopyTable* table) {
    if (!table) {
        printf("Copy Table: NULL\n");
        return;
    }

    printf("Copy Table (%zu entries):\n", table->entry_count);

    for (size_t i = 0; i < table->bucket_count; i++) {
        CopyEntry const* entry = table->buckets[i];
        while (entry) {
            auto const dest_view = vj::IRValueView{entry->dest};
            auto const source_view = vj::IRValueView{entry->source};
            printf("  ");
            if (!dest_view.name().empty()) {
                printf("%s", dest_view.name().data());
            } else {
                printf("v%u", dest_view.id());
            }
            printf(" <- ");
            if (!source_view.name().empty()) {
                printf("%s", source_view.name().data());
            } else if (source_view.is_constant()) {
                printf("const");
            } else {
                printf("v%u", source_view.id());
            }
            printf("\n");
            entry = entry->next;
        }
    }
}

} // namespace vj::codegen
