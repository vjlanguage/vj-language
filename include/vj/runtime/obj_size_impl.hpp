#pragma once
/**
 * @file obj_size_impl.hpp
 * @brief C++20 object-size optimization implementation hooks.
 *
 * Backing implementation in `src/runtime/obj_size.cpp`; C callers use
 * `obj_size_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "vj/obj_size.hpp"

namespace vj::runtime {

VjSizeCategory size_categorize_impl(size_t size);
VjSizeInfo size_analyze_impl(const char* type_name, size_t struct_size, size_t useful_bytes);
void size_print_analysis_impl(const VjSizeAnalysis* analysis);
void* cache_aligned_alloc_impl(size_t size);
void cache_aligned_free_impl(void* ptr);
void opt_string_init_impl(VjOptString* s, const char* data, size_t length);
void opt_string_destroy_impl(VjOptString* s);
bool opt_string_equals_impl(const VjOptString* a, const VjOptString* b);
void opt_array_init_impl(VjOptArray* a);
bool opt_array_push_impl(VjOptArray* a, void* element);
void* opt_array_get_impl(const VjOptArray* a, uint32_t index);
void opt_array_destroy_impl(VjOptArray* a);

}  // namespace vj::runtime
