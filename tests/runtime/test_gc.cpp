// Garbage Collector tests for vjlanguage
#include "../test.h"
#include "vj/gc.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>


// ============================================================================
// Test Data Types
// ============================================================================

// Object with references for testing marking
namespace {
typedef struct {
    GCObject* ref1;
    GCObject* ref2;
} TestRefObject;
}  // namespace

// ============================================================================
// Basic Creation Tests
// ============================================================================

static void test_gc_create_default(void) {
    GC* gc = gc_create_default();
    TEST_ASSERT(gc != nullptr, "gc_create_default should return non-null");

    GCStats const stats = gc_get_stats(gc);
    TEST_ASSERT(stats.total_allocated == 0, "initial allocation should be 0");
    TEST_ASSERT(stats.live_objects == 0, "initial live objects should be 0");
    
    gc_destroy(gc);
}

static void test_gc_create_with_config(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.initial_heap_size = 1024;
    config.max_heap_size = 4096;
    config.gc_threshold = 512;
    config.growth_factor = 1.5F;
    config.stress_mode = false;
    config.log_gc = false;
    
    GC* gc = gc_create(&config);
    TEST_ASSERT(gc != nullptr, "gc_create should return non-null");
    
    gc_destroy(gc);
}

static void test_gc_destroy_null(void) {
    // Should not crash
    gc_destroy(nullptr);
}

// ============================================================================
// Allocation Tests
// ============================================================================

static void test_gc_alloc_basic(void) {
    GC* gc = gc_create_default();

    void const* ptr = gc_alloc(gc, GC_TYPE_STRING, 64);
    TEST_ASSERT(ptr != nullptr, "gc_alloc should return non-null");

    GCStats const stats = gc_get_stats(gc);
    TEST_ASSERT(stats.live_objects == 1, "should have 1 live object");
    TEST_ASSERT(stats.total_allocated > 0, "should have allocated some bytes");
    
    gc_destroy(gc);
}

static void test_gc_alloc_multiple(void) {
    GC* gc = gc_create_default();

    void const* ptr1 = gc_alloc(gc, GC_TYPE_STRING, 32);
    void const* ptr2 = gc_alloc(gc, GC_TYPE_ARRAY, 64);
    void const* ptr3 = gc_alloc(gc, GC_TYPE_OBJECT, 128);

    TEST_ASSERT(ptr1 != nullptr, "first allocation should succeed");
    TEST_ASSERT(ptr2 != nullptr, "second allocation should succeed");
    TEST_ASSERT(ptr3 != nullptr, "third allocation should succeed");

    GCStats const stats = gc_get_stats(gc);
    TEST_ASSERT(stats.live_objects == 3, "should have 3 live objects");
    
    gc_destroy(gc);
}

static void test_gc_get_header_and_data(void) {
    GC* gc = gc_create_default();
    
    void* data = gc_alloc(gc, GC_TYPE_STRING, 64);
    GCObject* header = gc_get_header(data);
    
    TEST_ASSERT(header != nullptr, "header should not be null");
    TEST_ASSERT(gc_get_type(header) == GC_TYPE_STRING, "type should be STRING");
    TEST_ASSERT(gc_get_data(header) == data, "get_data should return original pointer");
    
    gc_destroy(gc);
}

static void test_gc_object_size(void) {
    GC* gc = gc_create_default();
    
    void* data = gc_alloc(gc, GC_TYPE_ARRAY, 100);
    GCObject const* header = gc_get_header(data);

    size_t const size = gc_get_size(header);
    TEST_ASSERT(size >= 100 + sizeof(GCObject), "size should include data and header");
    
    gc_destroy(gc);
}

// ============================================================================
// Root Management Tests
// ============================================================================

static void test_gc_push_pop_root(void) {
    GC* gc = gc_create_default();
    
    void* data = gc_alloc(gc, GC_TYPE_STRING, 32);
    GCObject* obj = gc_get_header(data);
    
    gc_push_root(gc, &obj, "test_root");
    
    // Force collection
    gc_collect(gc);
    
    // Object should still be alive because it's rooted
    GCStats const stats = gc_get_stats(gc);
    TEST_ASSERT(stats.live_objects == 1, "rooted object should survive GC");
    
    gc_pop_root(gc);
    
    gc_destroy(gc);
}

static void test_gc_add_remove_root(void) {
    GC* gc = gc_create_default();
    
    void* data = gc_alloc(gc, GC_TYPE_OBJECT, 64);
    GCObject* obj = gc_get_header(data);
    
    GCRoot* root = gc_add_root(gc, &obj, GC_ROOT_GLOBAL, "global_var");
    TEST_ASSERT(root != nullptr, "should create root");
    
    gc_collect(gc);
    GCStats const stats = gc_get_stats(gc);
    TEST_ASSERT(stats.live_objects == 1, "rooted object should survive");
    
    gc_remove_root(gc, root);
    
    gc_destroy(gc);
}

