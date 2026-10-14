// Native Code Generation Interface for VJ Language
// High-level API for compiling VJ programs to native executables

#ifndef VJ_NATIVE_CODEGEN_HPP
#define VJ_NATIVE_CODEGEN_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/bytecode.hpp"

// Forward declarations
struct IRModule;
struct LLVMBackend;

// ============================================================================
// Target Platform
// ============================================================================

enum NativePlatform {
    NATIVE_PLATFORM_LINUX_X64,
    NATIVE_PLATFORM_LINUX_ARM64,
    NATIVE_PLATFORM_MACOS_X64,
    NATIVE_PLATFORM_MACOS_ARM64,
    NATIVE_PLATFORM_WINDOWS_X64,
    NATIVE_PLATFORM_WASM,
    NATIVE_PLATFORM_HOST,       // Detect from current system
};

struct TargetInfo {
    NativePlatform platform;
    const char* target_triple;
    const char* cpu;
    const char* features;
    size_t pointer_size;        // 4 or 8 bytes
    bool is_little_endian;
};

// ============================================================================
// Output Type
// ============================================================================

enum NativeOutputType {
    NATIVE_OUTPUT_EXECUTABLE,   // Linked executable
    NATIVE_OUTPUT_SHARED_LIB,   // Shared library (.so/.dylib/.dll)
    NATIVE_OUTPUT_STATIC_LIB,   // Static library (.a/.lib)
    NATIVE_OUTPUT_OBJECT,       // Object file (.o/.obj)
    NATIVE_OUTPUT_ASSEMBLY,     // Assembly file (.s/.asm)
    NATIVE_OUTPUT_LLVM_IR,      // LLVM IR text (.ll)
    NATIVE_OUTPUT_LLVM_BC,      // LLVM bitcode (.bc)
};

// ============================================================================
// Compilation Options
// ============================================================================

struct NativeCompileOptions {
    // Target
    NativePlatform platform;
    const char* target_cpu;         // e.g., "skylake", "apple-m1"
    const char* target_features;    // e.g., "+avx2,+fma"
    
    // Optimization
    int opt_level;                  // 0-3 (corresponds to -O0 to -O3)
    bool opt_size;                  // Optimize for size (-Os)
    bool enable_lto;                // Link-time optimization
    // L5 isolated native workers require an exact translated-IR instruction
    // count. Ordinary AOT services use VM-style safepoints and must not pay a
    // runtime call before every generated instruction.
    bool exact_instruction_budget;
    // The isolated L5 worker exchanges strings, arrays, and objects across a
    // process boundary. Retain the corresponding native runtime ABI symbols
    // in its shared artifact even if the entry body has no direct call to one.
    bool retain_l5_worker_wire_abi;
    
    // Code generation
    bool pic;                       // Position Independent Code
    bool pie;                       // Position Independent Executable
    bool static_linking;            // Prefer static linking
    
    // Debug
    bool debug_info;                // Generate debug symbols
    // Emit opt-in native function frames for AOT feedback collection.
    bool native_feedback;
    bool strip_symbols;             // Strip symbols from output
    
    // Sanitizers
    bool asan;                      // Address sanitizer
    bool msan;                      // Memory sanitizer
    bool ubsan;                     // Undefined behavior sanitizer
    
    // Output
    NativeOutputType output_type;
    const char* output_path;
    
    // Linking
    const char** library_paths;     // -L paths
    size_t library_path_count;
    const char** libraries;         // -l libraries
    size_t library_count;
    const char** object_files;      // Additional object files
    size_t object_file_count;
    const char* entry_point;        // Entry function name (default: "main")
    const char* linker_script;      // Custom linker script
    
    // Runtime
    bool link_vj_runtime;           // Link VJ runtime library
    const char* runtime_path;       // Path to VJ runtime

    // Parallelism (0 = auto-detect CPU count)
    int job_count;

    // Incremental object cache (program LLVM .o); NULL disables
    const char* incremental_cache_dir;
    const char* cache_fingerprint;    // 64-char hex key from caller; NULL disables cache lookup

