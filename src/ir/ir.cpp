
#include "../utils/vj_alloc.hpp"
#include "vj/workflow.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"

#include "vj/ir_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <unordered_set>

#define ir_module_create ir_module_create_impl
#define ir_module_retain ir_module_retain_impl
#define ir_module_destroy ir_module_destroy_impl
#define ir_module_register_detached_instruction ir_module_register_detached_instruction_impl
#define ir_module_register_owned_value ir_module_register_owned_value_impl
#define ir_module_set_workflow_entry ir_module_set_workflow_entry_impl
#define ir_module_workflow_entry ir_module_workflow_entry_impl
#define ir_function_create ir_function_create_impl
#define ir_function_add_param ir_function_add_param_impl
#define ir_function_replace_params ir_function_replace_params_impl
#define ir_block_create ir_block_create_impl
#define ir_block_add_successor ir_block_add_successor_impl
#define ir_inst_create ir_inst_create_impl
#define ir_block_append_inst ir_block_append_inst_impl
#define ir_block_prepend_inst ir_block_prepend_inst_impl
#define ir_inst_add_operand ir_inst_add_operand_impl
#define ir_set_current_debug_loc ir_set_current_debug_loc_impl
#define ir_value_create_register ir_value_create_register_impl
#define ir_value_create_const_int ir_value_create_const_int_impl
#define ir_value_create_const_float ir_value_create_const_float_impl
#define ir_value_create_const_string ir_value_create_const_string_impl
#define ir_value_create_const_string_n ir_value_create_const_string_n_impl
#define ir_value_create_const_ptr ir_value_create_const_ptr_impl
#define ir_value_create_undef ir_value_create_undef_impl
#define ir_type_create_primitive ir_type_create_primitive_impl
#define ir_type_create_pointer ir_type_create_pointer_impl
#define ir_type_create_array ir_type_create_array_impl
#define ir_type_create_function ir_type_create_function_impl
#define ir_type_create_function_ex ir_type_create_function_ex_impl
#define ir_is_terminator ir_is_terminator_impl
#define ir_is_branch ir_is_branch_impl
#define ir_has_side_effects ir_has_side_effects_impl
#define ir_get_operand_count ir_get_operand_count_impl
#define ir_opcode_to_string ir_opcode_to_string_impl
#define ir_print_instruction ir_print_instruction_impl
#define ir_print_block ir_print_block_impl
#define ir_print_function ir_print_function_impl
#define ir_print_module ir_print_module_impl
#define ir_exception_table_create ir_exception_table_create_impl
#define ir_exception_table_destroy ir_exception_table_destroy_impl
#define ir_exception_handler_create ir_exception_handler_create_impl
#define ir_exception_handler_add_catch_body ir_exception_handler_add_catch_body_impl
#define ir_exception_handler_add_catch ir_exception_handler_add_catch_impl
#define ir_exception_handler_set_finally ir_exception_handler_set_finally_impl
#define ir_exception_table_add_handler ir_exception_table_add_handler_impl

