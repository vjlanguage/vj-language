/**
 * @file vm.h
 * @brief VJ Language Virtual Machine Core
 *
 * This module defines the VJ virtual machine, a stack-based bytecode
 * interpreter with the following features:
 * - Stack-based execution model
 * - NaN-boxed values for efficiency
 * - First-class closures with upvalues
 * - Native function interface
 * - Garbage collection integration
 * - Debug/profiling support
 */

#ifndef VJ_VM_HPP
#define VJ_VM_HPP

#include "vj/value.hpp"
#include "vj/stack.hpp"
#include "vj/bytecode.hpp"
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

struct VjRuntimeFeedbackManager;
struct Shape;
struct ShapeRegistry;
struct VjVM;
namespace vj::runtime { class VjHttpResponseSink; }

// ============================================================================
// VM Configuration
// ============================================================================

/** Maximum number of loaded modules */
#define VJ_MAX_MODULES      256

/** Maximum number of native functions */
#define VJ_MAX_NATIVES      1024

/** Maximum number of global variables */
#define VJ_MAX_GLOBALS      65536

/** GC trigger threshold (bytes allocated) */
#define VJ_GC_THRESHOLD     (1024ULL * 1024ULL)  // 1MB

// ============================================================================
// VM Result Codes
// ============================================================================

/**
 * Result of VM operations.
 */
enum VjResult {
    VJ_RESULT_OK,              // Operation succeeded
    VJ_RESULT_COMPILE_ERROR,   // Compilation error
    VJ_RESULT_RUNTIME_ERROR,   // Runtime error
    VJ_RESULT_STACK_OVERFLOW,  // Stack overflow
    VJ_RESULT_STACK_UNDERFLOW, // Stack underflow
    VJ_RESULT_OUT_OF_MEMORY,   // Memory allocation failed
    VJ_RESULT_INVALID_OPCODE,  // Unknown bytecode instruction
    VJ_RESULT_TYPE_ERROR,      // Type mismatch
    VJ_RESULT_UNDEFINED_VAR,   // Undefined variable
    VJ_RESULT_ARITY_ERROR,     // Wrong number of arguments
    VJ_RESULT_DIVIDE_BY_ZERO,  // Division by zero
    VJ_RESULT_INDEX_ERROR,     // Array index out of bounds
    VJ_RESULT_TASK_TIMEOUT,     // Task wait deadline expired without changing task state
    VJ_RESULT_HALTED,          // VM halted (normal termination)
    VJ_RESULT_EXCEPTION,       // Exception thrown (caught by handler)
    VJ_RESULT_UNCAUGHT_EXCEPTION, // Uncaught exception
    VJ_RESULT_FRAME_RETURN,    // Dispatch hook: function returned, interpreter loop should exit with OK
    VJ_RESULT_AWAIT_SUSPENDED, // Language await parked the active VM task activation
    VJ_RESULT_INVALID_ARGUMENT, // Native API received an invalid argument combination
    VJ_RESULT_WRONG_THREAD, // VM operation called from a non-owner thread
};

// ============================================================================
// VM Configuration Options
// ============================================================================

typedef void* (*VjVMNativeSymbolResolver)(const char* name, void* context);
typedef void (*VjVMNativeArgumentScopeFn)(const int64_t* values, int64_t count);
struct BCModule;
typedef void (*VjVMFeedbackCheckpointFn)(void* context, const struct VjVM* vm,
                                        const BCModule* module);

// Builtin registration groups.  The default VM profile enables every group;
// application hosts may select only the capabilities their artifact declares.
enum VjVMStdlibCapability : uint64_t {
    VJ_VM_STDLIB_IO = 1ull << 0,
    VJ_VM_STDLIB_MATH = 1ull << 1,
    VJ_VM_STDLIB_STRING = 1ull << 2,
    VJ_VM_STDLIB_ARRAY = 1ull << 3,
    VJ_VM_STDLIB_FS = 1ull << 4,
    VJ_VM_STDLIB_PATH = 1ull << 5,
    VJ_VM_STDLIB_TIME = 1ull << 6,
    VJ_VM_STDLIB_JSON = 1ull << 7,
    VJ_VM_STDLIB_REGEX = 1ull << 8,
    VJ_VM_STDLIB_NET = 1ull << 9,
    VJ_VM_STDLIB_COLLECTIONS = 1ull << 10,
    VJ_VM_STDLIB_DB = 1ull << 11,
    VJ_VM_STDLIB_CRYPTO = 1ull << 12,
    VJ_VM_STDLIB_MARKDOWN = 1ull << 13,
    VJ_VM_STDLIB_DISPATCH = 1ull << 14,
    VJ_VM_STDLIB_TASK = 1ull << 15,
    VJ_VM_STDLIB_EVENT_LOOP = 1ull << 16,
    VJ_VM_STDLIB_PROMISE = 1ull << 17,
    VJ_VM_STDLIB_PROCESS = 1ull << 18,
    VJ_VM_STDLIB_LOG = 1ull << 19,
    VJ_VM_STDLIB_BYTES = 1ull << 20,
    VJ_VM_STDLIB_GC = 1ull << 21,
    VJ_VM_STDLIB_SOCKET = 1ull << 22,
    VJ_VM_STDLIB_HOST = 1ull << 23,
    VJ_VM_STDLIB_MAILBOX = 1ull << 24,
    VJ_VM_STDLIB_REFLECT = 1ull << 25,
    VJ_VM_STDLIB_ALL = (1ull << 26) - 1,
};
// Supplies compiler-owned IR lazily for a deserialized module when the native
// tier actually requests promotion. The callback runs on the VM owner thread;
// it must attach retained IR to module before returning true.
typedef bool (*VjVMNativeIRProvider)(void* context, struct BCModule* module,
                                     const char* source_file);

