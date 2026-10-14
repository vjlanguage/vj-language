/**
 * @file obj_size_interop.cpp
 * @brief C ABI bridge for the C++20 object-size optimization implementation.
 */

#include "vj/runtime/obj_size_impl.hpp"

#include "vj/obj_size.hpp"

VjSizeCategory vj_size_categorize(size_t size) {
    return vj::runtime::size_categorize_impl(size);
}

VjSizeInfo vj_size_analyze(const char* type_name, size_t struct_size,
                           size_t useful_bytes) {
    return vj::runtime::size_analyze_impl(type_name, struct_size, useful_bytes);
}

void vj_size_print_analysis(const VjSizeAnalysis* analysis) {
    vj::runtime::size_print_analysis_impl(analysis);
}

void* vj_cache_aligned_alloc(size_t size) {
    return vj::runtime::cache_aligned_alloc_impl(size);
}

void vj_cache_aligned_free(void* ptr) {
    vj::runtime::cache_aligned_free_impl(ptr);
}

void vj_opt_string_init(VjOptString* s, const char* data, size_t length) {
    vj::runtime::opt_string_init_impl(s, data, length);
}

void vj_opt_string_destroy(VjOptString* s) {
    vj::runtime::opt_string_destroy_impl(s);
}

bool vj_opt_string_equals(const VjOptString* a, const VjOptString* b) {
    return vj::runtime::opt_string_equals_impl(a, b);
}

void vj_opt_array_init(VjOptArray* a) {
    vj::runtime::opt_array_init_impl(a);
}

bool vj_opt_array_push(VjOptArray* a, void* element) {
    return vj::runtime::opt_array_push_impl(a, element);
}

void* vj_opt_array_get(const VjOptArray* a, uint32_t index) {
    return vj::runtime::opt_array_get_impl(a, index);
}

void vj_opt_array_destroy(VjOptArray* a) {
    vj::runtime::opt_array_destroy_impl(a);
}