namespace vj::ir {


// ============================================================================
// Module Management
// ============================================================================

IRModule* ir_module_create(const char* name) {
    IRModule* module = static_cast<IRModule*>(vj_heap_calloc(1, sizeof(IRModule)));
    if (!module) {
        return nullptr;
    }

    module->name = name ? vj_heap_strdup(name) : vj_heap_strdup("module");
    module->ref_count = 1;
    module->next_value_id = 1;
    module->next_block_id = 1;
    return module;
}

void ir_module_register_detached_instruction(IRModule* module, IRInstruction* inst) {
    if (!module || !inst) return;

    if (module->detached_instruction_count == module->detached_instruction_capacity) {
        size_t const next_capacity = module->detached_instruction_capacity == 0
            ? 16
            : module->detached_instruction_capacity * 2;
        auto* next = static_cast<IRInstruction**>(vj_heap_realloc(
            module->detached_instructions, next_capacity * sizeof(IRInstruction*)));
        if (!next) return;
        module->detached_instructions = next;
        module->detached_instruction_capacity = next_capacity;
    }
    module->detached_instructions[module->detached_instruction_count++] = inst;
}

void ir_module_register_owned_value(IRModule* module, IRValue* value) {
    if (!module || !value) return;
    if (module->owned_value_count == module->owned_value_capacity) {
        size_t const next_capacity = module->owned_value_capacity == 0
            ? 16
            : module->owned_value_capacity * 2;
        auto* next = static_cast<IRValue**>(vj_heap_realloc(
            module->owned_values, next_capacity * sizeof(IRValue*)));
        if (!next) return;
        module->owned_values = next;
        module->owned_value_capacity = next_capacity;
    }
    module->owned_values[module->owned_value_count++] = value;
}

void ir_module_retain(IRModule* module) {
    if (!module || module->ref_count == SIZE_MAX) return;
    ++module->ref_count;
}

void ir_module_destroy(IRModule* module) {
    if (!module) {
        return;
    }
    if (module->ref_count > 1) {
        --module->ref_count;
        return;
    }

    std::unordered_set<IRValue*> live_values;
    std::unordered_set<IRValue*> detached_values;
    std::unordered_set<IRType*> all_types;
    auto collect_value = [](std::unordered_set<IRValue*>& values, IRValue* value) {
        if (value) values.insert(value);
    };
    std::function<void(IRType*)> collect_type = [&](IRType* type) {
        if (!type || !all_types.insert(type).second) return;
        for (size_t i=0; type->checked_variants && i<type->checked_variant_count; ++i)
            collect_type(type->checked_variants[i].payload);
        if (type->kind == IR_TYPE_PTR) collect_type(type->pointer.pointee_type);
        if (type->kind == IR_TYPE_ARRAY) collect_type(type->array.element_type);
        if (type->kind == IR_TYPE_NULLABLE) collect_type(type->nullable_inner);
        if (type->kind == IR_TYPE_TASK) collect_type(type->task_result);
        if (type->kind == IR_TYPE_UNION) {
            for (size_t index = 0; type->union_type.variants && index < type->union_type.variant_count; ++index)
                collect_type(type->union_type.variants[index]);
        }
        if (type->kind == IR_TYPE_FUNCTION) {
            collect_type(type->function.return_type);
            for (size_t index = 0; type->function.param_types &&
                                   index < type->function.param_count; ++index) {
                collect_type(type->function.param_types[index]);
            }
        }
        if (type->kind == IR_TYPE_STRUCT) {
            for (size_t index = 0; index < type->struct_type.field_count; ++index) {
                collect_type(type->struct_type.field_types
                    ? type->struct_type.field_types[index] : nullptr);
            }
        }
        for (size_t index = 0; type->nominal_type_args &&
                               index < type->nominal_type_arg_count; ++index) {
            collect_type(type->nominal_type_args[index]);
        }
    };
    auto collect_live_instruction_values = [&](IRInstruction* inst) {
        if (!inst) return;
        collect_value(live_values, inst->result);
        collect_value(live_values, inst->secondary_result);
        for (size_t i = 0; i < inst->operand_count; ++i) {
            collect_value(live_values, inst->operands[i]);
        }
        if (inst->opcode == IR_PHI) {
            for (size_t i = 0; i < inst->phi.incoming_count; ++i) {
                collect_value(live_values, inst->phi.values[i]);
            }
        }
        if (inst->opcode == IR_CALL) {
            collect_value(live_values, inst->call.function);
            for (size_t i = 0; i < inst->call.arg_count; ++i) {
                collect_value(live_values, inst->call.args[i]);
            }
        }
        if (inst->opcode == IR_CALL_INTERFACE) {
            collect_value(live_values, inst->interface_call.interface_id);
            collect_value(live_values, inst->interface_call.receiver);
            collect_value(live_values, inst->interface_call.method_index);
            for (size_t i = 0; i < inst->interface_call.arg_count; ++i) {
                collect_value(live_values, inst->interface_call.args[i]);
            }
        }
        if (inst->opcode == IR_INTERFACE_WRAP) {
            collect_value(live_values, inst->interface_wrap.interface_id);
            collect_value(live_values, inst->interface_wrap.concrete);
            for (size_t i = 0; i < inst->interface_wrap.method_count; ++i) {
                collect_value(live_values, inst->interface_wrap.methods[i]);
            }
        }
        if (inst->opcode == IR_BRANCH) collect_value(live_values, inst->branch.condition);
    };

    for (size_t i = 0; i < module->type_count; ++i) collect_type(module->types[i]);
    for (size_t i = 0; i < module->compiler_host_nominal_count; ++i)
        collect_type(module->compiler_host_nominals[i].type);
    for (size_t i = 0; i < module->global_count; ++i) {
        collect_value(live_values, module->globals[i]);
        if (module->globals[i]) collect_type(module->globals[i]->type);
    }
    for (size_t i = 0; i < module->string_count; ++i) {
        collect_value(live_values, module->strings[i]);
        if (module->strings[i]) collect_type(module->strings[i]->type);
    }
    for (IRFunction* func = module->first_function; func; func = func->next) {
        collect_type(func->type);
        const size_t capture_metadata_count = func->capture_metadata_count
            ? func->capture_metadata_count : func->capture_count;
        for (size_t i = 0; func->capture_types && i < capture_metadata_count; ++i)
            collect_type(func->capture_types[i]);
        for (size_t i = 0; i < func->param_count; ++i) collect_value(live_values, func->params[i]);
        for (size_t i = 0; i < func->param_count; ++i) {
            if (func->params[i]) collect_type(func->params[i]->type);
        }
        for (size_t i = 0; i < func->local_count; ++i) {
            collect_value(live_values, func->locals[i]);
            if (func->locals[i]) collect_type(func->locals[i]->type);
        }
        for (IRBasicBlock* block = func->first_block; block; block = block->next) {
            for (IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                collect_type(inst->type);
                collect_live_instruction_values(inst);
                if (inst->result) collect_type(inst->result->type);
                if (inst->secondary_result) collect_type(inst->secondary_result->type);
            }
        }
    }
    for (size_t i = 0; i < module->detached_instruction_count; ++i) {
        IRInstruction* inst = module->detached_instructions[i];
        if (!inst) continue;
        collect_type(inst->type);
        collect_value(detached_values, inst->result);
        collect_value(detached_values, inst->secondary_result);
        if (inst->result) collect_type(inst->result->type);
        if (inst->secondary_result) collect_type(inst->secondary_result->type);
        for (size_t operand = 0; operand < inst->operand_count; ++operand) {
            collect_value(detached_values, inst->operands[operand]);
        }
        if (inst->opcode == IR_PHI) {
            for (size_t value = 0; value < inst->phi.incoming_count; ++value) {
                collect_value(detached_values, inst->phi.values[value]);
            }
        }
        if (inst->opcode == IR_CALL) {
            collect_value(detached_values, inst->call.function);
            for (size_t arg = 0; arg < inst->call.arg_count; ++arg) {
                collect_value(detached_values, inst->call.args[arg]);
            }
        }
        if (inst->opcode == IR_CALL_INTERFACE) {
            collect_value(detached_values, inst->interface_call.interface_id);
            collect_value(detached_values, inst->interface_call.receiver);
            collect_value(detached_values, inst->interface_call.method_index);
            for (size_t arg = 0; arg < inst->interface_call.arg_count; ++arg) {
                collect_value(detached_values, inst->interface_call.args[arg]);
            }
        }
        if (inst->opcode == IR_INTERFACE_WRAP) {
            collect_value(detached_values, inst->interface_wrap.interface_id);
            collect_value(detached_values, inst->interface_wrap.concrete);
            for (size_t method = 0; method < inst->interface_wrap.method_count; ++method) {
                collect_value(detached_values, inst->interface_wrap.methods[method]);
            }
        }
        if (inst->opcode == IR_BRANCH) collect_value(detached_values, inst->branch.condition);
    }

    std::unordered_set<IRValue*> all_values = live_values;
    all_values.insert(detached_values.begin(), detached_values.end());
    for (size_t i = 0; i < module->owned_value_count; ++i) {
        if (module->owned_values[i]) all_values.insert(module->owned_values[i]);
    }
    for (IRValue* value : all_values) {
        if (value) collect_type(value->type);
    }

    for (size_t i = 0; i < module->detached_instruction_count; ++i) {
        IRInstruction* inst = module->detached_instructions[i];
        if (!inst) continue;
        if (inst->opcode == IR_CALL && inst->call.args) vj_heap_free(inst->call.args);
        if (inst->opcode == IR_CALL_INTERFACE && inst->interface_call.args) {
            vj_heap_free(inst->interface_call.args);
        }
        if (inst->opcode == IR_INTERFACE_WRAP && inst->interface_wrap.methods) {
            vj_heap_free(inst->interface_wrap.methods);
        }
        if (inst->opcode == IR_PHI) {
            vj_heap_free(inst->phi.values);
            vj_heap_free(inst->phi.blocks);
        }
        if (inst->operands && inst->operands != inst->operands_inline) {
            vj_heap_free(inst->operands);
        }
        vj_heap_free(inst);
    }
    vj_heap_free(module->detached_instructions);
    vj_heap_free(module->owned_values);

    vj_workflow_ir_destroy(module->workflow_entry);

    // Free functions
    IRFunction* func = module->first_function;
    while (func) {
        IRFunction* next = func->next;
        // Free function resources
        // Free function name
        vj_heap_free(func->name);

        vj_heap_free(func->params);
        const size_t capture_metadata_count = func->capture_metadata_count
            ? func->capture_metadata_count : func->capture_count;
        for (size_t i = 0; func->capture_names && i < capture_metadata_count; ++i)
            vj_heap_free(func->capture_names[i]);
        vj_heap_free(func->capture_names);
        vj_heap_free(func->capture_types);
        vj_heap_free(func->capture_mutable);
        vj_heap_free(func->native_fixed_struct_params);
        if (func->default_values) {
            for (size_t i = 0; i < func->default_value_count; i++) {
                vj_heap_free(func->default_values[i].string);
            }
        }
        vj_heap_free(func->default_values);

        // Free basic blocks and their contents
        IRBasicBlock* block = func->first_block;
        while (block) {
            IRBasicBlock* next_block = block->next;

            // Free instructions in block
            IRInstruction* inst = block->first_inst;
            while (inst) {
                IRInstruction* next_inst = inst->next;

                // Free call arguments array
                if (inst->opcode == IR_CALL && inst->call.args) {
                    vj_heap_free(inst->call.args);
                }
                if (inst->opcode == IR_CALL_INTERFACE && inst->interface_call.args) {
                    vj_heap_free(inst->interface_call.args);
                }
                if (inst->opcode == IR_INTERFACE_WRAP && inst->interface_wrap.methods) {
                    vj_heap_free(inst->interface_wrap.methods);
                }

                // Free phi node arrays
                if (inst->opcode == IR_PHI) {
                    vj_heap_free(inst->phi.values);
                    vj_heap_free(inst->phi.blocks);
                }

                if (inst->operands && inst->operands != inst->operands_inline) {
                    vj_heap_free(inst->operands);
                }

                vj_heap_free(inst);
                inst = next_inst;
            }

            // Free block arrays
            vj_heap_free(block->successors);
            vj_heap_free(block->predecessors);
            vj_heap_free(block->dom_children);
            vj_heap_free(block->name);
            vj_heap_free(block);

            block = next_block;
        }

        vj_heap_free(func->locals);

        // Free exception table
        if (func->exception_table) {
            ir_exception_table_destroy(func->exception_table);
        }

        vj_heap_free(func);
        func = next;
    }

    vj_heap_free(module->globals);

    // Free strings
    vj_heap_free(module->strings);

    // Free types
    vj_heap_free(module->types);
    vj_heap_free(module->compiler_host_nominals);

    for (IRValue* value : all_values) {
        if (value->kind == IR_VALUE_CONSTANT && value->type &&
            vj::IRValueView{value}.type().kind() == vj::IRTypeKindEnum::String) {
            vj_heap_free(value->constant.str);
        }
        vj_heap_free(value->name);
        vj_heap_free(value);
    }

    for (IRType* type : all_types) {
        if (!type) continue;
        if (type->kind == IR_TYPE_UNION) {
            vj_heap_free(type->union_type.variants);
        } else if (vj::IRTypeView{type}.is_function()) {
            vj_heap_free(type->function.param_types);
        } else if (vj::IRTypeView{type}.is_struct()) {
            if (type->struct_type.field_names) {
                for (size_t i = 0; i < type->struct_type.field_count; ++i) {
                    vj_heap_free(type->struct_type.field_names[i]);
                }
            }
            vj_heap_free(type->struct_type.field_names);
            vj_heap_free(type->struct_type.field_types);
        }
        for (size_t i=0; type->checked_variants && i<type->checked_variant_count; ++i)
            vj_heap_free(type->checked_variants[i].name);
        vj_heap_free(type->checked_variants);
        vj_heap_free(type->name);
        vj_heap_free(type->defining_module_path);
        vj_heap_free(type->nominal_type_args);
        vj_heap_free(type);
    }

    for (size_t i = 0; i < module->reflection_export_count; i++) {
        vj_heap_free(module->reflection_exports[i].name);
        vj_heap_free(module->reflection_exports[i].origin_module_name);
        vj_heap_free(module->reflection_exports[i].origin_name);
        vj_heap_free(module->reflection_exports[i].owner_module_name);
        vj_heap_free(module->reflection_exports[i].link_name);
    }
    vj_heap_free(module->reflection_exports);

    vj_heap_free(module->name);
    vj_heap_free(module);
}

bool ir_module_set_workflow_entry(IRModule* module, VjWorkflowIr* workflow) {
    if (!module || !workflow) {
        return false;
    }
    if (vj_workflow_ir_validate(workflow).error != VJ_WORKFLOW_IR_OK) {
        return false;
    }
    vj_workflow_ir_destroy(module->workflow_entry);
    module->workflow_entry = workflow;
    return true;
}

const VjWorkflowIr* ir_module_workflow_entry(const IRModule* module) {
    return module ? module->workflow_entry : nullptr;
}

// ============================================================================
// Function Management
// ============================================================================

IRFunction* ir_function_create(IRModule* module, const char* name, IRType* type) {
    assert(module != nullptr);
    assert(name != nullptr);
    assert(vj::IRTypeView{type}.is_function());

    IRFunction* func = static_cast<IRFunction*>(vj_heap_calloc(1, sizeof(IRFunction)));
    if (!func) {
        return nullptr;
    }

    func->name = vj_heap_strdup(name);
    func->type = type;
    func->parent = module;
    func->is_async_wrapper = false;
    func->has_async_calls = false;
    func->has_await_points = false;

    // Add to module
    if (!module->first_function) {
        module->first_function = func;
        module->last_function = func;
    } else {
        module->last_function->next = func;
        module->last_function = func;
    }
    module->function_count++;

    return func;
}

void ir_function_add_param(IRFunction* func, IRValue* param) {
    assert(func != nullptr);
    assert(param != nullptr);

    if (func->param_count == func->param_capacity) {
        size_t const new_capacity = func->param_capacity == 0
            ? 4
            : (func->param_capacity <= SIZE_MAX / 2 ? func->param_capacity * 2 : SIZE_MAX);
        if (new_capacity <= func->param_capacity ||
            new_capacity > SIZE_MAX / sizeof(IRValue*) ||
            new_capacity > SIZE_MAX / sizeof(bool)) {
            return;
        }
        auto* const next_params = static_cast<IRValue**>(
            vj_heap_alloc(new_capacity * sizeof(IRValue*)));
        auto* const next_native_fixed_struct_params = static_cast<bool*>(
            vj_heap_calloc(new_capacity, sizeof(bool)));
        if (!next_params || !next_native_fixed_struct_params) {
            vj_heap_free(next_params);
            vj_heap_free(next_native_fixed_struct_params);
            return;
        }
        if (func->param_count != 0) {
            memcpy(next_params, func->params, func->param_count * sizeof(IRValue*));
            if (func->native_fixed_struct_params) {
                memcpy(next_native_fixed_struct_params, func->native_fixed_struct_params,
                       func->param_count * sizeof(bool));
            }
        }
        vj_heap_free(func->params);
        vj_heap_free(func->native_fixed_struct_params);
        func->params = next_params;
        func->native_fixed_struct_params = next_native_fixed_struct_params;
        func->param_capacity = new_capacity;
    }
    func->params[func->param_count] = param;
    func->native_fixed_struct_params[func->param_count] = false;
    func->param_count++;
}

bool ir_function_replace_params(IRFunction* func, IRValue** params, size_t param_count) {
    if (!func || (param_count != 0 && !params) ||
        param_count > SIZE_MAX / sizeof(IRType*)) return false;

    auto const old_type = vj::IRTypeView{func->type};
    if (!old_type.is_function()) return false;

    IRType** param_types = nullptr;
    if (param_count != 0) {
        param_types = static_cast<IRType**>(vj_heap_alloc(param_count * sizeof(IRType*)));
        if (!param_types) return false;
        for (size_t index = 0; index < param_count; ++index) {
            if (!params[index] || !params[index]->type) {
                vj_heap_free(param_types);
                return false;
            }
            param_types[index] = params[index]->type;
        }
    }
    IRType* const next_type = ir_type_create_function_ex(
        const_cast<IRType*>(old_type.function_return_type().raw()), param_types,
        param_count, old_type.is_variadic());
    vj_heap_free(param_types);
    if (!next_type) return false;

    bool* next_native_fixed_struct_params = nullptr;
    if (param_count != 0) {
        next_native_fixed_struct_params = static_cast<bool*>(
            vj_heap_calloc(param_count, sizeof(bool)));
        if (!next_native_fixed_struct_params) return false;

        for (size_t next_index = 0; next_index < param_count; ++next_index) {
            if (!params[next_index]) continue;
            for (size_t previous_index = 0; previous_index < func->param_count;
                 ++previous_index) {
                if (func->params[previous_index] != params[next_index] ||
                    !func->native_fixed_struct_params) {
                    continue;
                }
                unsigned char classification = 0;
                std::memcpy(&classification,
                            func->native_fixed_struct_params + previous_index,
                            sizeof(classification));
                if (classification > 1U) {
                    vj_heap_free(next_native_fixed_struct_params);
                    return false;
                }
                next_native_fixed_struct_params[next_index] = classification != 0U;
                break;
            }
        }
    }

    vj_heap_free(func->params);
    vj_heap_free(func->native_fixed_struct_params);
    func->params = params;
    func->param_count = param_count;
    func->param_capacity = param_count;
    func->native_fixed_struct_params = next_native_fixed_struct_params;
    func->type = next_type;
    return true;
}

// ============================================================================
// Basic Block Management
// ============================================================================

IRBasicBlock* ir_block_create(IRFunction* func, const char* name) {
    assert(func != nullptr);

    IRBasicBlock* block = static_cast<IRBasicBlock*>(vj_heap_calloc(1, sizeof(IRBasicBlock)));
    if (!block) {
        return nullptr;
    }

    block->id = func->parent->next_block_id++;
    block->name = name ? vj_heap_strdup(name) : nullptr;
    block->parent = func;

    // Add to function
    if (!func->first_block) {
        func->first_block = block;
        func->last_block = block;
        func->entry_block = block;
    } else {
        func->last_block->next = block;
        block->prev = func->last_block;
        func->last_block = block;
    }
    func->block_count++;

    return block;
}

void ir_block_add_successor(IRBasicBlock* block, IRBasicBlock* succ) {
    assert(block != nullptr);
    assert(succ != nullptr);

    // Add to successors
    block->successors = static_cast<IRBasicBlock**>(
        vj_heap_realloc(block->successors, sizeof(IRBasicBlock*) * (block->succ_count + 1)));
    block->successors[block->succ_count++] = succ;

    // Add to predecessor
    succ->predecessors = static_cast<IRBasicBlock**>(
        vj_heap_realloc(succ->predecessors, sizeof(IRBasicBlock*) * (succ->pred_count + 1)));
    succ->predecessors[succ->pred_count++] = block;
}

// ============================================================================
// Instruction Management
// ============================================================================

static thread_local const char* g_ir_debug_file = nullptr;
static thread_local uint32_t g_ir_debug_line = 0;
static thread_local uint32_t g_ir_debug_column = 0;

void ir_set_current_debug_loc(const char* file, uint32_t line, uint32_t column) {
    g_ir_debug_file = file;
    g_ir_debug_line = line;
    g_ir_debug_column = column;
}

static void apply_current_debug_loc(IRInstruction* inst) {
    if (!inst || inst->debug_loc.line != 0 || g_ir_debug_line == 0) {
        return;
    }
    inst->debug_loc.file = g_ir_debug_file;
    inst->debug_loc.line = g_ir_debug_line;
    inst->debug_loc.column = g_ir_debug_column;
}

IRInstruction* ir_inst_create(IROpcode opcode, IRType* type) {
    auto* inst = static_cast<IRInstruction*>(vj_heap_calloc(1, sizeof(IRInstruction)));
    if (!inst) {
        return nullptr;
    }

    inst->opcode = opcode;
    inst->type = type;
    inst->operands = inst->operands_inline;
    inst->operand_capacity = 4;
    inst->operand_count = 0;
    apply_current_debug_loc(inst);

    return inst;
}

void ir_block_append_inst(IRBasicBlock* block, IRInstruction* inst) {
    assert(block != nullptr);
    assert(inst != nullptr);

    apply_current_debug_loc(inst);
    inst->parent = block;

    if (!block->first_inst) {
        block->first_inst = inst;
        block->last_inst = inst;
    } else {
        block->last_inst->next = inst;
        inst->prev = block->last_inst;
        block->last_inst = inst;
    }
    block->inst_count++;
}

void ir_block_prepend_inst(IRBasicBlock* block, IRInstruction* inst) {
    assert(block != nullptr);
    assert(inst != nullptr);

    apply_current_debug_loc(inst);
    inst->parent = block;
    inst->prev = nullptr;
    inst->next = block->first_inst;
    if (block->first_inst) {
        block->first_inst->prev = inst;
    } else {
        block->last_inst = inst;
    }
    block->first_inst = inst;
    block->inst_count++;
}

void ir_inst_add_operand(IRInstruction* inst, IRValue* operand) {
    assert(inst != nullptr);
    assert(operand != nullptr);
    if (!inst->operands) {
        inst->operands = inst->operands_inline;
        inst->operand_capacity = 4;
    }
    if (inst->operand_count >= inst->operand_capacity) {
        // Bytecode closure capture count is u8-bounded; keep IR aligned.
        size_t new_cap = inst->operand_capacity * 2;
        new_cap = std::max<size_t>(new_cap, 8);
        new_cap = std::min<size_t>(new_cap, 256);
        if (inst->operand_count >= new_cap) {
            assert(false && "IR operand capacity exceeded");
            return;
        }
        auto* grown = static_cast<IRValue**>(vj_heap_alloc(new_cap * sizeof(IRValue*)));
        if (!grown) {
            assert(false && "IR operand growth allocation failed");
            return;
        }
        if (inst->operand_count > 0 && inst->operands) {
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(inst->operands),
                   inst->operand_count * sizeof(IRValue*));
        }
        if (inst->operands != inst->operands_inline) {
            vj_heap_free(inst->operands);
        }
        inst->operands = grown;
        inst->operand_capacity = new_cap;
    }

