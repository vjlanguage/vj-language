#pragma once
/**
 * @file vector.hpp
 * @brief C++20 dynamic array implementation hooks.
 *
 * Backing implementation in `src/utils/vector.cpp`; C callers use `vector_interop.cpp`.
 *
 * @namespace vj::utils
 * @see vector_interop.cpp
 */

#include "vj/vector.hpp"

#include <cstddef>

namespace vj::utils {

/** Typed C++ backing store for the legacy `Vector` C header. */
class PointerVector;

PointerVector* vector_storage(Vector* vec);
const PointerVector* vector_storage(const Vector* vec);

Vector* vector_create_impl(void);
void vector_destroy_impl(Vector* vec);
void vector_push_impl(Vector* vec, void* item);
void* vector_pop_impl(Vector* vec);
void* vector_get_impl(const Vector* vec, size_t index);
void vector_set_impl(Vector* vec, size_t index, void* item);
size_t vector_size_impl(const Vector* vec);
bool vector_is_empty_impl(const Vector* vec);
void vector_clear_impl(Vector* vec);
void vector_reserve_impl(Vector* vec, size_t capacity);
void* vector_last_impl(const Vector* vec);
void* vector_first_impl(const Vector* vec);

}  // namespace vj::utils
