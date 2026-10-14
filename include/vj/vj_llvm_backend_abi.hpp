#ifndef VJ_LLVM_BACKEND_ABI_HPP
#define VJ_LLVM_BACKEND_ABI_HPP

#include <stdint.h>

#include "vj/native_codegen.hpp"
#include "vj/platform.hpp"

extern "C" {

#define VJ_LLVM_BACKEND_ABI_VERSION 8u

struct VjLlvmBackendApi {
    uint32_t abi_version;
    NativeCompiler* (*native_compiler_create)(void);
    void (*native_compiler_destroy)(NativeCompiler* compiler);
    void (*native_compiler_set_options)(NativeCompiler* compiler, const NativeCompileOptions* opts);
    NativeCompileOptions (*native_compiler_default_options)(void);
    NativeCompileOptions (*native_compiler_release_options)(void);
    NativeCompileOptions (*native_compiler_debug_options)(void);
    void (*native_compiler_set_cross_config)(NativeCompiler* compiler, const CrossCompileConfig* config);
    bool (*native_resolve_vj_stdlib_native_object)(char* out_path, size_t out_path_size);
    NativeCompileResult (*native_compile)(NativeCompiler* compiler, IRModule* module);
    NativeCompileResult (*native_compile_modules)(NativeCompiler* compiler, IRModule** modules, size_t count,
                                                  const char** module_fingerprints);
    NativeCompileResult (*native_compile_file)(NativeCompiler* compiler, const char* source_path);
    NativeCompileResult (*native_compile_string)(NativeCompiler* compiler, const char* source,
                                                 const char* filename);
    void (*native_compile_result_free)(NativeCompileResult* result);
    NativeJIT* (*native_jit_create)(void);
    void (*native_jit_destroy)(NativeJIT* jit);
    bool (*native_jit_register_symbol)(NativeJIT* jit, const char* name, void* address);
    bool (*native_jit_set_symbol_resolver)(NativeJIT* jit, NativeJITSymbolResolver resolver,
                                           void* context);
    bool (*native_jit_add_module)(NativeJIT* jit, IRModule* module);
    bool (*native_jit_add_bitcode)(NativeJIT* jit, const uint8_t* data, size_t size);
    bool (*native_jit_add_bitcode_for_module)(NativeJIT* jit, const uint8_t* data, size_t size,
                                              const char* module_name);
    bool (*native_compile_bitcode)(IRModule* module, uint8_t** data_out, size_t* size_out);
    bool (*native_jit_add_module_graph)(NativeJIT* jit, IRModule** modules, size_t count);
    const char* (*native_jit_get_error)(NativeJIT* jit);
    void* (*native_jit_get_function)(NativeJIT* jit, const char* name);
    void* (*native_jit_get_global)(NativeJIT* jit, const char* name);
    bool (*native_jit_resolve_function_ex)(NativeJIT* jit, const char* function_name,
                                           void** out_entry, int64_t* out_param_count,
                                           bool* out_variadic, uint64_t* out_encoded_signature);
    int64_t (*native_jit_run)(NativeJIT* jit, const char* function_name);
    bool (*native_jit_promote_function)(NativeJIT* jit, IRModule* module,
                                        const char* function_name, JITFunction** out_entry);
    bool (*native_jit_promote_function_ex)(NativeJIT* jit, IRModule* module,
                                           const char* function_name, void** out_entry,
                                           int64_t* out_param_count, bool* out_variadic,
                                           uint64_t* out_encoded_signature);
};

VJ_API const VjLlvmBackendApi* vj_llvm_backend_get_api(uint32_t required_abi_version);

}

#endif
