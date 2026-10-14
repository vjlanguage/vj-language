// Garbage Collector for vjlanguage runtime
// Implements a basic mark-sweep garbage collector

#ifndef VJ_GC_HPP
#define VJ_GC_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Object Types
// ============================================================================

// Type tags for GC-managed objects
enum GCType {
    GC_TYPE_STRING,       // String object
    GC_TYPE_ARRAY,        // Array object
    GC_TYPE_OBJECT,       // User-defined object/struct
    GC_TYPE_FUNCTION,     // Function closure
    GC_TYPE_UPVALUE,      // Captured variable
    GC_TYPE_CLASS,        // Class definition
    GC_TYPE_INSTANCE,     // Class instance
    GC_TYPE_MAP,          // Map/dictionary
    GC_TYPE_NATIVE,       // Native function or resource
    GC_TYPE_COUNT         // Number of types
};

// ============================================================================
// GC Object Header
// ============================================================================

// Every GC-managed object starts with this header
struct GCObject {
    struct GCObject* next;   // Next object in allocation list
    GCType type;             // Object type tag
    bool marked;             // Mark bit for mark-sweep
    uint8_t flags;           // Additional flags
    uint32_t size;           // Size of the object (including header)
};

// Object flags
#define GC_FLAG_NONE       0x00
#define GC_FLAG_PINNED     0x01  // Object cannot be collected
#define GC_FLAG_FINALIZER  0x02  // Object has a finalizer
#define GC_FLAG_WEAK       0x04  // Weak reference (for future use)

// ============================================================================
// GC Configuration
// ============================================================================

struct GCConfig {
    size_t initial_heap_size;     // Initial heap size (bytes)
    size_t max_heap_size;         // Maximum heap size (0 = unlimited)
    size_t gc_threshold;          // Trigger GC when allocated bytes exceed this
    float growth_factor;          // Heap growth factor after GC (e.g., 2.0)
    bool stress_mode;             // Run GC on every allocation (for testing)
    bool log_gc;                  // Log GC operations
    
    // Incremental collection settings
    bool incremental_enabled;     // Enable incremental collection
    size_t incremental_step_size; // Objects to process per incremental step
    size_t incremental_time_budget_us; // Max microseconds per incremental step (0 = unlimited)
};

// Default configuration
extern const GCConfig GC_DEFAULT_CONFIG;

// ============================================================================
// GC Statistics
// ============================================================================

struct GCStats {
    size_t total_allocated;       // Total bytes allocated
    size_t total_freed;           // Total bytes freed by GC
    size_t current_heap_size;     // Current heap usage
    size_t peak_heap_size;        // Peak heap usage
    size_t gc_count;              // Number of GC cycles run
    size_t objects_allocated;     // Total objects allocated
    size_t objects_freed;         // Total objects freed
    size_t live_objects;          // Currently live objects
    uint64_t total_gc_time_us;    // Total time spent in GC (microseconds)
    uint64_t last_gc_time_us;     // Time of last GC cycle (microseconds)
    
    // Incremental collection stats
    size_t incremental_steps;     // Number of incremental steps taken
    size_t incremental_cycles;    // Number of incremental GC cycles completed
    uint64_t total_incremental_time_us; // Total time in incremental steps
    size_t write_barrier_hits;    // Number of write barrier triggers
};

// ============================================================================
// Root Set Management
// ============================================================================

// Root types for the root set
enum GCRootType {
    GC_ROOT_STACK,        // Stack root (local variable)
    GC_ROOT_GLOBAL,       // Global variable
    GC_ROOT_TEMP,         // Temporary root (for C code)
};

// A root entry pointing to a GC object
struct GCRoot {
    GCObject** location;       // Pointer to the object pointer
    GCRootType type;           // Type of root
    struct GCRoot* next;       // Next root in list
    const char* name;          // Debug name (optional)
};

// ============================================================================
// Incremental Collection State
// ============================================================================

// Phases of incremental garbage collection
enum GCPhase {
    GC_PHASE_IDLE,        // No collection in progress
    GC_PHASE_MARK_ROOTS,  // Marking root objects
    GC_PHASE_MARK,        // Incremental marking (tracing gray objects)
    GC_PHASE_SWEEP,       // Incremental sweeping
    GC_PHASE_FINALIZE,    // Running finalizers
};

// ============================================================================
// Garbage Collector
// ============================================================================

// Forward declaration
struct GC;
struct GC;

// Finalizer callback - called before object is freed
using GCFinalizer = void(GC* gc, GCObject* object);

// Mark callback - for custom object types to mark their references
using GCMarkCallback = void(GC* gc, GCObject* object);

// The garbage collector
struct GC {
    GCObject* objects;            // Head of allocation list
    GCRoot* roots;                // Root set
    GCConfig config;              // Configuration
    GCStats stats;                // Statistics
    
    // Mark callbacks for each type
    GCMarkCallback* mark_callbacks[GC_TYPE_COUNT];
    
    // Finalizers for each type
    GCFinalizer* finalizers[GC_TYPE_COUNT];
    