// Supplies one function body for a process-local lazy source module. The
// callback runs on the VM owner thread and must publish a complete body before
// returning true. Lazy modules are never serialized in this state.
typedef bool (*VjVMLazyBytecodeProvider)(void* context, struct BCModule* module,
                                         uint32_t function_index);

// Resolves a qualified function identity whose owning module has not been
// loaded into the VM yet. The callback runs on the VM owner thread and must
// load the authenticated module, publish its function identities, and return
// true before the original global lookup is retried.
typedef bool (*VjVMLazyModuleProvider)(void* context, VjVM* vm,
                                       const char* qualified_function_name);

/**
 * VM configuration options.
 */
struct VjVMConfig {
    size_t stack_size;        // Initial stack size
    size_t frame_capacity;    // Initial frame capacity
    size_t gc_threshold;      // GC trigger threshold
    bool enable_debug;        // Enable debug mode
    bool enable_profiling;    // Enable profiling
    bool enable_tracing;      // Enable instruction tracing
    bool enable_gc;           // Enable garbage collection
    FILE* trace_output;       // Output for trace (default: stderr)
    FILE* error_output;       // Output for errors (default: stderr)
    bool suppress_errors;     // Suppress runtime exception/error printing in native call contexts
    VjVMNativeSymbolResolver native_symbol_resolver;
    void* native_symbol_resolver_context;
    VjVMNativeIRProvider native_ir_provider;
    void* native_ir_provider_context;
    VjVMLazyBytecodeProvider lazy_bytecode_provider;
    void* lazy_bytecode_provider_context;
    VjVMLazyModuleProvider lazy_module_provider;
    void* lazy_module_provider_context;
    // Keep exported function closures metadata-only until a global lookup
    // actually requests one. This is enabled by the source-run lazy boundary.
    bool lazy_function_publication;
    // Defer full metadata graph registration for immutable startup/cache
    // modules until a public type lookup actually needs it.
    bool defer_metadata_registration;
    VjVMNativeArgumentScopeFn native_argument_scope_begin;
    VjVMNativeArgumentScopeFn native_argument_scope_end;
    // Optional owner-thread checkpoint for relocatable feedback persistence.
    // The callback must not retain VM or module pointers after returning.
    VjVMFeedbackCheckpointFn feedback_checkpoint;
    void* feedback_checkpoint_context;
    uint64_t stdlib_capabilities; // VJ_VM_STDLIB_ALL by default
};

/**
 * Get default VM configuration.
 */
VJ_API VjVMConfig vj_vm_default_config(void);

// ============================================================================
// Global Variables Table
// ============================================================================

/**
 * Global variable entry.
 */
struct VjGlobal {
    VjString* name;           // Variable name
    VjValue* cell;            // Stable value cell; hash-table rehashes never move it
};

/**
 * Global variables table (hash table).
 */
struct VjGlobalsTable {
    VjGlobal* entries;        // Array of entries
    size_t count;             // Number of entries
    size_t capacity;          // Allocated capacity
    uint64_t generation;      // Changes whenever entry slots are rehashed
};

// ============================================================================
// Native Function Registry
// ============================================================================

/**
 * Native function entry.
 */
struct VjNativeEntry {
    const char* name;         // Function name
    VjNativeFn* function;     // Function pointer
    int arity;                // Expected argument count (-1 for variadic)
};

/**
 * Native function registry.
 */
struct VjNativeRegistry {
    VjNativeEntry* entries;   // Array of entries
    size_t count;             // Number of entries
    size_t capacity;          // Allocated capacity
};

// ============================================================================
// Virtual Machine State
// ============================================================================

/**
 * Exception handler frame for try-catch-finally blocks.
 */
struct VjExceptionFrame {
    uint8_t* catch_ip;                // IP of catch handler (NULL if no catch)
    uint8_t* finally_ip;              // IP of finally block (NULL if no finally)
    uint8_t* after_finally_ip;        // IP to resume after finally completes
    size_t stack_base;                // Stack top when try started
    size_t call_frame_depth;          // Call frame depth when try started
    bool in_finally;                  // Currently executing finally block
    bool rethrow_after_finally;       // Rethrow exception after finally completes
    struct VjExceptionFrame* prev;    // Previous handler in stack
};

/**
 * Defer frame for deferred statement execution.
 * Defers are executed in LIFO order when the scope exits.
 */
struct VjDeferFrame {
    uint8_t* defer_ip;                // IP of deferred code block
    size_t call_frame_depth;          // Call frame depth when defer was registered
    struct VjDeferFrame* prev;        // Previous defer in stack (for LIFO)
};

/**
 * Runtime exception value.
 */
struct VjRuntimeException {
    int type;                         // Exception type (VjExceptionType)
    char* message;                    // Error message
    VjValue value;                    // Original VJ value, when thrown by source
    bool value_valid;                 // Whether value carries source payload
    char* file;                       // Source file (if available)
    uint32_t line;                    // Line number
    struct VjRuntimeException* cause; // Chained exception
};

/**
 * Runtime materialization of one bytecode module's immutable constants.
 * The cache belongs to a VM because its entries are GC-managed VJ values.
 */
struct VjObjectTypeCache {
    bool initialized;
    uint32_t type_id;
    size_t field_count;
    VjString** field_names;
    Shape* shape;
};

