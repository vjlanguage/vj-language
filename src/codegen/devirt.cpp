/**
 * @file devirt.cpp
 * @brief Devirtualization optimization implementation
 *
 * Implements devirtualization to convert virtual method calls into direct
 * static calls when the concrete receiver type can be determined.
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/devirt.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vj/devirt_impl.hpp"

#define class_hierarchy_create class_hierarchy_create_impl
#define class_hierarchy_destroy class_hierarchy_destroy_impl
#define class_hierarchy_add_type class_hierarchy_add_type_impl
#define class_hierarchy_find_type class_hierarchy_find_type_impl
#define type_is_subtype_of type_is_subtype_of_impl
#define type_is_monomorphic type_is_monomorphic_impl
#define type_get_concrete_subtypes type_get_concrete_subtypes_impl
#define devirt_context_create devirt_context_create_impl
#define devirt_context_destroy devirt_context_destroy_impl
#define devirt_default_config devirt_default_config_impl
#define devirt_build_hierarchy devirt_build_hierarchy_impl
#define devirt_find_call_sites devirt_find_call_sites_impl
#define devirt_analyze_call_site devirt_analyze_call_site_impl
#define devirt_cha_analyze devirt_cha_analyze_impl
#define devirt_propagate_types devirt_propagate_types_impl
#define devirt_transform_call_site devirt_transform_call_site_impl
#define devirt_insert_guard devirt_insert_guard_impl
#define devirt_optimize_module devirt_optimize_module_impl
#define devirt_optimize_function devirt_optimize_function_impl
#define devirt_get_stats devirt_get_stats_impl
#define devirt_reset_stats devirt_reset_stats_impl
#define devirt_print_report devirt_print_report_impl
#define devirtualization_pass devirtualization_pass_impl

namespace vj::codegen {


// ============================================================================
// Class Hierarchy Implementation
// ============================================================================

ClassHierarchy* class_hierarchy_create(void) {
    ClassHierarchy* hierarchy = static_cast<ClassHierarchy*>(vj_heap_calloc(1, sizeof(ClassHierarchy)));
    if (!hierarchy) {
        return nullptr;
    }

    hierarchy->type_capacity = 64;
    hierarchy->types = static_cast<TypeInfo**>(vj_heap_calloc(hierarchy->type_capacity, sizeof(TypeInfo*)));
    if (!hierarchy->types) {
        vj_heap_free(hierarchy);
        return nullptr;
    }

    // Create root "Object" type
    hierarchy->root = class_hierarchy_add_type(hierarchy, "Object", nullptr);

    return hierarchy;
}

void class_hierarchy_destroy(ClassHierarchy* hierarchy) {
    if (!hierarchy) {
        return;
    }

    for (size_t i = 0; i < hierarchy->type_count; i++) {
        TypeInfo* type = hierarchy->types[i];
        if (type) {
            vj_heap_free(type->children);
            vj_heap_free(type);
        }
    }
    vj_heap_free(hierarchy->types);
    vj_heap_free(hierarchy);
}

TypeInfo* class_hierarchy_add_type(ClassHierarchy* hierarchy, const char* name, TypeInfo* parent) {
    if (!hierarchy || !name) {
        return nullptr;
    }

    // Check capacity
    if (hierarchy->type_count >= hierarchy->type_capacity) {
        size_t const new_cap = hierarchy->type_capacity * 2;
        TypeInfo** new_types =
            static_cast<TypeInfo**>(vj_heap_realloc(hierarchy->types, new_cap * sizeof(TypeInfo*)));
        if (!new_types) {
            return nullptr;
        }
        hierarchy->types = new_types;
        hierarchy->type_capacity = new_cap;
    }

    TypeInfo* type = static_cast<TypeInfo*>(vj_heap_calloc(1, sizeof(TypeInfo)));
    if (!type) {
        return nullptr;
    }

    type->name = name;
    type->id = (uint32_t)hierarchy->type_count;
    type->parent = parent;
    type->child_capacity = 8;
    type->children = static_cast<TypeInfo**>(vj_heap_calloc(type->child_capacity, sizeof(TypeInfo*)));

    hierarchy->types[hierarchy->type_count++] = type;

    // Add to parent's children
    if (parent) {
        if (parent->child_count >= parent->child_capacity) {
            size_t const new_cap = parent->child_capacity * 2;
            TypeInfo** new_children =
                static_cast<TypeInfo**>(vj_heap_realloc(parent->children, new_cap * sizeof(TypeInfo*)));
            if (new_children) {
                parent->children = new_children;
                parent->child_capacity = new_cap;
            }
        }
        if (parent->child_count < parent->child_capacity) {
            parent->children[parent->child_count++] = type;
        }
    }

    return type;
}

TypeInfo* class_hierarchy_find_type(ClassHierarchy* hierarchy, const char* name) {
    if (!hierarchy || !name) {
        return nullptr;
    }

    for (size_t i = 0; i < hierarchy->type_count; i++) {
        if (hierarchy->types[i] && strcmp(hierarchy->types[i]->name, name) == 0) {
            return hierarchy->types[i];
        }
    }
    return nullptr;
}

bool type_is_subtype_of(const TypeInfo* subtype, const TypeInfo* supertype) {
    if (!subtype || !supertype) {
        return false;
    }
    if (subtype == supertype) {
        return true;
    }

    // Walk up the hierarchy
    const TypeInfo* current = subtype->parent;
    while (current) {
        if (current == supertype) {
            return true;
        }
        current = current->parent;
    }
    return false;
}

bool type_is_monomorphic(const TypeInfo* type) {
    if (!type) {
        return false;
    }

    // Final types are always monomorphic
    if (type->is_final) {
        return true;
    }

    // No children means monomorphic (leaf type)
    if (type->child_count == 0) {
        return true;
    }

    // Abstract types with single concrete child
    if (type->is_abstract && type->child_count == 1) {
        return type_is_monomorphic(type->children[0]);
    }

    return false;
}

/**
 * @brief Helper to collect concrete subtypes recursively
 */
