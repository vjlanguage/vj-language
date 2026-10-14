/** C ABI facade for the C++20 copy-propagation implementation. */

#include "vj/copy_prop.hpp"
#include "vj/copy_prop_impl.hpp"

#define COPY(ret, name, args, call) ret name args { return vj::codegen::name##_impl call; }
COPY(CopyPropConfig, copy_prop_default_config, (void), ())
COPY(CopyPropConfig, copy_prop_aggressive_config, (void), ())
COPY(CopyTable*, copy_table_create, (size_t n), (n))
COPY(void, copy_table_destroy, (CopyTable* t), (t))
COPY(void, copy_table_clear, (CopyTable* t), (t))
COPY(bool, copy_table_add, (CopyTable* t, IRValue* d, IRValue* s), (t, d, s))
COPY(IRValue*, copy_table_lookup, (CopyTable* t, IRValue* d), (t, d))
COPY(IRValue*, copy_table_get_root, (CopyTable* t, IRValue* v), (t, v))
COPY(bool, copy_prop_is_copy, (IRInstruction* i), (i))
COPY(IRValue*, copy_prop_get_source, (IRInstruction* i), (i))
COPY(CopyTable*, copy_prop_build_table, (IRFunction* f), (f))
COPY(size_t, copy_prop_replace_uses, (IRFunction* f, CopyTable* t, CopyPropStats* s), (f, t, s))
COPY(bool, copy_prop_function, (IRFunction* f, const CopyPropConfig* c, CopyPropStats* s), (f, c, s))
COPY(bool, copy_prop_module, (IRModule* m, const CopyPropConfig* c, CopyPropStats* s), (m, c, s))
COPY(void, copy_prop_print_stats, (const CopyPropStats* s), (s))
COPY(void, copy_prop_print_table, (const CopyTable* t), (t))
#undef COPY
