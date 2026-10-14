/**
 * @file lambda_opt.cpp
 * @brief Lambda-Specific Optimization Implementation
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/native_abi_signature.hpp"
#include "vj/lambda_opt.hpp"
#include "vj/inline.hpp"
#include "vj/lambda_opt_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <vector>
#define lambda_opt_default_config lambda_opt_default_config_impl
#define lambda_opt_aggressive_config lambda_opt_aggressive_config_impl
#define lambda_opt_size_config lambda_opt_size_config_impl
#define lambda_opt_context_init lambda_opt_context_init_impl
#define lambda_opt_context_free lambda_opt_context_free_impl
#define lambda_opt_analyze lambda_opt_analyze_impl
#define lambda_opt_should_inline lambda_opt_should_inline_impl
#define lambda_opt_inline_lambdas lambda_opt_inline_lambdas_impl
#define lambda_opt_inline_at_site lambda_opt_inline_at_site_impl
#define lambda_opt_optimize_captures lambda_opt_optimize_captures_impl
#define lambda_opt_find_dead_captures lambda_opt_find_dead_captures_impl
#define lambda_opt_remove_dead_captures lambda_opt_remove_dead_captures_impl
#define lambda_opt_captures_to_params lambda_opt_captures_to_params_impl
#define lambda_opt_can_lift lambda_opt_can_lift_impl
#define lambda_opt_lift_lambda lambda_opt_lift_lambda_impl
#define lambda_opt_lift_all lambda_opt_lift_all_impl
#define lambda_optimize_module lambda_optimize_module_impl
#define lambda_optimize_function lambda_optimize_function_impl
#define native_closure_bind_lower native_closure_bind_lower_impl

namespace vj::codegen {

static bool ir_value_is_kind(const IRValue* value, vj::IRValueKindEnum kind) {
    return value && vj::IRValueView{value}.kind() == kind;
}

static bool ir_value_definition_is(const IRValue* value, vj::IROpcodeEnum opcode) {
    auto const definition = vj::IRValueView{value}.definition();
    return definition && definition.opcode() == opcode;
}


// ============================================================================
// Configuration
// ============================================================================

LambdaOptConfig lambda_opt_default_config(void) {
    return LambdaOptConfig{
        // Inlining
        .enable_lambda_inline = true,
        .inline_size_threshold = 30,
        .inline_hot_lambdas = true,
        .inline_once_lambdas = true,

        // Capture optimization
        .enable_capture_opt = true,
        .eliminate_dead_captures = true,
        .promote_captures_to_params = false,
        .share_captures = false,

        // Lambda lifting
        .enable_lambda_lifting = true,
        .lift_non_capturing = true,
        .lift_single_capture = false,
        .max_captures_for_lifting = 0,

        // Analysis
        .analyze_escape = true,
        .analyze_call_graph = true,

        // Heuristics
        .small_lambda_size = 10,
        .hot_call_threshold = 5,
        .max_inline_depth = 3,
        .max_lifted_params = 6,
    };
}

LambdaOptConfig lambda_opt_aggressive_config(void) {
    return LambdaOptConfig{
        // Inlining
        .enable_lambda_inline = true,
        .inline_size_threshold = 100,
        .inline_hot_lambdas = true,
        .inline_once_lambdas = true,

        // Capture optimization
        .enable_capture_opt = true,
        .eliminate_dead_captures = true,
        .promote_captures_to_params = true,
        .share_captures = true,

        // Lambda lifting
        .enable_lambda_lifting = true,
        .lift_non_capturing = true,
        .lift_single_capture = true,
        .max_captures_for_lifting = 3,

        // Analysis
        .analyze_escape = true,
        .analyze_call_graph = true,

        // Heuristics
        .small_lambda_size = 20,
        .hot_call_threshold = 3,
        .max_inline_depth = 5,
        .max_lifted_params = 8,
    };
}

LambdaOptConfig lambda_opt_size_config(void) {
    return LambdaOptConfig{
        // Inlining
        .enable_lambda_inline = true,
        .inline_size_threshold = 5,
        .inline_hot_lambdas = false,
        .inline_once_lambdas = true,  // Only inline if called once

        // Capture optimization
        .enable_capture_opt = true,
        .eliminate_dead_captures = true,
        .promote_captures_to_params = false,
        .share_captures = false,

        // Lambda lifting
        .enable_lambda_lifting = true,
        .lift_non_capturing = true,
        .lift_single_capture = false,
        .max_captures_for_lifting = 0,

        // Analysis
        .analyze_escape = false,
        .analyze_call_graph = false,

        // Heuristics
        .small_lambda_size = 3,
        .hot_call_threshold = 100,  // Very high threshold
        .max_inline_depth = 1,
        .max_lifted_params = 4,
    };
}

// ============================================================================
// Context Management
// ============================================================================

void lambda_opt_context_init(LambdaOptContext* ctx, IRModule* module,
                              const LambdaOptConfig* config) {
    if (!ctx) return;

    memset(ctx, 0, sizeof(LambdaOptContext));
    ctx->module = module;
    ctx->config = config ? *config : lambda_opt_default_config();
}

void lambda_opt_context_free(LambdaOptContext* ctx) {
    if (!ctx) return;

    // Free lambda info list
    LambdaInfo* info = ctx->lambdas;
    while (info) {
        LambdaInfo* next = info->next;
        vj_heap_free(info->dead_captures);
        vj_heap_free(info);
        info = next;
    }

    memset(ctx, 0, sizeof(LambdaOptContext));
}

// ============================================================================
// Lambda Detection
// ============================================================================

/**
 * @brief Check if function is a lambda
 */
static bool is_lambda_function(IRFunction* func) {
    if (!func) return false;

    // Lambda functions have names like __lambda_0, __lambda_1, etc.
    return vj::IRFunctionView{func}.name().starts_with("__lambda_");
}

/**
 * @brief Count instructions in function
 */
static size_t count_instructions(IRFunction* func) {
    size_t count = 0;
    for (vj::IRBlockView block = vj::IRFunctionView{func}.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            count++;
        }
    }
    return count;
}

/**
 * @brief Count call sites for lambda
 */
static size_t count_call_sites(IRModule* module, IRFunction* lambda) {
    size_t count = 0;

    for (vj::IRFunctionView func_view = vj::IRModuleView{module}.first_function(); func_view;
         func_view = func_view.next()) {
        for (vj::IRBlockView block = func_view.first_block(); block; block = block.next()) {
            for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
                if (instr.opcode() == vj::IROpcodeEnum::Call ||
                    instr.opcode() == vj::IROpcodeEnum::Closure) {
                    // Check if calling our lambda
                    if (instr.call_function() &&
                        instr.call_function().name() == vj::IRFunctionView{lambda}.name()) {
                        count++;
                    }
                }
            }
        }
    }

    return count;
}

/**
 * @brief Check if lambda is pure (no side effects)
 */
static bool is_pure_lambda(IRFunction* lambda) {
    if (!lambda) return false;

    for (vj::IRBlockView block = vj::IRFunctionView{lambda}.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            // Side-effecting operations
            switch (instr.opcode()) {
                case vj::IROpcodeEnum::Store:
                case vj::IROpcodeEnum::StoreCapture:
                case vj::IROpcodeEnum::Call:  // Assume calls have side effects
                    return false;
                default:
                    break;
            }
        }
    }

    return true;
}

/**
 * @brief Check if lambda escapes (stored in heap, passed to other functions, etc.)
 */
static bool lambda_escapes(IRModule* module, IRFunction* lambda) {
    if (!lambda) return false;

    for (vj::IRFunctionView func_view = vj::IRModuleView{module}.first_function(); func_view;
         func_view = func_view.next()) {
        for (vj::IRBlockView block = func_view.first_block(); block; block = block.next()) {
            for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
                // Check for stores to memory
                if (instr.opcode() == vj::IROpcodeEnum::Store) {
                    // If storing the lambda, it escapes (check first operand)
                    auto const operands = instr.operands();
                    if (!operands.empty() && operands[0] &&
                        vj::IRValueView{operands[0]}.name() == vj::IRFunctionView{lambda}.name()) {
                        return true;
                    }
                }

                // Check for calls passing lambda as argument
                if (instr.opcode() == vj::IROpcodeEnum::Call) {
                    for (IRValue* arg : instr.call_arguments()) {
                        if (arg && vj::IRValueView{arg}.name() == vj::IRFunctionView{lambda}.name()) {
                            return true;
                        }
                    }
                }
            }
        }
    }

    return false;
}

/**
 * @brief Check if lambda is recursive (calls itself directly)
 */
static bool is_recursive_lambda(IRFunction* lambda) {
    if (!lambda) return false;

    for (vj::IRBlockView block = vj::IRFunctionView{lambda}.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            vj::IRValueView const function = instr.call_function();
            if (instr.opcode() == vj::IROpcodeEnum::Call && function) {
                // Name-based check for self-call
                if (function.kind() == vj::IRValueKindEnum::Function &&
                    function.name() == vj::IRFunctionView{lambda}.name()) {
                    return true;
                }
            }
        }
    }

    return false;
}

// ============================================================================
// Lambda Analysis
// ============================================================================

bool lambda_opt_analyze(LambdaOptContext* ctx) {
    if (!ctx || !ctx->module) return false;

    // Scan for lambda functions
    for (vj::IRFunctionView func_view = vj::IRModuleView{ctx->module}.first_function();
         func_view; func_view = func_view.next()) {
        IRFunction* func = const_cast<IRFunction*>(func_view.raw());
        if (!is_lambda_function(func)) continue;

        // Create lambda info
        LambdaInfo* info = static_cast<LambdaInfo*>(vj_heap_calloc(1, sizeof(LambdaInfo)));
        if (!info) continue;

        info->lambda_func = func;
        info->name = const_cast<char*>(func_view.name().data());
        info->instruction_count = count_instructions(func);
        info->capture_count = func->capture_count;
        info->call_count = count_call_sites(ctx->module, func);
        info->is_hot = info->call_count >= ctx->config.hot_call_threshold;
        info->is_pure = is_pure_lambda(func);
        info->escapes = ctx->config.analyze_escape ? lambda_escapes(ctx->module, func) : true;
        info->recursive = is_recursive_lambda(func);

        // Add to list
        info->next = ctx->lambdas;
        ctx->lambdas = info;
        ctx->lambda_count++;
    }

    return true;
}

// ============================================================================
// Lambda Inlining
// ============================================================================

