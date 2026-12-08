#ifndef VJ_IR_HPP
#define VJ_IR_HPP

#include <stddef.h>
#include <stdint.h>
#include "vj/function_effect.hpp"
#include <stdbool.h>

// These anonymous C unions/structs are part of the public ABI layout. Clang
// diagnoses their intentional C-compatible spelling when parsed as C++.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgnu-anonymous-struct"
#pragma clang diagnostic ignored "-Wnested-anon-types"
#endif

// Forward declarations
struct IRModule;
struct IRFunction;
struct IRBasicBlock;
struct IRInstruction;
struct IRValue;
struct IRType;
struct Type;
struct VjWorkflowIr;

struct IRReflectionExport {
    char* name;
    char* origin_module_name;
    char* origin_name;
    char* owner_module_name;
    char* link_name;
    uint8_t kind;
    uint8_t visibility;
    const struct Type* semantic_type;
};

// ============================================================================
// IR Instruction Opcodes (Three-Address Code Format)
// ============================================================================

enum IROpcode {
    // ---- Arithmetic Instructions ----
    IR_ADD,         // result = op1 + op2
    IR_SUB,         // result = op1 - op2
    IR_MUL,         // result = op1 * op2
    IR_DIV,         // result = op1 / op2
    IR_MOD,         // result = op1 % op2
    IR_NEG,         // result = -op1

    // ---- Bitwise Instructions ----
    IR_AND,         // result = op1 & op2
    IR_OR,          // result = op1 | op2
    IR_XOR,         // result = op1 ^ op2
    IR_SHL,         // result = op1 << op2
    IR_SHR,         // result = op1 >> op2 (logical shift)
    IR_SAR,         // result = op1 >> op2 (arithmetic shift)
    IR_NOT,         // result = ~op1

    // ---- Comparison Instructions ----
    IR_CMP_EQ,      // result = op1 == op2
    IR_CMP_NE,      // result = op1 != op2
    IR_CMP_LT,      // result = op1 < op2
    IR_CMP_LE,      // result = op1 <= op2
    IR_CMP_GT,      // result = op1 > op2
    IR_CMP_GE,      // result = op1 >= op2

    // ---- Logical Instructions ----
    IR_LOG_AND,     // result = op1 && op2 (short-circuit)
    IR_LOG_OR,      // result = op1 || op2 (short-circuit)
    IR_LOG_NOT,     // result = !op1

    // ---- Memory Instructions ----
    IR_LOAD,        // result = *address
    IR_STORE,       // *address = value
    IR_ALLOCA,      // result = allocate stack memory
    IR_GEP,         // Get Element Ptr: result = base + offset

    // ---- Control Flow Instructions ----
    IR_JUMP,        // unconditional jump to label
    IR_BRANCH,      // conditional branch: if (cond) goto label1 else label2
    IR_CALL,        // result = call function(args...)
    IR_CALL_INTERFACE, // result = interface_call(receiver, method_idx, args...)
    IR_INTERFACE_WRAP, // result = wrap concrete value with interface method table
    IR_RET,         // return value
    IR_RET_VOID,    // return (no value)

    // ---- Type Conversion Instructions ----
    IR_CAST,        // result = (type)op1
    IR_TRUNC,       // truncate integer to smaller size
    IR_ZEXT,        // zero extend integer to larger size
    IR_SEXT,        // sign extend integer to larger size
    IR_ITOF,        // int to float conversion
    IR_FTOI,        // float to int conversion
    IR_FTOF,        // float to float conversion (precision change)

    // ---- SSA-specific Instructions ----
    IR_PHI,         // SSA phi node: result = phi [val1, block1], [val2, block2], ...

    // ---- Array/Aggregate Operations ----
    IR_ARRAY_NEW,       // result = new array[size]
    IR_ARRAY_GET,       // result = array[index]
    IR_ARRAY_SET,       // array[index] = value
    IR_ARRAY_LEN,       // result = length of array
    IR_ARRAY_SLICE,     // result = array[start:end] - create sub-array

