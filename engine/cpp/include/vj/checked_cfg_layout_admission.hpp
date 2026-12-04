#ifndef VJ_CHECKED_CFG_LAYOUT_ADMISSION_HPP
#define VJ_CHECKED_CFG_LAYOUT_ADMISSION_HPP

#include "vj/aggregate_admission.hpp"
#include "vj/value_store.hpp"
#include <memory_resource>
#include <span>

namespace vj::engine::cpp {

[[nodiscard]] inline ScalarType aggregate_field_storage(ValueKind kind) {
    switch (kind) {
    case ValueKind::Bool: return ScalarType::Bool;
    case ValueKind::Int: return ScalarType::Int;
    case ValueKind::Float: return ScalarType::Float;
    case ValueKind::String: return ScalarType::String;
    case ValueKind::Function: return ScalarType::Function;
    case ValueKind::NullableString: case ValueKind::NullableRecord: case ValueKind::NullableArray:
    case ValueKind::NullableBytes: case ValueKind::NullableBool: case ValueKind::NullableInt:
    case ValueKind::NullableFloat: case ValueKind::NullableVariant: return ScalarType::NullableHandle;
    case ValueKind::Record: case ValueKind::Array: case ValueKind::Bytes: case ValueKind::Variant: case ValueKind::Any:
        return ScalarType::Handle;
    }
    return ScalarType::Void;
}

// Collect definitions on the first lookup. Serialized blocks need not follow
// dominance order, so a lookup must consider definitions in every block.
class CfgIntegerConstants final {
public:
    CfgIntegerConstants(const Function& function, std::pmr::memory_resource* scratch)
        : function_(function), values_(scratch) {}

    [[nodiscard]] std::optional<std::int64_t> get(std::uint32_t value) {
        if (value >= function_.value_count) return std::nullopt;
        if (values_.empty()) {
            values_.resize(function_.value_count);
            for (const auto& block : function_.blocks)
                for (const auto& op : block.instructions)
                    if (op.opcode == Opcode::IntConstant) values_[op.result] = op.immediate;
        }
        return values_[value];
    }

private:
    const Function& function_;
    std::pmr::vector<std::optional<std::int64_t>> values_;
};

// Structurally admitted materialized CFG; layouts derived from the admitted graph.
// Checks primitive layout membership, shape and scalar field storage. Record field
// indices are compiler-emitted constant identities. Dynamic array bounds remain
// runtime checks. Exact nominal receiver/member flow and host primitives are
// separate admission requirements; scalar storage does not prove nominal equality.
[[nodiscard]] inline bool validate_cfg_aggregate_layouts(const Function& function,
    std::span<const AggregateLayout> layouts, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    error.clear();
    CfgIntegerConstants constants(function, scratch);
    const auto fail = [&](const char* message) { error = message; return false; };
    for (const auto& block : function.blocks) {
        for (const auto& op : block.instructions) {
            if (!is_aggregate_primitive(op.opcode)) continue;
            if (!op.local_slot || op.local_slot > layouts.size())
                return fail("checked aggregate layout identity is outside the plan");
            const auto& layout = layouts[op.local_slot - 1];
            const bool array = op.opcode == Opcode::ArrayPrimitive;
            if (layout.kind != (array ? AggregateKind::Array : AggregateKind::Record) ||
                (array && layout.members.size() != 1))
                return fail("checked aggregate primitive uses the wrong layout kind");
            const auto matches = [&](std::uint32_t value, const ValueType& field) {
                return value < function.value_types.size() &&
                    function.value_types[value] == aggregate_field_storage(field.kind);
            };
            if (op.immediate == 1) {
                if (array) {
                    if (layout.fixed_length && op.call_arguments.size() != *layout.fixed_length)
                        return fail("checked fixed array construction length differs from its layout");
                    for (const auto arg : op.call_arguments)
                        if (!matches(arg, layout.members[0])) return fail("checked array element storage mismatch");
                } else {
                    if (op.call_arguments.size() != layout.members.size())
                        return fail("checked record construction field count mismatch");
                    for (std::size_t i = 0; i < layout.members.size(); ++i)
                        if (!matches(op.call_arguments[i], layout.members[i]))
                            return fail("checked record field storage mismatch");
                }
                continue;
            }
            if (array && op.immediate == 8) {
                if (op.call_arguments.size() != 2 || op.result_type != ScalarType::Handle ||
                    op.call_arguments[0] >= function.value_types.size() ||
                    op.call_arguments[1] >= function.value_types.size() ||
                    function.value_types[op.call_arguments[0]] != ScalarType::Handle ||
                    function.value_types[op.call_arguments[1]] != ScalarType::Handle)
                    return fail("checked array extension requires two array handles");
                if (layout.fixed_length)
                    return fail("checked fixed array cannot extend");
                continue;
            }
            if (op.immediate == 4 || (array && op.immediate == 5)) continue;
            const ValueType* field = nullptr;
            if (array) {
                field = &layout.members[0];
                if (op.immediate == 6 && layout.fixed_length)
                    return fail("checked fixed array cannot append");
            } else {
                const auto index = constants.get(op.call_arguments[1]);
                if (!index || *index < 0 || static_cast<std::uint64_t>(*index) >= layout.members.size())
                    return fail("checked record field identity is not a valid constant index");
                field = &layout.members[static_cast<std::size_t>(*index)];
            }
            if (op.immediate == 3 || (array && op.immediate == 6)) {
                const auto value = op.call_arguments[array && op.immediate == 6 ? 1 : 2];
                if (!matches(value, *field)) return fail("checked aggregate update field storage mismatch");
            } else if (op.result_type != aggregate_field_storage(field->kind))
                return fail("checked aggregate read field storage mismatch");
        }
    }
    return true;
}
} // namespace vj::engine::cpp
#endif
