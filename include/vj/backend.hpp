/**
 * VJ Language Backend Interface
 * 
 * This module provides the abstraction layer for code generation backends.
 * It supports multiple target architectures and output formats:
 * 
 * - Bytecode: Stack-based bytecode for the VJ VM
 * - Native: Direct machine code generation (x86-64, ARM64, RISC-V)
 * - Register VM: Register-based bytecode (future)
 * - WASM: WebAssembly output (future)
 * 
 * Architecture:
 * 
 *   IR Module
 *       |
 *       v
 *   +----------+     +----------+     +----------+
 *   | Backend  | --> | Lowering | --> | Emitter  |
 *   +----------+     +----------+     +----------+
 *       |                                  |
 *       v                                  v
 *   Target Info                      Output Buffer
 * 
 * The backend interface provides:
 * - Target machine abstraction
 * - Code generation pipeline
 * - Output format handling
 * - Backend registration and discovery
 */

#ifndef VJ_BACKEND_HPP
#define VJ_BACKEND_HPP

#include "vj/ir.hpp"
#include "vj/regalloc.hpp"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

// Forward declarations
struct Backend;
struct BackendContext;
struct BackendOutput;
struct BackendPass;
struct BackendRegistry;
struct CodeBuffer;

// ============================================================================
// Backend Types and Constants
// ============================================================================

/**
 * Backend output formats
 */
enum BackendOutputFormat {
    BACKEND_OUTPUT_BYTECODE,        // VJ bytecode for interpreter
    BACKEND_OUTPUT_NATIVE_OBJ,      // Native object file (.o)
    BACKEND_OUTPUT_NATIVE_ASM,      // Native assembly text
    BACKEND_OUTPUT_NATIVE_EXE,      // Native executable
    BACKEND_OUTPUT_REGISTER_VM,     // Register-based VM bytecode
    BACKEND_OUTPUT_WASM,            // WebAssembly
    BACKEND_OUTPUT_LLVM_IR,         // LLVM IR (for LLVM backend)
    BACKEND_OUTPUT_C,               // C source code
    BACKEND_OUTPUT_COUNT
};

/**
 * Backend capabilities flags
 */
enum BackendCapability {
    BACKEND_CAP_NONE            = 0,
    BACKEND_CAP_JIT             = 1 << 0,   // Supports JIT compilation
    BACKEND_CAP_AOT             = 1 << 1,   // Supports ahead-of-time compilation
    BACKEND_CAP_DEBUG_INFO      = 1 << 2,   // Can emit debug information
    BACKEND_CAP_PROFILING       = 1 << 3,   // Supports profiling hooks
    BACKEND_CAP_EXCEPTION       = 1 << 4,   // Supports exceptions
    BACKEND_CAP_GC              = 1 << 5,   // Supports garbage collection
    BACKEND_CAP_THREADS         = 1 << 6,   // Thread-safe code generation
    BACKEND_CAP_INCREMENTAL     = 1 << 7,   // Incremental compilation
    BACKEND_CAP_POSITION_INDEP  = 1 << 8,   // Position-independent code
    BACKEND_CAP_TAIL_CALL       = 1 << 9,   // Tail call optimization
    BACKEND_CAP_SIMD            = 1 << 10,  // SIMD instructions
    BACKEND_CAP_ALL             = 0xFFFF
};

/**
 * Backend optimization level
 */
enum BackendOptLevel {
    BACKEND_OPT_NONE,               // -O0: No optimization
    BACKEND_OPT_BASIC,              // -O1: Basic optimizations
    BACKEND_OPT_STANDARD,           // -O2: Standard optimizations
    BACKEND_OPT_AGGRESSIVE,         // -O3: Aggressive optimizations
    BACKEND_OPT_SIZE,               // -Os: Optimize for size
    BACKEND_OPT_DEBUG               // -Og: Optimize for debugging
};

/**
 * Backend error codes
 */
enum BackendError {
    BACKEND_OK = 0,
    BACKEND_ERR_UNKNOWN,
    BACKEND_ERR_INVALID_INPUT,
    BACKEND_ERR_UNSUPPORTED_TARGET,
    BACKEND_ERR_UNSUPPORTED_FEATURE,
    BACKEND_ERR_OUT_OF_MEMORY,
    BACKEND_ERR_CODEGEN_FAILED,
    BACKEND_ERR_EMIT_FAILED,
    BACKEND_ERR_LINK_FAILED,
    BACKEND_ERR_IO_FAILED,
    BACKEND_ERR_NOT_IMPLEMENTED
};