static size_t collect_concrete_subtypes(const TypeInfo* type, TypeInfo** out_subtypes,
                                        size_t max_count, size_t current_count) {
    if (!type || current_count >= max_count) {
        return current_count;
    }

    // Add if concrete (not abstract)
    if (!type->is_abstract) {
        out_subtypes[current_count++] = (TypeInfo*)type;
    }

    // Recurse into children
    for (size_t i = 0; i < type->child_count && current_count < max_count; i++) {
        current_count =
            collect_concrete_subtypes(type->children[i], out_subtypes, max_count, current_count);
    }

    return current_count;
}

size_t type_get_concrete_subtypes(const TypeInfo* type, TypeInfo** out_subtypes, size_t max_count) {
    if (!type || !out_subtypes || max_count == 0) {
        return 0;
    }
    return collect_concrete_subtypes(type, out_subtypes, max_count, 0);
}

// ============================================================================
// Devirtualization Context Implementation
// ============================================================================

DevirtConfig devirt_default_config(void) {
    DevirtConfig cfg{};
    cfg.enable_cha = true;
    cfg.enable_type_prop = true;
    cfg.enable_speculative = false;  // Conservative by default
    cfg.enable_interface = true;
    cfg.max_targets = 2;
    cfg.min_frequency = 10;
    cfg.verify_transforms = true;
    return cfg;
}

DevirtContext* devirt_context_create(const DevirtConfig* config) {
    DevirtContext* ctx = static_cast<DevirtContext*>(vj_heap_calloc(1, sizeof(DevirtContext)));
    if (!ctx) {
        return nullptr;
    }

    ctx->config = config ? *config : devirt_default_config();

    ctx->hierarchy = class_hierarchy_create();
    if (!ctx->hierarchy) {
        vj_heap_free(ctx);
        return nullptr;
    }

    ctx->call_site_capacity = 128;
    ctx->call_sites = static_cast<CallSite**>(vj_heap_calloc(ctx->call_site_capacity, sizeof(CallSite*)));
    if (!ctx->call_sites) {
        class_hierarchy_destroy(ctx->hierarchy);
        vj_heap_free(ctx);
        return nullptr;
    }

    return ctx;
}

void devirt_context_destroy(DevirtContext* ctx) {
    if (!ctx) {
        return;
    }

    class_hierarchy_destroy(ctx->hierarchy);

    for (size_t i = 0; i < ctx->call_site_count; i++) {
        if (ctx->call_sites[i]) {
            vj_heap_free(ctx->call_sites[i]->binding);
            vj_heap_free(ctx->call_sites[i]);
        }
    }
    vj_heap_free(ctx->call_sites);
    vj_heap_free(ctx);
}

const DevirtStats* devirt_get_stats(const DevirtContext* ctx) {
    return ctx ? &ctx->stats : nullptr;
}