bool lambda_opt_should_inline(const LambdaOptContext* ctx, const LambdaInfo* info) {
    if (!ctx || !info || !ctx->config.enable_lambda_inline) return false;

    // Inline if called only once
    if (ctx->config.inline_once_lambdas && info->call_count == 1) {
        return true;
    }

    // Inline small lambdas
    if (info->instruction_count <= ctx->config.small_lambda_size) {
        return true;
    }

    // Inline hot lambdas
    if (ctx->config.inline_hot_lambdas && info->is_hot &&
        info->instruction_count <= ctx->config.inline_size_threshold) {
        return true;
    }

    return false;
}

bool lambda_opt_inline_at_site(LambdaOptContext* ctx, IRFunction* lambda,
                                IRInstruction* call_instr) {
    if (!ctx || !lambda || !call_instr) return false;
    if (call_instr->opcode != IR_CALL) return false;

    // Check inline depth to prevent excessive inlining
    if (ctx->current_inline_depth >= ctx->config.max_inline_depth) {
        return false;
    }

    // Use the existing inline infrastructure
    ctx->current_inline_depth++;
    bool const success = inline_call(call_instr, lambda);
    ctx->current_inline_depth--;

    return success;
}

size_t lambda_opt_inline_lambdas(LambdaOptContext* ctx) {
    if (!ctx) return 0;

    size_t inlined = 0;

    for (LambdaInfo const* info = ctx->lambdas; info; info = info->next) {
        if (!lambda_opt_should_inline(ctx, info)) continue;

        // Find all call sites and inline
        for (IRFunction const* func = ctx->module->first_function; func; func = func->next) {
            for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
                for (IRInstruction* instr = block->first_inst; instr; instr = instr->next) {
                    if (instr->opcode == IR_CALL && instr->call.function &&
                        instr->call.function->name && info->name &&
                        strcmp(instr->call.function->name, info->name) == 0) {
                        if (lambda_opt_inline_at_site(ctx, info->lambda_func, instr)) {
                            inlined++;
                        }
                    }
                }
            }
        }
    }

    ctx->inlined_count = inlined;
    return inlined;
}

// ============================================================================
// Capture Optimization
// ============================================================================

bool lambda_opt_find_dead_captures(LambdaOptContext* ctx, LambdaInfo* info) {
    if (!ctx || !info || !info->lambda_func) return false;

    IRFunction const* lambda = info->lambda_func;
    vj::IRFunctionView const lambda_view{lambda};
    if (lambda_view.capture_count() == 0) return false;

    // Track which captures are used
    bool* capture_used = static_cast<bool*>(vj_heap_calloc(lambda_view.capture_count(), sizeof(bool)));
    if (!capture_used) return false;

    // Scan all instructions for capture loads
    for (vj::IRBlockView block = lambda_view.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView instr = block.first_instruction(); instr; instr = instr.next()) {
            if (instr.opcode() == vj::IROpcodeEnum::LoadCapture) {
                // Capture index is in first operand (as a constant value)
                auto const operands = instr.operands();
                if (!operands.empty() && operands[0] &&
                    vj::IRValueView{operands[0]}.is_constant()) {
                    size_t const index = static_cast<size_t>(vj::IRValueView{operands[0]}.constant_int());
                    if (index < lambda_view.capture_count()) {
                        capture_used[index] = true;
                    }
                }
            }
        }
    }

    // Find dead captures
    size_t dead_count = 0;
    for (size_t i = 0; i < lambda_view.capture_count(); i++) {
        if (!capture_used[i]) dead_count++;
    }

    if (dead_count > 0) {
        info->dead_captures = static_cast<decltype(info->dead_captures)>(vj_heap_alloc(dead_count * sizeof(size_t)));
        if (info->dead_captures) {
            size_t j = 0;
            for (size_t i = 0; i < lambda_view.capture_count(); i++) {
                if (!capture_used[i]) {
                    info->dead_captures[j++] = i;
                }
            }
            info->dead_capture_count = dead_count;
        }
    }

    vj_heap_free(capture_used);
    return dead_count > 0;
}

bool lambda_opt_remove_dead_captures(LambdaOptContext* ctx, IRFunction* lambda,
                                      const size_t* dead_captures, size_t count) {
    if (!ctx || !lambda || !dead_captures || count == 0) return false;
    if (count >= lambda->capture_count) return false;  // Can't remove all captures

    // Create mapping from old capture indices to new indices
    vj::IRFunctionView const lambda_view{lambda};
    size_t const new_capture_count = lambda_view.capture_count() - count;
    int* index_map = static_cast<int*>(vj_heap_alloc(lambda_view.capture_count() * sizeof(int)));
    if (!index_map) return false;

    // Initialize mapping (-1 means dead/removed)
    for (size_t i = 0; i < lambda_view.capture_count(); i++) {
        index_map[i] = (int)i;  // Default: keep same index
    }

    // Mark dead captures
    for (size_t i = 0; i < count; i++) {
        if (dead_captures[i] < lambda_view.capture_count()) {
            index_map[dead_captures[i]] = -1;
        }
    }

    // Compute new indices (shift down)
    size_t new_idx = 0;
    for (size_t i = 0; i < lambda_view.capture_count(); i++) {
        if (index_map[i] != -1) {
            index_map[i] = (int)new_idx++;
        }
    }

    // Update capture indices in LOAD_CAPTURE/STORE_CAPTURE instructions
    for (vj::IRBlockView block = lambda_view.first_block(); block; block = block.next()) {
        for (IRInstruction* instr = const_cast<IRInstruction*>(block.first_instruction().raw());
             instr; instr = instr->next) {
            vj::IRInstructionView const instr_view{instr};
            auto const operands = instr_view.operands();
            if ((instr_view.opcode() == vj::IROpcodeEnum::LoadCapture ||
                 instr_view.opcode() == vj::IROpcodeEnum::StoreCapture) &&
                !operands.empty() && operands[0] &&
                vj::IRValueView{operands[0]}.is_constant()) {
                int64_t const old_idx = vj::IRValueView{operands[0]}.constant_int();
                if (old_idx >= 0 && static_cast<size_t>(old_idx) < lambda_view.capture_count()) {
                    int const new_capture_idx = index_map[old_idx];
                    if (new_capture_idx == -1) {
                        // This shouldn't happen if dead_captures is accurate,
                        // but convert to NOP for safety
                        instr->opcode = IR_NOP;
                    } else {
                        // Update to new index
                        instr->operands[0]->constant.i = new_capture_idx;
                    }
                }
            }
        }
    }

    // Update function's capture count
    lambda->capture_count = new_capture_count;

    vj_heap_free(index_map);
    return true;
}

size_t lambda_opt_optimize_captures(LambdaOptContext* ctx, LambdaInfo* info) {
    if (!ctx || !info || !ctx->config.enable_capture_opt) return 0;

    size_t eliminated = 0;

    // Find dead captures
    if (ctx->config.eliminate_dead_captures && lambda_opt_find_dead_captures(ctx, info)) {
        if (lambda_opt_remove_dead_captures(ctx, info->lambda_func,
                                             info->dead_captures, info->dead_capture_count)) {
            eliminated = info->dead_capture_count;
        }
    }

    // NOTE: Other capture optimizations (e.g., share_captures) not yet implemented.
    // - share_captures (sharing captures across lambdas with same parent scope)

    // Convert captures to parameters if enabled
    if (ctx->config.promote_captures_to_params && info->capture_count > 0) {
        if (lambda_opt_captures_to_params(ctx, info->lambda_func)) {
            // Captures are now parameters, consider them "eliminated"
            eliminated += info->capture_count;
        }
    }

    return eliminated;
}

bool lambda_opt_captures_to_params(LambdaOptContext* ctx, IRFunction* lambda) {
    if (!ctx || !lambda) return false;
    if (lambda->capture_count == 0) return true;  // Nothing to convert

    // Check if within parameter limit
    vj::IRFunctionView const lambda_view{lambda};
    size_t const new_param_count = lambda_view.param_count() + lambda_view.capture_count();
    if (new_param_count > ctx->config.max_lifted_params) {
        return false;
    }

    // Create new parameter array
    IRValue** new_params = static_cast<IRValue**>(vj_heap_calloc(new_param_count, sizeof(IRValue*)));
    if (!new_params) return false;

    // Copy existing parameters
    auto const parameters = lambda_view.parameters();
    for (size_t i = 0; i < lambda_view.param_count(); i++) {
        new_params[i] = parameters[i];
    }

    // Create parameters for each capture
    for (size_t i = 0; i < lambda_view.capture_count(); i++) {
        IRType* cap_type = ir_type_create_primitive(IR_TYPE_I64);  // Default type
        char name_buf[32];
        snprintf(name_buf, sizeof(name_buf), "__cap_%zu", i);
        IRValue* cap_param = ir_value_create_register(cap_type, name_buf);
        new_params[lambda_view.param_count() + i] = cap_param;
    }

    // Replace IR_LOAD_CAPTURE with parameter references
    for (vj::IRBlockView block = lambda_view.first_block(); block; block = block.next()) {
        for (IRInstruction* inst = const_cast<IRInstruction*>(block.first_instruction().raw());
             inst; inst = inst->next) {
            vj::IRInstructionView const inst_view{inst};
            auto const operands = inst_view.operands();
            if (inst_view.opcode() == vj::IROpcodeEnum::LoadCapture && !operands.empty()) {
                IRValue const* idx_val = operands[0];
                if (idx_val && vj::IRValueView{idx_val}.is_constant()) {
                    int64_t const cap_idx = vj::IRValueView{idx_val}.constant_int();
                    if (cap_idx >= 0 && static_cast<size_t>(cap_idx) < lambda_view.capture_count()) {
                        // Convert to copy from corresponding parameter
                        size_t const param_idx = lambda_view.param_count() + cap_idx;
                        inst->opcode = IR_COPY;
                        inst->operands[0] = new_params[param_idx];
                        inst->operand_count = 1;
                    }
                }
            }
        }
    }

    // Update the parameter and ABI metadata together. New capture parameters
    // use the managed-value ABI; existing parameter classifications follow
    // their IRValue identities.
    if (!ir_function_replace_params(lambda, new_params, new_param_count)) {
        vj_heap_free(new_params);
        return false;
    }
    size_t const old_capture_count = lambda->capture_count;
    lambda->capture_count = 0;

    // Update call sites to pass captures as arguments
    // Find all IR_CLOSURE instructions that reference this lambda
    for (IRFunction const* func = ctx->module->first_function; func; func = func->next) {
        for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode == IR_CLOSURE) {
                    // Check if this closure creates our lambda (by name)
                    if (ir_value_is_kind(inst->call.function, vj::IRValueKindEnum::Function) &&
                        inst->call.function->name && lambda->name &&
                        strcmp(inst->call.function->name, lambda->name) == 0) {
                        // The closure instruction references this lambda
                        // Closure to regular function conversion handled elsewhere
                    }
                }

                // Update call sites to include capture arguments (by name)
                if (inst->opcode == IR_CALL &&
                    ir_value_is_kind(inst->call.function, vj::IRValueKindEnum::Function) &&
                    inst->call.function->name && lambda->name &&
                    strcmp(inst->call.function->name, lambda->name) == 0) {
                    // Need to grow args array to include captures
                    // This is a simplification - real impl would track
                    // which captures to pass from the corresponding closure
                    size_t const new_arg_count = inst->call.arg_count + old_capture_count;
                    IRValue** new_args = static_cast<IRValue**>(vj_heap_calloc(new_arg_count, sizeof(IRValue*)));
                    if (new_args) {
                        // Copy existing args
                        for (size_t i = 0; i < inst->call.arg_count; i++) {
                            new_args[i] = inst->call.args[i];
                        }
                        // Capture args would be added here from closure context
                        // For now, leave as null (caller must provide)
                        vj_heap_free(inst->call.args);
                        inst->call.args = new_args;
                        inst->call.arg_count = new_arg_count;
                    }
                }
            }
        }
    }

    return true;
}

