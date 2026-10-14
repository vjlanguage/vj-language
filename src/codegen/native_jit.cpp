// In-process LLVM execution tier for strict native-callable VJ functions.

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../utils/vj_alloc.hpp"
#include "vj/llvm_backend.hpp"
#include "vj/llvm_backend_impl.hpp"
#include "vj/ir.hpp"
#include "vj/native_codegen.hpp"
#include "vj/lambda_opt.hpp"
#include "vj/vj_llvm_backend_abi.hpp"
#include "vj/utils/platform_impl.hpp"

#if VJ_HAS_LLVM
#include <llvm-c/Core.h>
#include <llvm-c/BitReader.h>
#include <llvm-c/ExecutionEngine.h>
#include <llvm-c/Target.h>
#include <llvm-c/TargetMachine.h>
#endif

struct NativeJIT {
#if VJ_HAS_LLVM
    LLVMBackend* backend;
    LLVMExecutionEngineRef engine;
    LLVMBackendConfig config;
#else
    LLVMBackend* backend;
    void* engine;
#endif
    bool module_added;
    bool defer_external_validation;
    NativeJITSymbolResolver symbol_resolver;
    void* symbol_resolver_context;
    struct Module {
        IRModule* source;
        Module* next;
    };
    Module* modules;
    size_t module_count;
    struct BackendHolder {
        LLVMBackend* backend;
        BackendHolder* next;
    };
    BackendHolder* backend_holders;
    struct BitcodeContext {
        LLVMContextRef context;
        LLVMModuleRef module;
        BitcodeContext* next;
    };
    BitcodeContext* bitcode_contexts;
    struct External {
        char* name;
        External* next;
    };
    External* externals;
    char last_error[1024];
    struct Symbol {
        char* name;
        void* address;
    };
    Symbol* symbols;
    size_t symbol_count;
    size_t symbol_capacity;
};

static void native_jit_set_error(NativeJIT* jit, const char* message) {
    if (!jit) return;
    const char* source = message && message[0] != '\0' ? message : "unknown native JIT failure";
    std::snprintf(jit->last_error, sizeof(jit->last_error), "%s", source);
}

