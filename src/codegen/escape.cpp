/**
 * @file escape.cpp
 * @brief Escape Analysis Implementation
 * 
 * Implements escape analysis for stack allocation promotion
 * and scalar replacement of aggregates.
 */

#include <algorithm>
#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/escape.hpp"
#include "vj/escape_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#define escape_default_config escape_default_config_impl
#define escape_aggressive_config escape_aggressive_config_impl
#define escape_context_init escape_context_init_impl
#define escape_context_free escape_context_free_impl
#define escape_analyze_value escape_analyze_value_impl
#define escape_analyze_function escape_analyze_function_impl
#define escape_does_escape escape_does_escape_impl
#define escape_get_state escape_get_state_impl
#define escape_promote_to_stack escape_promote_to_stack_impl
#define escape_scalar_replacement escape_scalar_replacement_impl
#define escape_optimize escape_optimize_impl
#define escape_optimize_module escape_optimize_module_impl
#define escape_analyze_only escape_analyze_only_impl
#define escape_print_results escape_print_results_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

EscapeConfig escape_default_config(void) {
    return EscapeConfig{
        .analyze_arguments = true,
        .interprocedural = false,
        .enable_stack_alloc = true,
        .enable_scalar_repl = true,
        .max_alloc_size = 1024,  // 1KB max for stack
        .max_depth = 10,
    };
}

EscapeConfig escape_aggressive_config(void) {
    return EscapeConfig{
        .analyze_arguments = true,
        .interprocedural = true,
        .enable_stack_alloc = true,
        .enable_scalar_repl = true,
        .max_alloc_size = 4096,  // 4KB for stack
        .max_depth = 20,
    };
}

// ============================================================================
// Context Management
// ============================================================================

void escape_context_init(EscapeContext* ctx, IRFunction* func,
                         const EscapeConfig* config) {
    if (!ctx) return;
    
    memset(ctx, 0, sizeof(EscapeContext));
    ctx->function = func;
    ctx->config = config ? *config : escape_default_config();
    
    // Initialize value tracking
    ctx->value_capacity = 64;
    ctx->tracked_values = static_cast<decltype(ctx->tracked_values)>(vj_heap_calloc(ctx->value_capacity, sizeof(IRValue*)));
    ctx->value_states = static_cast<decltype(ctx->value_states)>(vj_heap_calloc(ctx->value_capacity, sizeof(EscapeState)));
}

void escape_context_free(EscapeContext* ctx) {
    if (!ctx) return;
    
    // Free allocation list
    AllocInfo* alloc = ctx->allocations;
    while (alloc) {
        AllocInfo* next = alloc->next;
        vj_heap_free(alloc);
        alloc = next;
    }
    
    vj_heap_free(ctx->tracked_values);
    vj_heap_free(ctx->value_states);
    
    memset(ctx, 0, sizeof(EscapeContext));
}

// ============================================================================
// Value Tracking
// ============================================================================

static void track_value(EscapeContext* ctx, IRValue* value, EscapeState state) {
    if (!ctx || !value) return;
    
    // Check if already tracked
    for (size_t i = 0; i < ctx->value_count; i++) {
        if (ctx->tracked_values[i] == value) {
            // Update to more conservative state
            ctx->value_states[i] = std::max(state, ctx->value_states[i]);
            return;
        }
    }
    
    // Add new entry
    if (ctx->value_count >= ctx->value_capacity) {
        ctx->value_capacity *= 2;
        ctx->tracked_values = static_cast<decltype(ctx->tracked_values)>(vj_heap_realloc(ctx->tracked_values,
                                      ctx->value_capacity * sizeof(IRValue*)));
        ctx->value_states = static_cast<decltype(ctx->value_states)>(vj_heap_realloc(ctx->value_states,
                                    ctx->value_capacity * sizeof(EscapeState)));
    }
    
    ctx->tracked_values[ctx->value_count] = value;
    ctx->value_states[ctx->value_count] = state;
    ctx->value_count++;
}

static EscapeState get_tracked_state(EscapeContext* ctx, IRValue* value) {
    if (!ctx || !value) return ESCAPE_UNKNOWN;
    
    for (size_t i = 0; i < ctx->value_count; i++) {
        if (ctx->tracked_values[i] == value) {
            return ctx->value_states[i];
        }
    }
    
    return ESCAPE_UNKNOWN;
}

// ============================================================================
// Allocation Tracking
// ============================================================================

