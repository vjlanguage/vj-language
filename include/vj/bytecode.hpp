/**
 * @file bytecode.hpp
 * @brief VJ Language Bytecode Format and Instruction Set
 *
 * This module defines the VJ bytecode format - a compact, stack-based
 * instruction set designed for efficient interpretation. The bytecode
 * is generated from the IR and can be serialized to disk.
 *
 * Design Goals:
 * - Compact representation for efficient loading
 * - Stack-based execution model for simplicity
 * - Type-safe operations
 * - Support for debugging and profiling
 * - Platform-independent binary format
 *
 * File Format:
 * +------------------+
 * | Magic Number     | 4-byte BC_MAGIC field
 * | Version          | 4 bytes: major.minor.patch.flags
 * | Checksum         | 4 bytes: CRC32 of content
 * | Constant Pool    | variable
 * | Function Table   | variable
 * | Code Sections    | variable
 * | Debug Info       | optional
 * +------------------+
 */

#ifndef VJ_BYTECODE_HPP
#define VJ_BYTECODE_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/platform.hpp"
#include "vj/arena.hpp"

// Forward declarations
struct IRModule;

// ============================================================================
// Bytecode Constants
// ============================================================================

/** Serialized bytecode format identifier. */
#define BC_MAGIC 0x56424A43

/** Magic number for the self-describing metadata section: "VJMD". */
#define BC_METADATA_MAGIC 0x564A4D44

/** Current serialized introspection metadata schema. */
#define BC_METADATA_VERSION 15
#define BC_MAX_EMBEDDED_SOURCE_SNAPSHOT_SIZE (1024U * 1024U)

/** Metadata retention profiles for compiled artifacts. */
enum BCMetadataProfile {
    BC_METADATA_PROFILE_MINIMAL = 0,
    BC_METADATA_PROFILE_STANDARD = 1,
    BC_METADATA_PROFILE_FULL = 2,
    // Deployment artifacts retain only the invocation-contract identity and
    // type-count bound. The full graph remains available to compiler-owned
    // modules and reflection artifacts.
    BC_METADATA_PROFILE_CONTRACT = 3,
};

/** Current bytecode version */
#define BC_VERSION_MAJOR 1
#define BC_VERSION_MINOR 7
#define BC_VERSION_PATCH 0

/**
 * Module-level bytecode limits.
 *
 * Linked application entries contain the complete import graph, so these
 * limits must describe a module rather than a single source function.
 */
#define BC_MAX_CONSTANTS            (1024ULL * 1024ULL)
#define BC_MAX_FUNCTIONS            (1024ULL * 1024ULL)
#define BC_MAX_LOCALS       256
#define BC_MAX_STACK        1024
#define BC_MAX_ARGS         32
#define BC_MAX_CODE_SIZE            (256ULL * 1024ULL * 1024ULL)
#define BC_MAX_BYTECODE_FILE_SIZE   (512ULL * 1024ULL * 1024ULL)
#define BC_MAX_INITIALIZERS         (1024ULL * 1024ULL)
#define BC_MAX_INITIALIZER_NAME_SIZE (1024ULL * 1024ULL)

// ============================================================================
// Bytecode Opcodes (Stack-Based)
// ============================================================================

/**
 * Bytecode instruction opcodes.
 *
 * Naming convention:
 * - I_ prefix: integer operations
 * - F_ prefix: float operations
 * - S_ prefix: string operations
 * - A_ prefix: array operations
 * - O_ prefix: object/struct operations
 *
 * Stack notation: [before] -> [after]
 * Example: [a, b] -> [c] means pop a and b, push c
 */
enum BCOpcode {
    // ========== Stack Operations (0x00-0x0F) ==========
    BC_NOP          = 0x00,  // [] -> []
    BC_POP          = 0x01,  // [a] -> []
    BC_DUP          = 0x02,  // [a] -> [a, a]
    BC_DUP2         = 0x03,  // [a, b] -> [a, b, a, b]
    BC_SWAP         = 0x04,  // [a, b] -> [b, a]
    BC_ROT          = 0x05,  // [a, b, c] -> [b, c, a]

    // ========== Load Constants (0x10-0x1F) ==========
    BC_CONST_NULL   = 0x10,  // [] -> [null]
    BC_CONST_TRUE   = 0x11,  // [] -> [true]
    BC_CONST_FALSE  = 0x12,  // [] -> [false]
    BC_CONST_I8     = 0x13,  // [] -> [int8]   ; imm8
    BC_CONST_I16    = 0x14,  // [] -> [int16]  ; imm16
    BC_CONST_I32    = 0x15,  // [] -> [int32]  ; imm32
    BC_CONST_I64    = 0x16,  // [] -> [int64]  ; imm64
    BC_CONST_F32    = 0x17,  // [] -> [float]  ; imm32
    BC_CONST_F64    = 0x18,  // [] -> [double] ; imm64
    BC_CONST        = 0x19,  // [] -> [const]  ; idx16 (constant pool)
    BC_CONST_W      = 0x1A,  // [] -> [const]  ; idx32 (wide constant pool)

