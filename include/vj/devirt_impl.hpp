#pragma once

#include "vj/devirt.hpp"

namespace vj::codegen {

ClassHierarchy* class_hierarchy_create_impl(void);
void class_hierarchy_destroy_impl(ClassHierarchy* hierarchy);
TypeInfo* class_hierarchy_add_type_impl(ClassHierarchy* hierarchy, const char* name, TypeInfo* parent);
TypeInfo* class_hierarchy_find_type_impl(ClassHierarchy* hierarchy, const char* name);
bool type_is_subtype_of_impl(const TypeInfo* subtype, const TypeInfo* supertype);
bool type_is_monomorphic_impl(const TypeInfo* type);
size_t type_get_concrete_subtypes_impl(const TypeInfo* type, TypeInfo** out_subtypes, size_t max_count);
DevirtContext* devirt_context_create_impl(const DevirtConfig* config);
void devirt_context_destroy_impl(DevirtContext* ctx);
DevirtConfig devirt_default_config_impl(void);
bool devirt_build_hierarchy_impl(DevirtContext* ctx, struct IRModule* module);
size_t devirt_find_call_sites_impl(DevirtContext* ctx, struct IRFunction* func);
bool devirt_analyze_call_site_impl(DevirtContext* ctx, CallSite* site);
bool devirt_cha_analyze_impl(DevirtContext* ctx, CallSite* site);
bool devirt_propagate_types_impl(DevirtContext* ctx, struct IRFunction* func);
bool devirt_transform_call_site_impl(DevirtContext* ctx, CallSite* site);
bool devirt_insert_guard_impl(DevirtContext* ctx, CallSite* site, TypeInfo* expected_type);
size_t devirt_optimize_module_impl(DevirtContext* ctx, struct IRModule* module);
size_t devirt_optimize_function_impl(DevirtContext* ctx, struct IRFunction* func);
const DevirtStats* devirt_get_stats_impl(const DevirtContext* ctx);
void devirt_reset_stats_impl(DevirtContext* ctx);
void devirt_print_report_impl(const DevirtContext* ctx, FILE* out);
size_t devirtualization_pass_impl(struct IRModule* module);

} // namespace vj::codegen
