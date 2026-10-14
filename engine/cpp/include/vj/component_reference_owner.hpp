#pragma once
#include "vj/checked_value_layout.hpp"
#include "vj/component_scalar_cfg_abi.h"
#include <memory>

namespace vj::engine::cpp {
// Validates an existing reference in the execution's retained heap/task/callable
// owners. The callback is noncollecting, cannot reenter this frame, and must not
// retain arguments. Construction roots remain the producer's responsibility.
using ComponentReferenceValidator = bool (*)(void*, const CheckedValueLayouts&, std::uint32_t, VjValue, std::string&);

// One retained authority for heap, Task and callable namespaces. Arena numbers
// alone do not identify a callable catalogue. Frames in one execution share this
// exact object, whose context pins every reference owner used by its validator.
struct ComponentReferenceOwner final {
    const std::uint32_t value_arena;
    const std::uint32_t task_arena;
    const std::shared_ptr<void> context;
    const ComponentReferenceValidator validate;
};

} // namespace vj::engine::cpp
