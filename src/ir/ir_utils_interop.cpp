#include "vj/ir_utils.hpp"
#include "vj/ir_utils_impl.hpp"

IRPrintOptions ir_print_options_default(void) {
    return vj::ir::ir_print_options_default_impl();
}
void ir_print_module_ex(const IRModule* module, const IRPrintOptions* opts) {
    vj::ir::ir_print_module_ex_impl(module, opts);
}
void ir_print_function_ex(const IRFunction* func, const IRPrintOptions* opts) {
    vj::ir::ir_print_function_ex_impl(func, opts);
}
void ir_print_block_ex(const IRBasicBlock* block, const IRPrintOptions* opts) {
    vj::ir::ir_print_block_ex_impl(block, opts);
}
void ir_print_instruction_ex(const IRInstruction* inst, const IRPrintOptions* opts) {
    vj::ir::ir_print_instruction_ex_impl(inst, opts);
}
void ir_print_value(const IRValue* value, FILE* out) {
    vj::ir::ir_print_value_impl(value, out);
}
void ir_print_type(const IRType* type, FILE* out) { vj::ir::ir_print_type_impl(type, out); }
char* ir_module_to_string(const IRModule* module) {
    return vj::ir::ir_module_to_string_impl(module);
}
char* ir_function_to_string(const IRFunction* func) {
    return vj::ir::ir_function_to_string_impl(func);
}
char* ir_instruction_to_string(const IRInstruction* inst) {
    return vj::ir::ir_instruction_to_string_impl(inst);
}
void ir_print_module_dot(const IRModule* module, FILE* out) {
    vj::ir::ir_print_module_dot_impl(module, out);
}
void ir_print_cfg_dot(const IRFunction* func, FILE* out) {
    vj::ir::ir_print_cfg_dot_impl(func, out);
}
IRValidator* ir_validator_create(void) { return vj::ir::ir_validator_create_impl(); }
void ir_validator_destroy(IRValidator* validator) {
    vj::ir::ir_validator_destroy_impl(validator);
}
bool ir_validate_module(IRValidator* validator, const IRModule* module) {
    return vj::ir::ir_validate_module_impl(validator, module);
}
bool ir_validate_function(IRValidator* validator, const IRFunction* func) {
    return vj::ir::ir_validate_function_impl(validator, func);
}
bool ir_validate_block(IRValidator* validator, const IRBasicBlock* block) {
    return vj::ir::ir_validate_block_impl(validator, block);
}
bool ir_validate_instruction(IRValidator* validator, const IRInstruction* inst) {
    return vj::ir::ir_validate_instruction_impl(validator, inst);
}
bool ir_validate_def_before_use(const IRInstruction* use_inst, const IRValue* value) {
    return vj::ir::ir_validate_def_before_use_impl(use_inst, value);
}
bool ir_validate_ssa(IRValidator* validator, const IRFunction* func) {
    return vj::ir::ir_validate_ssa_impl(validator, func);
}
bool ir_validate_cfg(IRValidator* validator, const IRFunction* func) {
    return vj::ir::ir_validate_cfg_impl(validator, func);
}
const char* ir_validation_error_string(IRValidationError error) {
    return vj::ir::ir_validation_error_string_impl(error);
}
void ir_validator_print_errors(const IRValidator* validator, FILE* out) {
    vj::ir::ir_validator_print_errors_impl(validator, out);
}