// ============================================================================
// Lambda Lifting
// ============================================================================

bool lambda_opt_can_lift(const LambdaOptContext* ctx, const LambdaInfo* info) {
    if (!ctx || !info || !ctx->config.enable_lambda_lifting) return false;

    // Can lift if no captures
    if (ctx->config.lift_non_capturing && info->capture_count == 0) {
        return true;
    }

    // Can lift if single capture and enabled
    if (ctx->config.lift_single_capture && info->capture_count == 1) {
        return true;
    }

    // Can lift if within capture threshold
    if (info->capture_count <= ctx->config.max_captures_for_lifting) {
        return true;
    }

    return false;
}

IRFunction* lambda_opt_lift_lambda(LambdaOptContext* ctx, IRFunction* lambda) {
    if (!ctx || !lambda) return nullptr;

    // If lambda has no captures, it's already a top-level function
    if (lambda->capture_count == 0) {
        return lambda;
    }

    // Lifting converts captures to explicit parameters
    // Step 1: Calculate new parameter count (original params + captures)
    size_t const new_param_count = lambda->param_count + lambda->capture_count;

    // Check if we exceed max lifted params
    if (new_param_count > ctx->config.max_lifted_params) {
        return nullptr;
    }

    // Step 2: Create new parameter array with captures added
    IRValue** new_params = static_cast<IRValue**>(vj_heap_calloc(new_param_count, sizeof(IRValue*)));
    if (!new_params) return nullptr;

    // Copy original parameters
    for (size_t i = 0; i < lambda->param_count; i++) {
        new_params[i] = lambda->params[i];
    }

    // Add captures as new parameters
    for (size_t i = 0; i < lambda->capture_count; i++) {
        IRType* capture_type = ir_type_create_primitive(IR_TYPE_I64);  // Default type
        // Name the parameter to reflect it's a capture
        char name_buf[32];
        snprintf(name_buf, sizeof(name_buf), "__cap_%zu", i);
        IRValue* capture_param = ir_value_create_register(capture_type, name_buf);
        if (capture_param) {
            new_params[lambda->param_count + i] = capture_param;
        }
    }

    // Step 3: Update function parameters
    if (!ir_function_replace_params(lambda, new_params, new_param_count)) {
        vj_heap_free(new_params);
        return nullptr;
    }

    // Step 4: Replace IR_LOAD_CAPTURE with parameter references
    for (IRBasicBlock const* block = lambda->first_block; block; block = block->next) {
        for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_LOAD_CAPTURE && inst->operand_count > 0) {
                // Get capture index
                IRValue const* idx_val = inst->operands[0];
                if (ir_value_is_kind(idx_val, vj::IRValueKindEnum::Constant)) {
                    int64_t const capture_idx = vj::IRValueView{idx_val}.constant_int();
                    if (capture_idx >= 0 && (size_t)capture_idx < lambda->capture_count) {
                        // Convert to parameter load
                        size_t const param_idx =
                            lambda->param_count - lambda->capture_count + capture_idx;

                        // Replace with IR_NOP or IR_COPY from the new parameter
                        inst->opcode = IR_COPY;
                        inst->operands[0] = new_params[param_idx];
                        inst->operand_count = 1;
                    }
                }
            }
        }
    }

    // Step 5: Mark captures as zero (function is now capture-free)
    lambda->capture_count = 0;

    // Step 6: Update all call sites to pass captures explicitly
    // This is done by finding IR_CLOSURE instructions that create this lambda
    for (IRFunction const* func = ctx->module->first_function; func; func = func->next) {
        for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                // Check for CALL to this lambda (by name)
                if (inst->opcode == IR_CALL &&
                    ir_value_is_kind(inst->call.function, vj::IRValueKindEnum::Function) &&
                    inst->call.function->name && lambda->name &&
                    strcmp(inst->call.function->name, lambda->name) == 0) {
                    // Need to add capture arguments to call
                    // For now, this is a simplification - real impl would
                    // look up the closure instruction and extract capture values
                }
            }
        }
    }

    return lambda;
}

size_t lambda_opt_lift_all(LambdaOptContext* ctx) {
    if (!ctx) return 0;

    size_t lifted = 0;

    for (LambdaInfo const* info = ctx->lambdas; info; info = info->next) {
        if (lambda_opt_can_lift(ctx, info)) {
            if (lambda_opt_lift_lambda(ctx, info->lambda_func)) {
                lifted++;
            }
        }
    }

    ctx->lifted_count = lifted;
    return lifted;
}

// ============================================================================
// Main Entry Points
// ============================================================================

bool lambda_optimize_module(IRModule* module, const LambdaOptConfig* config) {
    if (!module) return false;

    LambdaOptContext ctx;
    lambda_opt_context_init(&ctx, module, config);

    // Analyze lambdas
    if (!lambda_opt_analyze(&ctx)) {
        lambda_opt_context_free(&ctx);
        return false;
    }

    // Run optimization passes
    if (ctx.config.enable_lambda_inline) {
        lambda_opt_inline_lambdas(&ctx);
    }

    if (ctx.config.enable_capture_opt) {
        for (LambdaInfo* info = ctx.lambdas; info; info = info->next) {
            size_t const eliminated = lambda_opt_optimize_captures(&ctx, info);
            ctx.captures_eliminated += eliminated;
        }
    }

    if (ctx.config.enable_lambda_lifting) {
        lambda_opt_lift_all(&ctx);
    }

    lambda_opt_context_free(&ctx);
    return true;
}

bool lambda_optimize_function(IRFunction* func, const LambdaOptConfig* config) {
    (void)func;    // Unused
    (void)config;  // Unused

    // For function-level optimization, we'd need the containing module
    // This is a simplified version
    return false;
}

// ============================================================================
// Native Closure Lowering (capture -> params + bind wrappers)
// ============================================================================

static IRFunction* native_find_function(IRModule* module, const char* name) {
    if (!module || !name) {
        return nullptr;
    }
    for (vj::IRFunctionView func_view = vj::IRModuleView{module}.first_function();
         func_view; func_view = func_view.next()) {
        if (func_view.name() == name) {
            return const_cast<IRFunction*>(func_view.raw());
        }
    }
    return nullptr;
}

static bool native_capture_value_is_by_reference(IRValue* val) {
    if (!val) {
        return false;
    }
    if (vj::IRValueView{val}.type().kind() == vj::IRTypeKindEnum::Ptr) {
        return true;
    }
    return false;
}

static IRValue* native_make_function_ref(const char* name, IRType* type) {
    IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!func_ref) {
        return nullptr;
    }
    func_ref->kind = IR_VALUE_FUNCTION;
    func_ref->name = name ? vj_heap_strdup(name) : nullptr;
    func_ref->type = type;
    return func_ref;
}

static void native_destroy_unlinked_function_ref(IRValue* func_ref) {
    if (!func_ref) {
        return;
    }
    vj_heap_free(func_ref->name);
    vj_heap_free(func_ref);
}

static void native_infer_capture_modes(IRModule* module, IRFunction* lambda, bool* cap_by_ref) {
    vj::IRFunctionView const lambda_view{lambda};
    if (!module || !lambda || !cap_by_ref || lambda_view.capture_count() == 0) {
        return;
    }

    for (size_t i = 0; i < lambda_view.capture_count(); i++) {
        cap_by_ref[i] = false;
    }

    for (vj::IRFunctionView func_view = vj::IRModuleView{module}.first_function(); func_view;
         func_view = func_view.next()) {
        for (vj::IRBlockView block = func_view.first_block(); block; block = block.next()) {
            for (vj::IRInstructionView inst = block.first_instruction(); inst; inst = inst.next()) {
                auto const operands = inst.operands();
                if (inst.opcode() != vj::IROpcodeEnum::Closure || operands.size() < 2) {
                    continue;
                }
                IRValue const* target = operands[0];
                if (!target || vj::IRValueView{target}.name() != lambda_view.name()) {
                    continue;
                }

                size_t const site_capture_count = operands.size() - 1;
                size_t const limit = site_capture_count < lambda_view.capture_count()
                                         ? site_capture_count
                                         : lambda_view.capture_count();
                for (size_t i = 0; i < limit; i++) {
                    if (native_capture_value_is_by_reference(operands[i + 1])) {
                        cap_by_ref[i] = true;
                    }
                }
            }
        }
    }
}

