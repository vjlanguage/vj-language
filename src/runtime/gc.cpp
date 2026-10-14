/**
 * @file gc.cpp
 * @brief Garbage Collector implementation (C++20 migration, Day 56)
 *
 * Production build still uses gc.c until Week 12 validation completes.
 */

#include "vj/runtime/gc_impl.hpp"

#include "vj/gc.hpp"
#include "vj/gc_diagnostics.hpp"
#include "vj/memory.hpp"

#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cstdint>
#include <type_traits>

#include "vj/runtime/destruction_order.hpp"
#include "runtime_callbacks.hpp"

static_assert(std::is_same_v<GCMarkCallback, vj::runtime::GcMarkCallback>);
static_assert(std::is_same_v<GCFinalizer, vj::runtime::GcFinalizer>);

namespace vj::gc {


static inline void mark_registered_roots(GC* gc) {
    for (GCRoot const* root = gc->roots; root; root = root->next) {
        if (root->location && *root->location) {
            vj::runtime::gc_mark_object_impl(gc, *root->location);
        }
    }
}

}  // namespace vj::gc

// ============================================================================
// Constants and Defaults
// ============================================================================

#define GC_INITIAL_HEAP_SIZE (static_cast<size_t>(1024) * 1024)  // 1 MB
#define GC_MAX_HEAP_SIZE 0                  // Unlimited
#define GC_THRESHOLD (static_cast<size_t>(256) * 1024)           // 256 KB
#define GC_GROWTH_FACTOR 2.0f
#define GC_GRAY_STACK_INITIAL 256
#define GC_INCREMENTAL_STEP_SIZE 100        // Objects per step
#define GC_INCREMENTAL_TIME_BUDGET_US 1000  // 1ms per step

const GCConfig GC_DEFAULT_CONFIG = {.initial_heap_size = GC_INITIAL_HEAP_SIZE,
                                    .max_heap_size = GC_MAX_HEAP_SIZE,
                                    .gc_threshold = GC_THRESHOLD,
                                    .growth_factor = GC_GROWTH_FACTOR,
                                    .stress_mode = false,
                                    .log_gc = false,
                                    .incremental_enabled = false,
                                    .incremental_step_size = GC_INCREMENTAL_STEP_SIZE,
                                    .incremental_time_budget_us = GC_INCREMENTAL_TIME_BUDGET_US};



// ============================================================================
// Internal Helpers
// ============================================================================

namespace {

uint64_t get_time_us(void) {
    struct timespec ts;
    // POSIX monotonic clock API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ((uint64_t)ts.tv_sec * 1000000) + ((uint64_t)ts.tv_nsec / 1000);
}

void gc_log(const GC* gc, const char* fmt, ...) {
    if (!gc->config.log_gc) {
        return;
    }

    va_list args;
    va_start(args, fmt);
    printf("[GC] ");
    vprintf(fmt, args);
    printf("\n");
    va_end(args);
}

// Grow the gray stack if needed
bool gc_grow_gray_stack(GC* gc) {
    size_t const new_capacity =
        gc->gray_capacity == 0 ? GC_GRAY_STACK_INITIAL : gc->gray_capacity * 2;
    size_t const old_size = gc->gray_capacity * sizeof(GCObject*);
    size_t const new_size = new_capacity * sizeof(GCObject*);
    GCObject** new_stack = reinterpret_cast<GCObject**>(
        vj_realloc(reinterpret_cast<void*>(gc->gray_stack), old_size, new_size));
    if (!new_stack) {
        return false;
    }

    gc->gray_stack = new_stack;
    gc->gray_capacity = new_capacity;
    return true;
}

// Push object onto gray stack
void gc_push_gray(GC* gc, GCObject* object) {
    if (gc->gray_count >= gc->gray_capacity) {
        if (!gc_grow_gray_stack(gc)) {
            // Failed to grow - fall back to recursive marking
            return;
        }
    }
    gc->gray_stack[gc->gray_count++] = object;
}

// Pop object from gray stack
GCObject* gc_pop_gray(GC* gc) {
    if (gc->gray_count == 0) {
        return nullptr;
    }
    return gc->gray_stack[--gc->gray_count];
}

} // namespace