struct VjGlobalBindingCache {
    size_t slot;
    uint64_t generation;
    VjValue* cell;
};

struct VjModuleConstantCache {
    BCModule* module;
    VjValue* values;
    size_t count;
    VjObjectTypeCache* object_types;
    VjGlobalBindingCache* global_bindings;
    VjClosure** functions;
    size_t function_count;
};

struct VjFuture;
struct VjMemProfiler;
struct VjNativeTierState;
struct VjMidTierState;
struct VjBaselineFrame;

constexpr size_t VJ_VM_STRING_LOWER_CACHE_CAPACITY = 32;
constexpr size_t VJ_VM_STRING_CACHE_KEY_MAX = 128;
constexpr size_t VJ_VM_STRING_LOWER_CACHE_KEY_MAX = VJ_VM_STRING_CACHE_KEY_MAX;
constexpr size_t VJ_VM_STRING_SUBSTRING_CACHE_CAPACITY = 32;
constexpr size_t VJ_VM_STRING_TRIM_CACHE_CAPACITY = 32;
constexpr size_t VJ_VM_JSON_VALUE_TYPE_NAME_CAPACITY = 32;
constexpr size_t VJ_VM_DB_STRING_CACHE_CAPACITY = 64;
constexpr size_t VJ_VM_JSON_STRING_CACHE_CAPACITY = 64;
constexpr size_t VJ_VM_INTEGER_STRING_VALUE_CACHE_CAPACITY = 64;

struct VjStringLowerCacheEntry {
    uint32_t hash;
    uint16_t length;
    VjString* result;
    char key[VJ_VM_STRING_CACHE_KEY_MAX];
};

struct VjStringSubstringCacheEntry {
    uint32_t hash;
    uint16_t length;
    VjString* result;
    char key[VJ_VM_STRING_CACHE_KEY_MAX];
};

struct VjStringTrimCacheEntry {
    uint32_t hash;
    uint16_t length;
    VjString* result;
    char key[VJ_VM_STRING_CACHE_KEY_MAX];
};

struct VjDbStringCacheEntry {
    uint32_t hash;
    uint16_t length;
    VjString* result;
    char key[VJ_VM_STRING_CACHE_KEY_MAX];
};

struct VjJsonStringCacheEntry {
    uint32_t hash;
    uint16_t length;
    VjString* result;
    char key[VJ_VM_STRING_CACHE_KEY_MAX];
};

struct VjIntegerStringValueCacheEntry {
    int64_t value;
    VjString* result;
};

constexpr uint64_t VJ_VM_NATIVE_TIER_THRESHOLD = 1000;
constexpr uint64_t VJ_VM_NATIVE_TIER_STEADY_SAMPLE_CALLS = 100000;

/**
 * The VJ Virtual Machine.
 */
struct VjVM {
    // Created before managed VM state and released after VM teardown.
    // Private implementation owns the thread identity stored here.
    void* owner_context;
    // Configuration
    VjVMConfig config;        // VM configuration

    // Execution state
    VjStack stack;            // Value and call stacks
    VjGlobalsTable globals;   // Global variables
    VjNativeRegistry natives; // Native functions

    // Loaded modules
    BCModule** modules;       // Array of loaded modules
    size_t module_count;      // Number of loaded modules
    size_t module_capacity;   // Allocated capacity
    VjModuleConstantCache* constant_caches;
    size_t constant_cache_count;
    size_t constant_cache_capacity;
    // Opaque VM-owned function identity index used by lazy global lookup.
    void* function_identity_index;

    // Stable framework object property names are VM-owned metadata, not
    // request-owned values. The HTTP dispatcher reuses these names for every
    // Request/route object and the GC marks them as roots.
    VjString* http_request_field_names[19];
    uint32_t http_request_type_id;
    VjString* http_response_field_names[6];
    uint32_t http_response_type_id;
    VjString* http_route_field_names[3];

    // Current execution context
    BCModule* current_module; // Currently executing module
    uint8_t* ip;              // Instruction pointer
    bool halt_requested;      // External cooperative halt request

    // Re-entrant call control
    bool stop_at_frame_depth;   // Stop interpreter when call stack reaches target depth
    size_t target_frame_depth;  // Frame depth to stop at for nested calls

    // Error handling
    VjResult last_error;      // Last error code
    char* error_message;      // Last error message
    size_t error_line;        // Line number of error

    // Exception handling
    VjExceptionFrame* exception_stack; // Stack of exception handlers
    VjRuntimeException* current_exception; // Current pending exception
    bool has_exception;       // Exception pending flag

    // Defer handling
    VjDeferFrame* defer_stack; // Stack of deferred statements (LIFO)

    // Statistics
    size_t instructions_executed;  // Total instructions executed
    size_t bytes_allocated;        // Current bytes allocated
    size_t gc_collections;         // Number of GC runs

