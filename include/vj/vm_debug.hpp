/**
 * @file vm_debug.h
 * @brief VJ Language VM Debugger Interface
 * 
 * Provides comprehensive debugging support for the VM including:
 * - Breakpoint management
 * - Step-through execution
 * - Stack trace generation
 * - Variable inspection
 * - Execution profiling
 * - Memory profiling
 * - Performance counters
 */

#ifndef VJ_VM_DEBUG_HPP
#define VJ_VM_DEBUG_HPP

#include "vj/vm.hpp"
#include "vj/value.hpp"
#include "vj/bytecode.hpp"
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjDebugger;
struct VjBreakpoint;
struct VjStackTrace;
struct VjDebugStackFrame;
struct VjVarInfo;
struct VjExecProfile;
struct VjMemProfile;
struct VjPerfCounters;

// ============================================================================
// Debugger Events
// ============================================================================

/**
 * Debugger event types for callbacks.
 */
enum class VjDebugEvent : int {
    VJ_DEBUG_EVENT_BREAKPOINT,    // Breakpoint hit
    VJ_DEBUG_EVENT_STEP,          // Single step completed
    VJ_DEBUG_EVENT_EXCEPTION,     // Exception thrown
    VJ_DEBUG_EVENT_CALL,          // Function call
    VJ_DEBUG_EVENT_RETURN,        // Function return
    VJ_DEBUG_EVENT_LINE_CHANGE,   // Source line changed
    VJ_DEBUG_EVENT_MODULE_LOAD,   // Module loaded
    VJ_DEBUG_EVENT_VM_HALT,       // VM halted
};

/**
 * Debugger action for event handlers.
 */
enum class VjDebugAction : int {
    VJ_DEBUG_ACTION_CONTINUE,     // Continue execution
    VJ_DEBUG_ACTION_STEP_INTO,    // Step into next instruction
    VJ_DEBUG_ACTION_STEP_OVER,    // Step over function calls
    VJ_DEBUG_ACTION_STEP_OUT,     // Step out of current function
    VJ_DEBUG_ACTION_STOP,         // Stop execution
    VJ_DEBUG_ACTION_ABORT,        // Abort VM
};

/**
 * Event callback function type.
 */
using VjDebugCallback = VjDebugAction(VjDebugger* dbg, VjDebugEvent event, void* user_data);

// ============================================================================
// Breakpoint Types
// ============================================================================

/**
 * Breakpoint type.
 */
enum VjBreakpointType {
    VJ_BP_INSTRUCTION,    // Break at specific instruction offset
    VJ_BP_LINE,           // Break at source line
    VJ_BP_FUNCTION,       // Break on function entry
    VJ_BP_CONDITIONAL,    // Break when condition is true
    VJ_BP_WATCHPOINT,     // Break when variable changes
};

/**
 * Breakpoint state.
 */
enum VjBreakpointState {
    VJ_BP_ENABLED,        // Active breakpoint
    VJ_BP_DISABLED,       // Temporarily disabled
    VJ_BP_DELETED,        // Marked for deletion
};

struct VjBreakpointInstructionLocation {
    BCModule* module;
    size_t offset;
};

struct VjBreakpointLineLocation {
    const char* file;
    uint32_t line;
};

struct VjBreakpointFunctionLocation {
    const char* name;
};

struct VjBreakpointConditionalLocation {
    const char* expression;
    BCModule* module;
    size_t offset;
};

struct VjBreakpointWatchpointLocation {
    const char* var_name;
    VjValue last_value;
};

/**
 * Breakpoint structure.
 */
struct VjBreakpoint {
    uint32_t id;                      // Unique breakpoint ID
    VjBreakpointType type;            // Breakpoint type
    VjBreakpointState state;          // Current state
    
    // Location (type-dependent)
    union {
        VjBreakpointInstructionLocation instruction;
        VjBreakpointLineLocation line;
        VjBreakpointFunctionLocation function;
        VjBreakpointConditionalLocation conditional;
        VjBreakpointWatchpointLocation watchpoint;
    } location;
    
    // Statistics
    uint32_t hit_count;               // Times breakpoint was hit
    uint32_t ignore_count;            // Hits to ignore before breaking

