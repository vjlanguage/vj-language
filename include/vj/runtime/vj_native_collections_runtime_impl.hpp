#pragma once

#include <stddef.h>
#include <stdint.h>

struct VjNativeInterface;

struct NativeDynamicValueOwnership {
    size_t count;
    void** closures;
    size_t interface_count;
    VjNativeInterface** interfaces;
    bool runtime_root;
    bool inherited_runtime_root;
    bool interface_root;
    int64_t runtime_root_value_bits;
    int64_t* runtime_root_values;
    size_t runtime_root_value_count;
};

namespace vj::runtime {

bool native_retain_stored_json_dynamic_value_impl(
    uint64_t value_bits, NativeDynamicValueOwnership* ownership,
    bool parent_stored_root = false, bool force_runtime_root = false,
    bool interface_root = false);
void native_release_json_dynamic_value_impl(NativeDynamicValueOwnership* ownership);
void native_register_runtime_cleanup_impl(void);
bool native_typed_map_exists_impl(int64_t value_bits);
bool native_collection_aggregate_handle_exists_impl(int64_t value_bits);

void* native_collection_array_new_impl(size_t initial_capacity);
bool native_collection_array_push_impl(void* array, int64_t value_bits);
int64_t native_collection_array_return_impl(void* array);

}  // namespace vj::runtime