    // Optional prebuilt VJ stdlib native object (libvj_stdlib_native.o)
    const char* prebuilt_stdlib_object;

    // Explicit Workflow function entry for native source compilation. The
    // compiler lowers it to owned Workflow IR and the LLVM backend emits the
    // native runtime thunk; NULL preserves ordinary native compilation.
    const char* workflow_entry;

    const char* const* startup_initializer_symbols;
    size_t startup_initializer_symbol_count;

    // Introspection metadata retention for embedded native artifacts.
    BCMetadataProfile metadata_profile;
    // Optional standalone metadata sidecar for deployed native artifacts.
    const char* metadata_sidecar_path;

    // WASM-specific
    const char** wasm_exports;      // Explicit export names (auto-detected if NULL)
    size_t wasm_export_count;
    
};

// ============================================================================
// Compilation Result
// ============================================================================

struct NativeCompileDiagnostics {
    size_t warnings;
    size_t errors;
    char** messages;
    size_t message_count;
};

struct NativeCompileStats {
    double frontend_time_ms;    // IR translation time
    double opt_time_ms;         // Optimization time
    double codegen_time_ms;     // Code generation time
    double link_time_ms;        // Linking time
    double total_time_ms;

    size_t input_functions;
    size_t output_functions;    // After inlining
    size_t instructions_before_opt;
    size_t instructions_after_opt;

    size_t output_size_bytes;
    size_t text_section_bytes;
    size_t data_section_bytes;
};

struct NativeCompileResult {
    bool success;
    const char* output_path;
    char* error_message;
    NativeCompileDiagnostics diagnostics;
    NativeCompileStats stats;
};

// ============================================================================
// Native Compiler
// ============================================================================

struct NativeCompiler;

// Create/destroy compiler
NativeCompiler* native_compiler_create(void);
void native_compiler_destroy(NativeCompiler* compiler);
// Returns the last loader failure when the LLVM native backend is unavailable.
// The returned pointer remains owned by the native-codegen implementation.
const char* native_codegen_backend_last_error(void);
// Resolve the selected provider without loading it, for native cache identity.
bool native_codegen_backend_resolve_path(char* out_path, size_t out_path_size);

// Configuration
void native_compiler_set_options(NativeCompiler* compiler, const NativeCompileOptions* opts);
NativeCompileOptions native_compiler_default_options(void);
NativeCompileOptions native_compiler_release_options(void);
NativeCompileOptions native_compiler_debug_options(void);

// Get target info
TargetInfo native_get_host_target(void);
TargetInfo native_get_target_info(NativePlatform platform);
bool native_target_supported(NativePlatform platform);

// ============================================================================
// Compilation API
// ============================================================================

// Compile IR module to native code
NativeCompileResult native_compile(NativeCompiler* compiler, IRModule* module);

// Compile multiple modules (for LTO). module_fingerprints[i] enables per-module object cache.
NativeCompileResult native_compile_modules(NativeCompiler* compiler, 
                                            IRModule** modules, size_t count,
                                            const char** module_fingerprints);

// Compile from source file
NativeCompileResult native_compile_file(NativeCompiler* compiler, const char* source_path);

// Compile from source string
NativeCompileResult native_compile_string(NativeCompiler* compiler, 
                                           const char* source, const char* filename);

// Free compile result
void native_compile_result_free(NativeCompileResult* result);

// ============================================================================
// Linking API
// ============================================================================

struct NativeLinker;

// Create/destroy linker
NativeLinker* native_linker_create(NativePlatform platform);
void native_linker_destroy(NativeLinker* linker);

// Add inputs
void native_linker_add_object(NativeLinker* linker, const char* path);
void native_linker_add_archive(NativeLinker* linker, const char* path);
void native_linker_add_shared_lib(NativeLinker* linker, const char* name);
void native_linker_add_library_path(NativeLinker* linker, const char* path);