    // Optional condition expression for line/instruction breakpoints.
    // Owned by the breakpoint; evaluated before the breakpoint fires.
    const char* condition;
    
    // Linked list
    struct VjBreakpoint* next;
};

// ============================================================================
// Stack Trace
// ============================================================================

/**
 * Single stack frame in a trace.
 */
struct VjDebugStackFrame {
    const char* function_name;        // Function name (NULL for top-level)
    const char* file;                 // Source file (if available)
    uint32_t line;                    // Source line (0 if unknown)
    size_t bytecode_offset;           // Offset in bytecode
    BCModule* module;                 // Module
    
    // Local variables snapshot
    VjVarInfo* locals;                // Array of local variables
    size_t local_count;               // Number of locals
    
    // Call info
    uint32_t arg_count;               // Number of arguments passed
    bool is_native;                   // True if native function
};

/**
 * Complete stack trace.
 */
struct VjStackTrace {
    VjDebugStackFrame* frames;        // Array of frames
    size_t frame_count;               // Number of frames
    size_t capacity;                  // Allocated capacity
    
    // Capture metadata
    uint64_t timestamp;               // When trace was captured
    VjResult triggered_by;            // What triggered the trace
    const char* message;              // Associated message
};

// ============================================================================
// Variable Inspection
// ============================================================================

/**
 * Variable type for inspection.
 */
enum VjVarScope {
    VJ_VAR_LOCAL,         // Local variable
    VJ_VAR_UPVALUE,       // Captured upvalue
    VJ_VAR_GLOBAL,        // Global variable
    VJ_VAR_ARGUMENT,      // Function argument
    VJ_VAR_TEMP,          // Temporary on stack
};

/**
 * Variable information.
 */
struct VjVarInfo {
    const char* name;         // Variable name (may be NULL for temps)
    VjValue value;            // Current value
    VjVarScope scope;         // Variable scope
    uint32_t slot;            // Stack/upvalue slot
    const char* type_name;    // Type as string
    bool is_mutable;          // Can be modified
};

// ============================================================================
// Execution Profiling
// ============================================================================

/**
 * Per-instruction profile data.
 */
struct VjInstructionProfile {
    uint32_t opcode;              // Instruction opcode
    uint64_t execution_count;     // Times executed
    uint64_t total_time_ns;       // Total time in nanoseconds
    uint64_t min_time_ns;         // Minimum execution time
    uint64_t max_time_ns;         // Maximum execution time
};

/**
 * Per-function profile data.
 */
struct VjFunctionProfile {
    const char* name;             // Function name
    uint64_t call_count;          // Number of calls
    uint64_t total_time_ns;       // Total time (inclusive)
    uint64_t self_time_ns;        // Self time (exclusive)
    uint64_t min_time_ns;         // Minimum call time
    uint64_t max_time_ns;         // Maximum call time
};

struct VjExecHotspot {
    BCModule* module;
    size_t offset;
    uint64_t count;
};

struct VjLinkedCallProfile {
    uint64_t call_count;
    uint64_t indexed_cache_lookups;
    uint64_t cache_fallback_lookups;
    uint64_t cached_cell_hits;
    uint64_t deferred_null_cells;
    uint64_t module_cache_lookup_time_ns;
    uint64_t binding_cell_access_time_ns;
    uint64_t slow_binding_resolution_time_ns;
    uint64_t linked_name_constant_time_ns;
    uint64_t linked_global_table_time_ns;
    uint64_t linked_identity_index_time_ns;
    uint64_t linked_closure_publish_time_ns;
    uint64_t binding_time_ns;
    uint64_t validation_time_ns;
    uint64_t feedback_time_ns;
    uint64_t tier_time_ns;
    uint64_t frame_entry_time_ns;
};

/**
 * Execution profile structure.
 */
struct VjExecProfile {
    // Per-opcode statistics
    VjInstructionProfile opcode_stats[256];
    
    // Function profiling
    VjFunctionProfile* functions;
    size_t function_count;
    size_t function_capacity;
    
    // Hotspots (frequently executed bytecode offsets)
    VjExecHotspot hotspots[100];
    size_t hotspot_count;

    VjLinkedCallProfile linked_calls;
    
    // Timing
    uint64_t start_time;
    uint64_t total_time;
    bool enabled;
};

// ============================================================================
// Memory Profiling
// ============================================================================