    inst->operands[inst->operand_count++] = operand;
}

// ============================================================================
// Value Creation
// ============================================================================

IRValue* ir_value_create_register(IRType* type, const char* name) {
    IRValue* value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!value) {
        return nullptr;
    }

    value->kind = IR_VALUE_REGISTER;
    value->type = type;
    value->name = name ? vj_heap_strdup(name) : nullptr;

    return value;
}

IRValue* ir_value_create_const_int(int64_t val, IRTypeKind type) {
    IRValue* value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!value) {
        return nullptr;
    }

    value->kind = IR_VALUE_CONSTANT;
    value->type = ir_type_create_primitive(type);
    value->constant.i = val;

    return value;
}

IRValue* ir_value_create_const_float(double val, IRTypeKind type) {
    IRValue* value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!value) {
        return nullptr;
    }

    value->kind = IR_VALUE_CONSTANT;
    value->type = ir_type_create_primitive(type);
    value->constant.f = val;

    return value;
}

IRValue* ir_value_create_const_string(const char* str) {
    return ir_value_create_const_string_n(str, str ? strlen(str) : 0);
}

IRValue* ir_value_create_const_string_n(const char* str, size_t len) {
    if (len == SIZE_MAX) return nullptr;
    IRValue* value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!value) {
        return nullptr;
    }

    value->kind = IR_VALUE_CONSTANT;
    value->type = ir_type_create_primitive(IR_TYPE_STRING);
    value->constant.str = static_cast<char*>(vj_heap_alloc(len + 1));
    if (!value->constant.str) {
        vj_heap_free(value);
        return nullptr;
    }
    if (len > 0 && str) {
        memcpy(value->constant.str, str, len);
    }
    value->constant.str[len] = '\0';
    value->constant.str_len = len;

    return value;
}

