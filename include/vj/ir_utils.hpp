/**
 * VJ Language IR Utilities
 *
 * This module provides utility functions for working with IR:
 * - IR Printer: Pretty-print IR in human-readable format
 * - IR Validator: Verify IR well-formedness
 * - IR Interpreter: Execute IR for testing
 * - IR Statistics: Collect metrics about IR
 * - IR Diff: Compare two IR modules
 * - IR Debug: Debugging and visualization tools
 */

#ifndef VJ_IR_UTILS_HPP
#define VJ_IR_UTILS_HPP

#include "vj/ir.hpp"
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// IR Printer
// ============================================================================

/**
 * Print options for IR output
 */
struct IRPrintOptions {
    bool show_types;            // Show types inline
    bool show_ids;              // Show value/block IDs
    bool show_debug_info;       // Show debug locations
    bool show_predecessors;     // Show block predecessors
    bool show_dominators;       // Show dominator info
    bool use_colors;            // ANSI color output
    int indent_size;            // Spaces per indent level
    FILE* output;               // Output stream (default: stdout)
};

/**
 * Get default print options
 */
IRPrintOptions ir_print_options_default(void);

/**
 * Print module to stream with options
 */
void ir_print_module_ex(const IRModule* module, const IRPrintOptions* opts);

/**
 * Print function to stream with options
 */
void ir_print_function_ex(const IRFunction* func, const IRPrintOptions* opts);

/**
 * Print basic block to stream with options
 */
void ir_print_block_ex(const IRBasicBlock* block, const IRPrintOptions* opts);

/**
 * Print instruction to stream with options
 */
void ir_print_instruction_ex(const IRInstruction* inst, const IRPrintOptions* opts);

/**
 * Print value to stream
 */
void ir_print_value(const IRValue* value, FILE* out);

/**
 * Print type to stream
 */
void ir_print_type(const IRType* type, FILE* out);

/**
 * Convert IR to string representation
 */
char* ir_module_to_string(const IRModule* module);
char* ir_function_to_string(const IRFunction* func);
char* ir_instruction_to_string(const IRInstruction* inst);

/**
 * Print module in DOT format for visualization
 */
void ir_print_module_dot(const IRModule* module, FILE* out);

/**
 * Print CFG in DOT format
 */
void ir_print_cfg_dot(const IRFunction* func, FILE* out);

// ============================================================================
// IR Validator
// ============================================================================

/**
 * Validation error types
 */
enum IRValidationError {
    IR_VALID_OK = 0,
    IR_VALID_NULL_PTR,
    IR_VALID_BAD_OPCODE,
    IR_VALID_TYPE_MISMATCH,
    IR_VALID_MISSING_OPERAND,
    IR_VALID_INVALID_OPERAND,
    IR_VALID_ORPHAN_INSTRUCTION,
    IR_VALID_ORPHAN_BLOCK,
    IR_VALID_MISSING_TERMINATOR,
    IR_VALID_INVALID_BRANCH,
    IR_VALID_INVALID_PHI,
    IR_VALID_USE_BEFORE_DEF,
    IR_VALID_UNREACHABLE_BLOCK,
    IR_VALID_DUPLICATE_NAME,
    IR_VALID_INVALID_CFG,
    IR_VALID_SSA_VIOLATION,
    IR_VALID_DOM_VIOLATION,
};

/**
 * Validation result entry
 */
struct IRValidationResult {
    IRValidationError error;
    const char* message;
    const IRInstruction* instruction;
    const IRBasicBlock* block;
    const IRFunction* function;
    uint32_t line;
};

/**
 * Validation context
 */
struct IRValidator {
    IRValidationResult* errors;
    size_t error_count;
    size_t error_capacity;
    bool has_errors;

    bool check_types;
    bool check_ssa;
    bool check_dominance;
    bool check_cfg;
    bool verbose;
};

/**
 * Create a validator
 */
IRValidator* ir_validator_create(void);

/**
 * Destroy a validator
 */
void ir_validator_destroy(IRValidator* validator);

/**
 * Validate an entire module
 */
bool ir_validate_module(IRValidator* validator, const IRModule* module);

/**
 * Validate a single function
 */
bool ir_validate_function(IRValidator* validator, const IRFunction* func);

/**
 * Validate a basic block
 */
bool ir_validate_block(IRValidator* validator, const IRBasicBlock* block);

/**
 * Validate an instruction
 */
bool ir_validate_instruction(IRValidator* validator, const IRInstruction* inst);

/**
 * Check if value is defined before use at given instruction
 */
bool ir_validate_def_before_use(const IRInstruction* use_inst, const IRValue* value);

/**
 * Verify SSA property for function
 */
