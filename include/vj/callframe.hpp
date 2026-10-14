/**
 * @file callframe.h
 * @brief Function call frame management
 * 
 * Provides call frame structures and management for function
 * calls, closures, and upvalue handling in the VJ VM.
 */

#ifndef VJ_CALLFRAME_HPP
#define VJ_CALLFRAME_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// Note: VjUpvalue is defined in value.h

// ============================================================================
// Call Frame
// ============================================================================

/**
 * Call frame flags.
 */
enum VjFrameFlags {
    VJ_FRAME_NONE          = 0,
    VJ_FRAME_NATIVE        = 1 << 0,  /**< Native function call */
    VJ_FRAME_TAIL_CALL     = 1 << 1,  /**< Can be tail call optimized */
    VJ_FRAME_GENERATOR     = 1 << 2,  /**< Generator frame */
    VJ_FRAME_COROUTINE     = 1 << 3,  /**< Coroutine frame */
    VJ_FRAME_ERROR_HANDLER = 1 << 4,  /**< Has error handler */
};

/**
 * Call frame structure.
 * Represents a single function invocation on the call stack.
 */
struct VjCallFrame {
    VjClosure* closure;            /**< Closure being executed */
    uint8_t* ip;                   /**< Instruction pointer */
    VjValue* slots;                /**< First slot for this frame */
    VjValue* return_slot;          /**< Stack position receiving the return value */
    // A return value may cross a compiled/native boundary before the caller
    // consumes it. Keep an explicit frame-owned root instead of relying only
    // on the physical return_slot being visible to the collector.
    VjValue return_root;
    bool return_root_valid;
    uint32_t profile_function_id;  /**< Canonical profiler function ID */
    uint64_t profile_start_time_ns; /**< Profiler entry timestamp */
};

// ============================================================================
// Call Stack
// ============================================================================

/**
 * Call stack structure.
 */
struct VjCallStack {
    VjCallFrame* frames;           /**< Frame array */
    size_t frame_count;            /**< Current frame count */
    size_t capacity;               /**< Frame array capacity */
    size_t max_depth;              /**< Maximum stack depth */
};

/**
 * Create a call stack.
 * @param max_depth Maximum stack depth
 * @return Call stack or NULL
 */
VjCallStack* vj_callstack_create(size_t max_depth);

/**
 * Destroy a call stack.
 * @param stack Stack to destroy
 */
void vj_callstack_destroy(VjCallStack* stack);

/**
 * Push a new frame onto the stack.
 * @param stack The call stack
 * @param closure Closure to call
 * @param slots Stack slots for frame
 * @return New frame or NULL on overflow
 */
VjCallFrame* vj_callstack_push(VjCallStack* stack, VjClosure* closure, VjValue* slots);

/**
 * Pop a frame from the stack.
 * @param stack The call stack
 * @return Popped frame or NULL if empty
 */
VjCallFrame* vj_callstack_pop(VjCallStack* stack);

/**
 * Get current frame.
 * @param stack The call stack
 * @return Current frame or NULL if empty
 */
VjCallFrame* vj_callstack_current(VjCallStack* stack);

/**
 * Get frame at depth.
 * @param stack The call stack
 * @param depth Depth from top (0 = current)
 * @return Frame or NULL
 */
VjCallFrame* vj_callstack_get(VjCallStack* stack, size_t depth);

/**
 * Get stack depth.
 * @param stack The call stack
 * @return Current depth
 */
size_t vj_callstack_depth(VjCallStack* stack);

/**
 * Check if stack is empty.
 * @param stack The call stack
 * @return true if empty
 */
bool vj_callstack_empty(VjCallStack* stack);

/**
 * Reset call stack.
 * @param stack The call stack
 */
void vj_callstack_reset(VjCallStack* stack);

// ============================================================================
// Upvalue Management
// ============================================================================

/**
 * Create an upvalue.
 * @param vm The VM
 * @param slot Stack slot location
 * @return New upvalue or NULL
 */
VjUpvalue* vj_upvalue_create(VjVM* vm, VjValue* slot);

/**
 * Close an upvalue.
 * @param upvalue Upvalue to close
 */
void vj_upvalue_close(VjUpvalue* upvalue);

/**
 * Close all upvalues above a stack level.
 * @param vm The VM
 * @param last Last slot to keep open
 */
void vj_upvalues_close_above(VjVM* vm, VjValue* last);

/**
 * Find or create an upvalue for a slot.
 * @param vm The VM
 * @param slot Stack slot
 * @return Upvalue (existing or new)
 */
VjUpvalue* vj_upvalue_capture(VjVM* vm, VjValue* slot);

#endif /* VJ_CALLFRAME_H */