// ============================================================================
// Collection Tests
// ============================================================================

static void test_gc_collect_unreachable(void) {
    GC* gc = gc_create_default();
    
    // Allocate some objects without rooting them
    gc_alloc(gc, GC_TYPE_STRING, 32);
    gc_alloc(gc, GC_TYPE_STRING, 32);
    gc_alloc(gc, GC_TYPE_STRING, 32);

    GCStats const before = gc_get_stats(gc);
    TEST_ASSERT(before.live_objects == 3, "should have 3 objects before GC");
    
    gc_collect(gc);

    GCStats const after = gc_get_stats(gc);
    TEST_ASSERT(after.live_objects == 0, "all unreachable objects should be collected");
    TEST_ASSERT(after.objects_freed == 3, "should have freed 3 objects");
    TEST_ASSERT(after.gc_count == 1, "should have run 1 GC cycle");
    
    gc_destroy(gc);
}

static void test_gc_collect_preserves_rooted(void) {
    GC* gc = gc_create_default();
    
    // Allocate and root one object
    void* rooted_data = gc_alloc(gc, GC_TYPE_STRING, 32);
    GCObject* rooted = gc_get_header(rooted_data);
    gc_push_root(gc, &rooted, "keep_me");
    
    // Allocate unrooted objects
    gc_alloc(gc, GC_TYPE_STRING, 32);
    gc_alloc(gc, GC_TYPE_STRING, 32);
    
    gc_collect(gc);

    GCStats const stats = gc_get_stats(gc);
    TEST_ASSERT(stats.live_objects == 1, "only rooted object should survive");
    TEST_ASSERT(stats.objects_freed == 2, "should have freed 2 unrooted objects");
    
    // Verify the rooted object is still valid
    TEST_ASSERT(gc_get_type(rooted) == GC_TYPE_STRING, "rooted object should still be valid");
    
    gc_pop_root(gc);
    gc_destroy(gc);
}

static void test_gc_collect_multiple_cycles(void) {
    GC* gc = gc_create_default();
    
    for (int cycle = 0; cycle < 5; cycle++) {
        // Allocate some garbage
        for (int i = 0; i < 10; i++) {
            gc_alloc(gc, GC_TYPE_STRING, 64);
        }
        
        gc_collect(gc);
    }

    GCStats const stats = gc_get_stats(gc);
    TEST_ASSERT(stats.gc_count == 5, "should have run 5 GC cycles");
    TEST_ASSERT(stats.objects_freed == 50, "should have freed 50 objects total");
    TEST_ASSERT(stats.live_objects == 0, "no objects should remain");
    
    gc_destroy(gc);
}

// ============================================================================
// Object Reference Tests
// ============================================================================

static void mark_ref_object(GC* gc, GCObject* object) {
    TestRefObject const* ref_obj = (TestRefObject*)gc_get_data(object);
    gc_mark_object(gc, ref_obj->ref1);
    gc_mark_object(gc, ref_obj->ref2);
}

static void test_gc_mark_references(void) {
    GC* gc = gc_create_default();
    
    // Register mark callback for OBJECT type
    gc_register_mark_callback(gc, GC_TYPE_OBJECT, mark_ref_object);
    
    // Create a chain: root -> obj1 -> (obj2, obj3)
    void* obj1_data = gc_alloc(gc, GC_TYPE_OBJECT, sizeof(TestRefObject));
    void* obj2_data = gc_alloc(gc, GC_TYPE_STRING, 32);
    void* obj3_data = gc_alloc(gc, GC_TYPE_STRING, 32);
    
    TestRefObject* obj1 = (TestRefObject*)obj1_data;
    obj1->ref1 = gc_get_header(obj2_data);
    obj1->ref2 = gc_get_header(obj3_data);
    
    // Root only obj1
    GCObject* root_obj = gc_get_header(obj1_data);
    gc_push_root(gc, &root_obj, "root");
    
    // Create some garbage
    gc_alloc(gc, GC_TYPE_STRING, 32);
    gc_alloc(gc, GC_TYPE_STRING, 32);

    GCStats const before = gc_get_stats(gc);
    TEST_ASSERT(before.live_objects == 5, "should have 5 objects before GC");
    
    gc_collect(gc);

    GCStats const after = gc_get_stats(gc);
    TEST_ASSERT(after.live_objects == 3, "3 objects should survive (obj1, obj2, obj3)");
    TEST_ASSERT(after.objects_freed == 2, "2 garbage objects should be freed");
    
    gc_pop_root(gc);
    gc_destroy(gc);
}

// ============================================================================
// Pinning Tests
// ============================================================================

