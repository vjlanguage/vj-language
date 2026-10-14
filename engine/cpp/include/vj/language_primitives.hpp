#ifndef VJ_CPP_LANGUAGE_PRIMITIVES_HPP
#define VJ_CPP_LANGUAGE_PRIMITIVES_HPP

#include "vj/array_runtime.hpp"
#include "vj/aggregate_admission.hpp"
#include "vj/record_runtime.hpp"

namespace vj::engine::cpp {

using AggregateLeaf = VjStatus (*)(ValueStore&, std::uint32_t,
    std::span<const VjValue>, VjValue&, std::string&);

// Resolve static operation metadata once when admitting compiled code.
[[nodiscard]] inline AggregateLeaf bind_aggregate_leaf(Opcode opcode, std::uint32_t operation) noexcept {
    if (opcode == Opcode::RecordPrimitive) {
        switch (static_cast<RecordOperation>(operation)) {
        case RecordOperation::Construct: return call_record_operation<RecordOperation::Construct>;
        case RecordOperation::Read: return call_record_operation<RecordOperation::Read>;
        case RecordOperation::Write: return call_record_operation<RecordOperation::Write>;
        case RecordOperation::Copy: return call_record_operation<RecordOperation::Copy>;
        case RecordOperation::BorrowRead: return call_record_operation<RecordOperation::BorrowRead>;
        }
    } else if (opcode == Opcode::ArrayPrimitive) {
        switch (static_cast<ArrayOperation>(operation)) {
        case ArrayOperation::Construct: return call_array_operation<ArrayOperation::Construct>;
        case ArrayOperation::Read: return call_array_operation<ArrayOperation::Read>;
        case ArrayOperation::Write: return call_array_operation<ArrayOperation::Write>;
        case ArrayOperation::Copy: return call_array_operation<ArrayOperation::Copy>;
        case ArrayOperation::Length: return call_array_operation<ArrayOperation::Length>;
        case ArrayOperation::Append: return call_array_operation<ArrayOperation::Append>;
        case ArrayOperation::BorrowRead: return call_array_operation<ArrayOperation::BorrowRead>;
        case ArrayOperation::Extend: return call_array_operation<ArrayOperation::Extend>;
        }
    }
    return nullptr;
}

// These operations allocate but do not collect, call user code or suspend.
// Existing value-copy semantics remain owned by ValueStore.
[[nodiscard]] inline VjStatus execute_aggregate_primitive(ValueStore& values,
    Opcode opcode, std::uint32_t operation, std::uint32_t layout,
    std::span<const VjValue> arguments, VjValue& result, std::string& error,
    AggregateLeaf admitted_leaf = nullptr) {
    const auto dispatch = [&] {
        if (admitted_leaf) return admitted_leaf(values, layout, arguments, result, error);
        if (opcode == Opcode::RecordPrimitive)
            return call_record_runtime(values, static_cast<RecordOperation>(operation),
                layout, arguments, result, error);
        if (opcode == Opcode::ArrayPrimitive)
            return call_array_runtime(values, static_cast<ArrayOperation>(operation),
                layout, arguments, result, error);
        error = "language operation is not an aggregate primitive";
        return VJ_STATUS_FAILED;
    };
    if (!values.value_flow_profile_enabled() || !is_aggregate_primitive(opcode)) return dispatch();
    struct FlowScope {
        ValueStore& values;
        bool array;
        std::uint32_t operation;
        std::uint64_t allocations_before;
        bool succeeded = false;
        ~FlowScope() {
            values.record_primitive_flow(array, operation, allocations_before, succeeded);
        }
    } scope{values, opcode == Opcode::ArrayPrimitive, operation, values.allocation_count()};
    const auto status = dispatch();
    scope.succeeded = status == VJ_STATUS_OK;
    return status;
}

} // namespace vj::engine::cpp
#endif