    // GC state
    void* gc_heap;            // Opaque VM-owned managed-heap state
    bool gc_enabled;          // GC enabled flag
    size_t gc_next_threshold; // Next GC trigger point
    uint64_t gc_total_time_us; // Total VM GC pause time
    uint64_t gc_max_time_us;   // Maximum VM GC pause
    size_t gc_pause_buckets[8]; // <10us, <50us, <100us, <500us, <1ms, <5ms, <10ms, >=10ms
    // Scratch for normalized baseline and generic stack-root windows. Capacity
    // is prepared before publishing baseline activations; collection falls
    // back to conservative root enumeration if the scratch is unavailable.
    void* gc_root_windows;
    size_t gc_root_window_capacity;
    void* gc_root_frame_points;
    size_t gc_root_frame_point_capacity;
    size_t active_baseline_frame_depth;
    bool gc_root_scan_diagnostics_enabled;
    uint64_t gc_root_plan_collections;
    uint64_t gc_root_fallback_collections;
    uint64_t gc_root_slots_classified;
    uint64_t gc_root_windows_normalized;
    VjValue* returned_roots;  // Heap values returned through the host-call API
    uint64_t* returned_root_ids;
    uint64_t next_returned_root_id;
    size_t returned_root_count;
    size_t returned_root_capacity;
    size_t* returned_root_bucket_heads;
    size_t returned_root_bucket_capacity;
    size_t* returned_root_next;
    size_t* returned_root_prev;

    // Diagnostic-only native-result attribution, updated only when the VM
    // statistics file is enabled.
    struct VjNativeResultDiagnosticCounts {
        uint64_t calls;
        uint64_t promise_returns;
        uint64_t promise_returns_with_root_growth;
        uint64_t returned_root_growth;
    };
    struct VjNativeResultDiagnostics {
        VjNativeResultDiagnosticCounts by_tier[4];
        VjNativeResultDiagnosticCounts value_dispatch_by_tier[4];
    } native_result_diagnostics;
    FILE* native_result_root_trace_file;

    // Debug/profiling
    bool debug_mode;          // Debug mode enabled
    bool trace_mode;          // Trace mode enabled
    bool profiling_mode;      // Profiling enabled
    struct VjDebugger* debugger; // Attached debugger (NULL when detached)
    VjMemProfiler* allocation_profiler; // Optional allocation-site profiler
    size_t debug_instruction_budget; // 0 = unlimited; used by single-step
    size_t debug_budget_executed;    // Instructions executed toward budget

    // Optional L5 execution quotas. Zero disables the corresponding quota;
    // ordinary VM callers do not set these fields.
    size_t l5_memory_budget;
    size_t l5_memory_baseline;
    VjValueAllocationMeter l5_allocation_meter;
    uint64_t l5_allocation_budget;
    uint64_t l5_deadline_ns;
    uint32_t l5_limit_reason; // 1 = memory, 2 = wall time, 3 = revoke, 4 = allocation count
    void* l5_revoke_flag;     // points to host-owned atomic<bool>, when configured

    // Opaque owner-thread task bridge state. The bridge is drained only
    // through vj_vm_task_pump() on the VM's owning thread.
    void* task_runtime;

    // Opt-in VM-owned native tier state. Null unless VJ_VM_NATIVE_TIER=1.
    VjNativeTierState* native_tier_state;
    VjMidTierState* mid_tier_state;
    uint64_t execution_generation;
    uint64_t mid_tier_dependency_generation;
    bool native_tier_enabled;
    bool baseline_tier_enabled; // Enabled by default; VJ_VM_BASELINE_TIER=0 opts out.
    bool baseline_call_feedback_enabled; // Default on; env opt-out is diagnostic only.
    bool baseline_child_plans_enabled; // Default on; env opt-out is diagnostic only.
    bool baseline_function_value_bridge_enabled; // Default on; env opt-out is diagnostic only.
    bool baseline_native_forwarding_enabled; // Default on; env opt-out is diagnostic only.
    bool baseline_wide_calls_enabled; // Default on; env opt-out is diagnostic only.
    bool startup_execution; // Initial entry turn; admits first-use baseline children when enabled.
    bool mid_tier_enabled; // Enabled by default; VJ_VM_MID_TIER=0 opts out.
    // Owner-thread admission budget for one real transport request. This is
    // intentionally separate from the VM-global compiler queue: a busy
    // listener must not turn every cold helper into an optimizing job.
    bool mid_tier_request_scoped;
    bool mid_tier_request_window_active;
    uint32_t mid_tier_request_window_remaining;
    uint32_t mid_tier_request_window_admissions;
    uint32_t request_handler_scope_depth;
    bool request_handler_target_recorded;
    VjFunction* request_handler_target_function;
    uint32_t mid_tier_request_window_handler_reservation;
    VjRuntimeFeedbackManager* runtime_profile_manager; // Lazily allocated feedback-vector owner.
    bool profiling_linked_call_binding;
    ShapeRegistry* shape_registry; // Hidden-class owner for primary VjObject layouts.
    Shape* http_request_shape; // Shared hidden class for transport-owned Request frames.
    Shape* http_response_shape; // Shared hidden class for transport-owned Response frames.
    VjBaselineFrame* active_baseline_frame;
    uint64_t baseline_generic_child_frame_count;

    // Language `await` mid-activation park request. Set by std.task.waitFor
    // when an unbounded wait can suspend the active VM task instead of
    // cooperatively blocking the current activation.
    bool await_suspend_requested;
    VjFuture* await_suspend_future;



