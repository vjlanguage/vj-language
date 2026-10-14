// LLVM Backend for VJ Language
// Translates VJ IR to LLVM IR for native code generation

#ifndef VJ_LLVM_BACKEND_HPP
#define VJ_LLVM_BACKEND_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// Forward declarations for VJ IR types
struct IRModule;
struct IRFunction;
struct IRBasicBlock;
struct IRInstruction;
struct IRValue;
struct IRType;

// ============================================================================
// LLVM Backend Configuration
// ============================================================================

// Target architectures
enum LLVMTargetArch {
    LLVM_TARGET_X86_64,
    LLVM_TARGET_AARCH64,
    LLVM_TARGET_ARM,
    LLVM_TARGET_WASM32,
    LLVM_TARGET_WASM64,
    LLVM_TARGET_HOST,       // Native host target
};

// Optimization levels
enum LLVMOptLevel {
    LLVM_OPT_NONE = 0,      // -O0
    LLVM_OPT_LESS = 1,      // -O1
    LLVM_OPT_DEFAULT = 2,   // -O2
    LLVM_OPT_AGGRESSIVE = 3,// -O3
    LLVM_OPT_SIZE = 4,      // -Os
    LLVM_OPT_SIZE_MIN = 5,  // -Oz
};

// Relocation model (VJ wrapper to avoid conflicts with LLVM types)
enum VjRelocModel {
    VJ_RELOC_DEFAULT,
    VJ_RELOC_STATIC,      // Static linking
    VJ_RELOC_PIC,         // Position Independent Code
    VJ_RELOC_DYNAMIC_NO_PIC,
};

// Code model (VJ wrapper to avoid conflicts with LLVM types)
enum VjCodeModel {
    VJ_CODE_MODEL_DEFAULT,
    VJ_CODE_MODEL_SMALL,
    VJ_CODE_MODEL_KERNEL,
    VJ_CODE_MODEL_MEDIUM,
    VJ_CODE_MODEL_LARGE,
};

// Output file type
enum LLVMOutputType {
    LLVM_OUTPUT_ASSEMBLY,   // .s file
    LLVM_OUTPUT_OBJECT,     // .o file
    LLVM_OUTPUT_LLVM_IR,    // .ll file (text)
    LLVM_OUTPUT_LLVM_BC,    // .bc file (bitcode)
};

// Backend configuration
struct LLVMBackendConfig {
    LLVMTargetArch target_arch;
    const char* target_triple;      // e.g., "x86_64-unknown-linux-gnu"
    const char* target_cpu;         // e.g., "generic", "skylake"
    const char* target_features;    // e.g., "+avx2,+fma"

    LLVMOptLevel opt_level;
    VjRelocModel reloc_model;
    VjCodeModel code_model;

    bool enable_lto;                // Link-Time Optimization
    bool enable_debug_info;         // Generate debug symbols
    // Emit opt-in native function frames for AOT feedback collection.
    bool enable_native_feedback;
    bool enable_sanitizers;         // Address/Memory sanitizers
    bool enable_vectorization;      // Auto-vectorization
    bool enable_unroll_loops;       // Loop unrolling
    bool enable_runtime_abi;        // Declare/link VJ native runtime ABI
    bool minimal_runtime_abi;       // Declare only runtime calls used by this module
    // Emit one L5 budget tick per translated IR instruction. This is only
    // valid for the isolated L5 worker, which reports an exact instruction
    // count to its capability host.
    bool emit_exact_instruction_ticks;
    bool retain_l5_worker_wire_abi;

    // Output options
    LLVMOutputType output_type;
    const char* output_path;
    // Workflow object emission is embeddable and must not synthesize main;
    // executable emission retains the generated CLI entry point.
    bool emit_workflow_main;

    const char* const* startup_initializer_symbols;
    size_t startup_initializer_symbol_count;
};

// ============================================================================
// LLVM Context and Module (Opaque wrappers)
// ============================================================================