static bool native_promote_lambda_captures(IRFunction* lambda, const bool* cap_by_ref) { // NOLINT(readability-function-size): capture promotion updates coupled IR values and uses in one pass.
    vj::IRFunctionView const lambda_view{lambda};
    if (!lambda || lambda_view.capture_count() == 0) {
        return true;
    }

    size_t const user_param_count = lambda_view.param_count();
    size_t const capture_count = lambda_view.capture_count();
    size_t const new_param_count = user_param_count + capture_count;

    IRValue** new_params =
        static_cast<IRValue**>(vj_heap_calloc(new_param_count, sizeof(IRValue*)));
    if (!new_params) {
        return false;
    }

    for (size_t i = 0; i < capture_count; i++) {
        auto const capture_types = lambda_view.capture_types();
        IRType* value_type = !capture_types.empty() && capture_types[i]
                                 ? capture_types[i]
                                 : ir_type_create_primitive(IR_TYPE_I64);
        IRType* param_type =
            (cap_by_ref && cap_by_ref[i]) ? ir_type_create_pointer(value_type) : value_type;

        char name_buf[32];
        snprintf(name_buf, sizeof(name_buf), "__cap_%zu", i);
        new_params[i] = ir_value_create_register(param_type, name_buf);
        if (!new_params[i]) {
            vj_heap_free(new_params);
            return false;
        }
    }

    for (size_t i = 0; i < user_param_count; i++) {
        new_params[capture_count + i] = lambda_view.parameters()[i];
    }

    // A nested closure that captures an outer lambda's mutable value must receive
    // the promoted cell parameter itself, not the value produced by IR_LOAD_CAPTURE.
    // This preserves the same cell identity across multiple native promotion layers.
    for (vj::IRBlockView block = lambda_view.first_block(); block; block = block.next()) {
        for (vj::IRInstructionView inst = block.first_instruction(); inst; inst = inst.next()) {
            auto const operands = inst.operands();
            if (inst.opcode() != vj::IROpcodeEnum::Closure || operands.size() < 2) {
                continue;
            }
            for (size_t i = 1; i < operands.size(); ++i) {
                IRValue const* capture = operands[i];
                vj::IRInstructionView const capture_def = capture
                    ? vj::IRValueView{capture}.definition() : vj::IRInstructionView{};
                auto const def_operands = capture_def.operands();
                if (!capture || vj::IRValueView{capture}.kind() != vj::IRValueKindEnum::Register ||
                    !capture_def || capture_def.opcode() != vj::IROpcodeEnum::LoadCapture ||
                    def_operands.empty() || !def_operands[0] ||
                    !vj::IRValueView{def_operands[0]}.is_constant()) {
                    continue;
                }
                int64_t const capture_index = vj::IRValueView{def_operands[0]}.constant_int();
                if (capture_index >= 0 && (size_t)capture_index < capture_count &&
                    cap_by_ref && cap_by_ref[capture_index]) {
                    const_cast<IRInstruction*>(inst.raw())->operands[i] =
                        new_params[static_cast<size_t>(capture_index)];
                }
            }
        }
    }

    for (vj::IRBlockView block = lambda_view.first_block(); block; block = block.next()) {
        for (IRInstruction* inst = const_cast<IRInstruction*>(block.first_instruction().raw());
             inst; inst = inst->next) {
            vj::IRInstructionView const inst_view{inst};
            auto const operands = inst_view.operands();
            if (inst_view.opcode() == vj::IROpcodeEnum::LoadCapture && !operands.empty() &&
                operands[0] && vj::IRValueView{operands[0]}.is_constant()) {
                int64_t const cap_idx = vj::IRValueView{operands[0]}.constant_int();
                if (cap_idx < 0 || (size_t)cap_idx >= capture_count) {
                    continue;
                }

                IRValue* cap_param = new_params[(size_t)cap_idx];
                if (cap_by_ref && cap_by_ref[cap_idx]) {
                    inst->opcode = IR_LOAD;
                    inst->operands[0] = cap_param;
                    inst->operand_count = 1;
                    const auto cap_type_view = vj::IRTypeView{cap_param->type};
                    if (cap_param->type && cap_type_view.is_pointer() &&
                        cap_type_view.pointee_type().raw()) {
                        inst->type = const_cast<IRType*>(cap_type_view.pointee_type().raw());
                        if (inst->result) {
                            inst->result->type = inst->type;
                        }
                    }
                } else {
                    inst->opcode = IR_COPY;
                    inst->operands[0] = cap_param;
                    inst->operand_count = 1;
                    if (cap_param->type) {
                        inst->type = cap_param->type;
                        if (inst->result) {
                            inst->result->type = cap_param->type;
                        }
                    }
                }
            } else if (inst_view.opcode() == vj::IROpcodeEnum::StoreCapture && operands.size() >= 2 &&
                       operands[0] && vj::IRValueView{operands[0]}.is_constant()) {
                int64_t const cap_idx = vj::IRValueView{operands[0]}.constant_int();
                if (cap_idx < 0 || (size_t)cap_idx >= capture_count) {
                    continue;
                }

                IRValue* cap_param = new_params[(size_t)cap_idx];
                IRValue* stored_value = operands[1];
                if (cap_by_ref && cap_by_ref[cap_idx]) {
                    inst->opcode = IR_STORE;
                    inst->operands[0] = stored_value;
                    inst->operands[1] = cap_param;
                    inst->operand_count = 2;
                } else {
                    inst->opcode = IR_COPY;
                    inst->operands[0] = stored_value;
                    inst->operand_count = 1;
                    if (inst->result) {
                        inst->result->type = stored_value
                            ? stored_value->type : inst->type;
                    }
                }
            }
        }
    }

    if (!ir_function_replace_params(lambda, new_params, new_param_count)) {
        vj_heap_free(new_params);
        return false;
    }
    lambda->capture_count = 0;
    lambda->is_closure = false;
    return true;
}

static void ir_block_insert_inst_before(IRBasicBlock* block, IRInstruction* anchor,
                                        IRInstruction* new_inst) {
    if (!block || !new_inst) {
        return;
    }

    new_inst->parent = block;
    if (!anchor) {
        ir_block_append_inst(block, new_inst);
        return;
    }

    new_inst->prev = anchor->prev;
    new_inst->next = anchor;
    if (anchor->prev) {
        anchor->prev->next = new_inst;
    } else {
        block->first_inst = new_inst;
    }
    anchor->prev = new_inst;
    block->inst_count++;
}

static void ir_block_insert_inst_after(IRBasicBlock* block, IRInstruction* anchor,
                                       IRInstruction* new_inst) {
    if (!block || !anchor || !new_inst) {
        return;
    }

    new_inst->parent = block;
    new_inst->prev = anchor;
    new_inst->next = anchor->next;
    if (anchor->next) {
        anchor->next->prev = new_inst;
    } else {
        block->last_inst = new_inst;
    }
    anchor->next = new_inst;
    block->inst_count++;
}

static void ir_block_insert_release_after(IRBasicBlock* block, IRInstruction* current_inst,
                                          IRInstruction* release_call) {
    ir_block_insert_inst_after(block, current_inst, release_call);
}

static IRValue* native_coerce_capture_to_i64(IRBasicBlock* block, IRInstruction* before,
                                             IRValue* value, const char* name) {
    IRType* i64_type = ir_type_create_primitive(IR_TYPE_I64);
    if (!value || !vj::IRValueView{value}.type()) {
        return ir_value_create_const_int(0, IR_TYPE_I64);
    }
    if (vj::IRValueView{value}.type().kind() == vj::IRTypeKindEnum::I64) {
        return value;
    }

    IRInstruction* cast = ir_inst_create(IR_CAST, i64_type);
    if (!cast) {
        return ir_value_create_const_int(0, IR_TYPE_I64);
    }
    ir_inst_add_operand(cast, value);

    IRValue* result = ir_value_create_register(i64_type, name);
    if (!result) {
        return ir_value_create_const_int(0, IR_TYPE_I64);
    }
    cast->result = result;
    result->reg.def = cast;
    ir_block_insert_inst_before(block, before, cast);
    return result;
}

static IRValue* native_get_runtime_fn_ref(const char* name, IRType* type);

static IRValue* native_pack_capture_to_i64(IRBasicBlock* block, IRInstruction* before,
                                           IRValue* value, const char* name) {
    if (!value || !vj::IRValueView{value}.type()) {
        return native_coerce_capture_to_i64(block, before, value, name);
    }

    // The capture array stores value bits, not a numeric conversion. Any is
    // already an i64 storage word; IR_CAST would strip integer/bool tags.
    if (vj::IRValueView{value}.type().kind() == vj::IRTypeKindEnum::Any) return value;

    if (vj::IRValueView{value}.type().kind() != vj::IRTypeKindEnum::String) {
        return native_coerce_capture_to_i64(block, before, value, name);
    }

    IRType* i64_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType* box_param_types[] = {value->type};
    IRType* box_fn_type =
        ir_type_create_function_ex(i64_type, box_param_types, 1, false);
    IRValue* box_fn = native_get_runtime_fn_ref("vj_box_string_value", box_fn_type);
    if (!box_fn) {
        return nullptr;
    }

    IRInstruction* box_call = ir_inst_create(IR_CALL, i64_type);
    if (!box_call) {
        native_destroy_unlinked_function_ref(box_fn);
        return nullptr;
    }
    box_call->call.function = box_fn;
    box_call->call.args = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*)));
    if (!box_call->call.args) {
        native_destroy_unlinked_function_ref(box_fn);
        vj_heap_free(box_call);
        return nullptr;
    }
    box_call->call.args[0] = value;
    box_call->call.arg_count = 1;
    box_call->result = ir_value_create_register(i64_type, name);
    if (!box_call->result) {
        native_destroy_unlinked_function_ref(box_fn);
        vj_heap_free(box_call->call.args);
        vj_heap_free(box_call);
        return nullptr;
    }
    box_call->result->reg.def = box_call;
    ir_block_insert_inst_before(block, before, box_call);
    return box_call->result;
}

static IRValue* native_get_runtime_fn_ref(const char* name, IRType* type) {
    return native_make_function_ref(name, type);
}

static bool native_is_shared_capture_cell(const IRValue* value) {
    vj::IRValueView const value_view{value};
    vj::IRInstructionView const definition = value_view.definition();
    vj::IRValueView const function = definition.call_function();
    if (!value || value_view.kind() != vj::IRValueKindEnum::Register || !definition ||
        definition.opcode() != vj::IROpcodeEnum::Call || !function) {
        return false;
    }
    return function.name() == "_closure_cell_new_scoped";
}

static IRValue* native_create_shared_capture_cell(IRValue* source) {
    vj::IRValueView const source_view{source};
    vj::IRInstructionView const definition = source_view.definition();
    if (!source || source_view.kind() != vj::IRValueKindEnum::Register || !definition ||
        definition.opcode() != vj::IROpcodeEnum::Alloca || !definition.parent_block() ||
        !definition.parent_block().raw()->parent || !source_view.type()) {
        return nullptr;
    }

    IRFunction const* owner = definition.parent_block().raw()->parent;
    IRType* source_type = const_cast<IRType*>(source_view.type().raw());
    IRType* cell_fn_type = ir_type_create_function_ex(source_type, nullptr, 0, false);
    IRValue* cell_fn = native_get_runtime_fn_ref("_closure_cell_new_scoped", cell_fn_type);
    if (!cell_fn) {
        return nullptr;
    }

    IRInstruction* cell_call = ir_inst_create(IR_CALL, source_type);
    if (!cell_call) {
        native_destroy_unlinked_function_ref(cell_fn);
        return nullptr;
    }
    cell_call->call.function = cell_fn;
    cell_call->call.args = nullptr;
    cell_call->call.arg_count = 0;
    cell_call->result = ir_value_create_register(source_type, "closure.shared.cell");
    if (!cell_call->result) {
        native_destroy_unlinked_function_ref(cell_fn);
        vj_heap_free(cell_call);
        return nullptr;
    }
    cell_call->result->reg.def = cell_call;
    ir_block_prepend_inst(owner->entry_block, cell_call);
    return cell_call->result;
}

