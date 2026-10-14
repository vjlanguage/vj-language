// Generational Garbage Collector implementation for VJ Language
// Two-generation collector with nursery bump allocation and old generation mark-sweep

#include "vj/runtime/gen_gc_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/gen_gc.hpp"
#include "vj/gc.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <cassert>
#include <ctime>
#include <stdint.h>
#include <time.h>

namespace vj::runtime::detail {

GenGC* gen_gc_create_state(const GenGCConfig* config);
GenGC* gen_gc_create_default_state(void);
void* gen_gc_alloc_flags_state(GenGC* gc, GCType type, size_t size, uint8_t flags);
void* gen_gc_get_data_state(GenGCObject* obj);
GenGCObject* gen_gc_get_header_state(void* ptr);
void gen_gc_mark_object_state(GenGC* gc, GenGCObject* object);
void gen_gc_minor_collect_state(GenGC* gc);
void gen_gc_major_collect_state(GenGC* gc);

// ============================================================================
// Constants and Configuration
// ============================================================================

const GenGCConfig kDefaultConfig = {
    .nursery_size = GEN_GC_NURSERY_SIZE,
    .promotion_age = GEN_GC_PROMOTION_AGE,
    .large_object_threshold = GEN_GC_LARGE_OBJECT_SIZE,
    .old_gen_initial_size = (size_t)4 * 1024 * 1024,
    .old_gen_growth_factor = 2.0F,
    .log_gc = false,
    .stress_nursery = false,
    .minor_gc_threshold = 0,
    .major_gc_threshold = 0,
    .concurrent_marking = false,
    .concurrent_workers = 0,
};

#define GRAY_STACK_INITIAL 256
#define SIZE_CLASS_COUNT 16

// Size class boundaries (log2 sizing)
static const size_t SIZE_CLASS_BOUNDS[SIZE_CLASS_COUNT] = {
    16, 24, 32, 48, 64, 96, 128, 192,
    256, 384, 512, 768, 1024, 2048, 4096, 8192
};

// ============================================================================
// Internal Helpers
// ============================================================================

// This translation unit exposes its public API with C linkage. Keep these
// helpers `static` so their internal linkage remains explicit and stable.
// NOLINTBEGIN(misc-use-anonymous-namespace)

static uint64_t get_time_us(void) {
    struct timespec ts;
    // POSIX monotonic clock API is selected by the platform C library.
    // NOLINTNEXTLINE(misc-include-cleaner)
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ((uint64_t)ts.tv_sec * 1000000) + ((uint64_t)ts.tv_nsec / 1000);
}

// The logging entry point is a C-style variadic boundary shared with the
// runtime's existing printf-compatible diagnostics surface.
// NOLINTNEXTLINE(cert-dcl50-cpp)
static void gc_log(const GenGC* gc, const char* fmt, ...) {
    if (!gc->config.log_gc) return;
    
    va_list args;
    va_start(args, fmt);
    printf("[GenGC] ");
    vprintf(fmt, args);
    printf("\n");
    va_end(args);
}

// Get size class index for a given size
static size_t get_size_class(size_t size) {
    for (size_t i = 0; i < SIZE_CLASS_COUNT; i++) {
        if (size <= SIZE_CLASS_BOUNDS[i]) return i;
    }
    return SIZE_CLASS_COUNT - 1;
}

// Grow the gray stack
static bool grow_gray_stack(GenGC* gc) {
    size_t const new_capacity = gc->gray_capacity == 0 ? GRAY_STACK_INITIAL : gc->gray_capacity * 2;
    GenGCObject** new_stack = reinterpret_cast<GenGCObject**>(vj_heap_realloc(
        reinterpret_cast<void*>(gc->gray_stack), new_capacity * sizeof(GenGCObject*)));
    if (!new_stack) return false;
    
    gc->gray_stack = new_stack;
    gc->gray_capacity = new_capacity;
    return true;
}

static void push_gray(GenGC* gc, GenGCObject* object) {
    if (gc->gray_count >= gc->gray_capacity) {
        if (!grow_gray_stack(gc)) return;
    }
    gc->gray_stack[gc->gray_count++] = object;
}

static GenGCObject* pop_gray(GenGC* gc) {
    if (gc->gray_count == 0) return nullptr;
    return gc->gray_stack[--gc->gray_count];
}

// ============================================================================
// Nursery Management
// ============================================================================

static bool nursery_init(Nursery* nursery, size_t size) {
    nursery->start = (uint8_t*)vj_heap_alloc(size);
    if (!nursery->start) return false;
    
    nursery->end = nursery->start + size;
    nursery->alloc_ptr = nursery->start;
    nursery->size = size;
    nursery->used = 0;
    nursery->objects = nullptr;
    nursery->object_count = 0;
    
    return true;
}

static void nursery_destroy(Nursery* nursery) {
    vj_heap_free(nursery->start);
    nursery->start = nullptr;
    nursery->end = nullptr;
    nursery->alloc_ptr = nullptr;
}

static void nursery_reset(Nursery* nursery) {
    nursery->alloc_ptr = nursery->start;
    nursery->used = 0;
    nursery->objects = nullptr;
    nursery->object_count = 0;
}

// Bump-pointer allocation in nursery
static void* nursery_alloc(Nursery* nursery, size_t total_size) {
    // Align to 8 bytes
    total_size = (total_size + 7) & ~7;
    
    if (nursery->alloc_ptr + total_size > nursery->end) {
        return nullptr;  // Nursery full
    }

    GenGCObject* obj = (GenGCObject*)nursery->alloc_ptr; // NOLINT(misc-const-correctness): returned through the collector's void* API.
    nursery->alloc_ptr += total_size;
    nursery->used += total_size;
    
    return obj;
}

// Check if pointer is in nursery
static bool is_in_nursery(const Nursery* nursery, const void* ptr) {
    return ptr >= (void*)nursery->start && ptr < (void*)nursery->end;
}

// ============================================================================
// Card Table Management
// ============================================================================

static bool card_table_init(CardTable* table, void* heap_start, size_t heap_size) {
    table->heap_start = heap_start;
    table->heap_end = (uint8_t*)heap_start + heap_size;
    table->card_size = GEN_GC_CARD_SIZE;
    table->card_count = (heap_size + GEN_GC_CARD_SIZE - 1) / GEN_GC_CARD_SIZE;
    
    table->cards = (uint8_t*)vj_heap_calloc(table->card_count, sizeof(uint8_t));
    if (!table->cards) return false;
    
    table->dirty_count = 0;
    return true;
}

static void card_table_destroy(CardTable* table) {
    vj_heap_free(table->cards);
    table->cards = nullptr;
}


// Mark a card as dirty

// ============================================================================
// Remembered Set Management
// ============================================================================

static bool remembered_set_init(RememberedSet* rs, size_t capacity) {
    rs->slots = reinterpret_cast<GenGCObject**>(vj_heap_calloc(capacity, sizeof(GenGCObject*)));
    if (!rs->slots) return false;
    
    rs->count = 0;
    rs->capacity = capacity;
    return true;
}

static void remembered_set_destroy(RememberedSet* rs) {
    vj_heap_free(reinterpret_cast<void*>(rs->slots));
    rs->slots = nullptr;
}



// ============================================================================
// Old Generation Management
// ============================================================================

static void old_gen_init(OldGeneration* old_gen) {
    old_gen->objects = nullptr;
    old_gen->size = 0;
    old_gen->used = 0;
    old_gen->object_count = 0;
    
    memset(reinterpret_cast<void*>(old_gen->free_lists), 0, sizeof(old_gen->free_lists));
    memcpy(old_gen->size_classes, SIZE_CLASS_BOUNDS, sizeof(SIZE_CLASS_BOUNDS));
}

static void old_gen_destroy(OldGeneration* old_gen) {
    GenGCObject* obj = old_gen->objects;
    while (obj) {
        GenGCObject* next = obj->next;
        vj_heap_free(obj);
        obj = next;
    }
    old_gen->objects = nullptr;
}

// Allocate in old generation
static void* old_gen_alloc(OldGeneration* old_gen, size_t total_size) {
    // Align to 8 bytes
    total_size = (total_size + 7) & ~7;
    
    // Try to find a free block in size class
    size_t const class_idx = get_size_class(total_size);

    // Check free list for this size class
    if (old_gen->free_lists[class_idx]) {
        GenGCObject* obj = (GenGCObject*)old_gen->free_lists[class_idx];
        old_gen->free_lists[class_idx] = *(void**)obj;
        old_gen->used += total_size;
        return obj;
    }
    
    // Allocate new block
    GenGCObject* obj = (GenGCObject*)vj_heap_alloc(total_size); // NOLINT(misc-const-correctness): returned through the collector's void* API.
    if (!obj) return nullptr;
    
    old_gen->size += total_size;
    old_gen->used += total_size;
    old_gen->object_count++;
    
    return obj;
}

// ============================================================================
// Large Object Space Management
// ============================================================================

static void large_objects_init(LargeObjectSpace* los) {
    los->objects = nullptr;
    los->total_size = 0;
    los->count = 0;
}

static void large_objects_destroy(LargeObjectSpace* los) {
    LargeObject* obj = los->objects;
    while (obj) {
        LargeObject* next = obj->next;
        vj_heap_free(obj);
        obj = next;
    }
    los->objects = nullptr;
}

static LargeObject* large_object_alloc(LargeObjectSpace* los, size_t size) {
    size_t const total_size = sizeof(LargeObject) + size;
    LargeObject* obj = (LargeObject*)vj_heap_alloc(total_size);
    if (!obj) return nullptr;
    
    obj->next = los->objects;
    los->objects = obj;
    los->total_size += total_size;
    los->count++;
    
    return obj;
}

// NOLINTEND(misc-use-anonymous-namespace)

// ============================================================================
// GC Lifecycle
// ============================================================================

GenGC* gen_gc_create_state(const GenGCConfig* config) {
    GenGC* gc = (GenGC*)vj_heap_calloc(1, sizeof(GenGC));
    if (!gc) return nullptr;
    
    gc->config = config ? *config : kDefaultConfig;
    
    // Initialize nursery
    if (!nursery_init(&gc->nursery, gc->config.nursery_size)) {
        vj_heap_free(gc);
        return nullptr;
    }
    
    // Initialize old generation
    old_gen_init(&gc->old_gen);
    
    // Initialize large object space
    large_objects_init(&gc->large_objects);
    
    // Initialize card table (covers old generation area)
    // We use a simple approach: card table for a virtual heap region
    if (!card_table_init(&gc->card_table, (void*)0x10000000,
                         (size_t)256 * 1024 * 1024)) {
        nursery_destroy(&gc->nursery);
        vj_heap_free(gc);
        return nullptr;
    }
    
    // Initialize remembered set
    if (!remembered_set_init(&gc->remembered_set, GEN_GC_MAX_ROOTS)) {
        card_table_destroy(&gc->card_table);
        nursery_destroy(&gc->nursery);
        vj_heap_free(gc);
        return nullptr;
    }
    
    gc->roots = nullptr;
    gc->gray_stack = nullptr;
    gc->gray_capacity = 0;
    gc->gray_count = 0;
    gc->collecting = false;
    gc->in_major_gc = false;
    
    memset(reinterpret_cast<void*>(gc->mark_callbacks), 0, sizeof(gc->mark_callbacks));
    memset(reinterpret_cast<void*>(gc->finalizers), 0, sizeof(gc->finalizers));
    memset(&gc->stats, 0, sizeof(gc->stats));
    
    return gc;
}

GenGC* gen_gc_create_default_state(void) {
    return gen_gc_create_state(&kDefaultConfig);
}

void gen_gc_destroy_state(GenGC* gc) {
    if (!gc) return;
    
    // Free all objects
    old_gen_destroy(&gc->old_gen);
    large_objects_destroy(&gc->large_objects);
    nursery_destroy(&gc->nursery);
    
    // Free card table and remembered set
    card_table_destroy(&gc->card_table);
    remembered_set_destroy(&gc->remembered_set);
    
    // Free root list
    GCRoot* root = gc->roots;
    while (root) {
        GCRoot* next = root->next;
        vj_heap_free(root);
        root = next;
    }
    
    // Free gray stack
    vj_heap_free(reinterpret_cast<void*>(gc->gray_stack));
    
    vj_heap_free(gc);
}

// ============================================================================
// Allocation
// ============================================================================

GenGCObject* gen_gc_get_header_state(void* ptr) {
    assert(ptr != nullptr);
    return (GenGCObject*)((char*)ptr - sizeof(GenGCObject));
}

void* gen_gc_get_data_state(GenGCObject* obj) {
    assert(obj != nullptr);
    return (void*)((char*)obj + sizeof(GenGCObject));
}

void* gen_gc_alloc_state(GenGC* gc, GCType type, size_t size) {
    return gen_gc_alloc_flags_state(gc, type, size, 0);
}

void* gen_gc_alloc_flags_state(GenGC* gc, GCType type, size_t size, uint8_t flags) {
    assert(gc != nullptr);
    assert(type < GC_TYPE_COUNT);

    size_t const total_size = sizeof(GenGCObject) + size;

    // Check if this is a large object
    if (size >= gc->config.large_object_threshold) {
        LargeObject* lobj = large_object_alloc(&gc->large_objects, size);
        if (!lobj) return nullptr;
        
        lobj->header.next = nullptr;
        lobj->header.type = type;
        lobj->header.marked = 0;
        lobj->header.pinned = (flags & GC_FLAG_PINNED) ? 1 : 0;
        lobj->header.has_fin = (flags & GC_FLAG_FINALIZER) ? 1 : 0;
        lobj->header.forwarded = 0;
        lobj->header.generation = GEN_LARGE;
        lobj->header.age = 0;
        lobj->header.size = (uint32_t)total_size;
        
        gc->stats.total_allocated += total_size;
        gc->stats.large_obj_allocated += total_size;
        gc->stats.current_large_obj_size += total_size;
        
        return gen_gc_get_data_state(&lobj->header);
    }
    
    // Check for stress testing
    if (gc->config.stress_nursery) {
        gen_gc_minor_collect_state(gc);
    }
    
    // Try to allocate in nursery
    GenGCObject* obj = (GenGCObject*)nursery_alloc(&gc->nursery, total_size);
    
    if (!obj) {
        // Nursery full - trigger minor GC
        gen_gc_minor_collect_state(gc);
        
        // Try again
        obj = (GenGCObject*)nursery_alloc(&gc->nursery, total_size);
        if (!obj) {
            // Still failed - allocate directly in old generation
            obj = (GenGCObject*)old_gen_alloc(&gc->old_gen, total_size);
            if (!obj) return nullptr;
            
            obj->generation = GEN_OLD;
            obj->age = gc->config.promotion_age;  // Already mature
            
            // Link into old gen list
            obj->next = gc->old_gen.objects;
            gc->old_gen.objects = obj;
            
            gc->stats.old_gen_allocated += total_size;
            gc->stats.current_old_gen_size += total_size;
        }
    } else {
        obj->generation = GEN_NURSERY;
        obj->age = 0;
        
        // Link into nursery list
        obj->next = gc->nursery.objects;
        gc->nursery.objects = obj;
        gc->nursery.object_count++;
        
        gc->stats.nursery_allocated += total_size;
        gc->stats.current_nursery_size += total_size;
    }
    
    // Initialize header
    obj->type = type;
    obj->marked = 0;
    obj->pinned = (flags & GC_FLAG_PINNED) ? 1 : 0;
    obj->has_fin = (flags & GC_FLAG_FINALIZER) ? 1 : 0;
    obj->forwarded = 0;
    obj->size = (uint32_t)total_size;
    
    gc->stats.total_allocated += total_size;

    gc->stats.peak_heap_size =
        std::max(gc->stats.current_nursery_size + gc->stats.current_old_gen_size +
                     gc->stats.current_large_obj_size,
                 gc->stats.peak_heap_size);

    return gen_gc_get_data_state(obj);
}

void* gen_gc_alloc_old_state(GenGC* gc, GCType type, size_t size) {
    assert(gc != nullptr);

    size_t const total_size = sizeof(GenGCObject) + size;

    GenGCObject* obj = (GenGCObject*)old_gen_alloc(&gc->old_gen, total_size);
    if (!obj) return nullptr;
    
    obj->next = gc->old_gen.objects;
    gc->old_gen.objects = obj;
    
    obj->type = type;
    obj->marked = 0;
    obj->pinned = 0;
    obj->has_fin = 0;
    obj->forwarded = 0;
    obj->generation = GEN_OLD;
    obj->age = gc->config.promotion_age;
    obj->size = (uint32_t)total_size;
    
    gc->stats.total_allocated += total_size;
    gc->stats.old_gen_allocated += total_size;
    gc->stats.current_old_gen_size += total_size;
    
    return gen_gc_get_data_state(obj);
}

// ============================================================================
// Root Management
// ============================================================================

void gen_gc_push_root_state(GenGC* gc, GenGCObject** location, const char* name) {
    assert(gc != nullptr);
    
    GCRoot* root = (GCRoot*)vj_heap_alloc(sizeof(GCRoot));
    if (!root) return;
    
    root->location = (GCObject**)location;
    root->type = GC_ROOT_TEMP;
    root->name = name;
    root->next = gc->roots;
    gc->roots = root;
}

void gen_gc_pop_root_state(GenGC* gc) {
    assert(gc != nullptr);
    assert(gc->roots != nullptr);
    
    GCRoot* root = gc->roots;
    gc->roots = root->next;
    vj_heap_free(root);
}

GCRoot* gen_gc_add_root_state(GenGC* gc, GenGCObject** location, GCRootType type, const char* name) {
    assert(gc != nullptr);
    
    GCRoot* root = (GCRoot*)vj_heap_alloc(sizeof(GCRoot));
    if (!root) return nullptr;
    
    root->location = (GCObject**)location;
    root->type = type;
    root->name = name;
    root->next = gc->roots;
    gc->roots = root;
    
    return root;
}

void gen_gc_remove_root_state(GenGC* gc, GCRoot* root) {
    assert(gc != nullptr);
    if (!root) return;
    
    GCRoot** current = &gc->roots;
    while (*current) {
        if (*current == root) {
            *current = root->next;
            vj_heap_free(root);
            return;
        }
        current = &(*current)->next;
    }
}

// ============================================================================
// Marking
// ============================================================================

void gen_gc_mark_object_state(GenGC* gc, GenGCObject* object) {
    if (!object) return;
    if (object->marked) return;
    
    object->marked = 1;
    push_gray(gc, object);
}

void gen_gc_mark_value_state(GenGC* gc, void* ptr) {
    if (!ptr) return;
    gen_gc_mark_object_state(gc, gen_gc_get_header_state(ptr));
}

// C-linkage helper group; retain explicit internal linkage.
// NOLINTBEGIN(misc-use-anonymous-namespace)
static void trace_object(GenGC* gc, GenGCObject* object) {
    GCMarkCallback* callback = gc->mark_callbacks[object->type];
    if (callback) {
        // Cast to GC* for compatibility with existing callbacks
        callback((GC*)gc, (GCObject*)object);
    }
}

static void trace_references(GenGC* gc) {
    while (gc->gray_count > 0) {
        GenGCObject* object = pop_gray(gc);
        trace_object(gc, object);
    }
}

// ============================================================================
// Minor Collection (Nursery Only)
// ============================================================================

static void promote_object(GenGC* gc, GenGCObject* obj) {
    // Allocate in old generation
    GenGCObject* new_obj = (GenGCObject*)old_gen_alloc(&gc->old_gen, obj->size);
    if (!new_obj) {
        // Out of memory - object dies
        return;
    }
    
    // Copy object
    memcpy(new_obj, obj, obj->size);
    
    // Update generation info
    new_obj->generation = GEN_OLD;
    new_obj->age = gc->config.promotion_age;
    new_obj->marked = 0;
    new_obj->forwarded = 0;
    
    // Link into old gen list
    new_obj->next = gc->old_gen.objects;
    gc->old_gen.objects = new_obj;
    gc->old_gen.object_count++;
    
    // Mark original as forwarded (for updating references)
    obj->forwarded = 1;
    
    // Store forwarding pointer (reuse next field)
    obj->next = new_obj;
    
    // Update stats
    gc->stats.objects_promoted++;
    gc->stats.current_old_gen_size += obj->size;
}

static void scan_card_table(GenGC* gc) {
    CardTable* table = &gc->card_table;
    
    gc->stats.card_table_scans++;
    
    for (size_t i = 0; i < table->card_count; i++) {
        if (table->cards[i] == CARD_DIRTY) {
            // Scan this card region for references to nursery
            uint8_t const* card_start = (uint8_t*)table->heap_start + (i * table->card_size);
            uint8_t const* card_end = card_start + table->card_size;

            // Walk old gen objects that might be in this card region
            GenGCObject* obj = gc->old_gen.objects;
            while (obj) {
                void const* obj_start = obj;
                void const* obj_end = (uint8_t*)obj + obj->size;

                // Check if object overlaps with card
                if (obj_end > (void*)card_start && obj_start < (void*)card_end) {
                    // Scan this object for nursery references
                    GCMarkCallback* callback = gc->mark_callbacks[obj->type];
                    if (callback) {
                        callback((GC*)gc, (GCObject*)obj);
                    }
                }
                
                obj = obj->next;
            }
            
            // Clean the card
            table->cards[i] = CARD_CLEAN;
            gc->stats.cards_cleaned++;
        }
    }
    
    table->dirty_count = 0;
}

// NOLINTEND(misc-use-anonymous-namespace)

void gen_gc_minor_collect_state(GenGC* gc) {
    if (gc->collecting) return;
    gc->collecting = true;

    uint64_t const start_time = get_time_us();
    size_t const before_nursery = gc->nursery.used;
    size_t const objects_before = gc->nursery.object_count;

    gc_log(gc, "Minor GC starting (nursery: %zu bytes, %zu objects)",
           before_nursery, objects_before);
    
    // Phase 1: Mark roots
    GCRoot const* root = gc->roots;
    while (root) {
        if (root->location && *root->location) {
            GenGCObject* obj = (GenGCObject*)*root->location;
            if (obj->generation == GEN_NURSERY && !obj->marked) {
                gen_gc_mark_object_state(gc, obj);
            }
        }
        root = root->next;
    }
    
    // Phase 2: Scan card table for old->young references
    scan_card_table(gc);
    
    // Phase 3: Trace all marked nursery objects
    trace_references(gc);
    
    // Phase 4: Process nursery objects
    size_t promoted = 0;
    size_t freed = 0;
    GenGCObject* obj = gc->nursery.objects;
    
    while (obj) {
        GenGCObject* next = obj->next;
        
        if (obj->marked) {
            // Object survived - increment age
            obj->age++;
            obj->marked = 0;  // Clear for next GC
            
            if (obj->age >= gc->config.promotion_age) {
                // Promote to old generation
                promote_object(gc, obj);
                promoted++;
            }
        } else if (!obj->pinned) {
            // Object is dead - call finalizer if needed
            if (obj->has_fin) {
                GCFinalizer* finalizer = gc->finalizers[obj->type];
                if (finalizer) {
                    finalizer((GC*)gc, (GCObject*)obj);
                }
            }
            freed++;
        }
        
        obj = next;
    }
    
    // Phase 5: Reset nursery
    nursery_reset(&gc->nursery);
    
    // Copy surviving non-promoted objects back to nursery
    // (In a copying collector this would be a copy operation)
    // For now we just reset - objects were promoted or died
    
    // Update stats
    uint64_t const elapsed = get_time_us() - start_time;
    gc->stats.minor_gc_count++;
    gc->stats.last_minor_gc_time_us = elapsed;
    gc->stats.total_minor_gc_time_us += elapsed;
    gc->stats.objects_freed_minor += freed;
    gc->stats.current_nursery_size = gc->nursery.used;
    
    gc_log(gc, "Minor GC complete: promoted=%zu, freed=%zu, time=%llu us",
           promoted, freed, (unsigned long long)elapsed);
    
    gc->collecting = false;
}

// ============================================================================
// Major Collection (Full Heap)
// ============================================================================

void gen_gc_major_collect_state(GenGC* gc) {
    if (gc->collecting) return;
    gc->collecting = true;
    gc->in_major_gc = true;

    uint64_t const start_time = get_time_us();
    size_t const before_old = gc->old_gen.used;
    size_t const before_large = gc->large_objects.total_size;

    gc_log(gc, "Major GC starting (old: %zu bytes, large: %zu bytes)",
           before_old, before_large);
    
    // First do a minor GC to clear nursery
    gc->collecting = false;
    gen_gc_minor_collect_state(gc);
    gc->collecting = true;
    
    // Phase 1: Mark all roots
    GCRoot const* root = gc->roots;
    while (root) {
        if (root->location && *root->location) {
            gen_gc_mark_object_state(gc, (GenGCObject*)*root->location);
        }
        root = root->next;
    }
    
    // Phase 2: Trace all references
    trace_references(gc);
    
    // Phase 3: Sweep old generation
    GenGCObject** obj_ptr = &gc->old_gen.objects;
    size_t freed = 0;
    
    while (*obj_ptr) {
        GenGCObject* obj = *obj_ptr;
        
        if (obj->marked) {
            obj->marked = 0;  // Clear for next GC
            obj_ptr = &obj->next;
        } else if (obj->pinned) {
            obj_ptr = &obj->next;
        } else {
            // Object is dead
            *obj_ptr = obj->next;
            
            if (obj->has_fin) {
                GCFinalizer* finalizer = gc->finalizers[obj->type];
                if (finalizer) {
                    finalizer((GC*)gc, (GCObject*)obj);
                }
            }
            
            gc->stats.current_old_gen_size -= obj->size;
            gc->old_gen.used -= obj->size;
            gc->old_gen.object_count--;
            freed++;
            
            vj_heap_free(obj);
        }
    }
    
    // Phase 4: Sweep large objects
    LargeObject** lobj_ptr = &gc->large_objects.objects;
    
    while (*lobj_ptr) {
        LargeObject* lobj = *lobj_ptr;
        
        if (lobj->header.marked) {
            lobj->header.marked = 0;
            lobj_ptr = &lobj->next;
        } else if (lobj->header.pinned) {
            lobj_ptr = &lobj->next;
        } else {
            *lobj_ptr = lobj->next;
            
            if (lobj->header.has_fin) {
                GCFinalizer* finalizer = gc->finalizers[lobj->header.type];
                if (finalizer) {
                    finalizer((GC*)gc, (GCObject*)&lobj->header);
                }
            }
            
            gc->stats.current_large_obj_size -= sizeof(LargeObject) + lobj->header.size;
            gc->large_objects.total_size -= sizeof(LargeObject) + lobj->header.size;
            gc->large_objects.count--;
            freed++;
            
            vj_heap_free(lobj);
        }
    }
    
    // Update stats
    uint64_t const elapsed = get_time_us() - start_time;
    gc->stats.major_gc_count++;
    gc->stats.last_major_gc_time_us = elapsed;
    gc->stats.total_major_gc_time_us += elapsed;
    gc->stats.objects_freed_major += freed;
    
    gc_log(gc, "Major GC complete: freed=%zu objects, time=%llu us",
           freed, (unsigned long long)elapsed);
    
    gc->collecting = false;
    gc->in_major_gc = false;
}

// ============================================================================
// Collection Triggers
// ============================================================================

void gen_gc_maybe_collect_state(GenGC* gc) {
    assert(gc != nullptr);
    
    // Check nursery threshold
    size_t nursery_threshold = gc->config.minor_gc_threshold;
    if (nursery_threshold == 0) {
        nursery_threshold = gc->config.nursery_size * 3 / 4;  // 75%
    }
    
    if (gc->nursery.used >= nursery_threshold) {
        gen_gc_minor_collect_state(gc);
    }
    
    // Check old gen threshold
    size_t major_threshold = gc->config.major_gc_threshold;
    if (major_threshold == 0) {
        major_threshold = gc->old_gen.size * 3 / 4;  // 75%
    }
    
    if (gc->old_gen.used >= major_threshold && major_threshold > 0) {
        gen_gc_major_collect_state(gc);
    }
}

void gen_gc_collect_state(GenGC* gc) {
    // Heuristic: do major if old gen is more than 50% of total
    size_t const total = gc->nursery.used + gc->old_gen.used + gc->large_objects.total_size;

    if (total > 0 && gc->old_gen.used > total / 2) {
        gen_gc_major_collect_state(gc);
    } else {
        gen_gc_minor_collect_state(gc);
    }
}

// ============================================================================
// Type Registration
// ============================================================================

void gen_gc_register_mark_callback_state(GenGC* gc, GCType type, GCMarkCallback* callback) {
    assert(gc != nullptr);
    assert(type < GC_TYPE_COUNT);
    gc->mark_callbacks[type] = callback;
}

void gen_gc_register_finalizer_state(GenGC* gc, GCType type, GCFinalizer* finalizer) {
    assert(gc != nullptr);
    assert(type < GC_TYPE_COUNT);
    gc->finalizers[type] = finalizer;
}

// ============================================================================
// Object Properties
// ============================================================================

GenGCGeneration gen_gc_get_generation_state(const GenGCObject* object) {
    assert(object != nullptr);
    return (GenGCGeneration)object->generation;
}

uint8_t gen_gc_get_age_state(const GenGCObject* object) {
    assert(object != nullptr);
    return object->age;
}

void gen_gc_pin_state(GenGCObject* object) {
    assert(object != nullptr);
    object->pinned = 1;
}

void gen_gc_unpin_state(GenGCObject* object) {
    assert(object != nullptr);
    object->pinned = 0;
}

// ============================================================================
// Statistics and Debugging
// ============================================================================

GenGCStats gen_gc_get_stats_state(const GenGC* gc) {
    return gc->stats;
}

void gen_gc_reset_stats_state(GenGC* gc) {
    memset(&gc->stats, 0, sizeof(gc->stats));
}

void gen_gc_print_stats_state(const GenGC* gc) {
    printf("=== Generational GC Statistics ===\n");
    printf("Allocation:\n");
    printf("  Total allocated:     %zu bytes\n", gc->stats.total_allocated);
    printf("  Nursery allocated:   %zu bytes\n", gc->stats.nursery_allocated);
    printf("  Old gen allocated:   %zu bytes\n", gc->stats.old_gen_allocated);
    printf("  Large obj allocated: %zu bytes\n", gc->stats.large_obj_allocated);
    printf("\nCurrent Memory:\n");
    printf("  Nursery:             %zu bytes\n", gc->stats.current_nursery_size);
    printf("  Old generation:      %zu bytes\n", gc->stats.current_old_gen_size);
    printf("  Large objects:       %zu bytes\n", gc->stats.current_large_obj_size);
    printf("  Peak heap:           %zu bytes\n", gc->stats.peak_heap_size);
    printf("\nCollection:\n");
    printf("  Minor GC count:      %zu\n", gc->stats.minor_gc_count);
    printf("  Major GC count:      %zu\n", gc->stats.major_gc_count);
    printf("  Objects promoted:    %zu\n", gc->stats.objects_promoted);
    printf("  Freed (minor):       %zu\n", gc->stats.objects_freed_minor);
    printf("  Freed (major):       %zu\n", gc->stats.objects_freed_major);
    printf("\nTiming:\n");
    printf("  Total minor GC time: %llu us\n", (unsigned long long)gc->stats.total_minor_gc_time_us);
    printf("  Total major GC time: %llu us\n", (unsigned long long)gc->stats.total_major_gc_time_us);
    printf("  Last minor GC:       %llu us\n", (unsigned long long)gc->stats.last_minor_gc_time_us);
    printf("  Last major GC:       %llu us\n", (unsigned long long)gc->stats.last_major_gc_time_us);
    printf("\nCard Table:\n");
    printf("  Scans:               %zu\n", gc->stats.card_table_scans);
    printf("  Cards dirtied:       %zu\n", gc->stats.cards_dirtied);
    printf("  Cards cleaned:       %zu\n", gc->stats.cards_cleaned);
    printf("================================\n");
}

void gen_gc_dump_objects_state(const GenGC* gc) {
    printf("=== Generational GC Object Dump ===\n");
    
    printf("\nNursery objects (%zu):\n", gc->nursery.object_count);
    GenGCObject const* obj = gc->nursery.objects;
    size_t count = 0;
    while (obj && count < 20) {
        printf("  %p: type=%d, age=%d, size=%u\n", 
               (void*)obj, obj->type, obj->age, obj->size);
        obj = obj->next;
        count++;
    }
    if (obj) printf("  ... and more\n");
    
    printf("\nOld generation objects (%zu):\n", gc->old_gen.object_count);
    obj = gc->old_gen.objects;
    count = 0;
    while (obj && count < 20) {
        printf("  %p: type=%d, age=%d, size=%u\n",
               (void*)obj, obj->type, obj->age, obj->size);
        obj = obj->next;
        count++;
    }
    if (obj) printf("  ... and more\n");
    
    printf("\nLarge objects (%zu):\n", gc->large_objects.count);
    LargeObject const* lobj = gc->large_objects.objects;
    count = 0;
    while (lobj && count < 10) {
        printf("  %p: type=%d, size=%u\n",
               (void*)lobj, lobj->header.type, lobj->header.size);
        lobj = lobj->next;
        count++;
    }
    
    printf("===================================\n");
}

void gen_gc_memory_summary_state(const GenGC* gc, size_t* nursery_used, 
                           size_t* old_gen_used, size_t* large_obj_used) {
    if (nursery_used) *nursery_used = gc->nursery.used;
    if (old_gen_used) *old_gen_used = gc->old_gen.used;
    if (large_obj_used) *large_obj_used = gc->large_objects.total_size;
}

// ============================================================================
// Testing and Debugging
// ============================================================================

void gen_gc_enable_stress_state(GenGC* gc) {
    gc->config.stress_nursery = true;
}

void gen_gc_disable_stress_state(GenGC* gc) {
    gc->config.stress_nursery = false;
}

void gen_gc_enable_logging_state(GenGC* gc) {
    gc->config.log_gc = true;
}

void gen_gc_disable_logging_state(GenGC* gc) {
    gc->config.log_gc = false;
}

bool gen_gc_verify_heap_state(GenGC* gc) {
    // Verify nursery
    if (gc->nursery.alloc_ptr < gc->nursery.start ||
        gc->nursery.alloc_ptr > gc->nursery.end) {
        printf("ERROR: Nursery alloc pointer out of bounds\n");
        return false;
    }
    
    // Verify nursery object count
    size_t count = 0;
    GenGCObject const* obj = gc->nursery.objects;
    while (obj) {
        if (!is_in_nursery(&gc->nursery, obj)) {
            printf("ERROR: Nursery object not in nursery region\n");
            return false;
        }
        count++;
        obj = obj->next;
        if (count > gc->nursery.object_count * 2) {
            printf("ERROR: Possible cycle in nursery object list\n");
            return false;
        }
    }
    
    // Verify old gen objects
    count = 0;
    obj = gc->old_gen.objects;
    while (obj) {
        if (obj->generation != GEN_OLD) {
            printf("ERROR: Old gen object has wrong generation\n");
            return false;
        }
        count++;
        obj = obj->next;
        if (count > gc->old_gen.object_count * 2) {
            printf("ERROR: Possible cycle in old gen object list\n");
            return false;
        }
    }
    
    printf("Heap verification passed\n");
    return true;
}

}  // namespace vj::runtime::detail

