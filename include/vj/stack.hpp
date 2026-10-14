/**
 * @file stack.h
 * @brief VJ Language VM Call Stack
 *
 * This module implements the call stack for the VJ virtual machine.
 * It manages:
 * - Value stack for operands and temporaries
 * - Call frames for function invocations
 * - Local variables per call frame
 */

#ifndef VJ_STACK_HPP
#define VJ_STACK_HPP

#include "vj/value.hpp"
#include "vj/callframe.hpp"
#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Stack Configuration
// ============================================================================

/** Maximum stack depth (in values) */
#define VJ_STACK_MAX        (64ULL * 1024ULL)

/** Maximum call frames (recursion depth) */
#define VJ_FRAMES_MAX       1024

/** Initial stack size */
#define VJ_STACK_INITIAL    256

/** Initial frame capacity */
#define VJ_FRAMES_INITIAL   64

// ============================================================================
// Value Stack
// ============================================================================

/**
 * The value stack holds operands and intermediate values.
 *
 * Operations push and pop values from the top.
 * Each call frame has a "window" into this stack for its locals.
 */
struct VjValueStack {
    VjValue* values;          // Stack array
    VjValue* top;             // Pointer to next free slot
    size_t capacity;          // Allocated capacity
};

struct VjBaselineFrame;

// ============================================================================
// Combined Stack State
// ============================================================================

/**
 * Complete stack state for the VM.
 * Note: VjCallFrame and VjCallStack are defined in callframe.h
 */
struct VjStack {
    VjValueStack value_stack; // Operand/value stack
    VjCallStack call_stack;   // Call frame stack
    VjUpvalue* open_upvalues; // Linked list of open upvalues
    VjBaselineFrame** active_baseline_frame;
};

// ============================================================================
// Stack Creation and Destruction
// ============================================================================

/**
 * Initialize a stack.
 * @param stack Stack to initialize
 * @return true on success, false on allocation failure
 */
bool vj_stack_init(VjStack* stack);

/**
 * Free stack resources.
 * @param stack Stack to destroy
 */
void vj_stack_destroy(VjStack* stack);

/**
 * Reset stack to initial state.
 * @param stack Stack to reset
 */
void vj_stack_reset(VjStack* stack);

// ============================================================================
// Value Stack Operations
// ============================================================================

/**
 * Push a value onto the stack.
 * @param stack The stack
 * @param value Value to push
 * @return true on success, false if stack overflow
 */
bool vj_stack_push(VjStack* stack, VjValue value);

/**
 * Pop a value from the stack.
 * @param stack The stack
 * @return Popped value, or null if stack underflow
 */
VjValue vj_stack_pop(VjStack* stack);

/**
 * Peek at a value on the stack without popping.
 * @param stack The stack
 * @param distance Distance from top (0 = top, 1 = second from top, etc.)
 * @return Value at position, or null if out of bounds
 */
VjValue vj_stack_peek(VjStack* stack, size_t distance);

/**
 * Get the current stack depth (number of values).
 * @param stack The stack
 * @return Number of values on stack
 */
static inline size_t vj_stack_depth(VjStack* stack) {
    return stack->value_stack.top - stack->value_stack.values;
}

/**
 * Check if stack is empty.
 * @param stack The stack
 * @return true if empty
 */
static inline bool vj_stack_is_empty(VjStack* stack) {
    return stack->value_stack.top == stack->value_stack.values;
}

/**
 * Set a value at a specific slot (for local variables).
 * @param stack The stack
 * @param slot Slot index from current frame base
 * @param value Value to set
 */
void vj_stack_set_slot(VjStack* stack, size_t slot, VjValue value);

/**
 * Get a value from a specific slot.
 * @param stack The stack
 * @param slot Slot index from current frame base
 * @return Value at slot
 */
VjValue vj_stack_get_slot(VjStack* stack, size_t slot);

/**
 * Pop multiple values from the stack.
 * @param stack The stack
 * @param count Number of values to pop
 */
void vj_stack_pop_n(VjStack* stack, size_t count);

// ============================================================================
// Call Frame Operations
// ============================================================================

/**
 * Push a new call frame.
 * @param stack The stack
 * @param closure Closure to call
 * @param arg_count Number of arguments already on stack
 * @return true on success, false if frame overflow
 */
bool vj_stack_push_frame(VjStack* stack, VjClosure* closure, int arg_count);

/**
 * Pop the current call frame.
 * @param stack The stack
 * @return The popped frame, or NULL if no frames
 */
VjCallFrame* vj_stack_pop_frame(VjStack* stack);

/**
 * Get the current call frame.
 * @param stack The stack
 * @return Current frame, or NULL if no frames
 */
static inline VjCallFrame* vj_stack_current_frame(VjStack* stack) {
    if (stack->call_stack.frame_count == 0) return NULL;
    return &stack->call_stack.frames[stack->call_stack.frame_count - 1];
}

/**
 * Get the call frame depth.
 * @param stack The stack
 * @return Number of call frames
 */
static inline size_t vj_stack_frame_depth(VjStack* stack) {
    return stack->call_stack.frame_count;
}

// ============================================================================
// Upvalue Operations
// ============================================================================

/**
 * Capture a local variable as an upvalue.
 * @param stack The stack
 * @param local Pointer to local variable slot
 * @return The upvalue (reused if already captured)
 */
VjUpvalue* vj_stack_capture_upvalue(VjStack* stack, VjValue* local);

/**
 * Close all upvalues up to and including the given slot.
 * Called when a scope ends to move captured values to the heap.
 * @param stack The stack
 * @param last Last slot to close (inclusive)
 */
void vj_stack_close_upvalues(VjStack* stack, VjValue* last);

// ============================================================================
// Stack Trace
// ============================================================================

/**
 * Print a stack trace to stderr.
 * @param stack The stack
 */
void vj_stack_print_trace(VjStack* stack);

/**
 * Get stack trace as a string.
 * @param stack The stack
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @return Number of characters written
 */
size_t vj_stack_trace_to_string(VjStack* stack, char* buffer, size_t buffer_size);

// ============================================================================
// Debug/Statistics
// ============================================================================

/**
 * Stack statistics.
 */
struct VjStackStats {
    size_t max_value_depth;   // Maximum value stack depth reached
    size_t max_frame_depth;   // Maximum call depth reached
    size_t total_pushes;      // Total push operations
    size_t total_pops;        // Total pop operations
    size_t total_calls;       // Total function calls
};

/**
 * Get stack statistics.
 * @param stack The stack
 * @param stats Output statistics
 */
void vj_stack_get_stats(VjStack* stack, VjStackStats* stats);

/**
 * Print stack contents (for debugging).
 * @param stack The stack
 */
void vj_stack_print(VjStack* stack);

#endif /* VJ_STACK_H */