static bool native_store_destination_is_shared_capture_cell(IRFunction* function,
                                                            IRValue* destination) {
    if (!destination) {
        return false;
    }
    if (native_is_shared_capture_cell(destination)) {
        return true;
    }
    vj::IRValueView const destination_view{destination};
    if (!destination || destination_view.kind() != vj::IRValueKindEnum::Register ||
        !destination_view.type() || destination_view.type().kind() != vj::IRTypeKindEnum::Ptr ||
        destination_view.name().substr(0, 6) != "__cap_" || !function) {
        return false;
    }
    for (IRValue* param : vj::IRFunctionView{function}.parameters()) {
        if (param == destination) {
            return true;
        }
    }
    return false;
}

static bool native_rewrite_shared_capture_cell_stores(IRModule* module) {
    if (!module) {
        return false;
    }

    for (vj::IRFunctionView function_view = vj::IRModuleView{module}.first_function();
         function_view; function_view = function_view.next()) {
        IRFunction* function = const_cast<IRFunction*>(function_view.raw());
        for (vj::IRBlockView block_view = function_view.first_block(); block_view;
             block_view = block_view.next()) {
            IRBasicBlock* block = const_cast<IRBasicBlock*>(block_view.raw());
            for (IRInstruction* inst = const_cast<IRInstruction*>(block_view.first_instruction().raw());
                 inst; inst = inst->next) {
                vj::IRInstructionView const inst_view{inst};
                auto const operands = inst_view.operands();
                if (inst_view.opcode() != vj::IROpcodeEnum::Store || operands.size() < 2 ||
                    !native_store_destination_is_shared_capture_cell(function, operands[1])) {
                    continue;
                }

                IRValue* cell = operands[1];
                IRType* i64_type = ir_type_create_primitive(IR_TYPE_I64);
                IRType* params[] = {cell->type, i64_type};
                IRType* store_fn_type =
                    ir_type_create_function_ex(ir_type_create_primitive(IR_TYPE_VOID), params, 2,
                                               false);
                IRValue* store_fn =
                    native_get_runtime_fn_ref("_closure_cell_store", store_fn_type);
                if (!store_fn) {
                    return false;
                }

                IRValue* stored_value = native_coerce_capture_to_i64(
                    block, inst, operands[0], "closure.cell.value");
                IRValue** args = static_cast<IRValue**>(vj_heap_alloc(2 * sizeof(IRValue*)));
                if (!args) {
                    native_destroy_unlinked_function_ref(store_fn);
                    return false;
                }
                args[0] = cell;
                args[1] = stored_value;

                inst->opcode = IR_CALL;
                inst->type = ir_type_create_primitive(IR_TYPE_VOID);
                inst->operand_count = 0;
                inst->call.function = store_fn;
                inst->call.args = args;
                inst->call.arg_count = 2;
                inst->result = nullptr;
            }
        }
    }
    return true;
}

static void native_replace_value_in_function(IRFunction* function, IRValue* source,
                                             IRValue* replacement) {
    if (!function || !source || !replacement) {
        return;
    }
    for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            for (size_t i = 0; i < inst->operand_count; ++i) {
                if (inst->operands[i] == source) {
                    inst->operands[i] = replacement;
                }
            }
            if (inst->opcode == IR_CALL || inst->opcode == IR_CALL_INTERFACE) {
                for (size_t i = 0; i < inst->call.arg_count; ++i) {
                    if (inst->call.args && inst->call.args[i] == source) {
                        inst->call.args[i] = replacement;
                    }
                }
            }
        }
    }
}

static bool native_add_shared_cell_scope(IRFunction* owner) {
    IRType* pointer = ir_type_create_pointer(ir_type_create_primitive(IR_TYPE_I64));
    IRType* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRValue* mark_fn = native_get_runtime_fn_ref("_closure_cell_scope_mark",
        ir_type_create_function_ex(pointer, nullptr, 0, false));
    if (!mark_fn) return false;
    IRInstruction* mark = ir_inst_create(IR_CALL, pointer);
    if (!mark) {
        native_destroy_unlinked_function_ref(mark_fn);
        return false;
    }
    mark->call.function = mark_fn;
    mark->result = ir_value_create_register(pointer, "closure.lexical.mark");
    if (!mark->result) {
        native_destroy_unlinked_function_ref(mark_fn);
        vj_heap_free(mark);
        return false;
    }
    mark->result->reg.def = mark;
    // Cell promotion prepends all allocations. Mark must precede every one.
    ir_block_prepend_inst(owner->entry_block, mark);
    for (IRBasicBlock* block = owner->first_block; block; block = block->next) {
        for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_RET && inst->opcode != IR_RET_VOID) continue;
            IRType* params[] = {pointer};
            IRValue* restore_fn = native_get_runtime_fn_ref("_closure_cell_scope_restore",
                ir_type_create_function_ex(void_type, params, 1, false));
            if (!restore_fn) return false;
            IRInstruction* restore = ir_inst_create(IR_CALL, nullptr);
            if (!restore) {
                native_destroy_unlinked_function_ref(restore_fn);
                return false;
            }
            restore->call.function = restore_fn;
            restore->call.args = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*)));
            if (!restore->call.args) {
                native_destroy_unlinked_function_ref(restore_fn);
                vj_heap_free(restore);
                return false;
            }
            restore->call.args[0] = mark->result;
            restore->call.arg_count = 1;
            ir_block_insert_inst_before(block, inst, restore);
        }
    }
    return true;
}

static bool native_promote_shared_capture_cells(IRModule* module) {
    if (!module) {
        return false;
    }

    struct SharedCellEntry {
        IRFunction* owner;
        IRValue* source;
        IRValue* cell;
    };
    std::vector<SharedCellEntry> cells;

    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode != IR_CLOSURE || inst->operand_count < 2) {
                    continue;
                }
                for (size_t i = 1; i < inst->operand_count; ++i) {
                    IRValue* source = inst->operands[i];
                    if (!ir_value_is_kind(source, vj::IRValueKindEnum::Register) ||
                        !source->reg.def || !ir_value_definition_is(source, vj::IROpcodeEnum::Alloca) ||
                        !source->reg.def->parent ||
                        !source->reg.def->parent->parent) {
                        continue;
                    }

                    IRFunction* owner = source->reg.def->parent->parent;
                    IRValue* cell = nullptr;
                    for (const SharedCellEntry& entry : cells) {
                        if (entry.owner == owner && entry.source == source) {
                            cell = entry.cell;
                            break;
                        }
                    }
                    if (!cell) {
                        cell = native_create_shared_capture_cell(source);
                        if (!cell) {
                            return false;
                        }
                        cells.push_back({owner, source, cell});
                        native_replace_value_in_function(owner, source, cell);
                    }
                }
            }
        }
    }
    for (size_t i = 0; i < cells.size(); ++i) {
        bool seen = false;
        for (size_t j = 0; j < i; ++j) {
            if (cells[j].owner == cells[i].owner) { seen = true; break; }
        }
        if (!seen && !native_add_shared_cell_scope(cells[i].owner)) return false;
    }
    return true;
}

static IRValue* native_load_closure_capture_value(IRFunction* closure_owner, IRBasicBlock* block,
                                                  IRInstruction* before, IRValue* capture,
                                                  const char* name) {
    if (!closure_owner || !block || !before || !capture ||
        !ir_value_is_kind(capture, vj::IRValueKindEnum::Register) || !capture->reg.def ||
        !ir_value_definition_is(capture, vj::IROpcodeEnum::Alloca) || !capture->reg.def->parent ||
        capture->reg.def->parent->parent != closure_owner || !capture->type ||
        !vj::IRTypeView{capture->type}.is_pointer() ||
        !vj::IRTypeView{capture->type}.pointee_type().raw()) {
        return capture;
    }

    IRType* pointee_type = const_cast<IRType*>(vj::IRTypeView{capture->type}.pointee_type().raw());
    IRInstruction* load = ir_inst_create(IR_LOAD, pointee_type);
    if (!load) return capture;
    ir_inst_add_operand(load, capture);
    IRValue* loaded = ir_value_create_register(pointee_type, name);
    if (!loaded) return capture;
    load->result = loaded;
    loaded->reg.def = load;
    ir_block_insert_inst_before(block, before, load);
    return loaded;
}

static void native_promote_capture_alloca_to_entry(IRValue* value) {
    if (!value || !ir_value_is_kind(value, vj::IRValueKindEnum::Register) || !value->reg.def ||
        !ir_value_definition_is(value, vj::IROpcodeEnum::Alloca) || !value->reg.def->parent ||
        !value->reg.def->parent->parent) {
        return;
    }

    IRInstruction* alloca = value->reg.def;
    IRBasicBlock* source = alloca->parent;
    IRFunction const* function = source->parent;
    IRBasicBlock* entry = function->entry_block;
    if (!entry || source == entry) {
        return;
    }

    if (alloca->prev) {
        alloca->prev->next = alloca->next;
    } else {
        source->first_inst = alloca->next;
    }
    if (alloca->next) {
        alloca->next->prev = alloca->prev;
    } else {
        source->last_inst = alloca->prev;
    }
    if (source->inst_count > 0) {
        source->inst_count--;
    }

    alloca->prev = nullptr;
    alloca->next = nullptr;
    alloca->parent = nullptr;
    ir_block_prepend_inst(entry, alloca);
}

static bool native_function_forwards_stackless_body(IRModule* module, IRFunction* function) {
    if (!module || !function) return false;
    if (function->native_stackless_candidate) return true;
    for (IRBasicBlock* block = function->first_block; block; block = block->next) {
        for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_CALL || !inst->call.function ||
                !inst->call.function->name) {
                continue;
            }
            IRFunction* target = native_find_function(module, inst->call.function->name);
            if (target && target->native_stackless_candidate) return true;
        }
    }
    return false;
}