namespace vj::runtime {

// ============================================================================
// GC Lifecycle
// ============================================================================

GC* gc_create_impl(const GCConfig* config) {
    GC* gc = (GC*)vj_calloc(1, sizeof(GC));
    if (!gc) {
        return nullptr;
    }

    gc->config = config ? *config : GC_DEFAULT_CONFIG;
    gc->objects = nullptr;
    gc->roots = nullptr;
    gc->gray_stack = nullptr;
    gc->gray_capacity = 0;
    gc->gray_count = 0;
    gc->collecting = false;
    gc->next_gc = gc->config.gc_threshold;

    // Initialize incremental state
    gc->phase = GC_PHASE_IDLE;
    gc->sweep_cursor = nullptr;
    gc->sweep_prev = nullptr;
    gc->cycle_start_time = 0;
    gc->objects_marked = 0;
    gc->objects_swept = 0;
    gc->needs_barrier = false;

    // Initialize callbacks to nullptr
    memset(reinterpret_cast<void*>(gc->mark_callbacks), 0, sizeof(gc->mark_callbacks));
    memset(reinterpret_cast<void*>(gc->finalizers), 0, sizeof(gc->finalizers));

    // Initialize stats
    memset(&gc->stats, 0, sizeof(gc->stats));

    return gc;
}

GC* gc_create_default_impl(void) {
    return gc_create_impl(&GC_DEFAULT_CONFIG);
}

void gc_destroy_impl(GC* gc) {
    if (!gc) {
        return;
    }

    // Free all objects
    GCObject* object = gc->objects;
    while (object) {
        GCObject* next = object->next;

        // Call finalizer if registered
        GCFinalizer* finalizer = gc->finalizers[object->type];
        if (finalizer && (object->flags & GC_FLAG_FINALIZER)) {
            finalizer(gc, object);
            vj_gc_diagnostics_note_finalizer();
        }

        gc->stats.objects_freed++;
        gc->stats.total_freed += object->size;
        vj_free(object, object->size);
        object = next;
    }

    // Free root list
    GCRoot* root = gc->roots;
    while (root) {
        GCRoot* next = root->next;
        vj_free(root, sizeof(GCRoot));
        root = next;
    }

    // Free gray stack
    if (gc->gray_stack) {
        vj_free(reinterpret_cast<void*>(gc->gray_stack), gc->gray_capacity * sizeof(GCObject*));
    }

    vj_free(gc, sizeof(GC));
}

// ============================================================================
// Object Allocation
// ============================================================================

void* gc_alloc_impl(GC* gc, GCType type, size_t size) {
    return gc_alloc_flags_impl(gc, type, size, GC_FLAG_NONE);
}

void* gc_alloc_flags_impl(GC* gc, GCType type, size_t size, uint8_t flags) {
    assert(gc != nullptr);
    assert(type < GC_TYPE_COUNT);

    // Check if we should collect first
    if (gc->config.stress_mode) {
        gc_collect_impl(gc);
    } else {
        gc_maybe_collect_impl(gc);
    }

    // Calculate total size including header
    size_t const total_size = sizeof(GCObject) + size;

    // Check heap limit
    if (gc->config.max_heap_size > 0 &&
        gc->stats.current_heap_size + total_size > gc->config.max_heap_size) {
        // Try collecting first
        gc_collect_impl(gc);
        if (gc->stats.current_heap_size + total_size > gc->config.max_heap_size) {
            return nullptr;  // Out of memory
        }
    }

    // Allocate using tracked allocator (enforces memory limit)
    GCObject* object = (GCObject*)vj_alloc(total_size);
    if (!object) {
        return nullptr;
    }

    // Check memory limit after allocation
    vj_memory_check_limit();

    // Initialize header
    object->next = gc->objects;
    object->type = type;
    object->marked = false;
    object->flags = flags;
    object->size = (uint32_t)total_size;

    // Link into allocation list
    gc->objects = object;

    // Update stats
    gc->stats.total_allocated += total_size;
    gc->stats.current_heap_size += total_size;
    gc->stats.objects_allocated++;
    gc->stats.live_objects++;

    gc->stats.peak_heap_size = std::max(gc->stats.current_heap_size, gc->stats.peak_heap_size);

    // Return pointer to data after header
    return gc_get_data_impl(object);
}

void* gc_realloc_impl(GC* gc, void* ptr, size_t old_size, size_t new_size) {
    if (!ptr) {
        return gc_alloc_impl(gc, GC_TYPE_ARRAY, new_size);
    }

    if (new_size == 0) {
        // Can't free through realloc - GC handles this
        return nullptr;
    }

    GCObject const* old_obj = gc_get_header_impl(ptr);

    // Allocate new object
    void* new_ptr = gc_alloc_flags_impl(gc, old_obj->type, new_size, old_obj->flags);
    if (!new_ptr) {
        return nullptr;
    }

    // Copy data
    size_t const copy_size = old_size < new_size ? old_size : new_size;
    memcpy(new_ptr, ptr, copy_size);

    // Old object will be collected if unreferenced
    return new_ptr;
}

GCObject* gc_get_header_impl(void* ptr) {
    assert(ptr != nullptr);
    return (GCObject*)((char*)ptr - sizeof(GCObject));
}

void* gc_get_data_impl(GCObject* obj) {
    assert(obj != nullptr);
    return (void*)((char*)obj + sizeof(GCObject));
}

// ============================================================================
// Root Set Management
// ============================================================================

void gc_push_root_impl(GC* gc, GCObject** location, const char* name) {
    assert(gc != nullptr);

    GCRoot* root = (GCRoot*)vj_alloc(sizeof(GCRoot));
    if (!root) {
        return;  // Best effort
    }

    root->location = location;
    root->type = GC_ROOT_TEMP;
    root->name = name;
    root->next = gc->roots;
    gc->roots = root;
}

void gc_pop_root_impl(GC* gc) {
    assert(gc != nullptr);
    assert(gc->roots != nullptr && "Unbalanced gc_push_root_impl/gc_pop_root_impl");

    GCRoot* root = gc->roots;
    gc->roots = root->next;
    vj_free(root, sizeof(GCRoot));
}

GCRoot* gc_add_root_impl(GC* gc, GCObject** location, GCRootType type, const char* name) {
    assert(gc != nullptr);

    GCRoot* root = (GCRoot*)vj_alloc(sizeof(GCRoot));
    if (!root) {
        return nullptr;
    }

    root->location = location;
    root->type = type;
    root->name = name;
    root->next = gc->roots;
    gc->roots = root;

    return root;
}

void gc_remove_root_impl(GC* gc, GCRoot* root) {
    assert(gc != nullptr);

    if (!root) {
        return;
    }

    // Find and unlink
    GCRoot** current = &gc->roots;
    while (*current) {
        if (*current == root) {
            *current = root->next;
            vj_free(root, sizeof(GCRoot));
            return;
        }
        current = &(*current)->next;
    }
}

// ============================================================================
// Mark Phase
// ============================================================================

void gc_mark_object_impl(GC* gc, GCObject* object) {
    if (!object) {
        return;
    }
    if (object->marked) {
        return;
    }

    object->marked = true;
    gc_push_gray(gc, object);
}

void gc_mark_value_impl(GC* gc, void* ptr) {
    if (!ptr) {
        return;
    }
    gc_mark_object_impl(gc, gc_get_header_impl(ptr));
}

namespace {

void gc_trace_references(GC* gc) {
    while (gc->gray_count > 0) {
        GCObject* object = gc_pop_gray(gc);

        // Call type-specific mark callback
        GCMarkCallback* callback = gc->mark_callbacks[object->type];
        if (callback) {
            callback(gc, object);
        }
    }
}

void gc_mark_roots(GC* gc) {
    vj::gc::mark_registered_roots(gc);
    gc_trace_references(gc);
}

// ============================================================================
// Sweep Phase
// ============================================================================

void gc_sweep(GC* gc) {
    GCObject** object = &gc->objects;

    while (*object) {
        if ((*object)->marked) {
            // Object is reachable - unmark for next cycle
            (*object)->marked = false;
            object = &(*object)->next;
        } else if ((*object)->flags & GC_FLAG_PINNED) {
            // Object is pinned - don't collect
            object = &(*object)->next;
        } else {
            // Object is unreachable - free it
            GCObject* unreached = *object;
            *object = unreached->next;

            // Call finalizer if registered
            GCFinalizer* finalizer = gc->finalizers[unreached->type];
            if (finalizer && (unreached->flags & GC_FLAG_FINALIZER)) {
                finalizer(gc, unreached);
                vj_gc_diagnostics_note_finalizer();
            }

            // Update stats
            gc->stats.total_freed += unreached->size;
            gc->stats.current_heap_size -= unreached->size;
            gc->stats.objects_freed++;
            gc->stats.live_objects--;

            vj_free(unreached, unreached->size);
        }
    }
}

} // namespace

// ============================================================================
// Garbage Collection
// ============================================================================

void gc_collect_impl(GC* gc) {
    assert(gc != nullptr);

    if (gc->collecting) {
        return;  // Prevent re-entry
    }
    gc->collecting = true;

    uint64_t const start_time = get_time_us();
    size_t const before_size = gc->stats.current_heap_size;
    size_t const before_objects = gc->stats.live_objects;

    if (gc->config.log_gc) {
        printf("[GC] Starting collection (heap: %zu bytes, objects: %zu)\n", before_size,
               before_objects);
    }

    // Mark phase
    gc_mark_roots(gc);

    // Sweep phase
    gc_sweep(gc);

    // Update threshold for next GC
    gc->next_gc = static_cast<size_t>(
        static_cast<double>(gc->stats.current_heap_size) *
        static_cast<double>(gc->config.growth_factor));
    gc->next_gc = std::max(gc->next_gc, gc->config.gc_threshold);

    // Update stats
    uint64_t const elapsed = get_time_us() - start_time;
    gc->stats.gc_count++;
    gc->stats.last_gc_time_us = elapsed;
    gc->stats.total_gc_time_us += elapsed;

    if (gc->config.log_gc) {
        printf("[GC] Completed in %llu us (freed: %zu bytes, %zu objects, heap now: %zu bytes)\n",
               (unsigned long long)elapsed, before_size - gc->stats.current_heap_size,
               before_objects - gc->stats.live_objects, gc->stats.current_heap_size);
    }

    gc->collecting = false;
}

void gc_maybe_collect_impl(GC* gc) {
    assert(gc != nullptr);

    if (gc->stats.current_heap_size >= gc->next_gc) {
        if (gc->config.incremental_enabled) {
            // Start incremental cycle if not already running
            if (gc->phase == GC_PHASE_IDLE) {
                gc_start_incremental_impl(gc);
            }
            // Do a step of incremental work
            gc_step_timed_impl(gc);
        } else {
            gc_collect_impl(gc);
        }
    }
}

// ============================================================================
// Incremental Collection
// ============================================================================

bool gc_start_incremental_impl(GC* gc) {
    assert(gc != nullptr);

    if (gc->phase != GC_PHASE_IDLE) {
        return false;  // Already in progress
    }

    gc_log(gc, "Starting incremental cycle (heap: %zu bytes)", gc->stats.current_heap_size);

    gc->collecting = true;
    gc->cycle_start_time = get_time_us();
    gc->objects_marked = 0;
    gc->objects_swept = 0;
    gc->needs_barrier = true;

    // Start with marking roots
    gc->phase = GC_PHASE_MARK_ROOTS;

    return true;
}

// Process mark roots phase
namespace {

bool gc_step_mark_roots(GC* gc) {
    vj::gc::mark_registered_roots(gc);
    gc->phase = GC_PHASE_MARK;
    return true;
}

// Process incremental marking - returns true if more work remains
bool gc_step_mark(GC* gc, size_t max_objects) {
    size_t processed = 0;

    while (gc->gray_count > 0 && processed < max_objects) {
        GCObject* object = gc_pop_gray(gc);

        // Call type-specific mark callback to trace references
        GCMarkCallback* callback = gc->mark_callbacks[object->type];
        if (callback) {
            callback(gc, object);
        }

        gc->objects_marked++;
        processed++;
    }

    if (gc->gray_count == 0) {
        // Marking complete - transition to sweep phase
        gc->phase = GC_PHASE_SWEEP;
        gc->sweep_cursor = gc->objects;
        gc->sweep_prev = &gc->objects;
        gc->needs_barrier = false;  // No more marking, barrier not needed
        gc_log(gc, "Mark phase complete, marked %zu objects", gc->objects_marked);
        return true;
    }

    return true;  // More marking work remains
}

// Process incremental sweeping - returns true if more work remains
bool gc_step_sweep(GC* gc, size_t max_objects) {
    size_t processed = 0;

    while (gc->sweep_cursor && processed < max_objects) {
        GCObject* object = gc->sweep_cursor;

        if (object->marked) {
            // Object is reachable - unmark for next cycle
            object->marked = false;
            gc->sweep_prev = &object->next;
            gc->sweep_cursor = object->next;
        } else if (object->flags & GC_FLAG_PINNED) {
            // Object is pinned - don't collect
            gc->sweep_prev = &object->next;
            gc->sweep_cursor = object->next;
        } else {
            // Object is unreachable - free it
            *gc->sweep_prev = object->next;
            gc->sweep_cursor = object->next;

            // Call finalizer if registered
            GCFinalizer* finalizer = gc->finalizers[object->type];
            if (finalizer && (object->flags & GC_FLAG_FINALIZER)) {
                finalizer(gc, object);
                vj_gc_diagnostics_note_finalizer();
            }

            // Update stats
            gc->stats.total_freed += object->size;
            gc->stats.current_heap_size -= object->size;
            gc->stats.objects_freed++;
            gc->stats.live_objects--;
            gc->objects_swept++;

            vj_free(object, object->size);
        }

        processed++;
    }

    if (!gc->sweep_cursor) {
        // Sweeping complete - cycle done
        gc->phase = GC_PHASE_IDLE;
        gc->collecting = false;

        // Update threshold for next GC
        gc->next_gc = static_cast<size_t>(
            static_cast<double>(gc->stats.current_heap_size) *
            static_cast<double>(gc->config.growth_factor));
        gc->next_gc = std::max(gc->next_gc, gc->config.gc_threshold);

        // Update stats
        uint64_t const elapsed = get_time_us() - gc->cycle_start_time;
        gc->stats.gc_count++;
        gc->stats.incremental_cycles++;
        gc->stats.last_gc_time_us = elapsed;
        gc->stats.total_gc_time_us += elapsed;

        gc_log(gc, "Incremental cycle complete: marked=%zu, swept=%zu, time=%llu us",
               gc->objects_marked, gc->objects_swept, (unsigned long long)elapsed);

        return false;  // Cycle complete
    }

    return true;  // More sweep work remains
}

} // namespace

bool gc_step_impl(GC* gc) {
    assert(gc != nullptr);

    if (gc->phase == GC_PHASE_IDLE) {
        return false;  // Nothing to do
    }

    uint64_t const start = get_time_us();
    size_t const step_size = gc->config.incremental_step_size;
    bool more_work = false;

    switch (gc->phase) {
        case GC_PHASE_MARK_ROOTS:
            more_work = gc_step_mark_roots(gc);
            break;

        case GC_PHASE_MARK:
            more_work = gc_step_mark(gc, step_size);
            break;

        case GC_PHASE_SWEEP:
            more_work = gc_step_sweep(gc, step_size);
            break;

        case GC_PHASE_FINALIZE:
        case GC_PHASE_IDLE:
            more_work = false;
            break;
    }

    gc->stats.incremental_steps++;
    gc->stats.total_incremental_time_us += get_time_us() - start;

    return more_work;
}

bool gc_step_timed_impl(GC* gc) {
    assert(gc != nullptr);

    if (gc->phase == GC_PHASE_IDLE) {
        return false;
    }

    uint64_t const start = get_time_us();
    uint64_t const budget = gc->config.incremental_time_budget_us;
    bool more_work = true;

    while (more_work) {
        more_work = gc_step_impl(gc);

        if (budget > 0 && (get_time_us() - start) >= budget) {
            break;  // Time budget exhausted
        }
    }

    return more_work;
}

void gc_finish_cycle_impl(GC* gc) {
    assert(gc != nullptr);

    if (gc->phase == GC_PHASE_IDLE) {
        return;  // Nothing to do
    }

    gc_log(gc, "Finishing incremental cycle (was in phase %s)", gc_phase_name_impl(gc->phase));

    // Run to completion
    while (gc->phase != GC_PHASE_IDLE) {
        gc_step_impl(gc);
    }
}

bool gc_is_collecting_impl(const GC* gc) {
    assert(gc != nullptr);
    return gc->phase != GC_PHASE_IDLE;
}

GCPhase gc_get_phase_impl(const GC* gc) {
    assert(gc != nullptr);
    return gc->phase;
}

const char* gc_phase_name_impl(GCPhase phase) {
    switch (phase) {
        case GC_PHASE_IDLE:
            return "idle";
        case GC_PHASE_MARK_ROOTS:
            return "mark_roots";
        case GC_PHASE_MARK:
            return "mark";
        case GC_PHASE_SWEEP:
            return "sweep";
        case GC_PHASE_FINALIZE:
            return "finalize";
        default:
            return "unknown";
    }
}

void gc_write_barrier_impl(GC* gc, GCObject* parent, GCObject* child) {
    assert(gc != nullptr);

    if (!gc->needs_barrier) {
        return;
    }
    if (!parent || !child) {
        return;
    }

    // Tri-color invariant: a black object must not point to a white object
    // If parent is black (marked) and child is white (not marked),
    // we need to add the child to the gray stack
    if (parent->marked && !child->marked) {
        child->marked = true;
        gc_push_gray(gc, child);
        gc->stats.write_barrier_hits++;

        gc_log(gc, "Write barrier: %p -> %p", (void*)parent, (void*)child);
    }
}

// ============================================================================
// Type Registration
// ============================================================================

void gc_register_mark_callback_impl(GC* gc, GCType type, GCMarkCallback* callback) {
    assert(gc != nullptr);
    assert(type < GC_TYPE_COUNT);
    gc->mark_callbacks[type] = callback;
}

void gc_register_finalizer_impl(GC* gc, GCType type, GCFinalizer* finalizer) {
    assert(gc != nullptr);
    assert(type < GC_TYPE_COUNT);
    gc->finalizers[type] = finalizer;
}

// ============================================================================
// Object Properties
// ============================================================================

void gc_pin_impl(GCObject* object) {
    assert(object != nullptr);
    object->flags |= GC_FLAG_PINNED;
}

void gc_unpin_impl(GCObject* object) {
    assert(object != nullptr);
    object->flags &= ~GC_FLAG_PINNED;
}

bool gc_is_pinned_impl(const GCObject* object) {
    assert(object != nullptr);
    return (object->flags & GC_FLAG_PINNED) != 0;
}

GCType gc_get_type_impl(const GCObject* object) {
    assert(object != nullptr);
    return object->type;
}

size_t gc_get_size_impl(const GCObject* object) {
    assert(object != nullptr);
    return object->size;
}

// ============================================================================
// Statistics and Debugging
// ============================================================================

GCStats gc_get_stats_impl(const GC* gc) {
    assert(gc != nullptr);
    return gc->stats;
}

void gc_reset_stats_impl(GC* gc) {
    assert(gc != nullptr);
    memset(&gc->stats, 0, sizeof(gc->stats));
}

void gc_print_stats_impl(const GC* gc) {
    assert(gc != nullptr);

    printf("=== GC Statistics ===\n");
    printf("Total allocated:   %zu bytes\n", gc->stats.total_allocated);
    printf("Total freed:       %zu bytes\n", gc->stats.total_freed);
    printf("Current heap:      %zu bytes\n", gc->stats.current_heap_size);
    printf("Peak heap:         %zu bytes\n", gc->stats.peak_heap_size);
    printf("GC cycles:         %zu\n", gc->stats.gc_count);
    printf("Objects allocated: %zu\n", gc->stats.objects_allocated);
    printf("Objects freed:     %zu\n", gc->stats.objects_freed);
    printf("Live objects:      %zu\n", gc->stats.live_objects);
    printf("Total GC time:     %llu us\n", (unsigned long long)gc->stats.total_gc_time_us);
    if (gc->stats.gc_count > 0) {
        printf("Avg GC time:       %llu us\n",
               (unsigned long long)(gc->stats.total_gc_time_us / gc->stats.gc_count));
    }

    // Incremental stats
    if (gc->stats.incremental_cycles > 0 || gc->stats.incremental_steps > 0) {
        printf("--- Incremental ---\n");
        printf("Incremental cycles:%zu\n", gc->stats.incremental_cycles);
        printf("Incremental steps: %zu\n", gc->stats.incremental_steps);
        printf("Incremental time:  %llu us\n",
               (unsigned long long)gc->stats.total_incremental_time_us);
        printf("Write barrier hits:%zu\n", gc->stats.write_barrier_hits);
        if (gc->stats.incremental_steps > 0) {
            printf("Avg step time:     %llu us\n",
                   (unsigned long long)(gc->stats.total_incremental_time_us /
                                        gc->stats.incremental_steps));
        }
    }
    printf("Current phase:     %s\n", gc_phase_name_impl(gc->phase));
    printf("=====================\n");
}

const char* gc_type_name_impl(GCType type) {
    switch (type) {
        case GC_TYPE_STRING:
            return "string";
        case GC_TYPE_ARRAY:
            return "array";
        case GC_TYPE_OBJECT:
            return "object";
        case GC_TYPE_FUNCTION:
            return "function";
        case GC_TYPE_UPVALUE:
            return "upvalue";
        case GC_TYPE_CLASS:
            return "class";
        case GC_TYPE_INSTANCE:
            return "instance";
        case GC_TYPE_MAP:
            return "map";
        case GC_TYPE_NATIVE:
            return "native";
        default:
            return "unknown";
    }
}

void gc_dump_objects_impl(const GC* gc) {
    assert(gc != nullptr);

    printf("=== GC Objects ===\n");

    GCObject const* object = gc->objects;
    int count = 0;

    while (object) {
        printf("[%d] type=%s, size=%u, marked=%d, flags=0x%02x, addr=%p\n", count++,
               gc_type_name_impl(object->type), object->size, static_cast<int>(object->marked),
               object->flags, (void*)object);
        object = object->next;
    }

    printf("Total: %d objects\n", count);
    printf("==================\n");
}

// ============================================================================
// Stress Testing
// ============================================================================

void gc_enable_stress_impl(GC* gc) {
    assert(gc != nullptr);
    gc->config.stress_mode = true;
}

void gc_disable_stress_impl(GC* gc) {
    assert(gc != nullptr);
    gc->config.stress_mode = false;
}

void gc_enable_logging_impl(GC* gc) {
    assert(gc != nullptr);
    gc->config.log_gc = true;
}

void gc_disable_logging_impl(GC* gc) {
    assert(gc != nullptr);
    gc->config.log_gc = false;
}

}  // namespace vj::runtime