    // ========== Local Variable Operations (0x20-0x2F) ==========
    BC_LOAD_LOCAL   = 0x20,  // [] -> [value]  ; idx8
    BC_LOAD_LOCAL_W = 0x21,  // [] -> [value]  ; idx16
    BC_STORE_LOCAL  = 0x22,  // [value] -> []  ; idx8
    BC_STORE_LOCAL_W= 0x23,  // [value] -> []  ; idx16
    BC_LOAD_LOCAL_0 = 0x24,  // [] -> [local0] ; fast path
    BC_LOAD_LOCAL_1 = 0x25,  // [] -> [local1]
    BC_LOAD_LOCAL_2 = 0x26,  // [] -> [local2]
    BC_LOAD_LOCAL_3 = 0x27,  // [] -> [local3]
    BC_STORE_LOCAL_0= 0x28,  // [value] -> []
    BC_STORE_LOCAL_1= 0x29,  // [value] -> []
    BC_STORE_LOCAL_2= 0x2A,  // [value] -> []
    BC_STORE_LOCAL_3= 0x2B,  // [value] -> []

    // ========== Global Variable Operations (0x30-0x3F) ==========
    BC_LOAD_GLOBAL  = 0x30,  // [] -> [value]  ; idx16
    BC_STORE_GLOBAL = 0x31,  // [value] -> []  ; idx16
    BC_LOAD_GLOBAL_W= 0x32,  // [] -> [value]  ; idx32
    BC_STORE_GLOBAL_W=0x33,  // [value] -> []  ; idx32

    // ========== Integer Arithmetic (0x40-0x4F) ==========
    BC_I_ADD        = 0x40,  // [a, b] -> [a + b]
    BC_I_SUB        = 0x41,  // [a, b] -> [a - b]
    BC_I_MUL        = 0x42,  // [a, b] -> [a * b]
    BC_I_DIV        = 0x43,  // [a, b] -> [a / b]
    BC_I_MOD        = 0x44,  // [a, b] -> [a % b]
    BC_I_NEG        = 0x45,  // [a] -> [-a]
    BC_I_INC        = 0x46,  // [a] -> [a + 1]
    BC_I_DEC        = 0x47,  // [a] -> [a - 1]

    // ========== Float Arithmetic (0x50-0x5F) ==========
    BC_F_ADD        = 0x50,  // [a, b] -> [a + b]
    BC_F_SUB        = 0x51,  // [a, b] -> [a - b]
    BC_F_MUL        = 0x52,  // [a, b] -> [a * b]
    BC_F_DIV        = 0x53,  // [a, b] -> [a / b]
    BC_F_NEG        = 0x54,  // [a] -> [-a]

    // ========== Bitwise Operations (0x60-0x6F) ==========
    BC_BIT_AND      = 0x60,  // [a, b] -> [a & b]
    BC_BIT_OR       = 0x61,  // [a, b] -> [a | b]
    BC_BIT_XOR      = 0x62,  // [a, b] -> [a ^ b]
    BC_BIT_NOT      = 0x63,  // [a] -> [~a]
    BC_SHL          = 0x64,  // [a, b] -> [a << b]
    BC_SHR          = 0x65,  // [a, b] -> [a >> b] (logical)
    BC_SAR          = 0x66,  // [a, b] -> [a >> b] (arithmetic)

    // ========== Comparison Operations (0x70-0x7F) ==========
    BC_CMP_EQ       = 0x70,  // [a, b] -> [a == b]
    BC_CMP_NE       = 0x71,  // [a, b] -> [a != b]
    BC_CMP_LT       = 0x72,  // [a, b] -> [a < b]
    BC_CMP_LE       = 0x73,  // [a, b] -> [a <= b]
    BC_CMP_GT       = 0x74,  // [a, b] -> [a > b]
    BC_CMP_GE       = 0x75,  // [a, b] -> [a >= b]
    BC_CMP_EQ_F     = 0x76,  // [a, b] -> [a == b] (float)
    BC_CMP_LT_F     = 0x77,  // [a, b] -> [a < b] (float)

    // ========== Logical Operations (0x80-0x8F) ==========
    BC_LOG_AND      = 0x80,  // [a, b] -> [a && b]
    BC_LOG_OR       = 0x81,  // [a, b] -> [a || b]
    BC_LOG_NOT      = 0x82,  // [a] -> [!a]

    // ========== Control Flow (0x90-0x9F) ==========
    BC_JUMP         = 0x90,  // [] -> []        ; offset16
    BC_JUMP_W       = 0x91,  // [] -> []        ; offset32
    BC_JUMP_IF_TRUE = 0x92,  // [cond] -> []    ; offset16
    BC_JUMP_IF_FALSE= 0x93,  // [cond] -> []    ; offset16
    BC_JUMP_IF_NULL = 0x94,  // [ref] -> []     ; offset16
    BC_JUMP_IF_NOT_NULL = 0x95, // [ref] -> []  ; offset16

    // ========== Function Calls (0xA0-0xAF) ==========
    BC_CALL         = 0xA0,  // [callee, args...] -> [result] ; argc8
    BC_CALL_W       = 0xA1,  // [args...] -> [result] ; func_idx32, argc8
    BC_CALL_NATIVE  = 0xA2,  // [args...] -> [result] ; native_idx16, argc8
    BC_TAIL_CALL    = 0xA3,  // [callee, args...] -> [result] ; argc8
    BC_RETURN       = 0xA4,  // [value] -> []
    BC_RETURN_VOID  = 0xA5,  // [] -> []
    BC_CALL_INTERFACE = 0xA6, // [receiver, args...] -> [result] ; iface_idx16, method_idx16, argc8
    BC_DEFER_PUSH   = 0xA7,  // [] -> [] ; defer_block_idx16 - pushes defer block onto defer stack
    BC_DEFER_POP_EXEC = 0xA8, // [] -> [] - pops and executes all defers for current scope
    BC_INTERFACE_WRAP = 0xA9, // [concrete, methods...] -> [interface] ; iface_idx16, method_count8
    BC_CALL_LINKED   = 0xAA,  // [args...] -> [result] ; name_const32, argc8

