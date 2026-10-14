/**
 * VJ Language WebAssembly Backend
 * 
 * This module provides WebAssembly code generation from VJ IR.
 * It supports:
 * - WebAssembly MVP (1.0)
 * - Multi-value returns
 * - Bulk memory operations
 * - WASI (WebAssembly System Interface)
 * - Import/Export declarations
 * - Memory management
 * 
 * Architecture:
 * 
 *   VJ IR -> WASM IR -> Binary (.wasm) / Text (.wat)
 * 
 * Reference: https://webassembly.github.io/spec/core/
 */

#ifndef VJ_WASM_HPP
#define VJ_WASM_HPP

#include "vj/ir.hpp"
#include "vj/backend.hpp"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct WasmModule;
struct WasmFunction;
struct WasmType;
struct WasmImport;
struct WasmExport;
struct WasmGlobal;
struct WasmMemory;
struct WasmTable;
struct WasmElement;
struct WasmData;
struct WasmBackend;
struct WasmCodeBuffer;

// ============================================================================
// WASM Value Types
// ============================================================================

enum WasmValueType {
    WASM_TYPE_I32 = 0x7F,       // 32-bit integer
    WASM_TYPE_I64 = 0x7E,       // 64-bit integer
    WASM_TYPE_F32 = 0x7D,       // 32-bit float
    WASM_TYPE_F64 = 0x7C,       // 64-bit float
    WASM_TYPE_V128 = 0x7B,      // 128-bit SIMD vector
    WASM_TYPE_FUNCREF = 0x70,   // Function reference
    WASM_TYPE_EXTERNREF = 0x6F, // External reference
    WASM_TYPE_VOID = 0x40       // Empty/void (block type)
};

// ============================================================================
// WASM Opcodes
// ============================================================================

enum WasmOpcode {
    // Control flow
    WASM_OP_UNREACHABLE = 0x00,
    WASM_OP_NOP = 0x01,
    WASM_OP_BLOCK = 0x02,
    WASM_OP_LOOP = 0x03,
    WASM_OP_IF = 0x04,
    WASM_OP_ELSE = 0x05,
    WASM_OP_END = 0x0B,
    WASM_OP_BR = 0x0C,
    WASM_OP_BR_IF = 0x0D,
    WASM_OP_BR_TABLE = 0x0E,
    WASM_OP_RETURN = 0x0F,
    WASM_OP_CALL = 0x10,
    WASM_OP_CALL_INDIRECT = 0x11,
    
    // Parametric
    WASM_OP_DROP = 0x1A,
    WASM_OP_SELECT = 0x1B,
    WASM_OP_SELECT_T = 0x1C,
    
    // Variable access
    WASM_OP_LOCAL_GET = 0x20,
    WASM_OP_LOCAL_SET = 0x21,
    WASM_OP_LOCAL_TEE = 0x22,
    WASM_OP_GLOBAL_GET = 0x23,
    WASM_OP_GLOBAL_SET = 0x24,
    
    // Table access
    WASM_OP_TABLE_GET = 0x25,
    WASM_OP_TABLE_SET = 0x26,
    
    // Memory access
    WASM_OP_I32_LOAD = 0x28,
    WASM_OP_I64_LOAD = 0x29,
    WASM_OP_F32_LOAD = 0x2A,
    WASM_OP_F64_LOAD = 0x2B,
    WASM_OP_I32_LOAD8_S = 0x2C,
    WASM_OP_I32_LOAD8_U = 0x2D,
    WASM_OP_I32_LOAD16_S = 0x2E,
    WASM_OP_I32_LOAD16_U = 0x2F,
    WASM_OP_I64_LOAD8_S = 0x30,
    WASM_OP_I64_LOAD8_U = 0x31,
    WASM_OP_I64_LOAD16_S = 0x32,
    WASM_OP_I64_LOAD16_U = 0x33,
    WASM_OP_I64_LOAD32_S = 0x34,
    WASM_OP_I64_LOAD32_U = 0x35,
    WASM_OP_I32_STORE = 0x36,
    WASM_OP_I64_STORE = 0x37,
    WASM_OP_F32_STORE = 0x38,
    WASM_OP_F64_STORE = 0x39,
    WASM_OP_I32_STORE8 = 0x3A,
    WASM_OP_I32_STORE16 = 0x3B,
    WASM_OP_I64_STORE8 = 0x3C,
    WASM_OP_I64_STORE16 = 0x3D,
    WASM_OP_I64_STORE32 = 0x3E,
    WASM_OP_MEMORY_SIZE = 0x3F,
    WASM_OP_MEMORY_GROW = 0x40,
    