    // Lazy immutable JSON node names, rooted for this VM's entire lifetime.
    VjString* json_node_type_names[7];
    VjString* json_value_type_names[VJ_VM_JSON_VALUE_TYPE_NAME_CAPACITY];
    // Lazy immutable empty result for standard-library string reads, rooted for
    // this VM's entire lifetime. It is safe to share because VJ strings are
    // immutable; JSON and database string accessors use the same value.
    VjString* json_empty_string_cache;
    // Lazy immutable short integer text, rooted for this VM's entire lifetime.
    // The bounded signed range covers common status codes, counters, and
    // sentinel values while keeping the per-VM fixed cache small. Other
    // repeated integers use the adaptive VM-local cache below.
    VjString* integer_string_cache[256];
    // Bounded adaptive cache for repeated integer values outside the fixed
    // small-integer range. Entries are VM-local and replaced round-robin.
    VjIntegerStringValueCacheEntry integer_string_value_cache[
        VJ_VM_INTEGER_STRING_VALUE_CACHE_CAPACITY];
    uint32_t integer_string_value_cache_cursor;
    // Lazy immutable substring results: all byte values plus empty at 256.
    // Bounded per VM; retained across reset and released at VM destruction.
    VjString* substring_short_results[257];
    // Bounded immutable multi-byte substring results. Keys are copied bytes so
    // equal slices can share results without retaining source strings.
    VjStringSubstringCacheEntry string_substring_cache[VJ_VM_STRING_SUBSTRING_CACHE_CAPACITY];
    uint32_t string_substring_cache_cursor;
    // Bounded immutable trimmed results. Keys are copied bytes so equal
    // trimmed values can share results without retaining source strings.
    VjStringTrimCacheEntry string_trim_cache[VJ_VM_STRING_TRIM_CACHE_CAPACITY];
    uint32_t string_trim_cache_cursor;
    // Bounded immutable text values returned by the VM database adapter.
    // Keys are copied into fixed storage; cached VJ strings remain GC roots.
    VjDbStringCacheEntry db_string_cache[VJ_VM_DB_STRING_CACHE_CAPACITY];
    uint32_t db_string_cache_cursor;
    // Bounded immutable text values copied from yyjson-backed JSON scalars.
    // Keys are copied so no borrowed parser storage escapes its JSON wrapper.
    VjJsonStringCacheEntry json_string_cache[VJ_VM_JSON_STRING_CACHE_CAPACITY];
    uint32_t json_string_cache_cursor;
    // Immutable JSON key text, never arrays or borrowed JSON storage. Direct
    // replacement bounds retention; strings longer than 128 bytes bypass it.
    VjString* json_key_texts[256];
    // Bounded immutable ASCII lower-case results. Keys are copied into the
    // fixed entry so equal request strings can share results without retaining
    // request-owned VJString objects. Results are rooted for VM lifetime.
    VjStringLowerCacheEntry string_lower_cache[VJ_VM_STRING_LOWER_CACHE_CAPACITY];
    uint32_t string_lower_cache_cursor;

};

struct VjVMTaskError;

/** One-shot failure points for deterministic VM task-boundary testing. */
enum VjVMTaskFailurePoint {
    VJ_VM_TASK_FAILURE_NONE = 0,
    VJ_VM_TASK_FAILURE_PROMISE,
    VJ_VM_TASK_FAILURE_CALL_RECORD,
    VJ_VM_TASK_FAILURE_CALLABLE,
    VJ_VM_TASK_FAILURE_CALLEE_ROOT,
    VJ_VM_TASK_FAILURE_ARGUMENT_ROOT,
    VJ_VM_TASK_FAILURE_TRANSPORT,
    VJ_VM_TASK_FAILURE_EXECUTOR_CLOSED,
    VJ_VM_TASK_FAILURE_HANDLE,
};

// ============================================================================
// VM Lifecycle
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Poll the attached debugger before executing the next instruction.
 * Returns true when the interpreter should pause and return to the host.
 */
bool vj_vm_debug_should_pause(VjVM* vm);

/** True when the attached debugger has paused execution. */
bool vj_vm_debug_is_paused(VjVM* vm);

/**
 * Consume a pending uncaught-exception stop so resume terminates instead of
 * continuing past the throw site.
 */
bool vj_vm_debug_take_pending_uncaught(VjVM* vm);

/**
 * Set up the VM entry frame/IP for `main` / `__vj_init` without executing.
 * Used by the debugger for break-on-entry before the first continue/step.
 */
bool vj_vm_prepare_entry(VjVM* vm);

/**
 * Create a new VM instance.
 * @return New VM, or NULL on failure
 */
VjVM* vj_vm_create(void);

/**
 * Create a VM with custom configuration.
 * @param config VM configuration
 * @return New VM, or NULL on failure
 */
VJ_API VjVM* vj_vm_create_with_config(VjVMConfig* config);

/**
 * Destroy a VM instance and free all resources.
 * @param vm VM to destroy
 */
VJ_API void vj_vm_destroy(VjVM* vm);

/**
 * Return the VM currently executing a native function on this thread.
 *
 * The value is valid only during the native call. Native functions that need
 * VM-owned scheduling or diagnostics must use this owner context instead of
 * storing a process-global VM pointer.
 */
VjVM* vj_vm_current(void);

/**
 * Reset VM to initial state.
 * Cancels queued mid-tier compilations, waits for in-flight ones, and
 * discards their old-generation results before returning. The worker pool is
 * retained for reuse. This is an owner-thread lifecycle operation, not a
 * concurrent module-unload API; loaded-module ownership rules still apply.
 * @param vm VM to reset
 */
void vj_vm_reset(VjVM* vm);

/**
 * Cooperatively request that the VM stop execution.
 *
 * The interpreter checks this flag between instructions and returns
 * VJ_RESULT_HALTED once the current native call unwinds.
 */
void vj_vm_request_halt(VjVM* vm);

/**
 * Check whether a cooperative halt has been requested.
 */
bool vj_vm_is_halt_requested(const VjVM* vm);

// ============================================================================
// Module Loading
// ============================================================================