    // ---- Iterator Operations ----
    IR_ITER_NEW,        // result = create iterator from collection
    IR_ITER_NEXT,       // result = iterator.next() -> (bool, value)
    IR_ITER_UNPACK,     // unpack value into multiple vars for pattern
    IR_ITER_CLOSE,      // close iterator (cleanup)

    // ---- String Operations ----
    IR_STRING_NEW,      // result = new string(data, length)
    IR_STRING_CONCAT,   // result = str1 + str2
    IR_STRING_GET,      // result = string[index]
    IR_STRING_LEN,      // result = length of string

    // ---- Object/Record Operations ----
    IR_STRUCT_NEW,      // result = new struct
    IR_STRUCT_GET,      // result = struct.field
    IR_STRUCT_SET,      // struct.field = value

    // ---- Variant/Enum Operations ----
    IR_VARIANT_NEW,     // result = create variant with tag and optional payload
    IR_VARIANT_GET_TAG, // result = get discriminant/tag from variant
    IR_VARIANT_GET_PAYLOAD, // result = extract payload from variant
    IR_VARIANT_IS,      // result = check if variant matches specific tag
    IR_TYPE_IS,         // result = check a boxed value against a runtime type id

    // ---- Function Operations ----
    IR_CLOSURE,         // result = create closure
    IR_LOAD_FUNC,       // result = load function pointer
    IR_LOAD_CAPTURE,    // result = load upvalue at index
    IR_STORE_CAPTURE,   // store value to upvalue at index
    IR_CAPTURE_LOCAL,   // capture local variable as upvalue

    // ---- Special Instructions ----
    IR_NOP,             // no operation
    IR_COPY,            // result = op1 (simple copy/move)
    IR_UNDEF,           // undefined value
    IR_NULL,            // null/nil value

    // ---- Exception Handling Instructions ----
    IR_TRY_BEGIN,       // mark beginning of try region
    IR_TRY_END,         // mark end of try region
    IR_TRY_DISARM,      // pop the active handler without running finally
    IR_CATCH_BEGIN,     // mark beginning of catch handler
    IR_CATCH_END,       // mark end of catch handler
    IR_FINALLY_BEGIN,   // mark beginning of finally block
    IR_FINALLY_END,     // mark end of finally block
    IR_THROW,           // throw exception
    IR_RETHROW,         // rethrow current exception
    IR_LANDINGPAD,      // exception landing pad (receives exception)

    // ---- Defer Instructions ----
    IR_DEFER_PUSH,      // push defer statement onto defer stack
    IR_DEFER_POP_EXEC,  // pop and execute all defers for current scope

    // ---- Debug/Meta Instructions ----
    IR_DEBUG_LOC,       // debug location marker
    IR_COMMENT,         // comment for readability

    // Compiler-owned managed operations; never resolved through source globals.
    IR_ARRAY_PUSH,      // result = array; append value to array
    IR_STRING_CONCAT_PARTS, // result = flatten array of strings
    IR_STRING_CONCAT_GUARD, // result = canonical concat implementation is still bound
    IR_RECORD_INIT,     // result = complete record(declared-order field operands)
    IR_ARRAY_INIT,      // result = complete array(source-order element operands)
    IR_ARRAY_APPEND,    // checked mutable array append; no result
    IR_AWAIT,           // checked Task operand; exact completion result, absent for Void
    IR_OPTIONAL_NONE,   // canonical absence; result has an exact optional type
    IR_OPTIONAL_WRAP,   // optional<T> result from an exact T operand
    IR_OPTIONAL_HAS,    // Bool presence test of an exact optional operand
    IR_OPTIONAL_UNWRAP, // exact T result; fails for absence

};

// ============================================================================
// IR Value Types
// ============================================================================

enum IRValueKind {
    IR_VALUE_UNDEF,         // undefined
    IR_VALUE_REGISTER,      // virtual register (SSA value)
    IR_VALUE_CONSTANT,      // constant value
    IR_VALUE_GLOBAL,        // global variable
    IR_VALUE_FUNCTION,      // function reference
    IR_VALUE_BASIC_BLOCK,   // basic block reference
    IR_VALUE_ARGUMENT,      // function argument
};