bool ir_validate_ssa(IRValidator* validator, const IRFunction* func);

/**
 * Verify CFG connectivity
 */
bool ir_validate_cfg(IRValidator* validator, const IRFunction* func);

/**
 * Get error description
 */
const char* ir_validation_error_string(IRValidationError error);

/**
 * Print validation results
 */
void ir_validator_print_errors(const IRValidator* validator, FILE* out);

// ============================================================================
// IR Interpreter
// ============================================================================

/**
 * Runtime value kind
 */
enum IRRuntimeValueKind {
    IR_RT_VOID = 0,
    IR_RT_INT,
    IR_RT_FLOAT,
    IR_RT_PTR,
};

/**
 * Runtime value for interpreter
 */
struct IRRuntimeValue {
    IRRuntimeValueKind kind;
    union {
        int64_t i;
        double f;
        void* ptr;
    };
};

/**
 * Interpreter result
 */
enum IRInterpResult {
    IR_INTERP_OK = 0,
    IR_INTERP_HALTED,
    IR_INTERP_ERROR,
    IR_INTERP_STEPPED,
};

// Forward declarations
struct IRInterpreter;

/**
 * Native function callback type
 */
using IRNativeFunction = IRRuntimeValue(struct IRInterpreter* interp,
                                        const IRRuntimeValue* args,
                                        size_t argc);

/**
 * Interpreter state
 */
struct IRInterpreter {
    // Stack
    void* stack;
    size_t stack_size;
    size_t sp;                      // Stack pointer
    size_t fp;                      // Frame pointer

    // Registers (virtual)
    IRRuntimeValue* registers;
    size_t register_count;
    size_t register_capacity;

    // Native functions
    IRNativeFunction** native_functions;
    char** native_names;
    size_t native_count;
    size_t native_capacity;

    // Execution state
    IRBasicBlock* current_block;
    IRInstruction* current_inst;
    IRRuntimeValue return_value;

    // Counters
    size_t inst_count;

    // Flags
    bool running;
    bool halted;
};

/**
 * Create an interpreter
 */
IRInterpreter* ir_interpreter_create(size_t stack_size);

/**
 * Destroy an interpreter
 */
void ir_interpreter_destroy(IRInterpreter* interp);

/**
 * Reset interpreter state
 */
void ir_interpreter_reset(IRInterpreter* interp);

/**
 * Register a native function
 */
void ir_interpreter_register_native(IRInterpreter* interp,
                                    const char* name,
                                    IRNativeFunction* func);

/**
 * Call a function
 */
IRRuntimeValue ir_interpreter_call(IRInterpreter* interp,
                                   const IRFunction* func,
                                   const IRRuntimeValue* args,
                                   size_t arg_count);

/**
 * Execute a single instruction
 */
IRInterpResult ir_interpreter_step(IRInterpreter* interp);

/**
 * Run until completion or error
 */
IRInterpResult ir_interpreter_run(IRInterpreter* interp, size_t max_steps);

/**
 * Get register value
 */
IRRuntimeValue ir_interpreter_get_register(const IRInterpreter* interp, uint32_t id);

/**
 * Set register value
 */
void ir_interpreter_set_register(IRInterpreter* interp, uint32_t id, IRRuntimeValue value);

// ============================================================================
// IR Statistics
// ============================================================================

/**
 * Instruction statistics
 */
struct IRInstructionStats {
    size_t arithmetic_count;
    size_t bitwise_count;
    size_t comparison_count;
    size_t memory_count;
    size_t control_count;
    size_t call_count;
    size_t phi_count;
    size_t conversion_count;
    size_t other_count;
};

/**
 * Block statistics
 */
struct IRBlockStats {
    size_t total_instructions;
    double avg_instructions;
    double max_avg_inst_per_block;
};

/**
 * Function statistics
 */
struct IRFunctionStats {
    double avg_instructions;
    size_t max_instructions;
    size_t min_instructions;
    double avg_blocks;
    size_t max_blocks;
};

/**
 * CFG statistics
 */
struct IRCFGStats {
    size_t total_blocks;
    size_t total_edges;
    double avg_out_degree;
};

/**
 * Complete module statistics
 */
struct IRModuleStats {
    size_t function_count;
    size_t block_count;
    size_t instruction_count;
    size_t global_count;
    size_t string_count;

    IRInstructionStats inst_stats;
    IRBlockStats block_stats;
    IRFunctionStats function_stats;
    IRCFGStats cfg_stats;
};

/**
 * Collect statistics for a module
 */
IRModuleStats ir_stats_collect(const IRModule* module);

/**
 * Print statistics to stream
 */