static AllocInfo* find_alloc_info(EscapeContext* ctx, IRInstruction* alloc) {
    for (AllocInfo* info = ctx->allocations; info; info = info->next) {
        if (info->alloc == alloc) {
            return info;
        }
    }
    return nullptr;
}

static AllocInfo* add_alloc_info(EscapeContext* ctx, IRInstruction* alloc) {
    AllocInfo* info = static_cast<AllocInfo*>(vj_heap_calloc(1, sizeof(AllocInfo)));
    if (!info) return nullptr;
    
    info->alloc = alloc;
    info->state = ESCAPE_UNKNOWN;
    
    // Determine size if possible
    vj::IRInstructionView const alloc_view{alloc};
    if (alloc_view.opcode() == vj::IROpcodeEnum::Alloca) {
        auto const operands = alloc_view.operands();
        if (!operands.empty() && vj::IRValueView{operands[0]}.is_constant()) {
            info->size = static_cast<uint32_t>(vj::IRValueView{operands[0]}.constant_int());
        }
    }
    
    // Check if array
    if (alloc_view.opcode() == vj::IROpcodeEnum::ArrayNew) {
        info->is_array = true;
    }
    
    info->next = ctx->allocations;
    ctx->allocations = info;
    ctx->alloc_count++;
    
    return info;
}

// ============================================================================
// Escape Analysis Core
// ============================================================================

/**
 * Check if instruction causes value to escape
 */
static EscapeState check_instruction_escape(EscapeContext* ctx,
                                            IRValue* value,
                                            IRInstruction* user,
                                            uint32_t depth) {
    if (!user || depth > ctx->config.max_depth) return ESCAPE_YES;
    
    vj::IRInstructionView const user_view{user};
    auto const operands = user_view.operands();
    switch (user_view.opcode()) {
        case vj::IROpcodeEnum::Load:
            // Loading from a pointer doesn't escape the pointer
            if (!operands.empty() && operands[0] == value) {
                return ESCAPE_NO;
            }
            break;
            
        case vj::IROpcodeEnum::Store:
            // Storing TO the pointer is fine
            if (!operands.empty() && operands[0] == value) {
                return ESCAPE_NO;
            }
            // Storing the pointer value - check where
            if (operands.size() > 1 && operands[1] == value) {
                // Stored to...
                IRValue const* target = operands[0];
                if (vj::IRValueView{target}.kind() == vj::IRValueKindEnum::Global) {
                    return ESCAPE_GLOBAL;
                }
                // Stored to heap
                return ESCAPE_HEAP;
            }
            break;
            
        case vj::IROpcodeEnum::Ret:
            // Returned from function
            return ESCAPE_RETURN;
            
        case vj::IROpcodeEnum::Call:
            // Passed to function
            for (IRValue* arg : user_view.call_arguments()) {
                if (arg == value) {
                    return ESCAPE_ARG;
                }
            }
            break;
            
        case vj::IROpcodeEnum::Phi:
            // PHI just joins values, check uses of PHI result
            if (vj::IRValueView const result = user_view.result()) {
                return escape_analyze_value(ctx, const_cast<IRValue*>(result.raw()));
            }
            break;
            
        case vj::IROpcodeEnum::Gep:
        case vj::IROpcodeEnum::Add:
        case vj::IROpcodeEnum::Sub:
            // Pointer arithmetic - track the result
            if (vj::IRValueView const result = user_view.result()) {
                EscapeState const result_state = escape_analyze_value(ctx, const_cast<IRValue*>(result.raw()));
                if (result_state > ESCAPE_NO) {
                    return result_state;
                }
            }
            break;
            
        case vj::IROpcodeEnum::Cast:
        case vj::IROpcodeEnum::Trunc:
        case vj::IROpcodeEnum::Zext:
        case vj::IROpcodeEnum::Sext:
            // Cast propagates escape
            if (vj::IRValueView const result = user_view.result()) {
                return escape_analyze_value(ctx, const_cast<IRValue*>(result.raw()));
            }
            break;
            
        default:
            // Unknown use - assume escapes
            return ESCAPE_YES;
    }
    
    return ESCAPE_NO;
}

