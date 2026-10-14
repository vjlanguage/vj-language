// Generational Garbage Collector for VJ Language
// Implements a two-generation collector with nursery, card table, and promotion

#ifndef VJ_GEN_GC_HPP
#define VJ_GEN_GC_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "vj/gc.hpp"

// ============================================================================
// Constants
// ============================================================================

#define GEN_GC_NURSERY_SIZE       ((size_t)2 * 1024 * 1024)   // 2 MB nursery
#define GEN_GC_CARD_SIZE          512                  // 512 bytes per card
#define GEN_GC_PROMOTION_AGE      3                    // Promote after 3 minor GCs
#define GEN_GC_LARGE_OBJECT_SIZE  ((size_t)32 * 1024)         // Objects > 32KB go to old gen
#define GEN_GC_MAX_ROOTS          1024                 // Max remembered set size

// ============================================================================
// Object Age and Generation
// ============================================================================

// Object generation
enum GenGCGeneration {
    GEN_NURSERY = 0,    // Young generation (bump-pointer allocated)
    GEN_OLD = 1,        // Old generation (mark-sweep)
    GEN_LARGE = 2       // Large object space (individual pages)
};

// Extended object header for generational GC
struct GenGCObject {
    struct GenGCObject* next;     // Next object in generation list
    GCType type;                   // Object type tag
    uint8_t marked  : 1;           // Mark bit for collection
    uint8_t pinned  : 1;           // Cannot be moved/collected
    uint8_t has_fin : 1;           // Has finalizer
    uint8_t forwarded : 1;         // Has been forwarded (copying)
    uint8_t generation : 2;        // Current generation (0-3)
    uint8_t age : 4;               // Survival count (0-15)
    uint32_t size;                 // Object size including header
};

// ============================================================================
// Nursery (Young Generation)
// ============================================================================

// Bump-pointer allocated nursery
struct Nursery {
    uint8_t* start;              // Start of nursery memory
    uint8_t* end;                // End of nursery memory
    uint8_t* alloc_ptr;          // Current allocation pointer
    size_t size;                 // Total nursery size
    size_t used;                 // Bytes currently used
    GenGCObject* objects;        // List of nursery objects (for tracing)
    size_t object_count;         // Number of objects in nursery
};

// ============================================================================
// Card Table (for remembered set)
// ============================================================================

// Card states
enum CardState {
    CARD_CLEAN = 0,              // No cross-generation references
    CARD_DIRTY = 1               // May contain references to nursery
};

// Card table for tracking old->young references
struct CardTable {
    uint8_t* cards;              // Card state array
    size_t card_count;           // Number of cards
    size_t card_size;            // Bytes per card
    void* heap_start;            // Start of covered heap region
    void* heap_end;              // End of covered heap region
    size_t dirty_count;          // Number of dirty cards
};

// ============================================================================
// Old Generation
// ============================================================================

// Old generation (mark-sweep with free lists)
struct OldGeneration {
    GenGCObject* objects;        // List of old generation objects
    size_t size;                 // Total old gen size
    size_t used;                 // Bytes used
    size_t object_count;         // Number of objects
    
    // Free lists by size class
    void* free_lists[16];        // Free lists for different size classes
    size_t size_classes[16];     // Size boundaries for each class
};

// ============================================================================
// Large Object Space
// ============================================================================

// Large objects are allocated individually and freed immediately on collection
struct LargeObject {
    struct LargeObject* next;    // Next large object
    GenGCObject header;          // Object header
    // Object data follows
};

struct LargeObjectSpace {
    LargeObject* objects;        // List of large objects
    size_t total_size;           // Total size of large objects
    size_t count;                // Number of large objects
};

// ============================================================================
// Remembered Set
// ============================================================================

// Explicit remembered set entries (in addition to card table)
struct RememberedSet {
    GenGCObject** slots;         // Array of slot pointers
    size_t count;                // Current count
    size_t capacity;             // Maximum capacity
};

// ============================================================================
// Generational GC Configuration
// ============================================================================