    // Constants
    WASM_OP_I32_CONST = 0x41,
    WASM_OP_I64_CONST = 0x42,
    WASM_OP_F32_CONST = 0x43,
    WASM_OP_F64_CONST = 0x44,
    
    // Comparison (i32)
    WASM_OP_I32_EQZ = 0x45,
    WASM_OP_I32_EQ = 0x46,
    WASM_OP_I32_NE = 0x47,
    WASM_OP_I32_LT_S = 0x48,
    WASM_OP_I32_LT_U = 0x49,
    WASM_OP_I32_GT_S = 0x4A,
    WASM_OP_I32_GT_U = 0x4B,
    WASM_OP_I32_LE_S = 0x4C,
    WASM_OP_I32_LE_U = 0x4D,
    WASM_OP_I32_GE_S = 0x4E,
    WASM_OP_I32_GE_U = 0x4F,
    
    // Comparison (i64)
    WASM_OP_I64_EQZ = 0x50,
    WASM_OP_I64_EQ = 0x51,
    WASM_OP_I64_NE = 0x52,
    WASM_OP_I64_LT_S = 0x53,
    WASM_OP_I64_LT_U = 0x54,
    WASM_OP_I64_GT_S = 0x55,
    WASM_OP_I64_GT_U = 0x56,
    WASM_OP_I64_LE_S = 0x57,
    WASM_OP_I64_LE_U = 0x58,
    WASM_OP_I64_GE_S = 0x59,
    WASM_OP_I64_GE_U = 0x5A,
    
    // Comparison (f32)
    WASM_OP_F32_EQ = 0x5B,
    WASM_OP_F32_NE = 0x5C,
    WASM_OP_F32_LT = 0x5D,
    WASM_OP_F32_GT = 0x5E,
    WASM_OP_F32_LE = 0x5F,
    WASM_OP_F32_GE = 0x60,
    
    // Comparison (f64)
    WASM_OP_F64_EQ = 0x61,
    WASM_OP_F64_NE = 0x62,
    WASM_OP_F64_LT = 0x63,
    WASM_OP_F64_GT = 0x64,
    WASM_OP_F64_LE = 0x65,
    WASM_OP_F64_GE = 0x66,
    
    // Numeric (i32)
    WASM_OP_I32_CLZ = 0x67,
    WASM_OP_I32_CTZ = 0x68,
    WASM_OP_I32_POPCNT = 0x69,
    WASM_OP_I32_ADD = 0x6A,
    WASM_OP_I32_SUB = 0x6B,
    WASM_OP_I32_MUL = 0x6C,
    WASM_OP_I32_DIV_S = 0x6D,
    WASM_OP_I32_DIV_U = 0x6E,
    WASM_OP_I32_REM_S = 0x6F,
    WASM_OP_I32_REM_U = 0x70,
    WASM_OP_I32_AND = 0x71,
    WASM_OP_I32_OR = 0x72,
    WASM_OP_I32_XOR = 0x73,
    WASM_OP_I32_SHL = 0x74,
    WASM_OP_I32_SHR_S = 0x75,
    WASM_OP_I32_SHR_U = 0x76,
    WASM_OP_I32_ROTL = 0x77,
    WASM_OP_I32_ROTR = 0x78,
    
