/**
 * @file array_lib.h
 * @brief Array manipulation functions for VJ standard library
 */

#ifndef VJ_ARRAY_LIB_HPP
#define VJ_ARRAY_LIB_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// ============================================================================
// Array Functions
// ============================================================================

/**
 * array.length(arr) - Get array length
 */
VjValue vj_array_length(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.push(arr, value) - Add element to end
 */
VjValue vj_array_lib_push(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.pop(arr) - Remove and return last element
 */
VjValue vj_array_lib_pop(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.shift(arr) - Remove and return first element
 */
VjValue vj_array_shift(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.unshift(arr, value) - Add element to beginning
 */
VjValue vj_array_unshift(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.slice(arr, start, end?) - Get subarray
 */
VjValue vj_array_slice(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.concat(arr1, arr2) - Concatenate arrays
 */
VjValue vj_array_concat(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.indexOf(arr, value) - Find value index
 */
VjValue vj_array_indexOf(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.contains(arr, value) - Check if array contains value
 */
VjValue vj_array_contains(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.reverse(arr) - Reverse array in place
 */
VjValue vj_array_reverse(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.sort(arr, comparator?) - Sort array
 */
VjValue vj_array_sort(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.map(arr, func) - Map function over array
 */
VjValue vj_array_map(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.filter(arr, func) - Filter array by predicate
 */
VjValue vj_array_filter(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.reduce(arr, func, initial) - Reduce array to single value
 */
VjValue vj_array_reduce(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.forEach(arr, func) - Execute function for each element
 */
VjValue vj_array_forEach(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.find(arr, predicate) - Find first matching element
 */
VjValue vj_array_find(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.fill(arr, value) - Fill array with value
 */
VjValue vj_array_fill(VjVM* vm, VjValue* args, int arg_count);

/**
 * array.create(size, value?) - Create new array
 */
VjValue vj_array_create(VjVM* vm, VjValue* args, int arg_count);

#endif /* VJ_ARRAY_LIB_H */