static bool native_expand_closure_pack(IRModule* module, IRFunction* promoted_lambda,
                                       IRInstruction* closure_inst) { // NOLINT(readability-function-size): closure-pack expansion is one coupled native-IR rewrite.
    if (!module || !promoted_lambda || !closure_inst || !closure_inst->parent) {
        return false;
    }

    IRBasicBlock* block = closure_inst->parent;
    size_t const capture_count = closure_inst->operand_count - 1;
    if (capture_count > 16) {
        return false;
    }

    IRType* i64_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType* ptr_type = ir_type_create_pointer(i64_type);
    IRType* pack_param_types[] = {ptr_type, i64_type, ptr_type, i64_type, i64_type};
    IRType* pack_fn_type =
        ir_type_create_function_ex(ptr_type, pack_param_types, 5, false);
    IRValue* pack_fn = native_get_runtime_fn_ref("_closure_pack_typed", pack_fn_type);
    if (!pack_fn) {
        return false;
    }

    uint64_t const owned_slot_mask = 0;
    IRValue* caps_array = nullptr;
    if (capture_count > 0) {
        IRType* array_type = ir_type_create_array(i64_type, capture_count);
        IRType* array_ptr = ir_type_create_pointer(array_type);
        IRInstruction* alloca = ir_inst_create(IR_ALLOCA, array_ptr);
        if (!alloca) {
            native_destroy_unlinked_function_ref(pack_fn);
            return false;
        }
        alloca->native_fixed_storage = true;
        caps_array = ir_value_create_register(array_ptr, "closure.caps");
        alloca->result = caps_array;
        caps_array->reg.def = alloca;
        ir_block_insert_inst_before(block, closure_inst, alloca);

        for (size_t i = 0; i < capture_count; i++) {
            IRValue* index = ir_value_create_const_int((int64_t)i, IR_TYPE_I64);
            IRInstruction* gep = ir_inst_create(IR_GEP, ptr_type);
            if (!gep) {
                native_destroy_unlinked_function_ref(pack_fn);
                return false;
            }
            ir_inst_add_operand(gep, caps_array);
            ir_inst_add_operand(gep, index);

            char gep_name[32];
            snprintf(gep_name, sizeof(gep_name), "closure.cap.%zu", i);
            IRValue* slot = ir_value_create_register(ptr_type, gep_name);
            gep->result = slot;
            slot->reg.def = gep;
            ir_block_insert_inst_before(block, closure_inst, gep);

            char cap_name[32];
            snprintf(cap_name, sizeof(cap_name), "closure.capval.%zu", i);
            native_promote_capture_alloca_to_entry(closure_inst->operands[i + 1]);
            IRValue* capture_value = closure_inst->operands[i + 1];
            if (!native_is_shared_capture_cell(capture_value) && capture_value && capture_value->type &&
                vj::IRTypeView{capture_value->type}.is_pointer()) {
                IRValue* initial_value = native_load_closure_capture_value(
                    block->parent, block, closure_inst, capture_value, cap_name);
                if (initial_value != capture_value) {
                    capture_value = initial_value;
                }
            }
            IRValue* cap_bits = native_pack_capture_to_i64(
                block, closure_inst, capture_value, cap_name);
            if (!cap_bits) {
                native_destroy_unlinked_function_ref(pack_fn);
                return false;
            }
            if (vj::IRValueView{cap_bits}.type().kind() == vj::IRTypeKindEnum::Any) {
                // The physical slot is one word, but this particular word is
                // tagged. Give STORE its real type so it does not unbox it.
                slot->type = ir_type_create_pointer(cap_bits->type);
                gep->type = slot->type;
            }

            IRInstruction* store = ir_inst_create(IR_STORE, nullptr);
            if (!store) {
                native_destroy_unlinked_function_ref(pack_fn);
                return false;
            }
            ir_inst_add_operand(store, cap_bits);
            ir_inst_add_operand(store, slot);
            ir_block_insert_inst_before(block, closure_inst, store);
        }
    }

    IRValue* fn_ref = native_make_function_ref(promoted_lambda->name, promoted_lambda->type);
    if (!fn_ref) {
        native_destroy_unlinked_function_ref(pack_fn);
        return false;
    }

    // `vj_closure_pack_typed` takes the raw native function entry point.  An
    // IR_CLOSURE here would already allocate an environment, causing the
    // owned pack to wrap an environment as if it were executable code.
    IRInstruction* fn_ptr = ir_inst_create(IR_LOAD_FUNC, ptr_type);
    if (!fn_ptr) {
        native_destroy_unlinked_function_ref(fn_ref);
        native_destroy_unlinked_function_ref(pack_fn);
        return false;
    }
    ir_inst_add_operand(fn_ptr, fn_ref);
    IRValue* fn_bits = ir_value_create_register(ptr_type, "closure.fn");
    fn_ptr->result = fn_bits;
    fn_bits->reg.def = fn_ptr;
    ir_block_insert_inst_before(block, closure_inst, fn_ptr);

    IRValue const* cap_count_val = ir_value_create_const_int((int64_t)capture_count, IR_TYPE_I64);
    IRValue const* caps_ptr = caps_array;
    if (!caps_ptr) {
        caps_ptr = ir_value_create_undef(ptr_type);
    }

    IRValue const* owned_mask_val =
        ir_value_create_const_int((int64_t)owned_slot_mask, IR_TYPE_I64);
    uint64_t signature = vj::native_abi_signature(promoted_lambda->type);
    if (promoted_lambda->has_await_points ||
        native_function_forwards_stackless_body(module, promoted_lambda)) {
        signature |= vj::kNativeAbiMaySuspendBit;
    }
    if (native_function_forwards_stackless_body(module, promoted_lambda)) {
        signature |= vj::kNativeAbiStacklessAsyncBit;
    }
    IRValue const* signature_val = ir_value_create_const_int(
        static_cast<int64_t>(signature), IR_TYPE_I64);
    IRValue const* const pack_args[] = {fn_bits, cap_count_val, caps_ptr, owned_mask_val, signature_val};
    IRInstruction* pack_call = ir_inst_create(IR_CALL, ptr_type);
    if (!pack_call) {
        native_destroy_unlinked_function_ref(pack_fn);
        return false;
    }
    pack_call->call.function = pack_fn;
    pack_call->call.args =
        static_cast<IRValue**>(vj_heap_alloc(5 * sizeof(IRValue*)));
    if (!pack_call->call.args) {
        native_destroy_unlinked_function_ref(pack_fn);
        vj_heap_free(pack_call);
        return false;
    }
    memcpy(reinterpret_cast<void*>(pack_call->call.args), reinterpret_cast<const void*>(pack_args),
           5 * sizeof(IRValue*));
    pack_call->call.arg_count = 5;

    IRValue* packed_closure_value = closure_inst->result;
    if (!packed_closure_value) {
        packed_closure_value = ir_value_create_register(ptr_type, "closure.discarded");
        if (!packed_closure_value) {
            native_destroy_unlinked_function_ref(pack_fn);
            vj_heap_free(pack_call->call.args);
            vj_heap_free(pack_call);
            return false;
        }
    }
    pack_call->result = packed_closure_value;
    packed_closure_value->reg.def = pack_call;
    packed_closure_value->type = ptr_type;

    ir_block_insert_inst_before(block, closure_inst, pack_call);

    // A closure with no result owner is non-escaping. Release the environment
    // immediately instead of leaving its initial pack owner alive until the
    // process-wide cleanup hook. Values with a result keep their owner for the
    // normal return/store/argument transport paths.
    if (!closure_inst->result) {
        IRType* release_param_types[] = {ptr_type};
        IRType* release_fn_type = ir_type_create_function_ex(
            ir_type_create_primitive(IR_TYPE_VOID), release_param_types, 1, false);
        IRValue* release_fn = native_get_runtime_fn_ref("_closure_release", release_fn_type);
        if (!release_fn) {
            return false;
        }
        IRInstruction* release_call = ir_inst_create(IR_CALL, nullptr);
        if (!release_call) {
            native_destroy_unlinked_function_ref(release_fn);
            return false;
        }
        release_call->call.function = release_fn;
        release_call->call.args = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*)));
        if (!release_call->call.args) {
            native_destroy_unlinked_function_ref(release_fn);
            vj_heap_free(release_call);
            return false;
        }
        release_call->call.args[0] = packed_closure_value;
        release_call->call.arg_count = 1;
        ir_block_insert_inst_before(block, closure_inst, release_call);
    }

    closure_inst->opcode = IR_NOP;
    closure_inst->operand_count = 0;
    return true;
}

static bool native_closure_value_used_only_by_call(IRModule* module, IRValue* closure_value,
                                                   IRInstruction* call) {
    if (!module || !closure_value || !call || call->opcode != IR_CALL ||
        call->call.function != closure_value) {
        return false;
    }

    size_t use_count = 0;
    IRInstruction const* only_use = nullptr;
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                for (size_t i = 0; i < inst->operand_count; ++i) {
                    if (inst->operands[i] == closure_value) {
                        use_count++;
                        only_use = inst;
                    }
                }
                if (inst->call.function == closure_value) {
                    use_count++;
                    only_use = inst;
                }
                for (size_t i = 0; i < inst->call.arg_count; ++i) {
                    if (inst->call.args && inst->call.args[i] == closure_value) {
                        use_count++;
                        only_use = inst;
                    }
                }
            }
        }
    }
    return use_count == 1 && only_use == call;
}

static IRInstruction* native_make_closure_release_call(IRValue* closure_value) {
    if (!closure_value || !closure_value->type) {
        return nullptr;
    }
    IRType* release_param_types[] = {closure_value->type};
    IRType* release_fn_type = ir_type_create_function_ex(
        ir_type_create_primitive(IR_TYPE_VOID), release_param_types, 1, false);
    IRValue* release_fn = native_get_runtime_fn_ref("_closure_release", release_fn_type);
    if (!release_fn) {
        return nullptr;
    }
    IRInstruction* release_call = ir_inst_create(IR_CALL, nullptr);
    if (!release_call) {
        native_destroy_unlinked_function_ref(release_fn);
        return nullptr;
    }
    release_call->call.function = release_fn;
    release_call->call.args = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*)));
    if (!release_call->call.args) {
        native_destroy_unlinked_function_ref(release_fn);
        vj_heap_free(release_call);
        return nullptr;
    }
    release_call->call.args[0] = closure_value;
    release_call->call.arg_count = 1;
    return release_call;
}

static IRInstruction* native_make_interface_release_call(IRValue* interface_value) {
    if (!interface_value || !interface_value->type) return nullptr;
    IRType* param_types[] = {interface_value->type};
    IRType* release_type = ir_type_create_function_ex(
        ir_type_create_primitive(IR_TYPE_VOID), param_types, 1, false);
    IRValue* release_fn = native_get_runtime_fn_ref("vj_native_interface_release", release_type);
    if (!release_fn) return nullptr;
    IRInstruction* release_call = ir_inst_create(IR_CALL, nullptr);
    if (!release_call) {
        native_destroy_unlinked_function_ref(release_fn);
        return nullptr;
    }
    release_call->call.function = release_fn;
    release_call->call.args = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*)));
    if (!release_call->call.args) {
        native_destroy_unlinked_function_ref(release_fn);
        vj_heap_free(release_call);
        return nullptr;
    }
    release_call->call.args[0] = interface_value;
    release_call->call.arg_count = 1;
    return release_call;
}

