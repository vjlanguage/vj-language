#include "vj/ir.hpp"
#include "vj/ir_impl.hpp"

IRModule* ir_module_create(const char* name) { return vj::ir::ir_module_create_impl(name); }
void ir_module_retain(IRModule* module) { vj::ir::ir_module_retain_impl(module); }
void ir_module_destroy(IRModule* module) { vj::ir::ir_module_destroy_impl(module); }
void ir_module_register_detached_instruction(IRModule* module, IRInstruction* inst) {
    vj::ir::ir_module_register_detached_instruction_impl(module, inst);
}
void ir_module_register_owned_value(IRModule* module, IRValue* value) {
    vj::ir::ir_module_register_owned_value_impl(module, value);
}
bool ir_module_set_workflow_entry(IRModule* module, VjWorkflowIr* workflow) {
    return vj::ir::ir_module_set_workflow_entry_impl(module, workflow);
}
const VjWorkflowIr* ir_module_workflow_entry(const IRModule* module) {
    return vj::ir::ir_module_workflow_entry_impl(module);
}
IRFunction* ir_function_create(IRModule* module, const char* name, IRType* type) {
    return vj::ir::ir_function_create_impl(module, name, type);
}
void ir_function_add_param(IRFunction* func, IRValue* param) {
    vj::ir::ir_function_add_param_impl(func, param);
}
bool ir_function_replace_params(IRFunction* func, IRValue** params, size_t param_count) {
    return vj::ir::ir_function_replace_params_impl(func, params, param_count);
}
IRBasicBlock* ir_block_create(IRFunction* func, const char* name) {
    return vj::ir::ir_block_create_impl(func, name);
}
void ir_block_add_successor(IRBasicBlock* block, IRBasicBlock* succ) {
    vj::ir::ir_block_add_successor_impl(block, succ);
}
IRInstruction* ir_inst_create(IROpcode opcode, IRType* type) {
    return vj::ir::ir_inst_create_impl(opcode, type);
}
void ir_block_append_inst(IRBasicBlock* block, IRInstruction* inst) {
    vj::ir::ir_block_append_inst_impl(block, inst);
}
void ir_block_prepend_inst(IRBasicBlock* block, IRInstruction* inst) {
    vj::ir::ir_block_prepend_inst_impl(block, inst);
}
void ir_inst_add_operand(IRInstruction* inst, IRValue* operand) {
    vj::ir::ir_inst_add_operand_impl(inst, operand);
}
void ir_set_current_debug_loc(const char* file, uint32_t line, uint32_t column) {
    vj::ir::ir_set_current_debug_loc_impl(file, line, column);
}
IRValue* ir_value_create_register(IRType* type, const char* name) {
    return vj::ir::ir_value_create_register_impl(type, name);
}
IRValue* ir_value_create_const_int(int64_t value, IRTypeKind type) {
    return vj::ir::ir_value_create_const_int_impl(value, type);
}
IRValue* ir_value_create_const_float(double value, IRTypeKind type) {
    return vj::ir::ir_value_create_const_float_impl(value, type);
}
IRValue* ir_value_create_const_string(const char* str) {
    return vj::ir::ir_value_create_const_string_impl(str);
}
IRValue* ir_value_create_const_string_n(const char* str, size_t len) {
    return vj::ir::ir_value_create_const_string_n_impl(str, len);
}
IRValue* ir_value_create_const_ptr(void* ptr) {
    return vj::ir::ir_value_create_const_ptr_impl(ptr);
}
IRValue* ir_value_create_undef(IRType* type) {
    return vj::ir::ir_value_create_undef_impl(type);
}
IRType* ir_type_create_primitive(IRTypeKind kind) {
    return vj::ir::ir_type_create_primitive_impl(kind);
}
IRType* ir_type_create_pointer(IRType* pointee) {
    return vj::ir::ir_type_create_pointer_impl(pointee);
}
IRType* ir_type_create_array(IRType* element, size_t length) {
    return vj::ir::ir_type_create_array_impl(element, length);
}
IRType* ir_type_create_function(IRType* return_type, IRType** params, size_t param_count) {
    return vj::ir::ir_type_create_function_impl(return_type, params, param_count);
}
IRType* ir_type_create_function_ex(IRType* return_type, IRType** params, size_t param_count,
                                   bool is_variadic) {
    return vj::ir::ir_type_create_function_ex_impl(return_type, params, param_count,
                                                   is_variadic);
}
bool ir_is_terminator(IRInstruction* inst) { return vj::ir::ir_is_terminator_impl(inst); }
bool ir_is_branch(IRInstruction* inst) { return vj::ir::ir_is_branch_impl(inst); }
bool ir_has_side_effects(IRInstruction* inst) {
    return vj::ir::ir_has_side_effects_impl(inst);
}
size_t ir_get_operand_count(IRInstruction* inst) {
    return vj::ir::ir_get_operand_count_impl(inst);
}
const char* ir_opcode_to_string(IROpcode opcode) {
    return vj::ir::ir_opcode_to_string_impl(opcode);
}
void ir_print_instruction(IRInstruction* inst) { vj::ir::ir_print_instruction_impl(inst); }
void ir_print_block(IRBasicBlock* block) { vj::ir::ir_print_block_impl(block); }
void ir_print_function(IRFunction* func) { vj::ir::ir_print_function_impl(func); }
void ir_print_module(IRModule* module) { vj::ir::ir_print_module_impl(module); }
IRExceptionTable* ir_exception_table_create(void) {
    return vj::ir::ir_exception_table_create_impl();
}
void ir_exception_table_destroy(IRExceptionTable* table) {
    vj::ir::ir_exception_table_destroy_impl(table);
}
IRExceptionHandler* ir_exception_handler_create(IRBasicBlock* try_begin, IRBasicBlock* try_end) {
    return vj::ir::ir_exception_handler_create_impl(try_begin, try_end);
}
void ir_exception_handler_add_catch_body(IRExceptionHandler* handler, IRBasicBlock* catch_body) {
    vj::ir::ir_exception_handler_add_catch_body_impl(handler, catch_body);
}
void ir_exception_handler_add_catch(IRExceptionHandler* handler, IRBasicBlock* catch_block,
                                    IRType* catch_type) {
    vj::ir::ir_exception_handler_add_catch_impl(handler, catch_block, catch_type);
}
void ir_exception_handler_set_finally(IRExceptionHandler* handler, IRBasicBlock* finally_block) {
    vj::ir::ir_exception_handler_set_finally_impl(handler, finally_block);
}
void ir_exception_table_add_handler(IRExceptionTable* table, IRExceptionHandler* handler) {
    vj::ir::ir_exception_table_add_handler_impl(table, handler);
}