void devirt_reset_stats(DevirtContext* ctx) {
    if (ctx) {
        memset(&ctx->stats, 0, sizeof(DevirtStats));
    }
}

// ============================================================================
// Analysis Implementation
// ============================================================================

bool devirt_build_hierarchy(DevirtContext* ctx, struct IRModule* module) {
    // In a real implementation, we would:
    // 1. Scan module for class definitions
    // 2. Build parent-child relationships
    // 3. Mark final/abstract classes
    // 4. Collect method information

    // For now, hierarchy is built incrementally as we discover types
    return ctx != nullptr && module != nullptr;
}

/**
 * @brief Check if an instruction is a virtual call
 */
static bool is_virtual_call(IRInstruction* instr) {
    if (!instr) {
        return false;
    }

    // VJ interface calls carry the receiver, interface identity, and method
    // slot explicitly.  Ordinary IR_CALL instructions already have a direct
    // function value and must not enter this pass.
    return instr->opcode == IR_CALL_INTERFACE;
}

/**
 * @brief Create a call site from an instruction
 */
static CallSite* create_call_site(IRInstruction* instr, IRBasicBlock* block, IRFunction* func) {
    CallSite* site = static_cast<CallSite*>(vj_heap_calloc(1, sizeof(CallSite)));
    if (!site) {
        return nullptr;
    }

    site->call_instr = instr;
    site->block = block;
    site->caller = func;
    site->can_devirtualize = false;
    site->needs_guard = false;

    if (instr->opcode == IR_CALL_INTERFACE && instr->interface_call.receiver) {
        IRValue* receiver = instr->interface_call.receiver;
        IRInstruction* definition =
            receiver->kind == IR_VALUE_REGISTER ? receiver->reg.def : nullptr;
        if (definition && definition->opcode == IR_INTERFACE_WRAP &&
            definition->interface_wrap.methods &&
            instr->interface_call.method_index &&
            instr->interface_call.method_index->kind == IR_VALUE_CONSTANT) {
            int64_t const method_index =
                instr->interface_call.method_index->constant.i;
            if (method_index >= 0 &&
                static_cast<size_t>(method_index) < definition->interface_wrap.method_count) {
                IRValue* target = definition->interface_wrap.methods[method_index];
                if (target && target->kind == IR_VALUE_FUNCTION) {
                    site->binding = static_cast<MethodBinding*>(
                        vj_heap_calloc(1, sizeof(MethodBinding)));
                    if (site->binding) {
                        site->binding->target = nullptr;
                        site->binding->target_value = target;
                        site->binding->is_interface = true;
                        site->binding->is_virtual = true;
                        site->binding->receiver_type = nullptr;
                        site->binding->declaring_type = nullptr;
                        site->binding->signature = nullptr;
                        site->binding->name = target->name;
                    }
                }
            }
        }
    }

    return site;
}

size_t devirt_find_call_sites(DevirtContext* ctx, struct IRFunction* func) {
    if (!ctx || !func) {
        return 0;
    }

    size_t found = 0;

    // Iterate through all basic blocks
    for (vj::IRBlockView block_view = vj::IRFunctionView{func}.first_block(); block_view;
         block_view = block_view.next()) {
        IRBasicBlock* block = const_cast<IRBasicBlock*>(block_view.raw());
        // Iterate through all instructions
        for (IRInstruction* instr = const_cast<IRInstruction*>(block_view.first_instruction().raw());
             instr; instr = instr->next) {
            if (is_virtual_call(instr)) {
                // Check capacity
                if (ctx->call_site_count >= ctx->call_site_capacity) {
                    size_t const new_cap = ctx->call_site_capacity * 2;
                    CallSite** new_sites = static_cast<CallSite**>(
                        vj_heap_realloc(ctx->call_sites, new_cap * sizeof(CallSite*)));
                    if (!new_sites) {
                        continue;
                    }
                    ctx->call_sites = new_sites;
                    ctx->call_site_capacity = new_cap;
                }

                CallSite* site = create_call_site(instr, block, func);
                if (site) {
                    ctx->call_sites[ctx->call_site_count++] = site;
                    found++;
                }
            }
        }
    }

    ctx->stats.virtual_calls_found += (uint32_t)found;
    return found;
}