static bool native_interface_value_is_unused(IRModule* module, IRValue* value) {
    if (!module || !value) return false;
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                for (size_t i = 0; i < inst->operand_count; ++i) {
                    if (inst->operands[i] == value) return false;
                }
                if (inst->call.function == value) return false;
                for (size_t i = 0; i < inst->call.arg_count; ++i) {
                    if (inst->call.args && inst->call.args[i] == value) return false;
                }
                if (inst->opcode == IR_CALL_INTERFACE) {
                    if (inst->interface_call.receiver == value) return false;
                    for (size_t i = 0; i < inst->interface_call.arg_count; ++i) {
                        if (inst->interface_call.args && inst->interface_call.args[i] == value) {
                            return false;
                        }
                    }
                }
            }
        }
    }
    return true;
}

static bool native_release_discarded_interface_values(IRModule* module) {
    if (!module) return false;
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock* block = function->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode != IR_INTERFACE_WRAP || !inst->result ||
                    !native_interface_value_is_unused(module, inst->result)) {
                    continue;
                }
                IRInstruction* release_call = native_make_interface_release_call(inst->result);
                if (!release_call) return false;
                ir_block_insert_release_after(block, inst, release_call);
            }
        }
    }
    return true;
}

static bool native_release_discarded_callable_results(IRModule* module) {
    if (!module) {
        return false;
    }
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock* block = function->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                const auto callable_type =
                    vj::IRTypeView{inst->call.function ? inst->call.function->type : nullptr};
                const auto callable_return_type = callable_type.function_return_type();
                if (inst->opcode != IR_CALL || inst->result || !inst->call.function ||
                    !inst->call.function->type ||
                    !callable_type.is_function() || !callable_return_type ||
                    !callable_return_type.is_function()) {
                    continue;
                }
                IRType* result_type =
                    const_cast<IRType*>(callable_return_type.raw());
                IRValue* result = ir_value_create_register(result_type, "closure.discarded.return");
                if (!result) {
                    return false;
                }
                result->reg.def = inst;
                inst->result = result;
                IRInstruction* release_call = native_make_closure_release_call(result);
                if (!release_call) {
                    return false;
                }
                ir_block_insert_release_after(block, inst, release_call);
            }
        }
    }
    return true;
}

static bool native_find_local_closure_call(IRModule* module, IRValue* closure_value, // NOLINT(readability-function-size): local closure resolution follows one complete ownership/use scan.
                                           IRInstruction** out_call) {
    if (!module || !closure_value || !out_call) {
        return false;
    }

    IRInstruction const* store = nullptr;
    IRValue const* slot = nullptr;
    size_t store_count = 0;
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode == IR_STORE && inst->operand_count >= 2 &&
                    inst->operands[0] == closure_value) {
                    store = inst;
                    slot = inst->operands[1];
                    store_count++;
                } else if (inst->call.function == closure_value) {
                    return false;
                } else {
                    for (size_t i = 0; i < inst->operand_count; ++i) {
                        if (inst->operands[i] == closure_value) {
                            return false;
                        }
                    }
                    for (size_t i = 0; i < inst->call.arg_count; ++i) {
                        if (inst->call.args && inst->call.args[i] == closure_value) {
                            return false;
                        }
                    }
                }
            }
        }
    }
    if (store_count != 1 || !store || !slot ||
        !ir_value_is_kind(slot, vj::IRValueKindEnum::Register) || !slot->reg.def ||
        !ir_value_definition_is(slot, vj::IROpcodeEnum::Alloca)) {
        return false;
    }

    IRInstruction const* load = nullptr;
    IRValue const* loaded_value = nullptr;
    size_t load_count = 0;
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode == IR_LOAD && inst->operand_count >= 1 &&
                    inst->operands[0] == slot) {
                    load = inst;
                    loaded_value = inst->result;
                    load_count++;
                } else {
                    for (size_t i = 0; i < inst->operand_count; ++i) {
                        if (inst->operands[i] == slot && inst != store) {
                            return false;
                        }
                    }
                }
            }
        }
    }
    if (load_count != 1 || !load || !loaded_value) {
        return false;
    }

    IRInstruction* call = nullptr;
    size_t call_count = 0;
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->call.function == loaded_value) {
                    call = inst;
                    call_count++;
                } else {
                    for (size_t i = 0; i < inst->operand_count; ++i) {
                        if (inst->operands[i] == loaded_value) {
                            return false;
                        }
                    }
                    for (size_t i = 0; i < inst->call.arg_count; ++i) {
                        if (inst->call.args && inst->call.args[i] == loaded_value) {
                            return false;
                        }
                    }
                }
            }
        }
    }
    if (call_count != 1 || !call || call->opcode != IR_CALL) {
        return false;
    }
    *out_call = call;
    return true;
}

static bool native_release_dead_local_closures(IRModule* module) {
    if (!module) {
        return false;
    }
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode != IR_CALL || !inst->result || !inst->result->type ||
                    (!vj::IRTypeView{inst->result->type}.is_function() &&
                     !vj::IRTypeView{inst->result->type}.is_pointer())) {
                    continue;
                }
                IRInstruction* store = nullptr;
                IRValue const* slot = nullptr;
                size_t value_store_count = 0;
                for (IRFunction const* scan_function = module->first_function; scan_function;
                     scan_function = scan_function->next) {
                    for (IRBasicBlock const* scan_block = scan_function->first_block; scan_block;
                         scan_block = scan_block->next) {
                        for (IRInstruction* scan = scan_block->first_inst; scan;
                             scan = scan->next) {
                            if (scan->opcode == IR_STORE && scan->operand_count >= 2 &&
                                scan->operands[0] == inst->result) {
                                store = scan;
                                slot = scan->operands[1];
                                value_store_count++;
                            } else if (scan->call.function == inst->result) {
                                value_store_count++;
                            } else {
                                for (size_t i = 0; i < scan->operand_count; ++i) {
                                    if (scan->operands[i] == inst->result) {
                                        value_store_count++;
                                    }
                                }
                                for (size_t i = 0; i < scan->call.arg_count; ++i) {
                                    if (scan->call.args && scan->call.args[i] == inst->result) {
                                        value_store_count++;
                                    }
                                }
                            }
                        }
                    }
                }
                if (value_store_count != 1 || !store || !slot ||
                    !ir_value_is_kind(slot, vj::IRValueKindEnum::Register) || !slot->reg.def ||
                    !ir_value_definition_is(slot, vj::IROpcodeEnum::Alloca)) {
                    continue;
                }
                bool slot_escapes = false;
                for (IRFunction const* scan_function = module->first_function; scan_function;
                     scan_function = scan_function->next) {
                    for (IRBasicBlock const* scan_block = scan_function->first_block; scan_block;
                         scan_block = scan_block->next) {
                        for (IRInstruction const* scan = scan_block->first_inst; scan;
                             scan = scan->next) {
                            if (scan == store) {
                                continue;
                            }
                            for (size_t i = 0; i < scan->operand_count; ++i) {
                                if (scan->operands[i] == slot) {
                                    slot_escapes = true;
                                }
                            }
                            if (scan->call.function == slot) {
                                slot_escapes = true;
                            }
                            for (size_t i = 0; i < scan->call.arg_count; ++i) {
                                if (scan->call.args && scan->call.args[i] == slot) {
                                    slot_escapes = true;
                                }
                            }
                        }
                    }
                }
                if (slot_escapes) {
                    continue;
                }
                IRInstruction* release_call = native_make_closure_release_call(inst->result);
                if (!release_call) {
                    return false;
                }
                ir_block_insert_inst_after(store->parent, store, release_call);
            }
        }
    }
    return true;
}

static bool native_parameter_is_call_only(IRModule* module, IRFunction* function,
                                          size_t parameter_index, size_t depth = 0);

static bool native_value_is_call_only(IRModule* module, IRFunction* function, // NOLINT(readability-function-size): call-only value analysis is one complete use-def traversal.
                                      IRValue* value, size_t depth) {
    if (!module || !function || !value || depth >= 16) {
        return false;
    }

    size_t terminal_use_count = 0;
    for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_CALL_INTERFACE) {
                if (inst->interface_call.receiver == value) {
                    terminal_use_count++;
                    continue;
                }
                for (size_t i = 0; i < inst->interface_call.arg_count; ++i) {
                    if (inst->interface_call.args && inst->interface_call.args[i] == value) {
                        return false;
                    }
                }
            }
            if (inst->call.function == value) {
                terminal_use_count++;
                continue;
            }

            bool used_as_call_argument = false;
            for (size_t i = 0; i < inst->call.arg_count; ++i) {
                if (!inst->call.args || inst->call.args[i] != value) {
                    continue;
                }
                used_as_call_argument = true;
                if (!ir_value_is_kind(inst->call.function, vj::IRValueKindEnum::Function) ||
                    !inst->call.function->name) {
                    return false;
                }
                IRFunction* forwarded =
                    native_find_function(module, inst->call.function->name);
                if (!forwarded || !native_parameter_is_call_only(module, forwarded, i, depth + 1)) {
                    return false;
                }
                terminal_use_count++;
            }
            if (used_as_call_argument) {
                continue;
            }

            if (inst->opcode == IR_STORE && inst->operand_count >= 2 &&
                inst->operands[0] == value) {
                IRValue const* alias_slot = inst->operands[1];
                if (!ir_value_is_kind(alias_slot, vj::IRValueKindEnum::Register) ||
                    !alias_slot->reg.def || !ir_value_definition_is(alias_slot, vj::IROpcodeEnum::Alloca)) {
                    return false;
                }

                IRValue* alias_value = nullptr;
                size_t alias_load_count = 0;
                for (IRBasicBlock const* alias_block = function->first_block; alias_block;
                     alias_block = alias_block->next) {
                    for (IRInstruction const* alias_inst = alias_block->first_inst; alias_inst;
                         alias_inst = alias_inst->next) {
                        if (alias_inst->opcode == IR_LOAD && alias_inst->operand_count >= 1 &&
                            alias_inst->operands[0] == alias_slot) {
                            alias_value = alias_inst->result;
                            alias_load_count++;
                        } else if (alias_inst != inst) {
                            for (size_t i = 0; i < alias_inst->operand_count; ++i) {
                                if (alias_inst->operands[i] == alias_slot) {
                                    return false;
                                }
                            }
                            if (alias_inst->call.function == alias_slot) {
                                return false;
                            }
                            for (size_t i = 0; i < alias_inst->call.arg_count; ++i) {
                                if (alias_inst->call.args && alias_inst->call.args[i] == alias_slot) {
                                    return false;
                                }
                            }
                        }
                    }
                }
                if (alias_load_count != 1 || !alias_value ||
                    !native_value_is_call_only(module, function, alias_value, depth + 1)) {
                    return false;
                }
                terminal_use_count++;
                continue;
            }

            for (size_t i = 0; i < inst->operand_count; ++i) {
                if (inst->operands[i] == value) {
                    return false;
                }
            }
        }
    }
    return terminal_use_count == 1;
}