// ============================================================================
// IR Type System
// ============================================================================

enum IRTypeKind {
    IR_TYPE_VOID,
    IR_TYPE_I1,         // boolean / 1-bit integer
    IR_TYPE_I8,         // 8-bit integer
    IR_TYPE_I16,        // 16-bit integer
    IR_TYPE_I32,        // 32-bit integer
    IR_TYPE_I64,        // 64-bit integer
    IR_TYPE_ANY,        // boxed VjValue bits carried as opaque 64-bit payload
    IR_TYPE_F32,        // 32-bit float
    IR_TYPE_F64,        // 64-bit float
    IR_TYPE_PTR,        // pointer
    IR_TYPE_ARRAY,      // array type
    IR_TYPE_STRUCT,     // structure type
    IR_TYPE_FUNCTION,   // function type
    IR_TYPE_STRING,     // string type
    IR_TYPE_NULL,       // semantic null alternative; not Void or pointer
    IR_TYPE_NULLABLE,   // checked optional type before machine representation
    IR_TYPE_UNION,      // checked alternatives before machine representation
    IR_TYPE_TASK,       // opaque task with a checked completion result edge
    IR_TYPE_BYTES,      // immutable owner-checked binary buffer
    IR_TYPE_DYNAMIC_OBJECT, // managed open object with dynamically typed fields
};

struct IRTypeArrayData {
    IRType* element_type;
    size_t length;
    bool fixed_length;
};

struct IRTypeStructData {
    IRType** field_types;
    size_t field_count;
    char** field_names;
};

struct IRTypeFunctionData {
    IRType* return_type;
    IRType** param_types;
    size_t param_count;
    bool is_variadic;
};

struct IRTypeUnionData {
    IRType** variants;
    size_t variant_count;
};

struct IRTypePointerData {
    IRType* pointee_type;
};

struct IRCheckedVariantAlternative {
    std::int64_t tag;
    char* name;
    IRType* payload; // Void denotes a unit alternative.
};

struct IRType {
    IRTypeKind kind;
    bool is_checked_variant;
    IRCheckedVariantAlternative* checked_variants;
    size_t checked_variant_count;
    char* name;       // Canonical name for named struct types
    size_t name_length;
    char* defining_module_path; // Owned nominal declaration origin
    size_t declaration_offset;
    bool has_declaration_offset;
    IRType** nominal_type_args; // Owned array of generic argument type references
    size_t nominal_type_arg_count;
    // Compiler-only metadata projection. These fields are never serialized
    // directly; the bytecode emitter converts them to the runtime schema.
    uint8_t metadata_kind;                 // VjTypeKind + 1, or 0 for derived
    uint8_t metadata_visibility;            // VjMetadataVisibility value
    const struct Type* semantic_type;      // Semantic owner while compiling
    const void* metadata_declaration;      // AST declaration for enum variants
    const void* metadata_owner_declaration; // AST declaration for documentation
    union {
        IRTypeArrayData array;
        IRTypeStructData struct_type;
        IRTypeFunctionData function;
        IRTypePointerData pointer;
        IRTypeUnionData union_type;
        IRType* nullable_inner;
        IRType* task_result;
    };
};

// ============================================================================
// IR Value Representation
// ============================================================================

struct IRConstantData {
    union {
        int64_t i;
        uint64_t u;
        double f;
        char* str;
        void* ptr;
    };
    size_t str_len;
};

struct IRRegisterData {
    IRInstruction* def;
};

struct IRArgumentData {
    IRFunction* function;
    uint32_t index;
};

struct IRBasicBlockData {
    IRBasicBlock* block;
};

// Effects are attached to function references while semantic provenance is
// still available, then copied into each call. This prevents later native
// lowering from re-inferring privileged behavior from a printable link name.
enum IRCallEffect : uint8_t {
    IR_CALL_EFFECT_UNKNOWN = 0,
    IR_CALL_EFFECT_HTTP_REQUEST_FRAME_READ,
    IR_CALL_EFFECT_HTTP_RESPONSE_TERMINAL,
    IR_CALL_EFFECT_STRING_CONCAT,
};

