/**
 * @file array_lib.cpp
 * @brief Array manipulation functions implementation
 */

#include "../utils/vj_alloc.hpp"
#include "vj/array_lib.hpp"
#include "vj/value.hpp"
#include "vj/vm.hpp"
#include "vm/vm_call_value_internal.hpp"
#include "vj/array_lib_impl.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cstring>

#define vj_array_length vj_array_length_impl
#define vj_array_lib_push vj_array_lib_push_impl
#define vj_array_lib_pop vj_array_lib_pop_impl
#define vj_array_shift vj_array_shift_impl
#define vj_array_unshift vj_array_unshift_impl
#define vj_array_slice vj_array_slice_impl
#define vj_array_concat vj_array_concat_impl
#define vj_array_indexOf vj_array_indexOf_impl
#define vj_array_contains vj_array_contains_impl
#define vj_array_reverse vj_array_reverse_impl
#define vj_array_sort vj_array_sort_impl
#define vj_array_map vj_array_map_impl
#define vj_array_filter vj_array_filter_impl
#define vj_array_reduce vj_array_reduce_impl
#define vj_array_forEach vj_array_forEach_impl
#define vj_array_find vj_array_find_impl
#define vj_array_fill vj_array_fill_impl
#define vj_array_create vj_array_create_impl

namespace vj::stdlib {


// ============================================================================
// Helper function forward declarations
// ============================================================================

static int default_compare(VjValue a, VjValue b);
static bool is_truthy(VjValue v);
static int compare_vj_strings(VjString* a, VjString* b);

// Check if a value is truthy (non-null, non-zero, non-false)
static bool is_truthy(VjValue v) {
    if (vj_is_null(v)) return false;
    if (vj_is_bool(v)) return vj_as_bool(v);
    if (vj_is_int(v)) return vj_as_int(v) != 0;
    if (vj_is_double(v)) return vj_as_double(v) != 0.0;
    // Objects (strings, arrays, etc.) are truthy
    return true;
}

static int compare_vj_strings(VjString* a, VjString* b) {
    size_t const shared = a->length < b->length ? a->length : b->length;
    int prefix_cmp = 0;
    if (shared > 0) {
        prefix_cmp = memcmp(a->chars, b->chars, shared);
    }
    if (prefix_cmp != 0) return prefix_cmp;
    if (a->length < b->length) return -1;
    if (a->length > b->length) return 1;
    return 0;
}

// ============================================================================
// Array Functions Implementation
// ============================================================================

VjValue vj_array_length(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_array(args[0])) {
        return vj_int_value(0);
    }

    VjArray const* arr = vj_as_array(args[0]);
    return vj_int_value((int64_t)arr->count);
}

VjValue vj_array_lib_push(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2 || !vj_is_array(args[0])) {
        return vj_null_value();
    }
    
    VjArray* arr = vj_as_array(args[0]);
    
    // Grow array if needed
    if (arr->count >= arr->capacity) {
        size_t const new_capacity = arr->capacity < 8 ? 8 : arr->capacity * 2;
        VjValue* new_elements = static_cast<VjValue*>(vj_heap_realloc(arr->elements, sizeof(VjValue) * new_capacity));
        if (!new_elements) {
            return vj_null_value();  // Allocation failed
        }
        arr->elements = new_elements;
        arr->capacity = new_capacity;
    }
    
    // Add the new element
    arr->elements[arr->count++] = args[1];
    
    // Return the new length
    return vj_int_value((int64_t)arr->count);
}

VjValue vj_array_lib_pop(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_array(args[0])) {
        return vj_null_value();
    }
    
    VjArray* arr = vj_as_array(args[0]);
    
    if (arr->count == 0) {
        return vj_null_value();
    }
    
    // Return and remove the last element
    return arr->elements[--arr->count];
}

VjValue vj_array_shift(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_array(args[0])) {
        return vj_null_value();
    }
    
    VjArray* arr = vj_as_array(args[0]);
    
    if (arr->count == 0) {
        return vj_null_value();
    }
    
    // Save the first element
    VjValue first = arr->elements[0];
    
    // Shift all elements down by one
    memmove(arr->elements, arr->elements + 1, sizeof(VjValue) * (arr->count - 1));
    arr->count--;
    
    return first;
}