    // ========== Type Conversions (0xB0-0xBF) ==========
    BC_I32_TO_I64   = 0xB0,  // [i32] -> [i64]
    BC_I64_TO_I32   = 0xB1,  // [i64] -> [i32]
    BC_I32_TO_F64   = 0xB2,  // [i32] -> [f64]
    BC_I64_TO_F64   = 0xB3,  // [i64] -> [f64]
    BC_F64_TO_I32   = 0xB4,  // [f64] -> [i32]
    BC_F64_TO_I64   = 0xB5,  // [f64] -> [i64]
    BC_F32_TO_F64   = 0xB6,  // [f32] -> [f64]
    BC_F64_TO_F32   = 0xB7,  // [f64] -> [f32]

    // ========== Array Operations (0xC0-0xCF) ==========
    BC_A_NEW        = 0xC0,  // [size] -> [array]     ; type_idx16
    BC_A_GET        = 0xC1,  // [array, idx] -> [value]
    BC_A_SET        = 0xC2,  // [array, idx, value] -> []
    BC_A_LEN        = 0xC3,  // [array] -> [length]
    BC_A_SLICE      = 0xC4,  // [array, start, end] -> [slice]
    BC_A_PUSH       = 0xCA,  // [array, value] -> [array]; immutable operation
    BC_A_PUSH_DB_ROW = 0xCB, // [array, result_id] -> [array]; type/spec idx16 pairs

    // ========== String Operations (0xD0-0xDF) ==========
    BC_S_NEW        = 0xD0,  // [] -> [string]       ; str_idx16
    BC_S_CONCAT     = 0xD1,  // [s1, s2] -> [s1+s2]
    BC_S_GET        = 0xD2,  // [str, idx] -> [char]
    BC_S_LEN        = 0xD3,  // [str] -> [length]
    BC_S_SUBSTR     = 0xD4,  // [str, start, end] -> [substr]
    BC_S_EQ         = 0xD5,  // [s1, s2] -> [bool]
    BC_S_CONCAT_PARTS = 0xD6, // [array] -> [string]; immutable operation
    BC_S_CONCAT_GUARD = 0xD7, // [] -> [bool]; check the current source builtin binding

    // ========== Object/Struct Operations (0xE0-0xE3) ==========
    BC_O_NEW        = 0xE0,  // [] -> [object]       ; type_idx16
    BC_O_GET        = 0xE1,  // [obj] -> [value]     ; field_idx16
    BC_O_SET        = 0xE2,  // [obj, value] -> []   ; field_idx16
    BC_O_INSTANCEOF = 0xE3,  // [obj] -> [bool]      ; type_idx16
    BC_O_NEW_DYNAMIC = 0xD8, // [] -> [object]       ; no nominal type reference

    // ========== Variant/Enum Operations (0xE4-0xE7) ==========
    BC_VARIANT_NEW   = 0xE4,  // [tag, payload?] -> [variant] ; has_payload8, type_id32
    BC_VARIANT_TAG   = 0xE5,  // [variant] -> [tag]   ; get discriminant/tag
    BC_VARIANT_PAYLOAD = 0xE6, // [variant] -> [payload] ; extract payload value
    BC_VARIANT_IS    = 0xE7,  // [variant, tag] -> [bool] ; check if variant has tag
    BC_TYPE_IS       = 0xC9,  // [value, type_id] -> [bool] ; runtime type identity check
    BC_TRY_DISARM    = 0x0F,  // [] -> []             ; pop handler without running finally

    // ========== Closure Operations (0xF0-0xF3) ==========
    BC_CLOSURE_NEW  = 0xF0,  // [captures...] -> [closure] ; func_idx16, capture_count8
    BC_CLOSURE_CALL = 0xF1,  // [closure, args...] -> [result] ; argc8
    BC_LOAD_CAPTURE = 0xF2,  // [] -> [value]        ; idx8
    BC_STORE_CAPTURE= 0xF3,  // [value] -> []        ; idx8

    // ========== Iterator Operations (0xC5-0xC8) ==========
    BC_ITER_NEW     = 0xC5,  // [collection] -> [iterator] ; create iterator
    BC_ITER_NEXT    = 0xC6,  // [iterator] -> [has_value, value] ; advance iterator
    BC_ITER_UNPACK  = 0xC7,  // [value, pattern_count] -> [elem1, elem2, ...] ; unpack into pattern
    BC_ITER_CLOSE   = 0xC8,  // [iterator] -> [] ; close iterator

    // ========== Exception Handling (0xF4-0xF7) ==========
    BC_TRY          = 0xF4,  // [] -> []             ; catch_offset16, finally_offset16
    BC_TRY_END      = 0xF5,  // [] -> []             ; pop exception handler, run finally
    BC_THROW        = 0xF6,  // [exception] -> []    ; throw exception
    BC_CATCH        = 0xF7,  // [] -> [exception]    ; catch exception (pushes exception value)

    // ========== Debug/Special (0xF8-0xFF) ==========
    BC_BREAKPOINT   = 0xF8,  // [] -> [] (debugger break)
    BC_FINALLY      = 0xF9,  // [] -> []             ; marks start of finally block
    BC_FINALLY_END  = 0xFA,  // [] -> []             ; end finally, resume normal/exception flow
    BC_PRINT        = 0xFB,  // [value] -> [] (debug print)
    BC_HALT         = 0xFC,  // [] -> [] (stop execution)
    BC_RETHROW      = 0xFD,  // [] -> []             ; rethrow pending exception after finally
    BC_EXTENDED     = 0xFE,  // extended opcode (next byte is sub-opcode)
    BC_INVALID      = 0xFF,  // invalid instruction (trap)

};