/**
 * Load a bytecode module into the VM.
 * The VM retains one module reference until VM destruction. The caller
 * may release its own reference after this call succeeds. A module with a
 * process-local code relocation callback may be attached to only one live VM.
 * @param vm The VM
 * @param module Module to load
 * @return Result code
 */
VJ_API VjResult vj_vm_load_module(VjVM* vm, BCModule* module);

/**
 * Select one already-loaded module as the executable entry image.
 * Dependency images may be loaded first so the entry image owns any final
 * symbol overrides without making load order implicitly choose the program.
 */
VJ_API VjResult vj_vm_select_entry_module(VjVM* vm, BCModule* module);

/**
 * Load a bytecode module from file.
 * @param vm The VM
 * @param filename Path to bytecode file
 * @return Result code
 */
VjResult vj_vm_load_file(VjVM* vm, const char* filename);

/**
 * Load a bytecode module from memory.
 * @param vm The VM
 * @param data Bytecode data
 * @param size Data size
 * @return Result code
 */
VjResult vj_vm_load_bytes(VjVM* vm, const uint8_t* data, size_t size);

// ============================================================================
// Execution
// ============================================================================

/**
 * Run the loaded bytecode.
 * Executes from the entry point (main function or top-level code).
 * @param vm The VM
 * @return Result code
 */
VJ_API VjResult vj_vm_run(VjVM* vm);

/**
 * Execute a single instruction.
 * @param vm The VM
 * @return Result code
 */
VJ_API VjResult vj_vm_step(VjVM* vm);

/**
 * Call a function by name.
 * @param vm The VM
 * @param name Function name
 * @param args Arguments array
 * @param arg_count Number of arguments
 * @param result Output parameter for return value
 * @return Result code
 */
VJ_API VjResult vj_vm_call(VjVM* vm, const char* name, VjValue* args, int arg_count, VjValue* result);

/**
 * Call a function value.
 * @param vm The VM
 * @param callee Function or closure value
 * @param args Arguments array
 * @param arg_count Number of arguments
 * @param result Output parameter for return value
 * @return Result code
 */
VjResult vj_vm_call_value(VjVM* vm, VjValue callee, VjValue* args, int arg_count, VjValue* result);

/**
 * Submit a VJ callable to the VM-owned task bridge.
 *
 * The native task runtime transports the call record but never invokes the
 * callable. The returned future is completed by vj_vm_task_pump() on the VM
 * owner's thread. Heap-backed results are rejected until the VM task GC
 * ownership contract is complete.
 *
 * `callee` and `args` are borrowed only for this submission call. Before the
 * call is admitted, the VM copies their value words into an owned task record
 * and roots managed values there. That record owns those roots until the task
 * settles, is cancelled, or is discarded during VM teardown. The returned
 * future transfers one shared observation reference to the caller; the
 * caller must release it or place it in `vj::FutureGuard`.
 */
VjFuture* vj_vm_task_submit(VjVM* vm, VjValue callee,
                            const VjValue* args, int arg_count);

/** Optional submit flags for cancel/resource policy and async activation. */
struct VjVMTaskSubmitOptions {
    bool close_on_cancel;
    // Run the initial callable activation from the VM owner's ready queue
    // without a native executor transport hop. This is reserved for
    // Promise-returning async bodies; ordinary std.task submissions keep the
    // executor transport semantics.
    bool owner_activation;
    // Explicit request response ownership for compiler-created async bodies.
    // This must travel with the task record; relying on a thread-local sink
    // is unsafe across native call boundaries and owner-queue admission.
    vj::runtime::VjHttpResponseSink* response_sink;
};

VjFuture* vj_vm_task_submit_opts(VjVM* vm, VjValue callee, const VjValue* args,
                                 int arg_count,
                                 const VjVMTaskSubmitOptions* options);

/** Attach registered closable files to a task handle for closeOnCancel. */
bool vj_task_set_close_on_cancel_files(VjTaskObject* task, bool close_on_cancel,
                                       const VjValue* files, size_t file_count);

/** Apply closeOnCancel policy once (idempotent). */
void vj_task_apply_close_on_cancel(VjTaskObject* task);

/** Execute pending owner-thread task calls; zero means drain all available. */
size_t vj_vm_task_pump(VjVM* vm, size_t max_tasks);
/** Start one owner-activation task directly after its completion hook is installed. */
bool vj_vm_task_start_owner_activation(VjVM* vm, VjFuture* future);

/** True when an owner VM has a task continuation ready for its next checkpoint. */
bool vj_vm_task_has_pending(const VjVM* vm);

/**
 * True when the current native call is inside an active VM task activation
 * that can park across language `await` (unbounded waitFor).
 */
bool vj_vm_can_await_suspend(const VjVM* vm);

/**
 * Request that the interpreter park the active VM task after the current
 * native returns. `future` is retained until park consumes it.
 */
bool vj_vm_request_await_suspend(VjVM* vm, VjFuture* future);

/** Return whether the calling thread owns the VM task bridge. */
bool vj_vm_task_is_owner_thread(const VjVM* vm);

/** Inject one one-shot failure into the next matching task operation. */
void vj_vm_task_fail_next(VjVM* vm, VjVMTaskFailurePoint point);
bool vj_vm_task_consume_failure(VjVM* vm, VjVMTaskFailurePoint point);

/** Inspect a rejected VM task error returned through VjFuture::error. */
VjResult vj_vm_task_error_result(const void* error);
const char* vj_vm_task_error_message(const void* error);
bool vj_vm_task_error_has_value(const void* error);
bool vj_vm_task_error_value(const void* error, VjValue* out_value);

