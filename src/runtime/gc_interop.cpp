/** @file gc_interop.cpp */
#include "vj/runtime/gc_impl.hpp"
#include "vj/gc.hpp"
GC* gc_create(const GCConfig* config) {
    return vj::runtime::gc_create_impl(config);
}

GC* gc_create_default(void) {
    return vj::runtime::gc_create_default_impl();
}

void gc_destroy(GC* gc) {
    vj::runtime::gc_destroy_impl(gc);
}

void* gc_alloc(GC* gc, GCType type, size_t size) {
    return vj::runtime::gc_alloc_impl(gc, type, size);
}

void* gc_alloc_flags(GC* gc, GCType type, size_t size, uint8_t flags) {
    return vj::runtime::gc_alloc_flags_impl(gc, type, size, flags);
}

void* gc_realloc(GC* gc, void* ptr, size_t old_size, size_t new_size) {
    return vj::runtime::gc_realloc_impl(gc, ptr, old_size, new_size);
}

GCObject* gc_get_header(void* ptr) {
    return vj::runtime::gc_get_header_impl(ptr);
}

void* gc_get_data(GCObject* obj) {
    return vj::runtime::gc_get_data_impl(obj);
}

void gc_push_root(GC* gc, GCObject** location, const char* name) {
    vj::runtime::gc_push_root_impl(gc, location, name);
}

void gc_pop_root(GC* gc) {
    vj::runtime::gc_pop_root_impl(gc);
}

GCRoot* gc_add_root(GC* gc, GCObject** location, GCRootType type, const char* name) {
    return vj::runtime::gc_add_root_impl(gc, location, type, name);
}

void gc_remove_root(GC* gc, GCRoot* root) {
    vj::runtime::gc_remove_root_impl(gc, root);
}

void gc_collect(GC* gc) {
    vj::runtime::gc_collect_impl(gc);
}

void gc_maybe_collect(GC* gc) {
    vj::runtime::gc_maybe_collect_impl(gc);
}

void gc_mark_object(GC* gc, GCObject* object) {
    vj::runtime::gc_mark_object_impl(gc, object);
}

void gc_mark_value(GC* gc, void* ptr) {
    vj::runtime::gc_mark_value_impl(gc, ptr);
}

bool gc_start_incremental(GC* gc) {
    return vj::runtime::gc_start_incremental_impl(gc);
}

bool gc_step(GC* gc) {
    return vj::runtime::gc_step_impl(gc);
}

bool gc_step_timed(GC* gc) {
    return vj::runtime::gc_step_timed_impl(gc);
}

void gc_finish_cycle(GC* gc) {
    vj::runtime::gc_finish_cycle_impl(gc);
}

bool gc_is_collecting(const GC* gc) {
    return vj::runtime::gc_is_collecting_impl(gc);
}

GCPhase gc_get_phase(const GC* gc) {
    return vj::runtime::gc_get_phase_impl(gc);
}

const char* gc_phase_name(GCPhase phase) {
    return vj::runtime::gc_phase_name_impl(phase);
}

void gc_write_barrier(GC* gc, GCObject* parent, GCObject* child) {
    vj::runtime::gc_write_barrier_impl(gc, parent, child);
}

void gc_register_mark_callback(GC* gc, GCType type, GCMarkCallback* callback) {
    vj::runtime::gc_register_mark_callback_impl(gc, type, callback);
}

void gc_register_finalizer(GC* gc, GCType type, GCFinalizer* finalizer) {
    vj::runtime::gc_register_finalizer_impl(gc, type, finalizer);
}

void gc_pin(GCObject* object) {
    vj::runtime::gc_pin_impl(object);
}

void gc_unpin(GCObject* object) {
    vj::runtime::gc_unpin_impl(object);
}

bool gc_is_pinned(const GCObject* object) {
    return vj::runtime::gc_is_pinned_impl(object);
}

GCType gc_get_type(const GCObject* object) {
    return vj::runtime::gc_get_type_impl(object);
}

size_t gc_get_size(const GCObject* object) {
    return vj::runtime::gc_get_size_impl(object);
}

GCStats gc_get_stats(const GC* gc) {
    return vj::runtime::gc_get_stats_impl(gc);
}

void gc_reset_stats(GC* gc) {
    vj::runtime::gc_reset_stats_impl(gc);
}

void gc_print_stats(const GC* gc) {
    vj::runtime::gc_print_stats_impl(gc);
}

void gc_dump_objects(const GC* gc) {
    vj::runtime::gc_dump_objects_impl(gc);
}

const char* gc_type_name(GCType type) {
    return vj::runtime::gc_type_name_impl(type);
}

void gc_enable_stress(GC* gc) {
    vj::runtime::gc_enable_stress_impl(gc);
}

void gc_disable_stress(GC* gc) {
    vj::runtime::gc_disable_stress_impl(gc);
}

void gc_enable_logging(GC* gc) {
    vj::runtime::gc_enable_logging_impl(gc);
}

void gc_disable_logging(GC* gc) {
    vj::runtime::gc_disable_logging_impl(gc);
}