#if VJ_HAS_LLVM
static uint64_t native_tier_module_name_hash(const char* name) {
    uint64_t hash = UINT64_C(1469598103934665603);
    if (!name) return hash;
    for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(name);
         *cursor != '\0'; ++cursor) {
        hash ^= *cursor;
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static bool native_tier_input_unwrap(const uint8_t* data, size_t size,
                                     const char* expected_module_name,
                                     const uint8_t** bitcode_out, size_t* size_out) {
    if (!data || size < sizeof(VjNativeTierInputHeader) || !bitcode_out || !size_out) {
        return false;
    }
    // The envelope may be borrowed directly from a packed/mapped bytecode
    // image. Its offset is not required to satisfy the host alignment of
    // uint64_t, so never reinterpret the byte stream as a native struct.
    VjNativeTierInputHeader header{};
    std::memcpy(&header, data, sizeof(header));
    if (header.magic != VJ_NATIVE_TIER_INPUT_MAGIC ||
        header.version != VJ_NATIVE_TIER_INPUT_VERSION ||
        header.backend_abi_version != VJ_LLVM_BACKEND_ABI_VERSION ||
        header.bitcode_size > size - sizeof(VjNativeTierInputHeader)) {
        return false;
    }
    char* default_triple = LLVMGetDefaultTargetTriple();
    const bool target_matches = default_triple &&
        std::strncmp(header.target_triple, default_triple,
                     VJ_NATIVE_TIER_TARGET_TRIPLE_SIZE) == 0;
    if (default_triple) LLVMDisposeMessage(default_triple);
    if (!target_matches) return false;
    if (expected_module_name &&
        header.module_name_hash != native_tier_module_name_hash(expected_module_name)) {
        return false;
    }
    *bitcode_out = data + sizeof(VjNativeTierInputHeader);
    *size_out = static_cast<size_t>(header.bitcode_size);
    return *size_out != 0;
}
#endif

static bool native_jit_has_registered_symbol(const NativeJIT* jit, const char* name) {
    if (!jit || !name) return false;
    for (size_t index = 0; index < jit->symbol_count; ++index) {
        if (strcmp(jit->symbols[index].name, name) == 0) return true;
    }
    return false;
}

NativeJIT* native_jit_create(void) {
#if VJ_HAS_LLVM
    if (LLVMInitializeNativeTarget() != 0 || LLVMInitializeNativeAsmPrinter() != 0) {
        return nullptr;
    }
    LLVMLinkInMCJIT();
    LLVMBackendConfig config = llvm_backend_config_for_target(LLVM_TARGET_HOST);
    // Dynamic promotion is latency-sensitive: the tier must become useful
    // before its first compilation pause dominates the workload.  Keep the
    // full native compiler's optimization policy unchanged; the in-process
    // tier uses O1 and relies on repeated invocation for its payoff.
    config.opt_level = LLVM_OPT_LESS;
    config.output_type = LLVM_OUTPUT_OBJECT;
    // A promoted function is embedded into the existing VM process; it is not
    // an executable entry translation.  Keep executable-main instrumentation
    // out of the in-process tier so a lazy module's `main` body cannot pull
    // CLI-only runtime hooks into the promotion graph.
    config.emit_workflow_main = false;
    // Use a per-module ABI.  The backend declares only the checked runtime
    // calls actually emitted by this module; the full native compiler keeps
    // its exhaustive table for object/executable emission.
    config.enable_runtime_abi = true;
    config.minimal_runtime_abi = true;

    NativeJIT* jit = static_cast<NativeJIT*>(vj_heap_calloc(1, sizeof(NativeJIT)));
    if (!jit) return nullptr;
    jit->config = config;
    jit->backend = llvm_backend_create(&jit->config);
    if (!jit->backend) {
        vj_heap_free(jit);
        return nullptr;
    }
    return jit;
#else
    return nullptr;
#endif
}

void native_jit_destroy(NativeJIT* jit) {
    if (!jit) return;
#if VJ_HAS_LLVM
    if (jit->engine) LLVMDisposeExecutionEngine(jit->engine);
    NativeJIT::BackendHolder* backend_holder = jit->backend_holders;
    while (backend_holder) {
        NativeJIT::BackendHolder* next = backend_holder->next;
        llvm_backend_destroy(backend_holder->backend);
        vj_heap_free(backend_holder);
        backend_holder = next;
    }
    NativeJIT::BitcodeContext* bitcode_context = jit->bitcode_contexts;
    while (bitcode_context) {
        NativeJIT::BitcodeContext* next = bitcode_context->next;
        LLVMContextDispose(bitcode_context->context);
        vj_heap_free(bitcode_context);
        bitcode_context = next;
    }
    llvm_backend_destroy(jit->backend);
#endif
    for (size_t index = 0; index < jit->symbol_count; ++index) {
        vj_heap_free(jit->symbols[index].name);
    }
    vj_heap_free(jit->symbols);
    NativeJIT::Module* module = jit->modules;
    while (module) {
        NativeJIT::Module* next = module->next;
        vj_heap_free(module);
        module = next;
    }
    NativeJIT::External* external = jit->externals;
    while (external) {
        NativeJIT::External* next = external->next;
        vj_heap_free(external->name);
        vj_heap_free(external);
        external = next;
    }
    vj_heap_free(jit);
}

bool native_jit_register_symbol(NativeJIT* jit, const char* name, void* address) {
#if VJ_HAS_LLVM
    if (!jit || !jit->backend || !name || name[0] == '\0' || !address || jit->module_added) {
        return false;
    }
    if (jit->symbol_count == jit->symbol_capacity) {
        size_t const next_capacity = jit->symbol_capacity == 0 ? 8 : jit->symbol_capacity * 2;
        NativeJIT::Symbol* next_symbols = static_cast<NativeJIT::Symbol*>(
            vj_heap_realloc(jit->symbols, next_capacity * sizeof(NativeJIT::Symbol)));
        if (!next_symbols) return false;
        jit->symbols = next_symbols;
        jit->symbol_capacity = next_capacity;
    }
    char* owned_name = vj_heap_strdup(name);
    if (!owned_name) return false;
    jit->symbols[jit->symbol_count++] = {owned_name, address};
    return true;
#else
    (void)jit;
    (void)name;
    (void)address;
    return false;
#endif
}

bool native_jit_set_symbol_resolver(NativeJIT* jit, NativeJITSymbolResolver resolver,
                                    void* context) {
#if VJ_HAS_LLVM
    if (!jit || jit->module_added) return false;
    jit->symbol_resolver = resolver;
    jit->symbol_resolver_context = context;
    return true;
#else
    (void)jit;
    (void)resolver;
    (void)context;
    return false;
#endif
}

static void* native_jit_lookup_symbol(const NativeJIT* jit, const char* name) {
    if (jit && jit->symbol_resolver) {
        if (void* address = jit->symbol_resolver(name, jit->symbol_resolver_context)) {
            return address;
        }
    }
    return vj::utils::vj_dylib_default_sym_impl(name);
}

#if VJ_HAS_LLVM
static bool native_jit_record_external(NativeJIT* jit, const char* name);

static bool native_jit_add_parsed_bitcode_module(NativeJIT* jit, LLVMModuleRef module) {
    if (!jit || !module || (jit->module_added && !jit->engine)) return false;
    // Bitcode is already a portable compiler input. The process-local work
    // left here is symbol validation, address mapping, and MCJIT publication.
    // No source parsing or VJ IR reconstruction is allowed on this path.
    for (LLVMValueRef function = LLVMGetFirstFunction(module); function;
         function = LLVMGetNextFunction(function)) {
        if (!LLVMIsDeclaration(function)) continue;
        if (!LLVMGetFirstUse(function)) continue;
        size_t name_length = 0;
        const char* name = LLVMGetValueName2(function, &name_length);
        if (!name || name_length == 0 ||
            (name_length >= 5 && std::strncmp(name, "llvm.", 5) == 0)) continue;
        if (name_length >= 512) {
            native_jit_set_error(jit, "native bitcode external name is too long");
            return false;
        }
        char symbol_name[512] = {};
        std::memcpy(symbol_name, name, name_length);
        symbol_name[name_length] = '\0';
        if (!native_jit_lookup_symbol(jit, symbol_name) &&
            !native_jit_has_registered_symbol(jit, symbol_name)) {
            if (jit->defer_external_validation) {
                if (!native_jit_record_external(jit, symbol_name)) {
                    native_jit_set_error(jit, "out of memory recording native bitcode external");
                    return false;
                }
                continue;
            }
            char detail[1024] = {};
            std::snprintf(detail, sizeof(detail),
                          "native bitcode has unresolved external '%s'", symbol_name);
            native_jit_set_error(jit, detail);
            return false;
        }
    }
    char* error = nullptr;
    if (jit->module_count == 0) {
        if (LLVMCreateJITCompilerForModule(&jit->engine, module, 2, &error) != 0) {
            native_jit_set_error(jit, error ? error : "failed to create MCJIT for bitcode");
            if (error) LLVMDisposeMessage(error);
            return false;
        }
    } else {
        LLVMAddModule(jit->engine, module);
    }
    for (LLVMValueRef function = LLVMGetFirstFunction(module); function;
         function = LLVMGetNextFunction(function)) {
        if (!LLVMIsDeclaration(function)) continue;
        if (!LLVMGetFirstUse(function)) continue;
        size_t name_length = 0;
        const char* name = LLVMGetValueName2(function, &name_length);
        if (!name || name_length == 0 || name_length >= 512) continue;
        char symbol_name[512] = {};
        std::memcpy(symbol_name, name, name_length);
        symbol_name[name_length] = '\0';
        if (void* address = native_jit_lookup_symbol(jit, symbol_name)) {
            LLVMAddGlobalMapping(jit->engine, function, address);
        }
    }
    for (size_t index = 0; index < jit->symbol_count; ++index) {
        LLVMValueRef function = LLVMGetNamedFunction(module, jit->symbols[index].name);
        if (function) {
            LLVMAddGlobalMapping(jit->engine, function, jit->symbols[index].address);
            continue;
        }
        LLVMValueRef global = LLVMGetNamedGlobal(module, jit->symbols[index].name);
        if (global) LLVMAddGlobalMapping(jit->engine, global, jit->symbols[index].address);
    }
    auto* record = static_cast<NativeJIT::Module*>(
        vj_heap_calloc(1, sizeof(NativeJIT::Module)));
    if (!record) {
        native_jit_set_error(jit, "out of memory recording native bitcode module");
        return false;
    }
    record->source = nullptr;
    record->next = jit->modules;
    jit->modules = record;
    ++jit->module_count;
    jit->module_added = true;
    return true;
}
#endif

static bool native_jit_add_bitcode_internal(NativeJIT* jit, const uint8_t* data, size_t size,
                                             const char* expected_module_name) {
#if VJ_HAS_LLVM
    if (!jit || !data || size == 0 || (jit->module_added && !jit->engine)) return false;
    const uint8_t* bitcode = nullptr;
    size_t bitcode_size = 0;
    if (!native_tier_input_unwrap(data, size, expected_module_name,
                                  &bitcode, &bitcode_size)) {
        native_jit_set_error(jit, "native-tier input fingerprint mismatch");
        return false;
    }
    LLVMContextRef context = LLVMContextCreate();
    if (!context) return false;
    LLVMMemoryBufferRef buffer = LLVMCreateMemoryBufferWithMemoryRangeCopy(
        reinterpret_cast<const char*>(bitcode), bitcode_size, "vj-native-tier-input");
    LLVMModuleRef module = nullptr;
    if (!buffer || LLVMParseBitcodeInContext2(context, buffer, &module) != 0 || !module) {
        if (buffer) LLVMDisposeMemoryBuffer(buffer);
        LLVMContextDispose(context);
        native_jit_set_error(jit, "invalid portable native-tier bitcode");
        return false;
    }
    // A portable payload contains the complete source-run module, while the
    // promotion request names one hot function. Defer declaration rejection
    // until MCJIT materializes that function; unrelated cold functions may
    // legitimately retain unresolved runtime edges.
    jit->defer_external_validation = true;
    const bool added = native_jit_add_parsed_bitcode_module(jit, module);
    jit->defer_external_validation = false;
    if (!added) {
        LLVMDisposeModule(module);
        LLVMContextDispose(context);
        return false;
    }
    auto* holder = static_cast<NativeJIT::BitcodeContext*>(
        vj_heap_calloc(1, sizeof(NativeJIT::BitcodeContext)));
    if (!holder) {
        native_jit_set_error(jit, "out of memory retaining native bitcode context");
        return false;
    }
    holder->context = context;
    holder->module = module;
    holder->next = jit->bitcode_contexts;
    jit->bitcode_contexts = holder;
    return true;
#else
    (void)jit;
    (void)data;
    (void)size;
    return false;
#endif
}

bool native_jit_add_bitcode(NativeJIT* jit, const uint8_t* data, size_t size) {
    return native_jit_add_bitcode_internal(jit, data, size, nullptr);
}

bool native_jit_add_bitcode_for_module(NativeJIT* jit, const uint8_t* data, size_t size,
                                       const char* module_name) {
    return native_jit_add_bitcode_internal(jit, data, size, module_name);
}

bool native_compile_bitcode(IRModule* module, uint8_t** data_out, size_t* size_out) {
#if VJ_HAS_LLVM
    if (data_out) *data_out = nullptr;
    if (size_out) *size_out = 0;
    if (!module || !data_out || !size_out) return false;
    LLVMBackendConfig config = llvm_backend_config_for_target(LLVM_TARGET_HOST);
    // Preserve every source-level function as a tier-up candidate. The
    // portable payload is a recoverable IR input, not an optimized result;
    // applying O1 here can inline or erase the exact function identity that
    // feedback later asks MCJIT to promote.
    config.opt_level = LLVM_OPT_NONE;
    config.output_type = LLVM_OUTPUT_LLVM_BC;
    config.emit_workflow_main = false;
    config.enable_runtime_abi = true;
    // The portable payload represents the complete source-run module, not
    // one already-admitted leaf. Keep the full runtime declaration table so
    // a later owner-thread promotion can resolve any retained function's
    // calls without rebuilding compiler IR.
    config.minimal_runtime_abi = false;
    LLVMBackend* backend = llvm_backend_create(&config);
    if (!backend) return false;
    for (IRFunction* function = module->first_function; function; function = function->next) {
        native_classify_stackless_candidate(function);
    }
    // The portable payload must use the same capture-to-parameter lowering as
    // the ordinary native compiler. Leaving IR_LOAD_CAPTURE in the retained
    // module makes an otherwise valid linked graph impossible to serialize
    // whenever a framework route contains a closure.
    if (!native_closure_bind_lower(module)) {
        llvm_backend_destroy(backend);
        return false;
    }
    const bool trace = vj_platform_getenv("VJ_NATIVE_PIPELINE_TRACE") != nullptr;
    bool success = llvm_backend_translate_module(backend, module);
    if (success && trace) {
        std::fprintf(stderr, "[vj native] portable bitcode translation complete\n");
    }
    if (!success && trace) {
        std::fprintf(stderr, "[vj native] portable bitcode translation failed: %s\n",
                     llvm_backend_get_error(backend));
    }
    if (success) {
        char* verify_error = nullptr;
        success = llvm_backend_verify(backend, &verify_error);
        if (!success && trace) {
            std::fprintf(stderr, "[vj native] portable bitcode verification failed: %s\n",
                         verify_error ? verify_error : llvm_backend_get_error(backend));
        }
        vj_heap_free(verify_error);
        if (success && trace) {
            std::fprintf(stderr, "[vj native] portable bitcode verification complete\n");
        }
    }
    if (success) {
        // The portable tier payload is later admitted to MCJIT and promoted
        // by stable VJ function identity.  The ordinary executable backend
        // intentionally gives generated functions internal linkage, which is
        // correct for a final image but prevents MCJIT's name-based entry
        // lookup from finding a promotion target after deserialization.
        // Publish only defined functions in this private tier payload; this
        // does not change the source/runtime ABI or the normal executable.
        auto* llvm_module = static_cast<LLVMModuleRef>(
            vj::codegen::llvm_backend_module_handle_impl(backend));
        for (LLVMValueRef function = llvm_module ? LLVMGetFirstFunction(llvm_module) : nullptr;
             function; function = LLVMGetNextFunction(function)) {
            if (LLVMIsDeclaration(function)) continue;
            size_t name_length = 0;
            const char* name = LLVMGetValueName2(function, &name_length);
            if (!name || (name_length >= 5 && std::strncmp(name, "llvm.", 5) == 0)) continue;
            LLVMSetLinkage(function, LLVMExternalLinkage);
            LLVMSetVisibility(function, LLVMDefaultVisibility);
        }
    }
    // Keep this payload at the verified LLVM-IR tier. Optimization produces
    // process-local derived state and can introduce non-serializable LLVM
    // values through the native response fusers. The owner-thread JIT applies
    // optimization after restoring this portable input, which mirrors V8's
    // snapshot rule: persist recoverable tier inputs, not optimized code.
    if (success && trace) {
        std::fprintf(stderr, "[vj native] portable bitcode kept at verified IR tier\n");
    }
    if (success) {
        uint8_t* raw_bitcode = nullptr;
        size_t raw_size = 0;
        success = llvm_write_bitcode_to_memory(backend, &raw_bitcode, &raw_size);
        if (!success && trace) {
            std::fprintf(stderr, "[vj native] portable bitcode serialization failed: %s\n",
                         llvm_backend_get_error(backend));
        }
        if (success) {
            char* target_triple = LLVMGetDefaultTargetTriple();
            const size_t header_size = sizeof(VjNativeTierInputHeader);
            const size_t total_size = header_size + raw_size;
            auto* packed = static_cast<uint8_t*>(vj_heap_calloc(1, total_size));
            if (!target_triple || !packed || raw_size == 0 ||
                std::strlen(target_triple) >= VJ_NATIVE_TIER_TARGET_TRIPLE_SIZE) {
                if (target_triple) LLVMDisposeMessage(target_triple);
                vj_heap_free(packed);
                vj_heap_free(raw_bitcode);
                success = false;
            } else {
                auto* header = reinterpret_cast<VjNativeTierInputHeader*>(packed);
                header->magic = VJ_NATIVE_TIER_INPUT_MAGIC;
                header->version = VJ_NATIVE_TIER_INPUT_VERSION;
                header->backend_abi_version = VJ_LLVM_BACKEND_ABI_VERSION;
                header->bitcode_size = raw_size;
                header->module_name_hash = native_tier_module_name_hash(module->name);
                std::memcpy(header->target_triple, target_triple,
                            std::strlen(target_triple) + 1);
                std::memcpy(packed + header_size, raw_bitcode, raw_size);
                LLVMDisposeMessage(target_triple);
                vj_heap_free(raw_bitcode);
                *data_out = packed;
                *size_out = total_size;
            }
        }
    }
    llvm_backend_destroy(backend);
    return success && *data_out != nullptr && *size_out != 0;
#else
    (void)module;
    (void)data_out;
    (void)size_out;
    return false;
#endif
}

static bool native_jit_record_external(NativeJIT* jit, const char* name) {
    if (!jit || !name) return false;
    for (NativeJIT::External* item = jit->externals; item; item = item->next) {
        if (strcmp(item->name, name) == 0) return true;
    }
    auto* item = static_cast<NativeJIT::External*>(vj_heap_calloc(1, sizeof(NativeJIT::External)));
    if (!item) return false;
    item->name = vj_heap_strdup(name);
    if (!item->name) {
        vj_heap_free(item);
        return false;
    }
    item->next = jit->externals;
    jit->externals = item;
    return true;
}

bool native_jit_add_module(NativeJIT* jit, IRModule* module) {
#if VJ_HAS_LLVM
    if (!jit || !module) {
        if (jit) native_jit_set_error(jit, "invalid native JIT module");
        return false;
    }
    for (NativeJIT::Module* loaded = jit->modules; loaded; loaded = loaded->next) {
        if (loaded->source == module) return true;
    }

    // MCJIT owns every translated module after it is added.  Keep one shared
    // execution engine and translate each VJ module into a fresh backend
    // context after the first module; this makes cross-module VJ calls
    // resolvable without changing the public IR module ownership contract.
    LLVMBackend* backend = jit->module_count == 0
        ? jit->backend
        : llvm_backend_create(&jit->config);
    if (!backend || !llvm_backend_translate_module(backend, module)) {
        native_jit_set_error(
            jit, backend ? llvm_backend_get_error(backend) : "failed to create LLVM backend");
        if (backend && backend != jit->backend) llvm_backend_destroy(backend);
        return false;
    }
    char* verify_error = nullptr;
    if (!llvm_backend_verify(backend, &verify_error)) {
        native_jit_set_error(jit, verify_error ? verify_error : llvm_backend_get_error(backend));
        vj_heap_free(verify_error);
        if (backend != jit->backend) llvm_backend_destroy(backend);
        return false;
    }
    if (!llvm_backend_optimize(backend)) {
        native_jit_set_error(jit, llvm_backend_get_error(backend));
        if (backend != jit->backend) llvm_backend_destroy(backend);
        return false;
    }

    LLVMModuleRef llvm_module = static_cast<LLVMModuleRef>(
        vj::codegen::llvm_backend_module_handle_impl(backend));
    if (!llvm_module) {
        native_jit_set_error(jit, "LLVM backend did not produce a module");
        if (backend != jit->backend) llvm_backend_destroy(backend);
        return false;
    }

    // LLVM can materialize an address for a function even when one of its
    // user-defined cross-module calls is still unresolved.  Returning that
    // address would turn a failed promotion into a process crash on the first
    // call.  Runtime symbols are resolved from the loaded VJ process; every
    // other declaration must be supplied by another linked module before this
    // module may enter the executable tier.
    for (LLVMValueRef function = LLVMGetFirstFunction(llvm_module); function;
         function = LLVMGetNextFunction(function)) {
        if (!LLVMIsDeclaration(function)) continue;
        // A source module may contain declarations for managed VJ functions
        // that are not part of the native candidate's call graph.  Such a
        // declaration is not an external dependency of this JIT module; only
        // declarations with an LLVM use can affect executable code.  Requiring
        // every declaration to resolve incorrectly rejects an otherwise valid
        // scalar promotion when an unrelated managed function is present.
        if (!LLVMGetFirstUse(function)) continue;
        size_t name_length = 0;
        const char* name = LLVMGetValueName2(function, &name_length);
        if (!name || name_length == 0 ||
            (name_length >= 5 && strncmp(name, "llvm.", 5) == 0)) {
            continue;
        }
        char symbol_name[512] = {};
        if (name_length >= sizeof(symbol_name)) {
            native_jit_set_error(jit, "native module external name is too long");
            if (backend != jit->backend) llvm_backend_destroy(backend);
            return false;
        }
        memcpy(symbol_name, name, name_length);
        symbol_name[name_length] = '\0';
        if (!native_jit_lookup_symbol(jit, symbol_name) &&
            !native_jit_has_registered_symbol(jit, symbol_name)) {
            if (jit->defer_external_validation) {
                if (!native_jit_record_external(jit, symbol_name)) {
                    native_jit_set_error(jit, "out of memory recording native external");
                    if (backend != jit->backend) llvm_backend_destroy(backend);
                    return false;
                }
                continue;
            }
            char detail[1024] = {};
            std::snprintf(detail, sizeof(detail),
                          "native module has unresolved external '%s'", symbol_name);
            native_jit_set_error(jit, detail);
            if (backend != jit->backend) llvm_backend_destroy(backend);
            return false;
        }
    }
    char* error = nullptr;
    if (jit->module_count == 0) {
        if (LLVMCreateJITCompilerForModule(&jit->engine, llvm_module, 2, &error) != 0) {
            native_jit_set_error(jit, error ? error : "failed to create MCJIT engine");
            if (error) LLVMDisposeMessage(error);
            if (backend != jit->backend) llvm_backend_destroy(backend);
            return false;
        }
    } else {
        LLVMAddModule(jit->engine, llvm_module);
    }
    // Every resolved external must be mapped explicitly.  Symbol validation
    // alone is insufficient: MCJIT can accept an addressable function while
    // leaving a runtime call bound to a different process symbol (or null) on
    // hosts whose executable does not export its local symbols.  This matters
    // for both the minimal ABI and managed regions that call the VJ runtime.
    for (LLVMValueRef function = LLVMGetFirstFunction(llvm_module); function;
         function = LLVMGetNextFunction(function)) {
        if (!LLVMIsDeclaration(function)) continue;
        if (!LLVMGetFirstUse(function)) continue;
        size_t name_length = 0;
        const char* name = LLVMGetValueName2(function, &name_length);
        if (!name || name_length == 0) continue;
        char symbol_name[512] = {};
        if (name_length >= sizeof(symbol_name)) continue;
        memcpy(symbol_name, name, name_length);
        symbol_name[name_length] = '\0';
        void* address = native_jit_lookup_symbol(jit, symbol_name);
        if (address) LLVMAddGlobalMapping(jit->engine, function, address);
    }
    for (size_t index = 0; index < jit->symbol_count; ++index) {
        NativeJIT::Symbol const& symbol = jit->symbols[index];
        LLVMValueRef function = LLVMGetNamedFunction(llvm_module, symbol.name);
        if (function) {
            LLVMAddGlobalMapping(jit->engine, function, symbol.address);
            continue;
        }
        LLVMValueRef global = LLVMGetNamedGlobal(llvm_module, symbol.name);
        if (global) LLVMAddGlobalMapping(jit->engine, global, symbol.address);
    }
    // The execution engine owns the module after successful creation/addition.
    vj::codegen::llvm_backend_detach_module_impl(backend);
    if (backend != jit->backend) {
        auto* holder = static_cast<NativeJIT::BackendHolder*>(
            vj_heap_calloc(1, sizeof(NativeJIT::BackendHolder)));
        if (!holder) {
            native_jit_set_error(jit, "out of memory retaining LLVM backend context");
            return false;
        }
        holder->backend = backend;
        holder->next = jit->backend_holders;
        jit->backend_holders = holder;
    }
    NativeJIT::Module* record = static_cast<NativeJIT::Module*>(
        vj_heap_calloc(1, sizeof(NativeJIT::Module)));
    if (!record) {
        native_jit_set_error(jit, "out of memory recording native JIT module");
        return false;
    }
    record->source = module;
    record->next = jit->modules;
    jit->modules = record;
    ++jit->module_count;
    jit->module_added = true;
    return true;
#else
    (void)jit;
    (void)module;
    return false;
#endif
}

bool native_jit_add_module_graph(NativeJIT* jit, IRModule** modules, size_t count) {
#if VJ_HAS_LLVM
    if (!jit || !modules || count == 0) return false;
    jit->defer_external_validation = true;
    for (size_t index = 0; index < count; ++index) {
        if (!native_jit_add_module(jit, modules[index])) {
            jit->defer_external_validation = false;
            return false;
        }
    }
    jit->defer_external_validation = false;
    // Do not reject the entire module because it contains an unresolved
    // declaration outside the requested native entry's reachable call graph.
    // A retained VJ module intentionally contains both native candidates and
    // managed-only functions.  The old module-wide validation made an
    // unrelated managed function prevent a scalar candidate from reaching the
    // native tier.  MCJIT materializes the requested entry lazily; unresolved
    // declarations are therefore resolved at the entry boundary instead of
    // being treated as dependencies of every function in the module.
    return true;
#else
    (void)jit;
    (void)modules;
    (void)count;
    return false;
#endif
}

const char* native_jit_get_error(NativeJIT* jit) {
    return jit && jit->last_error[0] != '\0' ? jit->last_error : "";
}

void* native_jit_get_function(NativeJIT* jit, const char* name) {
#if VJ_HAS_LLVM
    if (!jit || !jit->engine || !name) return nullptr;
    // Portable tier bitcode deliberately keeps VJ functions internal so that
    // the payload cannot expose source-level symbols to the host process.
    // MCJIT's name lookup only finds linkable/exported symbols, while the
    // GlobalValue lookup is the supported path for an internal function in a
    // module already owned by the engine.
    LLVMValueRef function = nullptr;
    const LLVMBool find_result = LLVMFindFunction(jit->engine, name, &function);
    if (find_result == 0 && function &&
        !LLVMIsDeclaration(function)) {
        if (void* address = LLVMGetPointerToGlobal(jit->engine, function)) {
            return address;
        }
    }
    // LLVMFindFunction is the engine-owned lookup. Keep the module lookup as
    // a fallback for older LLVM C bindings that do not return internal
    // functions from LLVMFindFunction.
    for (NativeJIT::BitcodeContext* holder = jit->bitcode_contexts; holder;
         holder = holder->next) {
        function = LLVMGetNamedFunction(holder->module, name);
        if (!function || LLVMIsDeclaration(function)) continue;
        if (void* address = LLVMGetPointerToGlobal(jit->engine, function)) {
            return address;
        }
    }
    uint64_t address = LLVMGetFunctionAddress(jit->engine, name);
    // Mach-O JIT symbols use a leading underscore at the object/linker
    // boundary while VJ identities intentionally do not.
#if defined(__APPLE__)
    if (address == 0 && name[0] != '_') {
        char symbol_name[1024] = {};
        std::snprintf(symbol_name, sizeof(symbol_name), "_%s", name);
        address = LLVMGetFunctionAddress(jit->engine, symbol_name);
    }
#endif
    if (address != 0) {
        return reinterpret_cast<void*>(static_cast<uintptr_t>(address));
    }
    return nullptr;
#else
    (void)jit;
    (void)name;
    return nullptr;
#endif
}

void* native_jit_get_global(NativeJIT* jit, const char* name) {
#if VJ_HAS_LLVM
    if (!jit || !jit->engine || !name) return nullptr;
    uint64_t address = LLVMGetGlobalValueAddress(jit->engine, name);
    return reinterpret_cast<void*>(static_cast<uintptr_t>(address));
#else
    (void)jit;
    (void)name;
    return nullptr;
#endif
}

int64_t native_jit_run(NativeJIT* jit, const char* function_name) {
    JITFunction* function = reinterpret_cast<JITFunction*>(
        native_jit_get_function(jit, function_name));
    return function ? (*function)() : 0;
}

bool native_jit_resolve_function_ex(NativeJIT* jit, const char* function_name,
                                    void** out_entry, int64_t* out_param_count,
                                    bool* out_variadic, uint64_t* out_encoded_signature) {
    if (!jit || !function_name || function_name[0] == '\0' || !out_entry) return false;
    *out_entry = nullptr;
    if (out_param_count) *out_param_count = 0;
    if (out_variadic) *out_variadic = false;
    if (out_encoded_signature) *out_encoded_signature = 0;
    void* address = native_jit_get_function(jit, function_name);
    if (!address) {
        char detail[1024] = {};
        std::snprintf(detail, sizeof(detail), "native JIT function '%s' was not emitted",
                      function_name);
        native_jit_set_error(jit, detail);
        return false;
    }
    *out_entry = address;
    if (!out_param_count && !out_variadic && !out_encoded_signature) return true;

    char metadata_name[512] = {};
    constexpr const char* prefix = "__vj_dispatch_meta_";
    size_t offset = std::strlen(prefix);
    if (offset >= sizeof(metadata_name)) {
        native_jit_set_error(jit, "native JIT dispatch metadata name is too long");
        return false;
    }
    std::memcpy(metadata_name, prefix, offset);
    for (const char* cursor = function_name;
         *cursor && offset + 1 < sizeof(metadata_name); ++cursor) {
        const char value = *cursor;
        metadata_name[offset++] =
            ((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
             (value >= '0' && value <= '9') || value == '_') ? value : '_';
    }
    metadata_name[offset] = '\0';
    uint64_t* metadata = static_cast<uint64_t*>(
        native_jit_get_global(jit, metadata_name));
    if (!metadata) {
        char detail[1024] = {};
        std::snprintf(detail, sizeof(detail),
                      "native JIT dispatch metadata '%s' was not emitted", metadata_name);
        native_jit_set_error(jit, detail);
        return false;
    }
    const uint64_t encoded = *metadata;
    if (out_param_count) *out_param_count = static_cast<int64_t>(encoded & 0xffU);
    if (out_variadic) *out_variadic = (encoded & (UINT64_C(1) << 63)) != 0;
    if (out_encoded_signature) *out_encoded_signature = encoded;
    return true;
}

bool native_jit_promote_function(NativeJIT* jit, IRModule* module, const char* function_name,
                                 JITFunction** out_entry) {
    return native_jit_promote_function_ex(jit, module, function_name,
                                          reinterpret_cast<void**>(out_entry), nullptr, nullptr,
                                          nullptr);
}

bool native_jit_promote_function_ex(NativeJIT* jit, IRModule* module, const char* function_name,
                                    void** out_entry, int64_t* out_param_count,
                                    bool* out_variadic, uint64_t* out_encoded_signature) {
    if (!jit || !module || !function_name || function_name[0] == '\0' || !out_entry) {
        return false;
    }
    *out_entry = nullptr;
    if (out_param_count) *out_param_count = 0;
    if (out_variadic) *out_variadic = false;
    if (out_encoded_signature) *out_encoded_signature = 0;
    if (!native_jit_add_module(jit, module)) return false;
    if (jit->module_added && !jit->engine) {
        native_jit_set_error(jit, "native JIT execution engine was not created");
        return false;
    }
    return native_jit_resolve_function_ex(jit, function_name, out_entry,
                                          out_param_count, out_variadic,
                                          out_encoded_signature);
}