/** Build a task-bridge error carrying a Promise rejection reason for await park. */
void* vj_vm_make_await_reject_error(VjVM* vm, VjValue reason);

/**
 * Release one heap-backed value returned by vj_vm_call() or
 * vj_vm_call_value(). Values transferred into the VM with vj_vm_push() are
 * released automatically; host code that keeps the result outside the VM
 * must call this function when it is finished with the value.
 */
void vj_vm_release_returned_value(VjVM* vm, VjValue value);

// ============================================================================
// Global Variables
// ============================================================================

/**
 * Define a global variable.
 * @param vm The VM
 * @param name Variable name
 * @param value Initial value
 * @return true on success
 */
VJ_API bool vj_vm_define_global(VjVM* vm, const char* name, VjValue value);

/**
 * Get a global variable.
 * @param vm The VM
 * @param name Variable name
 * @param value Output parameter for value
 * @return true if found
 */
VJ_API bool vj_vm_get_global(VjVM* vm, const char* name, VjValue* value);

/**
 * Set a global variable.
 * @param vm The VM
 * @param name Variable name
 * @param value New value
 * @return true if variable exists and was set
 */
VJ_API bool vj_vm_set_global(VjVM* vm, const char* name, VjValue value);

// ============================================================================
// Native Functions
// ============================================================================

/**
 * Register a native function.
 * @param vm The VM
 * @param name Function name
 * @param function Function pointer
 * @param arity Expected argument count (-1 for variadic)
 * @return true on success
 */
bool vj_vm_register_native(VjVM* vm, const char* name, VjNativeFn* function, int arity);

/**
 * Register a native function with an explicit task-suspension capability.
 * @param vm The VM
 * @param name Function name
 * @param function Function pointer
 * @param arity Expected argument count (-1 for variadic)
 * @param may_suspend Whether the native may park the active VM task
 * @return true on success
 */
bool vj_vm_register_native_ex(VjVM* vm, const char* name,
                              VjNativeFn* function, int arity,
                              bool may_suspend);

/**
 * Register standard library functions.
 * @param vm The VM
 * @return true on success
 */
bool vj_vm_register_stdlib(VjVM* vm);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * Get the last error code.
 * @param vm The VM
 * @return Last error code
 */
VjResult vj_vm_get_error(VjVM* vm);

/**
 * Get the last error message.
 * @param vm The VM
 * @return Error message (do not free)
 */
const char* vj_vm_get_error_message(VjVM* vm);

/**
 * Clear error state.
 * @param vm The VM
 */
void vj_vm_clear_error(VjVM* vm);

/**
 * Set a runtime error.
 * @param vm The VM
 * @param code Error code
 * @param format Error message format
 * @param ... Format arguments
 */
void vj_vm_runtime_error(VjVM* vm, VjResult code, const char* format, ...);

// ============================================================================
// Garbage Collection
// ============================================================================

/**
 * Trigger garbage collection.
 * @param vm The VM
 */
void vj_vm_collect_garbage(VjVM* vm);

/**
 * Collect when the VM allocation threshold has been reached.
 *
 * This is the execution-safe entrypoint used by the interpreter loop. It is
 * a no-op when GC is disabled or the configured threshold is not reached.
 */
void vj_vm_maybe_collect_garbage(VjVM* vm);

/**
 * Enable or disable GC.
 * @param vm The VM
 * @param enabled Whether to enable GC
 */
void vj_vm_gc_enable(VjVM* vm, bool enabled);

// ============================================================================
// Stack Access
// ============================================================================

/**
 * Push a value onto the stack.
 * @param vm The VM
 * @param value Value to push
 * @return true on success
 */
bool vj_vm_push(VjVM* vm, VjValue value);

/**
 * Pop a value from the stack.
 * @param vm The VM
 * @return Popped value
 */
VjValue vj_vm_pop(VjVM* vm);

/**
 * Peek at stack value.
 * @param vm The VM
 * @param distance Distance from top
 * @return Value at position
 */
VjValue vj_vm_peek(VjVM* vm, size_t distance);

// ============================================================================
// Debug and Profiling
// ============================================================================

/**
 * VM statistics.
 */
struct VjVMStats {
    size_t instructions_executed;
    size_t bytes_allocated;
    size_t gc_collections;
    size_t max_stack_depth;
    size_t max_call_depth;
    size_t modules_loaded;
    size_t globals_defined;
    size_t natives_registered;
    uint64_t gc_total_time_us;
    uint64_t gc_max_time_us;
    size_t gc_pause_buckets[8];
};

/**
 * Get VM statistics.
 * @param vm The VM
 * @param stats Output statistics
 */
VJ_API void vj_vm_get_stats(VjVM* vm, VjVMStats* stats);

/**
 * Print VM statistics.
 * @param vm The VM
 */
void vj_vm_print_stats(VjVM* vm);

/**
 * Enable instruction tracing.
 * @param vm The VM
 * @param enabled Whether to enable tracing
 */
void vj_vm_enable_tracing(VjVM* vm, bool enabled);

/**
 * Print current stack state.
 * @param vm The VM
 */
void vj_vm_print_stack(VjVM* vm);

/**
 * Disassemble current instruction.
 * @param vm The VM
 */
void vj_vm_disassemble_instruction(VjVM* vm);

// ============================================================================
// Exception Handling
// ============================================================================

/**
 * Push an exception handler frame.
 * @param vm The VM
 * @param catch_ip IP address of catch handler (NULL if no catch)
 * @param finally_ip IP address of finally block (NULL if no finally)
 * @return true on success
 */