enum BCCaptureMode {
    BC_CAPTURE_CLOSED = 0,
    BC_CAPTURE_OPEN = 1,
    BC_CAPTURE_UPVALUE = 2,
};

// ============================================================================
// Bytecode Value Types
// ============================================================================

/**
 * Value type tags for the constant pool and runtime values.
 */
enum BCTypeTag {
    BC_TYPE_NULL    = 0,
    BC_TYPE_BOOL    = 1,
    BC_TYPE_I8      = 2,
    BC_TYPE_I16     = 3,
    BC_TYPE_I32     = 4,
    BC_TYPE_I64     = 5,
    BC_TYPE_F32     = 6,
    BC_TYPE_F64     = 7,
    BC_TYPE_STRING  = 8,
    BC_TYPE_ARRAY   = 9,
    BC_TYPE_OBJECT  = 10,
    BC_TYPE_FUNCTION= 11,
    BC_TYPE_CLOSURE = 12,
    BC_TYPE_NOMINAL_OBJECT = 13,
};

// ============================================================================
// Bytecode File Structures
// ============================================================================

/**
 * Bytecode file header (16 bytes).
 */
struct BCHeader {
    uint32_t magic;           // BC_MAGIC
    uint8_t  version_major;   // Major version
    uint8_t  version_minor;   // Minor version
    uint8_t  version_patch;   // Patch version
    uint8_t  flags;           // Flags (debug info, etc.)
    uint32_t checksum;        // CRC32 of content
    uint32_t file_size;       // Total file size
};

/**
 * Serialized module artifact kind.
 *
 * The kind is part of the executable contract, not a cache-directory hint.
 * A split module contains relocatable local bodies and is only valid as an
 * input to the lazy/linking path. An executable graph owns its complete
 * linked function-index space and is valid for direct execution.
 */
enum BCModuleArtifactKind : uint8_t {
    BC_MODULE_ARTIFACT_EXECUTABLE_GRAPH = 0,
    BC_MODULE_ARTIFACT_SPLIT_MODULE = 1,
};

constexpr uint8_t BC_MODULE_ARTIFACT_KIND_MASK = 0x03;
// Startup images may store non-entry function bodies as authenticated slices
// instead of keeping them in the eager code section.
constexpr uint8_t BC_FLAG_STARTUP_BODY_SLICES = 1u << 2;

inline BCModuleArtifactKind bc_module_artifact_kind(const BCHeader& header) {
    return static_cast<BCModuleArtifactKind>(header.flags & BC_MODULE_ARTIFACT_KIND_MASK);
}

struct BCStringConstant {
    uint32_t offset;
    uint32_t length;
};

struct BCFunctionConstant {
    uint32_t func_idx;
};

struct BCNominalObjectConstant {
    uint64_t graph_identity;
    uint32_t local_type_id;
    uint32_t schema_idx;
};

/**
 * Constant pool entry.
 */
struct BCConstant {
    BCTypeTag type;           // Type of the constant
    union {
        int64_t  i64;         // Integer value
        double   f64;         // Float value
        BCStringConstant string;
        BCFunctionConstant function;
        BCNominalObjectConstant nominal_object;
    } value;
};

/**
 * Constant pool.
 */
struct BCConstPool {
    BCConstant* entries;      // Array of constants
    size_t count;             // Number of entries
    size_t capacity;          // Allocated capacity

    // String table for string constants
    char* string_data;        // Raw string data
    size_t string_size;       // Size of string data
    size_t string_capacity;   // Allocated capacity
};

/**
 * Function definition.
 */
struct BCCallParameterConstraint {
    // Stable runtime kind plus artifact-local canonical type identity. A zero
    // type ID means unresolved, not Any. Non-primitive graphs remain owned by
    // the producing artifact, never by the linked function-table index.
    uint32_t type_id;
    uint32_t kind;
};

// Authenticated HTTP frame entry contract.  The contract is execution data,
// not reflection metadata: it allows the VM to preserve Request/Response
// capabilities without materializing public aggregate objects.  Zero means
// that the function is an ordinary aggregate-ABI function.
struct BCHttpFrameContract {
    uint8_t flags = 0;
    uint8_t request_parameter = 0xFF;
    uint8_t response_parameter = 0xFF;
    uint8_t version = 0;
    uint32_t shape_id = 0;
    uint64_t effect_identity = 0;
};

enum BCHttpFrameContractFlags : uint8_t {
    BC_HTTP_FRAME_CONTRACT_NONE = 0,
    BC_HTTP_FRAME_REQUEST_READ = 1u << 0,
    BC_HTTP_FRAME_RESPONSE_TERMINAL = 1u << 1,
    BC_HTTP_FRAME_HELPER_PRESERVING = 1u << 2,
};

struct BCFuncDef {
    uint32_t name_idx;        // Index in constant pool for name
    uint32_t code_offset;     // Offset in code section
    uint32_t code_size;       // Size of code in bytes
    uint16_t max_stack;       // Maximum stack depth
    uint16_t max_locals;      // Maximum local variables
    uint8_t  param_count;     // Number of parameters
    uint8_t  return_type;     // Return type tag
    uint8_t  flags;           // Function flags
    uint8_t  reserved;        // Padding
    uint64_t constraint_owner_identity = 0;
    BCCallParameterConstraint* parameter_constraints = nullptr;
    uint16_t constraint_count = 0;
    bool has_call_contract = false;
    BCHttpFrameContract http_frame_contract{};
};