struct LLVMBackendContext;
struct LLVMBackendModule;
struct LLVMBackendBuilder;
struct LLVMBackendValue;
struct LLVMBackendType;
struct LLVMBackendBlock;

// Native closure lowering runs before LLVM translation and needs the same
// compiler-owned stackless continuation classification as the backend.
bool native_classify_stackless_candidate(IRFunction* function);

// ============================================================================
// Compilation Result
// ============================================================================

struct LLVMCompileResult {
    bool success;
    char* error_message;

    // Output info
    const char* output_path;
    size_t output_size;

    // Statistics
    double compile_time_ms;
    size_t functions_compiled;
    size_t instructions_generated;
    size_t optimizations_applied;
};

// ============================================================================
// Value Mapping (VJ IR value -> LLVM value)
// ============================================================================

struct ValueMapping {
    IRValue* vj_value;
    LLVMBackendValue* llvm_value;
};

struct ValueMap {
    ValueMapping* mappings;
    size_t count;
    size_t capacity;
};

// ============================================================================
// Type Mapping (VJ IR type -> LLVM type)
// ============================================================================

struct TypeMapping {
    IRType* vj_type;
    LLVMBackendType* llvm_type;
};

struct TypeMap {
    TypeMapping* mappings;
    size_t count;
    size_t capacity;
};

struct LLVMBackendBlockMap {
    IRBasicBlock** vj_blocks;
    LLVMBackendBlock** llvm_blocks;
    size_t count;
};

struct LLVMBackendDebugState {
    void* di_builder;
    void* compile_unit;
    void* current_scope;
    const char* current_file;
    uint32_t current_line;
};

struct LLVMBackendStats {
    size_t functions_compiled;
    size_t instructions_generated;
    size_t phi_nodes_lowered;
    size_t calls_inlined;
};

// ============================================================================
// Backend State
// ============================================================================

struct LLVMBackendRuntimeFunctions {
    LLVMBackendValue* gc_alloc;
    LLVMBackendValue* gc_collect;
    LLVMBackendValue* array_new;
    LLVMBackendValue* array_get;
    LLVMBackendValue* array_set;
    LLVMBackendValue* string_new;
    LLVMBackendValue* string_concat;
    LLVMBackendValue* print;
    LLVMBackendValue* panic;
};

struct LLVMBackend {
    LLVMBackendContext* context;
    LLVMBackendModule* module;
    LLVMBackendBuilder* builder;

    LLVMBackendConfig config;

    // Value and type caches
    ValueMap value_map;
    TypeMap type_map;

    // Current function context
    IRFunction* current_function;
    LLVMBackendValue* current_llvm_function;

    // Block mapping
    LLVMBackendBlockMap block_map;

    // Runtime function references
    LLVMBackendRuntimeFunctions runtime;

    // Debug info
    LLVMBackendDebugState debug;

    // Statistics
    LLVMBackendStats stats;

};

// ============================================================================
// Backend Lifecycle
// ============================================================================

// Initialize LLVM (call once at program start)
bool llvm_backend_initialize(void);
void llvm_backend_shutdown(void);

// Create/destroy backend instance
LLVMBackend* llvm_backend_create(const LLVMBackendConfig* config);
void llvm_backend_destroy(LLVMBackend* backend);

// Default configuration
LLVMBackendConfig llvm_backend_default_config(void);
LLVMBackendConfig llvm_backend_config_for_target(LLVMTargetArch arch);

// ============================================================================
// Compilation Pipeline
// ============================================================================

// Main compilation entry point
LLVMCompileResult llvm_backend_compile(LLVMBackend* backend, IRModule* module);

// Step-by-step compilation (for fine-grained control)
bool llvm_backend_translate_module(LLVMBackend* backend, IRModule* module);
bool llvm_backend_optimize(LLVMBackend* backend);
bool llvm_backend_emit_code(LLVMBackend* backend, const char* output_path);

