#include "vj/wasm.hpp"
#include "vj/wasm_impl.hpp"

WasmConfig wasm_config_default(void) { return vj::codegen::wasm_config_default_impl(); }
WasmCodeBuffer* wasm_code_buffer_create(size_t initial_capacity) {
    return vj::codegen::wasm_code_buffer_create_impl(initial_capacity);
}
void wasm_code_buffer_destroy(WasmCodeBuffer* buf) {
    vj::codegen::wasm_code_buffer_destroy_impl(buf);
}
void wasm_code_buffer_clear(WasmCodeBuffer* buf) {
    vj::codegen::wasm_code_buffer_clear_impl(buf);
}
bool wasm_code_buffer_emit_byte(WasmCodeBuffer* buf, uint8_t byte) {
    return vj::codegen::wasm_code_buffer_emit_byte_impl(buf, byte);
}
bool wasm_code_buffer_emit_bytes(WasmCodeBuffer* buf, const uint8_t* data, size_t len) {
    return vj::codegen::wasm_code_buffer_emit_bytes_impl(buf, data, len);
}
bool wasm_code_buffer_emit_leb128_u(WasmCodeBuffer* buf, uint64_t value) {
    return vj::codegen::wasm_code_buffer_emit_leb128_u_impl(buf, value);
}
bool wasm_code_buffer_emit_leb128_s(WasmCodeBuffer* buf, int64_t value) {
    return vj::codegen::wasm_code_buffer_emit_leb128_s_impl(buf, value);
}
bool wasm_code_buffer_emit_f32(WasmCodeBuffer* buf, float value) {
    return vj::codegen::wasm_code_buffer_emit_f32_impl(buf, value);
}
bool wasm_code_buffer_emit_f64(WasmCodeBuffer* buf, double value) {
    return vj::codegen::wasm_code_buffer_emit_f64_impl(buf, value);
}
bool wasm_code_buffer_emit_string(WasmCodeBuffer* buf, const char* str) {
    return vj::codegen::wasm_code_buffer_emit_string_impl(buf, str);
}
size_t wasm_leb128_size_u(uint64_t value) {
    return vj::codegen::wasm_leb128_size_u_impl(value);
}
size_t wasm_leb128_size_s(int64_t value) {
    return vj::codegen::wasm_leb128_size_s_impl(value);
}
const char* wasm_type_name(WasmValueType type) {
    return vj::codegen::wasm_type_name_impl(type);
}
const char* wasm_opcode_name(WasmOpcode opcode) {
    return vj::codegen::wasm_opcode_name_impl(opcode);
}
WasmModule* wasm_module_create(void) { return vj::codegen::wasm_module_create_impl(); }
void wasm_module_destroy(WasmModule* module) { vj::codegen::wasm_module_destroy_impl(module); }
uint32_t wasm_module_add_type(WasmModule* module, const WasmValueType* params,
                              uint32_t param_count, const WasmValueType* results,
                              uint32_t result_count) {
    return vj::codegen::wasm_module_add_type_impl(module, params, param_count, results,
                                                  result_count);
}
uint32_t wasm_module_add_import_func(WasmModule* module, const char* module_name,
                                     const char* func_name, uint32_t type_index) {
    return vj::codegen::wasm_module_add_import_func_impl(module, module_name, func_name,
                                                          type_index);
}
WasmFunction* wasm_module_add_function(WasmModule* module, const char* name, uint32_t type_index) {
    return vj::codegen::wasm_module_add_function_impl(module, name, type_index);
}
bool wasm_module_add_export(WasmModule* module, const char* name, WasmExternalKind kind,
                            uint32_t index) {
    return vj::codegen::wasm_module_add_export_impl(module, name, kind, index);
}
bool wasm_module_add_memory(WasmModule* module, uint32_t initial_pages, uint32_t max_pages,
                            bool shared) {
    return vj::codegen::wasm_module_add_memory_impl(module, initial_pages, max_pages, shared);
}
uint32_t wasm_module_add_global(WasmModule* module, WasmValueType type, bool is_mutable,
                                int64_t initial_value) {
    return vj::codegen::wasm_module_add_global_impl(module, type, is_mutable, initial_value);
}
uint32_t wasm_module_add_data(WasmModule* module, const uint8_t* data, size_t size) {
    return vj::codegen::wasm_module_add_data_impl(module, data, size);
}
void wasm_module_set_start(WasmModule* module, uint32_t func_index) {
    vj::codegen::wasm_module_set_start_impl(module, func_index);
}
WasmBackend* wasm_backend_create(const WasmConfig* config) {
    return vj::codegen::wasm_backend_create_impl(config);
}
void wasm_backend_destroy(WasmBackend* backend) {
    vj::codegen::wasm_backend_destroy_impl(backend);
}
bool wasm_backend_compile(WasmBackend* backend, IRModule* ir_module) {
    return vj::codegen::wasm_backend_compile_impl(backend, ir_module);
}
WasmModule* wasm_backend_get_module(WasmBackend* backend) {
    return vj::codegen::wasm_backend_get_module_impl(backend);
}
const char* wasm_backend_get_error(WasmBackend* backend) {
    return vj::codegen::wasm_backend_get_error_impl(backend);
}
WasmValueType wasm_type_from_ir(const IRType* ir_type) {
    return vj::codegen::wasm_type_from_ir_impl(ir_type);
}
bool wasm_translate_function(WasmBackend* backend, IRFunction* ir_func, WasmFunction* wasm_func) {
    return vj::codegen::wasm_translate_function_impl(backend, ir_func, wasm_func);
}
bool wasm_translate_block(WasmBackend* backend, IRBasicBlock* block, WasmCodeBuffer* code) {
    return vj::codegen::wasm_translate_block_impl(backend, block, code);
}
bool wasm_translate_instruction(WasmBackend* backend, IRInstruction* inst, WasmCodeBuffer* code) {
    return vj::codegen::wasm_translate_instruction_impl(backend, inst, code);
}
bool wasm_emit_binary(WasmModule* module, WasmCodeBuffer* output) {
    return vj::codegen::wasm_emit_binary_impl(module, output);
}
bool wasm_emit_binary_file(WasmModule* module, const char* filename) {
    return vj::codegen::wasm_emit_binary_file_impl(module, filename);
}
bool wasm_emit_section(WasmCodeBuffer* output, WasmSectionId id, const WasmCodeBuffer* content) {
    return vj::codegen::wasm_emit_section_impl(output, id, content);
}
bool wasm_emit_text(WasmModule* module, char** output, size_t* output_size) {
    return vj::codegen::wasm_emit_text_impl(module, output, output_size);
}
bool wasm_emit_text_file(WasmModule* module, const char* filename) {
    return vj::codegen::wasm_emit_text_file_impl(module, filename);
}
bool wasm_add_wasi_imports(WasmModule* module, const WasmConfig* config) {
    return vj::codegen::wasm_add_wasi_imports_impl(module, config);
}