/**
 * A compiler-owned suspension boundary for an async bytecode function.
 * Offsets are absolute module-code offsets so the record remains valid for
 * mapped startup images and for linked modules after code relocation.
 */
struct BCAsyncResumePoint {
    uint32_t function_index;
    uint32_t suspend_offset;
    uint32_t resume_offset;
    uint16_t stack_depth;
    uint16_t local_count;
    uint16_t flags;
    uint16_t reserved;
};

// Process-local body state. Serialized bytecode accepts READY bodies only;
// LAZY and FAILED are used by the source-run lazy compiler boundary.
enum BCFuncBodyState : uint8_t {
    BC_FUNC_BODY_READY = 0,
    BC_FUNC_BODY_LAZY = 1,
    BC_FUNC_BODY_FAILED = 2,
};

/**
 * Function flags.
 */
enum BCFuncFlags {
    BC_FUNC_FLAG_NONE       = 0,
    BC_FUNC_FLAG_NATIVE     = 1 << 0,  // Native function
    BC_FUNC_FLAG_VARARGS    = 1 << 1,  // Variadic function
    BC_FUNC_FLAG_EXPORTED   = 1 << 2,  // Exported symbol
    BC_FUNC_FLAG_CLOSURE    = 1 << 3,  // Can capture variables
    BC_FUNC_FLAG_ASYNC      = 1 << 4,  // Requires suspend/resume semantics
    BC_FUNC_FLAG_ASYNC_CALL = 1 << 5,  // Calls a function with suspendable semantics
    BC_FUNC_FLAG_ASYNC_WRAPPER = 1 << 6, // Promise wrapper; body owns suspension
};

/**
 * Function table.
 */
struct BCFuncTable {
    BCFuncDef* functions;     // Array of function definitions
    size_t count;             // Number of functions
    size_t capacity;          // Allocated capacity
};

/**
 * Exception handler entry.
 */
struct BCExceptionHandler {
    uint32_t try_start;       // Start of try block
    uint32_t try_end;         // End of try block
    uint32_t handler_pc;      // Handler address
    uint32_t catch_type;      // Type to catch (0 = all)
};

/**
 * Debug line number entry.
 */
struct BCLineInfo {
    uint32_t pc;              // Bytecode offset
    uint32_t line;            // Source line number
};

/**
 * Debug local variable info.
 */
struct BCLocalInfo {
    uint32_t name_idx;        // Name in constant pool
    uint16_t slot;            // Local slot index
    uint16_t type_idx;        // Type in constant pool
    uint32_t start_pc;        // Scope start
    uint32_t end_pc;          // Scope end
};

/**
 * Debug information for a function.
 */
struct BCDebugInfo {
    uint32_t func_idx;        // Function index
    BCLineInfo* lines;        // Line number table
    size_t line_count;        // Number of line entries
    BCLocalInfo* locals;      // Local variable info
    size_t local_count;       // Number of local entries
};

/**
 * Complete bytecode module.
 */
struct BCCallTypeGraph {
    uint64_t identity;
    uint8_t* data;
    size_t size;
};

struct BCMappedBodySlice {
    uint32_t function_index;
    uint32_t code_offset;
    uint32_t code_size;
    uint32_t checksum;
    const uint8_t* data;
};

struct BCModule;
typedef void (*BCCodeRelocationCallback)(BCModule* module,
                                         const uint8_t* old_code,
                                         uint8_t* new_code,
                                         size_t old_code_size,
                                         void* context);

struct BCModule {
    char* name;               // Module name
    BCHeader header;          // File header
    BCConstPool const_pool;   // Constant pool
    BCFuncTable func_table;   // Function table

    // Compiler-emitted suspension boundaries. The table is execution data,
    // not debug information, and is retained in deployment/startup images.
    BCAsyncResumePoint* async_resume_points;
    size_t async_resume_point_count;
    size_t async_resume_point_capacity;

    // Code section
    uint8_t* code;            // Bytecode instructions
    size_t code_size;         // Code size in bytes
    size_t code_capacity;     // Allocated capacity
    // Process-local consumers may keep instruction pointers while a lazy body
    // is appended. Notify the owner when the contiguous code buffer moves so
    // it can relocate live interpreter/defer/exception pointers.
    BCCodeRelocationCallback code_relocation_callback;
    void* code_relocation_context;

    // Debug info (optional)
    BCDebugInfo* debug_info;  // Per-function debug info
    size_t debug_count;       // Number of debug entries

    // Source file info
    char* source_file;        // Source file name

    // Ordered module initializers required by a linked application artifact.
    // These names are serialized with the artifact so direct .vjbc execution
    // has the same initialization contract as source/cache execution.
    char** initializer_names;
    // Function-table indices for the ordered initializers.  Linked artifacts
    // persist these so hosts do not repeat name lookup during startup.
    // UINT32_MAX means the artifact predates this index table (or requires
    // the legacy name path for compatibility).
    uint32_t* initializer_function_indices;
    size_t initializer_count;
    size_t initializer_capacity;

    // Resolved entry function for a linked application.  UINT32_MAX keeps
    // older artifacts compatible with name-based entry discovery.
    uint32_t entry_function_index;

    // Optional self-describing application-container manifest. Per-module
    // cache artifacts leave this empty; published linked .vjbc artifacts use
    // it to carry module/dependency and toolchain identities with the
    // bytecode rather than relying on a mutable cache sidecar.
    uint8_t* artifact_manifest;
    size_t artifact_manifest_size;

    // Compact startup execution index emitted beside the textual artifact
    // manifest for startup-body-slice images. It is retained in the backing
    // mapping when available, otherwise owned by the module. The textual
    // index remains for compatibility with older artifacts.
    const uint8_t* startup_execution_index;
    size_t startup_execution_index_size;
    bool startup_execution_index_owned;