// Linker options
void native_linker_set_output(NativeLinker* linker, const char* path);
void native_linker_set_entry(NativeLinker* linker, const char* symbol);
void native_linker_set_shared(NativeLinker* linker, bool shared);
void native_linker_set_pie(NativeLinker* linker, bool pie);
void native_linker_set_static(NativeLinker* linker, bool static_link);
void native_linker_add_rpath(NativeLinker* linker, const char* path);
void native_linker_set_verbose(NativeLinker* linker, bool verbose);
void native_linker_set_strip(NativeLinker* linker, bool strip);

// Phase 5: Advanced Features

// 5.1: Link-Time Optimization
enum LTOMode {
    LTO_MODE_OFF,       // No LTO
    LTO_MODE_FULL,      // Full LTO (slower, better optimization)
    LTO_MODE_THIN,      // Thin LTO (faster, good optimization)
};
void native_linker_set_lto(NativeLinker* linker, LTOMode mode);

// 5.2: Incremental linking
void native_linker_set_incremental(NativeLinker* linker, bool incremental);
void native_linker_set_cache_dir(NativeLinker* linker, const char* dir);

// 5.3: Custom linker scripts
void native_linker_set_linker_script(NativeLinker* linker, const char* script_path);

// 5.4: Dead code elimination
void native_linker_set_gc_sections(NativeLinker* linker, bool enable);
void native_linker_set_print_gc_stats(NativeLinker* linker, bool enable);

// 5.5: Debug info handling
enum DebugInfoLevel {
    DEBUG_INFO_NONE,    // Strip all debug info
    DEBUG_INFO_LINE,    // Line number info only
    DEBUG_INFO_FULL,    // Full debug info
};
void native_linker_set_debug_info(NativeLinker* linker, DebugInfoLevel level);
void native_linker_set_split_debug(NativeLinker* linker, bool enable);  // .dSYM or .pdb
void native_linker_set_dwarf_version(NativeLinker* linker, int version); // 2, 3, 4, 5

// 5.6: Security features
void native_linker_set_stack_protector(NativeLinker* linker, bool enable);
void native_linker_set_relro(NativeLinker* linker, bool full);  // RELRO (full=now, false=lazy)
void native_linker_set_nx(NativeLinker* linker, bool enable);   // NX/DEP
void native_linker_set_fortify(NativeLinker* linker, bool enable); // _FORTIFY_SOURCE

// 5.7: Library versioning
void native_linker_set_soname(NativeLinker* linker, const char* soname); // Linux .so.1.2.3
void native_linker_set_compatibility_version(NativeLinker* linker, const char* version); // macOS
void native_linker_set_current_version(NativeLinker* linker, const char* version); // macOS

// 5.8: Framework support (macOS)
void native_linker_add_framework(NativeLinker* linker, const char* name);
void native_linker_add_framework_path(NativeLinker* linker, const char* path);

// 5.9: Universal binaries (macOS)
void native_linker_add_architecture(NativeLinker* linker, const char* arch); // x86_64, arm64
void native_linker_set_create_universal(NativeLinker* linker, bool enable);

// WASM exports
void native_linker_add_wasm_export(NativeLinker* linker, const char* name);
const char** native_linker_get_wasm_exports(NativeLinker* linker, size_t* count);

// Execute linking
bool native_linker_link(NativeLinker* linker, char** error_out);
/** Free an error string returned through native_linker_link(). */
void native_linker_free_error(char* error);

// Accessor functions (for internal use by backends)
const char** native_linker_get_object_files(NativeLinker* linker, size_t* count);
const char** native_linker_get_archives(NativeLinker* linker, size_t* count);
const char** native_linker_get_shared_libs(NativeLinker* linker, size_t* count);
const char** native_linker_get_library_paths(NativeLinker* linker, size_t* count);
const char** native_linker_get_rpaths(NativeLinker* linker, size_t* count);
const char* native_linker_get_output_path(NativeLinker* linker);
const char* native_linker_get_entry_point(NativeLinker* linker);
bool native_linker_is_shared(NativeLinker* linker);
bool native_linker_is_static(NativeLinker* linker);
bool native_linker_is_pie(NativeLinker* linker);
bool native_linker_is_verbose(NativeLinker* linker);
bool native_linker_is_strip(NativeLinker* linker);