struct IRValue {
    IRValueKind kind;
    IRType* type;
    uint32_t id;            // unique identifier for SSA values
    char* name;             // optional name for debugging
    IRCallEffect function_effect;  // Semantic effect for IR_VALUE_FUNCTION only.
    VJFunctionEffectMask function_effects; // Explicit function-effect metadata.

    union {
        // For constants
        IRConstantData constant;

        // For registers/SSA values
        IRRegisterData reg;

        // For function arguments
        IRArgumentData arg;

        // For basic blocks
        IRBasicBlockData bb;
    };
};

// ============================================================================
// IR Instruction
// ============================================================================

struct IRPhiData {
    IRValue** values;
    IRBasicBlock** blocks;
    size_t incoming_count;
};

struct IRCallData {
    IRValue* function;
    IRValue** args;
    size_t arg_count;
    IRCallEffect effect;
};

struct IRInterfaceCallData {
    IRValue* interface_id;
    IRValue* receiver;
    IRValue* method_index;
    IRValue** args;
    size_t arg_count;
    bool result_is_dynamic_abi;
};

struct IRInterfaceWrapData {
    IRValue* interface_id;
    IRValue* concrete;
    IRValue** methods;
    size_t method_count;
};

struct IRBranchData {
    IRValue* condition;
    IRBasicBlock* true_block;
    IRBasicBlock* false_block;
};

struct IRDebugLocationData {
    const char* file;
    uint32_t line;
    uint32_t column;
};

struct IRInstruction {
    IROpcode opcode;
    IRType* type;           // result type
    IRValue* result;        // destination (can be NULL for void instructions)
    // Native-only fixed storage uses the IR array shape as real stack storage
    // instead of the ordinary opaque VJ array-handle representation.
    bool native_fixed_storage;
    // Native-only managed-boundary batching accumulates typed struct fields in
    // a native slot array and publishes them with one runtime call.
    bool native_bulk_struct_storage;
    bool native_bulk_struct_terminal;
    // Native-only deferred publication keeps a bulk struct in typed slots until
    // its first verified dynamic boundary (currently typed array push).
    bool native_bulk_struct_deferred;
    bool native_bulk_struct_push;
    // Native-only database lowering elides an otherwise escaping two-integer
    // parameter array when the queryParams call can consume the pair ABI
    // directly. The marker is set on the call, its array construction, and its
    // fixed-index stores by the LLVM backend prepass.
    bool native_db_params_i64_pair;
    // Native-only database lowering elides an otherwise escaping one-integer
    // parameter array when the queryParams call can consume the single-value
    // ABI directly. The marker is set on the call, its array construction, and
    // its fixed-index store by the LLVM backend prepass.
    bool native_db_params_i64_single;
    // Native-only database lowering elides an otherwise escaping one-string
    // parameter array when the queryParams call can consume the single-value
    // string ABI directly. The marker is set on the call, its array
    // construction, and its fixed-index store by the LLVM backend prepass.
    bool native_db_params_string_single;
    // Native-only array construction fusion replaces an empty array followed
    // by its first proven reserve with one zero-length allocation at the final
    // requested capacity. The source value is retained for LLVM lowering.
    bool native_array_reserve_elided;
    IRValue* native_array_capacity_source;
    bool native_array_capacity_load_elided;
    // Native-only typed database row arrays keep generic element slots lazy
    // until a general dynamic-array operation requires them.
    bool native_typed_db_array_storage;
    // Native-only database row lowering elides a typed row producer when the
    // only consumer is the proven direct typed-row array ABI.
    bool native_db_typed_row_source_elided;
    // VM bytecode database-row lowering elides a proven single-consumer row
    // helper and replaces the caller-side push with BC_A_PUSH_DB_ROW.
    bool bytecode_db_typed_row_source_elided;
    // Native-only JSON lowering elides an integer-to-string conversion when
    // its sole consumer is a static JSON string field setter.
    bool native_json_int_string_source_elided;
    // Native-only JSON response lowering elides a statically proven object
    // builder and publishes its borrowed fields directly to the response
    // writer. The field kind is the NativeJsonResponseField ABI value.
    bool native_json_response_object_elided;
    bool native_json_response_field_elided;
    bool native_json_response_send_elided;
    // Native-only response lowering folds setApiTransportHeaders into the
    // terminal JSON field send when the returned Response has no other use.
    bool native_json_response_api_headers_elided;
    // Native-only response lowering folds a proven setStatus response chain
    // into the terminal JSON field send. The source/value remain explicit so
    // the emitter can publish the status without materializing Response.
    bool native_json_response_status_elided;
    IRValue* native_json_response_status_source;
    IRValue* native_json_response_status_value;
    uint8_t native_json_response_field_kind;
    // Optional second SSA result. Iterator next produces a boolean result and
    // the current element; keeping both explicit avoids VM-stack-only values
    // in native lowering.
    IRValue* secondary_result;

