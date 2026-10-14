#include "vj/native_codegen.hpp"
#include "vj/vj_llvm_backend_abi.hpp"
#include "runtime/runtime_layout.hpp"
#include "vj/platform.hpp"

#include <cstdint>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/unistd.h>
#include <string>

#ifdef VJ_OS_WINDOWS
#include <windows.h>
#elif defined(VJ_OS_MACOS)
#include <mach-o/dyld.h>
#include <unistd.h>
#else
#include <unistd.h>
#endif

namespace {

struct BackendState {
    std::mutex mutex;
    VjDylib library = nullptr;
    const VjLlvmBackendApi* api = nullptr;
    std::string error;
};

BackendState& backend_state() {
    static BackendState state;
    return state;
}

void backend_trace(const char* event, const char* detail = nullptr) {
    const char* enabled = vj_platform_getenv("VJ_NATIVE_PIPELINE_TRACE");
    if (!enabled || enabled[0] == '\0' || strcmp(enabled, "0") == 0) {
        return;
    }

    const char* trace_path = vj_platform_getenv("VJ_NATIVE_PIPELINE_TRACE_FILE");
    FILE* output = trace_path && trace_path[0] != '\0' ? fopen(trace_path, "a") : stderr;
    if (!output) {
        output = stderr;
    }
    fprintf(output, "[vj native] backend.%s: %s\n", event, detail ? detail : "");
    fflush(output);
    if (output != stderr) {
        fclose(output);
    }
}

bool backend_path(char* out_path, size_t out_path_size) {
#ifdef VJ_OS_WINDOWS
    const char* backend_name = "vj_llvm_backend.dll";
#elif defined(VJ_OS_MACOS)
    const char* backend_name = "libvj_llvm_backend.dylib";
#else
    const char* backend_name = "libvj_llvm_backend.so";
#endif
    return vj_runtime_resolve_library_path(VjRuntimeLibraryLocation::Core,
                                           backend_name, out_path, out_path_size);
}

bool configured_backend_path(char* out_path, size_t out_path_size) {
    const char* configured = vj_platform_getenv("VJ_LLVM_BACKEND_PATH");
    if (!configured || configured[0] == '\0' || !out_path || out_path_size == 0) return false;
    const int written = snprintf(out_path, out_path_size, "%s", configured);
    return written > 0 && (size_t)written < out_path_size;
}

bool backend_exists(const char* path) {
#ifdef VJ_OS_WINDOWS
    DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
#else
    return access(path, R_OK) == 0;
#endif
}

const VjLlvmBackendApi* load_backend() {
    BackendState& state = backend_state();
    std::lock_guard<std::mutex> const lock(state.mutex);
    if (state.api) return state.api;

    char path[4096] = {};
    if (!native_codegen_backend_resolve_path(path, sizeof(path))) {
        state.error = "VJ native backend path cannot be resolved beside the VJ executable";
        return nullptr;
    }
    backend_trace("load.begin", path);
    if (!backend_exists(path)) {
        state.error = "VJ native backend is missing: expected ";
        state.error += path;
        return nullptr;
    }
    VjDylib library = vj_dylib_open(path);
    if (!library) {
        state.error = "VJ native backend failed to load: ";
        state.error += path;
        return nullptr;
    }
    backend_trace("load.complete", path);
    using GetApi = const VjLlvmBackendApi* (*)(uint32_t);
    GetApi get_api = reinterpret_cast<GetApi>(vj_dylib_sym(library, "vj_llvm_backend_get_api"));
    if (!get_api) {
        vj_dylib_close(library);
        state.error = "VJ native backend is missing required API symbol: vj_llvm_backend_get_api";
        return nullptr;
    }
    backend_trace("api-symbol.complete", path);
    const VjLlvmBackendApi* api = get_api(VJ_LLVM_BACKEND_ABI_VERSION);
    if (!api) {
        vj_dylib_close(library);
        state.error = "VJ native backend does not support ABI version ";
        state.error += std::to_string(VJ_LLVM_BACKEND_ABI_VERSION);
        return nullptr;
    }
    if (api->abi_version != VJ_LLVM_BACKEND_ABI_VERSION) {
        uint32_t const actual_abi_version = api->abi_version;
        state.error = "VJ native backend ABI mismatch: expected ";
        state.error += std::to_string(VJ_LLVM_BACKEND_ABI_VERSION);
        state.error += ", got ";
        state.error += std::to_string(actual_abi_version);
        vj_dylib_close(library);
        return nullptr;
    }
    backend_trace("api.complete", path);
    state.library = library;
    state.api = api;
    state.error.clear();
    return state.api;
}

NativeCompileResult backend_unavailable_result() {
    NativeCompileResult result = {};
    const char* error = native_codegen_backend_last_error();
    result.error_message = strdup(error && error[0] ? error : "VJ native backend is unavailable");
    return result;
}

} // namespace

bool native_codegen_backend_resolve_path(char* out_path, size_t out_path_size) {
    if (!out_path || out_path_size == 0) return false;
    out_path[0] = '\0';
    const char* configured = vj_platform_getenv("VJ_LLVM_BACKEND_PATH");
    // An invalid explicit selection must not silently select another provider.
    if (configured && configured[0] != '\0') {
        return configured_backend_path(out_path, out_path_size);
    }
    return backend_path(out_path, out_path_size);
}

const char* native_codegen_backend_last_error(void) {
    BackendState& state = backend_state();
    std::lock_guard<std::mutex> const lock(state.mutex);
    return state.error.c_str();
}

NativeCompiler* native_compiler_create(void) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_compiler_create() : nullptr;
}

void native_compiler_destroy(NativeCompiler* compiler) {
    const VjLlvmBackendApi* api = load_backend();
    if (api && compiler) api->native_compiler_destroy(compiler);
}