    // Optional portable native-tier input. This is compiler input, not a
    // process-local code pointer: the current process must still create fresh
    // executable addresses after validating the payload.
    uint8_t* native_tier_input;
    size_t native_tier_input_size;
    bool native_tier_input_owned;

    // Canonical introspection metadata emitted from the IR module. The blob
    // is immutable after emission/deserialization and is owned by BCModule.
    uint8_t* metadata;
    size_t metadata_size;
    BCMetadataProfile metadata_profile;
    uint64_t metadata_identity;
    // Execution-owned canonical graphs, separate from optional reflection.
    BCCallTypeGraph* call_type_graphs;
    size_t call_type_graph_count;

    // Optional read-only backing image retained by bc_read_file. Serialized
    // code, string data, and metadata may point into this mapping so a
    // production host can load an immutable artifact without copying its
    // largest sections into a second heap image. The mapping is released by
    // bc_module_destroy; ordinary bc_deserialize callers leave it null.
    const void* backing_mapping;
    size_t backing_mapping_size;
    // True only for a private mapping of an immutable artifact file. This
    // prevents file-backed residency advice from touching anonymous mappings.
    bool backing_mapping_file_backed;

    // Optional retained source IR for an in-process hot tier. This is not
    // serialized and is null for deserialized artifacts. Runtime bytecode
    // ownership must not depend on IR: compiler code installs the matching
    // payload destructor when it retains this pointer.
    struct IRModule* retained_ir;
    void (*retained_ir_destroy)(struct IRModule*);

    // A source-compiled in-process artifact may retain semantic declaration
    // and IR metadata allocated by an isolated compiler arena.  The arena is
    // transferred to the bytecode owner and must outlive the artifact rather
    // than being released when the worker callback returns.
    Arena* owned_compiler_arena;

    // Process-local identity used to reject asynchronous tier results from a
    // replaced module even when the allocator reuses the old address.
    uint64_t runtime_identity;

    // Prepared startup images may retain function bodies in the authenticated
    // read-only mapping and publish them only when first called. This state is
    // process-local and is never serialized as a body-state flag.
    bool mapped_lazy_bodies;
    BCMappedBodySlice* mapped_body_slices;
    size_t mapped_body_slice_count;
    bool mapped_body_slices_owned;
};

inline bool bc_module_is_split_artifact(const BCModule* module) {
    return module &&
           bc_module_artifact_kind(module->header) == BC_MODULE_ARTIFACT_SPLIT_MODULE;
}

// ============================================================================
// Instruction Information
// ============================================================================

/**
 * Instruction metadata.
 */
struct BCInstructionInfo {
    const char* name;         // Mnemonic name
    int8_t stack_effect;      // Net stack change (-128 for variable)
    uint8_t operand_size;     // Size of immediate operands
    uint8_t flags;            // Instruction flags
};

/**
 * Instruction flags.
 */
enum BCInstFlags {
    BC_INST_FLAG_NONE       = 0,
    BC_INST_FLAG_BRANCH     = 1 << 0,  // Control flow
    BC_INST_FLAG_CALL       = 1 << 1,  // Function call
    BC_INST_FLAG_RETURN     = 1 << 2,  // Return instruction
    BC_INST_FLAG_CONST      = 1 << 3,  // Loads constant
    BC_INST_FLAG_WIDE       = 1 << 4,  // Has wide variant
};

// ============================================================================
// Bytecode Module API
// ============================================================================

/**
 * Create a new bytecode module.
 */
BCModule* bc_module_create(const char* name);

/**
 * Retain a module while storing it in an asynchronous or runtime-owned object.
 * Every successful retain must be balanced by bc_module_destroy(). Returns
 * false for modules not created by the bytecode module API or on refcount
 * overflow.
 */
VJ_API bool bc_module_retain(BCModule* module);

/**
 * Emit bytecode from IR module.
 */
BCModule* bc_emit_module(struct IRModule* ir_module);

/** Emit a process-local module with one eager body and lazy function bodies. */
BCModule* bc_emit_lazy_module(struct IRModule* ir_module,
                              uint32_t eager_function_index);

/** Emit a lazy module with an additional validated set of eager function names. */
BCModule* bc_emit_lazy_module_with_eager_names(
    struct IRModule* ir_module, const char* const* eager_function_names,
    size_t eager_function_name_count);

/** Materialize one lazy function body into a retained source-run module. */
bool bc_materialize_function_body(BCModule* module, struct IRModule* ir_module,
                                  uint32_t function_index);

/** Enable validated mapped-body publication for a prepared startup image. */
bool bc_enable_mapped_lazy_bodies(BCModule* module);

/** Publish one body already present in an authenticated read-only mapping. */
bool bc_materialize_mapped_function_body(BCModule* module, uint32_t function_index);

/** Return whether the module has enabled mapped startup-body publication. */
bool bc_module_has_mapped_lazy_bodies(const BCModule* module);

/** Emit bytecode with an explicit metadata retention profile. */
BCModule* bc_emit_module_with_metadata_profile(struct IRModule* ir_module,
                                                BCMetadataProfile profile);

/** Emit reflection metadata and call contracts without VM executable bodies. */
BCModule* bc_emit_metadata_with_profile(struct IRModule* ir_module,
                                        BCMetadataProfile profile);

/** Serialize a deployment artifact with compact runtime invocation contracts. */
uint8_t* bc_serialize_deployment(const BCModule* module, size_t* size_out);