IRValue* ir_value_create_const_ptr(void* ptr) {
    IRValue* value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!value) {
        return nullptr;
    }

    value->kind = IR_VALUE_CONSTANT;
    value->type = ir_type_create_primitive(IR_TYPE_PTR);
    value->constant.ptr = ptr;

    return value;
}

IRValue* ir_value_create_undef(IRType* type) {
    IRValue* value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!value) {
        return nullptr;
    }

    value->kind = IR_VALUE_UNDEF;
    value->type = type;

    return value;
}

// ============================================================================
// Type Creation
// ============================================================================

IRType* ir_type_create_primitive(IRTypeKind kind) {
    IRType* type = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
    if (!type) {
        return nullptr;
    }

    type->kind = kind;
    return type;
}

IRType* ir_type_create_pointer(IRType* pointee) {
    assert(pointee != nullptr);
    IRType* type = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
    if (!type) {
        return nullptr;
    }

    type->kind = IR_TYPE_PTR;
    type->pointer.pointee_type = pointee;

    return type;
}

IRType* ir_type_create_array(IRType* element, size_t length) {
    assert(element != nullptr);
    IRType* type = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
    if (!type) {
        return nullptr;
    }

    type->kind = IR_TYPE_ARRAY;
    type->array.element_type = element;
    type->array.length = length;
    type->array.fixed_length = false;

    return type;
}

