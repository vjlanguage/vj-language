#pragma once

#include "vj/wasm.hpp"

namespace vj::codegen {

WasmConfig wasm_config_default_impl(void);
WasmCodeBuffer* wasm_code_buffer_create_impl(size_t initial_capacity);
void wasm_code_buffer_destroy_impl(WasmCodeBuffer* buf);
void wasm_code_buffer_clear_impl(WasmCodeBuffer* buf);
bool wasm_code_buffer_emit_byte_impl(WasmCodeBuffer* buf, uint8_t byte);
bool wasm_code_buffer_emit_bytes_impl(WasmCodeBuffer* buf, const uint8_t* data, size_t len);
bool wasm_code_buffer_emit_leb128_u_impl(WasmCodeBuffer* buf, uint64_t value);
bool wasm_code_buffer_emit_leb128_s_impl(WasmCodeBuffer* buf, int64_t value);
bool wasm_code_buffer_emit_f32_impl(WasmCodeBuffer* buf, float value);
bool wasm_code_buffer_emit_f64_impl(WasmCodeBuffer* buf, double value);
bool wasm_code_buffer_emit_string_impl(WasmCodeBuffer* buf, const char* str);
size_t wasm_leb128_size_u_impl(uint64_t value);
size_t wasm_leb128_size_s_impl(int64_t value);
const char* wasm_type_name_impl(WasmValueType type);
const char* wasm_opcode_name_impl(WasmOpcode opcode);
WasmModule* wasm_module_create_impl(void);
void wasm_module_destroy_impl(WasmModule* module);
uint32_t wasm_module_add_type_impl(WasmModule* module, const WasmValueType* params,
                                   uint32_t param_count, const WasmValueType* results,
                                   uint32_t result_count);
uint32_t wasm_module_add_import_func_impl(WasmModule* module, const char* module_name,
                                          const char* func_name, uint32_t type_index);
WasmFunction* wasm_module_add_function_impl(WasmModule* module, const char* name,
                                            uint32_t type_index);
bool wasm_module_add_export_impl(WasmModule* module, const char* name, WasmExternalKind kind,
                                 uint32_t index);
bool wasm_module_add_memory_impl(WasmModule* module, uint32_t initial_pages, uint32_t max_pages,
                                 bool shared);
uint32_t wasm_module_add_global_impl(WasmModule* module, WasmValueType type, bool is_mutable,
                                     int64_t initial_value);
uint32_t wasm_module_add_data_impl(WasmModule* module, const uint8_t* data, size_t size);
void wasm_module_set_start_impl(WasmModule* module, uint32_t func_index);
WasmBackend* wasm_backend_create_impl(const WasmConfig* config);
void wasm_backend_destroy_impl(WasmBackend* backend);
bool wasm_backend_compile_impl(WasmBackend* backend, IRModule* ir_module);
WasmModule* wasm_backend_get_module_impl(WasmBackend* backend);
const char* wasm_backend_get_error_impl(WasmBackend* backend);
WasmValueType wasm_type_from_ir_impl(const IRType* ir_type);
bool wasm_translate_function_impl(WasmBackend* backend, IRFunction* ir_func,
                                  WasmFunction* wasm_func);
bool wasm_translate_block_impl(WasmBackend* backend, IRBasicBlock* block, WasmCodeBuffer* code);
bool wasm_translate_instruction_impl(WasmBackend* backend, IRInstruction* inst,
                                     WasmCodeBuffer* code);
bool wasm_emit_binary_impl(WasmModule* module, WasmCodeBuffer* output);
bool wasm_emit_binary_file_impl(WasmModule* module, const char* filename);
bool wasm_emit_section_impl(WasmCodeBuffer* output, WasmSectionId id,
                            const WasmCodeBuffer* content);
bool wasm_emit_text_impl(WasmModule* module, char** output, size_t* output_size);
bool wasm_emit_text_file_impl(WasmModule* module, const char* filename);
bool wasm_add_wasi_imports_impl(WasmModule* module, const WasmConfig* config);

}  // namespace vj::codegen