/** Serialize a startup image payload with compact runtime invocation contracts. */
uint8_t* bc_serialize_startup_image(const BCModule* module, size_t* size_out);

/** Write a module artifact that contains eager startup bodies and lazy body slices. */
bool bc_write_startup_image_file(const BCModule* module, const char* filename);

/**
 * Release one bytecode module reference. Module resources are freed after the
 * final caller, VM, and compiled-code reference is released.
 */
VJ_API void bc_module_destroy(BCModule* module);

/** Retain the source IR for a later in-process native-tier promotion. */
bool bc_module_retain_ir(BCModule* module, struct IRModule* ir_module);

/** Attach a copied portable native-tier input payload to a module artifact. */
bool bc_module_set_native_tier_input(BCModule* module, const uint8_t* data, size_t size);

/** Return the portable native-tier input payload owned by the module. */
const uint8_t* bc_module_native_tier_input(const BCModule* module, size_t* size_out);

/**
 * Get module name.
 */
const char* bc_module_get_name(const BCModule* module);

/** Append an ordered module initializer name to a linked artifact. */
bool bc_module_add_initializer(BCModule* module, const char* name, size_t length);

/**
 * Return the serialized canonical introspection metadata for a module.
 * The returned pointer remains owned by the BCModule.
 */
const uint8_t* bc_metadata_data(const BCModule* module, size_t* size_out);

/** Set the metadata retention profile before bytecode emission. */
bool bc_module_set_metadata_profile(BCModule* module, BCMetadataProfile profile);

/** Get the selected metadata retention profile. */
BCMetadataProfile bc_module_metadata_profile(const BCModule* module);

/** Get the stable identity digest of the emitted metadata artifact. */
uint64_t bc_module_metadata_identity(const BCModule* module);

/** Validate a serialized introspection metadata blob. */
bool bc_metadata_validate(const uint8_t* data, size_t size);

/** Validate metadata structure after the containing artifact was authenticated. */
bool bc_metadata_validate_authenticated(const uint8_t* data, size_t size);

/** Read profile and identity from a validated metadata blob. */
BCMetadataProfile bc_metadata_profile(const uint8_t* data, size_t size);
uint64_t bc_metadata_identity(const uint8_t* data, size_t size);

// ============================================================================
// Constant Pool API
// ============================================================================

/**
 * Add an integer constant to the pool.
 * Returns the constant pool index.
 */
uint32_t bc_const_add_int(BCModule* module, int64_t value);

/**
 * Add a float constant to the pool.
 */
uint32_t bc_const_add_float(BCModule* module, double value);

/**
 * Add a string constant to the pool.
 */
uint32_t bc_const_add_string(BCModule* module, const char* str, size_t length);

/**
 * Add a type descriptor constant to the pool.
 * Used for typed array and object allocation instructions.
 * @param module The bytecode module
 * @param type_tag The type tag (BC_TYPE_*)
 * @param type_name Optional type name (e.g., struct name)
 * @return The constant pool index
 */
uint32_t bc_const_add_type(BCModule* module, BCTypeTag type_tag, const char* type_name);

/**
 * Get a constant by index.
 */
const BCConstant* bc_const_get(const BCModule* module, uint32_t index);

/**
 * Get string data for a string constant.
 */
const char* bc_const_get_string(const BCModule* module, const BCConstant* constant);

// ============================================================================
// Function Table API
// ============================================================================

/**
 * Add a function definition.
 * Returns the function index.
 */
uint32_t bc_func_add(BCModule* module, const BCFuncDef* func);

/**
 * Get a function definition by index.
 */
const BCFuncDef* bc_func_get(const BCModule* module, uint32_t index);

/**
 * Find a function by name.
 * Returns the function index or UINT32_MAX if not found.
 */
uint32_t bc_func_find(const BCModule* module, const char* name);

bool bc_module_add_async_resume_point(BCModule* module,
                                      const BCAsyncResumePoint* point);
void bc_module_remove_async_resume_points(BCModule* module, uint32_t function_index);
const BCAsyncResumePoint* bc_module_find_async_resume_point(
    const BCModule* module, uint32_t function_index, uint32_t resume_offset);

// ============================================================================
// Code Emission API
// ============================================================================

/**
 * Emit a single-byte opcode.
 */
void bc_emit_op(BCModule* module, BCOpcode op);

/**
 * Emit an opcode with 8-bit operand.
 */
void bc_emit_op_u8(BCModule* module, BCOpcode op, uint8_t operand);

/**
 * Emit an opcode with 16-bit operand.
 */
void bc_emit_op_u16(BCModule* module, BCOpcode op, uint16_t operand);

/**
 * Emit an opcode with 32-bit operand.
 */
void bc_emit_op_u32(BCModule* module, BCOpcode op, uint32_t operand);

/**
 * Emit an opcode with signed 16-bit operand (for jumps).
 */
void bc_emit_op_i16(BCModule* module, BCOpcode op, int16_t operand);

/**
 * Append a raw 8-bit operand byte, growing the code buffer as needed.
 */
void bc_emit_u8_raw(BCModule* module, uint8_t value);

/**
 * Append a raw 16-bit operand payload in little-endian order.
 */
void bc_emit_u16_raw(BCModule* module, uint16_t value);

/**
 * Get current code position.
 */
uint32_t bc_get_code_pos(const BCModule* module);

/**
 * Patch a 16-bit operand at a previous position.
 */
void bc_patch_u16(BCModule* module, uint32_t pos, uint16_t value);

/**
 * Patch a 32-bit operand at a previous position.
 */
void bc_patch_u32(BCModule* module, uint32_t pos, uint32_t value);