IRType* ir_type_create_function_ex(IRType* return_type, IRType** params,
                                   size_t param_count, bool is_variadic) {
    assert(return_type != nullptr);
    IRType* type = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
    if (!type) {
        return nullptr;
    }

    type->kind = IR_TYPE_FUNCTION;
    type->function.return_type = return_type;
    type->function.param_count = param_count;
    type->function.is_variadic = is_variadic;

    if (param_count > 0) {
        type->function.param_types = static_cast<IRType**>(vj_heap_alloc(sizeof(IRType*) * param_count));
        if (!type->function.param_types) {
            vj_heap_free(type);
            return nullptr;
        }
        memcpy(type->function.param_types, params, sizeof(IRType*) * param_count);
    }

    return type;
}

IRType* ir_type_create_function(IRType* return_type, IRType** params, size_t param_count) {
    return ir_type_create_function_ex(return_type, params, param_count, false);
}

// ============================================================================
// Instruction Analysis
// ============================================================================

bool ir_is_terminator(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    switch (inst->opcode) {
        case IR_JUMP:
        case IR_BRANCH:
        case IR_RET:
        case IR_RET_VOID:
        case IR_THROW:
        case IR_RETHROW:
            return true;
        default:
            return false;
    }
}

bool ir_is_branch(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    return inst->opcode == IR_JUMP || inst->opcode == IR_BRANCH;
}

