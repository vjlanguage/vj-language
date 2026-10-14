/**
 * @file lazy_init_interop.cpp
 * @brief C ABI bridge for the C++20 lazy-initialization implementation.
 */

#include "vj/runtime/lazy_init_impl.hpp"

#include "vj/lazy_init.hpp"

void* vj_once_get(VjOnceCell* cell, VjInitFn* init_fn, void* ctx) {
    return vj::runtime::once_get_impl(cell, init_fn, ctx);
}

void* vj_once_get_if_ready(const VjOnceCell* cell) {
    return vj::runtime::once_get_if_ready_impl(cell);
}

bool vj_once_is_ready(const VjOnceCell* cell) {
    return vj::runtime::once_is_ready_impl(cell);
}

void vj_once_reset(VjOnceCell* cell) {
    vj::runtime::once_reset_impl(cell);
}

void* vj_lazy_ptr_get(VjLazyPtr* lazy) {
    return vj::runtime::lazy_ptr_get_impl(lazy);
}

void* vj_lazy_ptr_get_if_ready(const VjLazyPtr* lazy) {
    return vj::runtime::lazy_ptr_get_if_ready_impl(lazy);
}

void vj_lazy_ptr_free(VjLazyPtr* lazy) {
    vj::runtime::lazy_ptr_free_impl(lazy);
}

bool vj_lazy_ptr_is_allocated(const VjLazyPtr* lazy) {
    return vj::runtime::lazy_ptr_is_allocated_impl(lazy);
}

void vj_lazy_init(VjLazyValue* lazy, VjInitFn* compute_fn, void* context,
                  VjDestroyFn* destroy_fn) {
    vj::runtime::lazy_value_init_impl(lazy, compute_fn, context, destroy_fn);
}

void* vj_lazy_get(VjLazyValue* lazy) {
    return vj::runtime::lazy_get_impl(lazy);
}

void* vj_lazy_get_if_ready(const VjLazyValue* lazy) {
    return vj::runtime::lazy_get_if_ready_impl(lazy);
}

void* vj_lazy_force(VjLazyValue* lazy) {
    return vj::runtime::lazy_force_impl(lazy);
}

void vj_lazy_destroy(VjLazyValue* lazy) {
    vj::runtime::lazy_destroy_impl(lazy);
}

VjLazyArray* vj_lazy_array_create(size_t capacity, size_t elem_size,
                                  VjElemInitFn* init_fn, void* init_ctx,
                                  VjDestroyFn* destroy_fn) {
    return vj::runtime::lazy_array_create_impl(capacity, elem_size, init_fn, init_ctx,
                                               destroy_fn);
}

void vj_lazy_array_destroy(VjLazyArray* array) {
    vj::runtime::lazy_array_destroy_impl(array);
}

void* vj_lazy_array_get(VjLazyArray* array, size_t index) {
    return vj::runtime::lazy_array_get_impl(array, index);
}

void* vj_lazy_array_get_if_ready(const VjLazyArray* array, size_t index) {
    return vj::runtime::lazy_array_get_if_ready_impl(array, index);
}

bool vj_lazy_array_is_ready(const VjLazyArray* array, size_t index) {
    return vj::runtime::lazy_array_is_ready_impl(array, index);
}

size_t vj_lazy_array_count_ready(const VjLazyArray* array) {
    return vj::runtime::lazy_array_count_ready_impl(array);
}

void vj_lazy_array_prefetch(VjLazyArray* array, size_t start, size_t count) {
    vj::runtime::lazy_array_prefetch_impl(array, start, count);
}

void* vj_singleton_get(VjLazySingleton* singleton, VjInitFn* init_fn, void* ctx,
                       VjDestroyFn* destroy_fn) {
    return vj::runtime::singleton_get_impl(singleton, init_fn, ctx, destroy_fn);
}

void vj_singleton_destroy(VjLazySingleton* singleton) {
    vj::runtime::singleton_destroy_impl(singleton);
}

void vj_singleton_destroy_all(void) {
    vj::runtime::singleton_destroy_all_impl();
}

VjDeferredQueue* vj_deferred_create(void) {
    return vj::runtime::deferred_create_impl();
}

void vj_deferred_destroy(VjDeferredQueue* queue) {
    vj::runtime::deferred_destroy_impl(queue);
}

bool vj_deferred_add(VjDeferredQueue* queue, VjInitFn* fn, void* ctx) {
    return vj::runtime::deferred_add_impl(queue, fn, ctx);
}

void vj_deferred_process(VjDeferredQueue* queue) {
    vj::runtime::deferred_process_impl(queue);
}

size_t vj_deferred_count(const VjDeferredQueue* queue) {
    return vj::runtime::deferred_count_impl(queue);
}