    // Numeric (i64)
    WASM_OP_I64_CLZ = 0x79,
    WASM_OP_I64_CTZ = 0x7A,
    WASM_OP_I64_POPCNT = 0x7B,
    WASM_OP_I64_ADD = 0x7C,
    WASM_OP_I64_SUB = 0x7D,
    WASM_OP_I64_MUL = 0x7E,
    WASM_OP_I64_DIV_S = 0x7F,
    WASM_OP_I64_DIV_U = 0x80,
    WASM_OP_I64_REM_S = 0x81,
    WASM_OP_I64_REM_U = 0x82,
    WASM_OP_I64_AND = 0x83,
    WASM_OP_I64_OR = 0x84,
    WASM_OP_I64_XOR = 0x85,
    WASM_OP_I64_SHL = 0x86,
    WASM_OP_I64_SHR_S = 0x87,
    WASM_OP_I64_SHR_U = 0x88,
    WASM_OP_I64_ROTL = 0x89,
    WASM_OP_I64_ROTR = 0x8A,
    
    // Numeric (f32)
    WASM_OP_F32_ABS = 0x8B,
    WASM_OP_F32_NEG = 0x8C,
    WASM_OP_F32_CEIL = 0x8D,
    WASM_OP_F32_FLOOR = 0x8E,
    WASM_OP_F32_TRUNC = 0x8F,
    WASM_OP_F32_NEAREST = 0x90,
    WASM_OP_F32_SQRT = 0x91,
    WASM_OP_F32_ADD = 0x92,
    WASM_OP_F32_SUB = 0x93,
    WASM_OP_F32_MUL = 0x94,
    WASM_OP_F32_DIV = 0x95,
    WASM_OP_F32_MIN = 0x96,
    WASM_OP_F32_MAX = 0x97,
    WASM_OP_F32_COPYSIGN = 0x98,
    
    // Numeric (f64)
    WASM_OP_F64_ABS = 0x99,
    WASM_OP_F64_NEG = 0x9A,
    WASM_OP_F64_CEIL = 0x9B,
    WASM_OP_F64_FLOOR = 0x9C,
    WASM_OP_F64_TRUNC = 0x9D,
    WASM_OP_F64_NEAREST = 0x9E,
    WASM_OP_F64_SQRT = 0x9F,
    WASM_OP_F64_ADD = 0xA0,
    WASM_OP_F64_SUB = 0xA1,
    WASM_OP_F64_MUL = 0xA2,
    WASM_OP_F64_DIV = 0xA3,
    WASM_OP_F64_MIN = 0xA4,
    WASM_OP_F64_MAX = 0xA5,
    WASM_OP_F64_COPYSIGN = 0xA6,
    
    // Conversions
    WASM_OP_I32_WRAP_I64 = 0xA7,
    WASM_OP_I32_TRUNC_F32_S = 0xA8,
    WASM_OP_I32_TRUNC_F32_U = 0xA9,
    WASM_OP_I32_TRUNC_F64_S = 0xAA,
    WASM_OP_I32_TRUNC_F64_U = 0xAB,
    WASM_OP_I64_EXTEND_I32_S = 0xAC,
    WASM_OP_I64_EXTEND_I32_U = 0xAD,
    WASM_OP_I64_TRUNC_F32_S = 0xAE,
    WASM_OP_I64_TRUNC_F32_U = 0xAF,
    WASM_OP_I64_TRUNC_F64_S = 0xB0,
    WASM_OP_I64_TRUNC_F64_U = 0xB1,
    WASM_OP_F32_CONVERT_I32_S = 0xB2,
    WASM_OP_F32_CONVERT_I32_U = 0xB3,
    WASM_OP_F32_CONVERT_I64_S = 0xB4,
    WASM_OP_F32_CONVERT_I64_U = 0xB5,
    WASM_OP_F32_DEMOTE_F64 = 0xB6,
    WASM_OP_F64_CONVERT_I32_S = 0xB7,
    WASM_OP_F64_CONVERT_I32_U = 0xB8,
    WASM_OP_F64_CONVERT_I64_S = 0xB9,
    WASM_OP_F64_CONVERT_I64_U = 0xBA,
    WASM_OP_F64_PROMOTE_F32 = 0xBB,
    