/**
 * Allocation type for tracking.
 */
enum VjAllocType {
    VJ_ALLOC_STRING,
    VJ_ALLOC_ARRAY,
    VJ_ALLOC_OBJECT,
    VJ_ALLOC_FUNCTION,
    VJ_ALLOC_CLOSURE,
    VJ_ALLOC_UPVALUE,
    VJ_ALLOC_OTHER,
};

/**
 * Memory allocation record.
 */
struct VjMemProfileAllocation {
    void* address;                // Allocation address
    size_t size;                  // Allocation size
    VjAllocType type;             // Object type
    uint64_t timestamp;           // When allocated
    const char* location;         // Where allocated (if tracked)
    struct VjMemProfileAllocation* next;   // Next in list
};

struct VjMemProfileTypeStats {
    size_t count;
    size_t bytes;
};

/**
 * Memory profile structure.
 */
struct VjMemProfile {
    // Current state
    size_t current_bytes;             // Currently allocated
    size_t peak_bytes;                // Peak allocation
    size_t total_allocated;           // Total ever allocated
    size_t total_freed;               // Total ever freed
    
    // Counts by type
    VjMemProfileTypeStats by_type[VJ_ALLOC_OTHER + 1];
    
    // Allocation tracking (optional, expensive)
    VjMemProfileAllocation* allocations;       // Linked list of active allocations
    bool track_allocations;           // Enable detailed tracking
    
    // GC statistics
    uint64_t gc_count;                // Number of GC runs
    uint64_t gc_total_time_ns;        // Total GC time
    uint64_t gc_max_time_ns;          // Max single GC time
    size_t gc_total_freed;            // Total bytes freed by GC
    
    bool enabled;
};

// ============================================================================
// Performance Counters
// ============================================================================

/**
 * VM performance counters.
 */
struct VjPerfCounters {
    // Instruction counts
    uint64_t instructions_total;      // Total instructions executed
    uint64_t instructions_by_type[256]; // By opcode
    
    // Branch/jump statistics
    uint64_t branches_taken;          // Conditional branches taken
    uint64_t branches_not_taken;      // Conditional branches not taken
    uint64_t jumps;                   // Unconditional jumps
    
    // Call statistics
    uint64_t calls_total;             // Total function calls
    uint64_t calls_native;            // Native function calls
    uint64_t calls_closure;           // Closure calls
    uint64_t tail_calls;              // Tail call optimizations
    
    // Stack operations
    uint64_t stack_pushes;            // Stack push operations
    uint64_t stack_pops;              // Stack pop operations
    uint64_t max_stack_depth;         // Maximum stack depth reached
    uint64_t max_call_depth;          // Maximum call depth reached
    
    // Memory operations
    uint64_t loads;                   // Load operations
    uint64_t stores;                  // Store operations
    uint64_t global_accesses;         // Global variable accesses
    
    // Exception handling
    uint64_t exceptions_thrown;       // Exceptions thrown
    uint64_t exceptions_caught;       // Exceptions caught
    
    // Timing
    uint64_t start_time_ns;
    uint64_t elapsed_time_ns;
    
    bool enabled;
};

// ============================================================================
// Debugger Structure
// ============================================================================

/**
 * Debugger configuration.
 */
struct VjDebugConfig {
    bool break_on_exception;          // Legacy OR of caught/uncaught (kept for callers)
    bool break_on_caught;             // Break when a catch handler will run ("all"/caught)
    bool break_on_uncaught;           // Break when no catch handler remains
    bool break_on_entry;              // Break on VM entry
    bool capture_locals;              // Capture local vars in stack traces
    bool enable_profiling;            // Enable execution profiling
    bool enable_mem_profiling;        // Enable memory profiling
    bool enable_counters;             // Enable performance counters
    size_t max_stack_frames;          // Max frames in stack trace
    FILE* output;                     // Debug output stream
};

/**
 * Main debugger structure.
 */
struct VjDebugger {
    VjVM* vm;                         // Associated VM
    VjDebugConfig config;             // Configuration
    
    // Breakpoints
    VjBreakpoint* breakpoints;        // Linked list of breakpoints
    uint32_t next_bp_id;              // Next breakpoint ID
    
