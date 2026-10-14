#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/gc.hpp"
namespace vj::runtime {
GC* gc_create_impl(const GCConfig* config);
GC* gc_create_default_impl(void);
void gc_destroy_impl(GC* gc);
void* gc_alloc_impl(GC* gc, GCType type, size_t size);
void* gc_alloc_flags_impl(GC* gc, GCType type, size_t size, uint8_t flags);
void* gc_realloc_impl(GC* gc, void* ptr, size_t old_size, size_t new_size);
GCObject* gc_get_header_impl(void* ptr);
void* gc_get_data_impl(GCObject* obj);
void gc_push_root_impl(GC* gc, GCObject** location, const char* name);
void gc_pop_root_impl(GC* gc);
GCRoot* gc_add_root_impl(GC* gc, GCObject** location, GCRootType type, const char* name);
void gc_remove_root_impl(GC* gc, GCRoot* root);
void gc_collect_impl(GC* gc);
void gc_maybe_collect_impl(GC* gc);
void gc_mark_object_impl(GC* gc, GCObject* object);
void gc_mark_value_impl(GC* gc, void* ptr);
bool gc_start_incremental_impl(GC* gc);
bool gc_step_impl(GC* gc);
bool gc_step_timed_impl(GC* gc);
void gc_finish_cycle_impl(GC* gc);
bool gc_is_collecting_impl(const GC* gc);
GCPhase gc_get_phase_impl(const GC* gc);
const char* gc_phase_name_impl(GCPhase phase);
void gc_write_barrier_impl(GC* gc, GCObject* parent, GCObject* child);
void gc_register_mark_callback_impl(GC* gc, GCType type, GCMarkCallback* callback);
void gc_register_finalizer_impl(GC* gc, GCType type, GCFinalizer* finalizer);
void gc_pin_impl(GCObject* object);
void gc_unpin_impl(GCObject* object);
bool gc_is_pinned_impl(const GCObject* object);
GCType gc_get_type_impl(const GCObject* object);
size_t gc_get_size_impl(const GCObject* object);
GCStats gc_get_stats_impl(const GC* gc);
void gc_reset_stats_impl(GC* gc);
void gc_print_stats_impl(const GC* gc);
void gc_dump_objects_impl(const GC* gc);
const char* gc_type_name_impl(GCType type);
void gc_enable_stress_impl(GC* gc);
void gc_disable_stress_impl(GC* gc);
void gc_enable_logging_impl(GC* gc);
void gc_disable_logging_impl(GC* gc);
}  // namespace vj::runtime