namespace vj::runtime {
GenGC* gen_gc_create_impl(const GenGCConfig* config) {
    return detail::gen_gc_create_state(config);
}

GenGC* gen_gc_create_default_impl(void) {
    return detail::gen_gc_create_default_state();
}

void gen_gc_destroy_impl(GenGC* gc) {
    detail::gen_gc_destroy_state(gc);
}

void* gen_gc_alloc_impl(GenGC* gc, GCType type, size_t size) {
    return detail::gen_gc_alloc_state(gc, type, size);
}

void* gen_gc_alloc_flags_impl(GenGC* gc, GCType type, size_t size, uint8_t flags) {
    return detail::gen_gc_alloc_flags_state(gc, type, size, flags);
}

void* gen_gc_alloc_old_impl(GenGC* gc, GCType type, size_t size) {
    return detail::gen_gc_alloc_old_state(gc, type, size);
}

GenGCObject* gen_gc_get_header_impl(void* ptr) {
    return detail::gen_gc_get_header_state(ptr);
}

void* gen_gc_get_data_impl(GenGCObject* obj) {
    return detail::gen_gc_get_data_state(obj);
}

void gen_gc_minor_collect_impl(GenGC* gc) {
    detail::gen_gc_minor_collect_state(gc);
}

void gen_gc_major_collect_impl(GenGC* gc) {
    detail::gen_gc_major_collect_state(gc);
}

void gen_gc_maybe_collect_impl(GenGC* gc) {
    detail::gen_gc_maybe_collect_state(gc);
}

void gen_gc_collect_impl(GenGC* gc) {
    detail::gen_gc_collect_state(gc);
}

void gen_gc_mark_object_impl(GenGC* gc, GenGCObject* object) {
    detail::gen_gc_mark_object_state(gc, object);
}

void gen_gc_mark_value_impl(GenGC* gc, void* ptr) {
    detail::gen_gc_mark_value_state(gc, ptr);
}

void gen_gc_push_root_impl(GenGC* gc, GenGCObject** location, const char* name) {
    detail::gen_gc_push_root_state(gc, location, name);
}

void gen_gc_pop_root_impl(GenGC* gc) {
    detail::gen_gc_pop_root_state(gc);
}

GCRoot* gen_gc_add_root_impl(GenGC* gc, GenGCObject** location, GCRootType type, const char* name) {
    return detail::gen_gc_add_root_state(gc, location, type, name);
}

void gen_gc_remove_root_impl(GenGC* gc, GCRoot* root) {
    detail::gen_gc_remove_root_state(gc, root);
}

void gen_gc_register_mark_callback_impl(GenGC* gc, GCType type, GCMarkCallback* callback) {
    detail::gen_gc_register_mark_callback_state(gc, type, callback);
}

void gen_gc_register_finalizer_impl(GenGC* gc, GCType type, GCFinalizer* finalizer) {
    detail::gen_gc_register_finalizer_state(gc, type, finalizer);
}

GenGCGeneration gen_gc_get_generation_impl(const GenGCObject* object) {
    return detail::gen_gc_get_generation_state(object);
}

uint8_t gen_gc_get_age_impl(const GenGCObject* object) {
    return detail::gen_gc_get_age_state(object);
}

void gen_gc_pin_impl(GenGCObject* object) {
    detail::gen_gc_pin_state(object);
}

void gen_gc_unpin_impl(GenGCObject* object) {
    detail::gen_gc_unpin_state(object);
}

GenGCStats gen_gc_get_stats_impl(const GenGC* gc) {
    return detail::gen_gc_get_stats_state(gc);
}

void gen_gc_reset_stats_impl(GenGC* gc) {
    detail::gen_gc_reset_stats_state(gc);
}

void gen_gc_print_stats_impl(const GenGC* gc) {
    detail::gen_gc_print_stats_state(gc);
}

void gen_gc_dump_objects_impl(const GenGC* gc) {
    detail::gen_gc_dump_objects_state(gc);
}

void gen_gc_memory_summary_impl(const GenGC* gc, size_t* nursery_used, size_t* old_gen_used, size_t* large_obj_used) {
    detail::gen_gc_memory_summary_state(gc, nursery_used, old_gen_used, large_obj_used);
}

void gen_gc_enable_stress_impl(GenGC* gc) {
    detail::gen_gc_enable_stress_state(gc);
}

void gen_gc_disable_stress_impl(GenGC* gc) {
    detail::gen_gc_disable_stress_state(gc);
}

void gen_gc_enable_logging_impl(GenGC* gc) {
    detail::gen_gc_enable_logging_state(gc);
}

void gen_gc_disable_logging_impl(GenGC* gc) {
    detail::gen_gc_disable_logging_state(gc);
}

bool gen_gc_verify_heap_impl(GenGC* gc) {
    return detail::gen_gc_verify_heap_state(gc);
}

}  // namespace vj::runtime