bool devirt_analyze_call_site(DevirtContext* ctx, CallSite* site) {
    if (!ctx || !site) {
        return false;
    }

    // A wrapper produced in the same IR unit contains the exact method value
    // selected for this call.  This is a compile-time fact, so it is safe to
    // lower without a speculative guard or runtime type assumption.
    if (ctx->config.enable_interface && site->binding && site->binding->is_interface &&
        site->binding->target_value) {
        site->can_devirtualize = true;
        site->needs_guard = false;
        ctx->stats.interface_devirts++;
        return true;
    }

    // Try CHA first
    if (ctx->config.enable_cha && devirt_cha_analyze(ctx, site)) {
        return true;
    }

    // Try type propagation
    if (ctx->config.enable_type_prop && site->inferred_type) {
        if (type_is_monomorphic(site->inferred_type)) {
            site->can_devirtualize = true;
            return true;
        }
    }

    // Try speculative devirtualization
    if (ctx->config.enable_speculative) {
        // Would need profiling data here
        site->needs_guard = true;
        site->can_devirtualize = true;
        return true;
    }

    return false;
}

bool devirt_cha_analyze(DevirtContext* ctx, CallSite* site) {
    if (!ctx || !site || !site->static_type) {
        return false;
    }

    // Check if the static type has only one concrete implementation
    if (type_is_monomorphic(site->static_type)) {
        site->can_devirtualize = true;
        site->needs_guard = false;

        // Find the single target
        TypeInfo* subtypes[1];
        if (type_get_concrete_subtypes(site->static_type, subtypes, 1) == 1) {
            site->inferred_type = subtypes[0];
        } else {
            site->inferred_type = site->static_type;
        }

        ctx->stats.cha_devirtualizations++;
        return true;
    }

    // Check number of possible targets
    TypeInfo* subtypes[8];
    size_t const count = type_get_concrete_subtypes(site->static_type, subtypes, 8);

    if (count == 1) {
        site->can_devirtualize = true;
        site->inferred_type = subtypes[0];
        ctx->stats.cha_devirtualizations++;
        return true;
    }

    if (count > ctx->config.max_targets) {
        ctx->stats.failed_multiple_targets++;
        return false;
    }

    return false;
}

bool devirt_propagate_types(DevirtContext* ctx, struct IRFunction* func) {
    if (!ctx || !func) {
        return false;
    }

    bool changed = false;

    // Forward dataflow analysis to propagate types
    // Track types from:
    // 1. Allocation sites (new Type())
    // 2. Parameter types
    // 3. Return types of called functions

    for (vj::IRBlockView block = vj::IRFunctionView{func}.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            // Check for allocation instructions
            if (instr.opcode() == vj::IROpcodeEnum::Alloca) {
                // Type is known from allocation
                // Would set instr->type_info here
                changed = true;
            }

            // Check for phi nodes - meet of incoming types
            if (instr.opcode() == vj::IROpcodeEnum::Phi) {
                // Compute meet of all incoming types
                // If all same, propagate; otherwise use common supertype
            }
        }
    }

    if (changed) {
        ctx->stats.type_prop_devirts++;
    }

    return changed;
}

// ============================================================================
// Transformation Implementation
// ============================================================================

bool devirt_transform_call_site(DevirtContext* ctx, CallSite* site) {
    if (!ctx || !site || !site->can_devirtualize) {
        return false;
    }

    IRInstruction* call = site->call_instr;
    if (!call) {
        return false;
    }

    if (site->needs_guard) {
        // Guard insertion is not implemented yet.  Do not claim a speculative
        // transformation that would silently remove the dynamic fallback.
        return false;
    }

    if (site->binding && site->binding->is_interface && site->binding->target_value &&
        call->opcode == IR_CALL_INTERFACE) {
        IRValue* target = site->binding->target_value;
        size_t const old_arg_count = call->interface_call.arg_count;
        IRValue** direct_args = static_cast<IRValue**>(
            vj_heap_alloc((old_arg_count + 1) * sizeof(IRValue*)));
        if (!direct_args) {
            return false;
        }

        IRValue* receiver = call->interface_call.receiver;
        IRInstruction* receiver_definition =
            receiver && receiver->kind == IR_VALUE_REGISTER ? receiver->reg.def : nullptr;
        if (receiver_definition && receiver_definition->opcode == IR_INTERFACE_WRAP) {
            receiver = receiver_definition->interface_wrap.concrete;
        }
        direct_args[0] = receiver;
        if (old_arg_count > 0 && call->interface_call.args) {
            memcpy(direct_args + 1, call->interface_call.args,
                   old_arg_count * sizeof(IRValue*));
        }
        vj_heap_free(call->interface_call.args);

        call->opcode = IR_CALL;
        call->call.function = target;
        call->call.args = direct_args;
        call->call.arg_count = old_arg_count + 1;
        call->call.effect = target->function_effect;
        memset(&call->interface_call, 0, sizeof(call->interface_call));
        ctx->stats.calls_devirtualized++;
        return true;
    }

    // Insert type guard if needed
    if (site->needs_guard && site->inferred_type) {
        if (!devirt_insert_guard(ctx, site, site->inferred_type)) {
            return false;
        }
        ctx->stats.guards_inserted++;
    }

    return false;
}