bool vj_vm_push_exception_handler(VjVM* vm, uint8_t* catch_ip, uint8_t* finally_ip);

/**
 * Pop an exception handler frame.
 * @param vm The VM
 * @return Popped handler frame (caller should free)
 */
VjExceptionFrame* vj_vm_pop_exception_handler(VjVM* vm);

/**
 * Throw an exception in the VM.
 * @param vm The VM
 * @param type Exception type
 * @param message Error message
 * @return VJ_RESULT_EXCEPTION if handler found, otherwise propagated error
 */
VjResult vj_vm_throw(VjVM* vm, int type, const char* message);
VjResult vj_vm_throw_value(VjVM* vm, int type, const char* message, VjValue value);

/**
 * Throw a formatted exception.
 * @param vm The VM
 * @param type Exception type
 * @param format Printf-style format
 * @param ... Format arguments
 * @return VJ_RESULT_EXCEPTION if handler found
 */
VjResult vj_vm_throwf(VjVM* vm, int type, const char* format, ...);

/**
 * Complete finally block execution.
 * Called at BC_FINALLY_END to determine if exception should be rethrown
 * or if execution should continue to catch handler.
 * @param vm The VM
 * @return VJ_RESULT_OK for normal continuation, VJ_RESULT_EXCEPTION to continue unwinding
 */
VjResult vj_vm_finally_complete(VjVM* vm);

/**
 * Check if an exception is pending.
 * @param vm The VM
 * @return true if exception is pending
 */
bool vj_vm_has_exception(VjVM* vm);

/**
 * Get current exception.
 * @param vm The VM
 * @return Current exception or NULL
 */
VjRuntimeException* vj_vm_get_exception(VjVM* vm);

/**
 * Clear current exception.
 * @param vm The VM
 */
void vj_vm_clear_exception(VjVM* vm);

/**
 * Free a runtime exception.
 * @param ex Exception to free
 */
void vj_runtime_exception_free(VjRuntimeException* ex);

/**
 * Create an exception value for the stack.
 * @param type Exception type
 * @param message Error message
 * @return Exception as VjValue
 */
VjValue vj_exception_value(int type, const char* message);
VjValue vj_exception_value_with_payload(int type, const char* message, VjValue value,
                                         bool value_valid);

// ============================================================================
// Convenience Macros
// ============================================================================

/** Check if result is success */
#define VJ_OK(result) ((result) == VJ_RESULT_OK)

/** Check if result is error */
#define VJ_ERROR(result) ((result) != VJ_RESULT_OK)

/** Get result name as string */
const char* vj_result_name(VjResult result);

// ============================================================================
// FFI Integration
// ============================================================================

// Forward declaration
struct FFIContext;

/**
 * Get the FFI context for a VM.
 * Creates one if it doesn't exist.
 * @param vm The VM
 * @return FFI context or NULL on error
 */
struct FFIContext* vj_vm_get_ffi(VjVM* vm);

/**
 * Load a dynamic library and register its functions.
 * @param vm The VM
 * @param path Path to the library
 * @param prefix Prefix for registered functions (can be NULL)
 * @return VJ_RESULT_OK on success
 */
VjResult vj_vm_load_library(VjVM* vm, const char* path, const char* prefix);

/**
 * Bind a C function from a loaded library.
 * @param vm The VM
 * @param lib_path Library path (must be loaded)
 * @param func_name C function name
 * @param signature Function signature (e.g., "int(int, int)")
 * @param vj_name Name to use in VJ (NULL = use func_name)
 * @return VJ_RESULT_OK on success
 */
VjResult vj_vm_bind_function(VjVM* vm,
                             const char* lib_path,
                             const char* func_name,
                             const char* signature,
                             const char* vj_name);

// ============================================================================
// Network Server Lifecycle
// ============================================================================

/**
 * Check if any network servers are still active.
 * @return true if at least one server is listening
 */
VJ_API bool vj_net_has_active_servers(void);

/**
 * Poll all active network servers for events.
 * @param timeout_ms Poll timeout in milliseconds
 * @return Number of active servers
 */
VJ_API int vj_net_poll_active_servers(int timeout_ms);

/**
 * Stop all active network servers and free resources.
 */
VJ_API void vj_net_stop_all_servers(void);

/** Start an owner-thread request window for bounded tier-up admission. */
VJ_API void vj_vm_begin_request_window(VjVM* vm, uint32_t admission_budget);

/** Restrict optimizing admission to explicit owner-thread request windows. */
VJ_API void vj_vm_set_request_scoped_tiering(VjVM* vm, bool enabled);

/** Finish the current owner-thread request window. */
VJ_API void vj_vm_end_request_window(VjVM* vm);

/** Reserve one tier-up admission in the current request window. */
VJ_API bool vj_vm_admit_request_window_tier_up(VjVM* vm);

/** Begin a scope containing exactly one route-selected direct handler call. */
VJ_API void vj_vm_begin_request_handler_scope(VjVM* vm);

/** Finish the route-selected direct handler scope. */
VJ_API void vj_vm_end_request_handler_scope(VjVM* vm);

/** Record a managed function selected as a direct handler in the active request window. */
VJ_API void vj_vm_record_request_dispatch(VjVM* vm, VjClosure* closure);
/** Record a function or closure value selected by generated native dispatch. */
VJ_API void vj_vm_record_request_dispatch_value_impl(int64_t callable_bits);


#ifdef __cplusplus
}  // extern "C"
#endif

#endif /* VJ_VM_H */
