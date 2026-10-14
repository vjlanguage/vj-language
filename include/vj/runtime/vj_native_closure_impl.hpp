#pragma once

#include <stddef.h>
#include <stdint.h>

namespace vj::runtime {

void* native_closure_cell_new_impl(void);
void* native_closure_cell_new_scoped_impl(void);
void* native_closure_cell_scope_mark_impl(void);
void* native_closure_cell_scope_swap_impl(void* cells);
void native_closure_cell_scope_restore_impl(void* mark);
void native_closure_cell_store_impl(void* cell, int64_t value);
size_t native_closure_runtime_live_cells_impl(void);
size_t native_closure_runtime_live_envs_impl(void);
void native_closure_runtime_cleanup_impl(void);
void native_closure_retain_impl(void* callable);
void native_closure_release_impl(void* callable);
void* native_closure_pack_impl(void* fn, int64_t cap_count, const int64_t* caps);
void* native_closure_pack_owned_impl(void* fn, int64_t cap_count, const int64_t* caps,
                                    int64_t owned_slot_mask);
void* native_closure_pack_typed_impl(void* fn, int64_t cap_count, const int64_t* caps,
                                    int64_t owned_slot_mask, uint64_t signature);
int64_t native_closure_call_impl(void* callable, int64_t user_arg_count, int64_t a0, int64_t a1,
                                 int64_t a2, int64_t a3, int64_t a4, int64_t a5);
int64_t native_closure_call_values_impl(void* callable, int64_t user_arg_count,
                                        const int64_t* user_args);
int64_t native_closure_call_values_typed_impl(void* callable, int64_t user_arg_count,
                                             const int64_t* user_args, uint64_t signature);

}  // namespace vj::runtime
