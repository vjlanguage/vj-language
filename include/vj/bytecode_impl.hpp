#pragma once

#include "vj/bytecode.hpp"

namespace vj::codegen {

const BCInstructionInfo* bc_get_instruction_info_impl(BCOpcode op);
const char* bc_opcode_name_impl(BCOpcode op);
int bc_opcode_stack_effect_impl(BCOpcode op);
int bc_opcode_operand_size_impl(BCOpcode op);
BCModule* bc_module_create_impl(const char* name);
bool bc_module_retain_impl(BCModule* module);
void bc_module_destroy_impl(BCModule* module);
const char* bc_module_get_name_impl(const BCModule* module);
bool bc_module_add_initializer_impl(BCModule* module, const char* name, size_t length);
const uint8_t* bc_metadata_data_impl(const BCModule* module, size_t* size_out);
bool bc_module_set_metadata_profile_impl(BCModule* module, BCMetadataProfile profile);
BCMetadataProfile bc_module_metadata_profile_impl(const BCModule* module);
uint64_t bc_module_metadata_identity_impl(const BCModule* module);
uint32_t bc_const_add_int_impl(BCModule* module, int64_t value);
uint32_t bc_const_add_float_impl(BCModule* module, double value);
uint32_t bc_const_add_string_impl(BCModule* module, const char* str, size_t length);
const BCConstant* bc_const_get_impl(const BCModule* module, uint32_t index);
const char* bc_const_get_string_impl(const BCModule* module, const BCConstant* constant);
uint32_t bc_const_add_type_impl(BCModule* module, BCTypeTag type_tag, const char* type_name);
uint32_t bc_const_add_nominal_object_impl(BCModule* module, uint64_t graph_identity,
                                          uint32_t local_type_id, uint32_t schema_idx);
uint32_t bc_func_add_impl(BCModule* module, const BCFuncDef* func);
const BCFuncDef* bc_func_get_impl(const BCModule* module, uint32_t index);
uint32_t bc_func_find_impl(const BCModule* module, const char* name);
bool bc_module_add_async_resume_point_impl(BCModule* module,
                                           const BCAsyncResumePoint* point);
void bc_module_remove_async_resume_points_impl(BCModule* module, uint32_t function_index);
const BCAsyncResumePoint* bc_module_find_async_resume_point_impl(
    const BCModule* module, uint32_t function_index, uint32_t resume_offset);
void bc_emit_op_impl(BCModule* module, BCOpcode op);
void bc_emit_op_u8_impl(BCModule* module, BCOpcode op, uint8_t operand);
void bc_emit_op_u16_impl(BCModule* module, BCOpcode op, uint16_t operand);
void bc_emit_op_u32_impl(BCModule* module, BCOpcode op, uint32_t operand);
void bc_emit_op_i16_impl(BCModule* module, BCOpcode op, int16_t operand);
void bc_emit_u8_raw_impl(BCModule* module, uint8_t value);
void bc_emit_u16_raw_impl(BCModule* module, uint16_t value);
uint32_t bc_get_code_pos_impl(const BCModule* module);
void bc_patch_u16_impl(BCModule* module, uint32_t pos, uint16_t value);
void bc_patch_u32_impl(BCModule* module, uint32_t pos, uint32_t value);
void bc_debug_reset_function_impl(BCModule* module, uint32_t func_idx);
void bc_debug_add_line_impl(BCModule* module, uint32_t func_idx, uint32_t pc, uint32_t line);
uint32_t bc_debug_line_at_impl(const BCModule* module, uint32_t func_idx, uint32_t pc);
void bc_debug_add_local_impl(BCModule* module, uint32_t func_idx, const char* name, uint16_t slot,
                             uint32_t start_pc, uint32_t end_pc);
void bc_debug_add_local_typed_impl(BCModule* module, uint32_t func_idx, const char* name,
                                   uint16_t slot, BCTypeTag type_tag, const char* type_name,
                                   uint32_t start_pc, uint32_t end_pc);
void bc_print_stats_impl(const BCStats* stats);
BCStats bc_collect_stats_impl(const BCModule* module);
int bc_disassemble_instruction_impl(const uint8_t* code, size_t offset, char* buffer,
                                    size_t buffer_size);
void bc_disassemble_function_impl(const BCModule* module, uint32_t func_idx,
                                  void (*print_fn)(const char* line, void* ctx), void* ctx);
void bc_disassemble_module_impl(const BCModule* module,
                                void (*print_fn)(const char* line, void* ctx), void* ctx);
void bc_print_disassembly_impl(const BCModule* module);

}  // namespace vj::codegen
