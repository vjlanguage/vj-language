// Stage 9 ownership warning: this is a non-canonical C ABI bridge. Check the
// VJ Language C++ source-layer root cause in src/utils/vector.cpp and vector.hpp first;
// only edit this file when the exported bridge contract itself is broken.
// Compatibility-maintained only: keep this bridge synchronized with the
// canonical owner when ABI forwarding changes, but do not land primary
// behavior fixes here.

#include "vj/utils/vector.hpp"
#include "vj/vector.hpp"
#include <cstddef>

Vector* vector_create(void) {
    return vj::utils::vector_create_impl();
}

void vector_destroy(Vector* vec) {
    vj::utils::vector_destroy_impl(vec);
}

void vector_push(Vector* vec, void* item) {
    vj::utils::vector_push_impl(vec, item);
}

void* vector_pop(Vector* vec) {
    return vj::utils::vector_pop_impl(vec);
}

void* vector_get(const Vector* vec, size_t index) {
    return vj::utils::vector_get_impl(vec, index);
}

void vector_set(Vector* vec, size_t index, void* item) {
    vj::utils::vector_set_impl(vec, index, item);
}

size_t vector_size(const Vector* vec) {
    return vj::utils::vector_size_impl(vec);
}

bool vector_is_empty(const Vector* vec) {
    return vj::utils::vector_is_empty_impl(vec);
}

void vector_clear(Vector* vec) {
    vj::utils::vector_clear_impl(vec);
}

void vector_reserve(Vector* vec, size_t capacity) {
    vj::utils::vector_reserve_impl(vec, capacity);
}

void* vector_last(const Vector* vec) {
    return vj::utils::vector_last_impl(vec);
}

void* vector_first(const Vector* vec) {
    return vj::utils::vector_first_impl(vec);
}
