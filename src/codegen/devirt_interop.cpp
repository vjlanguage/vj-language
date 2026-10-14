/** C ABI facade for the C++20 devirtualization implementation. */

#include "vj/devirt.hpp"
#include "vj/devirt_impl.hpp"

#define DEV(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
DEV(ClassHierarchy*, class_hierarchy_create, (void), ())
DEV(void, class_hierarchy_destroy, (ClassHierarchy* h), (h))
DEV(TypeInfo*, class_hierarchy_add_type, (ClassHierarchy* h, const char* n, TypeInfo* p), (h, n, p))
DEV(TypeInfo*, class_hierarchy_find_type, (ClassHierarchy* h, const char* n), (h, n))
DEV(bool, type_is_subtype_of, (const TypeInfo* s, const TypeInfo* t), (s, t))
DEV(bool, type_is_monomorphic, (const TypeInfo* t), (t))
DEV(size_t, type_get_concrete_subtypes, (const TypeInfo* t, TypeInfo** out, size_t n), (t, out, n))
DEV(DevirtContext*, devirt_context_create, (const DevirtConfig* c), (c))
DEV(void, devirt_context_destroy, (DevirtContext* c), (c))
DEV(DevirtConfig, devirt_default_config, (void), ())
DEV(bool, devirt_build_hierarchy, (DevirtContext* c, struct IRModule* m), (c, m))
DEV(size_t, devirt_find_call_sites, (DevirtContext* c, struct IRFunction* f), (c, f))
DEV(bool, devirt_analyze_call_site, (DevirtContext* c, CallSite* s), (c, s))
DEV(bool, devirt_cha_analyze, (DevirtContext* c, CallSite* s), (c, s))
DEV(bool, devirt_propagate_types, (DevirtContext* c, struct IRFunction* f), (c, f))
DEV(bool, devirt_transform_call_site, (DevirtContext* c, CallSite* s), (c, s))
DEV(bool, devirt_insert_guard, (DevirtContext* c, CallSite* s, TypeInfo* t), (c, s, t))
DEV(size_t, devirt_optimize_module, (DevirtContext* c, struct IRModule* m), (c, m))
DEV(size_t, devirt_optimize_function, (DevirtContext* c, struct IRFunction* f), (c, f))
DEV(const DevirtStats*, devirt_get_stats, (const DevirtContext* c), (c))
DEV(void, devirt_reset_stats, (DevirtContext* c), (c))
DEV(void, devirt_print_report, (const DevirtContext* c, FILE* out), (c, out))
DEV(size_t, devirtualization_pass, (struct IRModule* m), (m))
#undef DEV
