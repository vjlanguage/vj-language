#pragma once

#include "vj/ir.hpp"

namespace vj::ir {

IRModule* ir_module_create_impl(const char* name);
void ir_module_retain_impl(IRModule* module);
void ir_module_destroy_impl(IRModule* module);
void ir_module_register_detached_instruction_impl(IRModule* module, IRInstruction* inst);
void ir_module_register_owned_value_impl(IRModule* module, IRValue* value);
bool ir_module_set_workflow_entry_impl(IRModule* module, VjWorkflowIr* workflow);
const VjWorkflowIr* ir_module_workflow_entry_impl(const IRModule* module);
IRFunction* ir_function_create_impl(IRModule* module, const char* name, IRType* type);
void ir_function_add_param_impl(IRFunction* func, IRValue* param);
bool ir_function_replace_params_impl(IRFunction* func, IRValue** params, size_t param_count);
IRBasicBlock* ir_block_create_impl(IRFunction* func, const char* name);
void ir_block_add_successor_impl(IRBasicBlock* block, IRBasicBlock* succ);
IRInstruction* ir_inst_create_impl(IROpcode opcode, IRType* type);
void ir_block_append_inst_impl(IRBasicBlock* block, IRInstruction* inst);
void ir_block_prepend_inst_impl(IRBasicBlock* block, IRInstruction* inst);
void ir_inst_add_operand_impl(IRInstruction* inst, IRValue* operand);
void ir_set_current_debug_loc_impl(const char* file, uint32_t line, uint32_t column);
IRValue* ir_value_create_register_impl(IRType* type, const char* name);
IRValue* ir_value_create_const_int_impl(int64_t value, IRTypeKind type);
IRValue* ir_value_create_const_float_impl(double value, IRTypeKind type);
IRValue* ir_value_create_const_string_impl(const char* str);
IRValue* ir_value_create_const_string_n_impl(const char* str, size_t len);
IRValue* ir_value_create_const_ptr_impl(void* ptr);
IRValue* ir_value_create_undef_impl(IRType* type);
IRType* ir_type_create_primitive_impl(IRTypeKind kind);
IRType* ir_type_create_pointer_impl(IRType* pointee);
IRType* ir_type_create_array_impl(IRType* element, size_t length);
IRType* ir_type_create_function_impl(IRType* return_type, IRType** params, size_t param_count);
IRType* ir_type_create_function_ex_impl(IRType* return_type, IRType** params, size_t param_count,
                                        bool is_variadic);
bool ir_is_terminator_impl(IRInstruction* inst);
bool ir_is_branch_impl(IRInstruction* inst);
bool ir_has_side_effects_impl(IRInstruction* inst);
size_t ir_get_operand_count_impl(IRInstruction* inst);
const char* ir_opcode_to_string_impl(IROpcode opcode);
void ir_print_instruction_impl(IRInstruction* inst);
void ir_print_block_impl(IRBasicBlock* block);
void ir_print_function_impl(IRFunction* func);
void ir_print_module_impl(IRModule* module);
IRExceptionTable* ir_exception_table_create_impl(void);
void ir_exception_table_destroy_impl(IRExceptionTable* table);
IRExceptionHandler* ir_exception_handler_create_impl(IRBasicBlock* try_begin,
                                                     IRBasicBlock* try_end);
void ir_exception_handler_add_catch_body_impl(IRExceptionHandler* handler,
                                              IRBasicBlock* catch_body);
void ir_exception_handler_add_catch_impl(IRExceptionHandler* handler, IRBasicBlock* catch_block,
                                         IRType* catch_type);
void ir_exception_handler_set_finally_impl(IRExceptionHandler* handler,
                                           IRBasicBlock* finally_block);
void ir_exception_table_add_handler_impl(IRExceptionTable* table, IRExceptionHandler* handler);

}  // namespace vj::ir