bool devirt_insert_guard(DevirtContext* ctx, CallSite* site, TypeInfo* expected_type) {
    // Insert a type check before the call:
    // if (receiver.type == expected_type) {
    //     direct_call();
    // } else {
    //     virtual_call();  // fallback
    // }

    // This requires:
    // 1. Split the basic block at the call
    // 2. Create a type check instruction
    // 3. Create branches for hit/miss paths
    // 4. Create a direct call in the hit path
    // 5. Keep the original virtual call in the miss path

    // For now, just return success
    return ctx != nullptr && site != nullptr && expected_type != nullptr;
}

// ============================================================================
// Module/Function Optimization
// ============================================================================

size_t devirt_optimize_function(DevirtContext* ctx, struct IRFunction* func) {
    if (!ctx || !func) {
        return 0;
    }

    size_t optimized = 0;

    // Step 1: Find all virtual call sites
    devirt_find_call_sites(ctx, func);

    // Step 2: Propagate type information
    if (ctx->config.enable_type_prop) {
        devirt_propagate_types(ctx, func);
    }

    // Step 3: Analyze and transform each call site
    for (size_t i = 0; i < ctx->call_site_count; i++) {
        CallSite* site = ctx->call_sites[i];
        if (site && site->caller == func) {
            if (devirt_analyze_call_site(ctx, site)) {
                if (devirt_transform_call_site(ctx, site)) {
                    optimized++;
                }
            }
        }
    }

    return optimized;
}

size_t devirt_optimize_module(DevirtContext* ctx, struct IRModule* module) {
    if (!ctx || !module) {
        return 0;
    }

    size_t optimized = 0;

    // Build class hierarchy from module
    devirt_build_hierarchy(ctx, module);

    // Optimize each function
    for (IRFunction* func = module->first_function; func; func = func->next) {
        optimized += devirt_optimize_function(ctx, func);
    }

    return optimized;
}

// ============================================================================
// Reporting
// ============================================================================

void devirt_print_report(const DevirtContext* ctx, FILE* out) {
    if (!ctx || !out) {
        return;
    }

    const DevirtStats* stats = &ctx->stats;

    fprintf(out, "\n=== Devirtualization Report ===\n");
    fprintf(out, "Virtual calls found:     %u\n", stats->virtual_calls_found);
    fprintf(out, "Calls devirtualized:     %u\n", stats->calls_devirtualized);
    fprintf(out, "  Via CHA:               %u\n", stats->cha_devirtualizations);
    fprintf(out, "  Via type propagation:  %u\n", stats->type_prop_devirts);
    fprintf(out, "  Speculative:           %u\n", stats->speculative_devirts);
    fprintf(out, "Guards inserted:         %u\n", stats->guards_inserted);
    fprintf(out, "Interface devirts:       %u\n", stats->interface_devirts);
    fprintf(out, "Failed (no type info):   %u\n", stats->failed_no_type_info);
    fprintf(out, "Failed (multi targets):  %u\n", stats->failed_multiple_targets);

    if (stats->virtual_calls_found > 0) {
        float const rate = 100.0F * static_cast<float>(stats->calls_devirtualized) /
                           static_cast<float>(stats->virtual_calls_found);
        fprintf(out, "Devirtualization rate:   %.1f%%\n", rate);
    }
    fprintf(out, "================================\n\n");
}

// ============================================================================
// Standalone Pass Entry Point
// ============================================================================

size_t devirtualization_pass(struct IRModule* module) {
    if (!module) {
        return 0;
    }

    DevirtContext* ctx = devirt_context_create(nullptr);
    if (!ctx) {
        return 0;
    }

    size_t const result = devirt_optimize_module(ctx, module);

    devirt_context_destroy(ctx);

    return result;
}

} // namespace vj::codegen