bool ir_has_side_effects(IRInstruction* inst) {
    if (!inst) {
        return false;
    }

    switch (inst->opcode) {
        case IR_STORE:
        case IR_CALL:
        case IR_CALL_INTERFACE:
        case IR_INTERFACE_WRAP:
        case IR_RET:
        case IR_RET_VOID:
        case IR_ARRAY_SET:
        case IR_STRUCT_SET:
        case IR_ARRAY_INIT:
        case IR_ARRAY_APPEND:
        case IR_AWAIT:
        case IR_OPTIONAL_NONE:
        case IR_OPTIONAL_WRAP:
        case IR_OPTIONAL_HAS:
        case IR_OPTIONAL_UNWRAP:
        case IR_RECORD_INIT:
        case IR_ARRAY_PUSH:
        case IR_STRING_CONCAT_PARTS:
        case IR_STRING_CONCAT_GUARD:
            return true;
        default:
            return false;
    }
}

size_t ir_get_operand_count(IRInstruction* inst) {
    if (!inst) {
        return 0;
    }
    if (inst->opcode == IR_CALL_INTERFACE) {
        return 3 + inst->interface_call.arg_count;
    }
    if (inst->opcode == IR_INTERFACE_WRAP) {
        return 2 + inst->interface_wrap.method_count;
    }
    return inst->operand_count;
}

// ============================================================================
// String Utilities
// ============================================================================