EscapeState escape_analyze_value(EscapeContext* ctx, IRValue* value) {
    if (!ctx || !value) return ESCAPE_UNKNOWN;
    
    // Check if already analyzed
    EscapeState const known = get_tracked_state(ctx, value);
    if (known != ESCAPE_UNKNOWN) {
        return known;
    }
    
    // Mark as in-progress (to handle cycles)
    track_value(ctx, value, ESCAPE_NO);
    
    EscapeState result = ESCAPE_NO;
    
    // Find all uses of this value
    vj::IRFunctionView const func_view{ctx->function};
    if (!func_view) return ESCAPE_UNKNOWN;

    for (vj::IRBlockView block = func_view.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            // Check if instruction uses our value
            for (IRValue* operand : instr.operands()) {
                if (operand == value) {
                    EscapeState const use_state = check_instruction_escape(ctx, value,
                        const_cast<IRInstruction*>(instr.raw()), 0);
                    result = std::max(use_state, result);
                    break;
                }
            }
            
            // Also check call arguments
            if (instr.opcode() == vj::IROpcodeEnum::Call) {
                for (IRValue* arg : instr.call_arguments()) {
                    if (arg == value) {
                        EscapeState const use_state = ESCAPE_ARG;
                        result = std::max(use_state, result);
                        break;
                    }
                }
            }
        }
    }

    // Update tracked state
    track_value(ctx, value, result);
    
    return result;
}

void escape_analyze_function(EscapeContext* ctx) {
    if (!ctx || !ctx->function) return;

    vj::IRFunctionView const func_view{ctx->function};

    // Find all allocation instructions
    for (vj::IRBlockView block = func_view.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            if (instr.opcode() == vj::IROpcodeEnum::Alloca ||
                instr.opcode() == vj::IROpcodeEnum::ArrayNew ||
                instr.opcode() == vj::IROpcodeEnum::StructNew) {
                add_alloc_info(ctx, const_cast<IRInstruction*>(instr.raw()));
            }
        }
    }

    // Analyze each allocation
    for (AllocInfo* info = ctx->allocations; info; info = info->next) {
        vj::IRInstructionView const alloc_view{info->alloc};
        if (vj::IRValueView const result = alloc_view.result()) {
            info->state = escape_analyze_value(ctx, const_cast<IRValue*>(result.raw()));
            
            // Check if can be stack allocated
            if (info->state == ESCAPE_NO) {
                if (info->size > 0 && info->size <= ctx->config.max_alloc_size) {
                    info->can_stack_allocate = true;
                }
            }
            
            // Count uses
            for (vj::IRBlockView block = func_view.first_block(); block; block = block.next()) {
                for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
                    for (IRValue* operand : instr.operands()) {
                        if (operand == result.raw()) {
                            if (instr.opcode() == vj::IROpcodeEnum::Load) {
                                info->load_count++;
                            } else if (instr.opcode() == vj::IROpcodeEnum::Store) {
                                info->store_count++;
                            }
                        }
                    }
                }
            }
        }
    }
}

bool escape_does_escape(EscapeContext* ctx, IRValue* value) {
    EscapeState const state = escape_analyze_value(ctx, value);
    return state > ESCAPE_NO;
}

EscapeState escape_get_state(EscapeContext* ctx, IRInstruction* alloc) {
    AllocInfo const* info = find_alloc_info(ctx, alloc);
    return info ? info->state : ESCAPE_UNKNOWN;
}

// ============================================================================
// Stack Promotion
// ============================================================================

bool escape_promote_to_stack(IRFunction* func, EscapeContext* ctx,
                             EscapeStats* stats) {
    if (!func || !ctx) return false;
    
    bool changed = false;

    for (AllocInfo const* info = ctx->allocations; info; info = info->next) {
        if (!info->can_stack_allocate) continue;
        if (!ctx->config.enable_stack_alloc) continue;
        
        IRInstruction* alloc = info->alloc;
        
        // Already a stack allocation
        if (vj::IRInstructionView{alloc}.opcode() == vj::IROpcodeEnum::Alloca) continue;
        
        // Change heap allocation to stack allocation
        // This is a simplification - real impl would need to check more
        alloc->opcode = IR_ALLOCA;
        changed = true;
        
        if (stats) {
            stats->stack_promoted++;
            stats->bytes_saved += info->size;
        }
    }

    return changed;
}

// ============================================================================
// Scalar Replacement
// ============================================================================

/**
 * Check if an aggregate can be replaced with scalars
 */
static bool can_scalar_replace(AllocInfo* info) {
    if (!info) return false;
    if (info->is_array) return false;  // Can't easily replace arrays
    if (info->state != ESCAPE_NO) return false;
    
    // Only small allocations
    if (info->size > 64) return false;  // 64 bytes max
    
    return true;
}