    // Stepping state
    bool stepping;                    // Currently stepping
    VjDebugAction step_mode;          // Current step mode
    size_t step_call_depth;           // Call depth when stepping started
    size_t step_target_offset;        // Target offset for step over

    // After continue/step resume, ignore line breakpoints on the current
    // source line until execution advances to a different line.
    bool resume_skip_active;
    uint32_t resume_skip_line;
    const char* resume_skip_file;
    
    // Event handling
    VjDebugCallback* callback;        // Event callback
    void* callback_data;              // User data for callback
    
    // Profiling
    VjExecProfile* exec_profile;      // Execution profile
    VjMemProfile* mem_profile;        // Memory profile
    VjPerfCounters* perf_counters;    // Performance counters
    
    // Current state
    bool attached;                    // Debugger attached to VM
    bool paused;                      // Execution paused
    // Cooperative interrupt while VM is running (observed via halt_requested):
    // pause_requested → stop and stay paused; cancel_requested → terminate.
    bool pause_requested;
    bool cancel_requested;
    // When true, the next STEP debug event should be reported as DAP "pause".
    bool emit_pause_stop;
    // Nested depth while evaluate is invoking a callable; suppresses breakpoint
    // / exception stops so Debug Console calls do not steal the pause session.
    uint32_t eval_call_depth;
    VjStackTrace* current_trace;      // Current stack trace (when paused)

    // After stopping on an uncaught throw, resume should terminate rather than
    // continue executing past the throw site.
    bool pending_uncaught_exception;
    char last_exception_message[256];

    // Optional DAP exception filter conditions (empty/NULL = always break when
    // the matching policy bit is enabled). Owned by the debugger.
    char* exception_condition_caught;
    char* exception_condition_uncaught;

    // DAP stopped.reason for the latest breakpoint-class stop ("breakpoint" or
    // "data breakpoint" for watchpoints).
    char last_breakpoint_reason[32];
};

// ============================================================================
// Debugger Lifecycle
// ============================================================================

/**
 * Create a debugger for a VM.
 */
VjDebugger* vj_debugger_create(VjVM* vm);

/**
 * Create debugger with custom configuration.
 */
VjDebugger* vj_debugger_create_with_config(VjVM* vm, VjDebugConfig* config);

/**
 * Get default debugger configuration.
 */
VjDebugConfig vj_debugger_default_config(void);

/**
 * Destroy debugger and free resources.
 */
void vj_debugger_destroy(VjDebugger* dbg);

/**
 * Attach debugger to VM.
 */
bool vj_debugger_attach(VjDebugger* dbg);

/**
 * Detach debugger from VM.
 */
void vj_debugger_detach(VjDebugger* dbg);

// ============================================================================
// Breakpoint Management
// ============================================================================

/**
 * Add instruction breakpoint.
 */
VjBreakpoint* vj_debugger_add_breakpoint_inst(VjDebugger* dbg, BCModule* module, size_t offset);

/**
 * Add line breakpoint.
 */
VjBreakpoint* vj_debugger_add_breakpoint_line(VjDebugger* dbg, const char* file, uint32_t line);

/**
 * Collect unique source lines that have bytecode mappings in [start_line, end_line]
 * for @p file (path match same as line breakpoints). Writes up to @p max_lines
 * ascending line numbers into @p out_lines. Returns the number written.
 */
size_t vj_debugger_breakpoint_locations(VjDebugger* dbg, const char* file,
                                        uint32_t start_line, uint32_t end_line,
                                        uint32_t* out_lines, size_t max_lines);

/**
 * Add function breakpoint.
 */
VjBreakpoint* vj_debugger_add_breakpoint_func(VjDebugger* dbg, const char* func_name);

/**
 * Add conditional breakpoint.
 */
VjBreakpoint* vj_debugger_add_breakpoint_cond(VjDebugger* dbg, BCModule* module, 
                                               size_t offset, const char* condition);

/**
 * Add watchpoint.
 */
VjBreakpoint* vj_debugger_add_watchpoint(VjDebugger* dbg, const char* var_name);

/**
 * Remove a breakpoint by ID.
 */
bool vj_debugger_remove_breakpoint(VjDebugger* dbg, uint32_t bp_id);

/**
 * Enable/disable a breakpoint.
 */
