#pragma once
/**
 * @file lazy_init_impl.hpp
 * @brief C++20 lazy-initialization implementation hooks.
 *
 * Backing implementation in `src/runtime/lazy_init.cpp`; C callers use
 * `lazy_init_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "vj/lazy_init.hpp"

namespace vj::runtime {

void* once_get_impl(VjOnceCell* cell, VjInitFn* init_fn, void* ctx);
void* once_get_if_ready_impl(const VjOnceCell* cell);
bool once_is_ready_impl(const VjOnceCell* cell);
void once_reset_impl(VjOnceCell* cell);

void* lazy_ptr_get_impl(VjLazyPtr* lazy);
void* lazy_ptr_get_if_ready_impl(const VjLazyPtr* lazy);
void lazy_ptr_free_impl(VjLazyPtr* lazy);
bool lazy_ptr_is_allocated_impl(const VjLazyPtr* lazy);

void lazy_value_init_impl(VjLazyValue* lazy, VjInitFn* compute_fn, void* context,
                          VjDestroyFn* destroy_fn);
void* lazy_get_impl(VjLazyValue* lazy);
void* lazy_get_if_ready_impl(const VjLazyValue* lazy);
void* lazy_force_impl(VjLazyValue* lazy);
void lazy_destroy_impl(VjLazyValue* lazy);

VjLazyArray* lazy_array_create_impl(size_t capacity, size_t elem_size,
                                    VjElemInitFn* init_fn, void* init_ctx,
                                    VjDestroyFn* destroy_fn);
void lazy_array_destroy_impl(VjLazyArray* array);
void* lazy_array_get_impl(VjLazyArray* array, size_t index);
void* lazy_array_get_if_ready_impl(const VjLazyArray* array, size_t index);
bool lazy_array_is_ready_impl(const VjLazyArray* array, size_t index);
size_t lazy_array_count_ready_impl(const VjLazyArray* array);
void lazy_array_prefetch_impl(VjLazyArray* array, size_t start, size_t count);

void* singleton_get_impl(VjLazySingleton* singleton, VjInitFn* init_fn, void* ctx,
                         VjDestroyFn* destroy_fn);
void singleton_destroy_impl(VjLazySingleton* singleton);
void singleton_destroy_all_impl(void);

VjDeferredQueue* deferred_create_impl(void);
void deferred_destroy_impl(VjDeferredQueue* queue);
bool deferred_add_impl(VjDeferredQueue* queue, VjInitFn* fn, void* ctx);
void deferred_process_impl(VjDeferredQueue* queue);
size_t deferred_count_impl(const VjDeferredQueue* queue);

}  // namespace vj::runtime
