#pragma once

#include "vj/ir_utils.hpp"

namespace vj::ir {

IRPrintOptions ir_print_options_default_impl(void);
void ir_print_type_impl(const IRType* type, FILE* out);
void ir_print_value_impl(const IRValue* value, FILE* out);
void ir_print_instruction_ex_impl(const IRInstruction* inst, const IRPrintOptions* opts);
void ir_print_block_ex_impl(const IRBasicBlock* block, const IRPrintOptions* opts);
void ir_print_function_ex_impl(const IRFunction* func, const IRPrintOptions* opts);
void ir_print_module_ex_impl(const IRModule* module, const IRPrintOptions* opts);
char* ir_module_to_string_impl(const IRModule* module);
char* ir_function_to_string_impl(const IRFunction* func);
char* ir_instruction_to_string_impl(const IRInstruction* inst);
void ir_print_cfg_dot_impl(const IRFunction* func, FILE* out);
void ir_print_module_dot_impl(const IRModule* module, FILE* out);
IRValidator* ir_validator_create_impl(void);
void ir_validator_destroy_impl(IRValidator* validator);
const char* ir_validation_error_string_impl(IRValidationError error);
bool ir_validate_instruction_impl(IRValidator* validator, const IRInstruction* inst);
bool ir_validate_block_impl(IRValidator* validator, const IRBasicBlock* block);
bool ir_validate_function_impl(IRValidator* validator, const IRFunction* func);
bool ir_validate_module_impl(IRValidator* validator, const IRModule* module);
void ir_validator_print_errors_impl(const IRValidator* validator, FILE* out);
bool ir_validate_def_before_use_impl(const IRInstruction* use_inst, const IRValue* value);
bool ir_validate_ssa_impl(IRValidator* validator, const IRFunction* func);
bool ir_validate_cfg_impl(IRValidator* validator, const IRFunction* func);

}  // namespace vj::ir