// Verify generated LLVM IR
bool llvm_backend_verify(LLVMBackend* backend, char** error_out);

// ============================================================================
// IR Translation
// ============================================================================

// Type translation
LLVMBackendType* llvm_translate_type(LLVMBackend* backend, IRType* type);
LLVMBackendType* llvm_get_runtime_type(LLVMBackend* backend, const char* name);

// Function translation
bool llvm_translate_function(LLVMBackend* backend, IRFunction* func);
bool llvm_translate_block(LLVMBackend* backend, IRBasicBlock* block);
bool llvm_translate_instruction(LLVMBackend* backend, IRInstruction* inst);

// Value translation/lookup
LLVMBackendValue* llvm_translate_value(LLVMBackend* backend, IRValue* value);
LLVMBackendValue* llvm_lookup_value(LLVMBackend* backend, IRValue* value);
void llvm_map_value(LLVMBackend* backend, IRValue* vj, LLVMBackendValue* llvm);

// Block translation/lookup
LLVMBackendBlock* llvm_translate_block_ref(LLVMBackend* backend, IRBasicBlock* block);
LLVMBackendBlock* llvm_lookup_block(LLVMBackend* backend, IRBasicBlock* block);

// ============================================================================
// Instruction Builders
// ============================================================================

// Arithmetic
LLVMBackendValue* llvm_build_add(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_sub(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_mul(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_div(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, bool is_signed, const char* name);
LLVMBackendValue* llvm_build_rem(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, bool is_signed, const char* name);
LLVMBackendValue* llvm_build_neg(LLVMBackend* backend, LLVMBackendValue* val,
                                  const char* name);

// Floating point arithmetic
LLVMBackendValue* llvm_build_fadd(LLVMBackend* backend, LLVMBackendValue* lhs,
                                   LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_fsub(LLVMBackend* backend, LLVMBackendValue* lhs,
                                   LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_fmul(LLVMBackend* backend, LLVMBackendValue* lhs,
                                   LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_fdiv(LLVMBackend* backend, LLVMBackendValue* lhs,
                                   LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_fneg(LLVMBackend* backend, LLVMBackendValue* val,
                                   const char* name);

// Bitwise
LLVMBackendValue* llvm_build_and(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_or(LLVMBackend* backend, LLVMBackendValue* lhs,
                                 LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_xor(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_shl(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, const char* name);
LLVMBackendValue* llvm_build_shr(LLVMBackend* backend, LLVMBackendValue* lhs,
                                  LLVMBackendValue* rhs, bool is_signed, const char* name);
LLVMBackendValue* llvm_build_not(LLVMBackend* backend, LLVMBackendValue* val,
                                  const char* name);

// Comparisons
LLVMBackendValue* llvm_build_icmp(LLVMBackend* backend, int predicate,
                                   LLVMBackendValue* lhs, LLVMBackendValue* rhs,
                                   const char* name);
LLVMBackendValue* llvm_build_fcmp(LLVMBackend* backend, int predicate,
                                   LLVMBackendValue* lhs, LLVMBackendValue* rhs,
                                   const char* name);

// Memory
LLVMBackendValue* llvm_build_alloca(LLVMBackend* backend, LLVMBackendType* type,
                                     const char* name);
LLVMBackendValue* llvm_build_load(LLVMBackend* backend, LLVMBackendType* type,
                                   LLVMBackendValue* ptr, const char* name);
void llvm_build_store(LLVMBackend* backend, LLVMBackendValue* val,
                      LLVMBackendValue* ptr);
LLVMBackendValue* llvm_build_gep(LLVMBackend* backend, LLVMBackendType* type,
                                  LLVMBackendValue* ptr, LLVMBackendValue** indices,
                                  size_t num_indices, const char* name);

// Control flow
void llvm_build_br(LLVMBackend* backend, LLVMBackendBlock* dest);
void llvm_build_cond_br(LLVMBackend* backend, LLVMBackendValue* cond,
                        LLVMBackendBlock* then_block, LLVMBackendBlock* else_block);
void llvm_build_ret(LLVMBackend* backend, LLVMBackendValue* val);
void llvm_build_ret_void(LLVMBackend* backend);

// Function calls
LLVMBackendValue* llvm_build_call(LLVMBackend* backend, LLVMBackendType* func_type,
                                   LLVMBackendValue* func, LLVMBackendValue** args,
                                   size_t num_args, const char* name);

// PHI nodes
LLVMBackendValue* llvm_build_phi(LLVMBackend* backend, LLVMBackendType* type,
                                  const char* name);
void llvm_phi_add_incoming(LLVMBackendValue* phi, LLVMBackendValue* val,
                           LLVMBackendBlock* block);

// Type conversions
LLVMBackendValue* llvm_build_trunc(LLVMBackend* backend, LLVMBackendValue* val,
                                    LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_zext(LLVMBackend* backend, LLVMBackendValue* val,
                                   LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_sext(LLVMBackend* backend, LLVMBackendValue* val,
                                   LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_fptrunc(LLVMBackend* backend, LLVMBackendValue* val,
                                      LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_fpext(LLVMBackend* backend, LLVMBackendValue* val,
                                    LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_sitofp(LLVMBackend* backend, LLVMBackendValue* val,
                                     LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_fptosi(LLVMBackend* backend, LLVMBackendValue* val,
                                     LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_bitcast(LLVMBackend* backend, LLVMBackendValue* val,
                                      LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_inttoptr(LLVMBackend* backend, LLVMBackendValue* val,
                                       LLVMBackendType* dest_type, const char* name);
LLVMBackendValue* llvm_build_ptrtoint(LLVMBackend* backend, LLVMBackendValue* val,
                                       LLVMBackendType* dest_type, const char* name);

// Misc
LLVMBackendValue* llvm_build_select(LLVMBackend* backend, LLVMBackendValue* cond,
                                     LLVMBackendValue* then_val, LLVMBackendValue* else_val,
                                     const char* name);
void llvm_build_unreachable(LLVMBackend* backend);

// ============================================================================
// Debug Info Generation
// ============================================================================

void llvm_debug_init(LLVMBackend* backend, const char* filename, const char* directory);
void llvm_debug_finalize(LLVMBackend* backend);

void llvm_debug_set_location(LLVMBackend* backend, uint32_t line, uint32_t column);
void llvm_debug_push_scope(LLVMBackend* backend, IRFunction* func);
void llvm_debug_pop_scope(LLVMBackend* backend);

void llvm_debug_emit_variable(LLVMBackend* backend, const char* name,
                              LLVMBackendValue* value, IRType* type,
                              uint32_t line);
void llvm_debug_emit_function(LLVMBackend* backend, IRFunction* func);

// ============================================================================
// Optimization Passes
// ============================================================================

enum LLVMPassKind {
    LLVM_PASS_ALWAYS_INLINE,
    LLVM_PASS_ARGPROMOTION,
    LLVM_PASS_CFG_SIMPLIFY,
    LLVM_PASS_DEAD_ARG_ELIM,
    LLVM_PASS_DEAD_STORE_ELIM,
    LLVM_PASS_EARLY_CSE,
    LLVM_PASS_FUNCTION_INLINE,
    LLVM_PASS_GVN,
    LLVM_PASS_INST_COMBINE,
    LLVM_PASS_JUMP_THREADING,
    LLVM_PASS_LICM,
    LLVM_PASS_LOOP_ROTATE,
    LLVM_PASS_LOOP_UNROLL,
    LLVM_PASS_LOOP_VECTORIZE,
    LLVM_PASS_MEM2REG,
    LLVM_PASS_MEMCPY_OPT,
    LLVM_PASS_REASSOCIATE,
    LLVM_PASS_SCCP,
    LLVM_PASS_SLP_VECTORIZE,
    LLVM_PASS_SROA,
    LLVM_PASS_TAIL_CALL_ELIM,
};

void llvm_backend_add_pass(LLVMBackend* backend, LLVMPassKind pass);
void llvm_backend_run_passes(LLVMBackend* backend);

// ============================================================================
// Target Machine
// ============================================================================

// Get available targets
const char** llvm_get_available_targets(size_t* count);
const char* llvm_get_host_triple(void);
const char* llvm_get_host_cpu(void);
const char* llvm_get_host_features(void);

// Target-specific info
size_t llvm_get_pointer_size(LLVMBackend* backend);
size_t llvm_get_type_size(LLVMBackend* backend, LLVMBackendType* type);
size_t llvm_get_type_alignment(LLVMBackend* backend, LLVMBackendType* type);

// ============================================================================
// LLVM IR Output
// ============================================================================

// Print LLVM IR (for debugging)
void llvm_print_module(LLVMBackend* backend);
void llvm_print_function(LLVMBackend* backend, LLVMBackendValue* func);

// Write to file
bool llvm_write_ir_to_file(LLVMBackend* backend, const char* path);
bool llvm_write_bitcode_to_file(LLVMBackend* backend, const char* path);

/** Copy optimized LLVM bitcode into a caller-owned VJ buffer. */
bool llvm_write_bitcode_to_memory(LLVMBackend* backend, uint8_t** data_out,
                                  size_t* size_out);

// Get as string
char* llvm_get_ir_string(LLVMBackend* backend);

// ============================================================================
// LTO (Link-Time Optimization)
// ============================================================================

struct LLVMLTOContext;

LLVMLTOContext* llvm_lto_create(void);
void llvm_lto_destroy(LLVMLTOContext* lto);

bool llvm_lto_add_module(LLVMLTOContext* lto, const char* path);
bool llvm_lto_add_bitcode(LLVMLTOContext* lto, const void* data, size_t size);
bool llvm_lto_optimize(LLVMLTOContext* lto, LLVMOptLevel level);
bool llvm_lto_emit(LLVMLTOContext* lto, const char* output_path);

// ============================================================================
// Error Handling
// ============================================================================

const char* llvm_backend_get_error(LLVMBackend* backend);
void llvm_backend_clear_error(LLVMBackend* backend);

// ============================================================================
// Intrinsics
// ============================================================================

LLVMBackendValue* llvm_get_intrinsic(LLVMBackend* backend, const char* name,
                                      LLVMBackendType** types, size_t num_types);

// Common intrinsics
LLVMBackendValue* llvm_intrinsic_memcpy(LLVMBackend* backend);
LLVMBackendValue* llvm_intrinsic_memmove(LLVMBackend* backend);
LLVMBackendValue* llvm_intrinsic_memset(LLVMBackend* backend);
LLVMBackendValue* llvm_intrinsic_sqrt(LLVMBackend* backend, bool is_double);
LLVMBackendValue* llvm_intrinsic_pow(LLVMBackend* backend, bool is_double);
LLVMBackendValue* llvm_intrinsic_sin(LLVMBackend* backend, bool is_double);
LLVMBackendValue* llvm_intrinsic_cos(LLVMBackend* backend, bool is_double);
LLVMBackendValue* llvm_intrinsic_floor(LLVMBackend* backend, bool is_double);
LLVMBackendValue* llvm_intrinsic_ceil(LLVMBackend* backend, bool is_double);

// Overflow-checking intrinsics
LLVMBackendValue* llvm_intrinsic_sadd_overflow(LLVMBackend* backend, LLVMBackendType* type);
LLVMBackendValue* llvm_intrinsic_ssub_overflow(LLVMBackend* backend, LLVMBackendType* type);
LLVMBackendValue* llvm_intrinsic_smul_overflow(LLVMBackend* backend, LLVMBackendType* type);

#endif // VJ_LLVM_BACKEND_H