bool vj_debugger_set_breakpoint_enabled(VjDebugger* dbg, uint32_t bp_id, bool enabled);

/**
 * Set or clear an optional condition expression on a breakpoint.
 * Pass NULL or "" to clear the condition.
 */
bool vj_debugger_set_breakpoint_condition(VjDebugger* dbg, uint32_t bp_id,
                                          const char* condition);

/**
 * Get breakpoint by ID.
 */
VjBreakpoint* vj_debugger_get_breakpoint(VjDebugger* dbg, uint32_t bp_id);

/**
 * List all breakpoints.
 */
void vj_debugger_list_breakpoints(VjDebugger* dbg, FILE* output);

/**
 * Remove all breakpoints.
 */
void vj_debugger_clear_breakpoints(VjDebugger* dbg);

/**
 * Remove all breakpoints of a single type (e.g. line vs function).
 */
void vj_debugger_clear_breakpoints_of_type(VjDebugger* dbg, VjBreakpointType type);

// ============================================================================
// Execution Control
// ============================================================================

/**
 * Continue execution until next breakpoint or completion.
 */
VjResult vj_debugger_continue(VjDebugger* dbg);

/**
 * Step into next instruction.
 */
VjResult vj_debugger_step_into(VjDebugger* dbg);

/**
 * DAP stepInTargets entry (id = absolute bytecode offset of a CALL* insn).
 */
struct VjStepInTarget {
    uint32_t id;
    uint32_t line;
    char label[64];
};

/**
 * List CALL sites on the current paused source line (current function only).
 */
size_t vj_debugger_step_in_targets(VjDebugger* dbg, VjStepInTarget* out_targets, size_t max_targets);

/**
 * Step into a specific CALL site previously returned by step_in_targets.
 */
VjResult vj_debugger_step_into_target(VjDebugger* dbg, uint32_t target_id);

/**
 * DAP gotoTargets entry (id = source line).
 */
struct VjGotoTarget {
    uint32_t id;
    uint32_t line;
    char label[64];
};

/**
 * List goto targets for a source range (breakable lines in loaded modules).
 */
size_t vj_debugger_goto_targets(VjDebugger* dbg, const char* file, uint32_t start_line,
                                uint32_t end_line, VjGotoTarget* out_targets, size_t max_targets);

/**
 * Jump IP to the first instruction of `line` in the current function.
 * Stays paused. Only allowed within the current function body.
 */
bool vj_debugger_goto_line(VjDebugger* dbg, const char* file, uint32_t line);

/**
 * Step over function calls.
 */
VjResult vj_debugger_step_over(VjDebugger* dbg);

/**
 * Step out of current function.
 */
VjResult vj_debugger_step_out(VjDebugger* dbg);

/**
 * Pause execution (if running).
 */
void vj_debugger_pause(VjDebugger* dbg);

/**
 * Stop execution.
 */
void vj_debugger_stop(VjDebugger* dbg);

/**
 * Check if debugger is paused.
 */
bool vj_debugger_is_paused(VjDebugger* dbg);

// ============================================================================
// Stack Trace Generation
// ============================================================================

/**
 * Capture current stack trace.
 */
VjStackTrace* vj_debugger_capture_stack_trace(VjDebugger* dbg);

/**
 * Capture stack trace with message.
 */
VjStackTrace* vj_debugger_capture_stack_trace_msg(VjDebugger* dbg, const char* message);

/**
 * Free a stack trace.
 */
void vj_stack_trace_free(VjStackTrace* trace);

/**
 * Print stack trace to output.
 */
void vj_stack_trace_print(VjStackTrace* trace, FILE* output);

/**
 * Format stack trace as string (caller must free).
 */
char* vj_debug_trace_format(VjStackTrace* trace);

/**
 * Get frame at index (0 = top of stack).
 */
VjDebugStackFrame* vj_stack_trace_get_frame(VjStackTrace* trace, size_t index);

// ============================================================================
// Variable Inspection
// ============================================================================

/**
 * Get local variables in current frame.
 */
VjVarInfo* vj_debugger_get_locals(VjDebugger* dbg, size_t* count);

/**
 * Get local variables in specific frame.
 */
VjVarInfo* vj_debugger_get_locals_at(VjDebugger* dbg, size_t frame_index, size_t* count);