static void test_gc_pin_unpin(void) {
    GC* gc = gc_create_default();
    
    void* data = gc_alloc(gc, GC_TYPE_NATIVE, 64);
    GCObject* obj = gc_get_header(data);
    
    TEST_ASSERT(!gc_is_pinned(obj), "should not be pinned initially");
    
    gc_pin(obj);
    TEST_ASSERT(gc_is_pinned(obj), "should be pinned after gc_pin");
    
    // Collect - pinned objects survive without roots
    gc_collect(gc);
    
    GCStats stats = gc_get_stats(gc);
    TEST_ASSERT(stats.live_objects == 1, "pinned object should survive");
    
    gc_unpin(obj);
    TEST_ASSERT(!gc_is_pinned(obj), "should not be pinned after gc_unpin");
    
    // Now it should be collected
    gc_collect(gc);
    stats = gc_get_stats(gc);
    TEST_ASSERT(stats.live_objects == 0, "unpinned object should be collected");
    
    gc_destroy(gc);
}

// ============================================================================
// Finalizer Tests
// ============================================================================

static int finalizer_call_count = 0;
static void* finalized_data = nullptr;

static void test_finalizer(GC* gc, GCObject* object) {
    (void)gc;
    finalizer_call_count++;
    finalized_data = gc_get_data(object);
}

static void test_gc_finalizer(void) {
    GC* gc = gc_create_default();
    
    // Reset global state
    finalizer_call_count = 0;
    finalized_data = nullptr;
    
    // Register finalizer
    gc_register_finalizer(gc, GC_TYPE_NATIVE, test_finalizer);
    
    // Allocate with finalizer flag
    void const* data = gc_alloc_flags(gc, GC_TYPE_NATIVE, 64, GC_FLAG_FINALIZER);
    TEST_ASSERT(data != nullptr, "allocation should succeed");
    
    gc_collect(gc);
    
    TEST_ASSERT(finalizer_call_count == 1, "finalizer should be called once");
    TEST_ASSERT(finalized_data == data, "finalized data should match");
    
    gc_destroy(gc);
}

static void test_gc_finalizer_not_called_for_rooted(void) {
    GC* gc = gc_create_default();
    
    finalizer_call_count = 0;
    gc_register_finalizer(gc, GC_TYPE_NATIVE, test_finalizer);
    
    void* data = gc_alloc_flags(gc, GC_TYPE_NATIVE, 64, GC_FLAG_FINALIZER);
    GCObject* obj = gc_get_header(data);
    gc_push_root(gc, &obj, "rooted");
    
    gc_collect(gc);
    
    TEST_ASSERT(finalizer_call_count == 0, "finalizer should not be called for rooted object");
    
    gc_pop_root(gc);
    gc_destroy(gc);
}

// ============================================================================
// Stress Mode Tests
// ============================================================================

static void test_gc_stress_mode(void) {
    GC* gc = gc_create_default();
    gc_enable_stress(gc);
    
    // Each allocation should trigger a GC before allocating
    void* data1 = gc_alloc(gc, GC_TYPE_STRING, 32);
    GCObject* obj1 = gc_get_header(data1);
    gc_push_root(gc, &obj1, "keep");
    
    // This triggers GC (which collects nothing since only obj1 exists and is rooted)
    // then allocates the second object (which is immediately unreachable)
    gc_alloc(gc, GC_TYPE_STRING, 32);

    GCStats const stats = gc_get_stats(gc);
    TEST_ASSERT(stats.gc_count >= 1, "stress mode should trigger GC on allocation");
    // After allocation, we have 2 live objects (rooted one + just allocated one)
    // The second one will be collected on next GC
    TEST_ASSERT(stats.live_objects >= 1, "rooted object should survive");
    
    gc_disable_stress(gc);
    gc_pop_root(gc);
    gc_destroy(gc);
}

// ============================================================================
// Statistics Tests
// ============================================================================

static void test_gc_stats_tracking(void) {
    GC* gc = gc_create_default();
    
    gc_alloc(gc, GC_TYPE_STRING, 100);
    gc_alloc(gc, GC_TYPE_STRING, 200);
    
    GCStats stats = gc_get_stats(gc);
    TEST_ASSERT(stats.objects_allocated == 2, "should track 2 allocations");
    TEST_ASSERT(stats.total_allocated >= 300, "should track allocated bytes");
    TEST_ASSERT(stats.current_heap_size >= 300, "should track heap size");
    TEST_ASSERT(stats.peak_heap_size >= 300, "should track peak heap");
    
    gc_collect(gc);
    
    stats = gc_get_stats(gc);
    TEST_ASSERT(stats.objects_freed == 2, "should track freed objects");
    TEST_ASSERT(stats.total_freed >= 300, "should track freed bytes");
    TEST_ASSERT(stats.current_heap_size == 0, "heap should be empty");
    TEST_ASSERT(stats.peak_heap_size >= 300, "peak should remain");
    
    gc_destroy(gc);
}

