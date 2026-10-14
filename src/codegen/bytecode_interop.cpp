#include "vj/bytecode.hpp"
#include "vj/bytecode_impl.hpp"

const BCInstructionInfo* bc_get_instruction_info(BCOpcode op) {
    return vj::codegen::bc_get_instruction_info_impl(op);
}
const char* bc_opcode_name(BCOpcode op) { return vj::codegen::bc_opcode_name_impl(op); }
int bc_opcode_stack_effect(BCOpcode op) { return vj::codegen::bc_opcode_stack_effect_impl(op); }
int bc_opcode_operand_size(BCOpcode op) { return vj::codegen::bc_opcode_operand_size_impl(op); }
BCModule* bc_module_create(const char* name) { return vj::codegen::bc_module_create_impl(name); }
bool bc_module_retain(BCModule* module) {
    return vj::codegen::bc_module_retain_impl(module);
}
#if !defined(VJ_BYTECODE_PUBLIC_RUNTIME_OWNER)
void bc_module_destroy(BCModule* module) { vj::codegen::bc_module_destroy_impl(module); }
#endif
const char* bc_module_get_name(const BCModule* module) {
    return vj::codegen::bc_module_get_name_impl(module);
}
bool bc_module_add_initializer(BCModule* module, const char* name, size_t length) {
    return vj::codegen::bc_module_add_initializer_impl(module, name, length);
}
const uint8_t* bc_metadata_data(const BCModule* module, size_t* size_out) {
    return vj::codegen::bc_metadata_data_impl(module, size_out);
}
bool bc_module_set_metadata_profile(BCModule* module, BCMetadataProfile profile) {
    return vj::codegen::bc_module_set_metadata_profile_impl(module, profile);
}
BCMetadataProfile bc_module_metadata_profile(const BCModule* module) {
    return vj::codegen::bc_module_metadata_profile_impl(module);
}
uint64_t bc_module_metadata_identity(const BCModule* module) {
    return vj::codegen::bc_module_metadata_identity_impl(module);
}
uint32_t bc_const_add_int(BCModule* module, int64_t value) {
    return vj::codegen::bc_const_add_int_impl(module, value);
}
uint32_t bc_const_add_float(BCModule* module, double value) {
    return vj::codegen::bc_const_add_float_impl(module, value);
}
uint32_t bc_const_add_string(BCModule* module, const char* str, size_t length) {
    return vj::codegen::bc_const_add_string_impl(module, str, length);
}
const BCConstant* bc_const_get(const BCModule* module, uint32_t index) {
    return vj::codegen::bc_const_get_impl(module, index);
}
const char* bc_const_get_string(const BCModule* module, const BCConstant* constant) {
    return vj::codegen::bc_const_get_string_impl(module, constant);
}
uint32_t bc_const_add_type(BCModule* module, BCTypeTag type_tag, const char* type_name) {
    return vj::codegen::bc_const_add_type_impl(module, type_tag, type_name);
}
uint32_t bc_func_add(BCModule* module, const BCFuncDef* func) {
    return vj::codegen::bc_func_add_impl(module, func);
}
const BCFuncDef* bc_func_get(const BCModule* module, uint32_t index) {
    return vj::codegen::bc_func_get_impl(module, index);
}
uint32_t bc_func_find(const BCModule* module, const char* name) {
    return vj::codegen::bc_func_find_impl(module, name);
}
bool bc_module_add_async_resume_point(BCModule* module,
                                      const BCAsyncResumePoint* point) {
    return vj::codegen::bc_module_add_async_resume_point_impl(module, point);
}
void bc_module_remove_async_resume_points(BCModule* module, uint32_t function_index) {
    vj::codegen::bc_module_remove_async_resume_points_impl(module, function_index);
}
const BCAsyncResumePoint* bc_module_find_async_resume_point(
    const BCModule* module, uint32_t function_index, uint32_t resume_offset) {
    return vj::codegen::bc_module_find_async_resume_point_impl(
        module, function_index, resume_offset);
}
void bc_emit_op(BCModule* module, BCOpcode op) { vj::codegen::bc_emit_op_impl(module, op); }
void bc_emit_op_u8(BCModule* module, BCOpcode op, uint8_t operand) {
    vj::codegen::bc_emit_op_u8_impl(module, op, operand);
}
void bc_emit_op_u16(BCModule* module, BCOpcode op, uint16_t operand) {
    vj::codegen::bc_emit_op_u16_impl(module, op, operand);
}
void bc_emit_op_u32(BCModule* module, BCOpcode op, uint32_t operand) {
    vj::codegen::bc_emit_op_u32_impl(module, op, operand);
}
void bc_emit_op_i16(BCModule* module, BCOpcode op, int16_t operand) {
    vj::codegen::bc_emit_op_i16_impl(module, op, operand);
}
void bc_emit_u8_raw(BCModule* module, uint8_t value) {
    vj::codegen::bc_emit_u8_raw_impl(module, value);
}
void bc_emit_u16_raw(BCModule* module, uint16_t value) {
    vj::codegen::bc_emit_u16_raw_impl(module, value);
}
uint32_t bc_get_code_pos(const BCModule* module) {
    return vj::codegen::bc_get_code_pos_impl(module);
}
void bc_patch_u16(BCModule* module, uint32_t pos, uint16_t value) {
    vj::codegen::bc_patch_u16_impl(module, pos, value);
}
void bc_patch_u32(BCModule* module, uint32_t pos, uint32_t value) {
    vj::codegen::bc_patch_u32_impl(module, pos, value);
}
void bc_debug_reset_function(BCModule* module, uint32_t func_idx) {
    vj::codegen::bc_debug_reset_function_impl(module, func_idx);
}
void bc_debug_add_line(BCModule* module, uint32_t func_idx, uint32_t pc, uint32_t line) {
    vj::codegen::bc_debug_add_line_impl(module, func_idx, pc, line);
}
uint32_t bc_debug_line_at(const BCModule* module, uint32_t func_idx, uint32_t pc) {
    return vj::codegen::bc_debug_line_at_impl(module, func_idx, pc);
}
void bc_debug_add_local(BCModule* module, uint32_t func_idx, const char* name, uint16_t slot,
                        uint32_t start_pc, uint32_t end_pc) {
    vj::codegen::bc_debug_add_local_impl(module, func_idx, name, slot, start_pc, end_pc);
}
void bc_debug_add_local_typed(BCModule* module, uint32_t func_idx, const char* name, uint16_t slot,
                              BCTypeTag type_tag, const char* type_name, uint32_t start_pc,
                              uint32_t end_pc) {
    vj::codegen::bc_debug_add_local_typed_impl(module, func_idx, name, slot, type_tag, type_name,
                                               start_pc, end_pc);
}
BCStats bc_collect_stats(const BCModule* module) {
    return vj::codegen::bc_collect_stats_impl(module);
}
void bc_print_stats(const BCStats* stats) { vj::codegen::bc_print_stats_impl(stats); }
int bc_disassemble_instruction(const uint8_t* code, size_t offset, char* buffer,
                               size_t buffer_size) {
    return vj::codegen::bc_disassemble_instruction_impl(code, offset, buffer, buffer_size);
}
void bc_disassemble_function(const BCModule* module, uint32_t func_idx,
                             void (*print_fn)(const char* line, void* ctx), void* ctx) {
    vj::codegen::bc_disassemble_function_impl(module, func_idx, print_fn, ctx);
}
void bc_disassemble_module(const BCModule* module,
                           void (*print_fn)(const char* line, void* ctx), void* ctx) {
    vj::codegen::bc_disassemble_module_impl(module, print_fn, ctx);
}
void bc_print_disassembly(const BCModule* module) {
    vj::codegen::bc_print_disassembly_impl(module);
}