/**
 * Get all globals.
 */
VjVarInfo* vj_debugger_get_globals(VjDebugger* dbg, size_t* count);

/**
 * Get variable by name.
 * Dotted paths (`point.x`) walk named object fields after resolving the root.
 */
bool vj_debugger_get_var(VjDebugger* dbg, const char* name, VjVarInfo* out);

/**
 * Set variable value.
 * Dotted paths (`point.x`) update a named field on a resolved object root.
 */
bool vj_debugger_set_var(VjDebugger* dbg, const char* name, VjValue value);

/**
 * True when a value can be expanded in the Variables panel (named object
 * fields or non-empty arrays).
 */
bool vj_debugger_value_is_expandable(VjValue value);

/**
 * List expandable children: named object fields, or array elements named
 * `[0]`…`[n-1]` (names live in the same allocation as the VarInfo array).
 * Caller frees with vj_var_info_free.
 */
VjVarInfo* vj_debugger_list_fields(VjValue object, size_t* count);

/**
 * Set a named object field, or an array element when @p field_name is `[index]`.
 */
bool vj_debugger_set_object_field(VjValue object, const char* field_name, VjValue value);

/**
 * Evaluate expression in current context.
 */
bool vj_debugger_eval(VjDebugger* dbg, const char* expression, VjValue* result);

/**
 * Free variable info array.
 */
void vj_var_info_free(VjVarInfo* vars, size_t count);

/**
 * Format value as string (caller must free).
 */
char* vj_value_format(VjValue value);

/**
 * Get type name for value.
 */
VJ_API const char* vj_value_type_name(VjValue value);

// ============================================================================
// Execution Profiling
// ============================================================================

/**
 * Create execution profile.
 */
VjExecProfile* vj_exec_profile_create(void);

/**
 * Destroy execution profile.
 */
void vj_exec_profile_destroy(VjExecProfile* profile);

/**
 * Reset execution profile.
 */
void vj_exec_profile_reset(VjExecProfile* profile);

/**
 * Enable/disable execution profiling.
 */
void vj_debugger_set_exec_profiling(VjDebugger* dbg, bool enabled);

/**
 * Record instruction execution.
 */
void vj_exec_profile_record_instruction(VjExecProfile* profile, uint32_t opcode, uint64_t time_ns);
void vj_exec_profile_record_linked_call(VjExecProfile* profile,
                                        uint64_t binding_time_ns,
                                        uint64_t validation_time_ns,
                                        uint64_t feedback_time_ns,
                                        uint64_t tier_time_ns,
                                        uint64_t frame_entry_time_ns);
void vj_exec_profile_record_linked_binding_lookup(VjExecProfile* profile,
                                                  bool indexed_cache,
                                                  bool cached_cell,
                                                  bool deferred_null_cell);
void vj_exec_profile_record_linked_binding_detail(VjExecProfile* profile,
                                                  uint64_t module_cache_lookup_ns,
                                                  uint64_t binding_cell_access_ns,
                                                  uint64_t slow_resolution_ns);
void vj_exec_profile_record_linked_resolution_detail(VjExecProfile* profile,
                                                     uint64_t name_constant_ns,
                                                     uint64_t global_table_ns,
                                                     uint64_t identity_index_ns,
                                                     uint64_t closure_publish_ns);

/**
 * Record function call.
 */
void vj_exec_profile_record_call(VjExecProfile* profile, const char* name, uint64_t time_ns);

/**
 * Get profile data.
 */
VjExecProfile* vj_debugger_get_exec_profile(VjDebugger* dbg);

/**
 * Print execution profile report.
 */
void vj_exec_profile_print(VjExecProfile* profile, FILE* output);

/**
 * Get hottest N functions.
 */
VjFunctionProfile* vj_exec_profile_get_hot_functions(VjExecProfile* profile, size_t n, size_t* count);

// ============================================================================
// Memory Profiling
// ============================================================================

/**
 * Create memory profile.
 */
VjMemProfile* vj_mem_profile_create(void);

/**
 * Destroy memory profile.
 */
void vj_mem_profile_destroy(VjMemProfile* profile);

/**
 * Reset memory profile.
 */
void vj_mem_profile_reset(VjMemProfile* profile);

/**
 * Enable/disable memory profiling.
 */
