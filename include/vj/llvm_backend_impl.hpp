#pragma once

#include "vj/llvm_backend.hpp"

namespace vj::codegen {

bool native_classify_stackless_candidate_impl(IRFunction* function);

bool llvm_backend_initialize_impl(void);
void llvm_backend_shutdown_impl(void);
LLVMBackend* llvm_backend_create_impl(const LLVMBackendConfig* config);
void llvm_backend_destroy_impl(LLVMBackend* backend);
LLVMBackendConfig llvm_backend_default_config_impl(void);
LLVMBackendConfig llvm_backend_config_for_target_impl(LLVMTargetArch arch);
void llvm_map_value_impl(LLVMBackend* backend, IRValue* vj, LLVMBackendValue* llvm);
LLVMBackendValue* llvm_lookup_value_impl(LLVMBackend* backend, IRValue* value);
LLVMBackendType* llvm_translate_type_impl(LLVMBackend* backend, IRType* type);
LLVMBackendValue* llvm_translate_value_impl(LLVMBackend* backend, IRValue* value);
LLVMBackendBlock* llvm_lookup_block_impl(LLVMBackend* backend, IRBasicBlock* block);
bool llvm_translate_instruction_impl(LLVMBackend* backend, IRInstruction* inst);
bool llvm_translate_block_impl(LLVMBackend* backend, IRBasicBlock* block);
bool llvm_translate_function_impl(LLVMBackend* backend, IRFunction* func);
bool llvm_backend_translate_module_impl(LLVMBackend* backend, IRModule* module);
bool llvm_backend_optimize_impl(LLVMBackend* backend);
bool llvm_backend_verify_impl(LLVMBackend* backend, char** error_out);
void* llvm_backend_module_handle_impl(LLVMBackend* backend);
void llvm_backend_detach_module_impl(LLVMBackend* backend);
bool llvm_backend_emit_code_impl(LLVMBackend* backend, const char* output_path);
LLVMCompileResult llvm_backend_compile_impl(LLVMBackend* backend, IRModule* module);
void llvm_print_module_impl(LLVMBackend* backend);
char* llvm_get_ir_string_impl(LLVMBackend* backend);
bool llvm_write_ir_to_file_impl(LLVMBackend* backend, const char* path);
bool llvm_write_bitcode_to_file_impl(LLVMBackend* backend, const char* path);
bool llvm_write_bitcode_to_memory_impl(LLVMBackend* backend, uint8_t** data_out,
                                       size_t* size_out);
const char* llvm_backend_get_error_impl(LLVMBackend* backend);
void llvm_backend_clear_error_impl(LLVMBackend* backend);
const char* llvm_get_host_triple_impl(void);
const char* llvm_get_host_cpu_impl(void);
const char* llvm_get_host_features_impl(void);

} // namespace vj::codegen