// Phase 5: Advanced feature accessors
const char* native_linker_get_linker_script(NativeLinker* linker);
const char* native_linker_get_cache_dir(NativeLinker* linker);
const char* native_linker_get_soname(NativeLinker* linker);
const char* native_linker_get_compat_version(NativeLinker* linker);
const char* native_linker_get_current_version(NativeLinker* linker);
const char** native_linker_get_frameworks(NativeLinker* linker, size_t* count);
const char** native_linker_get_framework_paths(NativeLinker* linker, size_t* count);
const char** native_linker_get_architectures(NativeLinker* linker, size_t* count);
LTOMode native_linker_get_lto_mode(NativeLinker* linker);
DebugInfoLevel native_linker_get_debug_info(NativeLinker* linker);
int native_linker_get_dwarf_version(NativeLinker* linker);
bool native_linker_is_incremental(NativeLinker* linker);
bool native_linker_is_gc_sections(NativeLinker* linker);
bool native_linker_is_print_gc_stats(NativeLinker* linker);
bool native_linker_is_split_debug(NativeLinker* linker);
bool native_linker_is_stack_protector(NativeLinker* linker);
bool native_linker_is_relro_full(NativeLinker* linker);
bool native_linker_is_nx_enabled(NativeLinker* linker);
bool native_linker_is_fortify(NativeLinker* linker);
bool native_linker_is_create_universal(NativeLinker* linker);
const char** native_linker_get_wasm_exports(NativeLinker* linker, size_t* count);

// ============================================================================
// Debug Info
// ============================================================================

struct DebugCompileUnit {
    const char* filename;
    const char* directory;
    const char* producer;           // Compiler identification
    uint32_t language;              // DWARF language code
    bool optimized;
};

struct DebugFunction {
    const char* name;
    uint32_t line;
    uint32_t column;
    bool is_definition;
    bool is_local;
};

struct DebugVariable {
    const char* name;
    uint32_t line;
    uint32_t arg_number;            // 0 for locals, 1+ for args
};

// Debug info builder
struct DebugInfoBuilder;

DebugInfoBuilder* debug_info_create(LLVMBackend* backend);
void debug_info_destroy(DebugInfoBuilder* builder);

void debug_info_set_compile_unit(DebugInfoBuilder* builder, const DebugCompileUnit* cu);
void debug_info_begin_function(DebugInfoBuilder* builder, const DebugFunction* func);
void debug_info_end_function(DebugInfoBuilder* builder);
void debug_info_add_variable(DebugInfoBuilder* builder, const DebugVariable* var);
void debug_info_set_location(DebugInfoBuilder* builder, uint32_t line, uint32_t column);
void debug_info_finalize(DebugInfoBuilder* builder);

// ============================================================================
// Object File Utilities
// ============================================================================

// Object file types are defined in object_file.h
#include "vj/object_file.hpp"

// ============================================================================
// Assembly Utilities
// ============================================================================

// Assemble file
bool native_assemble(const char* input_asm, const char* output_obj, 
                     NativePlatform platform, char** error_out);

// Disassemble object/executable
char* native_disassemble(const char* input_path, const char* function_name);

// ============================================================================
// Platform Detection
// ============================================================================

// Get current platform
NativePlatform native_detect_platform(void);

// Platform info
const char* native_platform_name(NativePlatform platform);
const char* native_platform_triple(NativePlatform platform);
const char* native_platform_object_ext(NativePlatform platform);
const char* native_platform_exe_ext(NativePlatform platform);
const char* native_platform_shared_ext(NativePlatform platform);
const char* native_platform_static_ext(NativePlatform platform);

// Find system tools
const char* native_find_linker(NativePlatform platform);
const char* native_find_assembler(NativePlatform platform);
const char* native_find_archiver(NativePlatform platform);

// ============================================================================
// Cross-Compilation Support
// ============================================================================