struct GenGCConfig {
    // Nursery settings
    size_t nursery_size;          // Size of nursery (bytes)
    size_t promotion_age;         // Survive count before promotion
    size_t large_object_threshold; // Size threshold for large objects
    
    // Old generation settings
    size_t old_gen_initial_size;  // Initial old generation size
    float old_gen_growth_factor;  // Growth factor for old gen
    
    // Collection settings
    bool log_gc;                   // Log GC operations
    bool stress_nursery;           // GC nursery on every alloc
    size_t minor_gc_threshold;     // Nursery usage to trigger minor GC
    size_t major_gc_threshold;     // Old gen usage to trigger major GC
    
    // Concurrent settings (future)
    bool concurrent_marking;       // Enable concurrent marking
    size_t concurrent_workers;     // Number of concurrent worker threads
};

extern const GenGCConfig GEN_GC_DEFAULT_CONFIG;

// ============================================================================
// Generational GC Statistics
// ============================================================================

struct GenGCStats {
    // Allocation stats
    size_t total_allocated;
    size_t nursery_allocated;
    size_t old_gen_allocated;
    size_t large_obj_allocated;
    
    // Collection stats
    size_t minor_gc_count;
    size_t major_gc_count;
    size_t objects_promoted;
    size_t objects_freed_minor;
    size_t objects_freed_major;
    
    // Timing stats
    uint64_t total_minor_gc_time_us;
    uint64_t total_major_gc_time_us;
    uint64_t last_minor_gc_time_us;
    uint64_t last_major_gc_time_us;
    
    // Memory stats
    size_t current_nursery_size;
    size_t current_old_gen_size;
    size_t current_large_obj_size;
    size_t peak_heap_size;
    
    // Card table stats
    size_t card_table_scans;
    size_t cards_dirtied;
    size_t cards_cleaned;
    
    // Remembered set stats
    size_t remembered_set_size;
    size_t remembered_set_overflow;
};

// ============================================================================
// Generational Garbage Collector
// ============================================================================

struct GenGC {
    // Generations
    Nursery nursery;
    OldGeneration old_gen;
    LargeObjectSpace large_objects;
    
    // Write barrier support
    CardTable card_table;
    RememberedSet remembered_set;
    
    // Root set
    GCRoot* roots;
    
    // Callbacks
    GCMarkCallback* mark_callbacks[GC_TYPE_COUNT];
    GCFinalizer* finalizers[GC_TYPE_COUNT];
    
    // Configuration and state
    GenGCConfig config;
    GenGCStats stats;
    bool collecting;
    bool in_major_gc;
    
    // Gray stack for marking
    GenGCObject** gray_stack;
    size_t gray_capacity;
    size_t gray_count;
};

// ============================================================================
// Lifecycle
// ============================================================================

// Create a generational garbage collector
GenGC* gen_gc_create(const GenGCConfig* config);

// Create with default configuration
GenGC* gen_gc_create_default(void);

// Destroy the collector and free all objects
void gen_gc_destroy(GenGC* gc);

// ============================================================================
// Allocation
// ============================================================================

// Allocate a new object (fast path: nursery bump allocation)
void* gen_gc_alloc(GenGC* gc, GCType type, size_t size);

// Allocate with specific flags
void* gen_gc_alloc_flags(GenGC* gc, GCType type, size_t size, uint8_t flags);

// Allocate directly in old generation (for pretenuring)
void* gen_gc_alloc_old(GenGC* gc, GCType type, size_t size);

// Get object header from data pointer
GenGCObject* gen_gc_get_header(void* ptr);

// Get data from object header
void* gen_gc_get_data(GenGCObject* obj);

// ============================================================================
// Write Barrier
// ============================================================================