static void test_gc_reset_stats(void) {
    GC* gc = gc_create_default();
    
    gc_alloc(gc, GC_TYPE_STRING, 100);
    gc_collect(gc);

    GCStats const before = gc_get_stats(gc);
    TEST_ASSERT(before.gc_count > 0, "should have run GC");
    
    gc_reset_stats(gc);

    GCStats const after = gc_get_stats(gc);
    TEST_ASSERT(after.gc_count == 0, "stats should be reset");
    TEST_ASSERT(after.total_allocated == 0, "stats should be reset");
    
    gc_destroy(gc);
}

// ============================================================================
// Heap Limit Tests
// ============================================================================

static void test_gc_heap_limit(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.max_heap_size = 2048;  // Small limit
    config.gc_threshold = 4096;   // Prevent automatic GC
    
    GC* gc = gc_create(&config);
    
    // Keep allocating and rooting objects until we hit the limit
    GCObject* roots[20] = {}; // NOLINT(misc-const-correctness): roots are populated and passed to gc_pin().
    int alloc_count = 0;
    
    for (int i = 0; i < 20; i++) {
        void* data = gc_alloc(gc, GC_TYPE_STRING, 200);
        if (data == nullptr) break;
        roots[alloc_count] = gc_get_header(data);
        gc_pin(roots[alloc_count]); // Pin to prevent collection
        alloc_count++;
    }
    
    // We should have hit the limit at some point
    // Each allocation is ~200 + header size bytes, so with 2048 limit we should
    // be able to do maybe 6-8 allocations before hitting limit
    TEST_ASSERT(alloc_count < 20, "should hit heap limit eventually");
    TEST_ASSERT(alloc_count > 0, "should have at least one allocation");
    
    gc_destroy(gc);
}

// ============================================================================
// Type Name Tests
// ============================================================================

static void test_gc_type_names(void) {
    TEST_ASSERT(strcmp(gc_type_name(GC_TYPE_STRING), "string") == 0, "STRING name");
    TEST_ASSERT(strcmp(gc_type_name(GC_TYPE_ARRAY), "array") == 0, "ARRAY name");
    TEST_ASSERT(strcmp(gc_type_name(GC_TYPE_OBJECT), "object") == 0, "OBJECT name");
    TEST_ASSERT(strcmp(gc_type_name(GC_TYPE_FUNCTION), "function") == 0, "FUNCTION name");
    TEST_ASSERT(strcmp(gc_type_name(GC_TYPE_MAP), "map") == 0, "MAP name");
}

// ============================================================================
// Maybe Collect Tests
// ============================================================================

static void test_gc_maybe_collect(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.gc_threshold = 500;  // Low threshold for testing
    
    GC* gc = gc_create(&config);
    
    // Allocate below threshold
    gc_alloc(gc, GC_TYPE_STRING, 100);
    gc_maybe_collect(gc);
    
    GCStats stats = gc_get_stats(gc);
    // May or may not trigger depending on overhead
    
    // Allocate more to exceed threshold
    for (int i = 0; i < 10; i++) {
        gc_alloc(gc, GC_TYPE_STRING, 100);
    }
    gc_maybe_collect(gc);
    
    stats = gc_get_stats(gc);
    TEST_ASSERT(stats.gc_count >= 1, "should trigger GC after exceeding threshold");
    
    gc_destroy(gc);
}

// ============================================================================
// Incremental Collection Tests
// ============================================================================

static void test_gc_incremental_config(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.incremental_enabled = true;
    config.incremental_step_size = 50;
    config.incremental_time_budget_us = 500;
    
    GC* gc = gc_create(&config);
    TEST_ASSERT(gc != nullptr, "should create GC with incremental config");
    TEST_ASSERT(gc->config.incremental_enabled == true, "incremental should be enabled");
    TEST_ASSERT(gc->config.incremental_step_size == 50, "step size should be 50");
    
    gc_destroy(gc);
}

static void test_gc_incremental_phases(void) {
    GC* gc = gc_create_default();
    
    TEST_ASSERT(gc_get_phase(gc) == GC_PHASE_IDLE, "initial phase should be IDLE");
    TEST_ASSERT(!gc_is_collecting(gc), "should not be collecting initially");
    
    // Test phase names
    TEST_ASSERT(strcmp(gc_phase_name(GC_PHASE_IDLE), "idle") == 0, "IDLE name");
    TEST_ASSERT(strcmp(gc_phase_name(GC_PHASE_MARK_ROOTS), "mark_roots") == 0, "MARK_ROOTS name");
    TEST_ASSERT(strcmp(gc_phase_name(GC_PHASE_MARK), "mark") == 0, "MARK name");
    TEST_ASSERT(strcmp(gc_phase_name(GC_PHASE_SWEEP), "sweep") == 0, "SWEEP name");
    
    gc_destroy(gc);
}