const char* ir_opcode_to_string(IROpcode opcode) {
    switch (opcode) {
        // Arithmetic
        case IR_ADD:
            return "add";
        case IR_SUB:
            return "sub";
        case IR_MUL:
            return "mul";
        case IR_DIV:
            return "div";
        case IR_MOD:
            return "mod";
        case IR_NEG:
            return "neg";

        // Bitwise
        case IR_AND:
            return "and";
        case IR_OR:
            return "or";
        case IR_XOR:
            return "xor";
        case IR_SHL:
            return "shl";
        case IR_SHR:
            return "shr";
        case IR_SAR:
            return "sar";
        case IR_NOT:
            return "not";

        // Comparison
        case IR_CMP_EQ:
            return "eq";
        case IR_CMP_NE:
            return "ne";
        case IR_CMP_LT:
            return "lt";
        case IR_CMP_LE:
            return "le";
        case IR_CMP_GT:
            return "gt";
        case IR_CMP_GE:
            return "ge";

        // Logical
        case IR_LOG_AND:
            return "land";
        case IR_LOG_OR:
            return "lor";
        case IR_LOG_NOT:
            return "lnot";

        // Memory
        case IR_LOAD:
            return "load";
        case IR_STORE:
            return "store";
        case IR_ALLOCA:
            return "alloca";
        case IR_GEP:
            return "gep";

        // Control flow
        case IR_JUMP:
            return "jump";
        case IR_BRANCH:
            return "branch";
        case IR_CALL:
            return "call";
        case IR_CALL_INTERFACE:
            return "call.interface";
        case IR_INTERFACE_WRAP:
            return "interface.wrap";
        case IR_RET:
            return "ret";
        case IR_RET_VOID:
            return "ret_void";

        // Type conversion
        case IR_CAST:
            return "cast";
        case IR_TRUNC:
            return "trunc";
        case IR_ZEXT:
            return "zext";
        case IR_SEXT:
            return "sext";
        case IR_ITOF:
            return "itof";
        case IR_FTOI:
            return "ftoi";
        case IR_FTOF:
            return "ftof";

        // SSA
        case IR_PHI:
            return "phi";

        // Array
        case IR_ARRAY_NEW:
            return "array.new";
        case IR_ARRAY_GET:
            return "array.get";
        case IR_ARRAY_SET:
            return "array.set";
        case IR_ARRAY_LEN:
            return "array.len";
        case IR_ARRAY_SLICE:
            return "array.slice";
        case IR_ARRAY_PUSH:
            return "array.push";

        // Iterator
        case IR_ITER_NEW:
            return "iter.new";
        case IR_ITER_NEXT:
            return "iter.next";
        case IR_ITER_UNPACK:
            return "iter.unpack";
        case IR_ITER_CLOSE:
            return "iter.close";

        // String
        case IR_STRING_NEW:
            return "string.new";
        case IR_STRING_CONCAT:
            return "string.concat";
        case IR_STRING_GET:
            return "string.get";
        case IR_STRING_LEN:
            return "string.len";
        case IR_STRING_CONCAT_PARTS:
            return "string.concat.parts";
        case IR_STRING_CONCAT_GUARD:
            return "string.concat.guard";

        // Struct
        case IR_RECORD_INIT:
            return "record.init";
        case IR_ARRAY_INIT:
            return "array.init";
        case IR_ARRAY_APPEND:
            return "array.append";
        case IR_AWAIT:
            return "await";
        case IR_OPTIONAL_NONE: return "optional.none";
        case IR_OPTIONAL_WRAP: return "optional.wrap";
        case IR_OPTIONAL_HAS: return "optional.has";
        case IR_OPTIONAL_UNWRAP: return "optional.unwrap";
        case IR_STRUCT_NEW:
            return "struct.new";
        case IR_STRUCT_GET:
            return "struct.get";
        case IR_STRUCT_SET:
            return "struct.set";

        // Function
        case IR_CLOSURE:
            return "closure";
        case IR_LOAD_FUNC:
            return "load_func";
        case IR_LOAD_CAPTURE:
            return "load_capture";
        case IR_STORE_CAPTURE:
            return "store_capture";
        case IR_CAPTURE_LOCAL:
            return "capture_local";

        // Special
        case IR_NOP:
            return "nop";
        case IR_COPY:
            return "copy";
        case IR_UNDEF:
            return "undef";
        case IR_NULL:
            return "null";

        // Exception handling
        case IR_TRY_BEGIN:
            return "try.begin";
        case IR_TRY_END:
            return "try.end";
        case IR_TRY_DISARM:
            return "try.disarm";
        case IR_CATCH_BEGIN:
            return "catch.begin";
        case IR_CATCH_END:
            return "catch.end";
        case IR_FINALLY_BEGIN:
            return "finally.begin";
        case IR_FINALLY_END:
            return "finally.end";
        case IR_THROW:
            return "throw";
        case IR_RETHROW:
            return "rethrow";
        case IR_LANDINGPAD:
            return "landingpad";

        // Debug
        case IR_DEBUG_LOC:
            return "debug_loc";
        case IR_COMMENT:
            return "comment";

        default:
            return "unknown";
    }
}

// ============================================================================
// Print Functions (for debugging)
// ============================================================================

void ir_print_instruction(IRInstruction* inst) {
    if (!inst) {
        return;
    }

    printf("  ");

    // Print result
    if (inst->result) {
        if (inst->result->name) {
            printf("%%%s = ", inst->result->name);
        } else {
            printf("%%%u = ", inst->result->id);
        }
    }

    // Print opcode
    printf("%s", ir_opcode_to_string(inst->opcode));

    // Print operands
    for (size_t i = 0; i < inst->operand_count; i++) {
        IRValue const* op = inst->operands[i];
        if (i > 0) {
            printf(",");
        }
        printf(" ");

        if (op->kind == IR_VALUE_CONSTANT) {
            auto const op_type_view = vj::IRValueView{op}.type();
            if (op_type_view &&
                (op_type_view.kind() == vj::IRTypeKindEnum::I32 ||
                 op_type_view.kind() == vj::IRTypeKindEnum::I64)) {
                printf("%lld", static_cast<long long>(op->constant.i));
            } else if (op_type_view &&
                       (op_type_view.kind() == vj::IRTypeKindEnum::F32 ||
                        op_type_view.kind() == vj::IRTypeKindEnum::F64)) {
                printf("%f", op->constant.f);
            } else if (op_type_view && op_type_view.kind() == vj::IRTypeKindEnum::String) {
                printf("\"%s\"", op->constant.str);
            }
        } else if (op->name) {
            printf("%%%s", op->name);
        } else {
            printf("%%%u", op->id);
        }
    }

    printf("\n");
}

