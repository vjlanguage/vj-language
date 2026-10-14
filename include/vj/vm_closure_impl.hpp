#pragma once

#include "vj/bytecode.hpp"
#include "vj/value.hpp"

#include <cstddef>
#include <cstdint>

struct VjVM;

namespace vj::vm {

/**
 * Return the canonical closure for a module function, materializing the
 * function descriptor only when the function is first needed.  Linked
 * artifacts may contain a large function table; loading the table must not
 * allocate a managed function object for every private helper.
 */
VjClosure* vj_vm_get_module_function_impl(
    VjVM* vm, BCModule* module, std::uint32_t function_index);

/**
 * Instantiate one closure environment around the module's canonical function
 * metadata. Capture values remain rooted by the caller's VM stack for the
 * duration of this operation.
 */
VjClosure* vj_vm_instantiate_closure_impl(
    VjVM* vm, BCModule* module, std::uint32_t function_index,
    const VjValue* captures, const std::uint8_t* capture_flags,
    std::size_t capture_count, VjValue* frame_slots,
    std::size_t frame_slot_count, VjClosure* outer_closure);

}  // namespace vj::vm