    // Reinterpret
    WASM_OP_I32_REINTERPRET_F32 = 0xBC,
    WASM_OP_I64_REINTERPRET_F64 = 0xBD,
    WASM_OP_F32_REINTERPRET_I32 = 0xBE,
    WASM_OP_F64_REINTERPRET_I64 = 0xBF,
    
    // Sign extension
    WASM_OP_I32_EXTEND8_S = 0xC0,
    WASM_OP_I32_EXTEND16_S = 0xC1,
    WASM_OP_I64_EXTEND8_S = 0xC2,
    WASM_OP_I64_EXTEND16_S = 0xC3,
    WASM_OP_I64_EXTEND32_S = 0xC4,
    
    // Reference instructions
    WASM_OP_REF_NULL = 0xD0,
    WASM_OP_REF_IS_NULL = 0xD1,
    WASM_OP_REF_FUNC = 0xD2
};

// ============================================================================
// WASM Section IDs
// ============================================================================

enum WasmSectionId {
    WASM_SECTION_CUSTOM = 0,
    WASM_SECTION_TYPE = 1,
    WASM_SECTION_IMPORT = 2,
    WASM_SECTION_FUNCTION = 3,
    WASM_SECTION_TABLE = 4,
    WASM_SECTION_MEMORY = 5,
    WASM_SECTION_GLOBAL = 6,
    WASM_SECTION_EXPORT = 7,
    WASM_SECTION_START = 8,
    WASM_SECTION_ELEMENT = 9,
    WASM_SECTION_CODE = 10,
    WASM_SECTION_DATA = 11,
    WASM_SECTION_DATA_COUNT = 12
};

// ============================================================================
// WASM Import/Export Types
// ============================================================================

enum WasmExternalKind {
    WASM_EXTERNAL_FUNC = 0,
    WASM_EXTERNAL_TABLE = 1,
    WASM_EXTERNAL_MEMORY = 2,
    WASM_EXTERNAL_GLOBAL = 3
};

// ============================================================================
// WASM Type Definitions
// ============================================================================

/**
 * WASM function type signature
 */
struct WasmType {
    WasmValueType* params;      // Parameter types
    uint32_t param_count;       // Number of parameters
    WasmValueType* results;     // Result types
    uint32_t result_count;      // Number of results
    uint32_t type_index;        // Index in type section
};

/**
 * WASM function
 */
struct WasmFunction {
    char* name;                 // Function name (for debugging/export)
    uint32_t type_index;        // Index into type section
    uint32_t func_index;        // Function index (imports + local funcs)
    
    // Local variables
    WasmValueType* locals;      // Local variable types
    uint32_t local_count;       // Number of locals
    
    // Code
    uint8_t* code;              // Bytecode
    size_t code_size;           // Code size
    
    // Flags
    bool is_import;             // Imported function
    bool is_export;             // Exported function
    
    struct WasmFunction* next;  // Linked list
};

/**
 * WASM import declaration
 */
struct WasmImportLimits {
    uint32_t min;
    uint32_t max;
    bool has_max;
};

struct WasmImportGlobal {
    WasmValueType type;
    bool mutable_;
};

struct WasmImport {
    char* module_name;          // Module name (e.g., "env", "wasi_snapshot_preview1")
    char* field_name;           // Field name
    WasmExternalKind kind;      // Import kind
    