void native_compiler_set_options(NativeCompiler* compiler, const NativeCompileOptions* opts) {
    const VjLlvmBackendApi* api = load_backend();
    if (api && compiler && opts) api->native_compiler_set_options(compiler, opts);
}

NativeCompileOptions native_compiler_default_options(void) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_compiler_default_options() : NativeCompileOptions{};
}

NativeCompileOptions native_compiler_release_options(void) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_compiler_release_options() : NativeCompileOptions{};
}

NativeCompileOptions native_compiler_debug_options(void) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_compiler_debug_options() : NativeCompileOptions{};
}

void native_compiler_set_cross_config(NativeCompiler* compiler, const CrossCompileConfig* config) {
    const VjLlvmBackendApi* api = load_backend();
    if (api && compiler && config) api->native_compiler_set_cross_config(compiler, config);
}

bool native_resolve_vj_stdlib_native_object(char* out, size_t out_size) {
    const VjLlvmBackendApi* api = load_backend();
    return (api != nullptr) && api->native_resolve_vj_stdlib_native_object(out, out_size);
}

NativeCompileResult native_compile(NativeCompiler* compiler, IRModule* module) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_compile(compiler, module) : backend_unavailable_result();
}

NativeCompileResult native_compile_modules(NativeCompiler* compiler, IRModule** modules, size_t count,
                                                        const char** module_fingerprints) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_compile_modules(compiler, modules, count, module_fingerprints)
               : backend_unavailable_result();
}

NativeCompileResult native_compile_file(NativeCompiler* compiler, const char* source_path) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_compile_file(compiler, source_path) : backend_unavailable_result();
}

NativeCompileResult native_compile_string(NativeCompiler* compiler, const char* source,
                                                      const char* filename) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_compile_string(compiler, source, filename) : backend_unavailable_result();
}

void native_compile_result_free(NativeCompileResult* result) {
    if (!result) return;
    const VjLlvmBackendApi* api = load_backend();
    if (api) {
        api->native_compile_result_free(result);
        return;
    }
    free(result->error_message);
    for (size_t i = 0; i < result->diagnostics.message_count; ++i) free(result->diagnostics.messages[i]);
    free(reinterpret_cast<void*>(result->diagnostics.messages));
    *result = {};
}

NativeJIT* native_jit_create(void) {
    const VjLlvmBackendApi* api = load_backend();
    return api ? api->native_jit_create() : nullptr;
}

void native_jit_destroy(NativeJIT* jit) {
    const VjLlvmBackendApi* api = load_backend();
    if (api && jit) api->native_jit_destroy(jit);
}

bool native_jit_register_symbol(NativeJIT* jit, const char* name, void* address) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && name && address && api->native_jit_register_symbol(jit, name, address);
}

bool native_jit_set_symbol_resolver(NativeJIT* jit, NativeJITSymbolResolver resolver,
                                    void* context) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && api->native_jit_set_symbol_resolver &&
           api->native_jit_set_symbol_resolver(jit, resolver, context);
}

bool native_jit_add_module(NativeJIT* jit, IRModule* module) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && module && api->native_jit_add_module(jit, module);
}

bool native_jit_add_bitcode(NativeJIT* jit, const uint8_t* data, size_t size) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && data && size > 0 && api->native_jit_add_bitcode &&
           api->native_jit_add_bitcode(jit, data, size);
}

bool native_jit_add_module_graph(NativeJIT* jit, IRModule** modules, size_t count) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && modules && count > 0 && api->native_jit_add_module_graph &&
           api->native_jit_add_module_graph(jit, modules, count);
}

const char* native_jit_get_error(NativeJIT* jit) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && api->native_jit_get_error ? api->native_jit_get_error(jit) : "";
}

void* native_jit_get_function(NativeJIT* jit, const char* name) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit ? api->native_jit_get_function(jit, name) : nullptr;
}

void* native_jit_get_global(NativeJIT* jit, const char* name) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit ? api->native_jit_get_global(jit, name) : nullptr;
}

bool native_jit_resolve_function_ex(NativeJIT* jit, const char* function_name,
                                    void** out_entry, int64_t* out_param_count,
                                    bool* out_variadic, uint64_t* out_encoded_signature) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && function_name && out_entry &&
           api->native_jit_resolve_function_ex(jit, function_name, out_entry,
                                                out_param_count, out_variadic,
                                                out_encoded_signature);
}

int64_t native_jit_run(NativeJIT* jit, const char* function_name) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit ? api->native_jit_run(jit, function_name) : 0;
}

bool native_compile_bitcode(IRModule* module, uint8_t** data_out, size_t* size_out) {
    const VjLlvmBackendApi* api = load_backend();
    return api && module && data_out && size_out &&
           api->native_compile_bitcode(module, data_out, size_out);
}

bool native_jit_add_bitcode_for_module(NativeJIT* jit, const uint8_t* data, size_t size,
                                       const char* module_name) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && data && size != 0 &&
           api->native_jit_add_bitcode_for_module(jit, data, size, module_name);
}

bool native_jit_promote_function(NativeJIT* jit, IRModule* module, const char* function_name,
                                 JITFunction** out_entry) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && module && function_name && out_entry &&
           api->native_jit_promote_function(jit, module, function_name, out_entry);
}

bool native_jit_promote_function_ex(NativeJIT* jit, IRModule* module, const char* function_name,
                                    void** out_entry, int64_t* out_param_count,
                                    bool* out_variadic, uint64_t* out_encoded_signature) {
    const VjLlvmBackendApi* api = load_backend();
    return api && jit && module && function_name && out_entry &&
           api->native_jit_promote_function_ex(jit, module, function_name, out_entry,
                                                out_param_count, out_variadic,
                                                out_encoded_signature);
}