// ============================================================================
// Code Buffer
// ============================================================================

/**
 * Buffer for generated code
 */
struct CodeBuffer {
    uint8_t* data;              // Code data
    size_t size;                // Current size
    size_t capacity;            // Allocated capacity
    
    // Section tracking
    size_t text_offset;         // Code section start
    size_t text_size;           // Code section size
    size_t data_offset;         // Data section start
    size_t data_size;           // Data section size
    size_t rodata_offset;       // Read-only data section start
    size_t rodata_size;         // Read-only data section size
    size_t bss_size;            // Uninitialized data size
};

/**
 * Create code buffer
 */
CodeBuffer* code_buffer_create(size_t initial_capacity);

/**
 * Destroy code buffer
 */
void code_buffer_destroy(CodeBuffer* buf);

/**
 * Append data to code buffer
 */
bool code_buffer_append(CodeBuffer* buf, const void* data, size_t size);

/**
 * Append single byte
 */
bool code_buffer_emit8(CodeBuffer* buf, uint8_t value);

/**
 * Append 16-bit value (little-endian)
 */
bool code_buffer_emit16(CodeBuffer* buf, uint16_t value);

/**
 * Append 32-bit value (little-endian)
 */
bool code_buffer_emit32(CodeBuffer* buf, uint32_t value);

/**
 * Append 64-bit value (little-endian)
 */
bool code_buffer_emit64(CodeBuffer* buf, uint64_t value);

/**
 * Get current position in buffer
 */
size_t code_buffer_position(const CodeBuffer* buf);

/**
 * Patch value at position
 */
bool code_buffer_patch32(CodeBuffer* buf, size_t position, uint32_t value);

/**
 * Reserve space in buffer
 */
size_t code_buffer_reserve(CodeBuffer* buf, size_t size);

/**
 * Align buffer to boundary
 */
bool code_buffer_align(CodeBuffer* buf, size_t alignment);

// ============================================================================
// Backend Output
// ============================================================================

/**
 * Relocation entry
 */
struct BackendReloc {
    uint32_t offset;            // Offset in code section
    uint32_t symbol_index;      // Symbol table index
    uint8_t type;               // Relocation type
    int32_t addend;             // Addend value
};

/**
 * Symbol entry
 */
struct BackendSymbol {
    const char* name;           // Symbol name
    uint32_t offset;            // Offset in section
    uint32_t size;              // Symbol size
    uint8_t section;            // Section index (0=undef, 1=text, 2=data, etc.)
    bool is_global;             // Global symbol
    bool is_function;           // Function symbol
};

/**
 * Backend output structure
 */
struct BackendOutput {
    BackendOutputFormat format; // Output format
    CodeBuffer* code;           // Generated code
    
    // Symbols and relocations
    BackendSymbol* symbols;     // Symbol table
    size_t symbol_count;        // Number of symbols
    size_t symbol_capacity;     // Symbol table capacity
    
    BackendReloc* relocs;       // Relocation table
    size_t reloc_count;         // Number of relocations
    size_t reloc_capacity;      // Relocation table capacity
    
    // Debug information
    void* debug_info;           // Format-specific debug info
    size_t debug_size;          // Debug info size
    
    // Statistics
    uint32_t function_count;    // Number of functions compiled
    uint32_t instruction_count; // Total instructions emitted
    double compile_time_ms;     // Compilation time
};

/**
 * Create backend output
 */
BackendOutput* backend_output_create(BackendOutputFormat format);

/**
 * Destroy backend output
 */
void backend_output_destroy(BackendOutput* output);

/**
 * Add symbol to output
 */
bool backend_output_add_symbol(BackendOutput* output, const BackendSymbol* sym);

/**
 * Add relocation to output
 */
bool backend_output_add_reloc(BackendOutput* output, const BackendReloc* reloc);

/**
 * Write output to file
 */
bool backend_output_write_file(const BackendOutput* output, const char* path);

/**
 * Write output to stream
 */
bool backend_output_write(const BackendOutput* output, FILE* stream);

// ============================================================================
// Backend Context
// ============================================================================

/**
 * Backend configuration options
 */
struct BackendOptions {
    BackendOptLevel opt_level;      // Optimization level
    bool emit_debug_info;           // Generate debug info
    bool emit_profiling;            // Generate profiling hooks
    bool position_independent;      // Generate PIC
    bool stack_protector;           // Enable stack protection
    size_t inline_threshold;        // Function inline threshold
    size_t stack_alignment;         // Stack alignment requirement
    const char* cpu_features;       // Target CPU features string
};