    union {
        uint32_t type_index;        // For functions
        WasmImportLimits limits;     // For memory/table
        WasmImportGlobal global;     // For globals
    } desc;
    
    struct WasmImport* next;
};

/**
 * WASM export declaration
 */
struct WasmExport {
    char* name;                 // Export name
    WasmExternalKind kind;      // Export kind
    uint32_t index;             // Index into respective section
    struct WasmExport* next;
};

/**
 * WASM global variable
 */
struct WasmGlobal {
    WasmValueType type;         // Value type
    bool mutable_;              // Mutable flag
    
    // Init expression
    uint8_t* init_expr;         // Initializer expression bytes
    size_t init_expr_size;      // Initializer size
    
    struct WasmGlobal* next;
};

/**
 * WASM memory configuration
 */
struct WasmMemory {
    uint32_t initial_pages;     // Initial pages (64KB each)
    uint32_t max_pages;         // Maximum pages (0 = unlimited)
    bool has_max;               // Has maximum limit
    bool shared;                // Shared memory (threads)
};

/**
 * WASM table
 */
struct WasmTable {
    WasmValueType elem_type;    // Element type (funcref/externref)
    uint32_t initial;           // Initial size
    uint32_t max;               // Maximum size
    bool has_max;               // Has maximum limit
};

/**
 * WASM element segment (for table initialization)
 */
struct WasmElement {
    uint32_t table_index;       // Table to init
    uint8_t* offset_expr;       // Offset expression
    size_t offset_expr_size;
    uint32_t* func_indices;     // Function indices
    uint32_t count;             // Number of elements
    struct WasmElement* next;
};

/**
 * WASM data segment (for memory initialization)
 */
struct WasmData {
    uint32_t memory_index;      // Memory to init
    uint8_t* offset_expr;       // Offset expression
    size_t offset_expr_size;
    uint8_t* data;              // Data bytes
    size_t data_size;           // Data size
    struct WasmData* next;
};

struct WasmCustomSection {
    char* name;
    uint8_t* data;
    size_t size;
};

// ============================================================================
// WASM Module
// ============================================================================

/**
 * WASM module - complete representation
 */
struct WasmModule {
    // Type section
    WasmType* types;
    uint32_t type_count;
    uint32_t type_capacity;
    
    // Import section
    WasmImport* imports;
    uint32_t import_func_count;
    uint32_t import_global_count;
    uint32_t import_memory_count;
    uint32_t import_table_count;
    
    // Function section
    WasmFunction* functions;
    uint32_t func_count;
    
    // Table section
    WasmTable* tables;
    uint32_t table_count;
    
    // Memory section
    WasmMemory* memories;
    uint32_t memory_count;
    
    // Global section
    WasmGlobal* globals;
    uint32_t global_count;
    
    // Export section
    WasmExport* exports;
    uint32_t export_count;
    
    // Start function
    uint32_t start_func;
    bool has_start;
    
    // Element segments
    WasmElement* elements;
    uint32_t element_count;
    
    // Data segments
    WasmData* data_segments;
    uint32_t data_count;
    
    // Custom sections (for debugging, etc.)
    WasmCustomSection* custom_sections;
    uint32_t custom_count;
    
    // String pool for data segments
    uint32_t data_offset;       // Current data offset in memory
};

// ============================================================================
// WASM Backend Configuration
// ============================================================================

struct WasmConfig {
    // Memory configuration
    uint32_t initial_memory_pages;  // Initial memory pages (default: 256 = 16MB)
    uint32_t max_memory_pages;      // Maximum memory pages (0 = no limit)
    bool shared_memory;             // Enable shared memory for threads
    
    // Table configuration
    uint32_t initial_table_size;    // Initial indirect call table size
    
    // Output options
    bool emit_wat;                  // Emit text format (.wat)
    bool emit_binary;               // Emit binary format (.wasm)
    bool emit_sourcemap;            // Emit source map
    bool emit_names;                // Emit name section (debugging)
    