static void test_gc_start_incremental(void) {
    GC* gc = gc_create_default();
    
    // Allocate some objects
    void const* ptr1 = gc_alloc(gc, GC_TYPE_STRING, 32);
    void const* ptr2 = gc_alloc(gc, GC_TYPE_STRING, 32);
    (void)ptr1; (void)ptr2;
    
    // Start incremental cycle
    bool started = gc_start_incremental(gc);
    TEST_ASSERT(started == true, "should start incremental cycle");
    TEST_ASSERT(gc_is_collecting(gc), "should be collecting after start");
    
    // Try to start again - should fail
    started = gc_start_incremental(gc);
    TEST_ASSERT(started == false, "should not start again while collecting");
    
    // Finish the cycle
    gc_finish_cycle(gc);
    TEST_ASSERT(!gc_is_collecting(gc), "should not be collecting after finish");
    TEST_ASSERT(gc_get_phase(gc) == GC_PHASE_IDLE, "phase should be IDLE after finish");
    
    gc_destroy(gc);
}

static void test_gc_incremental_step(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.incremental_step_size = 5;  // Small steps for testing
    
    GC* gc = gc_create(&config);
    
    // Allocate some objects
    for (int i = 0; i < 20; i++) {
        gc_alloc(gc, GC_TYPE_STRING, 32);
    }
    
    // Start incremental cycle
    gc_start_incremental(gc);
    TEST_ASSERT(gc_get_phase(gc) == GC_PHASE_MARK_ROOTS, "first phase should be MARK_ROOTS");
    
    // Step through the cycle
    int steps = 0;
    while (gc_step(gc)) {
        steps++;
        TEST_ASSERT(steps < 100, "should complete within reasonable steps");
    }
    
    TEST_ASSERT(!gc_is_collecting(gc), "should complete cycle");
    TEST_ASSERT(gc->stats.incremental_steps > 0, "should have recorded steps");
    
    gc_destroy(gc);
}

static void test_gc_incremental_collect_unreachable(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.incremental_step_size = 10;
    
    GC* gc = gc_create(&config);
    
    // Allocate objects that are NOT rooted (will be collected)
    for (int i = 0; i < 10; i++) {
        gc_alloc(gc, GC_TYPE_STRING, 32);
    }

    GCStats const before = gc_get_stats(gc);
    TEST_ASSERT(before.live_objects == 10, "should have 10 live objects");
    
    // Run incremental cycle
    gc_start_incremental(gc);
    gc_finish_cycle(gc);

    GCStats const after = gc_get_stats(gc);
    TEST_ASSERT(after.live_objects == 0, "should have 0 live objects after collection");
    TEST_ASSERT(after.objects_freed == 10, "should have freed 10 objects");
    TEST_ASSERT(after.incremental_cycles == 1, "should have 1 incremental cycle");
    
    gc_destroy(gc);
}

static void test_gc_incremental_preserves_rooted(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.incremental_step_size = 10;
    
    GC* gc = gc_create(&config);
    
    // Allocate and root some objects
    void* rooted = gc_alloc(gc, GC_TYPE_STRING, 32);
    GCObject* rooted_obj = gc_get_header(rooted);
    gc_push_root(gc, &rooted_obj, "test_root");
    
    // Allocate unrooted objects
    for (int i = 0; i < 5; i++) {
        gc_alloc(gc, GC_TYPE_STRING, 32);
    }
    
    // Run incremental cycle
    gc_start_incremental(gc);
    gc_finish_cycle(gc);

    GCStats const after = gc_get_stats(gc);
    TEST_ASSERT(after.live_objects == 1, "rooted object should survive");
    TEST_ASSERT(after.objects_freed == 5, "unrooted objects should be freed");
    
    gc_pop_root(gc);
    gc_destroy(gc);
}

static void test_gc_write_barrier(void) {
    GC* gc = gc_create_default();
    
    // Allocate objects
    void* parent_data = gc_alloc(gc, GC_TYPE_OBJECT, sizeof(TestRefObject));
    void* child_data = gc_alloc(gc, GC_TYPE_STRING, 32);
    
    GCObject* parent = gc_get_header(parent_data);
    GCObject* child = gc_get_header(child_data);
    
    // Root the parent
    gc_push_root(gc, &parent, "parent");
    
    // Start incremental marking
    gc_start_incremental(gc);
    gc_step(gc);  // Mark roots phase - parent gets marked
    
    // Parent should be marked, child should NOT be marked yet
    TEST_ASSERT(parent->marked == true, "parent should be marked");
    
    // Record child's state before write barrier
    bool const child_was_marked = child->marked;
    GCStats const before = gc_get_stats(gc);

    // Simulate creating a reference from parent (black) to child (white)
    // This should trigger the write barrier if child is white
    gc_write_barrier(gc, parent, child);
    
    // If child was not marked before, the barrier should have marked it
    if (!child_was_marked) {
        TEST_ASSERT(child->marked == true, "child should now be marked after write barrier");
        GCStats const after = gc_get_stats(gc);
        TEST_ASSERT(after.write_barrier_hits > before.write_barrier_hits,
                    "write barrier should have been triggered");
    }
    // If child was already marked, that's also fine - barrier is a no-op
    
    // Finish collection
    gc_finish_cycle(gc);
    
    gc_pop_root(gc);
    gc_destroy(gc);
}