/**
 * Get default backend options
 */
BackendOptions backend_options_default(void);

/**
 * Backend compilation context
 */
struct BackendContext {
    Backend* backend;               // Parent backend
    TargetMachine* target;          // Target machine
    BackendOptions options;         // Configuration options
    
    // Current compilation state
    const IRModule* module;         // IR module being compiled
    const IRFunction* current_func; // Current function
    BackendOutput* output;          // Output being generated
    
    // Register allocation state
    RegAllocContext* regalloc;      // Register allocator
    
    // Label management
    uint32_t next_label_id;         // Next unique label
    
    // Error handling
    BackendError last_error;        // Last error code
    char error_message[256];        // Error message buffer
    
    // User data
    void* user_data;                // User-defined data
};

/**
 * Create backend context
 */
BackendContext* backend_context_create(Backend* backend, TargetMachine* target);

/**
 * Destroy backend context
 */
void backend_context_destroy(BackendContext* ctx);

/**
 * Configure backend context
 */
void backend_context_configure(BackendContext* ctx, const BackendOptions* opts);

/**
 * Set error in context
 */
void backend_context_set_error(BackendContext* ctx, BackendError err, const char* fmt, ...);

/**
 * Clear error in context
 */
void backend_context_clear_error(BackendContext* ctx);

/**
 * Get error message
 */
const char* backend_context_error_message(const BackendContext* ctx);

/**
 * Generate unique label
 */
uint32_t backend_context_gen_label(BackendContext* ctx);

// ============================================================================
// Backend Interface (Abstract)
// ============================================================================

/**
 * Backend function table
 * 
 * All backends must implement these functions.
 */
struct BackendVTable {
    // Initialization
    bool (*init)(Backend* backend);
    void (*cleanup)(Backend* backend);
    
    // Compilation
    BackendError (*compile_module)(BackendContext* ctx, const IRModule* module);
    BackendError (*compile_function)(BackendContext* ctx, const IRFunction* func);
    
    // Instruction emission
    BackendError (*emit_instruction)(BackendContext* ctx, const IRInstruction* inst);
    
    // Lowering passes
    BackendError (*lower_to_machine)(BackendContext* ctx, const IRFunction* func);
    BackendError (*register_allocate)(BackendContext* ctx, const IRFunction* func);
    BackendError (*finalize_code)(BackendContext* ctx);
    
    // Code output
    BackendError (*emit_prologue)(BackendContext* ctx, const IRFunction* func);
    BackendError (*emit_epilogue)(BackendContext* ctx, const IRFunction* func);
    BackendError (*emit_call)(BackendContext* ctx, const IRInstruction* call);
    BackendError (*emit_return)(BackendContext* ctx, const IRInstruction* ret);
    
    // Optional: Assembly output
    void (*print_instruction)(const IRInstruction* inst, FILE* out);
    void (*print_function)(const IRFunction* func, FILE* out);
};

/**
 * Backend base structure
 * 
 * All backend implementations embed this at the start of their struct.
 */
struct Backend {
    const char* name;               // Backend name (e.g., "bytecode", "x86_64")
    const char* description;        // Human-readable description
    const char* version;            // Backend version string
    
    TargetArch target_arch;         // Target architecture
    BackendCapability capabilities; // Backend capabilities
    BackendOutputFormat* formats;   // Supported output formats
    size_t format_count;            // Number of supported formats
    
    BackendVTable vtable;           // Function table
    
    void* private_data;             // Backend-specific data
    void* pass_data;                // C++-owned backend pass collection
    void* format_data;              // C++-owned supported-format collection
};

/**
 * Create backend for target
 */
Backend* backend_create(TargetArch arch);

/**
 * Destroy backend
 */
void backend_destroy(Backend* backend);

/**
 * Get backend name
 */
const char* backend_name(const Backend* backend);

/**
 * Get backend description
 */
const char* backend_description(const Backend* backend);

/**
 * Check if backend supports output format
 */
bool backend_supports_format(const Backend* backend, BackendOutputFormat format);

/**
 * Check if backend has capability
 */
bool backend_has_capability(const Backend* backend, BackendCapability cap);

// ============================================================================
// Backend Compilation API
// ============================================================================

/**
 * Compile IR module to output
 */
BackendError backend_compile(Backend* backend, 
                            const IRModule* module,
                            TargetMachine* target,
                            const BackendOptions* options,
                            BackendOutput** output);

/**
 * Compile single IR function
 */