    // Operands (three-address code for most ops; IR_CLOSURE may capture many
    // values and grows onto a heap buffer via ir_inst_add_operand).
    IRValue* operands_inline[4];
    IRValue** operands;  // points at operands_inline or a heap buffer
    size_t operand_count;
    size_t operand_capacity;

    // For PHI nodes
    IRPhiData phi;

    // For function calls
    IRCallData call;

    // For interface calls. Interface identity, receiver, and method index are
    // explicit so lowering cannot reinterpret a normal call payload or guess
    // the interface contract at runtime.
    IRInterfaceCallData interface_call;

    IRInterfaceWrapData interface_wrap;

    // For branches
    IRBranchData branch;

    // Debug info
    IRDebugLocationData debug_loc;

    // Linked list
    IRInstruction* next;
    IRInstruction* prev;
    IRBasicBlock* parent;
};

// ============================================================================
// IR Basic Block
// ============================================================================

struct IRBasicBlock {
    uint32_t id;
    char* name;

    // Instructions
    IRInstruction* first_inst;
    IRInstruction* last_inst;
    size_t inst_count;

    // Control flow
    IRBasicBlock** predecessors;
    size_t pred_count;
    IRBasicBlock** successors;
    size_t succ_count;

    // Dominance info (for SSA)
    IRBasicBlock* idom;             // immediate dominator
    IRBasicBlock** dom_children;    // dominated blocks
    size_t dom_children_count;

    // Linked list
    IRBasicBlock* next;
    IRBasicBlock* prev;
    IRFunction* parent;
};

// ============================================================================
// Exception Handling Structures
// ============================================================================

/**
 * Exception handler entry in exception table.
 * Maps a try region to its catch handlers and finally block.
 */
struct IRExceptionHandler {
    IRBasicBlock* try_begin;        // start of try region
    IRBasicBlock* try_end;          // end of try region
    IRBasicBlock** catch_blocks;    // catch handler blocks
    IRType** catch_types;           // types caught by each handler (NULL = catch all)
    size_t catch_count;             // number of catch handlers
    IRBasicBlock** catch_body_blocks; // native lowering association for catch bodies
    size_t catch_body_count;
    IRBasicBlock* finally_block;    // finally block (NULL if none)
    uint32_t nesting_depth;         // nesting depth (for nested try blocks)
};

/**
 * Exception table for a function.
 * Contains all exception handlers in the function.
 */
struct IRExceptionTable {
    IRExceptionHandler** handlers;
    size_t handler_count;
    size_t capacity;
};

// ============================================================================
// IR Function
// ============================================================================

struct IRFunction {
    char* name;
    IRType* type;

    // Parameters
    IRValue** params;
    size_t param_count;
    size_t param_capacity;
    // Per-parameter native ABI classification.  A true entry means the
    // parameter is passed as the compiler-owned inline fixed aggregate rather
    // than as the ordinary managed i64 handle.
    bool* native_fixed_struct_params;
    struct IRDefaultValue* default_values;
    size_t default_value_count;

    // Basic blocks
    IRBasicBlock* entry_block;
    IRBasicBlock* first_block;
    IRBasicBlock* last_block;
    size_t block_count;

    // Local values
    IRValue** locals;
    size_t local_count;

    // Exception handling
    IRExceptionTable* exception_table;

