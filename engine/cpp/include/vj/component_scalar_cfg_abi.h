#ifndef VJ_COMPONENT_SCALAR_CFG_ABI_H
#define VJ_COMPONENT_SCALAR_CFG_ABI_H

#include "vj/native_abi.h"

#include <stdint.h>

/*
 * Stable data-only protocol for the component execution owner.  This header
 * deliberately contains no compiler, JIT, native-context, or backend entry
 * points.  Those APIs belong to retired/optional execution owners and must
 * not leak into the maintained component graph.
 */

enum {
    VJ_CPP_SCALAR_BOOL = 0,
    VJ_CPP_SCALAR_INT = 1,
    VJ_CPP_SCALAR_FUNCTION = 2,
    VJ_CPP_SCALAR_STRING = 3,
    VJ_CPP_SCALAR_VOID = 4,
    VJ_CPP_SCALAR_FLOAT = 5,
    VJ_CPP_SCALAR_HANDLE = 6,
    VJ_CPP_SCALAR_TASK = 7,
    VJ_CPP_SCALAR_NULLABLE_HANDLE = 8,

    VJ_CPP_OPCODE_BOOL_CONSTANT = 0,
    VJ_CPP_OPCODE_INT_CONSTANT = 1,
    VJ_CPP_OPCODE_ADD_INT = 2,
    VJ_CPP_OPCODE_SUBTRACT_INT = 3,
    VJ_CPP_OPCODE_MULTIPLY_INT = 4,
    VJ_CPP_OPCODE_NEGATE_INT = 5,
    VJ_CPP_OPCODE_LESS_THAN_INT = 6,
    VJ_CPP_OPCODE_EQUAL_INT = 7,
    VJ_CPP_OPCODE_PHI = 8,
    VJ_CPP_OPCODE_LOAD_LOCAL = 9,
    VJ_CPP_OPCODE_STORE_LOCAL = 10,
    VJ_CPP_OPCODE_FUNCTION_ID = 11,
    VJ_CPP_OPCODE_CALL_DIRECT = 12,
    VJ_CPP_OPCODE_CALL_HOST = 13,
    VJ_CPP_OPCODE_HOST_FUNCTION_ID = 14,
    VJ_CPP_OPCODE_STRING_CONSTANT = 15,
    VJ_CPP_OPCODE_LOAD_GLOBAL = 16,
    VJ_CPP_OPCODE_STORE_GLOBAL = 17,
    VJ_CPP_OPCODE_RESUME_VALUE = 18,
    VJ_CPP_OPCODE_CALL_INDIRECT = 19,
    VJ_CPP_OPCODE_MAKE_CLOSURE = 20,
    VJ_CPP_OPCODE_NOT_BOOL = 21,
    VJ_CPP_OPCODE_EQUAL_BOOL = 22,
    VJ_CPP_OPCODE_RECORD_PRIMITIVE = 23,
    VJ_CPP_OPCODE_ARRAY_PRIMITIVE = 24,
    VJ_CPP_OPCODE_FLOAT_CONSTANT = 25,
    VJ_CPP_OPCODE_ADD_FLOAT = 26,
    VJ_CPP_OPCODE_SUBTRACT_FLOAT = 27,
    VJ_CPP_OPCODE_MULTIPLY_FLOAT = 28,
    VJ_CPP_OPCODE_DIVIDE_FLOAT = 29,
    VJ_CPP_OPCODE_NEGATE_FLOAT = 30,
    VJ_CPP_OPCODE_LESS_THAN_FLOAT = 31,
    VJ_CPP_OPCODE_EQUAL_FLOAT = 32,
    VJ_CPP_OPCODE_INT_TO_FLOAT = 33,
    // Authenticated checked cleanup registration.  The instruction carries
    // the sealed cleanup-site identity in `reserved`, the cleanup entry block
    // in `immediate`, and the lexical registration block in `reserved2`.
    VJ_CPP_OPCODE_REGISTER_CLEANUP = 34,
    VJ_CPP_OPCODE_TASK_CLOSE = 35,
    VJ_CPP_OPCODE_CATCH_VALUE = 36,
    VJ_CPP_OPCODE_RUN_CLEANUP = 37,
    VJ_CPP_OPCODE_REGISTER_SCOPE_CLEANUP = 38,
    VJ_CPP_OPCODE_TASK_IS_READY = 39,
    VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK = 40,
    VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT = 41,
    VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK = 42,

    VJ_CPP_CAPTURE_VALUE = 0,
    VJ_CPP_CAPTURE_SHARED_CELL = 1,
    VJ_CPP_LAZY_FUNCTION_ENTRY = UINT32_MAX,

