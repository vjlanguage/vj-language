/**
 * @file gen_gc_interop.cpp
 * @brief C ABI bridge for the generational GC implementation.
 */
#include "vj/runtime/gen_gc_impl.hpp"

#include "vj/gen_gc.hpp"
#include "vj/gc.hpp"

const GenGCConfig GEN_GC_DEFAULT_CONFIG = vj::runtime::detail::kDefaultConfig;

GenGC* gen_gc_create(const GenGCConfig* config) {
    return vj::runtime::gen_gc_create_impl(config);
}

GenGC* gen_gc_create_default(void) {
    return vj::runtime::gen_gc_create_default_impl();
}

void gen_gc_destroy(GenGC* gc) {
    vj::runtime::gen_gc_destroy_impl(gc);
}

void* gen_gc_alloc(GenGC* gc, GCType type, size_t size) {
    return vj::runtime::gen_gc_alloc_impl(gc, type, size);
}

void* gen_gc_alloc_flags(GenGC* gc, GCType type, size_t size, uint8_t flags) {
    return vj::runtime::gen_gc_alloc_flags_impl(gc, type, size, flags);
}

void* gen_gc_alloc_old(GenGC* gc, GCType type, size_t size) {
    return vj::runtime::gen_gc_alloc_old_impl(gc, type, size);
}

GenGCObject* gen_gc_get_header(void* ptr) {
    return vj::runtime::gen_gc_get_header_impl(ptr);
}

void* gen_gc_get_data(GenGCObject* obj) {
    return vj::runtime::gen_gc_get_data_impl(obj);
}

void gen_gc_minor_collect(GenGC* gc) {
    vj::runtime::gen_gc_minor_collect_impl(gc);
}

void gen_gc_major_collect(GenGC* gc) {
    vj::runtime::gen_gc_major_collect_impl(gc);
}

void gen_gc_maybe_collect(GenGC* gc) {
    vj::runtime::gen_gc_maybe_collect_impl(gc);
}

void gen_gc_collect(GenGC* gc) {
    vj::runtime::gen_gc_collect_impl(gc);
}

void gen_gc_mark_object(GenGC* gc, GenGCObject* object) {
    vj::runtime::gen_gc_mark_object_impl(gc, object);
}

void gen_gc_mark_value(GenGC* gc, void* ptr) {
    vj::runtime::gen_gc_mark_value_impl(gc, ptr);
}

void gen_gc_push_root(GenGC* gc, GenGCObject** location, const char* name) {
    vj::runtime::gen_gc_push_root_impl(gc, location, name);
}

void gen_gc_pop_root(GenGC* gc) {
    vj::runtime::gen_gc_pop_root_impl(gc);
}

GCRoot* gen_gc_add_root(GenGC* gc, GenGCObject** location, GCRootType type, const char* name) {
    return vj::runtime::gen_gc_add_root_impl(gc, location, type, name);
}

void gen_gc_remove_root(GenGC* gc, GCRoot* root) {
    vj::runtime::gen_gc_remove_root_impl(gc, root);
}

void gen_gc_register_mark_callback(GenGC* gc, GCType type, GCMarkCallback* callback) {
    vj::runtime::gen_gc_register_mark_callback_impl(gc, type, callback);
}

void gen_gc_register_finalizer(GenGC* gc, GCType type, GCFinalizer* finalizer) {
    vj::runtime::gen_gc_register_finalizer_impl(gc, type, finalizer);
}

GenGCGeneration gen_gc_get_generation(const GenGCObject* object) {
    return vj::runtime::gen_gc_get_generation_impl(object);
}

uint8_t gen_gc_get_age(const GenGCObject* object) {
    return vj::runtime::gen_gc_get_age_impl(object);
}

void gen_gc_pin(GenGCObject* object) {
    vj::runtime::gen_gc_pin_impl(object);
}

void gen_gc_unpin(GenGCObject* object) {
    vj::runtime::gen_gc_unpin_impl(object);
}

GenGCStats gen_gc_get_stats(const GenGC* gc) {
    return vj::runtime::gen_gc_get_stats_impl(gc);
}

void gen_gc_reset_stats(GenGC* gc) {
    vj::runtime::gen_gc_reset_stats_impl(gc);
}

void gen_gc_print_stats(const GenGC* gc) {
    vj::runtime::gen_gc_print_stats_impl(gc);
}

void gen_gc_dump_objects(const GenGC* gc) {
    vj::runtime::gen_gc_dump_objects_impl(gc);
}

void gen_gc_memory_summary(const GenGC* gc, size_t* nursery_used, size_t* old_gen_used, size_t* large_obj_used) {
    vj::runtime::gen_gc_memory_summary_impl(gc, nursery_used, old_gen_used, large_obj_used);
}

void gen_gc_enable_stress(GenGC* gc) {
    vj::runtime::gen_gc_enable_stress_impl(gc);
}

void gen_gc_disable_stress(GenGC* gc) {
    vj::runtime::gen_gc_disable_stress_impl(gc);
}

void gen_gc_enable_logging(GenGC* gc) {
    vj::runtime::gen_gc_enable_logging_impl(gc);
}

void gen_gc_disable_logging(GenGC* gc) {
    vj::runtime::gen_gc_disable_logging_impl(gc);
}

bool gen_gc_verify_heap(GenGC* gc) {
    return vj::runtime::gen_gc_verify_heap_impl(gc);
}