static void test_gc_foundation_measurements(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.incremental_enabled = true;
    config.incremental_step_size = 8;
    config.incremental_time_budget_us = 200;

    GC* gc = gc_create(&config);
    TEST_ASSERT(gc != nullptr, "should create measured GC");
    gc_register_mark_callback(gc, GC_TYPE_FUNCTION, mark_ref_object);

    // A function-shaped object retains a child through the mark callback.
    TestRefObject* closure = (TestRefObject*)gc_alloc(gc, GC_TYPE_FUNCTION,
                                                       sizeof(TestRefObject));
    closure->ref1 = gc_get_header(gc_alloc(gc, GC_TYPE_STRING, 128));
    closure->ref2 = nullptr;
    GCObject* closure_root = gc_get_header(closure);
    gc_push_root(gc, &closure_root, "foundation_closure");

    // A pinned native handle must survive collection until its owner releases it.
    GCObject* native_handle = gc_get_header(gc_alloc(gc, GC_TYPE_NATIVE, 65536));
    gc_pin(native_handle);
    for (int i = 0; i < 64; ++i) {
        gc_alloc(gc, GC_TYPE_STRING, 128);
    }

    GCStats const before = gc_get_stats(gc);
    TEST_ASSERT(before.peak_heap_size >= 65536, "large allocation should reach peak stats");
    TEST_ASSERT(before.objects_allocated >= 66, "workload should record all allocations");

    TEST_ASSERT(gc_start_incremental(gc), "measured workload should start incremental GC");
    gc_finish_cycle(gc);
    GCStats const retained = gc_get_stats(gc);
    TEST_ASSERT(retained.incremental_cycles == 1, "workload should complete one incremental cycle");
    TEST_ASSERT(retained.live_objects == 3, "closure, child, and native handle should survive");

    printf("GC foundation measurements: peak=%zu bytes incremental_us=%llu live=%zu last_gc_us=%llu\n",
           retained.peak_heap_size,
           (unsigned long long)retained.total_incremental_time_us,
           retained.live_objects,
           (unsigned long long)retained.last_gc_time_us);

    gc_unpin(native_handle);
    gc_pop_root(gc);
    gc_collect(gc);
    GCStats const released = gc_get_stats(gc);
    TEST_ASSERT(released.live_objects == 0, "released workload should collect all objects");
    TEST_ASSERT(released.current_heap_size == 0, "released workload should have empty heap");
    gc_destroy(gc);
}

static void test_gc_incremental_with_maybe_collect(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.incremental_enabled = true;
    config.gc_threshold = 500;
    config.incremental_step_size = 20;
    
    GC* gc = gc_create(&config);
    
    // Allocate to trigger incremental collection via maybe_collect
    for (int i = 0; i < 50; i++) {
        gc_alloc(gc, GC_TYPE_STRING, 32);
        gc_maybe_collect(gc);  // This should use incremental when enabled
    }
    
    // Finish any in-progress cycle
    gc_finish_cycle(gc);

    GCStats const stats = gc_get_stats(gc);
    // With incremental enabled and threshold exceeded, we should see incremental activity
    TEST_ASSERT(stats.incremental_steps > 0 || stats.gc_count > 0,
                "should have done some collection");
    
    gc_destroy(gc);
}

static void test_gc_step_timed(void) {
    GCConfig config = GC_DEFAULT_CONFIG;
    config.incremental_step_size = 1;  // Very small steps
    config.incremental_time_budget_us = 100;  // 100 microseconds budget
    
    GC* gc = gc_create(&config);
    
    // Allocate objects
    for (int i = 0; i < 100; i++) {
        gc_alloc(gc, GC_TYPE_STRING, 32);
    }
    
    // Start cycle
    gc_start_incremental(gc);
    
    // Run with time budget - should complete cycle eventually
    int iterations = 0;
    while (gc_step_timed(gc)) {
        iterations++;
        TEST_ASSERT(iterations < 1000, "should complete within reasonable iterations");
    }
    
    TEST_ASSERT(!gc_is_collecting(gc), "cycle should be complete");
    
    gc_destroy(gc);
}

// ============================================================================
// LT-024.5 product-control regression matrix
// ============================================================================