BackendError backend_compile_function(BackendContext* ctx,
                                     const IRFunction* func);

/**
 * Link multiple outputs
 */
BackendError backend_link(Backend* backend,
                         BackendOutput** outputs,
                         size_t count,
                         const char* output_path);

// ============================================================================
// Backend Pass Infrastructure
// ============================================================================

/**
 * Backend pass kinds
 */
enum class BackendPassKind : uint8_t {
    InstructionSelect,
    Scheduling,
    RegisterAlloc,
    FrameSetup,
    Peephole,
    Emit,
    Custom,
};
inline constexpr BackendPassKind BACKEND_PASS_INSTRUCTION_SELECT = BackendPassKind::InstructionSelect;
inline constexpr BackendPassKind BACKEND_PASS_SCHEDULING = BackendPassKind::Scheduling;
inline constexpr BackendPassKind BACKEND_PASS_REGISTER_ALLOC = BackendPassKind::RegisterAlloc;
inline constexpr BackendPassKind BACKEND_PASS_FRAME_SETUP = BackendPassKind::FrameSetup;
inline constexpr BackendPassKind BACKEND_PASS_PEEPHOLE = BackendPassKind::Peephole;
inline constexpr BackendPassKind BACKEND_PASS_EMIT = BackendPassKind::Emit;
inline constexpr BackendPassKind BACKEND_PASS_CUSTOM = BackendPassKind::Custom;

/**
 * Backend pass structure
 */
struct BackendPass {
    const char* name;                   // Pass name
    BackendPassKind kind;               // Pass kind
    
    // Pass execution
    BackendError (*run)(BackendContext* ctx, const IRFunction* func);
    
    // Optional hooks
    void (*before_function)(BackendContext* ctx, const IRFunction* func);
    void (*after_function)(BackendContext* ctx, const IRFunction* func);
    
    // Pass metadata
    bool required;                      // Must run
    bool preserves_cfg;                 // Preserves CFG structure
    
    void* private_data;                 // Pass-specific data
};

/**
 * Add pass to backend
 */
void backend_add_pass(Backend* backend, const BackendPass* pass);

/**
 * Run all passes on function
 */
BackendError backend_run_passes(BackendContext* ctx, const IRFunction* func);

// ============================================================================
// Backend Registry
// ============================================================================

/**
 * Backend factory function type
 */
using BackendFactory = Backend*(void);

/**
 * Backend registry entry
 */
struct BackendRegistryEntry {
    const char* name;               // Backend name
    TargetArch arch;                // Target architecture
    BackendFactory* factory;        // Factory function
    const char* description;        // Description
};

/**
 * Initialize global backend registry
 */
void backend_registry_init(void);

/**
 * Shutdown global backend registry
 */
void backend_registry_shutdown(void);

/**
 * Register a backend
 */
bool backend_registry_register(const char* name,
                              TargetArch arch,
                              BackendFactory* factory,
                              const char* description);

/**
 * Unregister a backend
 */
bool backend_registry_unregister(const char* name);

/**
 * Find backend by name
 */
Backend* backend_registry_find(const char* name);

/**
 * Find backend by architecture
 */
Backend* backend_registry_find_for_arch(TargetArch arch);

/**
 * Get all registered backends
 */
size_t backend_registry_list(BackendRegistryEntry* entries, size_t max_count);

/**
 * Get default backend for host platform
 */
Backend* backend_registry_get_default(void);

// ============================================================================
// Predefined Backend Factories
// ============================================================================

/**
 * Create bytecode backend
 */
Backend* backend_bytecode_create(void);

/**
 * Create x86-64 native backend
 */
Backend* backend_x86_64_create(void);

/**
 * Create ARM64 native backend
 */
Backend* backend_arm64_create(void);

/**
 * Create RISC-V 64 native backend
 */
Backend* backend_riscv64_create(void);

/**
 * Create C code backend (transpiler)
 */
Backend* backend_c_create(void);

// ============================================================================
// Backend Utilities
// ============================================================================

/**
 * Get output format name
 */
const char* backend_format_name(BackendOutputFormat format);

/**
 * Get error code name
 */
const char* backend_error_name(BackendError err);

/**
 * Get optimization level name
 */
const char* backend_opt_level_name(BackendOptLevel level);

/**
 * Print backend info
 */
void backend_print_info(const Backend* backend, FILE* out);

/**
 * Print compilation statistics
 */
void backend_print_stats(const BackendOutput* output, FILE* out);


#endif // VJ_BACKEND_H