    // Metadata
    bool is_declaration;    // true if forward declaration
    bool is_external;       // true if external function
    uint32_t compiler_host_identity; // Checked compiler capability, never a printed name
    bool is_closure;        // true if lambda/closure that captures variables
    bool is_exported;       // true if exported via `export func`
    bool is_async;          // true if the source declaration was async
    bool is_async_wrapper;  // true if lowered wrapper only schedules an async body
    bool has_async_calls;   // true if the body crosses an async call boundary
    // True only when this function or a statically known callee contains an
    // actual await boundary. Async identity alone is not a suspension point.
    bool has_await_points;
    // True only for the first native stackless lowering slice: one linear
    // await region with no unsupported activation state crossing it.
    bool native_stackless_candidate;
    // Signature metadata is published while the body remains deferred.
    bool has_lazy_body;
    // Native lowering proved that every non-void struct return is published by
    // a bulk constructor, so callers must not add a second aggregate root.
    bool native_returns_bulk_struct;
    const void* metadata_declaration; // AST function declaration for full metadata
    size_t capture_count;   // Number of captured variables
    char** capture_names;   // Names of captured variables (for lookup during IR generation)
    IRType** capture_types; // Types of captured variables
    bool* capture_mutable;  // Shared lexical binding rather than an immutable value
    size_t capture_metadata_count; // Owned table length, independent of capture lowering
    // Source-level capture metadata retained even when native lowering converts
    // captures into explicit parameters or closure cells.
    size_t introspection_capture_count;

    // Linked list
    IRFunction* next;
    IRModule* parent;
};

// Async callable signatures return Task<T>; body Return settles T. This
// derived edge shares canonical type ownership instead of duplicating it.
inline IRType* ir_function_completion_type(const IRFunction* function) {
    if (!function || !function->type || function->type->kind != IR_TYPE_FUNCTION)
        return nullptr;
    IRType* result = function->type->function.return_type;
    if (function->is_async && result && result->kind == IR_TYPE_TASK)
        return result->task_result;
    return result;
}

enum IRDefaultValueKind {
    IR_DEFAULT_NONE = 0,
    IR_DEFAULT_NULL,
    IR_DEFAULT_BOOL,
    IR_DEFAULT_INT,
    IR_DEFAULT_FLOAT,
    IR_DEFAULT_STRING,
    IR_DEFAULT_UNSUPPORTED,
};

struct IRDefaultValue {
    IRDefaultValueKind kind;
    int64_t integer;
    double floating;
    char* string;
    uint32_t source_line;
    uint32_t source_column;
    uint32_t source_offset;
};

// ============================================================================
// IR Module (Compilation Unit)
// ============================================================================

// Compiler-owned nominal anchors for checked host signature nodes. Their type
// graphs are owned by the containing module, independently of source lifetimes.
struct IRCompilerHostNominal {
    uint32_t type_identity;
    IRType* type;
};

struct IRModule {
    char* name;
    size_t ref_count;
    IRFunction* compiler_entry_function; // Checked initialization and source entry owner.
    const void* metadata_declaration; // AST program for full metadata

    // Functions
    IRFunction* first_function;
    IRFunction* last_function;
    size_t function_count;

    // Global variables
    IRValue** globals;
    size_t global_count;

    // String constants
    IRValue** strings;
    size_t string_count;

    // Type definitions
    IRType** types;
    size_t type_count;

    IRCompilerHostNominal* compiler_host_nominals;
    size_t compiler_host_nominal_count;

    IRReflectionExport* reflection_exports;
    size_t reflection_export_count;

    // Next available IDs
    uint32_t next_value_id;
    uint32_t next_block_id;

    // Owned only when an explicit native Workflow entry was selected. It is
    // consumed by the LLVM backend, never interpreted as ordinary IR.
    VjWorkflowIr* workflow_entry;

    // Instructions detached by optimization passes remain module-owned until
    // destruction so their temporary values cannot become unreachable leaks.
    IRInstruction** detached_instructions;
    size_t detached_instruction_count;
    size_t detached_instruction_capacity;
    IRValue** owned_values;
    size_t owned_value_count;
    size_t owned_value_capacity;
};