    VJ_CPP_TERMINATOR_BRANCH = 0,
    VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH = 1,
    VJ_CPP_TERMINATOR_RETURN = 2,
    VJ_CPP_TERMINATOR_SUSPEND = 3,
    VJ_CPP_TERMINATOR_FAILURE = 4,
    VJ_CPP_TERMINATOR_TRY = 5,
    VJ_CPP_TERMINATOR_CATCH_MATCH = 6,
    VJ_CPP_TERMINATOR_RETHROW = 7,
    VJ_CPP_TERMINATOR_RETURN_FROM_CLEANUP = 8,
};

#ifdef __cplusplus
namespace vj::engine::cpp {
inline constexpr bool registers_checked_cleanup(uint32_t opcode) noexcept {
    return opcode == VJ_CPP_OPCODE_REGISTER_CLEANUP || opcode == VJ_CPP_OPCODE_REGISTER_SCOPE_CLEANUP;
}
}
#endif

enum {
    VJ_CPP_STATUS_OK = 0,
    VJ_CPP_STATUS_FAILED = 1,
    VJ_CPP_STATUS_PENDING = 2,
    VJ_CPP_STATUS_FALLBACK = 3,
};

typedef struct VjCppScalarCfgParameter {
    uint32_t value;
    uint32_t scalar_type;
    uint32_t local_slot;
} VjCppScalarCfgParameter;

typedef struct VjCppScalarCfgPhiInput {
    uint32_t predecessor;
    uint32_t value;
} VjCppScalarCfgPhiInput;

typedef struct VjCppScalarCfgCleanupRegion {
    uint32_t site_identity;
    uint32_t body_block;
    uint32_t parent_block;
} VjCppScalarCfgCleanupRegion;

typedef struct VjCppScalarCfgCallArgument {
    uint32_t value;
} VjCppScalarCfgCallArgument;

typedef struct VjCppScalarCfgInstruction {
    uint32_t opcode;
    uint32_t result;
    uint32_t result_type;
    uint32_t left;
    uint32_t right;
    uint32_t local_slot;
    uint32_t reserved;
    int64_t immediate;
    uint32_t first_phi_input;
    uint32_t phi_input_count;
    uint32_t target_function;
    uint32_t host_module_index;
    uint32_t host_function_ordinal;
    uint32_t host_result_type_index;
    uint32_t source_module_index;
    uint32_t source_start;
    uint32_t source_end;
    uint32_t first_call_argument;
    uint32_t call_argument_count;
    uint32_t reserved2;
} VjCppScalarCfgInstruction;

typedef struct VjCppScalarCfgTerminator {
    uint32_t kind;
    uint32_t value;
    uint32_t first_block;
    uint32_t second_block; // Suspend resume lane: 0 = PromiseMicrotask, 1 = external completion CurrentStack.
    uint32_t result_type;
    uint32_t result_type_index;
} VjCppScalarCfgTerminator;

typedef struct VjCppScalarCfgBlock {
    uint32_t id;
    uint32_t first_instruction;
    uint32_t instruction_count;
    VjCppScalarCfgTerminator terminator;
    uint32_t exception_handler; // One-based checked block identity, or zero.
} VjCppScalarCfgBlock;

typedef struct VjCppScalarCfgFunctionView {
    uint32_t value_count;
    uint32_t local_count;
    uint32_t entry_block;
    uint32_t result_type;
    uint32_t asynchronous;
    const VjCppScalarCfgParameter* parameters;
    uint32_t parameter_count;
    const VjCppScalarCfgBlock* blocks;
    uint32_t block_count;
    const VjCppScalarCfgInstruction* instructions;
    uint32_t instruction_count;
    const VjCppScalarCfgPhiInput* phi_inputs;
    uint32_t phi_input_count;
    const VjCppScalarCfgCallArgument* call_arguments;
    uint32_t call_argument_count;
    const VjCppScalarCfgCleanupRegion* cleanup_regions;
    uint32_t cleanup_region_count;
} VjCppScalarCfgFunctionView;

typedef struct VjCppScalarCfgGlobal {
    uint32_t scalar_type;
    uint32_t initialized;
    VjValue initial_value;
} VjCppScalarCfgGlobal;

typedef struct VjCppScalarCfgProgramView {
    uint32_t entry_function;
    const VjCppScalarCfgFunctionView* functions;
    uint32_t function_count;
    const uint32_t* initializer_functions;
    uint32_t initializer_count;
    const VjCppScalarCfgGlobal* globals;
    uint32_t global_count;
} VjCppScalarCfgProgramView;

typedef struct VjCppScalarCfgCapture {
    uint32_t source_local_slot;
    uint32_t target_local_slot;
    uint32_t scalar_type;
    uint32_t mode;
} VjCppScalarCfgCapture;

typedef struct VjCppScalarCfgProgramViewV2 {
    uint32_t abi_version;
    uint32_t struct_size;
    VjCppScalarCfgProgramView base;
    const VjCppScalarCfgCapture* captures;
    uint32_t capture_count;
} VjCppScalarCfgProgramViewV2;

#endif