VjValue vj_array_unshift(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2 || !vj_is_array(args[0])) {
        return vj_null_value();
    }
    
    VjArray* arr = vj_as_array(args[0]);
    
    // Grow array if needed
    if (arr->count >= arr->capacity) {
        size_t const new_capacity = arr->capacity < 8 ? 8 : arr->capacity * 2;
        VjValue* new_elements = static_cast<VjValue*>(vj_heap_realloc(arr->elements, sizeof(VjValue) * new_capacity));
        if (!new_elements) {
            return vj_null_value();
        }
        arr->elements = new_elements;
        arr->capacity = new_capacity;
    }
    
    // Shift all elements up by one
    memmove(arr->elements + 1, arr->elements, sizeof(VjValue) * arr->count);
    
    // Insert new element at the beginning
    arr->elements[0] = args[1];
    arr->count++;
    
    // Return the new length
    return vj_int_value((int64_t)arr->count);
}

VjValue vj_array_slice(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2 || !vj_is_array(args[0])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);
    int64_t start = vj_as_int(args[1]);
    int64_t end = (arg_count >= 3) ? vj_as_int(args[2]) : (int64_t)arr->count;
    
    // Handle negative indices
    if (start < 0) start = (int64_t)arr->count + start;
    if (end < 0) end = (int64_t)arr->count + end;
    
    // Clamp to valid range
    start = std::max<int64_t>(start, 0);
    end = std::min(end, (int64_t)arr->count);
    if (start >= end) {
        // Return empty array
        VjArray* result = vj_array_new(0);
        return result ? vj_value_array(result) : vj_null_value();
    }

    size_t const slice_len = (size_t)(end - start);
    VjArray* result = vj_array_new(slice_len);
    if (!result) return vj_null_value();
    
    // Copy elements
    for (size_t i = 0; i < slice_len; i++) {
        result->elements[i] = arr->elements[(size_t)start + i];
    }
    result->count = slice_len;
    
    return vj_value_array(result);
}

VjValue vj_array_concat(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2 || !vj_is_array(args[0]) || !vj_is_array(args[1])) {
        return vj_null_value();
    }

    VjArray const* arr1 = vj_as_array(args[0]);
    VjArray const* arr2 = vj_as_array(args[1]);

    size_t const total_len = arr1->count + arr2->count;
    VjArray* result = vj_array_new(total_len);
    if (!result) return vj_null_value();
    
    // Copy elements from first array
    for (size_t i = 0; i < arr1->count; i++) {
        result->elements[i] = arr1->elements[i];
    }
    
    // Copy elements from second array
    for (size_t i = 0; i < arr2->count; i++) {
        result->elements[arr1->count + i] = arr2->elements[i];
    }
    
    result->count = total_len;
    return vj_value_array(result);
}

VjValue vj_array_indexOf(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2 || !vj_is_array(args[0])) {
        return vj_int_value(-1);
    }

    VjArray const* arr = vj_as_array(args[0]);
    VjValue const needle = args[1];

    for (size_t i = 0; i < arr->count; i++) {
        if (vj_value_equal(arr->elements[i], needle)) {
            return vj_int_value((int64_t)i);
        }
    }
    
    return vj_int_value(-1);
}

VjValue vj_array_contains(VjVM* vm, VjValue* args, int arg_count) {
    VjValue const index = vj_array_indexOf(vm, args, arg_count);
    return vj_bool_value(vj_as_int(index) >= 0);
}

VjValue vj_array_reverse(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_array(args[0])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);

    // Reverse in place
    size_t left = 0;
    size_t right = arr->count > 0 ? arr->count - 1 : 0;
    
    while (left < right) {
        VjValue const temp = arr->elements[left];
        arr->elements[left] = arr->elements[right];
        arr->elements[right] = temp;
        left++;
        right--;
    }
    
    // Return the same array (mutated)
    return args[0];
}