static bool native_parameter_is_call_only(IRModule* module, IRFunction* function,
                                          size_t parameter_index, size_t depth) {
    if (!module || !function || depth >= 16 || parameter_index >= function->param_count ||
        !function->params[parameter_index]) {
        return false;
    }
    IRValue const* parameter = function->params[parameter_index];
    IRInstruction const* parameter_store = nullptr;
    IRValue const* slot = nullptr;
    size_t parameter_store_count = 0;
    for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_CALL_INTERFACE) {
                if (inst->interface_call.receiver == parameter) {
                    return false;
                }
                for (size_t i = 0; i < inst->interface_call.arg_count; ++i) {
                    if (inst->interface_call.args && inst->interface_call.args[i] == parameter) {
                        return false;
                    }
                }
            }
            if (inst->opcode == IR_STORE && inst->operand_count >= 2 &&
                inst->operands[0] == parameter) {
                parameter_store = inst;
                slot = inst->operands[1];
                parameter_store_count++;
            } else if (inst->call.function == parameter) {
                return false;
            } else {
                for (size_t i = 0; i < inst->operand_count; ++i) {
                    if (inst->operands[i] == parameter) {
                        return false;
                    }
                }
                for (size_t i = 0; i < inst->call.arg_count; ++i) {
                    if (inst->call.args && inst->call.args[i] == parameter) {
                        return false;
                    }
                }
            }
        }
    }
    if (parameter_store_count != 1 || !parameter_store || !slot ||
        !ir_value_is_kind(slot, vj::IRValueKindEnum::Register) || !slot->reg.def ||
        !ir_value_definition_is(slot, vj::IROpcodeEnum::Alloca)) {
        return false;
    }

    IRValue* loaded = nullptr;
    IRInstruction const* load = nullptr;
    size_t load_count = 0;
    for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_LOAD && inst->operand_count >= 1 &&
                inst->operands[0] == slot) {
                load = inst;
                loaded = inst->result;
                load_count++;
            } else if (inst != parameter_store) {
                for (size_t i = 0; i < inst->operand_count; ++i) {
                    if (inst->operands[i] == slot) {
                        return false;
                    }
                }
                if (inst->call.function == slot) {
                    return false;
                }
                for (size_t i = 0; i < inst->call.arg_count; ++i) {
                    if (inst->call.args && inst->call.args[i] == slot) {
                        return false;
                    }
                }
            }
        }
    }
    if (load_count != 1 || !load || !loaded) {
        return false;
    }

    return native_value_is_call_only(module, function, loaded, depth + 1);
}

static bool native_value_used_only_as_call_argument(IRModule* module, IRValue* value,
                                                    IRInstruction* call) {
    if (!module || !value || !call || call->opcode != IR_CALL) {
        return false;
    }
    size_t use_count = 0;
    IRInstruction const* only_use = nullptr;
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                for (size_t i = 0; i < inst->operand_count; ++i) {
                    if (inst->operands[i] == value) {
                        use_count++;
                        only_use = inst;
                    }
                }
                if (inst->call.function == value) {
                    use_count++;
                    only_use = inst;
                }
                for (size_t i = 0; i < inst->call.arg_count; ++i) {
                    if (inst->call.args && inst->call.args[i] == value) {
                        use_count++;
                        only_use = inst;
                    }
                }
            }
        }
    }
    return use_count == 1 && only_use == call;
}

static bool native_release_non_escaping_callable_arguments(IRModule* module) {
    if (!module) {
        return false;
    }
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock* block = function->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode != IR_CALL ||
                    !ir_value_is_kind(inst->call.function, vj::IRValueKindEnum::Function) ||
                    !inst->call.function->name) {
                    continue;
                }
                IRFunction* callee = native_find_function(module, inst->call.function->name);
                if (!callee) {
                    continue;
                }
                for (size_t i = 0; i < inst->call.arg_count && i < callee->param_count; ++i) {
                    IRValue* argument = inst->call.args ? inst->call.args[i] : nullptr;
                    if (!argument || !argument->type ||
                        (!vj::IRTypeView{argument->type}.is_function() &&
                         !vj::IRTypeView{argument->type}.is_pointer()) ||
                        ir_value_definition_is(argument, vj::IROpcodeEnum::InterfaceWrap) ||
                        !native_parameter_is_call_only(module, callee, i) ||
                        !native_value_used_only_as_call_argument(module, argument, inst)) {
                        continue;
                    }
                    if (!ir_value_is_kind(argument, vj::IRValueKindEnum::Register) ||
                        !argument->reg.def || !ir_value_definition_is(argument, vj::IROpcodeEnum::Call)) {
                        continue;
                    }
                    IRInstruction* release_call = native_make_closure_release_call(argument);
                    if (!release_call) {
                        return false;
                    }
                    ir_block_insert_release_after(block, inst, release_call);
                    break;
                }
            }
        }
    }
    return true;
}

static bool native_release_non_escaping_interface_arguments(IRModule* module) {
    if (!module) {
        return false;
    }
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock* block = function->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode != IR_CALL ||
                    !ir_value_is_kind(inst->call.function, vj::IRValueKindEnum::Function) ||
                    !inst->call.function->name) {
                    continue;
                }
                IRFunction* callee = native_find_function(module, inst->call.function->name);
                if (!callee) {
                    continue;
                }
                for (size_t i = 0; i < inst->call.arg_count && i < callee->param_count; ++i) {
                    IRValue* argument = inst->call.args ? inst->call.args[i] : nullptr;
                    if (!argument || !argument->type ||
                        !vj::IRTypeView{argument->type}.is_pointer() ||
                        !ir_value_is_kind(argument, vj::IRValueKindEnum::Register) || !argument->reg.def ||
                        !ir_value_definition_is(argument, vj::IROpcodeEnum::InterfaceWrap) ||
                        !native_parameter_is_call_only(module, callee, i) ||
                        !native_value_used_only_as_call_argument(module, argument, inst)) {
                        continue;
                    }
                    IRInstruction* release_call = native_make_interface_release_call(argument);
                    if (!release_call) {
                        return false;
                    }
                    ir_block_insert_release_after(block, inst, release_call);
                    break;
                }
            }
        }
    }
    return true;
}

static bool native_release_immediately_called_closures(IRModule* module) {
    if (!module) {
        return false;
    }
    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock* block = function->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                IRInstruction const* callable_def =
                    ir_value_is_kind(inst->call.function, vj::IRValueKindEnum::Register)
                        ? vj::IRValueView{inst->call.function}.definition().raw()
                        : nullptr;
                if (inst->opcode != IR_CALL || !inst->call.function ||
                    !ir_value_is_kind(inst->call.function, vj::IRValueKindEnum::Register) || !callable_def ||
                    (callable_def->opcode != IR_CALL &&
                     (callable_def->opcode != IR_STRUCT_GET || !inst->call.function->type ||
                      !vj::IRTypeView{inst->call.function->type}.is_pointer()))) {
                    continue;
                }
                if (!native_closure_value_used_only_by_call(module, inst->call.function, inst)) {
                    continue;
                }
                IRInstruction* release_call =
                    native_make_closure_release_call(inst->call.function);
                if (!release_call) {
                    return false;
                }
                ir_block_insert_release_after(block, inst, release_call);
            }
        }
    }

    for (IRFunction const* function = module->first_function; function; function = function->next) {
        for (IRBasicBlock const* block = function->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode != IR_CALL || !inst->result || !inst->call.function ||
                    (!vj::IRTypeView{inst->result->type}.is_function() &&
                     !vj::IRTypeView{inst->result->type}.is_pointer())) {
                    continue;
                }
                IRInstruction* call = nullptr;
                if (!native_find_local_closure_call(module, inst->result, &call)) {
                    continue;
                }
                IRInstruction* release_call = native_make_closure_release_call(inst->result);
                if (!release_call) {
                    return false;
                }
                ir_block_insert_inst_after(call->parent, call, release_call);
            }
        }
    }
    return true;
}

bool native_closure_bind_lower(IRModule* module) {
    if (!module) {
        return false;
    }

    if (!native_promote_shared_capture_cells(module)) {
        return false;
    }

    for (IRFunction* lambda = module->first_function; lambda; lambda = lambda->next) {
        if (lambda->capture_count == 0) {
            continue;
        }

        bool* cap_by_ref =
            static_cast<bool*>(vj_heap_calloc(lambda->capture_count, sizeof(bool)));
        if (!cap_by_ref) {
            return false;
        }

        native_infer_capture_modes(module, lambda, cap_by_ref);
        if (!native_promote_lambda_captures(lambda, cap_by_ref)) {
            vj_heap_free(cap_by_ref);
            return false;
        }
        vj_heap_free(cap_by_ref);
    }

    if (!native_rewrite_shared_capture_cell_stores(module)) {
        return false;
    }

    for (IRFunction const* func = module->first_function; func; func = func->next) {
        for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode != IR_CLOSURE || inst->operand_count < 1) {
                    continue;
                }

                IRValue const* target = inst->operands[0];
                if (!target || !target->name) {
                    return false;
                }

                IRFunction* promoted = native_find_function(module, target->name);
                if (!promoted) {
                    return false;
                }

                if (!native_expand_closure_pack(module, promoted, inst)) {
                    return false;
                }
            }
        }
    }

    if (!native_release_dead_local_closures(module)) {
        return false;
    }
    if (!native_release_non_escaping_callable_arguments(module)) {
        return false;
    }
    if (!native_release_non_escaping_interface_arguments(module)) {
        return false;
    }
    if (!native_release_immediately_called_closures(module)) {
        return false;
    }
    if (!native_release_discarded_callable_results(module)) {
        return false;
    }
    return native_release_discarded_interface_values(module);
}

} // namespace vj::codegen