    // WASI support
    bool enable_wasi;               // Enable WASI imports
    bool enable_wasi_stdio;         // Import fd_write, fd_read, etc.
    bool enable_wasi_args;          // Import args_get, args_sizes_get
    bool enable_wasi_environ;       // Import environ_get, environ_sizes_get
    bool enable_wasi_clock;         // Import clock_time_get
    bool enable_wasi_random;        // Import random_get
    
    // Optimization
    bool optimize_size;             // Optimize for size
    bool inline_threshold;          // Inlining threshold
    
    // Debug
    bool debug_info;                // Emit debug info
    const char* source_file;        // Source file name for debug info
};

/**
 * Default WASM configuration
 */
WasmConfig wasm_config_default(void);

// ============================================================================
// WASM Code Buffer
// ============================================================================

/**
 * WASM code buffer for building bytecode
 */
struct WasmCodeBuffer {
    uint8_t* data;
    size_t size;
    size_t capacity;
};

WasmCodeBuffer* wasm_code_buffer_create(size_t initial_capacity);
void wasm_code_buffer_destroy(WasmCodeBuffer* buf);
void wasm_code_buffer_clear(WasmCodeBuffer* buf);
bool wasm_code_buffer_emit_byte(WasmCodeBuffer* buf, uint8_t byte);
bool wasm_code_buffer_emit_bytes(WasmCodeBuffer* buf, const uint8_t* data, size_t len);
bool wasm_code_buffer_emit_leb128_u(WasmCodeBuffer* buf, uint64_t value);
bool wasm_code_buffer_emit_leb128_s(WasmCodeBuffer* buf, int64_t value);
bool wasm_code_buffer_emit_f32(WasmCodeBuffer* buf, float value);
bool wasm_code_buffer_emit_f64(WasmCodeBuffer* buf, double value);
bool wasm_code_buffer_emit_string(WasmCodeBuffer* buf, const char* str);

// ============================================================================
// WASM Backend
// ============================================================================

/**
 * WASM backend context
 */
struct WasmLocalMap {
    IRValue** ir_values;
    uint32_t* local_indices;
    size_t count;
    size_t capacity;
};

struct WasmBlockStack {
    IRBasicBlock** blocks;
    size_t count;
    size_t capacity;
};

struct WasmBackend {
    WasmConfig config;
    WasmModule* module;
    
    // IR mapping
    IRModule* ir_module;
    
    // Local variable mapping (per function)
    WasmLocalMap local_map;

    // Block depth tracking for branches
    WasmBlockStack block_stack;
    
    // Error handling
    char error_msg[256];
    bool has_error;
};

/**
 * Create WASM backend
 */
WasmBackend* wasm_backend_create(const WasmConfig* config);

/**
 * Destroy WASM backend
 */
void wasm_backend_destroy(WasmBackend* backend);

/**
 * Compile IR module to WASM
 */
bool wasm_backend_compile(WasmBackend* backend, IRModule* ir_module);

/**
 * Get compiled WASM module
 */
WasmModule* wasm_backend_get_module(WasmBackend* backend);

/**
 * Get error message
 */
const char* wasm_backend_get_error(WasmBackend* backend);

// ============================================================================
// WASM Module Creation
// ============================================================================

/**
 * Create empty WASM module
 */
WasmModule* wasm_module_create(void);

/**
 * Destroy WASM module
 */
void wasm_module_destroy(WasmModule* module);

/**
 * Add type signature to module
 */
uint32_t wasm_module_add_type(WasmModule* module, 
                               const WasmValueType* params, uint32_t param_count,
                               const WasmValueType* results, uint32_t result_count);

/**
 * Add import to module
 */
uint32_t wasm_module_add_import_func(WasmModule* module,
                                      const char* module_name,
                                      const char* field_name,
                                      uint32_t type_index);