// Default comparison for sorting
static int default_compare(VjValue a, VjValue b) {
    // Compare by type first
    if (vj_is_int(a) && vj_is_int(b)) {
        int64_t const ia = vj_as_int(a);
        int64_t const ib = vj_as_int(b);
        return static_cast<int>(ia > ib) - static_cast<int>(ia < ib);
    }
    if (vj_is_double(a) && vj_is_double(b)) {
        double const fa = vj_as_double(a);
        double const fb = vj_as_double(b);
        return static_cast<int>(fa > fb) - static_cast<int>(fa < fb);
    }
    if (vj_is_string(a) && vj_is_string(b)) {
        VjString* sa = vj_as_string(a);
        VjString* sb = vj_as_string(b);
        return compare_vj_strings(sa, sb);
    }
    // Fallback: compare by raw bits
    return static_cast<int>(a.bits > b.bits) - static_cast<int>(a.bits < b.bits);
}

// Context for qsort_r / qsort_s
struct SortContext {
    VjVM* vm;
    VjValue comparator;
    bool has_comparator;
};

// Quicksort helper for VjValue arrays
static void array_quicksort(VjValue* arr, size_t left, size_t right, SortContext* ctx) {
    if (left >= right) return;
    
    // Partition
    VjValue const pivot = arr[right];
    size_t i = left;
    
    for (size_t j = left; j < right; j++) {
        int cmp;
        if (ctx->has_comparator) {
            // Call user comparator function
            VjValue cmp_args[2] = { arr[j], pivot };
            VjValue result;
            if (vj::vm::vj_vm_call_value_impl(ctx->vm, ctx->comparator, cmp_args, 2, &result) == VJ_RESULT_OK) {
                cmp = (int)vj_as_int(result);
            } else {
                cmp = default_compare(arr[j], pivot);
            }
        } else {
            cmp = default_compare(arr[j], pivot);
        }
        
        if (cmp < 0) {
            VjValue const temp = arr[i];
            arr[i] = arr[j];
            arr[j] = temp;
            i++;
        }
    }
    
    // Place pivot
    VjValue const temp = arr[i];
    arr[i] = arr[right];
    arr[right] = temp;
    
    // Recursively sort partitions
    if (i > left) array_quicksort(arr, left, i - 1, ctx);
    if (i < right) array_quicksort(arr, i + 1, right, ctx);
}

VjValue vj_array_sort(VjVM* vm, VjValue* args, int arg_count) {
    if (arg_count < 1 || !vj_is_array(args[0])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);

    if (arr->count <= 1) {
        return args[0];  // Already sorted
    }
    
    SortContext ctx = {
        .vm = vm,
        .comparator = (arg_count >= 2) ? args[1] : vj_null_value(),
        .has_comparator = (arg_count >= 2 && vj_is_callable(args[1]))
    };
    
    array_quicksort(arr->elements, 0, arr->count - 1, &ctx);
    
    return args[0];
}

VjValue vj_array_map(VjVM* vm, VjValue* args, int arg_count) {
    if (arg_count < 2 || !vj_is_array(args[0]) || !vj_is_callable(args[1])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);
    VjValue const func = args[1];

    VjArray* result = vj_array_new(arr->count);
    if (!result) return vj_null_value();
    
    for (size_t i = 0; i < arr->count; i++) {
        VjValue map_args[2] = { arr->elements[i], vj_int_value((int64_t)i) };
        VjValue mapped;
        
        if (vj::vm::vj_vm_call_value_impl(vm, func, map_args, 2, &mapped) == VJ_RESULT_OK) {
            result->elements[i] = mapped;
        } else {
            result->elements[i] = vj_null_value();
        }
    }
    
    result->count = arr->count;
    return vj_value_array(result);
}

VjValue vj_array_filter(VjVM* vm, VjValue* args, int arg_count) {
    if (arg_count < 2 || !vj_is_array(args[0]) || !vj_is_callable(args[1])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);
    VjValue const predicate = args[1];

    VjArray* result = vj_array_new(arr->count);
    if (!result) return vj_null_value();
    
    size_t result_count = 0;
    for (size_t i = 0; i < arr->count; i++) {
        VjValue filter_args[2] = { arr->elements[i], vj_int_value((int64_t)i) };
        VjValue keep;
        
        if (vj::vm::vj_vm_call_value_impl(vm, predicate, filter_args, 2, &keep) == VJ_RESULT_OK) {
            if (is_truthy(keep)) {
                result->elements[result_count++] = arr->elements[i];
            }
        }
    }
    
    result->count = result_count;
    return vj_value_array(result);
}