// ============================================================================
// IR API - Construction
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

// Module
IRModule* ir_module_create(const char* name);
void ir_module_retain(IRModule* module);
void ir_module_destroy(IRModule* module);
void ir_module_register_detached_instruction(IRModule* module, IRInstruction* inst);
void ir_module_register_owned_value(IRModule* module, IRValue* value);
bool ir_module_set_workflow_entry(IRModule* module, VjWorkflowIr* workflow);
const VjWorkflowIr* ir_module_workflow_entry(const IRModule* module);

// Function
IRFunction* ir_function_create(IRModule* module, const char* name, IRType* type);
void ir_function_add_param(IRFunction* func, IRValue* param);
// Replaces the parameter array and transfers ownership of `params` on success.
// Per-parameter ABI metadata follows surviving parameter values and new
// parameters receive the default managed-value ABI classification.
bool ir_function_replace_params(IRFunction* func, IRValue** params, size_t param_count);

// Basic Block
IRBasicBlock* ir_block_create(IRFunction* func, const char* name);
void ir_block_add_successor(IRBasicBlock* block, IRBasicBlock* succ);

// Instruction creation
IRInstruction* ir_inst_create(IROpcode opcode, IRType* type);
void ir_block_append_inst(IRBasicBlock* block, IRInstruction* inst);
void ir_block_prepend_inst(IRBasicBlock* block, IRInstruction* inst);
void ir_inst_add_operand(IRInstruction* inst, IRValue* operand);

/**
 * Set the source location applied to subsequently appended IR instructions
 * when they do not already carry debug_loc.line. Used by the AST→IR builder
 * so bytecode line tables can resolve debugger breakpoints.
 */
void ir_set_current_debug_loc(const char* file, uint32_t line, uint32_t column);

// Value creation
IRValue* ir_value_create_register(IRType* type, const char* name);
IRValue* ir_value_create_const_int(int64_t value, IRTypeKind type);
IRValue* ir_value_create_const_float(double value, IRTypeKind type);
IRValue* ir_value_create_const_string(const char* str);
IRValue* ir_value_create_const_string_n(const char* str, size_t len);
IRValue* ir_value_create_const_ptr(void* ptr);
IRValue* ir_value_create_undef(IRType* type);

// Type creation
IRType* ir_type_create_primitive(IRTypeKind kind);
IRType* ir_type_create_pointer(IRType* pointee);
IRType* ir_type_create_array(IRType* element, size_t length);
IRType* ir_type_create_function(IRType* return_type, IRType** params, size_t param_count);
IRType* ir_type_create_function_ex(IRType* return_type, IRType** params, size_t param_count,
                                   bool is_variadic);

// ============================================================================
// IR API - Analysis
// ============================================================================

bool ir_is_terminator(IRInstruction* inst);
bool ir_is_branch(IRInstruction* inst);
bool ir_has_side_effects(IRInstruction* inst);
size_t ir_get_operand_count(IRInstruction* inst);

// ============================================================================
// IR API - Exception Handling
// ============================================================================

IRExceptionTable* ir_exception_table_create(void);
void ir_exception_table_destroy(IRExceptionTable* table);
IRExceptionHandler* ir_exception_handler_create(IRBasicBlock* try_begin, IRBasicBlock* try_end);
void ir_exception_handler_add_catch(IRExceptionHandler* handler, IRBasicBlock* catch_block, IRType* catch_type);
void ir_exception_handler_add_catch_body(IRExceptionHandler* handler, IRBasicBlock* catch_body);
void ir_exception_handler_set_finally(IRExceptionHandler* handler, IRBasicBlock* finally_block);
void ir_exception_table_add_handler(IRExceptionTable* table, IRExceptionHandler* handler);

// ============================================================================
// IR API - Utilities
// ============================================================================

const char* ir_opcode_to_string(IROpcode opcode);
void ir_print_module(IRModule* module);
void ir_print_function(IRFunction* func);
void ir_print_block(IRBasicBlock* block);
void ir_print_instruction(IRInstruction* inst);

#ifdef __cplusplus
}
#endif

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#endif // VJ_IR_H