    // Gray stack for tri-color marking (for iterative marking)
    GCObject** gray_stack;
    size_t gray_capacity;
    size_t gray_count;
    
    // State
    bool collecting;              // Currently running GC
    size_t next_gc;               // Bytes until next GC
    
    // Incremental collection state
    GCPhase phase;                // Current incremental phase
    GCObject* sweep_cursor;       // Current position in sweep phase
    GCObject** sweep_prev;        // Previous pointer for unlinking during sweep
    uint64_t cycle_start_time;    // Start time of current GC cycle
    size_t objects_marked;        // Objects marked in current cycle
    size_t objects_swept;         // Objects swept in current cycle
    bool needs_barrier;           // Write barrier is active
};

// ============================================================================
// GC Lifecycle
// ============================================================================

// Create a new garbage collector with configuration
GC* gc_create(const GCConfig* config);

// Create with default configuration
GC* gc_create_default(void);

// Destroy the garbage collector and free all objects
void gc_destroy(GC* gc);

// ============================================================================
// Object Allocation
// ============================================================================

// Allocate a new GC-managed object
// Returns NULL on allocation failure
void* gc_alloc(GC* gc, GCType type, size_t size);

// Allocate with specific flags
void* gc_alloc_flags(GC* gc, GCType type, size_t size, uint8_t flags);

// Reallocate an object (for resizable objects like arrays)
void* gc_realloc(GC* gc, void* ptr, size_t old_size, size_t new_size);

// Get the GCObject header from a pointer to object data
GCObject* gc_get_header(void* ptr);

// Get object data from a GCObject header
void* gc_get_data(GCObject* obj);

// ============================================================================
// Root Set Management
// ============================================================================

// Push a temporary root (must be balanced with gc_pop_root)
void gc_push_root(GC* gc, GCObject** location, const char* name);

// Pop the most recent temporary root
void gc_pop_root(GC* gc);

// Add a global/permanent root
GCRoot* gc_add_root(GC* gc, GCObject** location, GCRootType type, const char* name);

// Remove a root
void gc_remove_root(GC* gc, GCRoot* root);

// ============================================================================
// Garbage Collection
// ============================================================================

// Trigger a garbage collection cycle (stop-the-world)
void gc_collect(GC* gc);

// Check if GC should run and collect if needed
void gc_maybe_collect(GC* gc);

// Mark an object as reachable (used by mark callbacks)
void gc_mark_object(GC* gc, GCObject* object);

// Mark a value (convenience for marking nullable pointers)
void gc_mark_value(GC* gc, void* ptr);

// ============================================================================
// Incremental Collection
// ============================================================================

// Start an incremental GC cycle
// Returns true if cycle was started, false if already in progress
bool gc_start_incremental(GC* gc);

// Perform one step of incremental collection
// Returns true if more work remains, false if cycle is complete
bool gc_step(GC* gc);

// Perform incremental work for up to the configured time budget
// Returns true if more work remains
bool gc_step_timed(GC* gc);

// Complete any in-progress incremental cycle immediately (stop-the-world)
void gc_finish_cycle(GC* gc);

// Check if an incremental cycle is in progress
bool gc_is_collecting(const GC* gc);

// Get current GC phase
GCPhase gc_get_phase(const GC* gc);

// Get phase name as string
const char* gc_phase_name(GCPhase phase);

// Write barrier - must be called when a reference is written to a black object
// This is required for correctness during incremental marking
void gc_write_barrier(GC* gc, GCObject* parent, GCObject* child);

// ============================================================================
// Type Registration
// ============================================================================

// Register a mark callback for a type (for marking references)
void gc_register_mark_callback(GC* gc, GCType type, GCMarkCallback* callback);

// Register a finalizer for a type
void gc_register_finalizer(GC* gc, GCType type, GCFinalizer* finalizer);

// ============================================================================
// Object Properties
// ============================================================================

// Pin an object (prevent collection)
void gc_pin(GCObject* object);

// Unpin an object
void gc_unpin(GCObject* object);

// Check if object is pinned
bool gc_is_pinned(const GCObject* object);

// Get object type
GCType gc_get_type(const GCObject* object);

// Get object size
size_t gc_get_size(const GCObject* object);

// ============================================================================
// Statistics and Debugging
// ============================================================================

// Get current statistics
GCStats gc_get_stats(const GC* gc);

// Reset statistics
void gc_reset_stats(GC* gc);

// Print statistics to stdout
void gc_print_stats(const GC* gc);

// Dump all objects (for debugging)
void gc_dump_objects(const GC* gc);

// Get type name as string
const char* gc_type_name(GCType type);

// ============================================================================
// Stress Testing
// ============================================================================

// Enable stress mode (GC on every allocation)
void gc_enable_stress(GC* gc);

// Disable stress mode
void gc_disable_stress(GC* gc);

// Enable GC logging
void gc_enable_logging(GC* gc);

// Disable GC logging
void gc_disable_logging(GC* gc);

#endif // VJ_GC_H