static void verify_gc_manual_and_pressure_controls(void) {
    // Manual STW collect (server/game/tool OK at boundaries).
    {
        GC* gc = gc_create_default();
        void* keep = gc_alloc(gc, GC_TYPE_STRING, 64);
        GCObject* rooted = gc_get_header(keep);
        gc_push_root(gc, &rooted, "matrix_keep");
        gc_alloc(gc, GC_TYPE_STRING, 64);  // unreachable
        gc_collect(gc);
        GCStats const stats = gc_get_stats(gc);
        TEST_ASSERT(stats.gc_count >= 1, "manual collect must run a cycle");
        TEST_ASSERT(stats.live_objects == 1, "rooted object survives collect");
        gc_pop_root(gc);
        gc_destroy(gc);
    }

    // Automatic pressure via maybe_collect (default for all profiles).
    {
        GCConfig config = GC_DEFAULT_CONFIG;
        config.gc_threshold = 256;
        GC* gc = gc_create(&config);
        for (int i = 0; i < 20; i++) {
            gc_alloc(gc, GC_TYPE_STRING, 64);
        }
        gc_maybe_collect(gc);
        GCStats const stats = gc_get_stats(gc);
        TEST_ASSERT(stats.gc_count >= 1, "maybe_collect must collect under pressure");
        gc_destroy(gc);
    }

}

static void verify_gc_incremental_and_heap_controls(void) {
    // Incremental enable + budgets + finish_cycle (prefer server/game soft pacing).
    {
        GCConfig config = GC_DEFAULT_CONFIG;
        config.incremental_enabled = true;
        config.incremental_step_size = 2;
        config.incremental_time_budget_us = 200;
        config.gc_threshold = 256;
        GC* gc = gc_create(&config);
        for (int i = 0; i < 40; i++) {
            gc_alloc(gc, GC_TYPE_STRING, 32);
            gc_maybe_collect(gc);
        }
        if (gc_is_collecting(gc)) {
            gc_finish_cycle(gc);
        }
        TEST_ASSERT(!gc_is_collecting(gc), "finish_cycle must idle the collector");
        GCStats const stats = gc_get_stats(gc);
        TEST_ASSERT(stats.incremental_steps > 0 || stats.gc_count > 0,
                    "incremental path must perform collection work");
        gc_destroy(gc);
    }

    // Heap ceiling fail-null (OK for isolation/batch caps).
    {
        GCConfig config = GC_DEFAULT_CONFIG;
        config.max_heap_size = 1024;
        config.gc_threshold = 1 << 20;
        GC* gc = gc_create(&config);
        void const* last_ok = nullptr;
        int failed = 0;
        for (int i = 0; i < 32; i++) {
            void* p = gc_alloc(gc, GC_TYPE_STRING, 128);
            if (p == nullptr) {
                failed = 1;
                break;
            }
            last_ok = p;
            gc_pin(gc_get_header(p));
        }
        TEST_ASSERT(last_ok != nullptr, "heap limit allows some allocations");
        TEST_ASSERT(failed == 1, "heap limit must eventually fail-null");
        gc_destroy(gc);
    }
}

static void test_gc_control_product_matrix(void) {
    verify_gc_manual_and_pressure_controls();
    verify_gc_incremental_and_heap_controls();
}

// ============================================================================
// LT-025.4 finalizer / pin / barrier / root verification matrix
// ============================================================================

static void verify_gc_root_and_pin_controls(void) {
    // Roots: push/pop keeps object; remove root allows collect.
    {
        GC* gc = gc_create_default();
        void* data = gc_alloc(gc, GC_TYPE_STRING, 32);
        GCObject* obj = gc_get_header(data);
        gc_push_root(gc, &obj, "lt0254_root");
        gc_collect(gc);
        TEST_ASSERT(gc_get_stats(gc).live_objects == 1, "rooted object survives");
        gc_pop_root(gc);
        gc_collect(gc);
        TEST_ASSERT(gc_get_stats(gc).live_objects == 0, "unrooted object is collected");
        gc_destroy(gc);
    }

    // Pinning: pin survives without roots; unpin allows collect.
    {
        GC* gc = gc_create_default();
        void* data = gc_alloc(gc, GC_TYPE_NATIVE, 32);
        GCObject* obj = gc_get_header(data);
        gc_pin(obj);
        gc_collect(gc);
        TEST_ASSERT(gc_get_stats(gc).live_objects == 1, "pinned object survives");
        gc_unpin(obj);
        gc_collect(gc);
        TEST_ASSERT(gc_get_stats(gc).live_objects == 0, "unpinned object is collected");
        gc_destroy(gc);
    }

}