bool escape_scalar_replacement(IRFunction* func, EscapeContext* ctx, // NOLINT(readability-function-size): scalar replacement updates the coupled escape/alias state in one analysis pass.
                               EscapeStats* stats) {
    if (!func || !ctx) return false;
    if (!ctx->config.enable_scalar_repl) return false;
    
    bool changed = false;
    
    for (AllocInfo* info = ctx->allocations; info; info = info->next) {
        if (!can_scalar_replace(info)) continue;
        
        info->can_scalar_replace = true;
        
        // Scalar replacement: replace aggregate accesses with individual scalar values
        // For each field access pattern, create a separate scalar variable

        IRInstruction const* alloc = info->alloc;
        vj::IRInstructionView const alloc_view{alloc};
        vj::IRValueView const alloc_result = alloc_view.result();
        if (!alloc_view || !alloc_result) continue;
        
        // Track field accesses and replace with scalar values
        // We'll create a scalar for each unique offset accessed via GEP
        struct ScalarField {
            int64_t offset;
            IRValue* scalar;
        };
        
        ScalarField fields[16];
        size_t field_count = 0;
        
        // First pass: find all unique field offsets from GEP instructions
        for (vj::IRBlockView block = vj::IRFunctionView{func}.first_block(); block; block = block.next()) {
            for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
                auto const operands = instr.operands();
                if (instr.opcode() != vj::IROpcodeEnum::Gep) continue;
                if (operands.empty()) continue;
                if (operands[0] != alloc_result.raw()) continue;
                
                // Get the offset (second operand of GEP)
                int64_t offset = 0;
                if (operands.size() >= 2 && vj::IRValueView{operands[1]}.is_constant()) {
                    offset = vj::IRValueView{operands[1]}.constant_int();
                }
                
                // Check if we've seen this offset
                bool found = false;
                for (size_t f = 0; f < field_count; f++) {
                    if (fields[f].offset == offset) {
                        found = true;
                        break;
                    }
                }
                
                if (!found && field_count < 16) {
                    fields[field_count].offset = offset;
                    // Create a scalar alloca for this field
                    IRType* const field_type = const_cast<IRType*>(instr.type().raw());
                    IRInstruction* scalar_alloc = ir_inst_create(IR_ALLOCA, field_type);
                    if (scalar_alloc) {
                        // Create a register value for the result
                        scalar_alloc->result = ir_value_create_register(field_type, nullptr);
                        if (scalar_alloc->result) {
                            scalar_alloc->result->reg.def = scalar_alloc;
                        }
                        // Insert at function entry
                        if (func->first_block && func->first_block->first_inst) {
                            scalar_alloc->next = func->first_block->first_inst;
                            func->first_block->first_inst->prev = scalar_alloc;
                            func->first_block->first_inst = scalar_alloc;
                            scalar_alloc->parent = func->first_block;
                        }
                        fields[field_count].scalar = scalar_alloc->result;
                    }
                    field_count++;
                }
            }
        }

        // Second pass: replace GEP uses with scalar references
        for (vj::IRBlockView block = vj::IRFunctionView{func}.first_block(); block; block = block.next()) {
            IRInstruction const* instr = block.first_instruction().raw();
            while (instr) {
                IRInstruction const* next = instr->next;
                vj::IRInstructionView const instr_view{instr};
                auto const operands = instr_view.operands();

                if (instr_view.opcode() == vj::IROpcodeEnum::Gep && !operands.empty() &&
                    operands[0] == alloc_result.raw()) {
                    
                    int64_t offset = 0;
                    if (operands.size() >= 2 && vj::IRValueView{operands[1]}.is_constant()) {
                        offset = vj::IRValueView{operands[1]}.constant_int();
                    }
                    
                    // Find the scalar for this offset
                    IRValue* scalar = nullptr;
                    for (size_t f = 0; f < field_count; f++) {
                        if (fields[f].offset == offset) {
                            scalar = fields[f].scalar;
                            break;
                        }
                    }
                    
                    vj::IRValueView const instr_result_view = instr_view.result();
                    if (scalar && instr_result_view) {
                        IRValue* const instr_result = const_cast<IRValue*>(instr_result_view.raw());
                        // Replace all uses of GEP result with scalar
                        for (vj::IRBlockView b = vj::IRFunctionView{func}.first_block(); b; b = b.next()) {
                            for (IRInstruction const* use = b.first_instruction().raw(); use; use = use->next) {
                                auto const use_operands = vj::IRInstructionView{use}.operands();
                                for (size_t i = 0; i < use_operands.size(); i++) {
                                    if (use_operands[i] == instr_result) {
                                        const_cast<IRInstruction*>(use)->operands[i] = scalar;
                                    }
                                }
                            }
                        }
                        changed = true;
                    }
                }
                
                instr = next;
            }
        }

        if (changed && stats) {
            stats->scalars_replaced++;
        }
    }
    
    return changed;
}

