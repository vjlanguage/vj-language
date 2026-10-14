/** @file vj_native_closure_interop.cpp */
#include "vj/runtime/vj_native_closure_impl.hpp"

extern "C" {
void* vj_closure_cell_new(void) { return vj::runtime::native_closure_cell_new_impl(); }
void* vj_closure_cell_new_scoped(void) {
    return vj::runtime::native_closure_cell_new_scoped_impl();
}
void* vj_closure_cell_scope_mark(void) {
    return vj::runtime::native_closure_cell_scope_mark_impl();
}

void* vj_closure_cell_scope_swap(void* cells) {
    return vj::runtime::native_closure_cell_scope_swap_impl(cells);
}
void vj_closure_cell_scope_restore(void* mark) {
    vj::runtime::native_closure_cell_scope_restore_impl(mark);
}
void vj_closure_cell_store(void* cell, int64_t value) {
    vj::runtime::native_closure_cell_store_impl(cell, value);
}
size_t vj_closure_runtime_live_cells(void) {
    return vj::runtime::native_closure_runtime_live_cells_impl();
}
size_t vj_closure_runtime_live_envs(void) {
    return vj::runtime::native_closure_runtime_live_envs_impl();
}
void vj_closure_runtime_cleanup(void) {
    vj::runtime::native_closure_runtime_cleanup_impl();
}
void vj_closure_retain(void* callable) {
    vj::runtime::native_closure_retain_impl(callable);
}
void vj_closure_release(void* callable) {
    vj::runtime::native_closure_release_impl(callable);
}
void* vj_closure_pack(void* fn, int64_t cap_count, const int64_t* caps) {
    return vj::runtime::native_closure_pack_impl(fn, cap_count, caps);
}
void* vj_closure_pack_owned(void* fn, int64_t cap_count, const int64_t* caps,
                            int64_t owned_slot_mask) {
    return vj::runtime::native_closure_pack_owned_impl(fn, cap_count, caps, owned_slot_mask);
}
void* vj_closure_pack_typed(void* fn, int64_t cap_count, const int64_t* caps,
                           int64_t owned_slot_mask, uint64_t signature) {
    return vj::runtime::native_closure_pack_typed_impl(fn, cap_count, caps, owned_slot_mask, signature);
}
int64_t vj_closure_call(void* callable, int64_t user_arg_count, int64_t a0, int64_t a1,
                        int64_t a2, int64_t a3, int64_t a4, int64_t a5) {
    return vj::runtime::native_closure_call_impl(callable, user_arg_count, a0, a1, a2, a3, a4,
                                                 a5);
}
int64_t vj_closure_call_values(void* callable, int64_t user_arg_count,
                               const int64_t* user_args) {
    return vj::runtime::native_closure_call_values_impl(callable, user_arg_count, user_args);
}
int64_t vj_closure_call_values_typed(void* callable, int64_t user_arg_count,
                                    const int64_t* user_args, uint64_t signature) {
    return vj::runtime::native_closure_call_values_typed_impl(callable, user_arg_count,
                                                            user_args, signature);
}
}
