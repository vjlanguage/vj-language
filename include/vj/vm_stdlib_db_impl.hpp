#pragma once

#include "vj/db.hpp"
#include "vj/vm.hpp"

namespace vj::vm {

size_t vj_stdlib_db_active_handle_count_impl(void);
bool vj_stdlib_db_is_live_handle_impl(int64_t handle);
void vj_stdlib_db_cleanup_impl(void);
void vj_stdlib_register_db_impl(VjVM* vm);
VjValue vj_vm_db_get_typed_row_field_impl(VjVM* vm, int64_t result_id,
                                          int64_t field_spec, bool* valid);
bool vj_vm_is_canonical_db_query_params_impl(const VjNative* target);
bool vj_vm_is_canonical_db_get_int_impl(const VjNative* target);
bool vj_vm_is_canonical_db_get_str_impl(const VjNative* target);
int vj_vm_db_query_params_i64_pair_impl(VjBaselineFrame* frame, VjValue callee,
                                        VjValue connection, VjValue sql,
                                        VjValue first, VjValue second,
                                        VjValue* result);
int vj_vm_db_query_params_i64_pair_raw_i64_inputs_impl(
    VjBaselineFrame* frame, VjValue callee, int64_t connection, VjValue sql,
    int64_t first, int64_t second, VjValue* result);
int vj_vm_db_get_field_impl(VjBaselineFrame* frame, VjValue callee,
                            VjValue result_id, VjValue column,
                            bool string_result, VjValue* result);
int vj_vm_db_get_field_i64_impl(VjBaselineFrame* frame, VjValue callee,
                                int64_t result_id, int64_t column,
                                VjValue* result);
int vj_vm_db_get_field_raw_i64_impl(VjBaselineFrame* frame, VjValue callee,
                                    int64_t result_id, int64_t column,
                                    int64_t* result);
int vj_vm_db_get_field_tagged_i64_impl(VjBaselineFrame* frame, VjValue callee,
                                       VjValue result_id, int64_t column,
                                       VjValue* result);

} // namespace vj::vm