VjValue vj_array_reduce(VjVM* vm, VjValue* args, int arg_count) {
    if (arg_count < 3 || !vj_is_array(args[0]) || !vj_is_callable(args[1])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);
    VjValue const reducer = args[1];
    VjValue accumulator = args[2];
    
    for (size_t i = 0; i < arr->count; i++) {
        VjValue reduce_args[3] = { accumulator, arr->elements[i], vj_int_value((int64_t)i) };
        VjValue result;
        
        if (vj::vm::vj_vm_call_value_impl(vm, reducer, reduce_args, 3, &result) == VJ_RESULT_OK) {
            accumulator = result;
        } else {
            return vj_null_value();  // Error during reduce
        }
    }
    
    return accumulator;
}

VjValue vj_array_forEach(VjVM* vm, VjValue* args, int arg_count) {
    if (arg_count < 2 || !vj_is_array(args[0]) || !vj_is_callable(args[1])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);
    VjValue const func = args[1];

    for (size_t i = 0; i < arr->count; i++) {
        VjValue foreach_args[2] = { arr->elements[i], vj_int_value((int64_t)i) };
        VjValue unused;
        
        vj::vm::vj_vm_call_value_impl(vm, func, foreach_args, 2, &unused);
    }
    
    return vj_null_value();
}

VjValue vj_array_find(VjVM* vm, VjValue* args, int arg_count) {
    if (arg_count < 2 || !vj_is_array(args[0]) || !vj_is_callable(args[1])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);
    VjValue const predicate = args[1];

    for (size_t i = 0; i < arr->count; i++) {
        VjValue find_args[2] = { arr->elements[i], vj_int_value((int64_t)i) };
        VjValue result;
        
        if (vj::vm::vj_vm_call_value_impl(vm, predicate, find_args, 2, &result) == VJ_RESULT_OK) {
            if (is_truthy(result)) {
                return arr->elements[i];
            }
        }
    }
    
    return vj_null_value();
}

VjValue vj_array_fill(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2 || !vj_is_array(args[0])) {
        return vj_null_value();
    }

    VjArray const* arr = vj_as_array(args[0]);
    VjValue const fill_value = args[1];

    // Optional start and end indices
    int64_t start = (arg_count >= 3) ? vj_as_int(args[2]) : 0;
    int64_t end = (arg_count >= 4) ? vj_as_int(args[3]) : (int64_t)arr->count;
    
    // Handle negative indices
    if (start < 0) start = (int64_t)arr->count + start;
    if (end < 0) end = (int64_t)arr->count + end;
    
    // Clamp to valid range
    start = std::max<int64_t>(start, 0);
    end = std::min(end, (int64_t)arr->count);

    // Fill the range
    for (int64_t i = start; i < end; i++) {
        arr->elements[i] = fill_value;
    }
    
    return args[0];
}

VjValue vj_array_create(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    size_t size = 0;
    VjValue fill_value = vj_null_value();
    
    if (arg_count >= 1 && vj_is_int(args[0])) {
        int64_t const sz = vj_as_int(args[0]);
        size = (sz > 0) ? (size_t)sz : 0;
    }
    
    if (arg_count >= 2) {
        fill_value = args[1];
    }
    
    VjArray* arr = vj_array_new(size);
    if (!arr) return vj_null_value();
    
    // Initialize elements
    for (size_t i = 0; i < size; i++) {
        arr->elements[i] = fill_value;
    }
    arr->count = size;
    
    return vj_value_array(arr);
}

} // namespace vj::stdlib

#undef vj_array_length
#undef vj_array_lib_push
#undef vj_array_lib_pop
#undef vj_array_shift
#undef vj_array_unshift
#undef vj_array_slice
#undef vj_array_concat
#undef vj_array_indexOf
#undef vj_array_contains
#undef vj_array_reverse
#undef vj_array_sort
#undef vj_array_map
#undef vj_array_filter
#undef vj_array_reduce
#undef vj_array_forEach
#undef vj_array_find
#undef vj_array_fill
#undef vj_array_create