// Write barrier - MUST be called before any reference store
// This tracks old->young references in the card table
static inline void gen_gc_write_barrier(GenGC* gc, void* slot_addr, void* new_ref) {
    if (!new_ref) return;
    
    // Check if slot is in old generation and new ref is in nursery
    GenGCObject* new_obj = gen_gc_get_header(new_ref);
    if (new_obj->generation == GEN_NURSERY) {
        // Mark the card containing the slot as dirty
        if (gc->card_table.cards) {
            size_t offset = (size_t)((uint8_t*)slot_addr - (uint8_t*)gc->card_table.heap_start);
            size_t card_idx = offset / gc->card_table.card_size;
            if (card_idx < gc->card_table.card_count) {
                if (gc->card_table.cards[card_idx] == CARD_CLEAN) {
                    gc->card_table.cards[card_idx] = CARD_DIRTY;
                    gc->card_table.dirty_count++;
                    gc->stats.cards_dirtied++;
                }
            }
        }
    }
}

// Macro for convenient write barrier usage
#define GEN_GC_WRITE(gc, obj, field, value) do { \
    gen_gc_write_barrier((gc), &(obj)->field, (value)); \
    (obj)->field = (value); \
} while(0)

// ============================================================================
// Collection
// ============================================================================

// Perform a minor (nursery) collection
void gen_gc_minor_collect(GenGC* gc);

// Perform a major (full) collection
void gen_gc_major_collect(GenGC* gc);

// Perform collection if needed (auto-selects minor/major)
void gen_gc_maybe_collect(GenGC* gc);

// Force a collection (auto-selects based on heuristics)
void gen_gc_collect(GenGC* gc);

// ============================================================================
// Marking (used by mark callbacks)
// ============================================================================

// Mark an object as reachable
void gen_gc_mark_object(GenGC* gc, GenGCObject* object);

// Mark a value (convenience for nullable pointers)
void gen_gc_mark_value(GenGC* gc, void* ptr);

// ============================================================================
// Root Management
// ============================================================================

// Push a temporary root
void gen_gc_push_root(GenGC* gc, GenGCObject** location, const char* name);

// Pop a temporary root
void gen_gc_pop_root(GenGC* gc);

// Add a permanent root
GCRoot* gen_gc_add_root(GenGC* gc, GenGCObject** location, GCRootType type, const char* name);

// Remove a root
void gen_gc_remove_root(GenGC* gc, GCRoot* root);

// ============================================================================
// Type Registration
// ============================================================================

// Register a mark callback for tracing object references
void gen_gc_register_mark_callback(GenGC* gc, GCType type, GCMarkCallback* callback);

// Register a finalizer for a type
void gen_gc_register_finalizer(GenGC* gc, GCType type, GCFinalizer* finalizer);

// ============================================================================
// Object Properties
// ============================================================================

// Get object generation
GenGCGeneration gen_gc_get_generation(const GenGCObject* object);

// Get object age (survival count)
uint8_t gen_gc_get_age(const GenGCObject* object);

// Pin an object
void gen_gc_pin(GenGCObject* object);

// Unpin an object
void gen_gc_unpin(GenGCObject* object);

// ============================================================================
// Statistics and Debugging
// ============================================================================

// Get current statistics
GenGCStats gen_gc_get_stats(const GenGC* gc);

// Reset statistics
void gen_gc_reset_stats(GenGC* gc);

// Print statistics
void gen_gc_print_stats(const GenGC* gc);

// Dump all objects for debugging
void gen_gc_dump_objects(const GenGC* gc);

// Get memory usage summary
void gen_gc_memory_summary(const GenGC* gc, size_t* nursery_used, 
                           size_t* old_gen_used, size_t* large_obj_used);

// ============================================================================
// Testing and Debugging
// ============================================================================

// Enable stress mode (GC on every allocation)
void gen_gc_enable_stress(GenGC* gc);

// Disable stress mode
void gen_gc_disable_stress(GenGC* gc);

// Enable logging
void gen_gc_enable_logging(GenGC* gc);

// Disable logging
void gen_gc_disable_logging(GenGC* gc);

// Verify heap integrity
bool gen_gc_verify_heap(GenGC* gc);

#endif // VJ_GEN_GC_H