/**
 * Add function to module
 */
WasmFunction* wasm_module_add_function(WasmModule* module,
                                        const char* name,
                                        uint32_t type_index);

/**
 * Add export to module
 */
bool wasm_module_add_export(WasmModule* module,
                            const char* name,
                            WasmExternalKind kind,
                            uint32_t index);

/**
 * Add memory to module
 */
bool wasm_module_add_memory(WasmModule* module,
                            uint32_t initial_pages,
                            uint32_t max_pages,
                            bool has_max);

/**
 * Add global to module
 */
uint32_t wasm_module_add_global(WasmModule* module,
                                 WasmValueType type,
                                 bool is_mutable,
                                 int64_t init_value);

/**
 * Add data segment to module
 */
uint32_t wasm_module_add_data(WasmModule* module,
                               const uint8_t* data,
                               size_t size);

/**
 * Set start function
 */
void wasm_module_set_start(WasmModule* module, uint32_t func_index);

// ============================================================================
// WASM IR Translation
// ============================================================================

/**
 * Translate IR type to WASM type
 */
WasmValueType wasm_type_from_ir(const IRType* ir_type);

/**
 * Translate IR function to WASM function
 */
bool wasm_translate_function(WasmBackend* backend, IRFunction* ir_func, WasmFunction* wasm_func);

/**
 * Translate IR basic block
 */
bool wasm_translate_block(WasmBackend* backend, IRBasicBlock* block, WasmCodeBuffer* code);

/**
 * Translate IR instruction
 */
bool wasm_translate_instruction(WasmBackend* backend, IRInstruction* inst, WasmCodeBuffer* code);

// ============================================================================
// WASM Binary Output
// ============================================================================

/**
 * Emit WASM binary format
 */
bool wasm_emit_binary(WasmModule* module, WasmCodeBuffer* output);

/**
 * Emit WASM binary to file
 */
bool wasm_emit_binary_file(WasmModule* module, const char* filename);

/**
 * Emit section with header
 */
bool wasm_emit_section(WasmCodeBuffer* output, WasmSectionId id, const WasmCodeBuffer* content);

// ============================================================================
// WASM Text Output (WAT)
// ============================================================================

/**
 * Emit WASM text format
 */
bool wasm_emit_text(WasmModule* module, char** output, size_t* output_size);

/**
 * Emit WASM text to file
 */
bool wasm_emit_text_file(WasmModule* module, const char* filename);

// ============================================================================
// WASI Support
// ============================================================================

/**
 * Add standard WASI imports
 */
bool wasm_add_wasi_imports(WasmModule* module, const WasmConfig* config);

/**
 * WASI function name constants
 */
#define WASI_MODULE_NAME "wasi_snapshot_preview1"

// WASI I/O
#define WASI_FD_WRITE       "fd_write"
#define WASI_FD_READ        "fd_read"
#define WASI_FD_CLOSE       "fd_close"
#define WASI_FD_SEEK        "fd_seek"

// WASI Args/Environ
#define WASI_ARGS_GET       "args_get"
#define WASI_ARGS_SIZES_GET "args_sizes_get"
#define WASI_ENVIRON_GET    "environ_get"
#define WASI_ENVIRON_SIZES_GET "environ_sizes_get"

// WASI Clock
#define WASI_CLOCK_TIME_GET "clock_time_get"

// WASI Random
#define WASI_RANDOM_GET     "random_get"

// WASI Process
#define WASI_PROC_EXIT      "proc_exit"

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * Calculate LEB128 encoded size
 */
size_t wasm_leb128_size_u(uint64_t value);
size_t wasm_leb128_size_s(int64_t value);

/**
 * Get WASM type name for debugging
 */
const char* wasm_type_name(WasmValueType type);

/**
 * Get WASM opcode name for debugging
 */
const char* wasm_opcode_name(WasmOpcode opcode);

#endif // VJ_WASM_H
