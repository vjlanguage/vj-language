#pragma once

#include <stddef.h>
#include <stdint.h>

#include "vj/value.hpp"

struct VjVM;

using VjStartupStateGlobalSelector = bool (*)(const char* name,
                                                VjValue value,
                                                void* context);

// A relocatable startup-state codec deliberately excludes process addresses.
// It supports scalars, bounded object graphs, JSON values, and callable values
// whose module/function identity can be rebound in the receiving VM. Native
// resources, lazy objects, and open upvalues are rejected at the image boundary.
// Stable startup-state operation states. The declaration order and
// discriminants are part of the public host ABI; new states append only.
enum class VjStartupStateStatus : uint32_t {
    VJ_STARTUP_STATE_OK = 0,
    VJ_STARTUP_STATE_INVALID_ARGUMENT = 1,
    VJ_STARTUP_STATE_UNSUPPORTED_VALUE = 2,
    VJ_STARTUP_STATE_MALFORMED = 3,
    VJ_STARTUP_STATE_OUT_OF_MEMORY = 4,
    VJ_STARTUP_STATE_GLOBAL_RESTORE_FAILED = 5,
};

VjStartupStateStatus vj_startup_state_serialize_primitives(const VjVM* vm,
                                                            uint8_t** bytes_out,
                                                            size_t* size_out);

// Serialize only globals explicitly owned by the caller's application/module
// scope. A null selector is equivalent to selecting every global and is useful
// only for a VM whose complete table is known to be snapshot-safe. A caller
// may define a wildcard policy that selects all relocatable primitive globals.
// Heap graphs and callable roots must be selected explicitly; their
// process-local representation is replaced during restore by the current VM's
// module/function tables and fresh heap allocations.
VjStartupStateStatus vj_startup_state_serialize_selected_primitives(
    const VjVM* vm,
    VjStartupStateGlobalSelector selector,
    void* selector_context,
    uint8_t** bytes_out,
    size_t* size_out);
VjStartupStateStatus vj_startup_state_serialize_selected_with_feedback(
    const VjVM* vm,
    VjStartupStateGlobalSelector selector,
    void* selector_context,
    uint8_t** bytes_out,
    size_t* size_out);
VjStartupStateStatus vj_startup_state_restore_primitives(VjVM* vm,
                                                          const uint8_t* bytes,
                                                          size_t size);
VjStartupStateStatus vj_startup_state_restore_with_feedback(
    VjVM* vm, const uint8_t* bytes, size_t size);
void vj_startup_state_free(uint8_t* bytes);
