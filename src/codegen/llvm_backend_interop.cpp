#include "vj/llvm_backend.hpp"
#include "vj/llvm_backend_impl.hpp"

bool native_classify_stackless_candidate(IRFunction* function) {
    return vj::codegen::native_classify_stackless_candidate_impl(function);
}

#define VJ_LLVM_INTEROP(ret, name, args, call) \
    ret name args { return vj::codegen::name##_impl call; }

VJ_LLVM_INTEROP(bool, llvm_backend_initialize, (void), ())
VJ_LLVM_INTEROP(void, llvm_backend_shutdown, (void), ())
VJ_LLVM_INTEROP(LLVMBackend*, llvm_backend_create,
                (const LLVMBackendConfig* config), (config))
VJ_LLVM_INTEROP(void, llvm_backend_destroy, (LLVMBackend* backend), (backend))
VJ_LLVM_INTEROP(LLVMBackendConfig, llvm_backend_default_config, (void), ())
VJ_LLVM_INTEROP(LLVMBackendConfig, llvm_backend_config_for_target,
                (LLVMTargetArch arch), (arch))
VJ_LLVM_INTEROP(void, llvm_map_value,
                (LLVMBackend* backend, IRValue* vj, LLVMBackendValue* llvm),
                (backend, vj, llvm))
VJ_LLVM_INTEROP(LLVMBackendValue*, llvm_lookup_value,
                (LLVMBackend* backend, IRValue* value), (backend, value))
VJ_LLVM_INTEROP(LLVMBackendType*, llvm_translate_type,
                (LLVMBackend* backend, IRType* type), (backend, type))
VJ_LLVM_INTEROP(LLVMBackendValue*, llvm_translate_value,
                (LLVMBackend* backend, IRValue* value), (backend, value))
VJ_LLVM_INTEROP(LLVMBackendBlock*, llvm_lookup_block,
                (LLVMBackend* backend, IRBasicBlock* block), (backend, block))
VJ_LLVM_INTEROP(bool, llvm_translate_instruction,
                (LLVMBackend* backend, IRInstruction* inst), (backend, inst))
VJ_LLVM_INTEROP(bool, llvm_translate_block,
                (LLVMBackend* backend, IRBasicBlock* block), (backend, block))
VJ_LLVM_INTEROP(bool, llvm_translate_function,
                (LLVMBackend* backend, IRFunction* func), (backend, func))
VJ_LLVM_INTEROP(bool, llvm_backend_translate_module,
                (LLVMBackend* backend, IRModule* module), (backend, module))
VJ_LLVM_INTEROP(bool, llvm_backend_optimize, (LLVMBackend* backend), (backend))
VJ_LLVM_INTEROP(bool, llvm_backend_verify,
                (LLVMBackend* backend, char** error_out), (backend, error_out))
VJ_LLVM_INTEROP(bool, llvm_backend_emit_code,
                (LLVMBackend* backend, const char* output_path), (backend, output_path))
VJ_LLVM_INTEROP(LLVMCompileResult, llvm_backend_compile,
                (LLVMBackend* backend, IRModule* module), (backend, module))
VJ_LLVM_INTEROP(void, llvm_print_module, (LLVMBackend* backend), (backend))
VJ_LLVM_INTEROP(char*, llvm_get_ir_string, (LLVMBackend* backend), (backend))
VJ_LLVM_INTEROP(bool, llvm_write_ir_to_file,
                (LLVMBackend* backend, const char* path), (backend, path))
VJ_LLVM_INTEROP(bool, llvm_write_bitcode_to_file,
                (LLVMBackend* backend, const char* path), (backend, path))
VJ_LLVM_INTEROP(bool, llvm_write_bitcode_to_memory,
                (LLVMBackend* backend, uint8_t** data_out, size_t* size_out),
                (backend, data_out, size_out))
VJ_LLVM_INTEROP(const char*, llvm_backend_get_error,
                (LLVMBackend* backend), (backend))
VJ_LLVM_INTEROP(void, llvm_backend_clear_error, (LLVMBackend* backend), (backend))
VJ_LLVM_INTEROP(const char*, llvm_get_host_triple, (void), ())
VJ_LLVM_INTEROP(const char*, llvm_get_host_cpu, (void), ())
VJ_LLVM_INTEROP(const char*, llvm_get_host_features, (void), ())

#undef VJ_LLVM_INTEROP