// ============================================================================
// Debug Info API
// ============================================================================

/**
 * Add line number information.
 */
void bc_debug_add_line(BCModule* module, uint32_t func_idx,
                       uint32_t pc, uint32_t line);

/**
 * Resolve the source line for a function PC using the line table.
 * Returns 0 when debug info is unavailable.
 */
uint32_t bc_debug_line_at(const BCModule* module, uint32_t func_idx, uint32_t pc);

/**
 * Clear any existing debug lines and locals for a function.
 */
void bc_debug_reset_function(BCModule* module, uint32_t func_idx);

/**
 * Add local variable information.
 */
void bc_debug_add_local(BCModule* module, uint32_t func_idx,
                        const char* name, uint16_t slot,
                        uint32_t start_pc, uint32_t end_pc);

/**
 * Add local variable information with type.
 */
void bc_debug_add_local_typed(BCModule* module, uint32_t func_idx,
                               const char* name, uint16_t slot,
                               BCTypeTag type_tag, const char* type_name,
                               uint32_t start_pc, uint32_t end_pc);

// ============================================================================
// Instruction Information API
// ============================================================================

/**
 * Get instruction info for an opcode.
 */
const BCInstructionInfo* bc_get_instruction_info(BCOpcode op);

/**
 * Get the name of an opcode.
 */
const char* bc_opcode_name(BCOpcode op);

/**
 * Get stack effect of an opcode (-128 means variable).
 */
int bc_opcode_stack_effect(BCOpcode op);

/**
 * Get operand size of an opcode in bytes.
 */
int bc_opcode_operand_size(BCOpcode op);

// ============================================================================
// Serialization API
// ============================================================================

/**
 * Serialize bytecode module to buffer.
 * Returns allocated buffer (caller must free) and sets size.
 */
uint8_t* bc_serialize(const BCModule* module, size_t* size_out);

/**
 * Deserialize bytecode module from buffer.
 * Returns NULL on error.
 */
BCModule* bc_deserialize(const uint8_t* data, size_t size);

/**
 * Deserialize from an immutable mapping owned by the returned module.
 * The mapping must remain valid for the module lifetime; bc_module_destroy
 * releases it after all mapped sections have been detached.
 */
BCModule* bc_deserialize_with_backing(const uint8_t* data, size_t size,
                                      const void* backing_mapping,
                                      size_t backing_mapping_size);

/**
 * Deserialize from an immutable mapping after the complete bytecode payload
 * has already been authenticated by an enclosing artifact.
 *
 * The caller must verify the exact [data, size) bytes before calling this
 * entry. The inner bytecode checksum is skipped to avoid validating the same
 * immutable bytes twice.
 */
BCModule* bc_deserialize_with_backing_verified(const uint8_t* data, size_t size,
                                               const void* backing_mapping,
                                               size_t backing_mapping_size);

/**
 * Write bytecode module to file.
 * Returns true on success.
 */
bool bc_write_file(const BCModule* module, const char* filename);

/**
 * Read bytecode module from file.
 * Returns NULL on error.
 */
VJ_API BCModule* bc_read_file(const char* filename);

/** Read a cache-authenticated bytecode artifact without repeating its checksum and graph scan. */
VJ_API BCModule* bc_read_file_verified(const char* filename);

/** Return the most recent bytecode-read failure for the calling thread. */
VJ_API const char* bc_bytecode_last_error(void);

/** Register the embedded metadata from a serialized `.vjbc` file. */
bool vj_metadata_register_bytecode_file(const char* filename);

// ============================================================================
// Verification API
// ============================================================================

/**
 * Verification result with detailed error information.
 */
struct BCVerifyResult {
    bool is_valid;            // Whether module is valid
    char** errors;            // Array of error messages
    size_t error_count;       // Number of errors
};

/**
 * Verify bytecode module integrity.
 * Returns true if module is valid.
 */
bool bc_verify(const BCModule* module);

/**
 * Verify bytecode module with detailed error information.
 */
BCVerifyResult bc_verify_detailed(const BCModule* module);

/**
 * Free verification result.
 */
void bc_verify_result_free(BCVerifyResult* result);

// ============================================================================
// Disassembly API
// ============================================================================

/**
 * Disassemble a single instruction.
 * Returns number of bytes consumed.
 */
int bc_disassemble_instruction(const uint8_t* code, size_t offset,
                               char* buffer, size_t buffer_size);

/**
 * Disassemble a function.
 */
void bc_disassemble_function(const BCModule* module, uint32_t func_idx,
                             void (*print_fn)(const char* line, void* ctx),
                             void* ctx);

/**
 * Disassemble entire module.
 */
void bc_disassemble_module(const BCModule* module,
                           void (*print_fn)(const char* line, void* ctx),
                           void* ctx);

/**
 * Print disassembly to stdout.
 */
void bc_print_disassembly(const BCModule* module);

// ============================================================================
// Statistics API
// ============================================================================

/**
 * Bytecode statistics.
 */
struct BCStats {
    size_t total_code_size;       // Total bytes of code
    size_t total_const_size;      // Total bytes of constants
    size_t total_debug_size;      // Total bytes of debug info
    size_t function_count;        // Number of functions
    size_t constant_count;        // Number of constants
    size_t instruction_count;     // Number of instructions
    size_t opcode_counts[256];    // Count per opcode
};

/**
 * Collect bytecode statistics.
 */
BCStats bc_collect_stats(const BCModule* module);

/**
 * Print bytecode statistics.
 */
void bc_print_stats(const BCStats* stats);

#endif /* VJ_BYTECODE_H */
