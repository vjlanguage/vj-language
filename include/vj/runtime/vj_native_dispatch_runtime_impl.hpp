#pragma once

#include <stdint.h>

// Compiler-owned immutable entries and a writable module lifetime link.
// Unregister only after all calls into the owning module have quiesced.
struct VjNativeCallParameter {
    uint32_t type_id;
    uint32_t kind;
};
struct VjNativeCallContract {
    uint64_t owner_identity;
    const uint8_t* graph;
    uint64_t graph_size;
    const VjNativeCallParameter* parameters;
    uint64_t parameter_count;
};
struct VjNativeDispatchRecord {
    void* callable;
    uint64_t signature;
    const VjNativeCallContract* contract = nullptr;
};
struct VjNativeDispatchTable {
    const VjNativeDispatchRecord* records;
    uint64_t count;
    VjNativeDispatchTable* next;
};
// v2 adds the contract pointer to each record. Old two-field records must not
// resolve to these entry points; rebuild their owning native artifacts.
extern "C" void vj_native_dispatch_register_table_v2(VjNativeDispatchTable* table);
extern "C" void vj_native_dispatch_unregister_table_v2(VjNativeDispatchTable* table);

namespace vj::runtime {

uint64_t native_dispatch_table_generation_impl();
bool native_dispatch_lookup_target_signature_impl(void* callable, uint64_t* signature);
enum class NativeCallContractLookup { Missing, Available, Conflict };
// Returned immutable storage remains owned by the loaded image. Calls must
// quiesce before unregister/unload, as with the function pointer itself.
NativeCallContractLookup native_dispatch_lookup_target_contract_impl(
    void* callable, const VjNativeCallContract** contract);

void* native_dispatch_lookup_symbol_impl(const char* name);
bool native_dispatch_lookup_signature_impl(const char* name, int64_t* param_count,
                                           bool* is_variadic, uint64_t* encoded_signature);

}  // namespace vj::runtime