static void verify_gc_finalizer_and_barrier_controls(void) {
    // Finalizer: runs once for unreachable FINALIZER object; not for rooted.
    {
        GC* gc = gc_create_default();
        finalizer_call_count = 0;
        finalized_data = nullptr;
        gc_register_finalizer(gc, GC_TYPE_NATIVE, test_finalizer);

        void* rooted_data = gc_alloc_flags(gc, GC_TYPE_NATIVE, 32, GC_FLAG_FINALIZER);
        GCObject* rooted = gc_get_header(rooted_data);
        gc_push_root(gc, &rooted, "lt0254_fin_root");
        void const* dead = gc_alloc_flags(gc, GC_TYPE_NATIVE, 32, GC_FLAG_FINALIZER);
        TEST_ASSERT(dead != nullptr, "finalizer object allocates");
        gc_collect(gc);
        TEST_ASSERT(finalizer_call_count == 1, "finalizer once for unreachable");
        TEST_ASSERT(finalized_data == dead, "finalizer sees dead object");
        gc_pop_root(gc);
        gc_destroy(gc);
    }

    // Write barrier: black→white edge during incremental mark shades child.
    {
        GC* gc = gc_create_default();
        void* parent_data = gc_alloc(gc, GC_TYPE_OBJECT, sizeof(TestRefObject));
        void* child_data = gc_alloc(gc, GC_TYPE_STRING, 16);
        GCObject* parent = gc_get_header(parent_data);
        GCObject* child = gc_get_header(child_data);
        gc_push_root(gc, &parent, "lt0254_wb_parent");
        gc_start_incremental(gc);
        gc_step(gc);
        TEST_ASSERT(parent->marked, "parent marked after root step");
        if (!child->marked) {
            size_t const hits_before = gc_get_stats(gc).write_barrier_hits;
            gc_write_barrier(gc, parent, child);
            TEST_ASSERT(child->marked, "write barrier marks white child");
            TEST_ASSERT(gc_get_stats(gc).write_barrier_hits > hits_before,
                        "write barrier hit counted");
        }
        gc_finish_cycle(gc);
        gc_pop_root(gc);
        gc_destroy(gc);
    }
}

static void test_gc_finalizer_pin_barrier_roots(void) {
    verify_gc_root_and_pin_controls();
    verify_gc_finalizer_and_barrier_controls();
}

// ============================================================================
// Main
// ============================================================================

static void run_gc_creation_and_allocation_tests(void) {
    TEST_RUN(test_gc_create_default);
    TEST_RUN(test_gc_create_with_config);
    TEST_RUN(test_gc_destroy_null);
    
    // Allocation tests
    TEST_RUN(test_gc_alloc_basic);
    TEST_RUN(test_gc_alloc_multiple);
    TEST_RUN(test_gc_get_header_and_data);
    TEST_RUN(test_gc_object_size);
}

static void run_gc_root_and_collection_tests(void) {
    TEST_RUN(test_gc_push_pop_root);
    TEST_RUN(test_gc_add_remove_root);
    
    // Collection tests
    TEST_RUN(test_gc_collect_unreachable);
    TEST_RUN(test_gc_collect_preserves_rooted);
    TEST_RUN(test_gc_collect_multiple_cycles);
}

static void run_gc_object_lifetime_tests(void) {
    // Object reference tests
    TEST_RUN(test_gc_mark_references);
    
    // Pinning tests
    TEST_RUN(test_gc_pin_unpin);
    
    // Finalizer tests
    TEST_RUN(test_gc_finalizer);
    TEST_RUN(test_gc_finalizer_not_called_for_rooted);
}

static void run_gc_limits_and_stats_tests(void) {
    // Stress mode tests
    TEST_RUN(test_gc_stress_mode);
    
    // Statistics tests
    TEST_RUN(test_gc_stats_tracking);
    TEST_RUN(test_gc_reset_stats);
    
    // Heap limit tests
    TEST_RUN(test_gc_heap_limit);
    
    // Type name tests
    TEST_RUN(test_gc_type_names);
}

static void run_gc_maybe_collect_tests(void) {
    // Maybe collect tests
    TEST_RUN(test_gc_maybe_collect);
}

static void run_gc_incremental_phase_tests(void) {
    // Incremental collection tests
    TEST_RUN(test_gc_incremental_config);
    TEST_RUN(test_gc_incremental_phases);
    TEST_RUN(test_gc_start_incremental);
    TEST_RUN(test_gc_incremental_step);
}

static void run_gc_incremental_collection_tests(void) {
    TEST_RUN(test_gc_incremental_collect_unreachable);
    TEST_RUN(test_gc_incremental_preserves_rooted);
    TEST_RUN(test_gc_write_barrier);
    TEST_RUN(test_gc_foundation_measurements);
    TEST_RUN(test_gc_incremental_with_maybe_collect);
    TEST_RUN(test_gc_step_timed);
}

static void run_gc_product_regression_tests(void) {
    // LT-024.5 product-control regression matrix
    TEST_RUN(test_gc_control_product_matrix);

    // LT-025.4 finalizer / pin / barrier / root verification matrix
    TEST_RUN(test_gc_finalizer_pin_barrier_roots);
}

int main(void) {
    TEST_BEGIN();
    run_gc_creation_and_allocation_tests();
    run_gc_root_and_collection_tests();
    run_gc_object_lifetime_tests();
    run_gc_limits_and_stats_tests();
    run_gc_maybe_collect_tests();
    run_gc_incremental_phase_tests();
    run_gc_incremental_collection_tests();
    run_gc_product_regression_tests();
    
    TEST_END();
}
