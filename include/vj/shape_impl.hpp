#pragma once

#include "vj/shape.hpp"

namespace vj::vm {

uint32_t shape_hash_name_impl(const char* name);
const char* shape_intern_name_impl(ShapeRegistry* registry, const char* name);
ShapeRegistry* shape_registry_create_impl(void);
void shape_registry_destroy_impl(ShapeRegistry* registry);
Shape* shape_get_empty_impl(ShapeRegistry* registry);
Shape* shape_create_impl(ShapeRegistry* registry, Shape* parent, const char* class_name);
Shape* shape_add_property_impl(ShapeRegistry* registry, Shape* current, const char* name,
                               PropertyAttributes attrs);
Shape* shape_delete_property_impl(ShapeRegistry* registry, Shape* current, const char* name);
const PropertyDescriptor* shape_lookup_property_impl(const Shape* shape, const char* name);
const PropertyDescriptor* shape_lookup_property_hash_impl(const Shape* shape, const char* name,
                                                          uint32_t hash);
int32_t shape_get_offset_impl(const Shape* shape, const char* name);
bool shape_compatible_impl(const Shape* a, const Shape* b, const char* property);
Shape* shape_freeze_impl(ShapeRegistry* registry, Shape* shape);
Shape* shape_seal_impl(ShapeRegistry* registry, Shape* shape);
Shape* shape_prevent_extensions_impl(ShapeRegistry* registry, Shape* shape);
Shape* shape_to_dictionary_impl(ShapeRegistry* registry, Shape* shape);
ShapedObject* shaped_object_create_impl(Shape* shape, size_t inline_slots);
void shaped_object_destroy_impl(ShapedObject* object);
bool shaped_object_get_impl(ShapedObject* obj, const char* name, uint64_t* out_value);
bool shaped_object_set_impl(ShapedObject* obj, ShapeRegistry* registry, const char* name,
                            uint64_t value);
bool shaped_object_delete_impl(ShapedObject* obj, ShapeRegistry* registry, const char* name);
bool shaped_object_has_own_impl(const ShapedObject* obj, const char* name);
void shaped_object_transition_impl(ShapedObject* obj, Shape* new_shape);
void ic_init_impl(PolymorphicIC* ic);
bool ic_lookup_impl(PolymorphicIC* ic, Shape* shape, uint16_t* out_offset);
void ic_update_impl(PolymorphicIC* ic, Shape* shape, uint16_t offset, SlotType type);
ICState ic_get_state_impl(const PolymorphicIC* ic);
void ic_reset_impl(PolymorphicIC* ic);
bool ic_get_property_impl(PolymorphicIC* ic, ShapeRegistry* registry, ShapedObject* obj,
                          const char* name, uint64_t* out_value);
bool ic_set_property_impl(PolymorphicIC* ic, ShapeRegistry* registry, ShapedObject* obj,
                          const char* name, uint64_t value);
void shape_get_stats_impl(const ShapeRegistry* registry, size_t* shape_count,
                          size_t* transition_count, size_t* cache_hits, size_t* cache_misses);
void shape_print_stats_impl(const ShapeRegistry* registry);
void shape_dump_impl(const Shape* shape, int indent);
bool shape_equals_impl(const Shape* a, const Shape* b);
size_t shape_depth_impl(const Shape* shape);
bool shape_is_dictionary_impl(const Shape* shape);

} // namespace vj::vm
