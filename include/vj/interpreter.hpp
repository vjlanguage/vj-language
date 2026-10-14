/**
 * @file interpreter.h
 * @brief VJ Language Bytecode Interpreter
 * 
 * Stack-based bytecode interpreter for the VJ Language.
 * Features:
 * - Direct threading dispatch
 * - NaN-boxed values
 * - Closure support with upvalues
 * - Native function calls
 */

#ifndef VJ_INTERPRETER_HPP
#define VJ_INTERPRETER_HPP

#include "vj/vm.hpp"
#include "vj/value.hpp"
#include "vj/stack.hpp"
#include "vj/bytecode.hpp"

// ============================================================================
// Interpreter Configuration
// ============================================================================

/**
 * @brief Interpreter execution options
 */
struct VjInterpreterOptions {
    bool single_step;       // Single instruction execution
    bool trace_execution;   // Print each instruction
    bool trace_stack;       // Print stack after each instruction
    bool check_overflow;    // Check for stack overflow
    size_t max_iterations;  // Max iterations (0 = unlimited)
};

/**
 * @brief Get default interpreter options
 */
VjInterpreterOptions vj_interpreter_default_options(void);

// ============================================================================
// Main Interpretation Functions
// ============================================================================

/**
 * @brief Execute bytecode module
 * @param vm The virtual machine
 * @return Execution result
 */
VjResult vj_interpret(VjVM* vm);

/**
 * @brief Execute with custom options
 * @param vm The virtual machine
 * @param options Execution options
 * @return Execution result
 */
VjResult vj_interpret_with_options(VjVM* vm, VjInterpreterOptions* options);

/**
 * @brief Execute single instruction
 * @param vm The virtual machine
 * @return Execution result (OK continues, other stops)
 */
VjResult vj_interpret_step(VjVM* vm);

/**
 * @brief Execute from specific function
 * @param vm The virtual machine
 * @param function Function to execute
 * @return Execution result
 */
VjResult vj_interpret_function(VjVM* vm, VjFunction* function);

// ============================================================================
// Bytecode Reading Helpers
// ============================================================================

/**
 * @brief Read unsigned byte from instruction stream
 */
static inline uint8_t read_byte(VjVM* vm) {
    return *vm->ip++;
}

/**
 * @brief Read unsigned 16-bit value (big-endian)
 */
static inline uint16_t read_short(VjVM* vm) {
    vm->ip += 2;
    return (uint16_t)((vm->ip[-2] << 8) | vm->ip[-1]);
}

/**
 * @brief Read unsigned 32-bit value (big-endian)
 */
static inline uint32_t read_uint32(VjVM* vm) {
    vm->ip += 4;
    return ((uint32_t)vm->ip[-4] << 24) |
           ((uint32_t)vm->ip[-3] << 16) |
           ((uint32_t)vm->ip[-2] << 8) |
           ((uint32_t)vm->ip[-1]);
}

/**
 * @brief Read constant from module's constant pool
 */
VjValue read_constant(VjVM* vm, uint8_t index);

/**
 * @brief Read wide constant (16-bit index)
 */
VjValue read_constant_long(VjVM* vm, uint16_t index);

// ============================================================================
// Instruction Tracing
// ============================================================================

/**
 * @brief Trace a single instruction
 */
void vj_trace_instruction(VjVM* vm);

/**
 * @brief Get opcode mnemonic
 */
const char* vj_opcode_name(BCOpcode opcode);

#endif // VJ_INTERPRETER_H
