#pragma once

#include "vj/copy_prop.hpp"

namespace vj::codegen {

CopyPropConfig copy_prop_default_config_impl(void);
CopyPropConfig copy_prop_aggressive_config_impl(void);
CopyTable* copy_table_create_impl(size_t size);
void copy_table_destroy_impl(CopyTable* table);
void copy_table_clear_impl(CopyTable* table);
bool copy_table_add_impl(CopyTable* table, IRValue* dest, IRValue* source);
IRValue* copy_table_lookup_impl(CopyTable* table, IRValue* dest);
IRValue* copy_table_get_root_impl(CopyTable* table, IRValue* value);
bool copy_prop_is_copy_impl(IRInstruction* inst);
IRValue* copy_prop_get_source_impl(IRInstruction* inst);
CopyTable* copy_prop_build_table_impl(IRFunction* func);
size_t copy_prop_replace_uses_impl(IRFunction* func, CopyTable* table, CopyPropStats* stats_out);
bool copy_prop_function_impl(IRFunction* func, const CopyPropConfig* config, CopyPropStats* stats_out);
bool copy_prop_module_impl(IRModule* module, const CopyPropConfig* config, CopyPropStats* stats_out);
void copy_prop_print_stats_impl(const CopyPropStats* stats);
void copy_prop_print_table_impl(const CopyTable* table);

} // namespace vj::codegen