void ir_stats_print(const IRModuleStats* stats, FILE* out);

// ============================================================================
// IR Diff
// ============================================================================

/**
 * Diff entry type
 */
enum IRDiffType {
    IR_DIFF_ADDED = 0,
    IR_DIFF_REMOVED,
    IR_DIFF_MODIFIED,
    IR_DIFF_MOVED,
};

/**
 * Diff entry
 */
struct IRDiffEntry {
    IRDiffType type;
    const char* function_name;
    const void* old_value;
    const void* new_value;
};

/**
 * Diff options
 */
struct IRDiffOptions {
    bool ignore_names;
    bool ignore_ids;
    bool ignore_debug;
};

/**
 * Diff result
 */
struct IRDiffResult {
    IRDiffEntry* entries;
    size_t count;
    size_t capacity;
    size_t added_count;
    size_t removed_count;
    size_t modified_count;
    size_t moved_count;
};

/**
 * Compare two modules
 */
IRDiffResult* ir_diff_modules(const IRModule* a, const IRModule* b,
                              const IRDiffOptions* opts);

/**
 * Destroy diff result
 */
void ir_diff_destroy(IRDiffResult* diff);

/**
 * Print diff
 */
void ir_diff_print(const IRDiffResult* diff, FILE* out, bool use_colors);

// ============================================================================
// IR Debug
// ============================================================================

/**
 * Debug event type
 */
enum IRDebugEvent {
    IR_DBG_STOPPED = 0,
    IR_DBG_BREAKPOINT,
    IR_DBG_STEPPED,
    IR_DBG_HALTED,
    IR_DBG_ERROR,
};

/**
 * Breakpoint
 */
struct IRBreakpoint {
    uint32_t id;
    char* function_name;
    uint32_t block_id;
    uint32_t inst_index;
    char* file;
    uint32_t line;
    bool enabled;
    uint32_t hit_count;
    char* condition;
};

/**
 * Debug session
 */
struct IRDebugSession {
    IRModule* module;
    IRInterpreter* interp;

    const IRFunction* current_function;
    IRBasicBlock* current_block;
    IRInstruction* current_inst;

    IRBreakpoint* breakpoints;
    size_t breakpoint_count;
    size_t breakpoint_capacity;
    uint32_t next_breakpoint_id;

    size_t step_count;
    bool is_running;
};

/**
 * Create debug session
 */
IRDebugSession* ir_debug_create(IRModule* module);

/**
 * Destroy debug session
 */
void ir_debug_destroy(IRDebugSession* session);

/**
 * Set a breakpoint
 */
uint32_t ir_debug_set_breakpoint(IRDebugSession* session, const char* func_name,
                                  uint32_t block_id, uint32_t inst_index);

/**
 * Remove a breakpoint
 */
bool ir_debug_remove_breakpoint(IRDebugSession* session, uint32_t bp_id);

/**
 * Enable/disable breakpoint
 */
void ir_debug_enable_breakpoint(IRDebugSession* session, uint32_t bp_id, bool enable);

/**
 * Start debugging a function
 */
void ir_debug_start(IRDebugSession* session, const IRFunction* func);

/**
 * Step one instruction
 */
IRDebugEvent ir_debug_step(IRDebugSession* session);

/**
 * Continue until breakpoint or end
 */
IRDebugEvent ir_debug_continue(IRDebugSession* session);

/**
 * Step over (execute call as single step)
 */
IRDebugEvent ir_debug_step_over(IRDebugSession* session);

/**
 * Step out (run until return)
 */
IRDebugEvent ir_debug_step_out(IRDebugSession* session);

/**
 * Stop debugging
 */
void ir_debug_stop(IRDebugSession* session);

/**
 * Get value by name
 */
IRRuntimeValue ir_debug_get_value(const IRDebugSession* session, const char* name);

/**
 * Print stack trace
 */
void ir_debug_print_stack_trace(const IRDebugSession* session, FILE* out);

/**
 * Print registers
 */
void ir_debug_print_registers(const IRDebugSession* session, FILE* out);

/**
 * Print current instruction
 */
void ir_debug_print_current(const IRDebugSession* session, FILE* out);

// ============================================================================
// Convenience Macros
// ============================================================================

#define IR_DUMP(module) do { \
    IRPrintOptions _opts = ir_print_options_default(); \
    ir_print_module_ex((module), &_opts); \
} while(0)

#define IR_VALIDATE(module) do { \
    IRValidator* _v = ir_validator_create(); \
    if (!ir_validate_module(_v, (module))) { \
        ir_validator_print_errors(_v, stderr); \
    } \
    ir_validator_destroy(_v); \
} while(0)

#endif // VJ_IR_UTILS_H