void vj_debugger_set_mem_profiling(VjDebugger* dbg, bool enabled);

/**
 * Enable/disable detailed allocation tracking.
 */
void vj_mem_profile_set_tracking(VjMemProfile* profile, bool enabled);

/**
 * Record allocation.
 */
void vj_mem_profile_record_alloc(VjMemProfile* profile, void* ptr, size_t size, VjAllocType type);

/**
 * Record deallocation.
 */
void vj_mem_profile_record_free(VjMemProfile* profile, void* ptr, size_t size);

/**
 * Record GC run.
 */
void vj_mem_profile_record_gc(VjMemProfile* profile, uint64_t time_ns, size_t freed);

/**
 * Get memory profile.
 */
VjMemProfile* vj_debugger_get_mem_profile(VjDebugger* dbg);

/**
 * Print memory profile report.
 */
void vj_mem_profile_print(VjMemProfile* profile, FILE* output);

/**
 * Find potential memory leaks.
 */
void vj_mem_profile_find_leaks(VjMemProfile* profile, FILE* output);

// ============================================================================
// Performance Counters
// ============================================================================

/**
 * Create performance counters.
 */
VjPerfCounters* vj_perf_counters_create(void);

/**
 * Destroy performance counters.
 */
void vj_perf_counters_destroy(VjPerfCounters* counters);

/**
 * Reset performance counters.
 */
void vj_perf_counters_reset(VjPerfCounters* counters);

/**
 * Enable/disable performance counters.
 */
void vj_debugger_set_perf_counters(VjDebugger* dbg, bool enabled);

/**
 * Get performance counters.
 */
VjPerfCounters* vj_debugger_get_perf_counters(VjDebugger* dbg);

/**
 * Print performance counter report.
 */
void vj_perf_counters_print(VjPerfCounters* counters, FILE* output);

/**
 * Get instructions per second.
 */
double vj_perf_counters_get_ips(VjPerfCounters* counters);

// ============================================================================
// Event Handling
// ============================================================================

/**
 * Set event callback.
 */
void vj_debugger_set_callback(VjDebugger* dbg, VjDebugCallback* callback, void* user_data);

/**
 * Notify debugger of event (called by VM).
 */
VjDebugAction vj_debugger_notify(VjDebugger* dbg, VjDebugEvent event);

/**
 * Poll breakpoints at the current instruction before executing it.
 * Returns VJ_DEBUG_ACTION_STOP when execution should pause.
 */
VjDebugAction vj_debugger_poll(VjDebugger* dbg);

/**
 * Exception-breakpoint policy flags for SET_EXCEPTION_POLICY.
 * bit0 = break on caught / "all", bit1 = break on uncaught.
 */
#define VJ_DEBUG_EXCEPTION_BREAK_CAUGHT   1u
#define VJ_DEBUG_EXCEPTION_BREAK_UNCAUGHT 2u

/**
 * Apply caught/uncaught exception-breakpoint policy.
 */
void vj_debugger_set_exception_policy(VjDebugger* dbg, uint32_t flags);

/**
 * Set or clear the optional condition for a DAP exception filter.
 * @param for_caught true → caught/"all" path; false → uncaught path.
 * Pass NULL or "" to clear.
 */
bool vj_debugger_set_exception_filter_condition(VjDebugger* dbg, bool for_caught,
                                                const char* condition);

/**
 * Notify the debugger about a throw. Returns true when execution should yield
 * to the DAP client (debugger paused).
 *
 * @param will_be_caught true when some catch handler remains on the stack
 */
bool vj_debugger_on_exception(VjDebugger* dbg, bool will_be_caught, const char* message);

/**
 * True when resume should surface the pending uncaught exception (and clear it).
 */
bool vj_debugger_take_pending_uncaught(VjDebugger* dbg);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * Get event name.
 */
const char* vj_debug_event_name(VjDebugEvent event);

/**
 * Get action name.
 */
const char* vj_debug_action_name(VjDebugAction action);

/**
 * Get breakpoint type name.
 */
const char* vj_breakpoint_type_name(VjBreakpointType type);

/**
 * Get allocation type name.
 */
const char* vj_alloc_type_name(VjAllocType type);

#endif /* VJ_VM_DEBUG_H */
