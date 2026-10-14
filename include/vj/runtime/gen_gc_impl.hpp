#pragma once
/** @file gen_gc_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/gen_gc.hpp"
#include "vj/gc.hpp"
namespace vj::runtime {
GenGC* gen_gc_create_impl(const GenGCConfig* config);
GenGC* gen_gc_create_default_impl(void);
void gen_gc_destroy_impl(GenGC* gc);
void* gen_gc_alloc_impl(GenGC* gc, GCType type, size_t size);
void* gen_gc_alloc_flags_impl(GenGC* gc, GCType type, size_t size, uint8_t flags);
void* gen_gc_alloc_old_impl(GenGC* gc, GCType type, size_t size);
GenGCObject* gen_gc_get_header_impl(void* ptr);
void* gen_gc_get_data_impl(GenGCObject* obj);
void gen_gc_minor_collect_impl(GenGC* gc);
void gen_gc_major_collect_impl(GenGC* gc);
void gen_gc_maybe_collect_impl(GenGC* gc);
void gen_gc_collect_impl(GenGC* gc);
void gen_gc_mark_object_impl(GenGC* gc, GenGCObject* object);
void gen_gc_mark_value_impl(GenGC* gc, void* ptr);
void gen_gc_push_root_impl(GenGC* gc, GenGCObject** location, const char* name);
void gen_gc_pop_root_impl(GenGC* gc);
GCRoot* gen_gc_add_root_impl(GenGC* gc, GenGCObject** location, GCRootType type, const char* name);
void gen_gc_remove_root_impl(GenGC* gc, GCRoot* root);
void gen_gc_register_mark_callback_impl(GenGC* gc, GCType type, GCMarkCallback* callback);
void gen_gc_register_finalizer_impl(GenGC* gc, GCType type, GCFinalizer* finalizer);
GenGCGeneration gen_gc_get_generation_impl(const GenGCObject* object);
uint8_t gen_gc_get_age_impl(const GenGCObject* object);
void gen_gc_pin_impl(GenGCObject* object);
void gen_gc_unpin_impl(GenGCObject* object);
GenGCStats gen_gc_get_stats_impl(const GenGC* gc);
void gen_gc_reset_stats_impl(GenGC* gc);
void gen_gc_print_stats_impl(const GenGC* gc);
void gen_gc_dump_objects_impl(const GenGC* gc);
void gen_gc_memory_summary_impl(const GenGC* gc, size_t* nursery_used, size_t* old_gen_used, size_t* large_obj_used);
void gen_gc_enable_stress_impl(GenGC* gc);
void gen_gc_disable_stress_impl(GenGC* gc);
void gen_gc_enable_logging_impl(GenGC* gc);
void gen_gc_disable_logging_impl(GenGC* gc);
bool gen_gc_verify_heap_impl(GenGC* gc);
}  // namespace vj::runtime

namespace vj::runtime::detail {
extern const GenGCConfig kDefaultConfig;
}
