/**
 * @file vector.h
 * @brief Dynamic array/vector implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides a generic dynamic array (vector) that can grow
 * automatically as elements are added. It stores void pointers,
 * making it suitable for any pointer type.
 * 
 * @par Example:
 * @code
 * Vector* vec = vector_create();
 * vector_push(vec, my_pointer);
 * void* item = vector_get(vec, 0);
 * vector_destroy(vec);
 * @endcode
 * 
 * @see hashtable.h for key-value storage
 */

#ifndef VJ_VECTOR_HPP
#define VJ_VECTOR_HPP

#include <stddef.h>
#include <stdbool.h>

/**
 * @brief Dynamic array structure
 * 
 * Vector grows automatically when capacity is exceeded.
 * Growth factor is typically 2x.
 */
struct Vector {
    void** data;      /**< Array of void pointers */
    size_t size;      /**< Number of elements in the vector */
    size_t capacity;  /**< Allocated capacity */
};

/*
 * Ownership (B2-MEM-01):
 * - `vector_create` returns a caller-owned handle; `vector_destroy` is required.
 * - Stored `void*` elements are non-owning; callers manage pointee lifetimes.
 * - `data` is a borrowed view of internal storage; do not free or retain it directly.
 */

/**
 * @defgroup VectorAPI Vector API
 * @brief Public interface for dynamic arrays
 * @{
 */

/**
 * @brief Create a new empty vector
 * 
 * @return Pointer to new Vector, or NULL on allocation failure
 */
Vector* vector_create(void);

/**
 * @brief Destroy a vector and free its memory
 * 
 * @param vec Pointer to the vector to destroy
 * @note Does not free the elements themselves
 */
void vector_destroy(Vector* vec);

/**
 * @brief Add an element to the end of the vector
 * 
 * @param vec Pointer to the vector
 * @param item Pointer to add
 */
void vector_push(Vector* vec, void* item);

/**
 * @brief Remove and return the last element
 * 
 * @param vec Pointer to the vector
 * @return The removed element, or NULL if empty
 */
void* vector_pop(Vector* vec);

/**
 * @brief Get element at specified index
 * 
 * @param vec Pointer to the vector
 * @param index Index of element to retrieve
 * @return Element at index, or NULL if out of bounds
 */
void* vector_get(const Vector* vec, size_t index);

/**
 * @brief Set element at specified index
 * 
 * @param vec Pointer to the vector
 * @param index Index to set
 * @param item New value for the element
 */
void vector_set(Vector* vec, size_t index, void* item);

/**
 * @brief Get the number of elements in the vector
 * 
 * @param vec Pointer to the vector
 * @return Number of elements
 */
size_t vector_size(const Vector* vec);

/**
 * @brief Check if the vector is empty
 * 
 * @param vec Pointer to the vector
 * @return true if empty, false otherwise
 */
bool vector_is_empty(const Vector* vec);

/**
 * @brief Remove all elements from the vector
 * 
 * @param vec Pointer to the vector
 * @note Does not free the elements themselves
 */
void vector_clear(Vector* vec);

/**
 * @brief Reserve capacity for at least n elements
 * 
 * @param vec Pointer to the vector
 * @param capacity Minimum capacity to reserve
 */
void vector_reserve(Vector* vec, size_t capacity);

/**
 * @brief Get the last element without removing it
 * 
 * @param vec Pointer to the vector
 * @return Last element, or NULL if empty
 */
void* vector_last(const Vector* vec);

/**
 * @brief Get the first element
 * 
 * @param vec Pointer to the vector
 * @return First element, or NULL if empty
 */
void* vector_first(const Vector* vec);

/** @} */ // end of VectorAPI group


#endif // VJ_VECTOR_H
