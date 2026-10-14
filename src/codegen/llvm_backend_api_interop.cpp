#include <cstdint>
#include "vj/vj_llvm_backend_abi.hpp"

extern "C" const VjLlvmBackendApi* vj_llvm_backend_get_api(uint32_t required_abi_version) {
    static const VjLlvmBackendApi api = {
        VJ_LLVM_BACKEND_ABI_VERSION,
        native_compiler_create,
        native_compiler_destroy,
        native_compiler_set_options,
        native_compiler_default_options,
        native_compiler_release_options,
        native_compiler_debug_options,
        native_compiler_set_cross_config,
        native_resolve_vj_stdlib_native_object,
        native_compile,
        native_compile_modules,
        native_compile_file,
        native_compile_string,
        native_compile_result_free,
        native_jit_create,
        native_jit_destroy,
        native_jit_register_symbol,
        native_jit_set_symbol_resolver,
        native_jit_add_module,
        native_jit_add_bitcode,
        native_jit_add_bitcode_for_module,
        native_compile_bitcode,
        native_jit_add_module_graph,
        native_jit_get_error,
        native_jit_get_function,
        native_jit_get_global,
        native_jit_resolve_function_ex,
        native_jit_run,
        native_jit_promote_function,
        native_jit_promote_function_ex,
    };
    return required_abi_version == VJ_LLVM_BACKEND_ABI_VERSION ? &api : nullptr;
}