// ============================================================================
// Main Entry Points
// ============================================================================

bool escape_optimize(IRFunction* func, const EscapeConfig* config,
                     EscapeStats* stats) {
    if (!func) return false;
    
    EscapeContext ctx;
    escape_context_init(&ctx, func, config);
    
    EscapeStats local_stats = {};
    
    // Analyze
    escape_analyze_function(&ctx);
    
    // Count results
    for (AllocInfo const* info = ctx.allocations; info; info = info->next) {
        local_stats.values_analyzed++;
        if (info->state == ESCAPE_NO) {
            local_stats.non_escaping++;
        } else {
            local_stats.escaping++;
        }
    }

    // Optimize
    bool changed = false;
    
    changed |= escape_promote_to_stack(func, &ctx, &local_stats);
    changed |= escape_scalar_replacement(func, &ctx, &local_stats);
    
    if (stats) *stats = local_stats;
    
    escape_context_free(&ctx);
    
    return changed;
}

bool escape_optimize_module(IRModule* module, const EscapeConfig* config,
                            EscapeStats* stats) {
    if (!module) return false;
    
    EscapeStats total_stats = {};
    bool changed = false;
    
    for (vj::IRFunctionView func_view = vj::IRModuleView{module}.first_function(); func_view;
         func_view = func_view.next()) {
        IRFunction* func = const_cast<IRFunction*>(func_view.raw());
        EscapeStats func_stats = {};
        
        if (escape_optimize(func, config, &func_stats)) {
            changed = true;
        }
        
        total_stats.values_analyzed += func_stats.values_analyzed;
        total_stats.escaping += func_stats.escaping;
        total_stats.non_escaping += func_stats.non_escaping;
        total_stats.stack_promoted += func_stats.stack_promoted;
        total_stats.scalars_replaced += func_stats.scalars_replaced;
        total_stats.bytes_saved += func_stats.bytes_saved;
    }
    
    if (stats) *stats = total_stats;
    
    return changed;
}

void escape_analyze_only(IRFunction* func, const EscapeConfig* config,
                         EscapeStats* stats) {
    if (!func) return;
    
    EscapeContext ctx;
    escape_context_init(&ctx, func, config);
    
    escape_analyze_function(&ctx);
    
    if (stats) {
        stats->values_analyzed = 0;
        stats->escaping = 0;
        stats->non_escaping = 0;

        for (AllocInfo const* info = ctx.allocations; info; info = info->next) {
            stats->values_analyzed++;
            if (info->state == ESCAPE_NO) {
                stats->non_escaping++;
            } else {
                stats->escaping++;
            }
        }
    }
    
    escape_context_free(&ctx);
}

void escape_print_results(EscapeContext* ctx, FILE* out) {
    if (!ctx || !out) return;
    
    fprintf(out, "=== Escape Analysis Results ===\n");
    std::string_view const function_name = ctx->function
        ? vj::IRFunctionView{ctx->function}.name()
        : std::string_view{"(null)"};
    fprintf(out, "Function: %.*s\n", static_cast<int>(function_name.size()), function_name.data());
    fprintf(out, "Allocations: %zu\n\n", ctx->alloc_count);

    for (AllocInfo const* info = ctx->allocations; info; info = info->next) {
        const char* state_str = "unknown";
        switch (info->state) {
            case ESCAPE_NO:     state_str = "NO_ESCAPE"; break;
            case ESCAPE_ARG:    state_str = "ARG_ESCAPE"; break;
            case ESCAPE_RETURN: state_str = "RETURN_ESCAPE"; break;
            case ESCAPE_GLOBAL: state_str = "GLOBAL_ESCAPE"; break;
            case ESCAPE_HEAP:   state_str = "HEAP_ESCAPE"; break;
            case ESCAPE_YES:    state_str = "ESCAPES"; break;
            default: break;
        }
        
        fprintf(out, "  Alloc @ %p: %s (size=%u, loads=%u, stores=%u)\n",
                (void*)info->alloc, state_str, info->size,
                info->load_count, info->store_count);
        
        if (info->can_stack_allocate) {
            fprintf(out, "    -> Can stack allocate\n");
        }
        if (info->can_scalar_replace) {
            fprintf(out, "    -> Can scalar replace\n");
        }
    }

    fprintf(out, "\n");
}

} // namespace vj::codegen
