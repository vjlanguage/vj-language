#pragma once
#include "vj/checked_value_layout.hpp"
#include "vj/component_scalar_cfg_abi.h"
#include <memory>
#include <span>

namespace vj::engine::cpp {
// Validates an existing reference in the execution's retained heap/task/callable
// owners. The callback is noncollecting, cannot reenter this frame, and must not
// retain arguments. Construction roots remain the producer's responsibility.
using ComponentReferenceValidator = bool (*)(void*, const CheckedValueLayouts&, std::uint32_t, VjValue, std::string&);
// Frozen call plans retain the authenticated source kind beside each flat
// reference leaf. Runtime owners may use it to dispatch without rereading the
// immutable type graph; callers must supply the kind from that exact plan.
using ComponentReferenceLeafValidator = bool (*)(void*, const CheckedValueLayouts&,
    IRTypeKind, std::uint32_t, VjValue, std::string&);
struct ComponentReferenceTransferLeaf {
    std::uint32_t source_offset = 0;
    std::uint32_t destination_offset = 0;
    std::uint32_t source_shape = UINT32_MAX;
    std::uint32_t destination_shape = UINT32_MAX;
    IRTypeKind kind = IR_TYPE_VOID;
    bool reference = false;
};
using ComponentReferenceLeafBatchValidator = bool (*)(void*, const CheckedValueLayouts&,
    std::span<const std::uint64_t>, std::span<const ComponentReferenceTransferLeaf>, std::string&);

// One retained authority for heap, Task and callable namespaces. Arena numbers
// alone do not identify a callable catalogue. Frames in one execution share this
// exact object, whose context pins every reference owner used by its validator.
struct ComponentReferenceOwner final {
    const std::uint32_t value_arena;
    const std::uint32_t task_arena;
    const std::shared_ptr<void> context;
    const ComponentReferenceValidator validate;
    const ComponentReferenceLeafValidator validate_leaf = nullptr;
    // Batch validators have the same synchronous, noncollecting and
    // non-reentrant contract as validate_leaf; they may not retain either span.
    const ComponentReferenceLeafBatchValidator validate_leaf_batch = nullptr;

    bool validate_authenticated_leaf(IRTypeKind kind, const CheckedValueLayouts& shapes,
        std::uint32_t shape, VjValue value, std::string& error) const {
        if (validate_leaf)
            return validate_leaf(context.get(), shapes, kind, shape, value, error);
        return validate && validate(context.get(), shapes, shape, value, error);
    }

    bool validate_authenticated_leaves(const CheckedValueLayouts& shapes,
        std::span<const std::uint64_t> words,
        std::span<const ComponentReferenceTransferLeaf> leaves, std::string& error) const {
        if (validate_leaf_batch)
            return validate_leaf_batch(context.get(), shapes, words, leaves, error);
        for (const auto& leaf : leaves) {
            if (leaf.source_offset >= words.size() ||
                leaf.source_shape >= shapes.graph().nodes().size()) {
                error = "authenticated reference leaf is outside its checked source frame";
                return false;
            }
            const auto payload = words[leaf.source_offset];
            if (leaf.reference) {
                const auto tag = leaf.kind == IR_TYPE_TASK ? VJ_VALUE_TASK_HANDLE :
                    (leaf.kind == IR_TYPE_FUNCTION ? VJ_VALUE_FUNCTION_ID : VJ_VALUE_HEAP_HANDLE);
                const auto arena = leaf.kind == IR_TYPE_TASK ? task_arena : value_arena;
                if (!validate_authenticated_leaf(leaf.kind, shapes, leaf.source_shape,
                    VjValue{tag, arena, payload}, error)) return false;
            } else if (leaf.kind == IR_TYPE_I1 && payload > 1) {
                error = "component Bool payload is invalid";
                return false;
            }
        }
        return true;
    }
};

} // namespace vj::engine::cpp