struct CrossCompileConfig {
    NativePlatform target;
    const char* sysroot;            // Target system root
    const char* toolchain_prefix;   // e.g., "aarch64-linux-gnu-"
    const char** include_paths;
    size_t include_path_count;
    const char** library_paths;
    size_t library_path_count;
};

// Configure cross-compilation
void native_compiler_set_cross_config(NativeCompiler* compiler, 
                                       const CrossCompileConfig* config);

// ============================================================================
// Experimental in-process native tier.  The entry ABI supports fixed-arity
// functions with signature metadata. Runtime-backed modules use a minimal,
// contract-derived declaration set; explicit symbol registration remains
// available for symbols outside the loaded VJ runtime.
// ============================================================================

struct NativeJIT;

// Process-independent native-tier input envelope. The payload contains
// target-specific LLVM bitcode, never process-local code addresses.
#define VJ_NATIVE_TIER_INPUT_MAGIC 0x564A4E54U /* VJNT */
#define VJ_NATIVE_TIER_INPUT_VERSION 1U
#define VJ_NATIVE_TIER_TARGET_TRIPLE_SIZE 128U
struct VjNativeTierInputHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t backend_abi_version;
    uint32_t reserved;
    uint64_t bitcode_size;
    uint64_t module_name_hash;
    char target_triple[VJ_NATIVE_TIER_TARGET_TRIPLE_SIZE];
};

using NativeJITSymbolResolver = void* (*)(const char* name, void* context);

// Create JIT compiler
NativeJIT* native_jit_create(void);
void native_jit_destroy(NativeJIT* jit);

// Register an explicitly owned runtime symbol before adding a module. The
// address is borrowed and must remain valid for the lifetime of the JIT.
bool native_jit_register_symbol(NativeJIT* jit, const char* name, void* address);
bool native_jit_set_symbol_resolver(NativeJIT* jit, NativeJITSymbolResolver resolver,
                                    void* context);

// Add module to JIT
bool native_jit_add_module(NativeJIT* jit, IRModule* module);
bool native_jit_add_bitcode(NativeJIT* jit, const uint8_t* data, size_t size);
bool native_jit_add_bitcode_for_module(NativeJIT* jit, const uint8_t* data, size_t size,
                                       const char* module_name);
bool native_compile_bitcode(IRModule* module, uint8_t** data_out, size_t* size_out);
bool native_jit_add_module_graph(NativeJIT* jit, IRModule** modules, size_t count);

// Return the most recent module-translation or JIT-link failure. The pointer
// is owned by the JIT and remains valid until its next operation or destroy.
const char* native_jit_get_error(NativeJIT* jit);

// Look up symbol
void* native_jit_get_function(NativeJIT* jit, const char* name);
void* native_jit_get_global(NativeJIT* jit, const char* name);
bool native_jit_resolve_function_ex(NativeJIT* jit, const char* function_name,
                                    void** out_entry, int64_t* out_param_count,
                                    bool* out_variadic, uint64_t* out_encoded_signature);

// Execute function
using JITFunction = int64_t(void);
int64_t native_jit_run(NativeJIT* jit, const char* function_name);

// Compile the retained module and resolve one strict zero-argument native
// entry. The JIT remains owned by the caller and must outlive the returned
// entry; the VM layer owns installation into VjFunction.
bool native_jit_promote_function(NativeJIT* jit, struct IRModule* module,
                                 const char* function_name, JITFunction** out_entry);

// Promote a function and return its generated address together with the
// versioned dispatch signature.  This is the parameterized tier contract;
// callers must not invoke the address without using the returned metadata.
bool native_jit_promote_function_ex(NativeJIT* jit, struct IRModule* module,
                                    const char* function_name, void** out_entry,
                                    int64_t* out_param_count, bool* out_variadic,
                                    uint64_t* out_encoded_signature);

// Resolve prebuilt VJ stdlib native object produced by zig build.
bool native_resolve_vj_stdlib_native_object(char* out, size_t out_size);


#endif // VJ_NATIVE_CODEGEN_H