void ir_print_block(IRBasicBlock* block) {
    if (!block) {
        return;
    }

    if (block->name) {
        printf("%s:\n", block->name);
    } else {
        printf("bb%u:\n", block->id);
    }

    IRInstruction* inst = block->first_inst;
    while (inst) {
        ir_print_instruction(inst);
        inst = inst->next;
    }
}

void ir_print_function(IRFunction* func) {
    if (!func) {
        return;
    }

    printf("function %s", func->name);

    // Print parameters
    printf("(");
    for (size_t i = 0; i < func->param_count; i++) {
        if (i > 0) {
            printf(", ");
        }
        IRValue const* param = func->params[i];
        if (param->name) {
            printf("%%%s", param->name);
        } else {
            printf("%%%u", param->id);
        }
    }
    printf(") {\n");

    // Print blocks
    IRBasicBlock* block = func->first_block;
    while (block) {
        ir_print_block(block);
        block = block->next;
    }

    printf("}\n\n");
}

void ir_print_module(IRModule* module) {
    if (!module) {
        return;
    }

    printf("; Module: %s\n\n", module->name);

    IRFunction* func = module->first_function;
    while (func) {
        ir_print_function(func);
        func = func->next;
    }
}

// ============================================================================
// Exception Handling
// ============================================================================

IRExceptionTable* ir_exception_table_create(void) {
    IRExceptionTable* table = static_cast<IRExceptionTable*>(vj_heap_calloc(1, sizeof(IRExceptionTable)));
    if (!table) {
        return nullptr;
    }

    table->capacity = 4;
    table->handlers =
        static_cast<IRExceptionHandler**>(vj_heap_calloc(table->capacity, sizeof(IRExceptionHandler*)));
    if (!table->handlers) {
        vj_heap_free(table);
        return nullptr;
    }

    return table;
}

void ir_exception_table_destroy(IRExceptionTable* table) {
    if (!table) {
        return;
    }

    for (size_t i = 0; i < table->handler_count; i++) {
        IRExceptionHandler* handler = table->handlers[i];
        if (handler) {
            vj_heap_free(handler->catch_blocks);
            vj_heap_free(handler->catch_types);
            vj_heap_free(handler->catch_body_blocks);
            vj_heap_free(handler);
        }
    }

    vj_heap_free(table->handlers);
    vj_heap_free(table);
}

IRExceptionHandler* ir_exception_handler_create(IRBasicBlock* try_begin, IRBasicBlock* try_end) {
    IRExceptionHandler* handler =
        static_cast<IRExceptionHandler*>(vj_heap_calloc(1, sizeof(IRExceptionHandler)));
    if (!handler) {
        return nullptr;
    }

    handler->try_begin = try_begin;
    handler->try_end = try_end;
    handler->catch_count = 0;
    handler->catch_body_count = 0;
    handler->finally_block = nullptr;
    handler->nesting_depth = 0;

    return handler;
}

void ir_exception_handler_add_catch_body(IRExceptionHandler* handler, IRBasicBlock* catch_body) {
    if (!handler || !catch_body) return;
    size_t const new_count = handler->catch_body_count + 1;
    IRBasicBlock** blocks = static_cast<IRBasicBlock**>(
        vj_heap_realloc(handler->catch_body_blocks, new_count * sizeof(IRBasicBlock*)));
    if (!blocks) return;
    handler->catch_body_blocks = blocks;
    handler->catch_body_blocks[handler->catch_body_count++] = catch_body;
}

void ir_exception_handler_add_catch(IRExceptionHandler* handler, IRBasicBlock* catch_block,
                                    IRType* catch_type) {
    if (!handler) {
        return;
    }

    // Grow arrays if needed
    size_t const new_count = handler->catch_count + 1;
    IRBasicBlock** new_blocks = static_cast<IRBasicBlock**>(
        vj_heap_realloc(handler->catch_blocks, new_count * sizeof(IRBasicBlock*)));
    IRType** new_types =
        static_cast<IRType**>(vj_heap_realloc(handler->catch_types, new_count * sizeof(IRType*)));

    if (!new_blocks || !new_types) {
        vj_heap_free(new_blocks);
        vj_heap_free(new_types);
        return;
    }

    handler->catch_blocks = new_blocks;
    handler->catch_types = new_types;
    handler->catch_blocks[handler->catch_count] = catch_block;
    handler->catch_types[handler->catch_count] = catch_type;
    handler->catch_count++;
}

void ir_exception_handler_set_finally(IRExceptionHandler* handler, IRBasicBlock* finally_block) {
    if (!handler) {
        return;
    }
    handler->finally_block = finally_block;
}

void ir_exception_table_add_handler(IRExceptionTable* table, IRExceptionHandler* handler) {
    if (!table || !handler) {
        return;
    }

    // Grow array if needed
    if (table->handler_count >= table->capacity) {
        size_t const new_capacity = table->capacity * 2;
        IRExceptionHandler** new_handlers = static_cast<IRExceptionHandler**>(
            vj_heap_realloc(table->handlers, new_capacity * sizeof(IRExceptionHandler*)));
        if (!new_handlers) {
            return;
        }

        table->handlers = new_handlers;
        table->capacity = new_capacity;
    }

    table->handlers[table->handler_count++] = handler;
}

}  // namespace vj::ir
